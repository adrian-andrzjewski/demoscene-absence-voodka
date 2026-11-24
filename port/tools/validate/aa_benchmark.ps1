[CmdletBinding()]
param(
    [string]$Executable,
    [string]$OutputDirectory,
    [string]$SeedDirectory,
    [string[]]$ScenarioNames = @("p1", "p2", "p3", "p4", "p5", "p8"),
    [string[]]$ModeNames = @("exact", "none", "ssaa2", "ssaa4", "coverage4", "adaptive"),
    [ValidateSet("on", "off")]
    [string]$DepthMode = "on",
    [ValidateRange(2, 8)]
    [int]$Repetitions = 2,
    [ValidateRange(256, 16777216)]
    [int]$AdaptiveBudget = 262144,
    [ValidateRange(0, 32)]
    [int]$TileSize = 0,
    [ValidateRange(0, 8)]
    [int]$Workers = 1,
    [switch]$CoarseTileReject,
    [switch]$DisableCoarseTileReject,
    [switch]$TileProfile
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$ScenarioNames = @($ScenarioNames | ForEach-Object { $_ -split "," })
$ModeNames = @($ModeNames | ForEach-Object { $_ -split "," })
$allowedScenarios = @("p1", "p2", "p3", "p4", "p5", "p8")
$allowedModes = @("exact", "none", "ssaa2", "ssaa4", "coverage4", "adaptive", "coverage4_rgba", "coverage4_fxaa")
if ($ScenarioNames | Where-Object { $_ -notin $allowedScenarios }) {
    throw "Unknown scenario. Choose from: $($allowedScenarios -join ', ')"
}
if ($ModeNames | Where-Object { $_ -notin $allowedModes }) {
    throw "Unknown mode. Choose from: $($allowedModes -join ', ')"
}
if ($TileSize -notin @(0, 8, 16, 32)) {
    throw "TileSize must be 0 (renderer policy), 8, 16, or 32"
}
if ($CoarseTileReject -and $DisableCoarseTileReject) {
    throw "CoarseTileReject and DisableCoarseTileReject are mutually exclusive"
}

function Quote-WindowsArgument([string]$Value) {
    if ($Value.Length -gt 0 -and $Value -notmatch '[\s"]') { return $Value }
    $builder = [System.Text.StringBuilder]::new()
    [void]$builder.Append('"')
    $slashes = 0
    foreach ($character in $Value.ToCharArray()) {
        if ($character -eq '\') {
            $slashes++
        } elseif ($character -eq '"') {
            [void]$builder.Append(('\' * (2 * $slashes + 1)))
            [void]$builder.Append('"')
            $slashes = 0
        } else {
            if ($slashes -gt 0) { [void]$builder.Append(('\' * $slashes)) }
            [void]$builder.Append($character)
            $slashes = 0
        }
    }
    if ($slashes -gt 0) { [void]$builder.Append(('\' * (2 * $slashes))) }
    [void]$builder.Append('"')
    return $builder.ToString()
}

function Get-Percentile([double[]]$Values, [double]$Percentile) {
    if ($Values.Count -eq 0) { return 0.0 }
    $sorted = @($Values | Sort-Object)
    $index = [Math]::Min($sorted.Count - 1,
        [Math]::Max(0, [int][Math]::Ceiling($Percentile * $sorted.Count) - 1))
    return [double]$sorted[$index]
}

function Convert-ToHexModPos([uint32]$Value) { return "0x{0:X4}" -f $Value }

function Get-Sha256Hex([string]$Path) {
    $algorithm = [Security.Cryptography.SHA256]::Create()
    $stream = [IO.File]::OpenRead($Path)
    try {
        return [BitConverter]::ToString($algorithm.ComputeHash($stream)).Replace('-', '')
    } finally {
        $stream.Dispose()
        $algorithm.Dispose()
    }
}

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..\..\..")).Path
if ([string]::IsNullOrWhiteSpace($Executable)) {
    $Executable = Join-Path $repoRoot "port\build\Release\bin\Release\VOODKA_REFERENCE.exe"
}
$Executable = (Resolve-Path -LiteralPath $Executable).Path
if (-not [string]::IsNullOrWhiteSpace($SeedDirectory)) {
    $SeedDirectory = (Resolve-Path -LiteralPath $SeedDirectory).Path
}
if ([string]::IsNullOrWhiteSpace($OutputDirectory)) {
    $stamp = [DateTime]::UtcNow.ToString("yyyyMMdd-HHmmss")
    $OutputDirectory = Join-Path $repoRoot "port\build\Release\aa-benchmark-$stamp"
}
$OutputDirectory = [System.IO.Path]::GetFullPath($OutputDirectory)
if (Test-Path -LiteralPath $OutputDirectory) {
    if ((Get-ChildItem -LiteralPath $OutputDirectory -Force | Measure-Object).Count -ne 0) {
        throw "Output directory must be new or empty: $OutputDirectory"
    }
} else {
    New-Item -ItemType Directory -Path $OutputDirectory | Out-Null
}

$allScenarios = @(
    [pscustomobject]@{ Name = "p1"; Start = @("--part", "1"); From = 0x0010; Through = 0x0080; Timeline = $null },
    [pscustomobject]@{ Name = "p2"; Start = @("--scene", "swiatynia-city"); From = 0x0400; Through = 0x0502; Timeline = (Join-Path $repoRoot "reference\captures\renderer-contract-baseline\metadata\p2.timeline.txt") },
    [pscustomobject]@{ Name = "p3"; Start = @("--part", "3"); From = 0x0c00; Through = 0x0c80; Timeline = $null },
    [pscustomobject]@{ Name = "p4"; Start = @("--part", "4"); From = 0x0e00; Through = 0x0e80; Timeline = $null },
    [pscustomobject]@{ Name = "p5"; Start = @("--scene", "torus-ustep-village"); From = 0x1600; Through = 0x1620; Timeline = (Join-Path $repoRoot "reference\captures\renderer-contract-baseline\metadata\p5.timeline.txt") },
    [pscustomobject]@{ Name = "p8"; Start = @("--part", "8"); From = 0x2100; Through = 0x2180; Timeline = $null }
)
$scenarios = @($allScenarios | Where-Object { $ScenarioNames -contains $_.Name })
if ($scenarios.Count -eq 0) { throw "At least one known scenario must be selected" }
$modes = @(
    [pscustomobject]@{ Name = "exact"; Aa = 0; Args = @("--renderer=exact") },
    [pscustomobject]@{ Name = "none"; Aa = 0; Args = @("--renderer=enhanced", "--aa=none", "--enhanced-scale=1") },
    [pscustomobject]@{ Name = "ssaa2"; Aa = 0; Args = @("--renderer=enhanced", "--aa=ssaa2", "--enhanced-scale=2") },
    [pscustomobject]@{ Name = "ssaa4"; Aa = 0; Args = @("--renderer=enhanced", "--aa=ssaa4", "--enhanced-scale=4") },
    [pscustomobject]@{ Name = "coverage4"; Aa = 1; Args = @("--renderer=enhanced", "--aa=coverage4", "--enhanced-scale=1") },
    [pscustomobject]@{ Name = "adaptive"; Aa = 2; Args = @("--renderer=enhanced", "--aa=adaptive", "--enhanced-scale=1", "--aa-budget=$AdaptiveBudget") },
    [pscustomobject]@{ Name = "coverage4_rgba"; Aa = 1; Args = @("--renderer=enhanced", "--aa=coverage4", "--enhanced-scale=1", "--enhanced-output=rgba") },
    [pscustomobject]@{ Name = "coverage4_fxaa"; Aa = 1; Args = @("--renderer=enhanced", "--aa=coverage4", "--enhanced-scale=1", "--enhanced-output=rgba", "--post-aa=fxaa") }
)
if (-not ($ModeNames -contains "exact")) { $ModeNames += "exact" }
$modes = @($modes | Where-Object { $ModeNames -contains $_.Name })
$commonEnhanced = @("--enhanced-depth=$DepthMode", "--enhanced-filter=bilinear", "--enhanced-workers=$Workers", "--enhanced-color-space=display")
$oldNoAudio = [Environment]::GetEnvironmentVariable("VOODKA_NOAUDIO", "Process")
$exeDirectory = Split-Path -Parent $Executable
$configuration = Split-Path -Leaf $exeDirectory
if ($configuration -notin @("Debug", "Release", "RelWithDebInfo", "MinSizeRel")) {
    $configuration = "unknown"
}
$runMetadata = [ordered]@{
    schema_version = 1
    started_utc = [DateTime]::UtcNow.ToString("o")
    host = [ordered]@{
        computer_name = [Environment]::MachineName
        os = [Environment]::OSVersion.VersionString
        logical_processors = [Environment]::ProcessorCount
        process_architecture = [Environment]::GetEnvironmentVariable("PROCESSOR_ARCHITECTURE")
    }
    build = [ordered]@{
        configuration = $configuration
        configuration_source = "executable parent directory"
        executable = $Executable
        executable_sha256 = Get-Sha256Hex $Executable
    }
    workload = [ordered]@{
        scenarios = @($scenarios | ForEach-Object { $_.Name })
        renderer_modes = @($modes | ForEach-Object { $_.Name })
        adaptive_budget = $AdaptiveBudget
        enhanced_depth = $DepthMode
        enhanced_workers = $Workers
        tile_size = $TileSize
        coarse_tile_reject = [bool]$CoarseTileReject
        tile_profile = [bool]$TileProfile
    }
    audio = "libxmp selected by CLI; output device disabled by VOODKA_NOAUDIO=1"
    sampling = [ordered]@{
        repetitions_per_mode = $Repetitions
        warmup_renderer_frames = 30
        mode_runs_interleaved = $false
        paired_timing_samples = $false
        note = "Use matched timeline keys for cross-mode output checks; do not infer paired timing."
    }
    output_validation = [ordered]@{
        cross_mode = "palette FNV-1a hashes match exact at common VBL/ModPos keys"
        repeated_mode = "index and palette FNV-1a hashes match across repetitions at common keys"
        cross_renderer_pixel_identity = $false
    }
}
$runMetadata | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $OutputDirectory "run-metadata.json") -Encoding UTF8
$allFrames = [System.Collections.Generic.List[object]]::new()
$allRuns = [System.Collections.Generic.List[object]]::new()

function Invoke-Profile([string]$RunName, [string[]]$Arguments) {
    $argumentLine = (($Arguments | ForEach-Object { Quote-WindowsArgument ([string]$_) }) -join " ")
    Write-Host "Running $RunName"
    $process = Start-Process -FilePath $Executable -ArgumentList $argumentLine -WorkingDirectory $exeDirectory -Wait -PassThru
    if ($process.ExitCode -ne 0) { throw "$RunName exited with code $($process.ExitCode)" }
}

try {
    [Environment]::SetEnvironmentVariable("VOODKA_NOAUDIO", "1", "Process")
    foreach ($scenario in $scenarios) {
        $seedTimeline = $null
        if (-not [string]::IsNullOrWhiteSpace($SeedDirectory)) {
            $seedTimeline = Join-Path $SeedDirectory `
                "seed-$($scenario.Name)\$($scenario.Name).timeline.txt"
            if (-not (Test-Path -LiteralPath $seedTimeline -PathType Leaf)) {
                throw "Seed timeline is missing: $seedTimeline"
            }
        } elseif (-not [string]::IsNullOrWhiteSpace($scenario.Timeline)) {
            $seedTimeline = $scenario.Timeline
            if (-not (Test-Path -LiteralPath $seedTimeline -PathType Leaf)) {
                throw "$($scenario.Name) timeline fixture is missing: $seedTimeline"
            }
        } else {
            $seedDir = Join-Path $OutputDirectory "seed-$($scenario.Name)"
            New-Item -ItemType Directory -Path $seedDir | Out-Null
            $seedTimeline = Join-Path $seedDir "$($scenario.Name).timeline.txt"
            $seedArgs = @("--libxmp-audio") + $scenario.Start + @(
                "--renderer=exact", "--profile", (Join-Path $seedDir "profile"),
                "--timeline", $seedTimeline,
                "--record-from-modpos=$(Convert-ToHexModPos $scenario.From)",
                "--record-through-modpos=$(Convert-ToHexModPos $scenario.Through)",
                "--record-exit-through-modpos", "--auto-close-ms=120000"
            )
            Invoke-Profile "$($scenario.Name)-seed" $seedArgs
        }

        foreach ($mode in $modes) {
            for ($repeat = 1; $repeat -le $Repetitions; $repeat++) {
                $runName = "{0}-{1}-r{2}" -f $scenario.Name, $mode.Name, $repeat
                $runDir = Join-Path $OutputDirectory $runName
                New-Item -ItemType Directory -Path $runDir | Out-Null
                $profileDir = Join-Path $runDir "profile"
                $args = @("--libxmp-audio") + $scenario.Start + @(
                    "--timeline-replay", $seedTimeline, "--timeline-replay-fast",
                    "--profile", $profileDir, "--timeline", (Join-Path $runDir "timeline.txt"),
                    "--record-from-modpos=$(Convert-ToHexModPos $scenario.From)",
                    "--record-through-modpos=$(Convert-ToHexModPos $scenario.Through)",
                    "--record-exit-through-modpos", "--auto-close-ms=120000"
                ) + $mode.Args
                if ($mode.Name -ne "exact") {
                    $args += $commonEnhanced
                    if ($TileSize -ne 0) {
                        $args += "--geometry-tile-size=$TileSize"
                    }
                    if ($CoarseTileReject) {
                        $args += "--geometry-coarse-tile-reject"
                    }
                    if ($DisableCoarseTileReject) {
                        $args += "--geometry-no-coarse-tile-reject"
                    }
                    if ($TileProfile) {
                        $args += "--geometry-tile-profile"
                    }
                }
                Invoke-Profile $runName $args

                $metricsPath = Join-Path $profileDir "metrics.csv"
                if (-not (Test-Path -LiteralPath $metricsPath -PathType Leaf)) {
                    throw "$runName did not produce metrics.csv"
                }
                if (Test-Path -LiteralPath (Join-Path $runDir "frames.raw")) {
                    throw "$runName unexpectedly wrote raw frames"
                }
                $rows = @(Import-Csv -LiteralPath $metricsPath)
                if ($rows.Count -lt 2) { throw "$runName produced fewer than two profile rows" }
                $previousQpc = [uint64]0
                $frameOccurrences = @{}
                for ($index = 0; $index -lt $rows.Count; $index++) {
                    $row = $rows[$index]
                    if ([int]$row.present_index -ne $index) { throw "$runName has non-contiguous present_index at $index" }
                    $qpc = [uint64]$row.qpc_us
                    if ($qpc -le $previousQpc) { throw "$runName QPC did not increase at $index" }
                    $previousQpc = $qpc
                    if ([uint64]$row.renderer_frame -gt 0) {
                        if ([uint32]$row.aa_requested -ne $mode.Aa -or [uint32]$row.aa_active -ne $mode.Aa -or [uint64]$row.aa_fallback -ne 0 -or [uint64]$row.fallback -ne 0) {
                            throw "$runName AA inactive or fallback at present $index"
                        }
                        if ($mode.Name -eq "adaptive" -and [uint64]$row.aa_refinement_granted -gt [uint64]$row.aa_refinement_budget) {
                            throw "$runName exceeded its adaptive budget at present $index"
                        }
                    }
                    $frameBase = "{0}:{1}" -f [uint64]$row.vbl_frame, [uint32]$row.modpos
                    $occurrence = [uint32]0
                    if ($frameOccurrences.ContainsKey($frameBase)) {
                        $occurrence = [uint32]$frameOccurrences[$frameBase]
                    }
                    $frameOccurrences[$frameBase] = $occurrence + 1
                    $allFrames.Add([pscustomobject]@{
                        Scene = $scenario.Name; Mode = $mode.Name; Repeat = $repeat; PresentIndex = $index
                        VblFrame = [uint64]$row.vbl_frame; ModPos = [uint32]$row.modpos
                        FrameKey = "$frameBase#$occurrence"
                        RendererFrame = [uint64]$row.renderer_frame
                        IndexHash = [string]$row.index_hash_fnv1a64; PaletteHash = [string]$row.palette_hash_fnv1a64
                    })
                }

                $active = @($rows | Where-Object { [uint64]$_.renderer_frame -gt 0 })
                $cold = @($active | Select-Object -First 30)
                $warm = @($active | Select-Object -Skip 30)
                if ($warm.Count -eq 0) { $warm = $active }
                $intervals = [System.Collections.Generic.List[double]]::new()
                for ($index = 1; $index -lt $rows.Count; $index++) {
                    $intervals.Add([double]([uint64]$rows[$index].qpc_us - [uint64]$rows[$index - 1].qpc_us))
                }
                $over70HzBudget = @($intervals | Where-Object { $_ -gt 14290 }).Count
                $skippedVblTicks = [uint64]0
                for ($index = 1; $index -lt $rows.Count; $index++) {
                    $vblDelta = [int64]$rows[$index].vbl_frame - [int64]$rows[$index - 1].vbl_frame
                    if ($vblDelta -gt 1) { $skippedVblTicks += [uint64]($vblDelta - 1) }
                }
                $coldTotal = @($cold | ForEach-Object { ([double]$_.setup_wall_ns + [double]$_.raster_wall_ns + [double]$_.resolve_wall_ns) / 1.0e6 })
                $warmTotal = @($warm | ForEach-Object { ([double]$_.setup_wall_ns + [double]$_.raster_wall_ns + [double]$_.resolve_wall_ns) / 1.0e6 })
                $warmRaster = @($warm | ForEach-Object { [double]$_.raster_wall_ns / 1.0e6 })
                $warmShade = @($warm | ForEach-Object { [double]$_.material_shading_worker_ns / 1.0e6 })
                $warmResolve = @($warm | ForEach-Object { [double]$_.resolve_wall_ns / 1.0e6 })
                $warmPostFilter = @($warm | ForEach-Object { [double]$_.post_filter_wall_ns / 1.0e6 })
                $warmPresent = @($warm | ForEach-Object { [double]$_.presentation_wall_ns / 1.0e6 })
                $maxAllocation = [uint64]0
                $fallbackFrames = [uint64]0
                $coveredSamples = [uint64]0
                $shadedSamples = [uint64]0
                $depthBufferBytes = [uint64]0
                $depthPreparedPrimitives = [uint64]0
                $depthEffectivePrimitives = [uint64]0
                if ($active.Count -gt 0) {
                    $allocationStats = $active | Measure-Object -Property aa_allocation_high_water -Maximum
                    $fallbackStats = $active | Measure-Object -Property fallback -Sum
                    $coveredStats = $active | Measure-Object -Property covered_samples -Sum
                    $shadedStats = $active | Measure-Object -Property shaded_samples -Sum
                    $depthBufferStats = $active | Measure-Object -Property depth_buffer_bytes -Maximum
                    $depthPreparedStats = $active | Measure-Object -Property depth_prepared_primitives -Sum
                    $depthEffectiveStats = $active | Measure-Object -Property depth_effective_primitives -Sum
                    if ($null -ne $allocationStats.Maximum) {
                        $maxAllocation = [uint64]$allocationStats.Maximum
                    }
                    if ($null -ne $fallbackStats.Sum) {
                        $fallbackFrames = [uint64]$fallbackStats.Sum
                    }
                    if ($null -ne $coveredStats.Sum) {
                        $coveredSamples = [uint64]$coveredStats.Sum
                    }
                    if ($null -ne $shadedStats.Sum) {
                        $shadedSamples = [uint64]$shadedStats.Sum
                    }
                    if ($null -ne $depthBufferStats.Maximum) {
                        $depthBufferBytes = [uint64]$depthBufferStats.Maximum
                    }
                    if ($null -ne $depthPreparedStats.Sum) {
                        $depthPreparedPrimitives = [uint64]$depthPreparedStats.Sum
                    }
                    if ($null -ne $depthEffectiveStats.Sum) {
                        $depthEffectivePrimitives = [uint64]$depthEffectiveStats.Sum
                    }
                }
                $allRuns.Add([pscustomobject]@{
                    Scene = $scenario.Name; Mode = $mode.Name; Repeat = $repeat
                    TileSize = $TileSize
                    CoarseTileReject = [bool]$CoarseTileReject
                    TileProfile = [bool]$TileProfile
                    Frames = $rows.Count; ExpectedFrames = 0; MissedPresents = 0
                    RendererFrames = $active.Count
                    PresentIntervalP50Us = [Math]::Round((Get-Percentile $intervals.ToArray() 0.50), 2)
                    PresentIntervalP95Us = [Math]::Round((Get-Percentile $intervals.ToArray() 0.95), 2)
                    FramesOver14290Us = $over70HzBudget
                    SkippedVblTicks = $skippedVblTicks
                    ColdFrames = $cold.Count
                    ColdRenderResolveP50Ms = [Math]::Round((Get-Percentile $coldTotal 0.50), 4)
                    ColdRenderResolveP95Ms = [Math]::Round((Get-Percentile $coldTotal 0.95), 4)
                    WarmFrames = $warm.Count
                    WarmRenderResolveP50Ms = [Math]::Round((Get-Percentile $warmTotal 0.50), 4)
                    WarmRenderResolveP95Ms = [Math]::Round((Get-Percentile $warmTotal 0.95), 4)
                    WarmRasterP50Ms = [Math]::Round((Get-Percentile $warmRaster 0.50), 4)
                    WarmRasterP95Ms = [Math]::Round((Get-Percentile $warmRaster 0.95), 4)
                    WarmShadingWorkerP50Ms = [Math]::Round((Get-Percentile $warmShade 0.50), 4)
                    WarmResolveP50Ms = [Math]::Round((Get-Percentile $warmResolve 0.50), 4)
                    WarmPostFilterP50Ms = [Math]::Round((Get-Percentile $warmPostFilter 0.50), 4)
                    WarmPostFilterP95Ms = [Math]::Round((Get-Percentile $warmPostFilter 0.95), 4)
                    WarmPresentationP50Ms = [Math]::Round((Get-Percentile $warmPresent 0.50), 4)
                    MaxAllocationBytes = $maxAllocation
                    FallbackFrames = $fallbackFrames
                    CoveredSamples = $coveredSamples
                    ShadedSamples = $shadedSamples
                    CoveredNotShadedSamples = [Math]::Max(
                        0L, [long]$coveredSamples - [long]$shadedSamples)
                    DepthBufferBytes = $depthBufferBytes
                    DepthPreparedPrimitives = $depthPreparedPrimitives
                    DepthEffectivePrimitives = $depthEffectivePrimitives
                    MetricsPath = "$runName/profile/metrics.csv"
                })
                Write-Host ("{0}: presents={1}, renderer={2}, present p50/p95={3}/{4} us" -f $runName, $rows.Count, $active.Count, (Get-Percentile $intervals.ToArray() 0.50), (Get-Percentile $intervals.ToArray() 0.95))
            }
        }
    }

    foreach ($scenario in $scenarios) {
        $exact = @($allFrames | Where-Object { $_.Scene -eq $scenario.Name -and $_.Mode -eq "exact" -and $_.Repeat -eq 1 } | Sort-Object PresentIndex)
        $exactByVbl = @{}
        foreach ($frame in $exact) {
            $exactByVbl[$frame.FrameKey] = $frame
        }
        foreach ($mode in $modes | Where-Object { $_.Name -ne "exact" }) {
            for ($repeat = 1; $repeat -le $Repetitions; $repeat++) {
                $candidate = @($allFrames | Where-Object { $_.Scene -eq $scenario.Name -and $_.Mode -eq $mode.Name -and $_.Repeat -eq $repeat } | Sort-Object PresentIndex)
                if ($candidate.Count -eq 0) {
                    throw "$($scenario.Name)/$($mode.Name) repeat $repeat produced no presentations"
                }
                $commonFrames = 0
                foreach ($frame in $candidate) {
                    if ($exactByVbl.ContainsKey($frame.FrameKey)) {
                        if ($frame.PaletteHash -ne $exactByVbl[$frame.FrameKey].PaletteHash) {
                            throw "$($scenario.Name)/$($mode.Name) repeat $repeat palette changed at VBL $($frame.VblFrame)"
                        }
                        $commonFrames++
                    }
                }
                if ($commonFrames -eq 0) {
                    throw "$($scenario.Name)/$($mode.Name) repeat $repeat did not overlap the exact timeline"
                }
                $run = @($allRuns | Where-Object {
                    $_.Scene -eq $scenario.Name -and $_.Mode -eq $mode.Name -and $_.Repeat -eq $repeat
                })[0]
                $run.ExpectedFrames = $exact.Count
                $run.MissedPresents = [Math]::Max(0, $exact.Count - $candidate.Count)
            }
        }
        foreach ($mode in $modes) {
            $first = @($allFrames | Where-Object { $_.Scene -eq $scenario.Name -and $_.Mode -eq $mode.Name -and $_.Repeat -eq 1 } | Sort-Object PresentIndex)
            for ($repeat = 2; $repeat -le $Repetitions; $repeat++) {
                $other = @($allFrames | Where-Object { $_.Scene -eq $scenario.Name -and $_.Mode -eq $mode.Name -and $_.Repeat -eq $repeat } | Sort-Object PresentIndex)
                $otherByVbl = @{}
                foreach ($frame in $other) {
                    $otherByVbl[$frame.FrameKey] = $frame
                }
                $commonRepeatFrames = 0
                foreach ($frame in $first) {
                    $key = $frame.FrameKey
                    if ($otherByVbl.ContainsKey($key)) {
                        $otherFrame = $otherByVbl[$key]
                        if ($frame.IndexHash -ne $otherFrame.IndexHash -or
                            $frame.PaletteHash -ne $otherFrame.PaletteHash) {
                            throw "$($scenario.Name)/$($mode.Name) repeat $repeat diverged at VBL $($frame.VblFrame)"
                        }
                        $commonRepeatFrames++
                    }
                }
                if ($commonRepeatFrames -eq 0) {
                    throw "$($scenario.Name)/$($mode.Name) repeat $repeat had no matching VBLs"
                }
            }
        }
    }

    $allRuns | Export-Csv -LiteralPath (Join-Path $OutputDirectory "summary.csv") -NoTypeInformation -Encoding UTF8
    $allFrames | Export-Csv -LiteralPath (Join-Path $OutputDirectory "frames.csv") -NoTypeInformation -Encoding UTF8
    $allRuns | Format-Table Scene,Mode,Repeat,RendererFrames,WarmRenderResolveP50Ms,WarmRenderResolveP95Ms,WarmRasterP50Ms,WarmPresentationP50Ms -AutoSize | Out-Host
    Write-Host "AA benchmark report: $OutputDirectory"
} finally {
    [Environment]::SetEnvironmentVariable("VOODKA_NOAUDIO", $oldNoAudio, "Process")
}
