#requires -Version 7.0
param(
    [string]$Executable = "",
    [ValidateSet("Debug", "Release")]
    [string]$Configuration = "Debug",
    [string]$OutputPath = "",
    [string]$DocumentPath = "",
    [switch]$Drag
)

$ErrorActionPreference = "Stop"
$repositoryRoot = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot "../..")).Path
if (!$Executable) {
    $Executable = Join-Path $repositoryRoot ("build/windows-msvc/{0}/NoteX.exe" -f $Configuration)
}
if (!$OutputPath) {
    $OutputPath = Join-Path $repositoryRoot "build/diagnostics/window-capture/notex-window.png"
}
$outputDirectory = Split-Path -Parent ([IO.Path]::GetFullPath($OutputPath))
New-Item -ItemType Directory -Path $outputDirectory -Force | Out-Null
$Executable = (Resolve-Path -LiteralPath $Executable).Path
if ($DocumentPath) { $DocumentPath = (Resolve-Path -LiteralPath $DocumentPath).Path }

Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;
using System.Runtime.InteropServices;

public static class NoteXCaptureNative {
    [StructLayout(LayoutKind.Sequential)]
    public struct RECT { public int Left; public int Top; public int Right; public int Bottom; }
    [StructLayout(LayoutKind.Sequential)]
    public struct POINT { public int X; public int Y; }
    [StructLayout(LayoutKind.Sequential)]
    public struct MONITORINFO { public int Size; public RECT Monitor, Work; public int Flags; }

    [DllImport("user32.dll")]
    public static extern IntPtr SetThreadDpiAwarenessContext(IntPtr context);
    [DllImport("user32.dll")]
    public static extern bool GetCursorPos(out POINT point);
    [DllImport("user32.dll")]
    public static extern IntPtr MonitorFromWindow(IntPtr handle, uint flags);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    public static extern bool GetMonitorInfo(IntPtr monitor, ref MONITORINFO info);

    [DllImport("user32.dll")]
    public static extern bool GetWindowRect(IntPtr handle, out RECT rect);

    [DllImport("user32.dll")]
    public static extern bool SetForegroundWindow(IntPtr handle);

    [DllImport("user32.dll")]
    public static extern bool ShowWindow(IntPtr handle, int command);

    [DllImport("user32.dll")]
    public static extern bool SetWindowPos(IntPtr handle, IntPtr insertAfter, int x, int y,
                                           int width, int height, uint flags);

    [DllImport("user32.dll")]
    public static extern bool SetCursorPos(int x, int y);

    [DllImport("user32.dll")]
    public static extern void mouse_event(uint flags, uint x, uint y, uint data, UIntPtr extraInfo);
}
"@

function Save-ScreenRegion {
    param(
        [int]$Left,
        [int]$Top,
        [int]$Width,
        [int]$Height,
        [string]$Path
    )

    $bitmap = New-Object System.Drawing.Bitmap($Width, $Height)
    $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
    try {
        $graphics.CopyFromScreen($Left, $Top, 0, 0, $bitmap.Size)
        $bitmap.Save($Path, [System.Drawing.Imaging.ImageFormat]::Png)
    }
    finally {
        $graphics.Dispose()
        $bitmap.Dispose()
    }
}

# Ползунок рисуется самим Qt и не имеет отдельного UI Automation-элемента.
# Ищем его видимый участок внутри настоящей полосы, а не по отступам от окна.
function Find-ThumbCenter {
    param([System.Drawing.Bitmap]$Bitmap)
    $x = [int][Math]::Floor($Bitmap.Width / 2)
    $bestStart = -1
    $bestLength = 0
    $start = -1
    for ($y = 0; $y -le $Bitmap.Height; ++$y) {
        $ink = $y -lt $Bitmap.Height -and
            $Bitmap.GetPixel($x, $y).ToArgb() -ne $Bitmap.GetPixel(0, $y).ToArgb()
        if ($ink -and $start -lt 0) { $start = $y }
        if (!$ink -and $start -ge 0) {
            if ($y - $start -gt $bestLength) { $bestStart = $start; $bestLength = $y - $start }
            $start = -1
        }
    }
    if ($bestLength -lt 3) { throw 'Не удалось различить ползунок на фоне полосы прокрутки.' }
    return [pscustomobject]@{ X = $x; Y = $bestStart + [int][Math]::Floor($bestLength / 2) }
}

