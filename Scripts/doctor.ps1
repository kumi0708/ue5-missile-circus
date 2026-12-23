# Checks the build environment without changing anything.
param(
      [string]$ProjectRoot, [string]$UERoot, [string]$ReportDir, [int]$TimeoutSec = 120)
. "$PSScriptRoot\lib\Common.ps1" -Root $ProjectRoot -Engine $UERoot -Reports $ReportDir
$bad = 0; function Say($ok, $name, $value) { if (-not $ok) { $script:bad++ }; Write-Host ("{0,-5} {1,-18} {2}" -f $(if ($ok) { 'OK' } else { 'FAIL' }), $name, $value) }
try { $ue = Get-Unreal; Say $true 'Unreal Engine' "$($ue.Version)" } catch { Say $false 'Unreal Engine' $_.Exception.Message }
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$cl = if (Test-Path $vswhere) { & $vswhere -latest -products * -find 'VC\Tools\MSVC\*\bin\Hostx64\x64\cl.exe' | Sort-Object | Select-Object -Last 1 }
Say ([bool]$cl) 'MSVC' $(if ($cl) { (Get-Item $cl).VersionInfo.ProductVersion } else { 'not found' })
$kits = Join-Path ${env:ProgramFiles(x86)} 'Windows Kits\10\Include'; Say (Test-Path $kits) 'Windows SDK' $(if (Test-Path $kits) { (Get-ChildItem $kits -Directory | Select-Object -Last 1).Name })
$gpu = Get-CimInstance Win32_VideoController | Where-Object AdapterRAM | Sort-Object AdapterRAM | Select-Object -Last 1; Say ([bool]$gpu) 'GPU' $gpu.Name
$os = Get-CimInstance Win32_OperatingSystem; Say ($os.FreeVirtualMemory / 1MB -gt 6) 'Free commit' ("{0:n1} GB" -f ($os.FreeVirtualMemory / 1MB))
$d = Get-PSDrive ((Split-Path $script:ProjectRoot -Qualifier).TrimEnd(':')); Say ($d.Free / 1GB -gt 30) 'Free disk' ("{0:n0} GB" -f ($d.Free / 1GB))
foreach ($t in 'git', 'gh') { $c = Get-Command $t -ErrorAction SilentlyContinue; Say ([bool]$c) $t $(if ($c) { $c.Version } else { 'not found' }) }
exit $bad
