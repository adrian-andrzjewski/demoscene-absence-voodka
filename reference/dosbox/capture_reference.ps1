# capture_reference.ps1 - run the original VOODKA.EXE under DOSBox and take
# timed screenshots (CTRL-F5) for the whole run, plus a ZMBV video recording
# (CTRL-ALT-F5) as a continuous reference. Screenshots land in
# reference/captures/raw (configured via dosbox_voodka.conf [dosbox] captures);
# this script logs the wall-clock time of each shot to raw/shots.csv so scene
# transitions can be bracketed and mapped to module positions.
#
# Usage:
#   .\capture_reference.ps1 [-IntervalSec 2.0] [-MaxMinutes 12] [-NoVideo]
#                           [-DosboxPath <DOSBox.exe>]
#
# All repository paths are derived from this script's location, so the
# reference tree can live anywhere. DOSBox 0.74-3 or newer must be installed
# (pass -DosboxPath if it is not in one of the default locations). The demo
# runs in real time (retrace/ModPos synced), so a capture takes as long as
# the demo.

param(
    [double]$IntervalSec = 2.0,
    [int]$MaxMinutes = 12,
    [switch]$NoVideo,
    [string]$DosboxPath
)

$ErrorActionPreference = "Stop"
if (-not $DosboxPath) {
    foreach ($candidate in @(
            "C:\Program Files (x86)\DOSBox-0.74-3\DOSBox.exe",
            "C:\Program Files\DOSBox-0.74-3\DOSBox.exe")) {
        if (Test-Path $candidate) { $DosboxPath = $candidate; break }
    }
}
if (-not $DosboxPath -or -not (Test-Path $DosboxPath)) {
    throw "DOSBox not found; pass -DosboxPath <path to DOSBox.exe>"
}
$dosbox = $DosboxPath

$here   = $PSScriptRoot
$conf   = Join-Path $here "dosbox_voodka.conf"

# DOSBox cannot resolve relative paths, so derive every absolute path from the
# repository location and bake it into a temporary copy of the conf template.
$repoRoot    = (Resolve-Path (Join-Path $here "..\..")).Path
$rawDir      = Join-Path $repoRoot "reference\captures\raw"
$releaseDir  = Join-Path $repoRoot "reference\release\abc_voda"
if (-not (Test-Path (Join-Path $releaseDir "VOODKA.EXE"))) {
    throw "Original release not found at $releaseDir\VOODKA.EXE"
}

$runConf = Join-Path ([System.IO.Path]::GetTempPath()) "dosbox_voodka_run.conf"
(Get-Content -Raw $conf).
    Replace("%VOODKA_CAPTURES%", $rawDir).
    Replace("%VOODKA_RELEASE%",  $releaseDir) |
    Set-Content -Encoding ASCII $runConf

if (Test-Path $rawDir) { Remove-Item "$rawDir\*" -Force -Recurse }
else { New-Item -ItemType Directory -Force $rawDir | Out-Null }

Write-Host "Launching DOSBox with $runConf ..."
$proc = Start-Process -FilePath $dosbox -ArgumentList "-conf `"$runConf`"" -PassThru
$shell = New-Object -ComObject WScript.Shell
$start = Get-Date

# Let DOSBox boot and the demo reach mode 13h before recording.
Start-Sleep -Seconds 8

if (-not $NoVideo) {
    if ($shell.AppActivate($proc.Id)) {
        $shell.SendKeys("^%{F5}")   # CTRL-ALT-F5: start ZMBV video recording
        Write-Host ("{0,8:N1}s  video recording started" -f ((Get-Date)-$start).TotalSeconds)
    } else {
        Write-Warning "could not focus DOSBox window; video not started"
    }
}

$shots = @()
while (-not $proc.HasExited -and ((Get-Date)-$start).TotalMinutes -lt $MaxMinutes) {
    Start-Sleep -Milliseconds ([int]($IntervalSec * 1000))
    $t = ((Get-Date)-$start).TotalSeconds
    if ($shell.AppActivate($proc.Id)) {
        $shell.SendKeys("^{F5}")    # CTRL-F5: screenshot
        $shots += [pscustomobject]@{ t_seconds = [math]::Round($t, 2) }
        Write-Host ("{0,8:N1}s  shot #{1}" -f $t, $shots.Count)
    } else {
        Write-Warning ("{0,8:N1}s  window focus failed; shot skipped" -f $t)
    }
}

if (-not $proc.HasExited) {
    Write-Host "MaxMinutes reached; stopping DOSBox."
    $proc.Kill()
}
$proc.WaitForExit()
$shots | Export-Csv (Join-Path $rawDir "shots.csv") -NoTypeInformation
Remove-Item $runConf -Force -ErrorAction SilentlyContinue
Write-Host ("DOSBox exited after {0:N1}s; {1} shots -> {2}" -f ((Get-Date)-$start).TotalSeconds, $shots.Count, $rawDir)
