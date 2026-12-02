[CmdletBinding()]
param(
    [string]$Executable,
    [string]$TimelineFixture,
    [string]$OutputDirectory,
    [ValidateSet("P2", "P5")]
    [string]$Scene = "P2",
    [ValidateSet("p2-daylight-preview", "p5-camera-light-preview", "camera-source-preview")]
    [string]$LightingProfile,
    [ValidateSet("auto", "1", "2", "4", "8")]
    [string]$TileClaimBatch = "auto",
    [int[]]$WorkerCounts = @(1, 4, 0)
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"
$validationModule = Join-Path $PSScriptRoot "p2_lighting_profile_validation.psm1"
Import-Module -Name $validationModule -Force

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..\..\..")).Path
if ([string]::IsNullOrWhiteSpace($Executable)) {
    $Executable = Join-Path $repoRoot "port\build\Release\bin\Release\VOODKA_REFERENCE.exe"
}
$sceneConfig = if ($Scene -eq "P2") {
    [pscustomobject]@{
        Slug = "swiatynia-city"
        Profile = "p2-daylight-preview"
        StartModPos = [uint32]0x0510
        StopModPos = [uint32]0x0525
        RequiredFollowingModPos = [uint32]0x0526
        Timeline = "p2.timeline.txt"
    }
} else {
    [pscustomobject]@{
        Slug = "torus-ustep-village"
        Profile = "p5-camera-light-preview"
        StartModPos = [uint32]0x1600
        StopModPos = [uint32]0x1620
        RequiredFollowingModPos = [uint32]0x1621
        Timeline = "p5.timeline.txt"
    }
}
$selectedLightingProfile = if ([string]::IsNullOrWhiteSpace($LightingProfile)) {
    $sceneConfig.Profile
} else {
    $LightingProfile
}
if ($selectedLightingProfile -ne $sceneConfig.Profile -and
    $selectedLightingProfile -ne "camera-source-preview") {
    throw "$selectedLightingProfile is not valid for $Scene"
}
if ([string]::IsNullOrWhiteSpace($TimelineFixture)) {
    $TimelineFixture = Join-Path $repoRoot `
        ("reference\captures\renderer-contract-baseline\metadata\{0}" -f `
            $sceneConfig.Timeline)
}
if ([string]::IsNullOrWhiteSpace($OutputDirectory)) {
    $stamp = [DateTime]::UtcNow.ToString("yyyyMMdd-HHmmss")
    $OutputDirectory = Join-Path $repoRoot `
        ("port\build\{0}-camera-light-capture-{1}" -f `
            $Scene.ToLowerInvariant(), $stamp)
}
$Executable = (Resolve-Path -LiteralPath $Executable).Path
$TimelineFixture = (Resolve-Path -LiteralPath $TimelineFixture).Path
$executableSha256 = Get-Sha256Hex -LiteralPath $Executable
$timelineSha256 = Get-Sha256Hex -LiteralPath $TimelineFixture
$OutputDirectory = [System.IO.Path]::GetFullPath($OutputDirectory)
if (Test-Path -LiteralPath $OutputDirectory) {
    if ((Get-ChildItem -LiteralPath $OutputDirectory -Force | Measure-Object).Count -ne 0) {
        throw "Output directory must be new or empty: $OutputDirectory"
    }
} else {
    New-Item -ItemType Directory -Path $OutputDirectory | Out-Null
}
if ($WorkerCounts.Count -eq 0 -or
    @($WorkerCounts | Where-Object { $_ -lt 0 -or $_ -gt 8 }).Count -ne 0) {
    throw "WorkerCounts must contain values in 0..8; zero selects the default hardware policy"
}

$replaySlice = New-VrWorldCameraLightReplaySlice `
    -TimelineFixture $TimelineFixture -OutputDirectory $OutputDirectory `
    -Scene $Scene -StartModPos $sceneConfig.StartModPos `
    -StopModPos $sceneConfig.StopModPos `
    -RequiredFollowingModPos $sceneConfig.RequiredFollowingModPos
