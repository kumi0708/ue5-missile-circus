# Lays captured PNG files out as one overview image for review.
param([Parameter(Mandatory)][string]$Dir, [string]$Filter = '*.png', [string]$Out, [int]$Columns = 3, [int]$CellWidth = 640)
$ErrorActionPreference = 'Stop'; Add-Type -AssemblyName System.Drawing
$pat = $Filter -split ','
$files = @(Get-ChildItem $Dir -Filter *.png | Where-Object { $n = $_.Name; $n -notlike '_sheet*' -and ($pat | Where-Object { $n -like $_ }) } | Sort-Object Name)
if (-not $files) { throw 'No images match.' }
$h = [int]($CellWidth * 9 / 16); $rows = [int][math]::Ceiling($files.Count / $Columns)
$sheet = New-Object Drawing.Bitmap ($Columns * $CellWidth), ($rows * $h); $g = [Drawing.Graphics]::FromImage($sheet); $g.InterpolationMode = 'HighQualityBicubic'
$font = New-Object Drawing.Font 'Segoe UI', 12
for ($i = 0; $i -lt $files.Count; $i++) {
    $img = [Drawing.Image]::FromFile($files[$i].FullName); $x = ($i % $Columns) * $CellWidth; $y = [int][math]::Floor($i / $Columns) * $h
    $g.DrawImage($img, $x, $y, $CellWidth, $h); $img.Dispose()
    $g.FillRectangle([Drawing.Brushes]::Black, $x, $y + $h - 24, 150, 24); $g.DrawString($files[$i].BaseName, $font, [Drawing.Brushes]::White, $x + 4, $y + $h - 24)
}
if (-not $Out) { $Out = Join-Path $Dir '_sheet.png' }
$sheet.Save($Out, [Drawing.Imaging.ImageFormat]::Png); $g.Dispose(); $sheet.Dispose(); Write-Host "$($files.Count) images -> $Out"
