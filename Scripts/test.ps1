# Runs the C++ automation tests and then the in-app self test on the GPU.
param([switch]$SkipApp, [switch]$Editor,
      [string]$ProjectRoot, [string]$UERoot, [string]$ReportDir, [int]$TimeoutSec = 2400)
. "$PSScriptRoot\lib\Common.ps1" -Root $ProjectRoot -Engine $UERoot -Reports $ReportDir
Assert-Memory -CommitGB 6 -RamGB 1.5
$exe = Get-EditorExe -Cmd
$code = Invoke-Tool -File $exe -Name 'test' -TimeoutSec $TimeoutSec -Arguments @("`"$UProject`"", '-unattended', '-nopause', '-nosplash', '-nullrhi', '-nosound', '-stdout', '-FullStdOutLogOutput', '-ExecCmds="Automation RunTests MissileCircus; Quit"', '-TestExit="Automation Test Queue Empty"')
$log = Join-Path $LogDir 'test.log'
$pass = @(Select-String $log -Pattern 'Test Completed\. Result=\{Success\}').Count; $fail = @(Select-String $log -Pattern 'Test Completed\. Result=\{Fail').Count
Select-String $log -Pattern 'Result=\{Fail|LogAutomationController: Error' | ForEach-Object { $_.Line }
Write-Host "Automation: $pass passed, $fail failed"
if ($pass -eq 0 -or $fail -gt 0) { exit 1 }
if ($SkipApp) { exit 0 }
$app = Get-App -Editor:$Editor
$code = Invoke-Tool -File $app.File -Name 'selftest' -TimeoutSec $TimeoutSec -Arguments ($app.Prefix + @('-windowed', '-ResX=1280', '-ResY=720', '-ForceRes', '-unattended', '-stdout', '-FullStdOutLogOutput', '-DemoQuality=medium', '-DemoSelfTest', '-DemoAutoExit'))
Select-String (Join-Path $LogDir 'selftest.log') -Pattern 'SELFTEST|EXIT code|score rms' | ForEach-Object { $_.Line -replace '^\[[^\]]*\]\[[^\]]*\]', '' }
exit $code
