#requires -Version 7.0
[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidatePattern('^(0|[1-9]\d{0,3})\.(0|[1-9]\d{0,3})\.(0|[1-9]\d{0,3})$')][string]$Version,
    [Parameter(Mandatory)][ValidatePattern('[а-яА-ЯёЁ]')][string]$Changes,
    [string]$PublicTree = '.'
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path "$PSScriptRoot/../..").Path
$public = (Resolve-Path -LiteralPath $PublicTree).Path
$repo = 'alex4280/NoteX'
$url = "https://github.com/$repo.git"
$api = "https://api.github.com/repos/$repo"
$tag = "v$Version"
$build = "$root/build/windows-msvc"
$out = "$build/packages"
$archive = "NoteX-$Version-windows-x64.zip"
$exe = "$build/Release/NoteX.exe"
function Invoke-Git {
    $result = & git @args
    if ($LASTEXITCODE) { throw "Git завершился с кодом $LASTEXITCODE" }
    $result
}
function Invoke-ReleaseApi($method,$path,$data) {
    $options = @{Headers=$headers;Method=$method;Uri=("$api/$path".TrimEnd("/"));MaximumRedirection=0}
    if ($data) {
        $options.Body = [Text.Encoding]::UTF8.GetBytes(($data | ConvertTo-Json))
        $options.ContentType = 'application/json; charset=utf-8'
    }
    Invoke-RestMethod @options
}
function Assert-Clean($dir) {
    if (Invoke-Git -C $dir status --porcelain) { throw "Сначала проверьте изменения в $dir" }
}
function Assert-PublicCode {
    $commit = Invoke-Git -C $public rev-parse HEAD
    Invoke-Git diff --exit-code --quiet $commit HEAD '--' CMakeLists.txt CMakePresets.json cmake src tests resources/application tools/windows/package.ps1 tools/windows/publish.ps1
    Invoke-Git diff --exit-code --quiet --ignore-space-at-eol $commit HEAD '--' resources
}
Push-Location $root
try {
    if (Get-Process NoteX -ErrorAction SilentlyContinue | Where-Object Path -eq ([IO.Path]::GetFullPath($exe))) {
        throw 'Закройте NoteX из Release, сохранив документы.'
    }
    Assert-Clean $root
    Assert-Clean $public
    Assert-PublicCode
    Invoke-Git -C $public fetch --no-tags $url main
    Invoke-Git -C $public merge-base --is-ancestor FETCH_HEAD HEAD
    if ((Invoke-Git tag -l $tag) -or (Invoke-Git ls-remote $url "refs/tags/$tag")) { throw "Занят тег $tag" }
    $credential = "protocol=https`nhost=github.com`nusername=alex4280`n`n" | git credential fill
    if ($LASTEXITCODE) { throw 'Войдите в Git Credential Manager.' }
    $headers = @{ Authorization="Bearer $(($credential | ConvertFrom-StringData).password)"; Accept='application/vnd.github+json' }
    $credential = $null
    if (!(Invoke-ReleaseApi Get '' $null).permissions.push) { throw 'Нет прав публикации.' }
    foreach ($r in (Invoke-ReleaseApi Get 'releases?per_page=100' $null)) {
        if ($r.tag_name -eq $tag -or (!$r.draft -and !$r.prerelease -and
            $r.tag_name -match '^v(\d+\.\d+\.\d+)$' -and [version]$Matches[1] -ge [version]$Version)) {
            throw 'Выпуск уже существует или версия ниже опубликованной.'
        }
    }
    $publicKey = [IO.File]::ReadAllText("$root/resources/application/update-key.xml").Trim()
    $rsa = $null
    foreach ($cert in Get-ChildItem Cert:\CurrentUser\My -CodeSigningCert | Where-Object Subject -eq 'CN=NoteX Release Signing alex4280') {
        if ([Security.Cryptography.X509Certificates.RSACertificateExtensions]::GetRSAPublicKey($cert).ToXmlString($false) -ceq $publicKey) {
            $rsa = [Security.Cryptography.X509Certificates.RSACertificateExtensions]::GetRSAPrivateKey($cert)
            break
        }
    }
    if (!$rsa) { throw 'Закрытый ключ NoteX не найден.' }
    $sources = @()
    foreach ($module in 'qtbase','qtsvg') {
        $path = "$root/build/font-qt/$module-everywhere-src-6.8.3.tar.xz"
        $hash = (Get-FileHash $path).Hash
        if (!(Select-String -Path "$PSScriptRoot/qt/build-text-qt.ps1" -SimpleMatch "$module = '$hash'")) {
            throw 'Не совпадает SHA-256 исходников Qt.'
        }
        $sources += $path
    }
    $cmake = [IO.File]::ReadAllText("$root/CMakeLists.txt")
    if ($cmake -notmatch 'project\(NoteX VERSION (\d+\.\d+\.\d+) LANGUAGES CXX\)') { throw 'Нет версии.' }
    $old = $Matches[1]
    if ([version]$Version -lt [version]$old) { throw 'Понижение версии.' }
    if ($old -ne $Version) {
        [IO.File]::WriteAllText("$root/CMakeLists.txt",$cmake.Replace("project(NoteX VERSION $old ","project(NoteX VERSION $Version "))
    }
    $env:NOTEX_EXPECT_QT_TEXT_CONTRAST = '1'
    & "$PSScriptRoot/build.ps1" -Configuration Release -Test -Package
    if ($LASTEXITCODE) { throw 'Сборка или тесты не прошли.' }
    $sdk = "$root/build/font-qt/sdk"
    foreach ($module in 'Core','Gui','Widgets','Network','PrintSupport','Svg') {
        $name = "Qt6$module.dll"
        if ((Get-FileHash "$sdk/bin/$name").Hash -ne (Get-FileHash "$build/Release/$name").Hash) {
            throw "Нужна специальная сборка Qt для $name"
        }
    }
    $zipHash = (Get-FileHash "$out/$archive").Hash.ToLowerInvariant()
    $manifest = [ordered]@{repository=$repo;version=$Version;archive=$archive;sha256=$zipHash;changes=$Changes}
    $raw = [Text.Encoding]::UTF8.GetBytes(($manifest|ConvertTo-Json))
    $algorithm = [Security.Cryptography.HashAlgorithmName]::SHA256
    $padding = [Security.Cryptography.RSASignaturePadding]::Pkcs1
    $signature = $rsa.SignData($raw,$algorithm,$padding)
    if (!$rsa.VerifyData($raw,$signature,$algorithm,$padding)) { throw 'Ошибка подписи.' }
    [IO.File]::WriteAllBytes("$out/update.json",$raw)
    [IO.File]::WriteAllBytes("$out/update.sig",$signature)
    $assets = @("$out/$archive","$out/update.json","$out/update.sig") + $sources
    $sums = foreach ($file in $assets) {
        (Get-FileHash $file).Hash.ToLowerInvariant() + '  ' + [IO.Path]::GetFileName($file)
    }
    [IO.File]::WriteAllLines("$out/SHA256SUMS.txt",[string[]]$sums)
    $assets += "$out/SHA256SUMS.txt"
    if ($old -ne $Version) {
        Invoke-Git -c user.name=alex4280 -c user.email=230848576+alex4280@users.noreply.github.com commit -m "chore: выпустить NoteX $Version" '--' CMakeLists.txt
        if ($public -ne $root) { Invoke-Git -C $public -c user.name=alex4280 -c user.email=230848576+alex4280@users.noreply.github.com cherry-pick (Invoke-Git rev-parse HEAD) }
    }
    Assert-Clean $root
    Assert-Clean $public
    Assert-PublicCode
    $sha = Invoke-Git -C $public rev-parse HEAD
    Invoke-Git -C $public -c user.name=alex4280 -c user.email=230848576+alex4280@users.noreply.github.com tag -a $tag -m "NoteX $Version" $sha
    Invoke-Git -C $public push --atomic $url 'HEAD:refs/heads/main' "refs/tags/$tag"
    $body = @"
$Changes

---

Для Windows 10 (1809 и выше) и Windows 11 x64. Скачайте $archive, распакуйте целиком в новую папку с правом записи и запустите NoteX.exe. Устанавливать Qt и Visual Studio не нужно.

Версия открывается по F1, проверка обновлений по F6. Перед обновлением сохраните документы. Для старой версии оставьте её папку отдельно.

Qt 6.8.3 распространяется по LGPLv3. Условия в NoteX-LICENSES.txt. Исходные архивы Qt приложены ниже, [патчи и сборка](https://github.com/$repo/tree/$tag/tools/windows/qt) находятся в теге.
"@
    $release = Invoke-ReleaseApi Post 'releases' @{tag_name=$tag;target_commitish=$sha;name="NoteX $Version";body=$body;draft=$true;prerelease=$false}
    foreach ($file in $assets) {
        $name = [IO.Path]::GetFileName($file)
        $upload = "https://uploads.github.com/repos/$repo/releases/$($release.id)/assets?name=$name"
        $asset = Invoke-RestMethod -Headers $headers -Method Post -Uri $upload -InFile $file -ContentType 'application/octet-stream' -MaximumRedirection 0
        if ($asset.state -ne 'uploaded' -or $asset.digest -ne "sha256:$((Get-FileHash $file).Hash)") {
            throw "Проверьте файл $name в черновике."
        }
        Write-Output "Проверен $name"
    }
    $published = Invoke-ReleaseApi Patch "releases/$($release.id)" @{draft=$false;make_latest='true'}
    $published.html_url
} finally {
    if ($rsa) { $rsa.Dispose() }
    $headers = $null
    Pop-Location
}
