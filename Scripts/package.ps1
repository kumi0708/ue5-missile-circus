# Cooks, packages and zips the Windows app.
param([ValidateSet('Development', 'Shipping')][string]$Configuration = 'Shipping', [switch]$Zip,
      [string]$ProjectRoot, [string]$UERoot, [string]$ReportDir, [int]$TimeoutSec = 7200)
. "$PSScriptRoot\lib\Common.ps1" -Root $ProjectRoot -Engine $UERoot -Reports $ReportDir
Assert-Memory -CommitGB 6 -RamGB 1.5
$ue = Get-Unreal; $Target = 'Game'; Write-BuildInfo
$out = Join-Path $script:ProjectRoot "Builds\$Configuration"
$uat = Join-Path $ue.Root 'Engine\Build\BatchFiles\RunUAT.bat'
$code = Invoke-Tool -File $uat -Name "package-$Configuration" -TimeoutSec $TimeoutSec -Arguments @('BuildCookRun', "-project=`"$UProject`"", '-noP4', '-platform=Win64', "-clientconfig=$Configuration", '-build', '-cook', '-stage', '-pak', '-prereqs', '-archive', "-archivedirectory=`"$out`"", '-unattended', '-utf8output', '-UbtArgs="-MaxParallelActions=3"')
if ($code -ne 0) { Show-LogErrors (Join-Path $LogDir "package-$Configuration.log"); exit $code }
$win = Join-Path $out 'Windows'
Get-ChildItem $win -Recurse -Include *.pdb | Remove-Item -Force
Copy-Item (Join-Path $ReportDir 'BuildInfo.json') $win -Force
Write-Host ("Packaged: {0:n0} MB" -f ((Get-ChildItem $win -Recurse -File | Measure-Object Length -Sum).Sum / 1MB))
if ($Zip) {
    $v = (Get-Content (Join-Path $ReportDir 'BuildInfo.json') -Raw | ConvertFrom-Json).version
    $z = Join-Path $script:ProjectRoot "Builds\MissileCircus-v$v-Win64.zip"; if (Test-Path $z) { Remove-Item $z }
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    [IO.Compression.ZipFile]::CreateFromDirectory($win, $z, [IO.Compression.CompressionLevel]::Optimal, $false)
    $h = (Get-FileHash $z -Algorithm SHA256).Hash.ToLower(); [IO.File]::WriteAllText("$z.sha256", "$h  $(Split-Path $z -Leaf)`n")
    Write-Host ("{0}  {1:n0} MB  SHA256 {2}" -f (Split-Path $z -Leaf), ((Get-Item $z).Length / 1MB), $h)
}
