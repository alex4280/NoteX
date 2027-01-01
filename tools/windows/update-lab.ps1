#requires -Version 7.0
param([Parameter(Mandatory)][string]$Build, [switch]$Keys)
$ErrorActionPreference = 'Stop'
$lab = "$Build/update-fixtures"
$public = "$lab/update-key.xml"
$private = "$lab/local.pem"
$rsa = [Security.Cryptography.RSA]::Create(3072)
try {
    if ($Keys) {
        $null = [IO.Directory]::CreateDirectory($lab)
        if ([IO.File]::Exists($private)) {
            $rsa.ImportFromPem([IO.File]::ReadAllText($private))
        } else {
            [IO.File]::WriteAllText($private,$rsa.ExportRSAPrivateKeyPem())
        }
        [IO.File]::WriteAllText($public,$rsa.ToXmlString($false))
        return
    }
    $rsa.ImportFromPem([IO.File]::ReadAllText($private))
    if ($rsa.ToXmlString($false) -cne [IO.File]::ReadAllText($public)) { throw 'Тестовый ключ изменился.' }
    $output = "$Build/update-lab"
    $null = [IO.Directory]::CreateDirectory($output)
    foreach ($number in '0.1.4','0.1.5') {
        $package = "$lab/$number/packages"
        $archive = "NoteX-$number-windows-x64.zip"
        $raw = [Text.Encoding]::UTF8.GetBytes((@{
            repository='alex4280/NoteX'; version=$number; archive=$archive
            sha256=(Get-FileHash -LiteralPath "$package/$archive").Hash
        } | ConvertTo-Json -Compress))
        [IO.File]::WriteAllBytes("$package/update.json",$raw)
        [IO.File]::WriteAllBytes("$package/update.sig",$rsa.SignData($raw,
            [Security.Cryptography.HashAlgorithmName]::SHA256,[Security.Cryptography.RSASignaturePadding]::Pkcs1))
    }
    [IO.File]::Copy("$PSScriptRoot/update-server.py","$output/server.py",$true)
    foreach ($mode in 'auto','manual','reset') {
        $cmd = "@echo off" + [Environment]::NewLine + 'cd /d "%~dp0"' + [Environment]::NewLine +
            'start "" pythonw.exe server.py ' + $mode
        [IO.File]::WriteAllText("$output/$mode.cmd",$cmd)
    }
    & python "$output/server.py" init
    if ($LASTEXITCODE) { throw 'Не удалось подготовить стенд.' }
} finally { $rsa.Dispose() }
