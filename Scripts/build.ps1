# Builds with UnrealBuildTool. Parallelism is limited so that other programs keep their memory.
param([ValidateSet('Editor', 'Game')][string]$Target = 'Editor',
      [ValidateSet('Development', 'Shipping', 'DebugGame')][string]$Configuration = 'Development', [int]$Jobs = 3,
      [string]$ProjectRoot, [string]$UERoot, [string]$ReportDir, [int]$TimeoutSec = 5400)
. "$PSScriptRoot\lib\Common.ps1" -Root $ProjectRoot -Engine $UERoot -Reports $ReportDir
Assert-Memory -CommitGB 3 -RamGB 1
$ue = Get-Unreal
Write-BuildInfo
$name = if ($Target -eq 'Editor') { 'MissileCircusEditor' } else { 'MissileCircus' }
$bat = Join-Path $ue.Root 'Engine\Build\BatchFiles\Build.bat'
$code = Invoke-Tool -File $bat -Name "build-$Target-$Configuration" -TimeoutSec $TimeoutSec `
    -Arguments @($name, 'Win64', $Configuration, "-Project=`"$UProject`"", '-WaitMutex', '-NoHotReload', "-MaxParallelActions=$Jobs")
$log = Join-Path $LogDir "build-$Target-$Configuration.log"
if ($code -ne 0) { Show-LogErrors $log 40; Get-Content $log -Tail 5 } else { Get-Content $log -Tail 3 }
exit $code
