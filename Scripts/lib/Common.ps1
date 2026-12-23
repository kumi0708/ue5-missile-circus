# Shared helpers. ASCII only: Windows PowerShell 5.1 misreads UTF-8 without a BOM.
# Dot-source with: . "$PSScriptRoot\lib\Common.ps1" -Root $ProjectRoot -Engine $UERoot -Reports $ReportDir
param([string]$Root, [string]$Engine, [string]$Reports)
$ErrorActionPreference = 'Stop'
$script:ProjectRoot = if ($Root) { (Resolve-Path $Root).Path } else { (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path }
if ($Engine) { $env:UE_ROOT = (Resolve-Path $Engine).Path }
$script:ReportDir = if ($Reports) { $Reports } else { Join-Path $script:ProjectRoot 'Reports' }
$env:VSLANG = '1033'
$script:UProject = Join-Path $ProjectRoot 'MissileCircus.uproject'
$script:LogDir = Join-Path $script:ReportDir 'logs'
if (-not (Test-Path $LogDir)) { New-Item -ItemType Directory -Force $LogDir | Out-Null }

function Get-UnrealInstall {
    # Every candidate is validated: leftover folders from uninstalled engines are common.
    $dirs = @()
    if ($env:UE_ROOT) { $dirs += $env:UE_ROOT }
    $key = 'HKLM:\SOFTWARE\EpicGames\Unreal Engine'
    if (Test-Path $key) {
        Get-ChildItem $key | ForEach-Object {
            $d = (Get-ItemProperty $_.PSPath).InstalledDirectory
            if ($d) { $dirs += $d }
        }
    }
    $dat = Join-Path $env:ProgramData 'Epic\UnrealEngineLauncher\LauncherInstalled.dat'
    if (Test-Path $dat) {
        (Get-Content $dat -Raw | ConvertFrom-Json).InstallationList |
            Where-Object { $_.AppName -match '^UE_' } | ForEach-Object { $dirs += $_.InstallLocation }
    }
    $builds = 'HKCU:\SOFTWARE\Epic Games\Unreal Engine\Builds'
    if (Test-Path $builds) {
        (Get-ItemProperty $builds).PSObject.Properties | Where-Object { $_.Name -notmatch '^PS' } |
            ForEach-Object { $dirs += $_.Value }
    }
    $found = @()
    foreach ($d in ($dirs | Select-Object -Unique)) {
        $ver = Join-Path $d 'Engine\Build\Build.version'
        $cmd = Join-Path $d 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
        $bat = Join-Path $d 'Engine\Build\BatchFiles\Build.bat'
        if ((Test-Path $ver) -and (Test-Path $cmd) -and (Test-Path $bat)) {
            $v = Get-Content $ver -Raw | ConvertFrom-Json
            $found += [pscustomobject]@{
                Root = $d
                Version = [version]("{0}.{1}.{2}" -f $v.MajorVersion, $v.MinorVersion, $v.PatchVersion)
                FromEnv = ($d -eq $env:UE_ROOT)
            }
        }
    }
    $found | Where-Object { $_.Version.Major -eq 5 } |
        Sort-Object @{e = 'FromEnv'; Descending = $true }, @{e = 'Version'; Descending = $true }
}

function Get-Unreal {
    $all = @(Get-UnrealInstall)
    if ($all.Count -eq 0) { throw 'No usable Unreal Engine 5 install found. Install one or set UE_ROOT.' }
    $want = (Get-Content $UProject -Raw | ConvertFrom-Json).EngineAssociation
    $match = $all | Where-Object { $_.FromEnv -or ("{0}.{1}" -f $_.Version.Major, $_.Version.Minor) -eq $want } | Select-Object -First 1
    if ($match) { return $match }
    Write-Warning "UE $want not found; using $($all[0].Version)"
    return $all[0]
}

function Invoke-Tool {
    # Runs a process with a log file, a timeout and a returned exit code (124 = timed out).
    param([string]$File, [string[]]$Arguments, [string]$Name, [int]$TimeoutSec = 1800, [switch]$Quiet)
    $log = Join-Path $LogDir "$Name.log"
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $p = Start-Process -FilePath $File -ArgumentList $Arguments -PassThru -NoNewWindow `
        -RedirectStandardOutput $log -RedirectStandardError "$log.err"
    $null = $p.Handle   # keeps ExitCode readable in PowerShell 5.1
    if (-not $p.WaitForExit($TimeoutSec * 1000)) {
        & taskkill.exe /PID $p.Id /T /F | Out-Null
        Write-Host "[$Name] TIMEOUT after $TimeoutSec s. Log: $log"
        return 124
    }
    $p.WaitForExit()
    if (-not $Quiet) { Write-Host ("[{0}] exit {1} in {2:n1}s. Log: {3}" -f $Name, $p.ExitCode, $sw.Elapsed.TotalSeconds, $log) }
    return $p.ExitCode
}

function Show-LogErrors {
    param([string]$Path, [int]$Max = 30)
    if (Test-Path $Path) {
        Select-String -Path $Path -Pattern '(: |^)(fatal )?error( [A-Z]+\d+)?:|Error:|Fatal|Unhandled Exception|LNK\d{4}' |
            Select-Object -First $Max | ForEach-Object { $_.Line.Trim() }
    }
}

function Assert-Memory {
    # Launching the engine without headroom can take other programs down with it, so refuse instead (exit 3).
    # Dips are often short, so wait up to 90 s for them to pass.
    param([double]$CommitGB = 7, [double]$RamGB = 2)
    $until = (Get-Date).AddSeconds(90)
    do { $o = Get-CimInstance Win32_OperatingSystem; $low = $o.FreePhysicalMemory / 1MB -lt $RamGB -or $o.FreeVirtualMemory / 1MB -lt $CommitGB; if ($low) { Start-Sleep 3 } } while ($low -and (Get-Date) -lt $until)
    $os = Get-CimInstance Win32_OperatingSystem
    $commit = $os.FreeVirtualMemory / 1MB; $ram = $os.FreePhysicalMemory / 1MB
    if ($env:MC_SKIP_MEMORY_CHECK -ne '1' -and ($commit -lt $CommitGB -or $ram -lt $RamGB)) {
        Write-Host ("Not enough free memory: RAM {0:n1} GB (need {1}), commit {2:n1} GB (need {3}). Close other programs and retry." -f $ram, $RamGB, $commit, $CommitGB)
        exit 3
    }
}

function Get-EditorExe { param([switch]$Cmd)
    $n = if ($Cmd) { 'UnrealEditor-Cmd.exe' } else { 'UnrealEditor.exe' }
    Join-Path (Get-Unreal).Root "Engine\Binaries\Win64\$n"
}

function Write-BuildInfo {
    # Records what is really used for this build. Unknown values stay "unknown"; nothing private is written.
    $ue = Get-Unreal
    $git = { param($a) try { $r = & git -C $ProjectRoot @a 2>$null; if ($LASTEXITCODE -eq 0) { "$r".Trim() } else { '' } } catch { '' } }
    $commit = & $git @('rev-parse', '--short=7', 'HEAD'); if (-not $commit) { $commit = 'unknown' }
    $dirty = if (& $git @('status', '--porcelain')) { 1 } else { 0 }
    $version = (Select-String -Path (Join-Path $ProjectRoot 'Config\DefaultGame.ini') -Pattern '^ProjectVersion=(.+)$').Matches[0].Groups[1].Value.Trim()
    # The toolchain UnrealBuildTool really chose, taken from the latest build log. Several versions may be installed.
    $cl = 'unknown'; $sdk = 'unknown'
    foreach ($l in (Get-ChildItem $LogDir -Filter 'build-*.log' -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending)) {
        $m = Select-String -Path $l.FullName -Pattern 'Using Visual Studio (\S+) toolchain .* and Windows (\S+) SDK' | Select-Object -Last 1
        if ($m) { $cl = 'MSVC ' + $m.Matches[0].Groups[1].Value; $sdk = $m.Matches[0].Groups[2].Value; break }
    }
    $os = [Environment]::OSVersion.Version; $osName = "Windows 10.0.$($os.Build)"
    $utc = (Get-Date).ToUniversalTime().ToString('yyyy-MM-dd HH:mm')
    $h = @("#pragma once", "// Written by Scripts/build.ps1", "#define MC_VERSION `"$version`"", "#define MC_COMMIT `"$commit`"", "#define MC_DIRTY $dirty",
        "#define MC_BUILD_UTC `"$utc`"", "#define MC_MSVC `"$cl`"", "#define MC_SDK `"$sdk`"", "#define MC_BUILD_OS `"$osName`"") -join "`n"
    $file = Join-Path $ProjectRoot 'Source\MissileCircus\BuildInfo.gen.h'
    # Only touch the header when something other than the time changed, so repeated builds stay incremental.
    $old = if (Test-Path $file) { (Get-Content $file | Where-Object { $_ -notmatch 'MC_BUILD_UTC' }) -join "`n" } else { '' }
    $new = ($h -split "`n" | Where-Object { $_ -notmatch 'MC_BUILD_UTC' }) -join "`n"
    if ($old -ne $new) { [IO.File]::WriteAllText($file, $h + "`n") }
    $json = [ordered]@{ version = $version; commit = $commit; dirty = [bool]$dirty; built_utc = $utc; engine = "$($ue.Version)"; compiler = $cl; windows_sdk = $sdk; build_os = $osName; configuration = $Configuration; target = $Target }
    [IO.File]::WriteAllText((Join-Path $ReportDir 'BuildInfo.json'), ($json | ConvertTo-Json))
}

function Get-App {
    # Newest packaged app, or the editor running the project in game mode.
    param([switch]$Editor)
    if (-not $Editor) {
        foreach ($cfg in 'Shipping', 'Development') {
            $n = if ($cfg -eq 'Shipping') { 'MissileCircus-Win64-Shipping.exe' } else { 'MissileCircus.exe' }
            $f = Join-Path $script:ProjectRoot "Builds\$cfg\Windows\MissileCircus\Binaries\Win64\$n"
            if (Test-Path $f) { return [pscustomobject]@{ File = $f; Prefix = @('MissileCircus') } }
        }
    }
    return [pscustomobject]@{ File = (Get-EditorExe); Prefix = @("`"$UProject`"", '-game', '-nosplash') }
}