function Get-ScrollDragTarget {
    param([IntPtr]$Handle)
    Add-Type -AssemblyName UIAutomationClient,UIAutomationTypes
    $root = [System.Windows.Automation.AutomationElement]::FromHandle($Handle)
    $condition = [System.Windows.Automation.PropertyCondition]::new(
        [System.Windows.Automation.AutomationElement]::ControlTypeProperty,
        [System.Windows.Automation.ControlType]::ScrollBar)
    $bars = @($root.FindAll([System.Windows.Automation.TreeScope]::Descendants, $condition) |
        Where-Object { !$_.Current.IsOffscreen -and $_.Current.AutomationId -like
            '*.textEditor.*.editorVerticalScrollBar' })
    if ($bars.Count -ne 1) { throw 'Нужна одна видимая вертикальная полоса редактора; откройте документ с прокруткой.' }
    $pattern = $null
    if (!$bars[0].TryGetCurrentPattern([System.Windows.Automation.RangeValuePattern]::Pattern,
            [ref]$pattern) -or $pattern.Current.Maximum -le $pattern.Current.Minimum) {
        throw 'Документ помещается в окно: перетаскивать ползунок не требуется.'
    }
    $bounds = $bars[0].Current.BoundingRectangle
    if ($bounds.IsEmpty -or $bounds.Height -le $bounds.Width) { throw 'Полоса прокрутки недоступна.' }
    $left = [int][Math]::Round($bounds.Left)
    $top = [int][Math]::Round($bounds.Top)
    $bitmap = [System.Drawing.Bitmap]::new([int]$bounds.Width, [int]$bounds.Height)
    $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
    try {
        $graphics.CopyFromScreen($left, $top, 0, 0, $bitmap.Size)
        $center = Find-ThumbCenter $bitmap
    }
    finally { $graphics.Dispose(); $bitmap.Dispose() }
    $x = $left + $center.X
    $y = $top + $center.Y
    $hit = [System.Windows.Automation.AutomationElement]::FromPoint([System.Windows.Point]::new($x, $y))
    $hitId = $hit.Current.AutomationId
    $barId = $bars[0].Current.AutomationId
    # Провайдер Qt при hit-test может вернуть редактор, владеющий полосой.
    $sameControl = $hitId -eq $barId -or ($hitId.EndsWith('.textEditor') -and
        $barId.StartsWith($hitId + '.', [StringComparison]::Ordinal))
    if ($hit.Current.ProcessId -ne $root.Current.ProcessId -or !$sameControl) {
        throw ("Ползунок перекрыт другим элементом или окном: {0}; процесс {1}, ожидался {2}." -f
            $hit.Current.AutomationId, $hit.Current.ProcessId, $root.Current.ProcessId)
    }
    $down = [int][Math]::Floor($bounds.Bottom) - $y - 2
    $up = $y - $top - 2
    $distance = if ($down -ge $up) { [Math]::Min(30, $down) } else { -[Math]::Min(30, $up) }
    if ([Math]::Abs($distance) -lt 3) { throw 'Недостаточно места для перетаскивания ползунка.' }
    return [pscustomobject]@{ X = $x; Y = $y; EndY = $y + $distance;
        Pattern = $pattern; Before = $pattern.Current.Value }
}

$launchOptions = @{ FilePath = $Executable; WorkingDirectory = (Split-Path -Parent $Executable); PassThru = $true }
if ($DocumentPath) { $launchOptions.ArgumentList = '"' + $DocumentPath + '"' }
$process = Start-Process @launchOptions
$mouseIsDown = $false
$oldDpiContext = [IntPtr]::Zero
$oldCursor = New-Object NoteXCaptureNative+POINT
$cursorWasRead = $false