$trimmedFixture = $replaySlice.Path
$expectedCaptureFrames = [uint64]$replaySlice.ExpectedPresentations
if ($Scene -eq "P5") {
    $sequenceBaselinePath = Join-Path $repoRoot `
        "reference\captures\renderer-contract-baseline\metadata\exact-timeline-hashes.csv"
    $sequenceBaseline = @(Import-Csv -LiteralPath $sequenceBaselinePath | Where-Object {
        $_.scene -eq "p5" -and $_.fixture -eq "p5.timeline.txt"
    })
    if ($sequenceBaseline.Count -ne 1 -or
        $sequenceBaseline[0].fixture_sha256 -ne $timelineSha256) {
        throw "P5 camera-light capture requires the checked-in P5 timeline fixture"
    }
    # P5 starts replay at scene entry so its water/mirror state is preserved.
    # The canonical scene capture baseline accounts for entry/exit presentation
    # timing and is the expected count for the recorded ModPos window.
    $expectedCaptureFrames = [uint64]$sequenceBaseline[0].frames
}

$summaryRows = [System.Collections.Generic.List[object]]::new()
$baselineFrameHash = $null
$baselineIndexedHash = $null
$converter = Join-Path $PSScriptRoot "lighting_profile_rgba_to_png.py"
foreach ($workers in $WorkerCounts) {
    $workerLabel = if ($workers -eq 0) { "auto" } else { "workers-$workers" }
    $runDirectory = Join-Path $OutputDirectory $workerLabel
    New-Item -ItemType Directory -Path $runDirectory | Out-Null

    $arguments = @(
        "--scene", $sceneConfig.Slug,
        "--timeline-replay", $trimmedFixture,
        "--timeline-replay-fast",
        ("--record-from-modpos=0x{0:X4}" -f $sceneConfig.StartModPos),
        ("--record-through-modpos=0x{0:X4}" -f $sceneConfig.StopModPos),
        "--record-exit-through-modpos",
        "--auto-close-ms=120000",
        "--record", $runDirectory,
        "--timeline", (Join-Path $runDirectory "timeline.txt"),
        "--diag", $runDirectory,
        "--renderer=enhanced",
        "--enhanced-scale=1",
        "--enhanced-depth=on",
        "--enhanced-filter=bilinear",
        "--enhanced-color-space=linear",
        "--enhanced-output=rgba",
        ("--lighting-profile={0}" -f $selectedLightingProfile)
    )
    if ($workers -ne 0) { $arguments += "--enhanced-workers=$workers" }
    if ($TileClaimBatch -ne "auto") {
        $arguments += "--enhanced-tile-batch=$TileClaimBatch"
    }

    $argumentLine = ($arguments | ForEach-Object {
        ConvertTo-WindowsArgumentLine ([string]$_)
    }) -join " "
    Write-Host "Capturing $Scene $selectedLightingProfile with $workerLabel"
    $process = Start-Process -FilePath $Executable -ArgumentList $argumentLine `
        -WorkingDirectory (Split-Path -Parent $Executable) -PassThru -Wait
    if ($process.ExitCode -ne 0) {
        throw "$workerLabel capture exited with code $($process.ExitCode)"
    }

    $logPath = Join-Path (Split-Path -Parent $Executable) "voodka.log"
    $savedLog = Join-Path $runDirectory "voodka.log"
    Copy-Item -LiteralPath $logPath -Destination $savedLog -Force
    $lightingLog = Get-Content -LiteralPath $savedLog -Raw
    if ($TileClaimBatch -ne "auto" -and
        $lightingLog -notmatch ("\[renderer-benchmark\] tile-claim-batch=" +
            [Regex]::Escape($TileClaimBatch) + "(?:\r?\n|$)")) {
        throw "$workerLabel did not select tile claim batch $TileClaimBatch"
    }
    $expectedLightingLog = if ($selectedLightingProfile -eq "camera-source-preview") {
        '\[lighting\] profile=camera-source-preview scenes=P1,P2,P3,P4,P5,P8 light=camera-point'
    } else {
        '\[lighting\] profile={0} scene={1} light=camera-point' -f `
            [regex]::Escape($selectedLightingProfile), $Scene
    }
    if ($lightingLog -notmatch $expectedLightingLog) {
        throw "$workerLabel did not select $selectedLightingProfile"
    }
    $dimensions = Select-String -Path $savedLog `
        -Pattern 'initPresent\([^,]+,([0-9]+),([0-9]+)\)' |
        Select-Object -Last 1
    if (-not $dimensions) { throw "$workerLabel log has no output dimensions" }
    $width = [uint32]$dimensions.Matches[0].Groups[1].Value
    $height = [uint32]$dimensions.Matches[0].Groups[2].Value

    $gpuReadbackOutput = Join-Path $runDirectory "frame_gpu.raw"
    $rawOutput = Join-Path $runDirectory "frame_cpu_rgba.raw"
    $indexedOutput = Join-Path $runDirectory "frames.raw"
    $metricsPath = Join-Path $runDirectory "frames.csv"
    foreach ($path in @($gpuReadbackOutput, $rawOutput, $indexedOutput, $metricsPath)) {
        if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
            throw "$workerLabel capture did not produce $(Split-Path -Leaf $path)"
        }
    }
    $cpuDimensions = Select-String -Path $savedLog `
        -Pattern 'enhanced CPU RGBA capture width=([0-9]+) height=([0-9]+)' |
        Select-Object -Last 1
    if (-not $cpuDimensions) {
        throw "$workerLabel captured no enhanced CPU RGBA frame"
    }
    $renderWidth = [uint32]$cpuDimensions.Matches[0].Groups[1].Value
    $renderHeight = [uint32]$cpuDimensions.Matches[0].Groups[2].Value
    # The CPU renderer diagnostic stream stores four selected RGBA frames.
    # It captures the software output before D3D upload and excludes swapchain
    # readback, which is not an authoritative CPU render image.
    $expectedRgbaBytes = [uint64]4 * $renderWidth * $renderHeight * 4
    if ((Get-Item -LiteralPath $rawOutput).Length -ne $expectedRgbaBytes) {
        throw "$workerLabel CPU RGBA capture length does not match four $renderWidth x $renderHeight frames"
    }

    $imageDirectory = Join-Path $runDirectory "images"
    & python $converter $rawOutput $imageDirectory $renderWidth $renderHeight
    if ($LASTEXITCODE -ne 0) { throw "$workerLabel CPU RGBA-to-PNG conversion failed" }

    $metrics = @(Import-Csv -LiteralPath $metricsPath)
    if ($metrics.Count -ne $expectedCaptureFrames) {
        throw "$workerLabel wrote $($metrics.Count) frames; expected $expectedCaptureFrames"
    }
    $rendered = @($metrics | Where-Object { [uint64]$_.renderer_frame -gt 0 })
    $fallbacks = @($metrics | Where-Object { [uint64]$_.fallback -ne 0 }).Count
    $lightingSamples = @($rendered | Where-Object { [uint64]$_.shaded_samples -gt 0 }).Count
    $rendererSequenceValid = $true
    $rendererStarted = $false
    foreach ($row in $metrics) {
        if ([uint64]$row.renderer_frame -gt 0) {
            $rendererStarted = $true
        } elseif ($rendererStarted) {
            $rendererSequenceValid = $false
        }
    }
    if ($metrics.Count -ne $expectedCaptureFrames -or
        $rendered.Count -eq 0 -or $fallbacks -ne 0 -or
        $lightingSamples -ne $rendered.Count -or -not $rendererSequenceValid) {
        throw "$workerLabel did not render every frame through the $Scene camera-light path without fallback"
    }

    $frameHash = Get-Sha256Hex -LiteralPath $rawOutput
    $indexedHash = Get-Sha256Hex -LiteralPath $indexedOutput
    if ($null -eq $baselineFrameHash) {
        $baselineFrameHash = $frameHash
        $baselineIndexedHash = $indexedHash
    } elseif ($frameHash -ne $baselineFrameHash -or $indexedHash -ne $baselineIndexedHash) {
        throw "$workerLabel output differs from the first worker-count capture"
    }

    $audioLine = Select-String -Path $savedLog `
        -Pattern 'stopped: device_frames=.*underruns=([0-9]+)' |
        Select-Object -Last 1
    $audioUnderruns = if ($audioLine) {
        [uint64]$audioLine.Matches[0].Groups[1].Value
    } else {
        $null
    }
    if ($null -eq $audioUnderruns) {
        throw "$workerLabel capture did not report audio underruns"
    }
    if ($audioUnderruns -ne 0) {
        throw "$workerLabel capture reported $audioUnderruns audio underruns"
    }
    $effectiveWorkers = [uint64]$rendered[0].worker_count
    $summaryRows.Add([pscustomobject]@{
        scene = $Scene
        lighting_profile = $selectedLightingProfile
        tile_claim_batch = $TileClaimBatch
        worker_selection = $workerLabel
        effective_workers = $effectiveWorkers
        presentations = $metrics.Count
        fallback_frames = $fallbacks
        audio_underruns = $audioUnderruns
        width = $width
        height = $height
        render_width = $renderWidth
        render_height = $renderHeight
        executable_sha256 = $executableSha256
        timeline_fixture_sha256 = $timelineSha256
        rgba_sha256 = $frameHash
        indexed_stream_sha256 = $indexedHash
    })
}

$summaryPath = Join-Path $OutputDirectory "capture-summary.csv"
$summaryRows | Export-Csv -LiteralPath $summaryPath -NoTypeInformation
$summaryRows | Format-Table -AutoSize
Write-Host "Capture summary: $summaryPath"
