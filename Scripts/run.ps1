# Starts the demo: the packaged app if there is one, else the editor build. Extra arguments go to the app.
param([switch]$Editor, [int]$Width = 1600, [int]$Height = 900, [switch]$Wait, [string]$AppArgs = '',
      [string]$ProjectRoot, [string]$UERoot, [string]$ReportDir, [int]$TimeoutSec = 7200)
. "$PSScriptRoot\lib\Common.ps1" -Root $ProjectRoot -Engine $UERoot -Reports $ReportDir
$app = Get-App -Editor:$Editor
$all = $app.Prefix + @('-windowed', "-ResX=$Width", "-ResY=$Height", '-log') + ($AppArgs -split ' ' | Where-Object { $_ })
$p = Start-Process -FilePath $app.File -ArgumentList $all -PassThru
if ($Wait) { $null = $p.Handle; $p.WaitForExit(); exit $p.ExitCode }
