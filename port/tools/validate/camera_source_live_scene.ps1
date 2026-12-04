[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [ValidateSet("P1", "P2", "P3", "P4", "P5", "P8")]
    [string]$Scene,
    [string]$Executable,
    [Parameter(Mandatory = $true)]
    [string]$OutputDirectory,
    [ValidateRange(0, 8)]
    [int]$Workers = 4,
    [ValidateRange(1, 4)]
    [int]$Scale = 1,
    [ValidateSet("fixed", "adaptive")]
    [string]$Quality = "fixed",
    [ValidateSet("paired", "scalar")]
    [string]$LightingPairMode = "paired",
    [ValidateSet("camera-source-preview", "camera-source-legacy-p1-preview", "camera-source-legacy-look-preview")]
    [string]$LightingProfile = "camera-source-preview",
    [ValidateSet("off", "low", "high")]
    [string]$LightingGtao = "off",
    [ValidateRange(0.01, 100.0)]
    [float]$LightingGtaoRadiusMeters = 0.25,
    [switch]$ProfileStages,
    [switch]$RequireScaleReduction,
    [ValidateRange(30, 240)]
    [int]$TimeoutSeconds = 180,
    [switch]$CompareExactControl
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

if ($RequireScaleReduction -and
    ($Quality -ne "adaptive" -or $Scale -le 1)) {
    throw "-RequireScaleReduction needs -Quality adaptive and -Scale above 1"
}
if ($LightingGtao -ne "off" -and
    ($Scale -ne 1 -or $Quality -ne "fixed")) {
    throw "GTAO live playback requires scale 1 and fixed quality"
}
if ($LightingGtao -ne "off" -and $Scene -eq "P1" -and
    $LightingProfile -eq "camera-source-legacy-p1-preview") {
    throw "P1's legacy-palette profile does not run GTAO"
}
if ($LightingGtao -ne "off" -and
    (($Scene -eq "P1" -or $Scene -eq "P5" -or $Scene -eq "P8") -and
     $LightingProfile -eq "camera-source-legacy-look-preview")) {
    throw "$Scene's legacy-look profile does not run GTAO"
}

$validationModule = Join-Path $PSScriptRoot "p2_lighting_profile_validation.psm1"
Import-Module -Name $validationModule -Force

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..\..\..")).Path
if ([string]::IsNullOrWhiteSpace($Executable)) {
    $Executable = Join-Path $repoRoot "port\build\Release\bin\Release\VOODKA_REFERENCE.exe"
}
$Executable = (Resolve-Path -LiteralPath $Executable).Path

$sceneConfigurations = @{
    P1 = [pscustomobject]@{
        Id = 1; Slug = "oko-szklo"; StartModPos = [uint32]0x0000
        ThroughModPos = [uint32]0x0400
    }
    P2 = [pscustomobject]@{
        Id = 2; Slug = "swiatynia-city"; StartModPos = [uint32]0x0400
        ThroughModPos = [uint32]0x0B3F
    }
    P3 = [pscustomobject]@{
        Id = 3; Slug = "tunel-wygibasy"; StartModPos = [uint32]0x0B40
        ThroughModPos = [uint32]0x0D3E
    }
    P4 = [pscustomobject]@{
        Id = 4; Slug = "processorek-nevosolek"; StartModPos = [uint32]0x0D40
        ThroughModPos = [uint32]0x133E
    }
    P5 = [pscustomobject]@{
        Id = 5; Slug = "torus-ustep-village"; StartModPos = [uint32]0x1400
        ThroughModPos = [uint32]0x1B3F
    }
    P8 = [pscustomobject]@{
        Id = 8; Slug = "nad-czerwonym-lampa"; StartModPos = [uint32]0x2040
        ThroughModPos = [uint32]0x2708
    }
}
$sceneConfiguration = $sceneConfigurations[$Scene]

$catalogPath = Join-Path $repoRoot "port\demo\voodka\timeline\scene_catalog.def"
$catalogPattern = '^VK_SCENE\([^,]+,\s*{0},\s*"{1}",' -f `
    $sceneConfiguration.Id, [regex]::Escape($sceneConfiguration.Slug)
$catalogLine = Get-Content -LiteralPath $catalogPath | Where-Object {
    $_ -match $catalogPattern
} | Select-Object -First 1
if (-not $catalogLine) {
    throw "Scene $Scene does not match the current scene catalog"
}
$catalogMatch = [regex]::Match(
    $catalogLine,
    '^VK_SCENE\([^,]+,\s*\d+,\s*"[^"]+",\s*"[^"]+",\s*(0x[0-9A-Fa-f]+),\s*(0x[0-9A-Fa-f]+),')
if (-not $catalogMatch.Success) {
    throw "Could not parse the $Scene ModPos bounds from the scene catalog"
}
$catalogStart = [Convert]::ToUInt32($catalogMatch.Groups[1].Value.Substring(2), 16)
$catalogEnd = [Convert]::ToUInt32($catalogMatch.Groups[2].Value.Substring(2), 16)
if ($catalogStart -ne $sceneConfiguration.StartModPos -or
    $sceneConfiguration.ThroughModPos -lt $catalogStart -or
    $sceneConfiguration.ThroughModPos -gt $catalogEnd) {
    throw "The $Scene capture window is inconsistent with the scene catalog"
}
$baselinePath = Join-Path $repoRoot `
    ("reference\captures\renderer-contract-baseline\metadata\{0}.frames.csv" -f `
        $Scene.ToLowerInvariant())
if (-not (Test-Path -LiteralPath $baselinePath -PathType Leaf)) {
    throw "The pinned $Scene scene-entry metadata is missing: $baselinePath"
}
$baselineRows = @(Import-Csv -LiteralPath $baselinePath)
if ($baselineRows.Count -eq 0) {
    throw "The pinned $Scene scene-entry metadata is empty"
}
$baselineFirstModPos = [uint32]$baselineRows[0].modpos
$baselineLastModPos = [uint32]$baselineRows[-1].modpos
if ($baselineLastModPos -ne $sceneConfiguration.ThroughModPos) {
    throw "The configured $Scene stop does not match the pinned scene-entry metadata"
}
# Live presentation can begin up to two ModPos rows after the first archived
# scene-entry sample while the selected scene and audio clock settle.
$maximumFirstModPosAdvance = [uint32]2

function Read-TimelineTrace([string]$Path) {
    $rows = [System.Collections.Generic.List[object]]::new()
    [uint64]$expectedFrame = 1
    [uint64]$previousQpcUs = 0
    [uint64]$previousAudioElapsedUs = 0
    [uint32]$previousModPos = 0
    [uint64]$modPosDecreases = 0
    foreach ($line in [System.IO.File]::ReadLines($Path)) {
        $trimmed = $line.Trim()
        if (-not $trimmed -or $trimmed.StartsWith("#")) { continue }
        $fields = @($trimmed -split '\s+')
        if ($fields.Count -ne 4) { throw "Invalid timeline row in $Path`: $line" }
        $frame = [uint64]$fields[0]
        $qpcUs = [uint64]$fields[1]
        $modpos = [uint32]$fields[2]
        $audioElapsedUs = [uint64]$fields[3]
        if ($frame -ne $expectedFrame -or
            $qpcUs -lt $previousQpcUs -or
            $audioElapsedUs -lt $previousAudioElapsedUs) {
            throw "Timeline frame, QPC, or audio time is not monotone in $Path at row $expectedFrame"
        }
        if ($expectedFrame -gt 1 -and $modpos -lt $previousModPos) {
            $modPosDecreases++
        }
        $rows.Add([pscustomobject]@{
            Frame = $frame; QpcUs = $qpcUs; ModPos = $modpos
            AudioElapsedUs = $audioElapsedUs
        })
        $expectedFrame++
        $previousQpcUs = $qpcUs
        $previousModPos = $modpos
        $previousAudioElapsedUs = $audioElapsedUs
    }
    if ($rows.Count -eq 0) { throw "Timeline trace is empty: $Path" }
    return [pscustomobject]@{
        Rows = $rows
        ModPosDecreases = $modPosDecreases
    }
}

