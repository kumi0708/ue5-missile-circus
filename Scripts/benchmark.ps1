# Measures real frame times: 30 s warm-up, then the measured period.
param([ValidateSet('low','medium','high','ultra')][string]$Quality = 'high', [int]$Width = 1920, [int]$Height = 1080,
      [double]$Duration = 180, [double]$Warmup = 30, [string]$Name = '', [switch]$Editor, [string]$Extra = '',
      [string]$ProjectRoot, [string]$UERoot, [string]$ReportDir, [int]$TimeoutSec = 3600)
. "$PSScriptRoot\lib\Common.ps1" -Root $ProjectRoot -Engine $UERoot -Reports $ReportDir
Assert-Memory -CommitGB 6 -RamGB 1.5
if (-not $Name) { $Name = "bench-$Quality-${Width}x$Height" }
$out = Join-Path (New-Item -ItemType Directory -Force (Join-Path $ReportDir 'benchmarks')).FullName "$Name.json"
$app = Get-App -Editor:$Editor
$code = Invoke-Tool -File $app.File -Name $Name -TimeoutSec $TimeoutSec -Arguments ($app.Prefix + @('-windowed', "-ResX=$Width", "-ResY=$Height", '-ForceRes', '-unattended', '-stdout', '-FullStdOutLogOutput', "-DemoQuality=$Quality", '-DemoPlay', "-DemoBenchmark=`"$out`"", "-DemoDuration=$Duration", "-DemoWarmup=$Warmup", '-DemoAutoExit') + ($Extra -split ' ' | Where-Object { $_ }))
if (Test-Path $out) { (Get-Content $out -Raw -Encoding UTF8 | ConvertFrom-Json).benchmark | Format-List } else { Get-Content (Join-Path $LogDir "$Name.log") -Tail 10 }
exit $code
