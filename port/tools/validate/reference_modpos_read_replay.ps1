[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [ValidateSet("P1", "P2", "P3", "P4", "P5", "P6", "P7", "P8")]
    [string]$Scene,
    [string]$Executable,
    [Parameter(Mandatory = $true)]
    [string]$OutputDirectory,
    [switch]$CameraSourceReplay,
    [ValidateRange(1, 8)]
    [int]$Workers = 4,
    [ValidateRange(60, 600)]
    [int]$TimeoutSeconds = 240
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

if ($CameraSourceReplay -and $Scene -notin @("P1", "P2", "P3", "P4", "P5", "P8")) {
    throw "The camera-source lighting profile supports P1, P2, P3, P4, P5, and P8; $Scene has no mesh lighting adapter"
}

$sceneId = [int]$Scene.Substring(1)
$catalogPath = Join-Path $repoRoot "port\demo\voodka\timeline\scene_catalog.def"
$catalogPattern = '^VK_SCENE\([^,]+,\s*{0},\s*"([^"]+)",' -f $sceneId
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
$sceneSlugMatch = [regex]::Match($catalogLine, '^VK_SCENE\([^,]+,\s*\d+,\s*"([^"]+)",')
$sceneSlug = $sceneSlugMatch.Groups[1].Value
$startModPos = [Convert]::ToUInt32($catalogMatch.Groups[1].Value.Substring(2), 16)
$endModPos = [Convert]::ToUInt32($catalogMatch.Groups[2].Value.Substring(2), 16)

$OutputDirectory = [System.IO.Path]::GetFullPath($OutputDirectory)
if (Test-Path -LiteralPath $OutputDirectory) {
    if ((Get-ChildItem -LiteralPath $OutputDirectory -Force |
            Measure-Object).Count -ne 0) {
        throw "Output directory must be new or empty: $OutputDirectory"
    }
} else {
    New-Item -ItemType Directory -Path $OutputDirectory | Out-Null
}

$captureDirectory = Join-Path $OutputDirectory "capture"
$replayDirectory = Join-Path $OutputDirectory "replay"
New-Item -ItemType Directory -Path $captureDirectory | Out-Null
New-Item -ItemType Directory -Path $replayDirectory | Out-Null
$timelinePath = Join-Path $captureDirectory "timeline.txt"
$modPosReadTracePath = Join-Path $captureDirectory "modpos-reads.txt"

function Invoke-ReferenceCapture(
    [string]$RunDirectory,
    [string[]]$AdditionalArguments,
    [string]$RunName,
    [ValidateSet("exact", "enhanced")]
    [string]$Renderer = "exact"
) {
    $arguments = @(
        "--scene", $sceneSlug,
        ("--record-from-modpos=0x{0:X4}" -f $startModPos),
        ("--record-through-modpos=0x{0:X4}" -f $endModPos),
        "--record-exit-through-modpos",
        ("--auto-close-ms={0}" -f ($TimeoutSeconds * 1000)),
        ("--renderer={0}" -f $Renderer),
        "--record", $RunDirectory
    ) + $AdditionalArguments
    $argumentLine = ($arguments | ForEach-Object {
        ConvertTo-WindowsArgumentLine ([string]$_)
    }) -join " "
    Write-Host ("Running {0} {1} playback for {2}" -f $RunName, $Renderer, $Scene)
    $process = Start-Process -FilePath $Executable `
        -ArgumentList $argumentLine `
        -WorkingDirectory (Split-Path -Parent $Executable) `
        -PassThru -ErrorAction Stop
    if (-not $process.WaitForExit($TimeoutSeconds * 1000)) {
        Stop-Process -Id $process.Id -Force -ErrorAction SilentlyContinue
        throw "$RunName exceeded $TimeoutSeconds seconds"
    }
    $process.Refresh()
    if ($process.ExitCode -ne 0) {
        throw "$RunName exited with code $($process.ExitCode)"
    }
    $applicationLog = Join-Path (Split-Path -Parent $Executable) "voodka.log"
    $savedLog = Join-Path $RunDirectory "voodka.log"
    if (-not (Test-Path -LiteralPath $applicationLog -PathType Leaf)) {
        throw "$RunName application log is missing"
    }
    Copy-Item -LiteralPath $applicationLog -Destination $savedLog -Force
    foreach ($requiredPath in @(
            (Join-Path $RunDirectory "frames.csv"),
            (Join-Path $RunDirectory "frames.raw"))) {
        if (-not (Test-Path -LiteralPath $requiredPath -PathType Leaf)) {
            throw "$RunName did not produce $(Split-Path -Leaf $requiredPath)"
        }
    }
    return Get-Content -LiteralPath $savedLog -Raw
}

$captureLog = Invoke-ReferenceCapture $captureDirectory @(
    "--timeline", $timelinePath,
    "--timeline-modpos-reads", $modPosReadTracePath
) "live-capture"
if ($captureLog -notmatch '\[app\] renderer=exact' -or
    $captureLog -notmatch '\[timeline\] ModPos read trace recorded=([0-9]+) overflow=0 valid=1') {
    throw "Live capture did not select exact mode or complete its ModPos read trace"
}
$capturedModPosReadCount = [uint64]$Matches[1]
if ($capturedModPosReadCount -eq 0) {
    throw "Live capture recorded no ModPos reads"
}

$replayLog = Invoke-ReferenceCapture $replayDirectory @(
    "--timeline-replay", $timelinePath,
    "--timeline-replay-fast",
    "--timeline-replay-modpos-reads", $modPosReadTracePath,
    "--timeline", (Join-Path $replayDirectory "timeline.txt")
) "event-replay"
if ($replayLog -notmatch '\[timeline\] ModPos read replay consumed=([0-9]+) expected=([0-9]+) overruns=([0-9]+) valid=1') {
    throw "Event replay did not consume the captured ModPos read trace exactly"
}
$replayedReadCount = [uint64]$Matches[1]
$expectedReadCount = [uint64]$Matches[2]
$replayOverruns = [uint64]$Matches[3]
if ($replayedReadCount -ne $capturedModPosReadCount -or
    $expectedReadCount -ne $capturedModPosReadCount -or
    $replayOverruns -ne 0) {
    throw "ModPos read replay count did not match the capture"
}

$captureRows = @(Import-Csv -LiteralPath (Join-Path $captureDirectory "frames.csv"))
$replayRows = @(Import-Csv -LiteralPath (Join-Path $replayDirectory "frames.csv"))
if ($captureRows.Count -eq 0 -or $captureRows.Count -ne $replayRows.Count) {
    throw "Capture/replay presentation counts differ ($($captureRows.Count)/$($replayRows.Count))"
}
$mismatchCount = 0
$firstMismatch = $null
for ($index = 0; $index -lt $captureRows.Count; $index++) {
    $captureRow = $captureRows[$index]
    $replayRow = $replayRows[$index]
    if ($captureRow.modpos -ne $replayRow.modpos -or
        $captureRow.index_hash_fnv1a64 -ne $replayRow.index_hash_fnv1a64 -or
        $captureRow.palette_hash_fnv1a64 -ne $replayRow.palette_hash_fnv1a64) {
        $mismatchCount++
        if (-not $firstMismatch) {
            $firstMismatch = [pscustomobject]@{
                Presentation = $index
                CaptureModPos = $captureRow.modpos
                ReplayModPos = $replayRow.modpos
                CaptureIndexHash = $captureRow.index_hash_fnv1a64
                ReplayIndexHash = $replayRow.index_hash_fnv1a64
                CapturePaletteHash = $captureRow.palette_hash_fnv1a64
                ReplayPaletteHash = $replayRow.palette_hash_fnv1a64
            }
        }
    }
}
$captureRawHash = (Get-FileHash -LiteralPath (Join-Path $captureDirectory "frames.raw") -Algorithm SHA256).Hash.ToLowerInvariant()
$replayRawHash = (Get-FileHash -LiteralPath (Join-Path $replayDirectory "frames.raw") -Algorithm SHA256).Hash.ToLowerInvariant()
$summary = [ordered]@{
    scene = $Scene
    scene_slug = $sceneSlug
    playback = "exact-reference-live-capture-and-ModPos-event-replay"
    start_modpos = "0x$($startModPos.ToString('X4'))"
    end_modpos = "0x$($endModPos.ToString('X4'))"
    modpos_read_events = $capturedModPosReadCount
    replayed_modpos_read_events = $replayedReadCount
    replay_overruns = $replayOverruns
    presentations = $captureRows.Count
    replay_presentations = $replayRows.Count
    image_palette_hash_mismatches = $mismatchCount
    first_mismatch = $firstMismatch
    capture_raw_sha256 = $captureRawHash
    replay_raw_sha256 = $replayRawHash
    raw_capture_replay_match = $captureRawHash -eq $replayRawHash
    executable_sha256 = (Get-FileHash -LiteralPath $Executable -Algorithm SHA256).Hash.ToLowerInvariant()
}
$summaryPath = Join-Path $OutputDirectory "replay-summary.json"
$summary | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath $summaryPath -Encoding utf8
$summary.GetEnumerator() | Format-Table Name, Value -AutoSize
Write-Host "Replay summary: $summaryPath"
if ($mismatchCount -ne 0 -or $captureRawHash -ne $replayRawHash) {
    throw "$Scene exact event replay changed $mismatchCount rendered frame/palette hashes"
}

if ($CameraSourceReplay) {
    $cameraSourceDirectory = Join-Path $OutputDirectory "camera-source"
    New-Item -ItemType Directory -Path $cameraSourceDirectory | Out-Null
    $cameraSourceTimelinePath = Join-Path $cameraSourceDirectory "timeline.txt"
    $cameraSourceLog = Invoke-ReferenceCapture $cameraSourceDirectory @(
        "--timeline-replay", $timelinePath,
        "--timeline-replay-fast",
        "--timeline-replay-modpos-reads", $modPosReadTracePath,
        "--timeline", $cameraSourceTimelinePath,
        "--enhanced-scale=1",
        "--enhanced-depth=on",
        "--enhanced-filter=bilinear",
        "--enhanced-color-space=linear",
        "--enhanced-output=rgba",
        "--enhanced-quality=fixed",
        ("--enhanced-workers={0}" -f $Workers),
        "--lighting-profile=camera-source-preview",
        "--diag", $cameraSourceDirectory
    ) "camera-source-event-replay" "enhanced"

    if ($cameraSourceLog -notmatch '\[app\] renderer=enhanced' -or
        $cameraSourceLog -notmatch '\[lighting\] profile=camera-source-preview scenes=P1,P2,P3,P4,P5,P8 light=camera-point') {
        throw "$Scene aligned replay did not select the enhanced camera-source profile"
    }
    if ($cameraSourceLog -notmatch '\[timeline\] ModPos read replay consumed=([0-9]+) expected=([0-9]+) overruns=([0-9]+) valid=1') {
        throw "$Scene camera-source replay did not consume the captured ModPos read trace exactly"
    }
    $cameraReadCount = [uint64]$Matches[1]
    $cameraExpectedReadCount = [uint64]$Matches[2]
    $cameraReplayOverruns = [uint64]$Matches[3]
    if ($cameraReadCount -ne $capturedModPosReadCount -or
        $cameraExpectedReadCount -ne $capturedModPosReadCount -or
        $cameraReplayOverruns -ne 0) {
        throw "$Scene camera-source replay consumed a different ModPos event sequence"
    }

    $cameraRows = @(Import-Csv -LiteralPath (Join-Path $cameraSourceDirectory "frames.csv"))
    if ($cameraRows.Count -eq 0 -or $cameraRows.Count -ne $captureRows.Count) {
        throw "$Scene exact/camera-source presentation counts differ ($($captureRows.Count)/$($cameraRows.Count))"
    }

    $alignedPresentations = 0
    $presentationSequenceMismatches = 0
    $firstPresentationMismatch = $null
    $cameraRendererFrame = [uint64]0
    $cameraLitFrames = 0
    $cameraFallbackFrames = 0
    $cameraRenderedRows = [System.Collections.Generic.List[object]]::new()
    for ($index = 0; $index -lt $cameraRows.Count; $index++) {
        $exactRow = $captureRows[$index]
        $cameraRow = $cameraRows[$index]
        if ($exactRow.vbl_frame -eq $cameraRow.vbl_frame -and
            $exactRow.modpos -eq $cameraRow.modpos) {
            $alignedPresentations++
        } else {
            $presentationSequenceMismatches++
            if (-not $firstPresentationMismatch) {
                $firstPresentationMismatch = [pscustomobject]@{
                    present_index = $index
                    exact_vbl_frame = $exactRow.vbl_frame
                    exact_modpos = $exactRow.modpos
                    camera_vbl_frame = $cameraRow.vbl_frame
                    camera_modpos = $cameraRow.modpos
                }
            }
        }

        $rendererFrame = [uint64]$cameraRow.renderer_frame
        if ($rendererFrame -gt $cameraRendererFrame) {
            $cameraRendererFrame = $rendererFrame
            $cameraRenderedRows.Add($cameraRow)
            if ([uint64]$cameraRow.shaded_samples -gt 0) { $cameraLitFrames++ }
            if ([uint64]$cameraRow.fallback -ne 0) { $cameraFallbackFrames++ }
        }
    }
    if ($alignedPresentations -ne $captureRows.Count) {
        throw "$Scene exact/camera-source presentations are not fully VBL+ModPos aligned; $alignedPresentations of $($captureRows.Count) rows matched. Captures were retained for diagnosis."
    }
    if ($cameraLitFrames -eq 0 -or $cameraFallbackFrames -ne 0) {
        throw "$Scene camera-source replay did not produce lit renderer frames without fallback"
    }
    if ($cameraRenderedRows.Count -lt 4) {
        throw "$Scene camera-source replay produced fewer than four enhanced frames for matched visual review"
    }

    $rgbaPath = Join-Path $cameraSourceDirectory "frame_cpu_rgba.raw"
    $expectedRgbaBytes = [uint64](4 * 320 * 200 * 4)
    if (-not (Test-Path -LiteralPath $rgbaPath -PathType Leaf) -or
        (Get-Item -LiteralPath $rgbaPath).Length -ne $expectedRgbaBytes) {
        throw "$Scene camera-source replay did not capture four complete CPU RGBA tail frames"
    }

    $pairedImageDirectory = Join-Path $cameraSourceDirectory "paired-images"
    $exactImageDirectory = Join-Path $pairedImageDirectory "exact"
    $cameraImageStagingDirectory = Join-Path $pairedImageDirectory "camera-source-staging"
    $cameraImageDirectory = Join-Path $pairedImageDirectory "camera-source"
    New-Item -ItemType Directory -Path $exactImageDirectory | Out-Null
    New-Item -ItemType Directory -Path $cameraImageStagingDirectory | Out-Null
    New-Item -ItemType Directory -Path $cameraImageDirectory | Out-Null

    $tailRows = @($cameraRenderedRows | Select-Object -Last 4)
    $frames2img = Join-Path (Split-Path -Parent $Executable) "frames2img.exe"
    if (-not (Test-Path -LiteralPath $frames2img -PathType Leaf)) {
        throw "frames2img is missing next to VOODKA_REFERENCE.exe: $frames2img"
    }
    $exactFramesPath = Join-Path $captureDirectory "frames.raw"
    $rgbaConverter = Join-Path $repoRoot "port\tools\validate\lighting_profile_rgba_to_png.py"
    $imagePairs = [System.Collections.Generic.List[object]]::new()
    for ($index = 0; $index -lt $tailRows.Count; $index++) {
        $row = $tailRows[$index]
        $presentIndex = [uint64]$row.present_index
        & $frames2img $exactFramesPath $exactImageDirectory ([string]$presentIndex) "1"
        if ($LASTEXITCODE -ne 0) {
            throw "$Scene exact-frame conversion failed for presentation $presentIndex"
        }
        $exactImageName = "frame_{0:D5}.png" -f $presentIndex
        $cameraImageName = "camera_{0:D5}_modpos_{1:X4}.png" -f $presentIndex, ([uint32]$row.modpos)
        $imagePairs.Add([pscustomobject]@{
            tail_index = $index
            present_index = $presentIndex
            vbl_frame = [uint64]$row.vbl_frame
            modpos = "0x{0:X4}" -f ([uint32]$row.modpos)
            renderer_frame = [uint64]$row.renderer_frame
            exact_image = "exact/$exactImageName"
            camera_source_image = "camera-source/$cameraImageName"
        })
    }
    & python $rgbaConverter $rgbaPath $cameraImageStagingDirectory 320 200
    if ($LASTEXITCODE -ne 0) {
        throw "$Scene enhanced CPU RGBA image conversion failed"
    }
    $stagedImages = @(Get-ChildItem -LiteralPath $cameraImageStagingDirectory -Filter "frame_*.png" | Sort-Object Name)
    if ($stagedImages.Count -ne $tailRows.Count) {
        throw "$Scene camera-source image count does not match the captured renderer-frame tail"
    }
    for ($index = 0; $index -lt $stagedImages.Count; $index++) {
        $destinationName = $imagePairs[$index].camera_source_image.Split("/")[-1]
        Move-Item -LiteralPath $stagedImages[$index].FullName `
            -Destination (Join-Path $cameraImageDirectory $destinationName)
    }
    $imagePairs | Export-Csv -LiteralPath (Join-Path $pairedImageDirectory "aligned-tail-frames.csv") `
        -NoTypeInformation -Encoding utf8

    $cameraSummary = [ordered]@{
        scene = $Scene
        comparison = "exact-live-capture versus camera-source replay from identical timeline and per-read ModPos trace"
        renderer = "enhanced"
        lighting_profile = "camera-source-preview"
        worker_count = $Workers
        exact_presentations = $captureRows.Count
        camera_source_presentations = $cameraRows.Count
        vbl_modpos_aligned_presentations = $alignedPresentations
        presentation_sequence_mismatches = $presentationSequenceMismatches
        first_presentation_mismatch = $firstPresentationMismatch
        modpos_read_events = $capturedModPosReadCount
        replayed_modpos_read_events = $cameraReadCount
        replay_overruns = $cameraReplayOverruns
        lit_renderer_frames = $cameraLitFrames
        renderer_fallback_frames = $cameraFallbackFrames
        aligned_tail_images = $imagePairs.Count
        exact_capture_sha256 = $captureRawHash
        exact_timeline_sha256 = (Get-FileHash -LiteralPath $timelinePath -Algorithm SHA256).Hash.ToLowerInvariant()
        modpos_read_trace_sha256 = (Get-FileHash -LiteralPath $modPosReadTracePath -Algorithm SHA256).Hash.ToLowerInvariant()
        camera_source_capture_sha256 = (Get-FileHash -LiteralPath (Join-Path $cameraSourceDirectory "frames.raw") -Algorithm SHA256).Hash.ToLowerInvariant()
    }
    $cameraSummaryPath = Join-Path $cameraSourceDirectory "aligned-capture-summary.json"
    $cameraSummary | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath $cameraSummaryPath -Encoding ascii
    $cameraSummary.GetEnumerator() | Format-Table Name, Value -AutoSize
    Write-Host "Aligned camera-source summary: $cameraSummaryPath"
}
