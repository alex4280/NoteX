#requires -Version 7.0
# Выполняет настоящий try/finally захвата с подменой экрана, процесса и ввода.
# Реальные окна и состояние мыши не затрагиваются, Pester не требуется.
param([string]$CaptureScript = (Join-Path $PSScriptRoot '../../tools/windows/capture_notex_window.ps1'))

$ErrorActionPreference = 'Stop'
$repositoryRoot = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../..')).Path
$tokens = $null
$parseErrors = $null
$ast = [System.Management.Automation.Language.Parser]::ParseFile(
    (Resolve-Path -LiteralPath $CaptureScript).Path,
    [ref]$tokens, [ref]$parseErrors)
if ($parseErrors) { throw ($parseErrors.Message -join "`n") }
$captureTry = @($ast.FindAll({
    param($node)
    $node -is [System.Management.Automation.Language.TryStatementAst] -and
        $node.Finally.Extent.Text -match 'Stop-Process'
}, $true))
if ($captureTry.Count -ne 1) { throw 'Не найден единственный try/finally управления процессом.' }
$capture = [scriptblock]::Create($captureTry[0].Extent.Text)

Add-Type @'
using System;
using System.Collections.Generic;
public static class NoteXCaptureNative {
    public struct RECT { public int Left, Top, Right, Bottom; }
    public struct POINT { public int X, Y; }
    public struct MONITORINFO { public int Size; public RECT Monitor, Work; public int Flags; }
    public static readonly List<uint> MouseEvents = new List<uint>();
    public static int CursorX, CursorY, PressX, PressY;
    public static IntPtr SetThreadDpiAwarenessContext(IntPtr c) { return (IntPtr)1; }
    public static bool GetCursorPos(out POINT p) { p = new POINT(); return false; }
    public static IntPtr MonitorFromWindow(IntPtr h, uint f) { return (IntPtr)1; }
    public static bool GetMonitorInfo(IntPtr h, ref MONITORINFO m) {
        m.Work = new RECT { Right = 2000, Bottom = 1400 }; return true;
    }
    public static bool GetWindowRect(IntPtr h, out RECT r) {
        r = new RECT { Right = 1000, Bottom = 700 }; return true;
    }
    public static bool ShowWindow(IntPtr h, int c) { return true; }
    public static bool SetWindowPos(IntPtr h, IntPtr a, int x, int y, int w, int d, uint f) {
        return true;
    }
    public static bool SetForegroundWindow(IntPtr h) { return true; }
    public static bool SetCursorPos(int x, int y) { CursorX = x; CursorY = y; return true; }
    public static void mouse_event(uint f, uint x, uint y, uint d, UIntPtr i) {
        if (f == 2) { PressX = CursorX; PressY = CursorY; }
        MouseEvents.Add(f);
    }
}
'@

function Start-Sleep {
    param($Milliseconds)
    if ($Milliseconds -eq 40 -and $case.PressMoves) { $script:pattern.Current.Value = 1 }
    if ($Milliseconds -eq 300 -and !$case.NoChange) { $script:pattern.Current.Value = 99 }
}
function New-Item { param($ItemType, $Path) }
function Get-ScrollDragTarget {
    param($Handle)
    if ($case.NoBar) { throw 'No scrollbar' }
    $script:pattern = [pscustomobject]@{ Current = [pscustomobject]@{ Value = 0 } }
    return [pscustomobject]@{ X = $targetX; Y = $targetY; EndY = $targetY + 30;
        Pattern = $script:pattern; Before = 0 }
}
function Save-ScreenRegion {
    param($Left, $Top, $Width, $Height, $Path)
    if ($script:failAt -and [IO.Path]::GetFileName($Path) -eq $script:failAt) {
        throw 'Simulated frame write failure'
    }
}
function Stop-Process {
    param($Id)
    $events = [NoteXCaptureNative]::MouseEvents
    if ($events.Count -gt 0 -and $events[$events.Count - 1] -ne 4) {
        throw 'Процесс завершается до отпускания кнопки мыши.'
    }
    $script:stopped = $true
    $process.HasExited = $true
}

