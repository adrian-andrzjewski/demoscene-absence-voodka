[CmdletBinding()]
param(
    [ValidateSet("P2", "P5")]
    [string]$Scene = "P2",
    [switch]$DisableLighting,
    [ValidateSet("default", "p2-daylight-preview", "p5-camera-light-preview", "camera-source-preview")]
    [string]$LightingProfile = "default",
    [ValidateSet("paired", "scalar")]
    [string]$LightingPairMode = "paired",
    [ValidateSet("default", "fixed", "adaptive")]
    [string]$Quality = "default",
    [switch]$RequireLightingRateAction,
    [switch]$RequireLightingRateReuse,
    [switch]$TimingOnly,
    [switch]$ProfileStages,
    [string]$Executable,
    [string]$OutputDirectory,
    [ValidateRange(1, 8)]
    [int]$Workers = 4,
    [ValidateSet("auto", "1", "2", "4", "8")]
    [string]$TileClaimBatch = "auto",
    [ValidateRange(30, 180)]
    [int]$TimeoutSeconds = 180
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
$sceneConfiguration = if ($Scene -eq "P2") {
    [pscustomobject]@{
        Name = "P2"
        SceneSlug = "swiatynia-city"
        LightingProfile = "p2-daylight-preview"
        StartModPos = [uint32]0x0400
        LastModPos = [uint32]0x0B3F
    }
} else {
    [pscustomobject]@{
        Name = "P5"
        SceneSlug = "torus-village"
        LightingProfile = "p5-camera-light-preview"
        StartModPos = [uint32]0x1400
        LastModPos = [uint32]0x1B3F
    }
}
$useDefaultLightingProfile = $LightingProfile -eq "default"
$selectedLightingProfile = if ($useDefaultLightingProfile) {
    "camera-source-preview"
} else {
    $LightingProfile
}
if ($selectedLightingProfile -ne "camera-source-preview" -and
    $selectedLightingProfile -ne $sceneConfiguration.LightingProfile) {
    throw "$selectedLightingProfile is not valid for $Scene"
}
if ($RequireLightingRateAction -and
    ($DisableLighting -or $Quality -ne "adaptive")) {
    throw "-RequireLightingRateAction requires lit adaptive playback"
}
if ($RequireLightingRateReuse -and
    ($DisableLighting -or $Quality -ne "adaptive")) {
    throw "-RequireLightingRateReuse requires lit adaptive playback"
}
if ($DisableLighting -and $LightingPairMode -ne "paired") {
    throw "-LightingPairMode scalar requires lighting to be enabled"
}
if ($TimingOnly -and $RequireLightingRateReuse) {
    throw "-RequireLightingRateReuse needs per-frame recording; omit -TimingOnly"
}
if ([string]::IsNullOrWhiteSpace($OutputDirectory)) {
    $stamp = [DateTime]::UtcNow.ToString("yyyyMMdd-HHmmss")
    $OutputDirectory = Join-Path $repoRoot "port\build\$($Scene.ToLowerInvariant())-lighting-live-$stamp"
}
$OutputDirectory = [System.IO.Path]::GetFullPath($OutputDirectory)
if (Test-Path -LiteralPath $OutputDirectory) {
    if ((Get-ChildItem -LiteralPath $OutputDirectory -Force | Measure-Object).Count -ne 0) {
        throw "Output directory must be new or empty: $OutputDirectory"
    }
} else {
    New-Item -ItemType Directory -Path $OutputDirectory | Out-Null
}

[int]$indexedFrameBytes = 320 * 200 + 768
$timelinePath = Join-Path $OutputDirectory "timeline.txt"
$arguments = @(
    "--scene", $sceneConfiguration.SceneSlug,
    "--record-from-modpos=0x$($sceneConfiguration.StartModPos.ToString('X4'))",
    "--record-through-modpos=0x$($sceneConfiguration.LastModPos.ToString('X4'))",
    "--record-exit-through-modpos",
    "--auto-close-ms=$($TimeoutSeconds * 1000)",
    "--timeline", $timelinePath,
    "--renderer=enhanced",
    "--enhanced-scale=1",
    "--enhanced-depth=on",
    "--enhanced-filter=bilinear",
    "--enhanced-color-space=linear",
    "--enhanced-output=rgba",
    "--enhanced-workers=$Workers"
)
if (-not $TimingOnly) {
    $arguments += "--record", $OutputDirectory
}
if (-not $DisableLighting) {
    $arguments += "--lighting-pair-mode=$LightingPairMode"
    if (-not $useDefaultLightingProfile) {
        $arguments += "--lighting-profile=$selectedLightingProfile"
    }
} else {
    # Enhanced mode defaults to camera-source-legacy-look-preview. Select
    # disabled explicitly so the baseline remains unlit as defaults evolve.
    $arguments += "--lighting-profile=disabled"
}
if ($Quality -ne "default") {
    $arguments += "--enhanced-quality=$Quality"
}
if ($TileClaimBatch -ne "auto") {
    $arguments += "--enhanced-tile-batch=$TileClaimBatch"
}
if ($ProfileStages) {
    $arguments += "--profile", $OutputDirectory
}
$argumentLine = ($arguments | ForEach-Object {
    ConvertTo-WindowsArgumentLine ([string]$_)
}) -join " "

$renderMode = if ($DisableLighting) { "unlit enhanced baseline" } else { "$selectedLightingProfile camera-light profile" }
$captureMode = if ($TimingOnly) {
    if ($ProfileStages) { "timeline-only with stage profiling" } else { "timeline-only" }
} elseif ($ProfileStages) {
    "recorded diagnostic with stage profiling"
} else {
    "recorded diagnostic"
}
Write-Host "Running live $Scene $renderMode quality=$Quality mode=$captureMode through ModPos 0x$($sceneConfiguration.LastModPos.ToString('X4')) with audio enabled"
if (-not $DisableLighting) {
    Write-Host "Lighting pair mode: $LightingPairMode"
}
$process = Start-Process -FilePath $Executable -ArgumentList $argumentLine `
    -WorkingDirectory (Split-Path -Parent $Executable) -PassThru -ErrorAction Stop
if (-not $process.WaitForExit($TimeoutSeconds * 1000)) {
    Stop-Process -Id $process.Id -Force -ErrorAction SilentlyContinue
    throw "Live $Scene playback exceeded $TimeoutSeconds seconds"
}
$process.Refresh()
if ($process.ExitCode -ne 0) {
    throw "Live $Scene playback exited with code $($process.ExitCode)"
}

$logPath = Join-Path (Split-Path -Parent $Executable) "voodka.log"
$savedLogPath = Join-Path $OutputDirectory "voodka.log"
if (-not (Test-Path -LiteralPath $logPath -PathType Leaf)) {
    throw "Application log is missing: $logPath"
}
Copy-Item -LiteralPath $logPath -Destination $savedLogPath -Force
$logText = Get-Content -LiteralPath $savedLogPath -Raw
$expectedLightingLog = if ($useDefaultLightingProfile) {
    '\[lighting\] profile=camera-source-legacy-look-preview P1/P5=legacy-palette P2/P3/P4/P8=camera-source'
} elseif ($selectedLightingProfile -eq "camera-source-preview") {
    '\[lighting\] profile=camera-source-preview scenes=P1,P2,P3,P4,P5,P8 light=camera-point'
} else {
    "\[lighting\] profile=$([Regex]::Escape($selectedLightingProfile)) scene=$Scene light=camera-point"
}
if (-not $DisableLighting -and $logText -notmatch $expectedLightingLog) {
    throw "The $Scene camera-light profile was not selected"
}
if (-not $DisableLighting -and
    $logText -notmatch ("\[lighting\] pair_mode={0}" -f
        [Regex]::Escape($LightingPairMode))) {
    throw "The renderer did not select lighting pair mode $LightingPairMode"
}
if ($TileClaimBatch -ne "auto" -and
    $logText -notmatch ("\[renderer-benchmark\] tile-claim-batch=" +
        [Regex]::Escape($TileClaimBatch) + "(?:\r?\n|$)")) {
    throw "The enhanced renderer did not select tile claim batch $TileClaimBatch"
}
$expectedQuality = switch ($Quality) {
    "fixed" { "fixed" }
    "adaptive" { "adaptive" }
    default { "adaptive-no-lower-tier" }
}
$expectedQualityLog = "\[app\] renderer=enhanced[^\r\n]*quality=$([Regex]::Escape($expectedQuality))"
if ($logText -notmatch $expectedQualityLog) {
    throw "The enhanced renderer did not select quality mode $expectedQuality"
}
if ($DisableLighting -and
    $logText -match '\[lighting\] profile=.*light=camera-point') {
    throw "The $Scene unlit baseline unexpectedly selected a camera light"
}
if ($logText -notmatch '\[render\] enhanced presentation routes geometry=([0-9]+) compatibility=([0-9]+) fallback=([0-9]+)') {
    throw "Enhanced presentation route counters are missing"
}
$geometryPresentations = [uint64]$Matches[1]
$compatibilityPresentations = [uint64]$Matches[2]
$rendererFallbackPresentations = [uint64]$Matches[3]
if ($geometryPresentations -eq 0 -or $rendererFallbackPresentations -ne 0) {
    throw "$Scene playback had no enhanced geometry or used renderer fallback"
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
$sceneModPositions = @([regex]::Matches(
    $logText, '\[scene\].*?modpos=0x([0-9A-Fa-f]+)') |
    ForEach-Object { [Convert]::ToUInt32($_.Groups[1].Value, 16) })
if ($sceneModPositions.Count -eq 0) {
    throw "Live $Scene playback did not report scene ModPos progress"
}
$maximumObservedSceneModPos = [uint32](
    ($sceneModPositions | Measure-Object -Maximum).Maximum)
$qualityTransitionPattern = '\[quality\] transition=(degrade|recover) frame=([0-9]+) p95-us=([0-9]+) level=([0-9]+)/([0-9]+) actions=0x([0-9A-Fa-f]{8}) applied-scale=([0-9]+) next-scale=([0-9]+)'
$qualityTransitions = @([regex]::Matches($logText, $qualityTransitionPattern) |
    ForEach-Object {
        [pscustomobject]@{
            transition = $_.Groups[1].Value
            frame = [uint64]$_.Groups[2].Value
            p95_us = [uint64]$_.Groups[3].Value
            level = [uint32]$_.Groups[4].Value
            level_count = [uint32]$_.Groups[5].Value
            actions = [Convert]::ToUInt32($_.Groups[6].Value, 16)
            applied_scale = [uint32]$_.Groups[7].Value
            next_scale = [uint32]$_.Groups[8].Value
        }
    })
$lightingRateTransitions = @($qualityTransitions | Where-Object {
    ($_.actions -band 0x10) -ne 0
})
if ($RequireLightingRateAction -and $lightingRateTransitions.Count -eq 0) {
    throw "Adaptive playback completed without applying the lower-lighting-rate action"
}

$framesPath = Join-Path $OutputDirectory "frames.raw"
$metadataPath = Join-Path $OutputDirectory "frames.csv"
$frameRows = @()
$minimumModPos = [uint32]::MaxValue
$maximumModPos = [uint32]0
$fallbackFrames = $null
$unshadedFrames = $null
$unshadedPrefixFrames = $null
$unshadedAfterLightingFrames = $null
$rendererFrameCount = $null
$lightingRateActiveFrames = $null
$lightingEvaluations = $null
$lightingRateActiveEvaluations = $null
$fullRateLightingEvaluations = $null
$lightingRateReusedSamples = $null
$effectiveWorkers = $null
$intervalsUs = [System.Collections.Generic.List[double]]::new()

if (-not $TimingOnly) {
    foreach ($requiredPath in @($framesPath, $metadataPath)) {
        if (-not (Test-Path -LiteralPath $requiredPath -PathType Leaf)) {
            throw "Live $Scene playback did not produce $(Split-Path -Leaf $requiredPath)"
        }
    }
    $frameMetricRows = @(Import-Csv -LiteralPath $metadataPath)
    $rawBytes = (Get-Item -LiteralPath $framesPath).Length
    if (($rawBytes % $indexedFrameBytes) -ne 0) {
        throw "Indexed frame recording contains a partial frame"
    }
    $rawFrameCount = [uint64]($rawBytes / $indexedFrameBytes)
    if ($frameMetricRows.Count -eq 0 -or
        $frameMetricRows.Count -ne $rawFrameCount) {
        throw "Frame metadata count does not match the recorded indexed stream"
    }
    $metadataProperties = @($frameMetricRows[0].PSObject.Properties |
        ForEach-Object { $_.Name })
    if ("lighting_rate_active" -notin $metadataProperties -or
        "lighting_evaluations" -notin $metadataProperties -or
        "lighting_reused_samples" -notin $metadataProperties) {
        throw "Recorded frame metadata does not include lighting-rate counters"
    }

    $frameRows = $frameMetricRows
    $fallbackFrames = [uint64]0
    $unshadedFrames = [uint64]0
    $unshadedPrefixFrames = [uint64]0
    $unshadedAfterLightingFrames = [uint64]0
    $rendererFrameCount = [uint64]0
    $lightingRateActiveFrames = [uint64]0
    $lightingEvaluations = [uint64]0
    $lightingRateActiveEvaluations = [uint64]0
    $fullRateLightingEvaluations = [uint64]0
    $lightingRateReusedSamples = [uint64]0
    $lightingStarted = $false
    $previousQpcUs = $null
    foreach ($row in $frameRows) {
        $modpos = [uint32]$row.modpos
        if ($modpos -lt $minimumModPos) { $minimumModPos = $modpos }
        if ($modpos -gt $maximumModPos) { $maximumModPos = $modpos }
        if ([uint64]$row.fallback -ne 0) { $fallbackFrames++ }
        if ([uint64]$row.shaded_samples -eq 0) {
            $unshadedFrames++
            if ($lightingStarted) { $unshadedAfterLightingFrames++ }
            else { $unshadedPrefixFrames++ }
        } else {
            $lightingStarted = $true
        }
        $qpcUs = [uint64]$row.qpc_us
        if ($null -ne $previousQpcUs) {
            if ($qpcUs -le $previousQpcUs) {
                throw "Recorded presentation QPC values are not strictly increasing"
            }
            $intervalsUs.Add([double]($qpcUs - $previousQpcUs))
        }
        $previousQpcUs = $qpcUs
    }
    $renderedFrameGroups = @($frameRows |
        Where-Object { [uint64]$_.renderer_frame -gt 0 } |
        Group-Object -Property renderer_frame)
    foreach ($frameGroup in $renderedFrameGroups) {
        $row = $frameGroup.Group[0]
        $rendererFrameCount++
        $frameLightingEvaluations = [uint64]$row.lighting_evaluations
        $lightingEvaluations += $frameLightingEvaluations
        if ([uint32]$row.lighting_rate_active -eq 0) {
            $fullRateLightingEvaluations += $frameLightingEvaluations
            continue
        }
        $lightingRateActiveFrames++
        $lightingRateActiveEvaluations += $frameLightingEvaluations
        $lightingRateReusedSamples += [uint64]$row.lighting_reused_samples
    }
    if ($RequireLightingRateReuse -and $lightingRateReusedSamples -eq 0) {
        throw "Adaptive playback activated the lighting-rate tier but reused no lighting samples"
    }
    if ($minimumModPos -lt $sceneConfiguration.StartModPos -or
        ($maximumModPos -lt $sceneConfiguration.LastModPos -and
         $maximumObservedSceneModPos -lt $sceneConfiguration.LastModPos)) {
        throw "Playback did not reach the $Scene endpoint: captured through 0x$($maximumModPos.ToString('X4')), scene clock through 0x$($maximumObservedSceneModPos.ToString('X4'))"
    }
    if ($fallbackFrames -ne 0) {
        throw "$Scene capture reported $fallbackFrames enhanced-renderer fallback frames"
    }
    if (-not $DisableLighting -and
        (-not $lightingStarted -or $unshadedAfterLightingFrames -ne 0 -or
         ($Scene -eq "P2" -and $unshadedPrefixFrames -ne 0))) {
        throw "$Scene capture has no lit geometry, unshaded frames after lighting begins, or an unexpected unshaded prefix"
    }
    $effectiveWorkerCounts = @($frameRows | ForEach-Object {
        [uint32]$_.worker_count
    } | Sort-Object -Unique)
    if ($effectiveWorkerCounts.Count -ne 1 -or $effectiveWorkerCounts[0] -eq 0) {
        throw "P2 capture did not retain one nonzero worker count across the run"
    }
    $effectiveWorkers = [uint32]$effectiveWorkerCounts[0]
}
if (-not (Test-Path -LiteralPath $timelinePath -PathType Leaf)) {
    throw "Live $Scene playback did not produce timeline.txt"
}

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
$sceneTimelineRows = @($timelineRows | Where-Object {
    $_.ModPos -ge $sceneConfiguration.StartModPos -and
    $_.ModPos -le $sceneConfiguration.LastModPos
})
if ($sceneTimelineRows.Count -eq 0) {
    throw "Timeline did not include any $Scene frames"
}
if ($TimingOnly) {
    $minimumModPos = [uint32]$sceneTimelineRows[0].ModPos
    $lastModPosInScene = [uint32]$sceneTimelineRows[0].ModPos
    foreach ($row in $sceneTimelineRows) {
        if ($row.ModPos -lt $minimumModPos) {
            $minimumModPos = [uint32]$row.ModPos
        }
        if ($row.ModPos -gt $lastModPosInScene) {
            $lastModPosInScene = [uint32]$row.ModPos
        }
    }
    $timelineMaximumModPos = [uint32]$timelineRows[$timelineRows.Count - 1].ModPos
    $maximumModPos = [uint32][Math]::Min(
        [uint32]$sceneConfiguration.LastModPos,
        [uint32][Math]::Max($lastModPosInScene, $timelineMaximumModPos))
    if ($minimumModPos -lt $sceneConfiguration.StartModPos -or
        ($maximumModPos -lt $sceneConfiguration.LastModPos -and
         $maximumObservedSceneModPos -lt $sceneConfiguration.LastModPos)) {
        throw "Playback did not reach the $Scene endpoint: timeline through 0x$($maximumModPos.ToString('X4')), scene clock through 0x$($maximumObservedSceneModPos.ToString('X4'))"
    }
    for ($index = 1; $index -lt $sceneTimelineRows.Count; $index++) {
        $interval = [uint64]$sceneTimelineRows[$index].QpcUs -
            [uint64]$sceneTimelineRows[$index - 1].QpcUs
        if ($interval -eq 0) {
            throw "Timeline-only presentation QPC values are not strictly increasing"
        }
        $intervalsUs.Add([double]$interval)
    }
}

function Get-NearestRankPercentile([double[]]$Values, [double]$Fraction) {
    if ($Values.Count -eq 0) { return 0.0 }
    $ordered = @($Values | Sort-Object)
    $index = [Math]::Max(0, [Math]::Min(
        $ordered.Count - 1,
        [int][Math]::Ceiling($Fraction * $ordered.Count) - 1))
    return [double]$ordered[$index]
}

$executableSha256 = Get-Sha256Hex -LiteralPath $Executable
$framesSha256 = if (Test-Path -LiteralPath $framesPath -PathType Leaf) {
    Get-Sha256Hex -LiteralPath $framesPath
} else { $null }
$metadataSha256 = if (Test-Path -LiteralPath $metadataPath -PathType Leaf) {
    Get-Sha256Hex -LiteralPath $metadataPath
} else { $null }
$timelineSha256 = Get-Sha256Hex -LiteralPath $timelinePath
$stageProfileMetricsPath = Join-Path $OutputDirectory "metrics.csv"
$stageProfileMetricsSha256 = $null
$stageProfileFrameCount = $null
if ($ProfileStages) {
    if (-not (Test-Path -LiteralPath $stageProfileMetricsPath -PathType Leaf)) {
        throw "Live $Scene playback did not produce stage profile metrics"
    }
    $stageProfileRows = @(Import-Csv -LiteralPath $stageProfileMetricsPath)
    if ($stageProfileRows.Count -eq 0) {
        throw "Live $Scene stage profile is empty"
    }
    $stageProfileFrameCount = $stageProfileRows.Count
    $stageProfileMetricsSha256 = Get-Sha256Hex -LiteralPath $stageProfileMetricsPath
}
$processors = @(Get-CimInstance -ClassName Win32_Processor)
$cpuName = if ($processors.Count -gt 0) {
    (@($processors | ForEach-Object { $_.Name.Trim() } | Sort-Object -Unique) -join "; ")
} else {
    "unknown"
}
$physicalCores = [uint32](($processors | Measure-Object -Property NumberOfCores -Sum).Sum)
$logicalProcessors = [uint32](($processors | Measure-Object -Property NumberOfLogicalProcessors -Sum).Sum)
$summary = [ordered]@{
    scene = $Scene
    lighting_profile = if ($DisableLighting) { "disabled" } else { $selectedLightingProfile }
    lighting_pair_mode = if ($DisableLighting) { "not-applicable" } else { $LightingPairMode }
    light_source = if ($DisableLighting) { "none" } else { "camera-point" }
    quality_mode = $Quality
    capture_mode = if ($TimingOnly) {
        if ($ProfileStages) { "timeline-only-profiled" } else { "timeline-only-unprofiled" }
    } elseif ($ProfileStages) {
        "recorded-diagnostic-profiled"
    } else {
        "recorded-diagnostic"
    }
    enhanced_scale = 1
    quality_transitions = $qualityTransitions
    lighting_rate_action_observed = ($lightingRateTransitions.Count -gt 0)
    renderer_frames = $rendererFrameCount
    lighting_rate_active_renderer_frames = $lightingRateActiveFrames
    lighting_evaluations = $lightingEvaluations
    lighting_rate_active_evaluations = $lightingRateActiveEvaluations
    full_rate_lighting_evaluations = $fullRateLightingEvaluations
    lighting_reused_samples = $lightingRateReusedSamples
    playback = "live-paced-audio-enabled"
    cpu_name = $cpuName
    physical_cores = $physicalCores
    logical_processors = $logicalProcessors
    selected_workers = $Workers
    tile_claim_batch = $TileClaimBatch
    stage_profile_frames = $stageProfileFrameCount
    stage_profile_metrics_sha256 = $stageProfileMetricsSha256
    effective_workers = $effectiveWorkers
    modpos_first = "0x$($minimumModPos.ToString('X4'))"
    modpos_last = "0x$($maximumModPos.ToString('X4'))"
    scene_event_max_modpos = "0x$($maximumObservedSceneModPos.ToString('X4'))"
    presentations = if ($TimingOnly) {
        $sceneTimelineRows.Count
    } else { $frameRows.Count }
    geometry_presentations = $geometryPresentations
    compatibility_presentations = $compatibilityPresentations
    renderer_fallback_presentations = $rendererFallbackPresentations
    fallback_frames = $fallbackFrames
    zero_shading_frames = $unshadedFrames
    unshaded_prefix_frames = $unshadedPrefixFrames
    unshaded_after_lighting_frames = $unshadedAfterLightingFrames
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
