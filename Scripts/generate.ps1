# Generates and validates every asset from code.
param([ValidateSet('', 'Meshes', 'Materials', 'Map')][string]$Only = '', [switch]$ValidateOnly,
      [string]$ProjectRoot, [string]$UERoot, [string]$ReportDir, [int]$TimeoutSec = 3600)
. "$PSScriptRoot\lib\Common.ps1" -Root $ProjectRoot -Engine $UERoot -Reports $ReportDir
Assert-Memory -CommitGB 6 -RamGB 1.5
$exe = Get-EditorExe -Cmd
$common = @("`"$UProject`"", '-unattended', '-nopause', '-nosplash', '-nosound', '-stdout', '-FullStdOutLogOutput', '-AllowCommandletRendering')
if (-not $ValidateOnly) {
    $extra = if ($Only) { @("-Only=$Only") } else { @() }
    $code = Invoke-Tool -File $exe -Name 'generate' -TimeoutSec $TimeoutSec -Arguments ($common + '-run=MissileCircusGenerate' + $extra)
    Select-String (Join-Path $LogDir 'generate.log') -Pattern 'LogMCGenerate|Failed to compile|error X|\.usf\(|\.ush\(' | Select-Object -First 60 | ForEach-Object { $_.Line }
    if ($code -ne 0) { Show-LogErrors (Join-Path $LogDir 'generate.log'); exit $code }
}
$code = Invoke-Tool -File $exe -Name 'validate' -TimeoutSec $TimeoutSec -Arguments ($common + '-run=MissileCircusValidate')
Select-String (Join-Path $LogDir 'validate.log') -Pattern 'LogMCGenerate' | ForEach-Object { $_.Line }
exit $code
