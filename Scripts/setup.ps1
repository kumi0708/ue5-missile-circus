# Builds the editor modules and generates all assets. Installs nothing.
param(
      [string]$ProjectRoot, [string]$UERoot, [string]$ReportDir, [int]$TimeoutSec = 7200)
. "$PSScriptRoot\lib\Common.ps1" -Root $ProjectRoot -Engine $UERoot -Reports $ReportDir
foreach ($s in 'doctor', 'build', 'generate') { & "$PSScriptRoot\$s.ps1" -ProjectRoot $script:ProjectRoot; if ($LASTEXITCODE -ne 0) { Write-Host "Stopped at $s"; exit $LASTEXITCODE } }
