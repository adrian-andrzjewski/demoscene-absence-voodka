[CmdletBinding()]
param(
    [string]$Executable,
    [string]$TimelineFixture,
    [string]$OutputDirectory,
    [ValidateSet("P2", "P5")]
    [string]$Scene = "P2",
    [int[]]$WorkerCounts = @(1, 2, 4, 8, 0),
    [ValidateRange(1, 20)]
    [int]$Repetitions = 3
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
if ([string]::IsNullOrWhiteSpace($TimelineFixture)) {
    $TimelineFixture = Join-Path $repoRoot `
        ("reference\captures\renderer-contract-baseline\metadata\{0}" -f `
            $sceneConfig.Timeline)
}
if ([string]::IsNullOrWhiteSpace($OutputDirectory)) {
    $stamp = [DateTime]::UtcNow.ToString("yyyyMMdd-HHmmss")
    $OutputDirectory = Join-Path $repoRoot `
        ("port\build\{0}-camera-light-benchmark-{1}" -f `
            $Scene.ToLowerInvariant(), $stamp)
}
$Executable = (Resolve-Path -LiteralPath $Executable).Path
$TimelineFixture = (Resolve-Path -LiteralPath $TimelineFixture).Path
$OutputDirectory = [System.IO.Path]::GetFullPath($OutputDirectory)
if (Test-Path -LiteralPath $OutputDirectory) {
    if ((Get-ChildItem -LiteralPath $OutputDirectory -Force | Measure-Object).Count -ne 0) {
        throw "Output directory must be new or empty: $OutputDirectory"
    }
} else {
    New-Item -ItemType Directory -Path $OutputDirectory | Out-Null
}
if ($WorkerCounts.Count -eq 0 -or
    @($WorkerCounts | Where-Object { $_ -lt 0 -or $_ -gt 8 }).Count -ne 0 -or
    @($WorkerCounts | Sort-Object -Unique).Count -ne $WorkerCounts.Count) {
    throw "WorkerCounts must be unique values in 0..8; zero selects the default hardware policy"
}

$replaySlice = New-VrWorldCameraLightReplaySlice `
    -TimelineFixture $TimelineFixture -OutputDirectory $OutputDirectory `
    -Scene $Scene -StartModPos $sceneConfig.StartModPos `
    -StopModPos $sceneConfig.StopModPos `
    -RequiredFollowingModPos $sceneConfig.RequiredFollowingModPos
$trimmedFixture = $replaySlice.Path
$expectedPresentations = [uint64]$replaySlice.ExpectedPresentations
if ($Scene -eq "P5") {
    $sequenceBaselinePath = Join-Path $repoRoot `
        "reference\captures\renderer-contract-baseline\metadata\exact-timeline-hashes.csv"
    $sequenceBaseline = @(Import-Csv -LiteralPath $sequenceBaselinePath | Where-Object {
        $_.scene -eq "p5" -and $_.fixture -eq "p5.timeline.txt"
    })
    if ($sequenceBaseline.Count -ne 1 -or
        $sequenceBaseline[0].fixture_sha256 -ne
            (Get-FileHash -LiteralPath $TimelineFixture -Algorithm SHA256).Hash.ToLowerInvariant()) {
        throw "P5 camera-light benchmark requires the checked-in P5 timeline fixture"
    }
    $expectedPresentations = [uint64]$sequenceBaseline[0].frames
}

$processors = @(Get-CimInstance -ClassName Win32_Processor)
if ($processors.Count -eq 0) { throw "Could not identify the benchmark CPU" }
$cpuNames = @($processors | ForEach-Object { ([string]$_.Name).Trim() } | Sort-Object -Unique)
$physicalCores = [uint64](($processors | Measure-Object -Property NumberOfCores -Sum).Sum)
$logicalProcessors = [uint64](($processors | Measure-Object `
    -Property NumberOfLogicalProcessors -Sum).Sum)