foreach ($case in @(
    @{ Drag = $false; FailAt = ''; Events = '' },
    @{ Drag = $true; FailAt = ''; Events = '2,4' },
    @{ Drag = $true; FailAt = 'frame-00.png'; Events = '' },
    @{ Drag = $true; FailAt = 'frame-01.png'; Events = '2,4' },
    @{ Drag = $true; FailAt = 'frame-final.png'; Events = '2,4' },
    @{ Drag = $true; NoBar = $true; Error = 'No scrollbar'; Events = '' },
    @{ Drag = $true; NoChange = $true; Error = 'Перетаскивание не изменило прокрутку.'; Events = '2,4' },
    @{ Drag = $true; PressMoves = $true;
       Error = 'Нажатие изменило прокрутку: выбранная точка не является ползунком.'; Events = '2,4' },
    @{ Drag = $true; TargetX = 1350; TargetY = 322; Events = '2,4' }
)) {
    [NoteXCaptureNative]::MouseEvents.Clear()
    $Drag = $case.Drag
    $script:failAt = $case.FailAt
    $script:stopped = $false
    $mouseIsDown = $false
    $oldDpiContext = [IntPtr]::Zero
    $oldCursor = New-Object NoteXCaptureNative+POINT
    $cursorWasRead = $false
    $targetX = if ($case.TargetX) { $case.TargetX } else { 900 }
    $targetY = if ($case.TargetY) { $case.TargetY } else { 215 }
    $outputDirectory = Join-Path $repositoryRoot 'build/diagnostics/capture-cleanup-test'
    $OutputPath = Join-Path $outputDirectory 'notex-window.png'
    $process = [pscustomobject]@{ MainWindowHandle = [IntPtr]1; HasExited = $false; Id = 42 }
    $process | Add-Member ScriptMethod Refresh {}
    $process | Add-Member ScriptMethod WaitForExit {}
    $failure = ''
    try { $null = & $capture }
    catch { $failure = $_.Exception.Message }
    $expectedFailure = if ($case.FailAt) { 'Simulated frame write failure' } elseif ($case.Error) { $case.Error } else { '' }
    if ($failure -ne $expectedFailure -or !$script:stopped -or
        ([NoteXCaptureNative]::MouseEvents -join ',') -ne $case.Events) {
        throw "Нарушена очистка Drag=$Drag FailAt=$script:failAt : $failure"
    }
    if ($case.Events -eq '2,4' -and
            ([NoteXCaptureNative]::PressX -ne $targetX -or [NoteXCaptureNative]::PressY -ne $targetY)) {
        throw 'Нажатие должно использовать измеренное положение ползунка без фиксированных отступов.'
    }
}

# Проверяем настоящий поиск ползунка на независимых растровых образцах разных масштабов.
Add-Type -AssemblyName System.Drawing
$finder = $ast.Find({ param($node)
    $node -is [System.Management.Automation.Language.FunctionDefinitionAst] -and
        $node.Name -eq 'Find-ThumbCenter'
}, $true)
. ([scriptblock]::Create($finder.Extent.Text))
foreach ($scale in @(1, 1.25, 1.5, 2)) {
    $bitmap = [System.Drawing.Bitmap]::new([int](14 * $scale), [int](140 * $scale))
    $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
    try {
        $graphics.Clear([System.Drawing.Color]::White)
        $left = [int][Math]::Floor($bitmap.Width / 2) - 1
        $top = [int](17 * $scale)
        $length = [int](32 * $scale)
        $graphics.FillRectangle([System.Drawing.Brushes]::Gray, $left, $top, 3, $length)
        $graphics.FillRectangle([System.Drawing.Brushes]::Black, $left, 2, 3, 5)
        $center = Find-ThumbCenter $bitmap
        if ($center.Y -ne $top + [int][Math]::Floor($length / 2)) { throw "Неверный центр при масштабе $scale" }
        $graphics.Clear([System.Drawing.Color]::White)
        $rejected = $false
        try { $null = Find-ThumbCenter $bitmap } catch { $rejected = $true }
        if (!$rejected) { throw 'Однородный фон не должен считаться ползунком.' }
    }
    finally { $graphics.Dispose(); $bitmap.Dispose() }
}
Write-Output 'Capture: 9 input/cleanup scenarios and 8 image checks passed (no real input).'