try {
    $oldDpiContext = [NoteXCaptureNative]::SetThreadDpiAwarenessContext([IntPtr](-4))
    if ($oldDpiContext -eq [IntPtr]::Zero) { throw 'Не удалось настроить физические координаты DPI.' }
    $cursorWasRead = [NoteXCaptureNative]::GetCursorPos([ref]$oldCursor)
    $deadline = [DateTime]::UtcNow.AddSeconds(15)
    do {
        Start-Sleep -Milliseconds 100
        $process.Refresh()
    } while ($process.MainWindowHandle -eq [IntPtr]::Zero -and [DateTime]::UtcNow -lt $deadline)

    if ($process.MainWindowHandle -eq [IntPtr]::Zero) {
        throw "NoteX window did not appear"
    }

    [NoteXCaptureNative]::ShowWindow($process.MainWindowHandle, 9) | Out-Null
    [NoteXCaptureNative]::SetWindowPos($process.MainWindowHandle, [IntPtr](-1), 0, 0, 0, 0, 0x0043) | Out-Null
    $windowRect = New-Object NoteXCaptureNative+RECT
    [NoteXCaptureNative]::GetWindowRect($process.MainWindowHandle, [ref]$windowRect) | Out-Null
    $monitor = New-Object NoteXCaptureNative+MONITORINFO
    $monitor.Size = [Runtime.InteropServices.Marshal]::SizeOf($monitor)
    if (![NoteXCaptureNative]::GetMonitorInfo(
            [NoteXCaptureNative]::MonitorFromWindow($process.MainWindowHandle, 2), [ref]$monitor)) {
        throw 'Не удалось определить доступную область экрана.'
    }
    $work = $monitor.Work
    if ($windowRect.Left -lt $work.Left -or $windowRect.Top -lt $work.Top -or
            $windowRect.Right -gt $work.Right -or $windowRect.Bottom -gt $work.Bottom) {
        $width = [Math]::Min($windowRect.Right - $windowRect.Left, $work.Right - $work.Left - 32)
        $height = [Math]::Min($windowRect.Bottom - $windowRect.Top, $work.Bottom - $work.Top - 32)
        [NoteXCaptureNative]::SetWindowPos($process.MainWindowHandle, [IntPtr](-1),
            $work.Left + 16, $work.Top + 16, $width, $height, 0x0040) | Out-Null
    }
    [NoteXCaptureNative]::SetForegroundWindow($process.MainWindowHandle) | Out-Null
    if ($Drag) {
        [NoteXCaptureNative]::SetCursorPos($work.Left + 2, $work.Top + 2) | Out-Null
    }
    Start-Sleep -Milliseconds 700

    $rect = New-Object NoteXCaptureNative+RECT
    [NoteXCaptureNative]::GetWindowRect($process.MainWindowHandle, [ref]$rect) | Out-Null
    $width = $rect.Right - $rect.Left
    $height = $rect.Bottom - $rect.Top
    Save-ScreenRegion -Left $rect.Left -Top $rect.Top -Width $width -Height $height -Path $OutputPath

    if ($Drag) {
        $target = Get-ScrollDragTarget $process.MainWindowHandle
        $frameDirectory = Join-Path $outputDirectory ("vertical-scroll-frames-" + [DateTime]::UtcNow.ToString("yyyyMMdd-HHmmssfff"))
        New-Item -ItemType Directory -Path $frameDirectory | Out-Null
        $captureTop = $rect.Top
        $captureHeight = $height
        $scrollBarX = $target.X
        $thumbY = $target.Y

        Save-ScreenRegion -Left $rect.Left -Top $captureTop -Width $width -Height $captureHeight -Path (Join-Path $frameDirectory "frame-00.png")
        [NoteXCaptureNative]::SetCursorPos($scrollBarX, $thumbY) | Out-Null
        [NoteXCaptureNative]::mouse_event(0x0002, 0, 0, 0, [UIntPtr]::Zero)
        $mouseIsDown = $true
        Start-Sleep -Milliseconds 40
        if ($target.Pattern.Current.Value -ne $target.Before) {
            throw 'Нажатие изменило прокрутку: выбранная точка не является ползунком.'
        }
        for ($offset = 1; $offset -le 30; ++$offset) {
            $nextY = $thumbY + [Math]::Round(($target.EndY - $thumbY) * $offset / 30)
            [NoteXCaptureNative]::SetCursorPos($scrollBarX, $nextY) | Out-Null
            Start-Sleep -Milliseconds 12
            Save-ScreenRegion -Left $rect.Left -Top $captureTop -Width $width -Height $captureHeight -Path (Join-Path $frameDirectory ("frame-{0:D2}.png" -f $offset))
        }
        [NoteXCaptureNative]::mouse_event(0x0004, 0, 0, 0, [UIntPtr]::Zero)
        $mouseIsDown = $false
        Start-Sleep -Milliseconds 300
        $after = $target.Pattern.Current.Value
        if ($after -eq $target.Before) { throw 'Перетаскивание не изменило прокрутку.' }
        Save-ScreenRegion -Left $rect.Left -Top $captureTop -Width $width -Height $captureHeight -Path (Join-Path $frameDirectory "frame-final.png")
        Write-Output ("ScrollBefore={0}; ScrollAfter={1}" -f $target.Before, $after)
        Write-Output ("DragFrames={0}" -f $frameDirectory)
    }

    Write-Output ("Window={0},{1},{2},{3}; Output={4}" -f $rect.Left, $rect.Top, $rect.Right, $rect.Bottom, $OutputPath)
}
finally {
    if ($mouseIsDown) {
        [NoteXCaptureNative]::mouse_event(0x0004, 0, 0, 0, [UIntPtr]::Zero)
    }
    if (!$process.HasExited) {
        Stop-Process -Id $process.Id
        $process.WaitForExit()
    }
    if ($cursorWasRead) { [NoteXCaptureNative]::SetCursorPos($oldCursor.X, $oldCursor.Y) | Out-Null }
    if ($oldDpiContext -ne [IntPtr]::Zero) {
        [NoteXCaptureNative]::SetThreadDpiAwarenessContext($oldDpiContext) | Out-Null
    }
}