$executableSha256 = (Get-FileHash -LiteralPath $Executable -Algorithm SHA256).Hash.ToLowerInvariant()
$timelineSha256 = (Get-FileHash -LiteralPath $TimelineFixture -Algorithm SHA256).Hash.ToLowerInvariant()
$environmentPath = Join-Path $OutputDirectory "environment.txt"
@(
    "UTC start: $([DateTime]::UtcNow.ToString('o'))"
    "CPU: $($cpuNames -join '; ')"
    "Physical cores: $physicalCores"
    "Logical processors: $logicalProcessors"
    "PowerShell: $($PSVersionTable.PSVersion)"
    "Executable: $Executable"
    "Executable SHA-256: $executableSha256"
    "Timeline fixture: $TimelineFixture"
    "Timeline fixture SHA-256: $timelineSha256"
    ("Scene: {0}" -f $Scene)
    ("Capture ModPos: 0x{0:X4} through 0x{1:X4}" -f `
        $sceneConfig.StartModPos, $sceneConfig.StopModPos)
    "Expected presentations per run: $expectedPresentations"
    "Enhanced scale: 1"
    "Output: linear RGBA"
    ("Profile: {0}" -f $sceneConfig.Profile)
    "Replay: unpaced timeline replay; audio backend remains active"
    "Repetitions per worker selection: $Repetitions"
) | Set-Content -LiteralPath $environmentPath -Encoding utf8

$runSummaryRows = [System.Collections.Generic.List[object]]::new()
$executableDirectory = Split-Path -Parent $Executable
foreach ($workers in $WorkerCounts) {
    $workerLabel = if ($workers -eq 0) { "auto" } else { "workers-$workers" }
    for ($repeat = 1; $repeat -le $Repetitions; $repeat++) {
        $runName = "$workerLabel-run-$repeat"
        $runDirectory = Join-Path $OutputDirectory $runName
        New-Item -ItemType Directory -Path $runDirectory | Out-Null
        $arguments = @(
            "--scene", $sceneConfig.Slug,
            "--timeline-replay", $trimmedFixture,
            "--timeline-replay-fast",
            ("--record-from-modpos=0x{0:X4}" -f $sceneConfig.StartModPos),
            ("--record-through-modpos=0x{0:X4}" -f $sceneConfig.StopModPos),
            "--record-exit-through-modpos",
            "--auto-close-ms=120000",
            "--profile", $runDirectory,
            "--timeline", (Join-Path $runDirectory "timeline.txt"),
            "--renderer=enhanced",
            "--enhanced-scale=1",
            "--enhanced-depth=on",
            "--enhanced-filter=bilinear",
            "--enhanced-color-space=linear",
            "--enhanced-output=rgba",
            ("--lighting-profile={0}" -f $sceneConfig.Profile)
        )
        if ($workers -ne 0) { $arguments += "--enhanced-workers=$workers" }

        $argumentLine = ($arguments | ForEach-Object {
            ConvertTo-WindowsArgumentLine ([string]$_)
        }) -join " "
        Write-Host "Benchmarking $Scene camera-light profile: $runName"
        $process = Start-Process -FilePath $Executable -ArgumentList $argumentLine `
            -WorkingDirectory $executableDirectory -PassThru -Wait
        if ($process.ExitCode -ne 0) {
            throw "$runName exited with code $($process.ExitCode)"
        }

        $metricsPath = Join-Path $runDirectory "metrics.csv"
        if (-not (Test-Path -LiteralPath $metricsPath -PathType Leaf)) {
            throw "$runName produced no metrics.csv"
        }
        $logPath = Join-Path $executableDirectory "voodka.log"
        $savedLogPath = Join-Path $runDirectory "voodka.log"
        Copy-Item -LiteralPath $logPath -Destination $savedLogPath -Force
        $logText = [System.IO.File]::ReadAllText($savedLogPath)
        $audioMatch = [regex]::Match(
            $logText, 'stopped: device_frames=\d+ underruns=(\d+)')
        if (-not $audioMatch.Success) {
            throw "$runName did not report audio shutdown and underrun count"
        }
        $audioUnderruns = [uint64]$audioMatch.Groups[1].Value
        if ($audioUnderruns -ne 0) {
            throw "$runName reported $audioUnderruns audio underruns"
        }

        $metrics = @(Import-Csv -LiteralPath $metricsPath)
        $rendered = @($metrics | Where-Object { [uint64]$_.renderer_frame -gt 0 })
        $fallbacks = @($rendered | Where-Object { [uint64]$_.fallback -ne 0 }).Count
        $litFrames = @($rendered | Where-Object { [uint64]$_.shaded_samples -gt 0 }).Count
        $rendererSequenceValid = $true
        $rendererStarted = $false
        foreach ($metric in $metrics) {
            if ([uint64]$metric.renderer_frame -gt 0) {
                $rendererStarted = $true
            } elseif ($rendererStarted) {
                $rendererSequenceValid = $false
            }
        }
        if ($metrics.Count -ne $expectedPresentations -or
            $rendered.Count -eq 0 -or $fallbacks -ne 0 -or
            $litFrames -ne $rendered.Count -or -not $rendererSequenceValid) {
            throw "$runName has an unexpected frame count, fallback, or unlit frame"
        }

        $effectiveWorkers = [uint64]$rendered[0].worker_count
        if ($workers -ne 0 -and $effectiveWorkers -ne [uint64]$workers) {
            throw "$runName selected $effectiveWorkers workers; expected $workers"
        }
        $intervalsMs = [System.Collections.Generic.List[double]]::new()
        $stageSumsMs = [System.Collections.Generic.List[double]]::new()
        $materialWorkerCpuMs = [System.Collections.Generic.List[double]]::new()
        for ($index = 1; $index -lt $rendered.Count; $index++) {
            $deltaUs = [double]$rendered[$index].qpc_us - [double]$rendered[$index - 1].qpc_us
            if ($deltaUs -le 0) { throw "$runName has a non-increasing QPC timestamp" }
            $intervalsMs.Add($deltaUs / 1000.0)
        }
        foreach ($row in $rendered) {
            $stageNs = [double]$row.setup_wall_ns + [double]$row.raster_wall_ns +
                [double]$row.resolve_wall_ns + [double]$row.post_filter_wall_ns
            $stageSumsMs.Add($stageNs / 1000000.0)
            # This is aggregate CPU time across material workers, not frame wall time.
            $materialWorkerCpuMs.Add([double]$row.material_shading_worker_ns / 1000000.0)
        }

        $row = [pscustomobject]@{
            run = $runName
            worker_selection = $workerLabel
            repeat = $repeat
            effective_workers = $effectiveWorkers
            presentations = $metrics.Count
            interval_samples = $intervalsMs.Count
            fallback_frames = $fallbacks
            audio_underruns = $audioUnderruns
            qpc_interval_p50_ms = Get-NearestRankPercentile $intervalsMs.ToArray() 0.50
            qpc_interval_p95_ms = Get-NearestRankPercentile $intervalsMs.ToArray() 0.95
            qpc_interval_p99_ms = Get-NearestRankPercentile $intervalsMs.ToArray() 0.99
            renderer_stage_sum_p50_ms = Get-NearestRankPercentile $stageSumsMs.ToArray() 0.50
            renderer_stage_sum_p95_ms = Get-NearestRankPercentile $stageSumsMs.ToArray() 0.95
            renderer_stage_sum_p99_ms = Get-NearestRankPercentile $stageSumsMs.ToArray() 0.99
            material_worker_cpu_p50_ms = Get-NearestRankPercentile $materialWorkerCpuMs.ToArray() 0.50
            material_worker_cpu_p95_ms = Get-NearestRankPercentile $materialWorkerCpuMs.ToArray() 0.95
            material_worker_cpu_p99_ms = Get-NearestRankPercentile $materialWorkerCpuMs.ToArray() 0.99
        }
        $runSummaryRows.Add($row)
        Write-Host ("{0}: effective workers={1}, p95={2:N3} ms, p99={3:N3} ms, underruns={4}" -f `
            $runName, $effectiveWorkers, $row.qpc_interval_p95_ms, `
            $row.qpc_interval_p99_ms, $audioUnderruns)
    }
}

