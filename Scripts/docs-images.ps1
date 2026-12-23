# Turns captured PNG files into the pictures of the documents: single JPGs, before/after pairs and strips.
param([string]$From, [string]$Before, [string]$Out, [int]$Quality = 88)
$ErrorActionPreference = 'Stop'; Add-Type -AssemblyName System.Drawing
$root = Split-Path $PSScriptRoot; if (-not $From) { $From = "$root\Reports\Captures\final" }; if (-not $Before) { $Before = "$root\Reports\Captures\r0" }; if (-not $Out) { $Out = "$root\Docs\Images" }
New-Item -ItemType Directory -Force $Out | Out-Null
$enc = [Drawing.Imaging.ImageCodecInfo]::GetImageEncoders() | Where-Object { $_.MimeType -eq 'image/jpeg' }
$ep = New-Object Drawing.Imaging.EncoderParameters 1; $ep.Param[0] = New-Object Drawing.Imaging.EncoderParameter ([Drawing.Imaging.Encoder]::Quality), ([long]$Quality)
function Save-Grid([string]$Name, [object[]]$Cells, [int]$Cols, [int]$W) {
    # Each cell is @(path, label). A missing picture stops the run: documents must not point at nothing.
    $first = [Drawing.Image]::FromFile($Cells[0][0]); $H = [int]($W * $first.Height / $first.Width); $first.Dispose(); $gap = 6
    $rows = [int][Math]::Ceiling($Cells.Count / $Cols); $bw = $Cols * $W + ($Cols - 1) * $gap; $bh = $rows * $H + ($rows - 1) * $gap
    $b = New-Object Drawing.Bitmap $bw, $bh; $g = [Drawing.Graphics]::FromImage($b); $g.InterpolationMode = 'HighQualityBicubic'; $g.TextRenderingHint = 'AntiAliasGridFit'; $g.Clear([Drawing.Color]::FromArgb(16, 20, 28))
    $font = New-Object Drawing.Font 'Segoe UI', ([Math]::Max(11, $W / 58))
    for ($i = 0; $i -lt $Cells.Count; $i++) {
        $x = ($i % $Cols) * ($W + $gap); $y = [int][Math]::Floor($i / $Cols) * ($H + $gap); $im = [Drawing.Image]::FromFile($Cells[$i][0])
        $g.DrawImage($im, (New-Object Drawing.Rectangle $x, $y, $W, $H)); $im.Dispose()
        if ($Cells[$i][1]) { $s = $g.MeasureString($Cells[$i][1], $font); $sw = [int]$s.Width + 12; $sh = [int]$s.Height + 6; $ly = $y + $H - $sh
            $br = New-Object Drawing.SolidBrush ([Drawing.Color]::FromArgb(190, 12, 16, 24)); $g.FillRectangle($br, $x, $ly, $sw, $sh); $g.DrawString($Cells[$i][1], $font, [Drawing.Brushes]::White, ($x + 6), ($ly + 3)) }
    }
    $b.Save("$Out\$Name.jpg", $enc, $ep); $g.Dispose(); $b.Dispose(); Write-Host "$Name.jpg"
}
$plan = Get-Content "$PSScriptRoot\docs-images.json" -Raw -Encoding UTF8 | ConvertFrom-Json
foreach ($p in $plan) {
    $cells = @(); foreach ($c in $p.cells) { $dir = if ($c.before) { $Before } elseif ($c.dir) { "$root\$($c.dir)" } else { $From }; $cells += , @("$dir\$($c.file)", [string]$c.label) }
    Save-Grid $p.name $cells $p.cols $p.width
}
