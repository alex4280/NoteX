#requires -Version 7.0
param([string]$TestRoot)
$ErrorActionPreference = 'Stop'
$fixture = [IO.Directory]::CreateDirectory("$TestRoot/обновление с пробелами $([guid]::NewGuid())").FullName
$scriptFile = (Resolve-Path "$PSScriptRoot/../../resources/application/install.ps1").Path
$env:NOTEX_MODE = 'verify'
$env:NOTEX_CURRENT = '0.1.9'
$env:NOTEX_TARGET = '0.1.10'
$signer = [Security.Cryptography.RSA]::Create(2048)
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
    function Reset-Staging {
        foreach ($i in 0..($all.Count-1)) {
            foreach ($prefix in 'old','new','replaced','undo') {
                [IO.File]::Delete("$work/$prefix$i")
            }
        }
        [IO.File]::Delete("$work/ack")
    }
    [IO.Directory]::CreateDirectory($work) | Out-Null
    [IO.Directory]::CreateDirectory("$root/data") | Out-Null
    [IO.File]::WriteAllText("$root/data/settings.ini",'keep')
    [IO.File]::WriteAllText("$root/my notes.txt",'keep')
    [IO.File]::WriteAllText("$work/NoteX.transaction",'NoteX/1')
    foreach ($number in $env:NOTEX_CURRENT,$target) {
        $folder = if ($number -eq $target) { "$root/next" } else { $root }
        $map = @{}
        foreach ($name in $files) {
            $path = "$folder/$name"
            [IO.Directory]::CreateDirectory((Split-Path $path)) | Out-Null
            [IO.File]::WriteAllText($path,"$number $name")
            $map[$name] = Hash $path
        }
        [IO.File]::WriteAllText("$folder/$list",(@{version=$number;files=$map} | ConvertTo-Json))
    }
    Make-Package
    Check-Archive
    $encoded = [Convert]::ToBase64String([Text.Encoding]::Unicode.GetBytes([IO.File]::ReadAllText($scriptFile)))
    if ($encoded.Length -gt 31000) { throw 'Windows command line too long' }
    & "$env:SystemRoot/System32/WindowsPowerShell/v1.0/powershell.exe" -NoProfile -NonInteractive -EncodedCommand $encoded
    if ($LASTEXITCODE) { throw 'Windows PowerShell failed' }
    # Unlike a direct call from pwsh, QProcess inherits the PowerShell 7 module path unchanged.
    $start = [Diagnostics.ProcessStartInfo]::new(
        "$env:SystemRoot/System32/WindowsPowerShell/v1.0/powershell.exe",
        "-NoLogo -NoProfile -NonInteractive -WindowStyle Hidden -EncodedCommand $encoded")
    $start.UseShellExecute = $false
    $start.CreateNoWindow = $true
    $start.WorkingDirectory = $fixture
    $start.RedirectStandardError = $true
    $process = [Diagnostics.Process]::Start($start)
    $details = $process.StandardError.ReadToEnd()
    $process.WaitForExit()
    if ($process.ExitCode) { throw "Verification from pwsh failed: $details" }
    [IO.File]::WriteAllBytes("$work/update.sig",[byte[]]::new(256))
    Expect-Failure { Check-Archive } 'signature'
    Sign-Package
    [IO.File]::WriteAllText("$work/package.zip",'broken')
    Expect-Failure { Check-Archive } 'digest'
    Sign-Package
    Expect-Failure { Check-Archive } 'OpenRead'
    foreach ($bad in '../data/settings.ini','C:/x','NoteX.exe','DATA/x','imageformats\..\bad') {
        Make-Package $bad
        Expect-Failure { Check-Archive } 'Unsafe ZIP'
    }
    Make-Package
    $mode = 'apply'
    # Lock a late destination. The first file must already have been replaced.
    $lock = [IO.File]::OpenRead("$root/NoteX.exe")
    try { Expect-Failure { Apply-Update } 'Replace' } finally { $lock.Dispose() }
    if ((Hash "$root/Qt6Core.dll") -ne (Hash "$root/next/Qt6Core.dll")) { throw 'No partial update' }
    Rollback
    Check-Inventory "$root/$list" $env:NOTEX_CURRENT
    Reset-Staging
    [IO.File]::SetAttributes("$root/Qt6Core.dll",'ReadOnly')
    try { Expect-Failure { Apply-Update } 'Read-only' }
    finally { [IO.File]::SetAttributes("$root/Qt6Core.dll",'Normal') }
    Rollback
    Check-Inventory "$root/$list" $env:NOTEX_CURRENT
    Reset-Staging
    # Exit the isolated child at the restart boundary, leave its journal on disk.
    $env:NOTEX_TEST_HELPER = $scriptFile
    $child = '. $env:NOTEX_TEST_HELPER; $mode="apply"; function Launch { exit 26 }; Apply-Update'
    & "$env:SystemRoot/System32/WindowsPowerShell/v1.0/powershell.exe" -NoProfile -NonInteractive -Command $child
    if ($LASTEXITCODE -ne 26 -or ![IO.File]::Exists($journal)) { throw 'No interrupted transaction' }
    Check-Inventory "$root/$list" $target
    Rollback
    Check-Inventory "$root/$list" $env:NOTEX_CURRENT
    Reset-Staging
    function Launch { throw 'Simulated startup failure' }
    Expect-Failure { Apply-Update } 'Simulated'
    # Only the durable journal survives the interrupted transaction.
    Rollback
    Rollback
    Check-Inventory "$root/$list" $env:NOTEX_CURRENT
    Reset-Staging
    function Launch { [IO.File]::WriteAllText("$work/ack",'1') }
    Apply-Update
    Check-Inventory "$root/$list" $target
    if ([IO.File]::Exists($journal) -or [IO.File]::ReadAllText("$root/data/settings.ini") -ne 'keep' -or
        [IO.File]::ReadAllText("$root/my notes.txt") -ne 'keep') { throw 'Unexpected changes' }
} finally {
    $signer.Dispose()
    Pop-Location
}
if ((Split-Path $fixture) -eq (Resolve-Path $TestRoot).Path) {
    Remove-Item -LiteralPath $fixture -Recurse -Force
}
