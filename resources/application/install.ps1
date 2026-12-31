# Embedded in NoteX. Windows PowerShell 5.1, no profile, standard user.
if ($MyInvocation.InvocationName -ne '.') {
    # A launcher such as pwsh 7 may supply modules incompatible with Windows PowerShell.
    # Restrict resolution to inbox Windows modules for this process only.
    $previousModules = $env:PSModulePath
    $env:PSModulePath = "$PSHOME\Modules"
}
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
Add-Type -AssemblyName System.IO.Compression.FileSystem
$root = (Get-Location).ProviderPath
$work = Join-Path $root '.notex-update'
$mode = $env:NOTEX_MODE
$target = $env:NOTEX_TARGET
$files = @('Qt6Core.dll','Qt6Gui.dll','Qt6Network.dll','Qt6PrintSupport.dll','Qt6Svg.dll',
    'Qt6Widgets.dll','iconengines/qsvgicon.dll','imageformats/qico.dll','imageformats/qsvg.dll',
    'platforms/qwindows.dll','tls/qschannelbackend.dll','msvcp140.dll','msvcp140_1.dll',
    'msvcp140_2.dll','vcruntime140.dll','vcruntime140_1.dll','NoteX-LICENSES.txt','NoteX.exe')
$list = 'NoteX.files.json'
$all = $files + $list
$journal = "$work\journal"
function Assert-Plain($path) {
    if (([IO.File]::GetAttributes($path) -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
        throw 'Reparse point'
    }
}
function Hash($path) {
    Assert-Plain $path
    (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash
}
function Check-Inventory($path, $version) {
    $inventory = [IO.File]::ReadAllText($path) | ConvertFrom-Json
    if ($inventory.version -cne $version) { throw 'Version mismatch' }
    foreach ($name in $files) {
        $dst = Join-Path $root $name
        Assert-Plain ([IO.Path]::GetDirectoryName($dst))
        if ([IO.File]::GetAttributes($dst) -band [IO.FileAttributes]::ReadOnly) { throw 'Read-only' }
        if ((Hash $dst) -ne $inventory.files.$name) { throw "Local file changed: $name" }
    }
}
function Check-Archive {
    $stream = [IO.File]::OpenRead("$work\package.zip")
    try { Read-Package } finally { $stream.Dispose() }
}
function Read-Package {
    $rsa = New-Object Security.Cryptography.RSACryptoServiceProvider
    $rsa.PersistKeyInCsp = $false
    try {
        $rsa.FromXmlString($env:NOTEX_KEY)
        $raw = [IO.File]::ReadAllBytes("$work\update.json")
        if (!$rsa.VerifyData($raw,'SHA256',[IO.File]::ReadAllBytes("$work\update.sig"))) {
            throw 'Invalid signature'
        }
    } finally { $rsa.Dispose() }
    $info = [Text.Encoding]::UTF8.GetString($raw) | ConvertFrom-Json
    if ($info.version -cne $target -or [version]$target -le [version]$env:NOTEX_CURRENT -or
        $info.repository -cne 'alex4280/NoteX' -or
        $info.archive -cne "NoteX-$target-windows-x64.zip" -or
        $info.sha256 -ne (Hash "$work\package.zip")) { throw 'Invalid manifest or digest' }
    Assert-Plain "$root\$list"
    if ([IO.File]::GetAttributes("$root\$list") -band [IO.FileAttributes]::ReadOnly) { throw 'Read-only' }
    Check-Inventory "$root\$list" $env:NOTEX_CURRENT
    $zip = [IO.Compression.ZipFile]::OpenRead("$work\package.zip")
    try {
        $seen = @{}
        $total = 0L
        foreach ($entry in $zip.Entries) {
            $name = $entry.FullName
            $total += $entry.Length
            if ($name -cnotin $all -or $seen.ContainsKey($name) -or $total -gt 120MB) {
                throw 'Unsafe ZIP'
            }
            $seen[$name] = $true
        }
        if ($seen.Count -ne $all.Count) { throw 'Missing file' }
        if ([IO.DriveInfo]::new([IO.Path]::GetPathRoot($root)).AvailableFreeSpace -lt ($total + 128MB)) {
            throw 'Insufficient space'
        }
        if ($mode -eq 'apply') {
            # No archive name is used as a destination. No recursive deletion.
            foreach ($name in $all) {
                $i = [array]::IndexOf($all,$name)
                [IO.Compression.ZipFileExtensions]::ExtractToFile($zip.GetEntry($name),"$work\new$i")
                [IO.File]::Copy("$root\$name","$work\old$i")
                if ((Hash "$work\old$i") -ne (Hash "$root\$name")) { throw 'Backup' }
            }
        }
    } finally { $zip.Dispose() }
}
function Rollback {
    if (![IO.File]::Exists($journal)) { return }
    Assert-Plain $journal
    $records = [IO.File]::ReadAllText($journal) | ConvertFrom-Json
    foreach ($name in $all) {
        $i = [array]::IndexOf($all,$name)
        $dst = Join-Path $root $name
        Assert-Plain ([IO.Path]::GetDirectoryName($dst))
        $hash = Hash $dst
        if ($hash -eq $records.$name.old) { continue }
        if ($hash -ne $records.$name.new -or (Hash "$work\old$i") -ne $records.$name.old) {
            throw 'Unknown file during recovery'
        }
        [IO.File]::Replace("$work\old$i",$dst,"$work\undo$i")
    }
    [IO.File]::Delete($journal)
}
function Launch {
    $start = [Diagnostics.ProcessStartInfo]::new("$root\NoteX.exe")
    $start.UseShellExecute = $false
    $start.WorkingDirectory = $root
    if (Test-Path variable:previousModules) {
        $start.EnvironmentVariables['PSModulePath'] = $previousModules
    }
    [Diagnostics.Process]::Start($start)
}
function Apply-Update {
    Check-Archive
    $records = @{}
    foreach ($name in $all) {
        $i = [array]::IndexOf($all,$name)
        $records[$name] = @{old=(Hash "$work\old$i");new=(Hash "$work\new$i")}
    }
    [IO.File]::WriteAllText("$work\target",$target)
    [IO.File]::WriteAllText("$work\pending",($records | ConvertTo-Json))
    [IO.File]::Move("$work\pending",$journal)
    foreach ($name in $all) {
        $i = [array]::IndexOf($all,$name)
        $dst = Join-Path $root $name
        if ($records[$name].old -eq $records[$name].new) { continue }
        if ((Hash $dst) -ne $records[$name].old) { throw 'Concurrent modification' }
        [IO.File]::Replace("$work\new$i",$dst,"$work\replaced$i")
    }
    Check-Inventory "$root\$list" $target
    $env:NOTEX_ACK = $target
    $child = Launch
    Remove-Item Env:NOTEX_ACK
    while (![IO.File]::Exists("$work\ack")) {
        if ($child.WaitForExit(200)) { throw 'Startup failed' }
    }
    [IO.File]::Delete($journal)
}
if ($MyInvocation.InvocationName -eq '.') { return }
Assert-Plain $work
if ([IO.File]::ReadAllText("$work\NoteX.transaction") -cne 'NoteX/1') { throw 'Foreign folder' }
$lock = [IO.File]::Open("$work\lock",'OpenOrCreate','ReadWrite','None')
$failed = $false
try {
    if ($mode -eq 'verify') { Check-Archive; return }
    $parent = Get-Process -Id ([int]$env:NOTEX_PARENT) -ErrorAction SilentlyContinue
    if ($parent -and !$parent.WaitForExit(60000)) { throw 'Parent running' }
    try {
        if ($mode -eq 'recover') { throw 'Interrupted' }
        if ($mode -ne 'apply') { throw 'Unknown mode' }
        Apply-Update
    } catch {
        $failed = $true
        Rollback
        [IO.File]::WriteAllText("$work\failed",'1')
    }
    foreach ($i in 0..($all.Count-1)) {
        foreach ($prefix in 'old','new','replaced','undo') {
            [IO.File]::Delete("$work\$prefix$i")
        }
    }
    foreach ($file in 'update.json','update.sig','package.zip','pending','target','ack') {
        [IO.File]::Delete("$work\$file")
    }
} finally { $lock.Dispose() }
[IO.File]::Delete("$work\lock")
if ($failed) {
    $null = Launch
} else {
    [IO.File]::Delete("$work\NoteX.transaction")
    [IO.Directory]::Delete($work)
}
