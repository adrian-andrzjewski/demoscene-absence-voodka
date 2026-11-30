[CmdletBinding()]
param(
    [string]$Executable,
    [string]$OutputDirectory,
    [ValidateRange(1, 8)]
    [int]$Workers = 4,
    [ValidateRange(30, 180)]
    [int]$TimeoutSeconds = 120
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$validationModule = Join-Path $PSScriptRoot "p2_lighting_profile_validation.psm1"
Import-Module -Name $validationModule -Force

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..\..\..")).Path
if ([string]::IsNullOrWhiteSpace($Executable)) {
    $Executable = Join-Path $repoRoot "port\build\Release\bin\Release\VOODKA_REFERENCE.exe"
}
$Executable = (Resolve-Path -LiteralPath $Executable).Path
if ([string]::IsNullOrWhiteSpace($OutputDirectory)) {
    $stamp = [DateTime]::UtcNow.ToString("yyyyMMdd-HHmmss")
    $OutputDirectory = Join-Path $repoRoot "port\build\p2-lighting-live-$stamp"
}
$OutputDirectory = [System.IO.Path]::GetFullPath($OutputDirectory)
if (Test-Path -LiteralPath $OutputDirectory) {
    if ((Get-ChildItem -LiteralPath $OutputDirectory -Force | Measure-Object).Count -ne 0) {
        throw "Output directory must be new or empty: $OutputDirectory"
    }
} else {
    New-Item -ItemType Directory -Path $OutputDirectory | Out-Null
}

# P2 starts at order 4 and ends immediately before the P3 boundary at order 11.
[uint32]$p2StartModPos = 0x0400
[uint32]$p2LastModPos = 0x0B3F
[int]$indexedFrameBytes = 320 * 200 + 768
$timelinePath = Join-Path $OutputDirectory "timeline.txt"
$arguments = @(
    "--scene", "swiatynia-city",
    "--record-from-modpos=0x$($p2StartModPos.ToString('X4'))",
    "--record-through-modpos=0x$($p2LastModPos.ToString('X4'))",
    "--record-exit-through-modpos",
    "--auto-close-ms=$($TimeoutSeconds * 1000)",
    "--record", $OutputDirectory,
    "--timeline", $timelinePath,
    "--renderer=enhanced",
    "--enhanced-scale=1",
    "--enhanced-depth=on",
    "--enhanced-filter=bilinear",
    "--enhanced-color-space=linear",
    "--enhanced-output=rgba",
    "--lighting-profile=p2-daylight-preview",
    "--enhanced-workers=$Workers"
)
$argumentLine = ($arguments | ForEach-Object {
    ConvertTo-WindowsArgumentLine ([string]$_)
}) -join " "

Write-Host "Running live P2 lighting playback through ModPos 0x$($p2LastModPos.ToString('X4')) with audio enabled"
$process = Start-Process -FilePath $Executable -ArgumentList $argumentLine `
    -WorkingDirectory (Split-Path -Parent $Executable) -PassThru -ErrorAction Stop
if (-not $process.WaitForExit($TimeoutSeconds * 1000)) {
    Stop-Process -Id $process.Id -Force -ErrorAction SilentlyContinue
    throw "Live P2 playback exceeded $TimeoutSeconds seconds"
}
$process.Refresh()
if ($process.ExitCode -ne 0) {
    throw "Live P2 playback exited with code $($process.ExitCode)"
}

$logPath = Join-Path (Split-Path -Parent $Executable) "voodka.log"
$savedLogPath = Join-Path $OutputDirectory "voodka.log"
if (-not (Test-Path -LiteralPath $logPath -PathType Leaf)) {
    throw "Application log is missing: $logPath"
}
Copy-Item -LiteralPath $logPath -Destination $savedLogPath -Force
$logText = Get-Content -LiteralPath $savedLogPath -Raw
if ($logText -notmatch '\[lighting\] profile=p2-daylight-preview scene=P2 light=camera-point') {
    throw "The P2 camera-light profile was not selected"
}
if ($logText -notmatch '\[render\] enhanced presentation routes geometry=([0-9]+) compatibility=([0-9]+) fallback=([0-9]+)') {
    throw "Enhanced presentation route counters are missing"
}
$geometryPresentations = [uint64]$Matches[1]
$compatibilityPresentations = [uint64]$Matches[2]
$rendererFallbackPresentations = [uint64]$Matches[3]
if ($geometryPresentations -eq 0 -or $rendererFallbackPresentations -ne 0) {
    throw "P2 playback had no enhanced geometry or used renderer fallback"
}
if ($logText -notmatch '\[audio-asm\] stopped: device_frames=([0-9]+) underruns=([0-9]+) markers=([0-9]+)') {
    throw "Audio shutdown counters are missing"
}
$audioDeviceFrames = [uint64]$Matches[1]
$audioUnderruns = [uint64]$Matches[2]
$audioMarkers = [uint64]$Matches[3]
if ($audioDeviceFrames -eq 0 -or $audioUnderruns -ne 0) {
    throw "Audio produced no device frames or reported underruns"
}

$framesPath = Join-Path $OutputDirectory "frames.raw"
$metadataPath = Join-Path $OutputDirectory "frames.csv"
foreach ($requiredPath in @($framesPath, $metadataPath, $timelinePath)) {
    if (-not (Test-Path -LiteralPath $requiredPath -PathType Leaf)) {
        throw "Live P2 playback did not produce $(Split-Path -Leaf $requiredPath)"
    }
}
$rawBytes = (Get-Item -LiteralPath $framesPath).Length
if (($rawBytes % $indexedFrameBytes) -ne 0) {
    throw "Indexed frame recording contains a partial frame"
}
$rawFrameCount = [uint64]($rawBytes / $indexedFrameBytes)
$frameRows = @(Import-Csv -LiteralPath $metadataPath)
if ($frameRows.Count -eq 0 -or $frameRows.Count -ne $rawFrameCount) {
    throw "Frame metadata count does not match the recorded indexed stream"
}

$minimumModPos = [uint32]::MaxValue
$maximumModPos = [uint32]0
$fallbackFrames = [uint64]0
$unshadedFrames = [uint64]0
$intervalsUs = [System.Collections.Generic.List[double]]::new()
$previousQpcUs = $null
foreach ($row in $frameRows) {
    $modpos = [uint32]$row.modpos
    if ($modpos -lt $minimumModPos) { $minimumModPos = $modpos }
    if ($modpos -gt $maximumModPos) { $maximumModPos = $modpos }
    if ([uint64]$row.fallback -ne 0) { $fallbackFrames++ }
    if ([uint64]$row.shaded_samples -eq 0) { $unshadedFrames++ }
    $qpcUs = [uint64]$row.qpc_us
    if ($null -ne $previousQpcUs) {
        if ($qpcUs -le $previousQpcUs) {
            throw "Recorded presentation QPC values are not strictly increasing"
        }
        $intervalsUs.Add([double]($qpcUs - $previousQpcUs))
    }
    $previousQpcUs = $qpcUs
}
if ($minimumModPos -lt $p2StartModPos -or $maximumModPos -ne $p2LastModPos) {
    throw "Capture ModPos range 0x$($minimumModPos.ToString('X4'))..0x$($maximumModPos.ToString('X4')) does not cover the P2 window"
}
if ($fallbackFrames -ne 0) {
    throw "P2 capture reported $fallbackFrames enhanced-renderer fallback frames"
}
if ($unshadedFrames -ne 0) {
    throw "P2 capture reported $unshadedFrames frames with no shaded samples"
}
$effectiveWorkerCounts = @($frameRows | ForEach-Object {
    [uint32]$_.worker_count
} | Sort-Object -Unique)
if ($effectiveWorkerCounts.Count -ne 1 -or $effectiveWorkerCounts[0] -eq 0) {
    throw "P2 capture did not retain one nonzero worker count across the run"
}
$effectiveWorkers = [uint32]$effectiveWorkerCounts[0]

$timelineRows = [System.Collections.Generic.List[object]]::new()
[uint64]$expectedTimelineFrame = 1
[uint64]$previousTimelineQpcUs = 0
[uint64]$previousAudioElapsedUs = 0
[uint32]$previousTimelineModPos = 0
foreach ($line in [System.IO.File]::ReadLines($timelinePath)) {
    $trimmed = $line.Trim()
    if (-not $trimmed -or $trimmed.StartsWith("#")) { continue }
    $fields = @($trimmed -split '\s+')
    if ($fields.Count -ne 4) { throw "Invalid timeline row: $line" }
    $frame = [uint64]$fields[0]
    $qpcUs = [uint64]$fields[1]
    $modpos = [uint32]$fields[2]
    $audioElapsedUs = [uint64]$fields[3]
    if ($frame -ne $expectedTimelineFrame -or
        $qpcUs -le $previousTimelineQpcUs -or
        ($expectedTimelineFrame -gt 1 -and
            $modpos -lt $previousTimelineModPos) -or
        $audioElapsedUs -lt $previousAudioElapsedUs) {
        throw "Timeline frame, QPC, ModPos, or audio time is not monotone at row $expectedTimelineFrame"
    }
    $timelineRows.Add([pscustomobject]@{
        Frame = $frame
        QpcUs = $qpcUs
        ModPos = $modpos
        AudioElapsedUs = $audioElapsedUs
    })
    $expectedTimelineFrame++
    $previousTimelineQpcUs = $qpcUs
    $previousTimelineModPos = $modpos
    $previousAudioElapsedUs = $audioElapsedUs
}
if ($timelineRows.Count -eq 0) { throw "Timeline recording is empty" }

function Get-NearestRankPercentile([double[]]$Values, [double]$Fraction) {
    if ($Values.Count -eq 0) { return 0.0 }
    $ordered = @($Values | Sort-Object)
    $index = [Math]::Max(0, [Math]::Min(
        $ordered.Count - 1,
        [int][Math]::Ceiling($Fraction * $ordered.Count) - 1))
    return [double]$ordered[$index]
}

$executableSha256 = (Get-FileHash -LiteralPath $Executable -Algorithm SHA256).Hash.ToLowerInvariant()
$framesSha256 = (Get-FileHash -LiteralPath $framesPath -Algorithm SHA256).Hash.ToLowerInvariant()
$metadataSha256 = (Get-FileHash -LiteralPath $metadataPath -Algorithm SHA256).Hash.ToLowerInvariant()
$timelineSha256 = (Get-FileHash -LiteralPath $timelinePath -Algorithm SHA256).Hash.ToLowerInvariant()
$processors = @(Get-CimInstance -ClassName Win32_Processor)
$cpuName = if ($processors.Count -gt 0) {
    (@($processors | ForEach-Object { $_.Name.Trim() } | Sort-Object -Unique) -join "; ")
} else {
    "unknown"
}
$physicalCores = [uint32](($processors | Measure-Object -Property NumberOfCores -Sum).Sum)
$logicalProcessors = [uint32](($processors | Measure-Object -Property NumberOfLogicalProcessors -Sum).Sum)
$summary = [ordered]@{
    scene = "P2"
    lighting_profile = "p2-daylight-preview"
    light_source = "camera-point"
    playback = "live-paced-audio-enabled"
    cpu_name = $cpuName
    physical_cores = $physicalCores
    logical_processors = $logicalProcessors
    selected_workers = $Workers
    effective_workers = $effectiveWorkers
    modpos_first = "0x$($minimumModPos.ToString('X4'))"
    modpos_last = "0x$($maximumModPos.ToString('X4'))"
    presentations = $frameRows.Count
    geometry_presentations = $geometryPresentations
    compatibility_presentations = $compatibilityPresentations
    renderer_fallback_presentations = $rendererFallbackPresentations
    fallback_frames = $fallbackFrames
    zero_shading_frames = $unshadedFrames
    audio_device_frames = $audioDeviceFrames
    audio_underruns = $audioUnderruns
    audio_markers = $audioMarkers
    timeline_rows = $timelineRows.Count
    presentation_interval_p50_us = [Math]::Round((Get-NearestRankPercentile $intervalsUs.ToArray() 0.50), 3)
    presentation_interval_p95_us = [Math]::Round((Get-NearestRankPercentile $intervalsUs.ToArray() 0.95), 3)
    presentation_interval_p99_us = [Math]::Round((Get-NearestRankPercentile $intervalsUs.ToArray() 0.99), 3)
    executable_sha256 = $executableSha256
    frames_sha256 = $framesSha256
    metadata_sha256 = $metadataSha256
    timeline_sha256 = $timelineSha256
}
$summaryPath = Join-Path $OutputDirectory "capture-summary.json"
$summary | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath $summaryPath -Encoding ascii
$summary.GetEnumerator() | Format-Table Name, Value -AutoSize
Write-Host "Capture summary: $summaryPath"
