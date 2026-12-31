#requires -Version 7.0
param([string]$Build, [string]$Configuration, [string]$Version)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path "$PSScriptRoot/../..").Path
$base = "$root/build/font-qt/qtbase-everywhere-src-6.8.3"
$output = "$Build/packages"
$runtime = "$Build/$Configuration"
$files = Get-Content -LiteralPath "$Build/runtime/$Configuration/notex_runtime.files.txt"
if ($Configuration -ne 'Release') { throw 'Для распространения нужна Release.' }
& {
    $runtimeFiles = $files + 'NoteX-LICENSES.txt'
    . "$PSScriptRoot/../../resources/application/install.ps1"
    if (Compare-Object $files $runtimeFiles -CaseSensitive) {
        throw 'Состав поставки отличается от списка установщика.'
    }
}
if ((Get-Item "$runtime/NoteX.exe").VersionInfo.ProductVersion -ne $Version) { throw 'Неверная версия EXE.' }
[IO.Directory]::CreateDirectory($output) | Out-Null
$notice = "$output/NoteX-LICENSES.txt"
$lines = @(
    "NoteX $Version (Windows x64)"
    "Qt Base and Qt SVG 6.8.3, Copyright The Qt Company Ltd and contributors. LGPLv3."
    "Modified Qt Base (text rasterization and document layout). Qt DLL replacement and"
    "reverse engineering to debug modifications to the LGPL libraries are permitted."
    "Corresponding sources, build scripts and patches are available with this release:"
    "https://github.com/alex4280/NoteX/releases/tag/v$Version"
    "Microsoft Visual C++ Redistributable runtime. Copyright Microsoft Corporation."
    "Portions of this software are copyright (c) 2024 The FreeType Project (www.freetype.org). All rights reserved."
    "Inter: Copyright 2016 The Inter Project Authors (https://github.com/rsms/inter)"
    Get-Content "$root/resources/fonts/*-OFL.txt" -Raw
    foreach ($id in 'LGPL-3.0-only','GPL-3.0-only','FTL') {
        Get-Content -LiteralPath "$base/LICENSES/$id.txt" -Raw
    }
    'Third-party notices from Qt sources (including optional components)'
    foreach ($source in $base,"$root/build/font-qt/qtsvg-everywhere-src-6.8.3") {
        foreach ($json in Get-ChildItem "$source/src" -Recurse -Filter qt_attribution.json | Sort-Object FullName) {
            foreach ($entry in (Get-Content -LiteralPath $json.FullName -Raw | ConvertFrom-Json)) {
                $entry.Name
                $entry.Copyright
                $entry.License
                if ($entry.LicenseFile -or $entry.LicenseFiles) {
                    foreach ($name in @($entry.LicenseFile) + @($entry.LicenseFiles)) {
                        if ($name) { Get-Content -LiteralPath "$($json.DirectoryName)/$name" -Raw }
                    }
                } else {
                    Get-Content -LiteralPath "$base/LICENSES/$($entry.LicenseId).txt" -Raw
                }
            }
        }
    }
)
[IO.File]::WriteAllText($notice,($lines -join [Environment]::NewLine))
$hashes = [ordered]@{}
$archive = "$output/NoteX-$Version-windows-x64.zip"
$temporary = "$output/$([guid]::NewGuid()).zip"
$zip = [IO.Compression.ZipFile]::Open($temporary,[IO.Compression.ZipArchiveMode]::Create)
try {
    foreach ($name in $files + 'NoteX-LICENSES.txt') {
        $path = if ($name -eq 'NoteX-LICENSES.txt') { $notice } else { "$runtime/$name" }
        $hashes[$name] = (Get-FileHash -LiteralPath $path).Hash
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip,$path,$name) | Out-Null
    }
    $inventory = "$output/NoteX.files.json"
    [IO.File]::WriteAllText($inventory,(@{version=$Version;files=$hashes} | ConvertTo-Json))
    [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip,$inventory,'NoteX.files.json') | Out-Null
} finally { $zip.Dispose() }
[IO.File]::Move($temporary,$archive,$true)
