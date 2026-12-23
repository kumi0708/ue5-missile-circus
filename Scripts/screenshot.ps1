# Renders a capture plan on the real GPU and saves PNG files.
param([string]$Plan, [string]$OutDir, [string]$Names = '', [ValidateSet('low','medium','high','ultra')][string]$Quality = 'high',
      [int]$Width = 1920, [int]$Height = 1080, [switch]$Editor, [string]$Extra = '',
      [string]$ProjectRoot, [string]$UERoot, [string]$ReportDir, [int]$TimeoutSec = 2400)
. "$PSScriptRoot\lib\Common.ps1" -Root $ProjectRoot -Engine $UERoot -Reports $ReportDir
Assert-Memory -CommitGB 6 -RamGB 1.5
if (-not $Plan) { $Plan = Join-Path $PSScriptRoot 'capture-plan.json' }
if (-not $OutDir) { $OutDir = Join-Path $ReportDir 'Captures' }
New-Item -ItemType Directory -Force $OutDir | Out-Null; $OutDir = (Resolve-Path $OutDir).Path
$file = (Resolve-Path $Plan).Path
if ($Names) {
    $j = Get-Content $file -Raw -Encoding UTF8 | ConvertFrom-Json; $want = $Names -split ','
    $j.shots = @($j.shots | Where-Object { $n = $_.name; $want | Where-Object { $n -like $_ } })
    $tmp = Join-Path $ReportDir 'tmp'; New-Item -ItemType Directory -Force $tmp | Out-Null; $file = Join-Path $tmp 'plan.json'
    [IO.File]::WriteAllText($file, ($j | ConvertTo-Json -Depth 6))
}
$app = Get-App -Editor:$Editor
$code = Invoke-Tool -File $app.File -Name 'screenshot' -TimeoutSec $TimeoutSec -Arguments ($app.Prefix + @('-windowed', "-ResX=$Width", "-ResY=$Height", '-ForceRes', '-nosound', '-unattended', '-stdout', '-FullStdOutLogOutput', "-DemoQuality=$Quality", "-DemoCapturePlan=`"$file`"", "-DemoCaptureDir=`"$OutDir`"", '-DemoAutoExit') + ($Extra -split ' ' | Where-Object { $_ }))
$log = Join-Path $LogDir 'screenshot.log'
Select-String $log -Pattern 'CAPTURE |EXIT code|LogMCStage|LogMC: Error|Failed to compile|error X\d|\.usf\(|\.ush\(|Fatal|Assertion' | Select-Object -First 80 | ForEach-Object { $_.Line -replace '^\[[^\]]*\]\[[^\]]*\]', '' }
exit $code