$OutputDirectory = [System.IO.Path]::GetFullPath($OutputDirectory)
if (Test-Path -LiteralPath $OutputDirectory) {
    if ((Get-ChildItem -LiteralPath $OutputDirectory -Force |
            Measure-Object).Count -ne 0) {
        throw "Output directory must be new or empty: $OutputDirectory"
    }
} else {
    New-Item -ItemType Directory -Path $OutputDirectory | Out-Null
}

$exactControlOutputDirectory = $null
$exactControlRows = @()
$exactControlTimelineRows = $null
$exactControlMinimumModPos = [uint32]0
$exactControlMaximumModPos = [uint32]0
$exactControlAudioDeviceFrames = [uint64]0
$exactControlAudioUnderruns = [uint64]0
if ($CompareExactControl) {
    $exactControlOutputDirectory = Join-Path $OutputDirectory "exact-control"
    New-Item -ItemType Directory -Path $exactControlOutputDirectory | Out-Null
    $exactControlTimelinePath = Join-Path $exactControlOutputDirectory "timeline.txt"
    $exactControlArguments = @(
        "--scene", $sceneConfiguration.Slug,
        ("--record-from-modpos=0x{0:X4}" -f $sceneConfiguration.StartModPos),
        ("--record-through-modpos=0x{0:X4}" -f $sceneConfiguration.ThroughModPos),
        "--record-exit-through-modpos",
        ("--auto-close-ms={0}" -f ($TimeoutSeconds * 1000)),
        "--renderer=exact",
        "--record", $exactControlOutputDirectory,
        "--timeline", $exactControlTimelinePath
    )
    $exactControlArgumentLine = ($exactControlArguments | ForEach-Object {
        ConvertTo-WindowsArgumentLine ([string]$_)
    }) -join " "
    Write-Host ("Running same-host exact renderer control for {0}" -f $Scene)
    $exactControlProcess = Start-Process -FilePath $Executable `
        -ArgumentList $exactControlArgumentLine `
        -WorkingDirectory (Split-Path -Parent $Executable) -PassThru -ErrorAction Stop
    if (-not $exactControlProcess.WaitForExit($TimeoutSeconds * 1000)) {
        Stop-Process -Id $exactControlProcess.Id -Force -ErrorAction SilentlyContinue
        throw "$Scene exact control exceeded $TimeoutSeconds seconds"
    }
    $exactControlProcess.Refresh()
    if ($exactControlProcess.ExitCode -ne 0) {
        throw "$Scene exact control exited with code $($exactControlProcess.ExitCode)"
    }
    $exactControlLogPath = Join-Path $exactControlOutputDirectory "voodka.log"
    $runtimeLogPath = Join-Path (Split-Path -Parent $Executable) "voodka.log"
    if (-not (Test-Path -LiteralPath $runtimeLogPath -PathType Leaf)) {
        throw "Exact-control application log is missing: $runtimeLogPath"
    }
    Copy-Item -LiteralPath $runtimeLogPath -Destination $exactControlLogPath -Force
    $exactControlLog = Get-Content -LiteralPath $exactControlLogPath -Raw
    if ($exactControlLog -notmatch '\[app\] renderer=exact') {
        throw "$Scene exact-control run did not select the exact renderer"
    }
    if ($exactControlLog -notmatch '\[audio-asm\] stopped: device_frames=([0-9]+) underruns=([0-9]+) markers=([0-9]+)') {
        throw "$Scene exact-control audio shutdown counters are missing"
    }
    $exactControlAudioDeviceFrames = [uint64]$Matches[1]
    $exactControlAudioUnderruns = [uint64]$Matches[2]
    if ($exactControlAudioDeviceFrames -eq 0 -or $exactControlAudioUnderruns -ne 0) {
        throw "$Scene exact control had no audio output or reported underruns"
    }
    $exactControlMetadataPath = Join-Path $exactControlOutputDirectory "frames.csv"
    foreach ($requiredPath in @(
            $exactControlMetadataPath,
            (Join-Path $exactControlOutputDirectory "frames.raw"),
            $exactControlTimelinePath)) {
        if (-not (Test-Path -LiteralPath $requiredPath -PathType Leaf)) {
            throw "$Scene exact control did not produce $(Split-Path -Leaf $requiredPath)"
        }
    }
    $exactControlRows = @(Import-Csv -LiteralPath $exactControlMetadataPath)
    if ($exactControlRows.Count -eq 0) {
        throw "$Scene exact-control presentation metadata is empty"
    }
    $exactControlModPositions = @($exactControlRows | ForEach-Object {
        [uint32]$_.modpos
    })
    $exactControlMinimumModPos = [uint32](($exactControlModPositions | Measure-Object -Minimum).Minimum)
    $exactControlMaximumModPos = [uint32](($exactControlModPositions | Measure-Object -Maximum).Maximum)
    $exactControlTimeline = Read-TimelineTrace $exactControlTimelinePath
    $exactControlTimelineRows = $exactControlTimeline.Rows
    if ($exactControlTimelineRows[-1].ModPos -lt $sceneConfiguration.ThroughModPos) {
        throw "$Scene exact-control audio timeline did not reach its configured endpoint"
    }
}