$runSummaryPath = Join-Path $OutputDirectory "run-summary.csv"
$runSummaryRows | Export-Csv -LiteralPath $runSummaryPath -NoTypeInformation
$aggregateRows = [System.Collections.Generic.List[object]]::new()
foreach ($workers in $WorkerCounts) {
    $workerLabel = if ($workers -eq 0) { "auto" } else { "workers-$workers" }
    $runs = @($runSummaryRows | Where-Object { $_.worker_selection -eq $workerLabel })
    $aggregateRows.Add([pscustomobject]@{
        worker_selection = $workerLabel
        effective_workers = $runs[0].effective_workers
        repetitions = $runs.Count
        presentations_per_run = $runs[0].presentations
        audio_underruns_max = ($runs | Measure-Object -Property audio_underruns -Maximum).Maximum
        qpc_interval_p50_median_ms = Get-MedianValue @($runs | ForEach-Object { [double]$_.qpc_interval_p50_ms })
        qpc_interval_p95_median_ms = Get-MedianValue @($runs | ForEach-Object { [double]$_.qpc_interval_p95_ms })
        qpc_interval_p99_median_ms = Get-MedianValue @($runs | ForEach-Object { [double]$_.qpc_interval_p99_ms })
        renderer_stage_sum_p50_median_ms = Get-MedianValue @($runs | ForEach-Object { [double]$_.renderer_stage_sum_p50_ms })
        renderer_stage_sum_p95_median_ms = Get-MedianValue @($runs | ForEach-Object { [double]$_.renderer_stage_sum_p95_ms })
        renderer_stage_sum_p99_median_ms = Get-MedianValue @($runs | ForEach-Object { [double]$_.renderer_stage_sum_p99_ms })
        material_worker_cpu_p50_median_ms = Get-MedianValue @($runs | ForEach-Object { [double]$_.material_worker_cpu_p50_ms })
        material_worker_cpu_p95_median_ms = Get-MedianValue @($runs | ForEach-Object { [double]$_.material_worker_cpu_p95_ms })
        material_worker_cpu_p99_median_ms = Get-MedianValue @($runs | ForEach-Object { [double]$_.material_worker_cpu_p99_ms })
        cpu = ($cpuNames -join "; ")
        physical_cores = $physicalCores
        logical_processors = $logicalProcessors
        executable_sha256 = $executableSha256
        timeline_fixture_sha256 = $timelineSha256
    })
}
$aggregatePath = Join-Path $OutputDirectory "benchmark-summary.csv"
$aggregateRows | Export-Csv -LiteralPath $aggregatePath -NoTypeInformation
$aggregateRows | Format-Table -AutoSize
Write-Host "Run-level results: $runSummaryPath"
Write-Host "Median-of-repeats summary: $aggregatePath"
Write-Host "Raw per-run metrics and logs: $OutputDirectory"
