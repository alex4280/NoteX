#requires -Version 7.0
# Собирает совместимый Qt SDK с переключаемым сглаживанием текста.
param(
    [Parameter(Mandatory)]
    [ValidateSet('Debug', 'Release')]
    [string]$Configuration,
    [Parameter(Mandatory)]
    [int]$Parallel,
    [switch]$SourcesOnly
)

$ErrorActionPreference = 'Stop'
$repository = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../../..')).Path
$root = (New-Item -ItemType Directory -Force -Path (Join-Path $repository 'build/font-qt')).FullName
$sdk = Join-Path $root 'sdk'
$archiveBase = 'https://download.qt.io/archive/qt/6.8/6.8.3/submodules'
$checksums = @{
    qtbase = '56001b905601bb9023d399f3ba780d7fa940f3e4861e496a7c490331f49e0b80'
    qtsvg = '35eb516460f00f264eb504baa253432384351cf23fb9980a5857190e8deef438'
}
$source = @{}

foreach ($module in @('qtbase', 'qtsvg')) {
    $folder = "$module-everywhere-src-6.8.3"
    $archiveName = "$folder.tar.xz"
    $archive = Join-Path $root $archiveName
    if (!(Test-Path -LiteralPath $archive)) {
        $temporary = "$archive.download"
        & curl.exe --fail --location --silent --show-error --retry 2 --output $temporary "$archiveBase/$archiveName"
        if ($LASTEXITCODE) { throw "Не удалось получить архив $archiveName." }
        if ((Get-FileHash -LiteralPath $temporary).Hash -ne $checksums[$module]) {
            throw "Контрольная сумма скачанного архива $archiveName не совпадает."
        }
        Move-Item -LiteralPath $temporary -Destination $archive
    }
    if ((Get-FileHash -LiteralPath $archive).Hash -ne $checksums[$module]) {
        throw "Контрольная сумма архива $archive не совпадает."
    }

    $source[$module] = Join-Path $root $folder
    $marker = Join-Path $source[$module] '.notex-extracted'
    if (!(Test-Path -LiteralPath $marker)) {
        & cmake -E chdir $root cmake -E tar xf $archive
        if ($LASTEXITCODE) { throw "Не удалось распаковать архив $archiveName." }
        New-Item -ItemType File -Path $marker | Out-Null
    }
}

$qtBaseDirectory = '--directory=build/font-qt/qtbase-everywhere-src-6.8.3'
$rasterPatch = 'qtbase-6.8.3-gray-text-raster.patch'
$windowsModesPatch = 'qtbase-6.8.3-windows-text-modes.patch'
$layoutPatch = 'qtbase-6.8.3-incremental-layout.patch'
$lazyBlocksPatch = 'qtbase-6.8.3-lazy-blocks.patch'
& git -C $repository apply --reverse --check $qtBaseDirectory (Join-Path $PSScriptRoot $windowsModesPatch) 2>$null
$windowsModesApplied = !$LASTEXITCODE
foreach ($name in @('qtbase-6.8.3-text-contrast.patch', 'qtbase-6.8.3-text-blending.patch',
                     $rasterPatch, $windowsModesPatch, $layoutPatch, $lazyBlocksPatch)) {
    # Следующая поправка меняет часть строк растеризации, поэтому обратная
    # проверка более ранней поправки на уже подготовленных исходниках не пройдёт.
    if ($windowsModesApplied -and
        $name -notin @('qtbase-6.8.3-text-blending.patch', $layoutPatch, $lazyBlocksPatch)) { continue }
    if ($name -eq 'qtbase-6.8.3-text-contrast.patch') {
        # Более поздняя поправка уже содержит эту основу, но меняет те же строки.
        & git -C $repository apply --reverse --check $qtBaseDirectory (Join-Path $PSScriptRoot $rasterPatch) 2>$null
        if (!$LASTEXITCODE) { continue }
    }
    $patch = Join-Path $PSScriptRoot $name
    & git -C $repository apply --reverse --check $qtBaseDirectory $patch 2>$null
    if ($LASTEXITCODE) {
        if ($name -eq 'qtbase-6.8.3-text-blending.patch') {
            # Предыдущая сборка меняла только этот файл. Хэш сохраняет ручные правки.
            $drawHelper = 'src/gui/painting/qdrawhelper.cpp'
            $prepared = Join-Path $source.qtbase $drawHelper
            $previousHash = '0C09FBEC8A8FC3E3C223D7467C951EB208F576252F56701E6DB8AB254251D379'
            if ((Get-FileHash -LiteralPath $prepared).Hash -eq $previousHash) {
                $archive = Join-Path $root 'qtbase-everywhere-src-6.8.3.tar.xz'
                & cmake -E chdir $root cmake -E tar xf $archive "qtbase-everywhere-src-6.8.3/$drawHelper"
                if ($LASTEXITCODE) { throw 'Не удалось подготовить файл смешивания Qt к обновлению.' }
            }
        }
        & git -C $repository apply $qtBaseDirectory $patch
        if ($LASTEXITCODE) { throw "Не удалось применить $name к Qt 6.8.3." }
    }
}

if ($SourcesOnly) {
    Write-Output "Исходники Qt 6.8.3 с патчами NoteX подготовлены в $root."
    return
}

function Invoke-QtCMake {
    param([string[]]$Arguments)
    & cmake @Arguments
    if ($LASTEXITCODE) { throw "CMake завершился с ошибкой при сборке Qt ($($Arguments[0]))." }
}

$options = @('-G', 'Ninja Multi-Config', '-DCMAKE_CONFIGURATION_TYPES=Release;Debug',
    "-DCMAKE_INSTALL_PREFIX=$sdk", '-DQT_BUILD_TESTS=OFF', '-DQT_BUILD_EXAMPLES=OFF',
    '-DQT_BUILD_BENCHMARKS=OFF', '-DQT_BUILD_MANUAL_TESTS=OFF')
$baseBuild = Join-Path $root 'base'
# MSVC запускает отладочные rcc и moc из bin/Debug, а их Qt DLL находятся в bin.
$env:PATH = (Join-Path $baseBuild 'bin') + ';' + (Join-Path $sdk 'bin') + ';' + $env:PATH
Invoke-QtCMake (@('-S', $source.qtbase, '-B', $baseBuild,
    '-DQT_FEATURE_system_freetype=OFF', '-DQT_FEATURE_system_harfbuzz=OFF',
    '-DINPUT_opengl=dynamic') + $options)
Invoke-QtCMake @('--build', $baseBuild, '--config', $Configuration, '--parallel', "$Parallel")
Invoke-QtCMake @('--install', $baseBuild, '--config', $Configuration)

$svgBuild = Join-Path $root 'svg'
Invoke-QtCMake (@('-S', $source.qtsvg, '-B', $svgBuild, "-DCMAKE_PREFIX_PATH=$sdk") + $options)
Invoke-QtCMake @('--build', $svgBuild, '--config', $Configuration, '--parallel', "$Parallel")
Invoke-QtCMake @('--install', $svgBuild, '--config', $Configuration)
Write-Output "Qt для NoteX ($Configuration) собран в $sdk."