$timelinePath = Join-Path $OutputDirectory "timeline.txt"
$arguments = @(
    "--scene", $sceneConfiguration.Slug,
    ("--record-from-modpos=0x{0:X4}" -f $sceneConfiguration.StartModPos),
    ("--record-through-modpos=0x{0:X4}" -f $sceneConfiguration.ThroughModPos),
    "--record-exit-through-modpos",
    ("--auto-close-ms={0}" -f ($TimeoutSeconds * 1000)),
    "--renderer=enhanced",
    ("--enhanced-scale={0}" -f $Scale),
    "--enhanced-depth=on",
    "--enhanced-filter=bilinear",
    "--enhanced-color-space=linear",
    "--enhanced-output=rgba",
    ("--lighting-profile={0}" -f $LightingProfile),
    ("--lighting-pair-mode={0}" -f $LightingPairMode),
    ("--enhanced-quality={0}" -f $Quality),
    ("--enhanced-workers={0}" -f $Workers),
    "--record", $OutputDirectory,
    "--timeline", $timelinePath,
    "--diag", $OutputDirectory
)
if ($LightingGtao -ne "off") {
    $arguments += "--lighting-gtao=$LightingGtao"
    $radiusToken = $LightingGtaoRadiusMeters.ToString(
        "R", [System.Globalization.CultureInfo]::InvariantCulture)
    $arguments += "--lighting-gtao-radius-meters=$radiusToken"
}
if ($ProfileStages) {
    $arguments += "--profile", $OutputDirectory
}
$argumentLine = ($arguments | ForEach-Object {
    ConvertTo-WindowsArgumentLine ([string]$_)
}) -join " "

