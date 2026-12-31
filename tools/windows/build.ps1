#requires -Version 7.0
# Сборка через CMake presets без IDE; окружение MSVC действует только в этом процессе.
[CmdletBinding()]
param(
    [ValidateSet('Debug', 'Release')]
    [string]$Configuration = 'Debug',
    [ValidateRange(1, 64)]
    [int]$Parallel = 4,
    [switch]$Test,
    [switch]$Package,
    [switch]$ConfigureOnly,
    [switch]$Fresh,
    [switch]$CleanFirst,
    [switch]$PrepareTextQt
)

$ErrorActionPreference = 'Stop'
function Test-NoteXMsvcEnvironment {
    $compiler = Get-Command cl.exe -ErrorAction SilentlyContinue
    if (!$compiler -or $env:VSCMD_ARG_TGT_ARCH -ne 'x64' -or !$env:INCLUDE -or !$env:LIB -or
            !$env:VCToolsInstallDir -or !$env:WindowsSdkDir -or !$env:WindowsSDKVersion -or
            !(Get-Command rc.exe -ErrorAction SilentlyContinue)) {
        return $false
    }
    $compilerPaths = @('bin/Hostx64/x64/cl.exe', 'bin/Hostx86/x64/cl.exe') |
        ForEach-Object { [IO.Path]::GetFullPath((Join-Path $env:VCToolsInstallDir $_)) }
    if ($compiler.Source -notin $compilerPaths) { return $false }
    $sdkVersion = $env:WindowsSDKVersion.TrimEnd('\')
    $sdkInclude = Join-Path $env:WindowsSdkDir ('Include/' + $sdkVersion)
    $sdkLib = Join-Path $env:WindowsSdkDir ('Lib/' + $sdkVersion)
    $requiredFiles = @{
        INCLUDE = @((Join-Path $env:VCToolsInstallDir 'include/vector'),
            (Join-Path $sdkInclude 'ucrt/corecrt.h'), (Join-Path $sdkInclude 'um/Windows.h'),
            (Join-Path $sdkInclude 'shared/guiddef.h'))
        LIB = @((Join-Path $env:VCToolsInstallDir 'lib/x64/msvcrt.lib'),
            (Join-Path $sdkLib 'um/x64/kernel32.lib'), (Join-Path $sdkLib 'ucrt/x64/ucrt.lib'))
    }
    foreach ($name in $requiredFiles.Keys) {
        try {
            $searchPaths = [Environment]::GetEnvironmentVariable($name, 'Process') -split ';' |
                Where-Object { $_.Trim() -ne '' } | ForEach-Object {
                    [IO.Path]::GetFullPath($_.Trim().Trim('"')).TrimEnd([char[]]'\/')
                }
        }
        catch { return $false }
        foreach ($path in $requiredFiles[$name]) {
            if (!(Test-Path -LiteralPath $path -PathType Leaf) -or
                    [IO.Path]::GetDirectoryName([IO.Path]::GetFullPath($path)) -notin $searchPaths) {
                return $false
            }
        }
    }
    return $true
}
$repositoryRoot = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../..')).Path
$environmentNames = @('PATH', 'INCLUDE', 'LIB', 'LIBPATH', 'VCINSTALLDIR',
    'VCToolsInstallDir', 'VSINSTALLDIR', 'WindowsSdkDir', 'WindowsSDKVersion',
    'UCRTVersion', 'UniversalCRTSdkDir', 'VSCMD_ARG_TGT_ARCH', 'VSCMD_ARG_HOST_ARCH', 'VSLANG')
$savedEnvironment = @{}
foreach ($name in $environmentNames) {
    $savedEnvironment[$name] = [Environment]::GetEnvironmentVariable($name, 'Process')
}

Push-Location -LiteralPath $repositoryRoot
try {
    if ($ConfigureOnly -and ($Test -or $CleanFirst)) {
        throw 'ConfigureOnly нельзя сочетать с Test или CleanFirst.'
    }
    $setupPath = $env:NOTEX_MSVC_SETUP
    $environmentReady = Test-NoteXMsvcEnvironment
    if ($setupPath -or !$environmentReady) {
        if (!$setupPath) {
            # Locator доступен и в самостоятельном пакете C++ Build Tools.
            $locator = Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) `
                'Microsoft Visual Studio/Installer/vswhere.exe'
            if (!(Test-Path -LiteralPath $locator)) {
                throw 'Не найдены инструменты MSVC. Укажите vcvars64.bat через NOTEX_MSVC_SETUP.'
            }
            $installation = & $locator -latest -products '*' `
                -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
            if (!$installation) { throw 'Установите инструменты MSVC C++ x64 и Windows SDK.' }
            $setupPath = Join-Path $installation 'VC/Auxiliary/Build/vcvars64.bat'
        }
        $setupPath = (Resolve-Path -LiteralPath $setupPath).Path
        $setupStart = [Diagnostics.ProcessStartInfo]::new()
        $setupStart.FileName = $env:COMSPEC
        $setupStart.Arguments = '/d /s /c ""' + $setupPath + '" >nul && set"'
        $setupStart.UseShellExecute = $false
        $setupStart.CreateNoWindow = $true
        $setupStart.RedirectStandardOutput = $true
        $setupStart.RedirectStandardError = $true
        $setupProcess = [Diagnostics.Process]::new()
        $setupProcess.StartInfo = $setupStart
        try {
            $null = $setupProcess.Start()
            $outputTask = $setupProcess.StandardOutput.ReadToEndAsync()
            $errorTask = $setupProcess.StandardError.ReadToEndAsync()
            $setupProcess.WaitForExit()
            $environmentText = $outputTask.GetAwaiter().GetResult()
            $setupError = $errorTask.GetAwaiter().GetResult()
            if ($setupProcess.ExitCode -ne 0) { throw ('Не удалось подготовить MSVC: ' + $setupError) }
            $environmentLines = $environmentText -split "`r?`n"
        }
        finally { $setupProcess.Dispose() }
        foreach ($line in $environmentLines) {
            $separator = $line.IndexOf('=')
            if ($separator -gt 0) {
                $name = $line.Substring(0, $separator)
                if ($name -in $environmentNames) {
                    [Environment]::SetEnvironmentVariable($name, $line.Substring($separator + 1), 'Process')
                }
            }
        }
    }
    if (!(Test-NoteXMsvcEnvironment)) {
        throw 'Окружение MSVC x64 и Windows SDK не готово. Проверьте NOTEX_MSVC_SETUP и установку инструментов.'
    }

    if ($PrepareTextQt) {
        & (Join-Path $PSScriptRoot 'qt/build-text-qt.ps1') -Configuration $Configuration -Parallel $Parallel
        return
    }

    # Общие build/test presets используют этот каталог даже при локальном override binaryDir.
    $configurePreset = if (Test-Path -LiteralPath 'CMakeUserPresets.json') {
        'windows-msvc-local'
    } else {
        'windows-msvc'
    }
    $configureArguments = @('--preset', $configurePreset,
        '-B', (Join-Path $repositoryRoot 'build/windows-msvc'))
    if ($Test) { $configureArguments += '-DBUILD_TESTING=ON' }
    if ($Fresh) { $configureArguments += '--fresh' }
    & cmake @configureArguments
    if ($LASTEXITCODE -ne 0) { throw 'Конфигурация CMake завершилась ошибкой.' }
    if (!$ConfigureOnly) {
        $preset = 'windows-' + $Configuration.ToLowerInvariant()
        $buildArguments = @('--build', '--preset', $preset, '--parallel', $Parallel)
        if ($CleanFirst) { $buildArguments += '--clean-first' }
        & cmake @buildArguments
        if ($LASTEXITCODE -ne 0) { throw 'Сборка NoteX завершилась ошибкой.' }
        if ($Test) {
            & ctest --preset $preset --output-on-failure
            if ($LASTEXITCODE -ne 0) { throw 'Проверки NoteX завершились ошибкой.' }
        }
        if ($Package) {
            & cmake --build --preset $preset --target notex_package
            if ($LASTEXITCODE -ne 0) { throw 'Ошибка упаковки NoteX.' }
        }
    }
}
finally {
    foreach ($name in $environmentNames) {
        if ($null -eq $savedEnvironment[$name]) {
            Remove-Item -LiteralPath ('Env:' + $name) -ErrorAction SilentlyContinue
        }
        else {
            [Environment]::SetEnvironmentVariable($name, $savedEnvironment[$name], 'Process')
        }
    }
    Pop-Location
}
