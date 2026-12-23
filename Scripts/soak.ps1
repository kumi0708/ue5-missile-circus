# Loops the film for a long time and records memory from outside the app.
param([int]$Minutes = 30, [ValidateSet('low','medium','high','ultra')][string]$Quality = 'high',
      [string]$ProjectRoot, [string]$UERoot, [string]$ReportDir)
. "$PSScriptRoot\lib\Common.ps1" -Root $ProjectRoot -Engine $UERoot -Reports $ReportDir
$app = Get-App; $sec = $Minutes * 60; $dir = (New-Item -ItemType Directory -Force (Join-Path $ReportDir 'soak')).FullName
$p = Start-Process $app.File -PassThru -ArgumentList ($app.Prefix + @('-windowed', '-ResX=1920', '-ResY=1080', '-ForceRes', '-unattended', "-DemoQuality=$Quality", '-DemoPlay', "-DemoDuration=$sec", '-DemoAutoExit'))
$null = $p.Handle; $t0 = Get-Date; $rows = @('minute,private_mb,working_mb,gpu_memory_mb,gpu_percent,responding')
while (-not $p.HasExited -and ((Get-Date) - $t0).TotalSeconds -lt $sec + 180) {
    Start-Sleep 30; $p.Refresh(); if ($p.HasExited) { break }
    $g = (nvidia-smi --query-gpu=memory.used,utilization.gpu --format=csv,noheader,nounits) -split ','
    $rows += '{0:n1},{1:n0},{2:n0},{3},{4},{5}' -f ((Get-Date) - $t0).TotalMinutes, ($p.PrivateMemorySize64 / 1MB -as [int]), ($p.WorkingSet64 / 1MB -as [int]), $g[0].Trim(), $g[1].Trim(), $p.Responding -replace '(?<=\d),(?=\d{3}\b)', ''
}
if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force; Write-Host 'Did not finish in time'; $code = 1 } else { $code = $p.ExitCode }
[IO.File]::WriteAllLines((Join-Path $dir 'soak.csv'), $rows); Write-Host ("[soak] exit {0} after {1:n1} min, {2} samples" -f $code, ((Get-Date) - $t0).TotalMinutes, ($rows.Count - 1)); exit $code
