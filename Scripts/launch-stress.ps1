# Starts the packaged app many times and reports starts that never reach a finished picture.
param([int]$Count = 20, [int]$LimitSec = 45, [string]$Extra = '', [string]$ProjectRoot, [string]$UERoot, [string]$ReportDir)
. "$PSScriptRoot\lib\Common.ps1" -Root $ProjectRoot -Engine $UERoot -Reports $ReportDir
$app = Get-App; $out = (New-Item -ItemType Directory -Force (Join-Path $ReportDir 'tmp\stress')).FullName; $bad = 0; $times = @()
$at = 0, 8, 33, 42, 66, 77, 101, 122, 143, 169
for ($i = 1; $i -le $Count; $i++) {
    $f = Join-Path $out "s$i.png"; if (Test-Path $f) { Remove-Item $f }
    $t = Get-Date; $p = Start-Process $app.File -PassThru -ArgumentList (@($app.Prefix) + @('-windowed', '-ResX=1920', '-ResY=1080', '-ForceRes', '-nosound', '-unattended', '-DemoQuality=high', "-DemoTime=$($at[$i % $at.Count])", "-DemoCapture=`"$f`"", '-DemoAutoExit') + ($Extra -split ' ' | Where-Object { $_ }) | Where-Object { $_ })
    $null = $p.Handle
    if (-not $p.WaitForExit($LimitSec * 1000)) { $bad++; Write-Host "start ${i}: no answer after $LimitSec s"; Stop-Process -Id $p.Id -Force; $p.WaitForExit(20000) | Out-Null }
    elseif ($p.ExitCode -ne 0 -or -not (Test-Path $f)) { $bad++; Write-Host "start ${i}: exit $($p.ExitCode)" } else { $times += ((Get-Date) - $t).TotalSeconds }
}
Write-Host ("[launch-stress] {0} starts, {1} failed, {2:n1} s on average" -f $Count, $bad, ($times | Measure-Object -Average).Average); exit $bad
