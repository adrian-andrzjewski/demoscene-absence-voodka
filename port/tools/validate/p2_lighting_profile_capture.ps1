[CmdletBinding()]
param(
    [string]$Executable,
    [string]$TimelineFixture,
    [string]$OutputDirectory,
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
if ([string]::IsNullOrWhiteSpace($TimelineFixture)) {
    $TimelineFixture = Join-Path $repoRoot "reference\captures\renderer-contract-baseline\metadata\p2.timeline.txt"
}
if ([string]::IsNullOrWhiteSpace($OutputDirectory)) {
    $stamp = [DateTime]::UtcNow.ToString("yyyyMMdd-HHmmss")
    $OutputDirectory = Join-Path $repoRoot "port\build\p2-lighting-profile-capture-$stamp"
}
$Executable = (Resolve-Path -LiteralPath $Executable).Path
$TimelineFixture = (Resolve-Path -LiteralPath $TimelineFixture).Path
$executableSha256 = (Get-FileHash -LiteralPath $Executable -Algorithm SHA256).Hash.ToLowerInvariant()
$timelineSha256 = (Get-FileHash -LiteralPath $TimelineFixture -Algorithm SHA256).Hash.ToLowerInvariant()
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

$replaySlice = New-P2LightingReplaySlice `
    -TimelineFixture $TimelineFixture -OutputDirectory $OutputDirectory
$trimmedFixture = $replaySlice.Path
$expectedCaptureFrames = [uint64]$replaySlice.ExpectedPresentations

$summaryRows = [System.Collections.Generic.List[object]]::new()
$baselineFrameHash = $null
$baselineIndexedHash = $null
$converter = Join-Path $PSScriptRoot "lighting_profile_rgba_to_png.py"
foreach ($workers in $WorkerCounts) {
    $workerLabel = if ($workers -eq 0) { "auto" } else { "workers-$workers" }
    $runDirectory = Join-Path $OutputDirectory $workerLabel
    New-Item -ItemType Directory -Path $runDirectory | Out-Null

    $arguments = @(
        "--scene", "swiatynia-city",
        "--timeline-replay", $trimmedFixture,
        "--timeline-replay-fast",
        "--record-from-modpos=0x0510",
        "--record-through-modpos=0x0525",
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
        "--lighting-profile=p2-daylight-preview"
    )
    if ($workers -ne 0) { $arguments += "--enhanced-workers=$workers" }

    $argumentLine = ($arguments | ForEach-Object {
        ConvertTo-WindowsArgumentLine ([string]$_)
    }) -join " "
    Write-Host "Capturing P2 lighting profile with $workerLabel"
    $process = Start-Process -FilePath $Executable -ArgumentList $argumentLine `
        -WorkingDirectory (Split-Path -Parent $Executable) -PassThru -Wait
    if ($process.ExitCode -ne 0) {
        throw "$workerLabel capture exited with code $($process.ExitCode)"
    }

    $logPath = Join-Path (Split-Path -Parent $Executable) "voodka.log"
    $savedLog = Join-Path $runDirectory "voodka.log"
    Copy-Item -LiteralPath $logPath -Destination $savedLog -Force
    $dimensions = Select-String -Path $savedLog `
        -Pattern 'initPresent\([^,]+,([0-9]+),([0-9]+)\)' |
        Select-Object -Last 1
    if (-not $dimensions) { throw "$workerLabel log has no output dimensions" }
    $width = [uint32]$dimensions.Matches[0].Groups[1].Value
    $height = [uint32]$dimensions.Matches[0].Groups[2].Value

    $rawOutput = Join-Path $runDirectory "frame_gpu.raw"
    $indexedOutput = Join-Path $runDirectory "frames.raw"
    $metricsPath = Join-Path $runDirectory "frames.csv"
    foreach ($path in @($rawOutput, $indexedOutput, $metricsPath)) {
        if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
            throw "$workerLabel capture did not produce $(Split-Path -Leaf $path)"
        }
    }
    $expectedRgbaBytes = [uint64]4 * $width * $height * 4
    if ((Get-Item -LiteralPath $rawOutput).Length -ne $expectedRgbaBytes) {
        throw "$workerLabel RGBA readback length does not match four $width x $height frames"
    }

    $imageDirectory = Join-Path $runDirectory "images"
    & python $converter $rawOutput $imageDirectory $width $height
    if ($LASTEXITCODE -ne 0) { throw "$workerLabel RGBA-to-PNG conversion failed" }

    $metrics = @(Import-Csv -LiteralPath $metricsPath)
    if ($metrics.Count -ne $expectedCaptureFrames) {
        throw "$workerLabel wrote $($metrics.Count) frames; expected $expectedCaptureFrames"
    }
    $rendered = @($metrics | Where-Object { [uint64]$_.renderer_frame -gt 0 })
    $fallbacks = @($metrics | Where-Object { [uint64]$_.fallback -ne 0 }).Count
    $lightingSamples = @($rendered | Where-Object { [uint64]$_.shaded_samples -gt 0 }).Count
    if ($rendered.Count -ne $expectedCaptureFrames -or $fallbacks -ne 0 -or
        $lightingSamples -ne $expectedCaptureFrames) {
        throw "$workerLabel did not render every frame through the P2 lighting path without fallback"
    }

    $frameHash = (Get-FileHash -LiteralPath $rawOutput -Algorithm SHA256).Hash.ToLowerInvariant()
    $indexedHash = (Get-FileHash -LiteralPath $indexedOutput -Algorithm SHA256).Hash.ToLowerInvariant()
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
        worker_selection = $workerLabel
        effective_workers = $effectiveWorkers
        presentations = $metrics.Count
        fallback_frames = $fallbacks
        audio_underruns = $audioUnderruns
        width = $width
        height = $height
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
