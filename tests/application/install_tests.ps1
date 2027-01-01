#requires -Version 7.0
param([string]$TestRoot)
$ErrorActionPreference = 'Stop'
$fixture = [IO.Directory]::CreateDirectory("$TestRoot/обновление с пробелами $([guid]::NewGuid())").FullName
$scriptFile = (Resolve-Path "$PSScriptRoot/../../resources/application/install.ps1").Path
$env:NOTEX_MODE = 'prepare'
$env:NOTEX_CURRENT = '0.1.4'
$env:NOTEX_TARGET = '0.1.5'
$signer = [Security.Cryptography.RSA]::Create(3072)
$env:NOTEX_KEY = $signer.ToXmlString($false)
Push-Location -LiteralPath $fixture
try {
    . $scriptFile
    function Expect-Failure([scriptblock]$action, $reason) {
        try { & $action } catch {
            if ($_.Exception.Message -notmatch $reason) { throw }
            return
        }
        throw "Expected $reason"
    }
    function Sign-Package {
        $raw = [Text.Encoding]::UTF8.GetBytes((@{
            version=$target; repository='alex4280/NoteX'; archive="NoteX-$target-windows-x64.zip"
            sha256=(Hash "$work/package.zip")
        } | ConvertTo-Json))
        [IO.File]::WriteAllBytes("$work/update.json",$raw)
        [IO.File]::WriteAllBytes("$work/update.sig",$signer.SignData($raw,
            [Security.Cryptography.HashAlgorithmName]::SHA256,[Security.Cryptography.RSASignaturePadding]::Pkcs1))
    }
    function Make-Package([string]$extra='') {
        [IO.File]::Delete("$work/package.zip")
        $zip = [IO.Compression.ZipFile]::Open("$work/package.zip",'Create')
        try {
            foreach ($name in $all) {
                [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip,"$root/next/$name",$name) | Out-Null
            }
            if ($extra) { $null = $zip.CreateEntry($extra) }
        } finally { $zip.Dispose() }
        Sign-Package
    }
    $target = $env:NOTEX_TARGET
    $current = $env:NOTEX_CURRENT
    $old = "$base\$current"
    $new = "$base\$target"
    [IO.Directory]::CreateDirectory($work) | Out-Null
    [IO.Directory]::CreateDirectory("$root/data") | Out-Null
    Write-Record "$work/owner" "NoteX/2:$target"
    Write-Record "$root/data/settings.ini" 'keep'
    Write-Record "$root/NoteX.exe" 'stub'
    foreach ($number in $current,$target) {
        $folder = if ($number -eq $target) { "$root/next" } else { $old }
        $map = @{}
        foreach ($name in $files) {
            $path = "$folder/$name"
            [IO.Directory]::CreateDirectory((Split-Path $path)) | Out-Null
            Write-Record $path ("$number $name" * 100)
            if ($name -eq 'NoteX.exe') {
                $editor = Hash $path
                if ($number -eq $target) {
                    [byte[]]$bytes = [IO.File]::ReadAllBytes($path)
                    [IO.File]::WriteAllBytes($path,([IO.File]::ReadAllBytes("$root/NoteX.exe") + $bytes +
                        [BitConverter]::GetBytes([long]$bytes.Length) + [Text.Encoding]::ASCII.GetBytes('NOTEX002')))
                }
            }
            $map[$name] = Hash $path
        }
        [IO.File]::WriteAllText("$folder/$list",(@{version=$number;files=$map;format=2
            launcher=(Hash "$root/NoteX.exe");editor=$editor} | ConvertTo-Json))
    }
    Write-Record "$old/confirmed" "NoteX/2:$current"
    Write-Record "$old/user.txt" 'untouched'
    Make-Package
    [IO.File]::WriteAllBytes("$work/update.sig",[byte[]]::new(384))
    Expect-Failure { Prepare-Version $current $target } 'signature'
    Sign-Package
    [IO.File]::WriteAllText("$work/package.zip",'broken')
    Expect-Failure { Prepare-Version $current $target } 'digest'
    Sign-Package
    Expect-Failure { Prepare-Version $current $target } 'central directory|end of|конец|каталог|InvalidData|directory|\.ctor|new'
    foreach ($bad in '../data/settings.ini','C:/x','NoteX.exe','DATA/x','imageformats\..\bad') {
        Make-Package $bad
        Expect-Failure { Prepare-Version $current $target } 'Unsafe ZIP'
    }
    Make-Package
    Expect-Failure { Prepare-Version $target $current } 'version'
    $start = [Diagnostics.ProcessStartInfo]::new(
        "$env:SystemRoot/System32/WindowsPowerShell/v1.0/powershell.exe",
        '-NoLogo -NoProfile -NonInteractive -WindowStyle Hidden -Command "$ErrorActionPreference=''Stop''; & ([scriptblock]::Create($env:NOTEX_INSTALL_SCRIPT))"')
    $start.UseShellExecute = $false
    $start.CreateNoWindow = $true
    $start.WorkingDirectory = $fixture
    $start.EnvironmentVariables['NOTEX_INSTALL_SCRIPT'] = [IO.File]::ReadAllText($scriptFile)
    $start.RedirectStandardError = $true
    $process = [Diagnostics.Process]::Start($start)
    $details = $process.StandardError.ReadToEnd()
    $process.WaitForExit()
    if ($process.ExitCode) { throw "Verification from pwsh failed: $details" }
    if ((Text "$new/ready") -cne "NoteX/2:$target" -or [IO.Directory]::Exists($work)) { throw 'Activation' }
    $null = Check-Inventory $old $current
    $null = Check-Inventory $new $target
    Expect-Failure { Clean-Old $target } 'confirmed'
    $null = Check-Inventory $old $current
    Write-Record "$new/confirmed" "NoteX/2:$target"
    $locked = [IO.File]::OpenRead("$old/NoteX.exe")
    try { Expect-Failure { Clean-Old $target } 'Delete|process|процесс' } finally { $locked.Dispose() }
    Clean-Old $target
    if ((Text "$root/data/settings.ini") -cne 'keep' -or (Text "$old/user.txt") -cne 'untouched' -or
        [IO.File]::Exists("$old/NoteX.exe")) { throw 'Unexpected changes' }
} finally {
    $signer.Dispose()
    Pop-Location
}
if ((Split-Path $fixture) -eq (Resolve-Path $TestRoot).Path) {
    Remove-Item -LiteralPath $fixture -Recurse -Force
}
