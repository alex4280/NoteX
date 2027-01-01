# Embedded, Windows PowerShell 5.1. No input from ZIP is interpreted as a path or command.
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
if ($MyInvocation.InvocationName -ne '.') { $env:PSModulePath = "$PSHOME\Modules" }
Add-Type -AssemblyName System.IO.Compression.FileSystem
Add-Type -AssemblyName System.IO.Compression
$root = (Get-Location).ProviderPath
$base = "$root\.notex"
$work = "$base\staging"
$files = @('Qt6Core.dll','Qt6Gui.dll','Qt6Network.dll','Qt6PrintSupport.dll','Qt6Svg.dll',
    'Qt6Widgets.dll','iconengines/qsvgicon.dll','imageformats/qico.dll','imageformats/qsvg.dll',
    'platforms/qwindows.dll','tls/qschannelbackend.dll','msvcp140.dll','msvcp140_1.dll',
    'msvcp140_2.dll','vcruntime140.dll','vcruntime140_1.dll','NoteX-LICENSES.txt','NoteX.exe')
$list = 'NoteX.files.json'
$all = $files + $list
$versionPattern = '^(0|[1-9][0-9]{0,4})\.(0|[1-9][0-9]{0,4})\.(0|[1-9][0-9]{0,4})\z'
function Assert-Plain($path) {
    if ([IO.File]::GetAttributes($path) -band [IO.FileAttributes]::ReparsePoint) { throw 'Reparse point' }
}
function Hash($path) {
    Assert-Plain ([IO.Path]::GetDirectoryName($path))
    Assert-Plain $path
    (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash
}
function Small($path) {
    Assert-Plain $path
    if ([IO.FileInfo]::new($path).Length -gt 65536) { throw 'Metadata limit' }
    [IO.File]::ReadAllBytes($path)
}
function Text($path) { [Text.Encoding]::UTF8.GetString([byte[]](Small $path)) }
function Inventory($dir, $number) {
    Assert-Plain $dir
    $inv = Text "$dir\$list" | ConvertFrom-Json
    if ($inv.version -cne $number -or $inv.editor -notmatch '^[0-9a-f]{64}$' -or
        $inv.launcher -notmatch '^[0-9a-f]{64}$' -or $inv.format -ne 2) { throw 'Invalid inventory' }
    foreach ($name in $files) {
        if ($inv.files.$name -notmatch '^[0-9a-f]{64}$') { throw 'Invalid inventory' }
    }
    $inv
}
function Check-Inventory($dir,$number) {
    $inv = Inventory $dir $number
    foreach ($name in $files) {
        $expected = if ($name -eq 'NoteX.exe') { $inv.editor } else { $inv.files.$name }
        if ((Hash "$dir\$name") -ne $expected) { throw 'Changed component' }
    }
    $inv
}
function Write-Record($path,$value) {
    $stream = [IO.File]::Open($path,'CreateNew','Write','None')
    try {
        $bytes = [Text.Encoding]::ASCII.GetBytes($value)
        $stream.Write($bytes,0,$bytes.Length)
        $stream.Flush($true)
    } finally { $stream.Dispose() }
}
function Expand-Editor($path,$destination) {
    $inputFile = [IO.File]::OpenRead($path)
    try {
        $footer = [byte[]]::new(16)
        $null = $inputFile.Seek(-16,'End')
        if ($inputFile.Read($footer,0,16) -ne 16 -or [Text.Encoding]::ASCII.GetString($footer,8,8) -cne 'NOTEX002') {
            throw 'Invalid launcher'
        }
        $length = [BitConverter]::ToInt64($footer,0)
        if ($length -lt 1024 -or $length -ge ($inputFile.Length - 16)) { throw 'Invalid editor' }
        $null = $inputFile.Seek(-16-$length,'End')
        $out = [IO.File]::Open($destination,'CreateNew','Write','None')
        try {
            $inputFile.CopyTo($out)
            $out.SetLength($length)
            $out.Flush($true)
        } finally { $out.Dispose() }
    } finally { $inputFile.Dispose() }
}
function Prepare-Version($current,$target) {
    if ($target -notmatch $versionPattern -or [version]$target -le [version]$current) { throw 'Invalid version' }
    Assert-Plain $work
    if ((Text "$work\owner") -cne "NoteX/2:$target") { throw 'Foreign staging' }
    $rsa = New-Object Security.Cryptography.RSACryptoServiceProvider
    $rsa.PersistKeyInCsp = $false
    try {
        $rsa.FromXmlString($env:NOTEX_KEY)
        [byte[]]$raw = Small "$work\update.json"
        if ($rsa.KeySize -ne 3072 -or !$rsa.VerifyData($raw,'SHA256',[byte[]](Small "$work\update.sig"))) {
            throw 'Invalid signature'
        }
    } finally { $rsa.Dispose() }
    $info = [Text.Encoding]::UTF8.GetString($raw) | ConvertFrom-Json
    if ($info.version -cne $target -or $info.repository -cne 'alex4280/NoteX' -or
        $info.archive -cne "NoteX-$target-windows-x64.zip") { throw 'Invalid manifest' }
    $old = Check-Inventory "$base\$current" $current
    $boot = Hash "$root\NoteX.exe"
    if ($boot -ne $old.launcher -and $boot -ne $old.files.'NoteX.exe' -and
        $boot -ne (Text "$base\loader")) { throw 'Changed launcher' }
    $dest = "$work\prepared"
    $archive = "$work\package.zip"
    Assert-Plain $archive
    $inputFile = [IO.File]::OpenRead($archive)
    try {
        if ($inputFile.Length -gt 100MB -or $info.sha256 -ne (Hash $archive)) { throw 'Invalid digest' }
        $zip = [IO.Compression.ZipArchive]::new($inputFile,'Read',$true)
        try {
            $seen = @{}
            $total = 0L
            foreach ($entry in $zip.Entries) {
                $name = $entry.FullName
                if ($name -cnotin $all -or $seen.ContainsKey($name) -or $entry.Length -le 0 -or
                    $entry.Length -gt (120MB - $total)) { throw 'Unsafe ZIP' }
                $total += $entry.Length
                $seen[$name] = $true
            }
            if ($seen.Count -ne $all.Count) { throw 'Missing file' }
            if ([IO.DriveInfo]::new([IO.Path]::GetPathRoot($root)).AvailableFreeSpace -lt ($total + 128MB)) {
                throw 'Insufficient space'
            }
            if ([IO.Directory]::Exists($dest)) { throw 'Occupied' }
            $null = [IO.Directory]::CreateDirectory($dest)
            foreach ($name in $all) {
                $path = if ($name -eq 'NoteX.exe') { "$dest\bundle" } else { "$dest\$name" }
                $null = [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($path))
                Assert-Plain ([IO.Path]::GetDirectoryName($path))
                $entry = $zip.GetEntry($name)
                $source = $entry.Open()
                try {
                    $out = [IO.File]::Open($path,'CreateNew','Write','None')
                    try {
                        $buffer = [byte[]]::new(65536)
                        while (($count = $source.Read($buffer,0,$buffer.Length)) -gt 0) {
                            if ($out.Position + $count -gt $entry.Length) { throw 'Unsafe ZIP' }
                            $out.Write($buffer,0,$count)
                        }
                        if ($out.Position -ne $entry.Length) { throw 'Truncated ZIP' }
                        $out.Flush($true)
                    } finally { $out.Dispose() }
                } finally { $source.Dispose() }
            }
        } finally { $zip.Dispose() }
    } finally { $inputFile.Dispose() }
    $new = Inventory $dest $target
    if ((Hash "$dest\bundle") -ne $new.files.'NoteX.exe') { throw 'Invalid package' }
    Expand-Editor "$dest\bundle" "$dest\NoteX.exe"
    $null = Check-Inventory $dest $target
    [IO.File]::Delete("$dest\bundle")
    $seal = ''
    foreach ($name in ($files[0..($files.Count-2)] + $list + 'NoteX.exe')) {
        $item = [IO.FileInfo]::new("$dest\$name")
        $seal += "$($item.Length):$($item.LastWriteTimeUtc.ToFileTimeUtc())`n"
    }
    Write-Record "$dest\seal" $seal
    Write-Record "$dest\ready" "NoteX/2:$target"
    [IO.Directory]::Move($dest,"$base\$target")
}
function Remove-Empty($dir) {
    if ([IO.Directory]::Exists($dir)) {
        Assert-Plain $dir
        if (![IO.Directory]::GetFileSystemEntries($dir).Length) { [IO.Directory]::Delete($dir) }
    }
}
function Remove-Known($dir,$names) {
    Assert-Plain $dir
    foreach ($name in $names) {
        $file = "$dir\$name"
        if ([IO.File]::Exists($file)) {
            Assert-Plain ([IO.Path]::GetDirectoryName($file))
            Assert-Plain $file
            [IO.File]::Delete($file)
        }
    }
}
function Remove-Payload($dir,$inv,$initial) {
    foreach ($name in $files) {
        if ($name -eq 'NoteX.exe' -and $initial) { continue }
        $expected = if ($name -eq 'NoteX.exe') { $inv.editor } else { $inv.files.$name }
        if ([IO.File]::Exists("$dir\$name") -and (Hash "$dir\$name") -eq $expected) {
            [IO.File]::Delete("$dir\$name")
        }
    }
    foreach ($sub in 'imageformats','iconengines','tls','platforms') { Remove-Empty "$dir\$sub" }
}
function Clean-Stage {
    if (![IO.Directory]::Exists($work)) { return }
    Assert-Plain $work
    $owner = Text "$work\owner"
    if (!$owner.StartsWith('NoteX/2:') -or $owner.Substring(8) -notmatch $versionPattern) { throw 'Foreign staging' }
    $dest = "$work\prepared"
    if ([IO.Directory]::Exists($dest)) {
        Remove-Known $dest ($all + @('bundle','ready','seal'))
        foreach ($sub in 'imageformats','iconengines','tls','platforms') { Remove-Empty "$dest\$sub" }
        Remove-Empty $dest
    }
    Remove-Known $work @('package.zip','update.sig','update.json','owner')
    Remove-Empty $work
}
function Clean-Old($current) {
    Clean-Stage
    $active = "$base\$current"
    $inv = Check-Inventory $active $current
    if ((Text "$active\confirmed") -cne "NoteX/2:$current") { throw 'Not confirmed' }
    if ([IO.File]::Exists("$active\initial")) {
        if ((Text "$active\initial") -cne 'NoteX/2') { throw 'Foreign installation' }
        if ([IO.File]::Exists("$root\$list")) {
            if ((Hash "$root\$list") -ne (Hash "$active\$list")) { throw 'Foreign inventory' }
            Remove-Payload $root $inv $true
            [IO.File]::Delete("$root\$list")
        }
        if ((Hash "$root\NoteX.exe") -eq $inv.files.'NoteX.exe') {
            $length = [IO.FileInfo]::new("$root\NoteX.exe").Length - [IO.FileInfo]::new("$active\NoteX.exe").Length - 16
            if ($length -le 0 -or $length -gt 4MB) { throw 'Invalid bootstrap' }
            $data = [byte[]]::new($length)
            $src = [IO.File]::OpenRead("$root\NoteX.exe")
            try { if ($src.Read($data,0,$length) -ne $length) { throw 'Short read' } } finally { $src.Dispose() }
            $tmp = "$base\compact"
            if (![IO.File]::Exists($tmp)) {
                $out = [IO.File]::Open($tmp,'CreateNew','Write','None')
                try { $out.Write($data,0,$length); $out.Flush($true) } finally { $out.Dispose() }
            }
            if ((Hash $tmp) -ne $inv.launcher) { throw 'Invalid stub' }
            [IO.File]::Replace($tmp,"$root\NoteX.exe","$base\original")
        }
        if ((Hash "$root\NoteX.exe") -ne $inv.launcher) { throw 'Changed launcher' }
        if ([IO.File]::Exists("$base\original") -and (Hash "$base\original") -eq $inv.files.'NoteX.exe') {
            [IO.File]::Delete("$base\original")
        }
        if (![IO.File]::Exists("$base\loader")) { Write-Record "$base\loader" $inv.launcher }
        [IO.File]::Delete("$active\initial")
    }
    foreach ($dir in [IO.Directory]::GetDirectories($base)) {
        $n = [IO.Path]::GetFileName($dir)
        Assert-Plain $dir
        if ($n -match '^init-[0-9]+-[0-9]+$' -and (Text "$dir\initial") -ceq 'NoteX/2') {
            Remove-Payload $dir $inv $false
            Remove-Known $dir @('initial','ok','confirmed',$list)
            Remove-Empty $dir
            continue
        }
        if ($n -notmatch $versionPattern -or $n -eq $current) { continue }
        $failed = [IO.File]::Exists("$dir\bad") -and (Text "$dir\bad") -ceq "NoteX/2:$n"
        if (!$failed -and ([version]$n -ge [version]$current -or
            ![IO.File]::Exists("$dir\confirmed") -or (Text "$dir\confirmed") -cne "NoteX/2:$n")) { continue }
        if ([IO.File]::Exists("$dir\$list")) {
            $previous = Inventory $dir $n
            Remove-Payload $dir $previous $false
            [IO.File]::Delete("$dir\$list")
        }
        Remove-Known $dir @('ok','confirmed','initial','seal')
        if (!$failed) {
            $backup = "$base\confirmed-$n"
            if ([IO.File]::Exists($backup) -and (Text $backup) -ceq "NoteX/2:$n") { [IO.File]::Delete($backup) }
            Remove-Empty $dir
        }
    }
}
if ($MyInvocation.InvocationName -eq '.') { return }
try {
    [Diagnostics.Process]::GetCurrentProcess().PriorityClass = 'BelowNormal'
    Assert-Plain $base
    if ($env:NOTEX_CURRENT -notmatch $versionPattern) { throw 'Version' }
    if ([IO.File]::Exists("$base\install.lock")) { Assert-Plain "$base\install.lock" }
    $lock = [IO.File]::Open("$base\install.lock",'OpenOrCreate','ReadWrite','None')
    try {
        if ($env:NOTEX_MODE -eq 'prepare') { Prepare-Version $env:NOTEX_CURRENT $env:NOTEX_TARGET; Clean-Stage }
        elseif ($env:NOTEX_MODE -eq 'clean') { Clean-Old $env:NOTEX_CURRENT }
        else { throw 'Mode' }
    } finally { $lock.Dispose() }
} catch {
    [Console]::Error.WriteLine($_.Exception.Message)
    exit 1
}