Write-Host ("Running full live {0} camera-source playback through ModPos 0x{1:X4} with audio enabled (scale {2}, {3} quality, {4} workers)" -f `
    $Scene, $sceneConfiguration.ThroughModPos, $Scale, $Quality, $Workers)
Write-Host "Lighting pair mode: $LightingPairMode"
$process = Start-Process -FilePath $Executable -ArgumentList $argumentLine `
    -WorkingDirectory (Split-Path -Parent $Executable) -PassThru -ErrorAction Stop
if (-not $process.WaitForExit($TimeoutSeconds * 1000)) {
    Stop-Process -Id $process.Id -Force -ErrorAction SilentlyContinue
    throw "$Scene camera-source playback exceeded $TimeoutSeconds seconds"
}
$process.Refresh()
if ($process.ExitCode -ne 0) {
    throw "$Scene camera-source playback exited with code $($process.ExitCode)"
}

$logPath = Join-Path (Split-Path -Parent $Executable) "voodka.log"
$savedLogPath = Join-Path $OutputDirectory "voodka.log"
if (-not (Test-Path -LiteralPath $logPath -PathType Leaf)) {
    throw "Application log is missing: $logPath"
}
Copy-Item -LiteralPath $logPath -Destination $savedLogPath -Force
$logText = Get-Content -LiteralPath $savedLogPath -Raw
if ($LightingProfile -eq "camera-source-preview" -and
    $logText -notmatch '\[lighting\] profile=camera-source-preview scenes=P1,P2,P3,P4,P5,P8 light=camera-point') {
    throw "The unified camera-source profile was not selected"
}
if ($LightingProfile -eq "camera-source-legacy-p1-preview" -and
    $logText -notmatch '\[lighting\] profile=camera-source-legacy-p1-preview P1=legacy-palette P2/P3/P4/P5/P8=camera-source') {
    throw "The P1 legacy-look camera-source profile was not selected"
}
if ($LightingProfile -eq "camera-source-legacy-look-preview" -and
    $logText -notmatch '\[lighting\] profile=camera-source-legacy-look-preview P1/P5/P8=legacy-palette P2/P3/P4=camera-source') {
    throw "The scene-aware legacy-look profile was not selected"
}
if ($logText -notmatch ("\[lighting\] pair_mode={0}" -f
        [Regex]::Escape($LightingPairMode))) {
    throw "The requested lighting pair mode was not selected"
}
if ($LightingGtao -ne "off") {
    $expectedGtaoRadiusLog = $LightingGtaoRadiusMeters.ToString(
        "F3", [System.Globalization.CultureInfo]::InvariantCulture)
    $expectedGtaoLogPattern = "\[lighting\] gtao={0} samples=\d+ radius_m={1} " -f `
        [Regex]::Escape($LightingGtao),
        [Regex]::Escape($expectedGtaoRadiusLog)
    if ($logText -notmatch $expectedGtaoLogPattern) {
        throw "The requested GTAO profile was not selected at $expectedGtaoRadiusLog m"
    }
}
if ($logText -notmatch '\[render\] enhanced presentation routes geometry=([0-9]+) compatibility=([0-9]+) fallback=([0-9]+)') {
    throw "Enhanced presentation route counters are missing"
}
$geometryPresentations = [uint64]$Matches[1]
$compatibilityPresentations = [uint64]$Matches[2]
$rendererFallbackPresentations = [uint64]$Matches[3]
$p1UsesLegacyPalette = $Scene -eq "P1" -and
    $LightingProfile -in @(
        "camera-source-legacy-p1-preview", "camera-source-legacy-look-preview")
if ((-not $p1UsesLegacyPalette -and $geometryPresentations -eq 0) -or
    $rendererFallbackPresentations -ne 0) {
    throw "$Scene playback did not present the selected enhanced scene route or used renderer fallback"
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
$qualityTransitionMatches = [regex]::Matches(
    $logText,
    '\[quality\] transition=(degrade|recover) frame=([0-9]+) p95-us=([0-9]+) level=([0-9]+)/([0-9]+) actions=0x([0-9a-fA-F]+) applied-scale=([0-9]+) next-scale=([0-9]+)')
$qualityTransitionEvents = @($qualityTransitionMatches | ForEach-Object {
    [pscustomobject]@{
        transition = $_.Groups[1].Value
        frame = [uint64]$_.Groups[2].Value
        window_p95_us = [uint64]$_.Groups[3].Value
        quality_level = [uint32]$_.Groups[4].Value
        quality_level_count = [uint32]$_.Groups[5].Value
        active_actions = [Convert]::ToUInt32($_.Groups[6].Value, 16)
        applied_scale = [uint32]$_.Groups[7].Value
        next_scale = [uint32]$_.Groups[8].Value
    }
})
if ($RequireScaleReduction -and
    -not @($qualityTransitionEvents | Where-Object {
        $_.next_scale -lt $Scale
    }).Count) {
    throw "Adaptive quality did not lower raster scale during $Scene playback"
}

$framesPath = Join-Path $OutputDirectory "frames.raw"
$metadataPath = Join-Path $OutputDirectory "frames.csv"
$rgbaPath = Join-Path $OutputDirectory "frame_cpu_rgba.raw"
$cpuDimensions = [regex]::Match(
    $logText, 'enhanced CPU RGBA capture width=([0-9]+) height=([0-9]+)')
if (-not $cpuDimensions.Success -or
    [uint32]$cpuDimensions.Groups[1].Value -ne 320 -or
    [uint32]$cpuDimensions.Groups[2].Value -ne 200) {
    throw "The CPU-side RGBA diagnostic capture is missing or has unexpected dimensions"
}
foreach ($requiredPath in @($framesPath, $metadataPath, $timelinePath, $rgbaPath)) {
    if (-not (Test-Path -LiteralPath $requiredPath -PathType Leaf)) {
        throw "Live $Scene playback did not produce $(Split-Path -Leaf $requiredPath)"
    }
}
if ($ProfileStages -and
    -not (Test-Path -LiteralPath (Join-Path $OutputDirectory "metrics.csv") -PathType Leaf)) {
    throw "Profile-stage capture did not produce metrics.csv"
}
$frameBytes = [uint64](320 * 200 + 768)
$rawBytes = [uint64](Get-Item -LiteralPath $framesPath).Length
if (($rawBytes % $frameBytes) -ne 0) {
    throw "Indexed frame recording contains a partial frame"
}
$rawFrameCount = [uint64]($rawBytes / $frameBytes)
$frameRows = @(Import-Csv -LiteralPath $metadataPath)
if ($frameRows.Count -eq 0 -or $frameRows.Count -ne $rawFrameCount) {
    throw "Frame metadata count does not match the recorded indexed stream"
}
$expectedRgbaBytes = [uint64](4 * 320 * 200 * 4)
if ((Get-Item -LiteralPath $rgbaPath).Length -ne $expectedRgbaBytes) {
    throw "The CPU RGBA diagnostic stream is not four complete 320 x 200 frames"
}

$minimumModPos = [uint32]::MaxValue
$maximumModPos = [uint32]0
$fallbackFrames = [uint64]0
$renderedFrames = [uint64]0
$presentationsWithoutNewRendererStats = [uint64]0
$litFrames = [uint64]0
$qpcIntervalsUs = [System.Collections.Generic.List[double]]::new()
$newRendererIntervalsUs = [System.Collections.Generic.List[double]]::new()
$noNewRendererStatsIntervalsUs = [System.Collections.Generic.List[double]]::new()
$subMicrosecondPresentationIntervals = [uint64]0
$previousQpcUs = $null
$previousRendererFrameId = [uint64]0
$enhancedFrameIdGaps = [uint64]0
$workerCounts = [System.Collections.Generic.HashSet[uint32]]::new()
foreach ($row in $frameRows) {
    $modpos = [uint32]$row.modpos
    if ($modpos -lt $minimumModPos) { $minimumModPos = $modpos }
    if ($modpos -gt $maximumModPos) { $maximumModPos = $modpos }
    $rendererFrameId = [uint64]$row.renderer_frame
    $hasNewRendererStats =
        $rendererFrameId -gt $previousRendererFrameId
    if ($rendererFrameId -lt $previousRendererFrameId) {
        throw "Enhanced renderer frame IDs regressed in the presentation metadata"
    }
    if ($hasNewRendererStats) {
        if ($previousRendererFrameId -gt 0 -and
            $rendererFrameId -gt $previousRendererFrameId + 1) {
            $enhancedFrameIdGaps +=
                $rendererFrameId - $previousRendererFrameId - 1
        }
        $renderedFrames++
        [void]$workerCounts.Add([uint32]$row.worker_count)
        if ([uint64]$row.fallback -ne 0) { $fallbackFrames++ }
        # shaded_samples also counts indexed compatibility raster work. Use
        # the explicit lighting counter so palette-authored P1 frames are not
        # mistaken for camera-source lighting evaluations.
        if ([uint64]$row.lighting_evaluations -gt 0) { $litFrames++ }
        $previousRendererFrameId = $rendererFrameId
    } else {
        $presentationsWithoutNewRendererStats++
    }
    $qpcUs = [uint64]$row.qpc_us
    if ($null -ne $previousQpcUs) {
        if ($qpcUs -lt $previousQpcUs) {
            throw "Recorded presentation QPC values regressed"
        }
        if ($qpcUs -eq $previousQpcUs) {
            # qpc_us is stored at microsecond precision, so distinct high
            # resolution timestamps can quantize to the same value. Preserve
            # monotone validation but omit unresolved intervals from percentiles.
            $subMicrosecondPresentationIntervals++
        } else {
            $intervalUs = [double]($qpcUs - $previousQpcUs)
            $qpcIntervalsUs.Add($intervalUs)
            if ($hasNewRendererStats) {
                $newRendererIntervalsUs.Add($intervalUs)
            } else {
                $noNewRendererStatsIntervalsUs.Add($intervalUs)
            }
        }
    }
    $previousQpcUs = $qpcUs
}
if (($newRendererIntervalsUs.Count +
     $noNewRendererStatsIntervalsUs.Count) -ne $qpcIntervalsUs.Count) {
    throw ("Renderer-frame interval buckets do not partition " +
        "the measured presentation intervals")
}
$sceneMetadataTerminalComplete =
    $minimumModPos -ge $sceneConfiguration.StartModPos -and
    $minimumModPos -ge $baselineFirstModPos -and
    $minimumModPos -le $baselineFirstModPos + $maximumFirstModPosAdvance -and
    $maximumModPos -eq $sceneConfiguration.ThroughModPos
if ($fallbackFrames -ne 0 -or $renderedFrames -eq 0) {
    throw "$Scene playback had renderer fallback frames or no enhanced renderer frames"
}
$sceneUsesLegacyPalette =
    ($Scene -eq "P1" -and $LightingProfile -in @(
        "camera-source-legacy-p1-preview", "camera-source-legacy-look-preview")) -or
    (($Scene -eq "P5" -or $Scene -eq "P8") -and
     $LightingProfile -eq "camera-source-legacy-look-preview")
if ((-not $sceneUsesLegacyPalette -and $litFrames -eq 0) -or
    ($sceneUsesLegacyPalette -and $litFrames -ne 0)) {
    throw "$Scene shading count does not match the selected lighting profile"
}
if ($workerCounts.Count -ne 1 -or $workerCounts.Contains([uint32]0)) {
    throw "$Scene playback did not retain one nonzero effective worker count for the full capture"
}
if ($Workers -ne 0 -and -not $workerCounts.Contains([uint32]$Workers)) {
    throw "$Scene playback did not retain the selected worker count for the full capture"
}

$timelineEvidence = Read-TimelineTrace $timelinePath
$timelineRows = $timelineEvidence.Rows
$timelineModPosDecreases = $timelineEvidence.ModPosDecreases
if ($timelineRows.Count -eq 0 -or
    $timelineRows[$timelineRows.Count - 1].ModPos -lt $sceneConfiguration.ThroughModPos -or
    $timelineRows[$timelineRows.Count - 1].AudioElapsedUs -eq 0) {
    throw "The synchronized audio timeline does not reach the configured scene boundary"
}
$audioTimelineTerminalModPos = [uint32]$timelineRows[$timelineRows.Count - 1].ModPos
$exactControlMetadataMatches = $false
$exactControlAudioTerminalModPos = [uint32]0
$exactControlAudioTerminalMatches = $false
$exactControlMatches = $false
if ($CompareExactControl) {
    $exactControlAudioTerminal =
        $exactControlTimelineRows[$exactControlTimelineRows.Count - 1]
    $exactControlAudioTerminalModPos = [uint32]$exactControlAudioTerminal.ModPos
    $exactControlMetadataMatches =
        $minimumModPos -eq $exactControlMinimumModPos -and
        $maximumModPos -eq $exactControlMaximumModPos
    $exactControlAudioTerminalMatches =
        $audioTimelineTerminalModPos -eq $exactControlAudioTerminalModPos
    $exactControlMatches =
        $exactControlMetadataMatches -and $exactControlAudioTerminalMatches
}
$sceneEndpointAccepted = $sceneMetadataTerminalComplete -or $exactControlMatches
$endpointValidationMode = if ($sceneMetadataTerminalComplete) {
    "historical-pinned-baseline"
} elseif ($exactControlMatches) {
    "same-host-reference-exact-control"
} else {
    "unmet"
}

function Get-NearestRankPercentile([double[]]$Values, [double]$Fraction) {
    if ($Values.Count -eq 0) { return 0.0 }
    $ordered = @($Values | Sort-Object)
    $index = [Math]::Max(0, [Math]::Min(
        $ordered.Count - 1,
        [int][Math]::Ceiling($Fraction * $ordered.Count) - 1))
    return [double]$ordered[$index]
}

$converter = Join-Path $PSScriptRoot "lighting_profile_rgba_to_png.py"
$imageDirectory = Join-Path $OutputDirectory "images"
& python $converter $rgbaPath $imageDirectory 320 200
if ($LASTEXITCODE -ne 0) {
    throw "CPU RGBA-to-PNG conversion failed"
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
    scene_slug = $sceneConfiguration.Slug
    lighting_profile = $LightingProfile
    lighting_pair_mode = $LightingPairMode
    lighting_gtao = $LightingGtao
    lighting_gtao_radius_m = $LightingGtaoRadiusMeters
    playback = "live-paced-audio-enabled"
    selected_quality = $Quality
    selected_scale = $Scale
    cpu_name = $cpuName
    physical_cores = $physicalCores
    logical_processors = $logicalProcessors
    selected_workers = $Workers
    effective_workers = [uint32]@($workerCounts)[0]
    modpos_first = "0x$($minimumModPos.ToString('X4'))"
    modpos_last = "0x$($maximumModPos.ToString('X4'))"
    scene_metadata_terminal_complete = $sceneMetadataTerminalComplete
    scene_metadata_terminal_shortfall = [uint32][Math]::Max(
        0, [int64]$sceneConfiguration.ThroughModPos - [int64]$maximumModPos)
    scene_endpoint_accepted = $sceneEndpointAccepted
    endpoint_validation_mode = $endpointValidationMode
    exact_control_enabled = [bool]$CompareExactControl
    exact_control_modpos_first = if ($CompareExactControl) {
        "0x$($exactControlMinimumModPos.ToString('X4'))"
    } else { $null }
    exact_control_modpos_last = if ($CompareExactControl) {
        "0x$($exactControlMaximumModPos.ToString('X4'))"
    } else { $null }
    exact_control_audio_terminal_modpos = if ($CompareExactControl) {
        "0x$($exactControlAudioTerminalModPos.ToString('X4'))"
    } else { $null }
    exact_control_metadata_matches = $exactControlMetadataMatches
    exact_control_audio_terminal_matches = $exactControlAudioTerminalMatches
    exact_control_audio_device_frames = $exactControlAudioDeviceFrames
    exact_control_audio_underruns = $exactControlAudioUnderruns
    quality_transition_count = $qualityTransitionEvents.Count
    quality_transition_events = @($qualityTransitionEvents)
    audio_timeline_terminal_modpos = "0x$($audioTimelineTerminalModPos.ToString('X4'))"
    audio_timeline_reaches_scene_terminal =
        $audioTimelineTerminalModPos -ge $sceneConfiguration.ThroughModPos
    baseline_first_modpos = "0x$($baselineFirstModPos.ToString('X4'))"
    baseline_last_modpos = "0x$($baselineLastModPos.ToString('X4'))"
    presentations = $frameRows.Count
    process_geometry_route_count = $geometryPresentations
    process_compatibility_route_count = $compatibilityPresentations
    enhanced_frame_events = $renderedFrames
    presentations_without_new_renderer_stats = $presentationsWithoutNewRendererStats
    enhanced_frame_id_gaps = $enhancedFrameIdGaps
    lit_frames = $litFrames
    zero_shading_frames = $renderedFrames - $litFrames
    renderer_fallback_presentations = $rendererFallbackPresentations
    fallback_frames = $fallbackFrames
    audio_device_frames = $audioDeviceFrames
    audio_underruns = $audioUnderruns
    audio_markers = $audioMarkers
    timeline_rows = $timelineRows.Count
    timeline_modpos_decreases = $timelineModPosDecreases
    presentation_interval_p50_us = [Math]::Round((Get-NearestRankPercentile $qpcIntervalsUs.ToArray() 0.50), 3)
    presentation_interval_p95_us = [Math]::Round((Get-NearestRankPercentile $qpcIntervalsUs.ToArray() 0.95), 3)
    presentation_interval_p99_us = [Math]::Round((Get-NearestRankPercentile $qpcIntervalsUs.ToArray() 0.99), 3)
    new_renderer_interval_count = $newRendererIntervalsUs.Count
    new_renderer_interval_p50_us = [Math]::Round(
        (Get-NearestRankPercentile $newRendererIntervalsUs.ToArray() 0.50),
        3)
    new_renderer_interval_p95_us = [Math]::Round(
        (Get-NearestRankPercentile $newRendererIntervalsUs.ToArray() 0.95),
        3)
    new_renderer_interval_p99_us = [Math]::Round(
        (Get-NearestRankPercentile $newRendererIntervalsUs.ToArray() 0.99),
        3)
    no_new_renderer_stats_interval_count = $noNewRendererStatsIntervalsUs.Count
    no_new_renderer_stats_interval_p50_us = [Math]::Round(
        (Get-NearestRankPercentile $noNewRendererStatsIntervalsUs.ToArray() 0.50),
        3)
    no_new_renderer_stats_interval_p95_us = [Math]::Round(
        (Get-NearestRankPercentile $noNewRendererStatsIntervalsUs.ToArray() 0.95),
        3)
    no_new_renderer_stats_interval_p99_us = [Math]::Round(
        (Get-NearestRankPercentile $noNewRendererStatsIntervalsUs.ToArray() 0.99),
        3)
    presentation_intervals_below_qpc_resolution = $subMicrosecondPresentationIntervals
    executable_sha256 = Get-Sha256Hex -LiteralPath $Executable
    frames_sha256 = Get-Sha256Hex -LiteralPath $framesPath
    metadata_sha256 = Get-Sha256Hex -LiteralPath $metadataPath
    timeline_sha256 = Get-Sha256Hex -LiteralPath $timelinePath
    cpu_rgba_sha256 = Get-Sha256Hex -LiteralPath $rgbaPath
}
$summaryPath = Join-Path $OutputDirectory "capture-summary.json"
$summary | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath $summaryPath -Encoding ascii
$summary.GetEnumerator() | Format-Table Name, Value -AutoSize
Write-Host "CPU RGBA tail images: $imageDirectory"
Write-Host "Capture summary: $summaryPath"
if (-not $sceneEndpointAccepted) {
    throw ("{0} captured presentation ModPos 0x{1:X4}..0x{2:X4}; configured endpoint is 0x{3:X4}. Audio timeline terminal is 0x{4:X4}." -f `
        $Scene, $minimumModPos, $maximumModPos, $sceneConfiguration.ThroughModPos,
        $audioTimelineTerminalModPos)
}
if ($enhancedFrameIdGaps -ne 0) {
    throw "$Scene capture skipped $enhancedFrameIdGaps enhanced renderer frame IDs"
}
