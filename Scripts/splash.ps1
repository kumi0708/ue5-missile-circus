# Draws the start-up picture from a frame captured by the app itself. No outside image is used.
param([string]$From = "$PSScriptRoot\..\Reports\Captures\final\d_008.png", [string]$Out = "$PSScriptRoot\..\Content\Splash\Splash.png")
$ErrorActionPreference = 'Stop'; Add-Type -AssemblyName System.Drawing
New-Item -ItemType Directory -Force (Split-Path $Out) | Out-Null
$b = New-Object Drawing.Bitmap 800, 450, ([Drawing.Imaging.PixelFormat]::Format24bppRgb); $g = [Drawing.Graphics]::FromImage($b); $g.InterpolationMode = 'HighQualityBicubic'; $g.TextRenderingHint = 'AntiAlias'
$im = [Drawing.Image]::FromFile((Resolve-Path $From).Path); $g.DrawImage($im, 0, 0, 800, 450); $im.Dispose()
$r = New-Object Drawing.Rectangle 0, 330, 800, 120; $g.FillRectangle((New-Object Drawing.SolidBrush ([Drawing.Color]::FromArgb(215, 14, 20, 32))), $r)
$g.DrawString('MISSILE CIRCUS', (New-Object Drawing.Font 'Segoe UI', 24, ([Drawing.FontStyle]::Bold)), [Drawing.Brushes]::White, 24, 336)
$ja = -join ([char[]](0x8D77,0x52D5,0x3057,0x3066,0x3044,0x307E,0x3059,0x3002,0x521D,0x56DE,0x306F,0x31,0x5206,0x307B,0x3069,0x304B,0x304B,0x308B,0x3053,0x3068,0x304C,0x3042,0x308A,0x307E,0x3059,0x3002))
$f = New-Object Drawing.Font 'Yu Gothic UI', 12; $w = New-Object Drawing.SolidBrush ([Drawing.Color]::FromArgb(255, 214, 222, 234))
$g.DrawString($ja, $f, $w, 27, 386); $g.DrawString('Starting. The first launch can take about a minute.', $f, $w, 27, 412)
$b.Save($Out, [Drawing.Imaging.ImageFormat]::Png); $g.Dispose(); $b.Dispose(); Write-Host "splash $((Get-Item $Out).Length) bytes"
