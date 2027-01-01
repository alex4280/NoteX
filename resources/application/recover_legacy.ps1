# Recovery only for the last two replacements of a NoteX/1 transaction.
$ErrorActionPreference = 'Stop'
$env:PSModulePath = "$PSHOME\Modules"
$root = (Get-Location).ProviderPath
$work = "$root\.notex-update"
function Plain($p) {
    if ([IO.File]::GetAttributes($p) -band [IO.FileAttributes]::ReparsePoint) { throw 'Reparse point' }
}
function Digest($p) {
    Plain $p
    (Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash
}
Plain $work
Plain "$work\NoteX.transaction"
if ([IO.File]::ReadAllText("$work\NoteX.transaction") -cne 'NoteX/1') { throw 'Foreign operation' }
$lock = [IO.File]::Open("$work\lock",'OpenOrCreate','ReadWrite','None')
try {
    Plain "$work\journal"
    $records = [IO.File]::ReadAllText("$work\journal") | ConvertFrom-Json
    $files = @('Qt6Core.dll','Qt6Gui.dll','Qt6Network.dll','Qt6PrintSupport.dll','Qt6Svg.dll',
        'Qt6Widgets.dll','iconengines/qsvgicon.dll','imageformats/qico.dll','imageformats/qsvg.dll',
        'platforms/qwindows.dll','tls/qschannelbackend.dll','msvcp140.dll','msvcp140_1.dll',
        'msvcp140_2.dll','vcruntime140.dll','vcruntime140_1.dll','NoteX-LICENSES.txt','NoteX.exe','NoteX.files.json')
    $parent = Get-Process -Id ([int]$env:NOTEX_PARENT) -ErrorAction SilentlyContinue
    if ($parent -and !$parent.WaitForExit(30000)) { throw 'Parent running' }
    foreach ($name in $files) {
        $dst = "$root\$name"
        Plain ([IO.Path]::GetDirectoryName($dst))
        $hash = Digest $dst
        if ($hash -eq $records.$name.old) { continue }
        $i = [array]::IndexOf($files,$name)
        if ($hash -ne $records.$name.new -or (Digest "$work\old$i") -ne $records.$name.old) {
            throw 'Unexpected content'
        }
        [IO.File]::Replace("$work\old$i",$dst,"$work\undo$i")
    }
    [IO.File]::Delete("$work\journal")
    [IO.File]::WriteAllText("$work\failed",'1')
    foreach ($i in 0..($files.Count-1)) {
        foreach ($prefix in 'old','new','replaced','undo') {
            $p = "$work\$prefix$i"
            if ([IO.File]::Exists($p) -and (Digest $p) -in $records.($files[$i]).old,$records.($files[$i]).new) {
                [IO.File]::Delete($p)
            }
        }
    }
} finally { $lock.Dispose() }
$start = [Diagnostics.ProcessStartInfo]::new("$root\NoteX.exe",$env:NOTEX_ARGUMENTS)
$start.UseShellExecute = $false
$start.WorkingDirectory = $env:NOTEX_CWD
$null = [Diagnostics.Process]::Start($start)
