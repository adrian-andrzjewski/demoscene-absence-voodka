[CmdletBinding()]
param(
    [string]$Executable,
    [string]$Frames2Img,
    [string]$OutputDirectory,
    [ValidateRange(1000, 120000)]
    [int]$P2DurationMs = 10000,
    [ValidateRange(1000, 120000)]
    [int]$P5DurationMs = 30000,
    [ValidateRange(2, 8)]
    [int]$Repetitions = 2,
    [ValidateSet("compatibility", "display", "linear")]
    [string]$EnhancedColorSpace = "compatibility"
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..\..\..")).Path
if ([string]::IsNullOrWhiteSpace($Executable)) {
    $Executable = Join-Path $repoRoot "port\bin\Release\VOODKA_REFERENCE.exe"
}
if ([string]::IsNullOrWhiteSpace($Frames2Img)) {
    $Frames2Img = Join-Path $repoRoot "port\bin\Release\frames2img.exe"
}
$Executable = (Resolve-Path -LiteralPath $Executable).Path
$Frames2Img = (Resolve-Path -LiteralPath $Frames2Img).Path
if ([string]::IsNullOrWhiteSpace($OutputDirectory)) {
    $stamp = [DateTime]::UtcNow.ToString("yyyyMMdd-HHmmss")
    $OutputDirectory = Join-Path $repoRoot "port\build\texture-filter-capture-$stamp"
}
$OutputDirectory = [System.IO.Path]::GetFullPath($OutputDirectory)
if (Test-Path -LiteralPath $OutputDirectory) {
    if ((Get-ChildItem -LiteralPath $OutputDirectory -Force | Measure-Object).Count -ne 0) {
        throw "Output directory must be new or empty: $OutputDirectory"
    }
} else {
    New-Item -ItemType Directory -Path $OutputDirectory | Out-Null
}

if (-not ("VoodkaFilterCaptureHash" -as [type])) {
    Add-Type -TypeDefinition @"
using System;
using System.Collections.Generic;
using System.IO;
using System.Security.Cryptography;

public static class VoodkaFilterCaptureHash
{
    public const int FrameBytes = 320 * 200 + 768;
    public const int IndexBytes = 320 * 200;

    private static string Hex(byte[] bytes)
    {
        return BitConverter.ToString(bytes).Replace("-", "").ToLowerInvariant();
    }

    public static List<string[]> ReadFrames(string path)
    {
        var result = new List<string[]>();
        var frame = new byte[FrameBytes];
        using (var stream = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read))
        using (var sha = SHA256.Create())
        {
            int read;
            while ((read = stream.Read(frame, 0, frame.Length)) != 0)
            {
                if (read != frame.Length)
                    throw new InvalidDataException("Partial indexed-frame record in " + path);
                result.Add(new[] {
                    Hex(sha.ComputeHash(frame, 0, IndexBytes)),
                    Hex(sha.ComputeHash(frame, IndexBytes, FrameBytes - IndexBytes)),
                    Hex(sha.ComputeHash(frame, 0, FrameBytes))
                });
            }
        }
        return result;
    }
}
"@
}

function Quote-WindowsArgument([string]$Value) {
    if ($Value.Length -gt 0 -and $Value -notmatch '[\s"]') { return $Value }
    $builder = New-Object System.Text.StringBuilder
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

$scenarios = @(
    [pscustomobject]@{
        Key = "p2"
        Scene = "swiatynia-city"
        StartArguments = @("--scene", "swiatynia-city")
        DurationMs = $P2DurationMs
        RecordFrom = 0x0400
        RecordThrough = 0x0502
        Targets = @(
            [pscustomobject]@{ Name = "entry"; ModPos = 0x0400; Tolerance = 1 },
            [pscustomobject]@{ Name = "palette-transition"; ModPos = 0x0502; Tolerance = 1 }
        )
    },
    [pscustomobject]@{
        Key = "p5"
        Scene = "torus-ustep-village"
        StartArguments = @("--scene", "torus-ustep-village")
        DurationMs = $P5DurationMs
        RecordFrom = 0x1600
        RecordThrough = 0x1620
        Targets = @(
            [pscustomobject]@{ Name = "main-entry"; ModPos = 0x1600; Tolerance = 1 },
            [pscustomobject]@{ Name = "water-motion"; ModPos = 0x1610; Tolerance = 2 }
        )
    }
)
$rendererModes = @(
    [pscustomobject]@{ Name = "exact"; Arguments = @("--renderer=exact") },
    [pscustomobject]@{ Name = "enhanced"; Arguments = @(
        "--renderer=enhanced", "--enhanced-scale=1", "--enhanced-filter=bilinear",
        "--enhanced-workers=1", "--enhanced-color-space=$EnhancedColorSpace") }
)

$allFrames = [System.Collections.Generic.List[object]]::new()
$allSamples = [System.Collections.Generic.List[object]]::new()
$allRuns = [System.Collections.Generic.List[object]]::new()
$oldNoAudio = [Environment]::GetEnvironmentVariable("VOODKA_NOAUDIO", "Process")
[Environment]::SetEnvironmentVariable("VOODKA_NOAUDIO", "1", "Process")

try {
    $stimulusDirectory = Join-Path $OutputDirectory "stimulus"
    New-Item -ItemType Directory -Path $stimulusDirectory | Out-Null
    foreach ($scenario in $scenarios) {
        $seedTimeline = Join-Path $stimulusDirectory ("{0}-seed.timeline.txt" -f $scenario.Key)
        $seedArguments = @(
            "--libxmp-audio"
        ) + $scenario.StartArguments + @(
            "--auto-close-ms=$($scenario.DurationMs)",
            "--timeline", $seedTimeline
        )
        $seedArgumentLine = (($seedArguments | ForEach-Object {
            Quote-WindowsArgument ([string]$_)
        }) -join " ")
        $seedProcess = Start-Process -FilePath $Executable `
            -ArgumentList $seedArgumentLine `
            -WorkingDirectory (Split-Path -Parent $Executable) `
            -PassThru -Wait
        if ($seedProcess.ExitCode -ne 0 -or
            -not (Test-Path -LiteralPath $seedTimeline -PathType Leaf)) {
            throw "$($scenario.Key) timeline seed capture failed"
        }
        $seedModPos = @((Get-Content -LiteralPath $seedTimeline |
            Where-Object { $_ -and $_[0] -ne "#" } |
            ForEach-Object { [uint32]($_ -split '\s+')[2] }))
        if ($seedModPos.Count -eq 0 -or
            ($seedModPos | Measure-Object -Maximum).Maximum -lt $scenario.RecordThrough) {
            throw "$($scenario.Key) seed did not reach capture ModPos 0x$('{0:X4}' -f $scenario.RecordThrough)"
        }
        $seedFirst = [uint32](($seedModPos | Measure-Object -Minimum).Minimum)
        $seedLast = [uint32](($seedModPos | Measure-Object -Maximum).Maximum)
        Write-Host (("{0} stimulus: {1} VBL rows, ModPos 0x{2:X4}..0x{3:X4}") -f `
            $scenario.Key, $seedModPos.Count, $seedFirst, $seedLast)

        foreach ($mode in $rendererModes) {
            for ($repeat = 1; $repeat -le $Repetitions; $repeat++) {
                $runKey = "{0}-{1}-r{2}" -f $scenario.Key, $mode.Name, $repeat
                $runDirectory = Join-Path $OutputDirectory $runKey
                New-Item -ItemType Directory -Path $runDirectory | Out-Null
                $rawPath = Join-Path $runDirectory "frames.raw"
                $metadataPath = Join-Path $runDirectory "frames.csv"
                $timelinePath = Join-Path $runDirectory "timeline.txt"
                $arguments = @(
                    "--libxmp-audio"
                ) + $scenario.StartArguments + @(
                    "--timeline-replay", $seedTimeline,
                    "--timeline-replay-fast",
                    "--record-from-modpos=0x$('{0:X4}' -f $scenario.RecordFrom)",
                    "--record-through-modpos=0x$('{0:X4}' -f $scenario.RecordThrough)",
                    "--record-exit-through-modpos",
                    "--auto-close-ms=120000",
                    "--record", $runDirectory,
                    "--timeline", $timelinePath
                ) + $mode.Arguments
                $argumentLine = (($arguments | ForEach-Object {
                    Quote-WindowsArgument ([string]$_)
                }) -join " ")
                $stopwatch = [System.Diagnostics.Stopwatch]::StartNew()
                $process = Start-Process -FilePath $Executable `
                    -ArgumentList $argumentLine `
                    -WorkingDirectory (Split-Path -Parent $Executable) `
                    -PassThru -Wait
                $stopwatch.Stop()
                if ($process.ExitCode -ne 0) {
                    throw "$runKey exited with code $($process.ExitCode)"
                }
                foreach ($required in @($rawPath, $metadataPath, $timelinePath)) {
                    if (-not (Test-Path -LiteralPath $required -PathType Leaf)) {
                        throw "$runKey did not produce $(Split-Path -Leaf $required)"
                    }
                }

                $rawLength = (Get-Item -LiteralPath $rawPath).Length
                if (($rawLength % [VoodkaFilterCaptureHash]::FrameBytes) -ne 0) {
                    throw "$runKey has a truncated frames.raw record"
                }
                $frameCount = [int]($rawLength / [VoodkaFilterCaptureHash]::FrameBytes)
                $metadata = @(Import-Csv -LiteralPath $metadataPath)
                if ($metadata.Count -ne $frameCount) {
                    throw "$runKey has $frameCount raw frames but $($metadata.Count) metadata rows"
                }
                $hashes = [VoodkaFilterCaptureHash]::ReadFrames($rawPath)
                if ($hashes.Count -ne $frameCount -or $frameCount -lt 2) {
                    throw "$runKey has an invalid or too-short frame sequence"
                }

                $deltas = [System.Collections.Generic.List[double]]::new()
                $previousQpc = [uint64]0
                $minModPos = [uint32]::MaxValue
                $maxModPos = [uint32]0
                for ($index = 0; $index -lt $frameCount; $index++) {
                    $row = $metadata[$index]
                    if ([int]$row.present_index -ne $index) {
                        throw "$runKey metadata present_index is not contiguous at $index"
                    }
                    $qpc = [uint64]$row.qpc_us
                    $delta = if ($index -eq 0) { 0.0 } else {
                        if ($qpc -le $previousQpc) { throw "$runKey QPC timestamps did not increase" }
                        [double]($qpc - $previousQpc)
                    }
                    if ($index -gt 0) { $deltas.Add($delta) }
                    $previousQpc = $qpc
                    $modpos = [uint32]$row.modpos
                    $minModPos = [Math]::Min($minModPos, $modpos)
                    $maxModPos = [Math]::Max($maxModPos, $modpos)
                    $allFrames.Add([pscustomobject]@{
                        Run = $runKey
                        Scene = $scenario.Key
                        Renderer = $mode.Name
                        Repeat = $repeat
                        PresentIndex = $index
                        VblFrame = [uint64]$row.vbl_frame
                        QpcUs = $qpc
                        PresentDeltaUs = $delta
                        ModPos = $modpos
                        RendererFrame = [uint64]$row.renderer_frame
                        WorkerCount = [uint64]$row.worker_count
                        PrimitiveCount = [uint64]$row.primitive_count
                        TileCount = [uint64]$row.tile_count
                        CoveredSamples = [uint64]$row.covered_samples
                        ShadedSamples = [uint64]$row.shaded_samples
                        NearestSamples = [uint64]$row.nearest_samples
                        BilinearSamples = [uint64]$row.bilinear_samples
                        IndexedTexelReads = [uint64]$row.indexed_texel_reads
                        Fallback = [uint64]$row.fallback
                        IndexSha256 = $hashes[$index][0]
                        PaletteSha256 = $hashes[$index][1]
                        FrameSha256 = $hashes[$index][2]
                    })
                }

                $uniqueRendererFrames = @($metadata |
                    Where-Object { [uint64]$_.renderer_frame -gt 0 } |
                    Group-Object renderer_frame |
                    ForEach-Object { $_.Group[0] })
                $coveredTotal = [uint64]0
                $shadedTotal = [uint64]0
                $nearestTotal = [uint64]0
                $bilinearTotal = [uint64]0
                $fetchTotal = [uint64]0
                foreach ($stat in $uniqueRendererFrames) {
                    $coveredTotal += [uint64]$stat.covered_samples
                    $shadedTotal += [uint64]$stat.shaded_samples
                    $nearestTotal += [uint64]$stat.nearest_samples
                    $bilinearTotal += [uint64]$stat.bilinear_samples
                    $fetchTotal += [uint64]$stat.indexed_texel_reads
                }
                $allRuns.Add([pscustomobject]@{
                    Run = $runKey
                    Scene = $scenario.Key
                    Renderer = $mode.Name
                    Repeat = $repeat
                    DurationMs = $scenario.DurationMs
                    ProcessMs = $stopwatch.ElapsedMilliseconds
                    Frames = $frameCount
                    FirstModPos = $minModPos
                    LastModPos = $maxModPos
                    P50PresentIntervalUs = [Math]::Round((Get-Percentile $deltas.ToArray() 0.50), 2)
                    P95PresentIntervalUs = [Math]::Round((Get-Percentile $deltas.ToArray() 0.95), 2)
                    InstrumentedRendererFrames = $uniqueRendererFrames.Count
                    CoveredSamples = $coveredTotal
                    ShadedSamples = $shadedTotal
                    NearestSamples = $nearestTotal
                    BilinearSamples = $bilinearTotal
                    IndexedTexelReads = $fetchTotal
                    Scale = if ($mode.Name -eq "enhanced") { 1 } else { 0 }
                    Workers = if ($mode.Name -eq "enhanced") { 1 } else { 0 }
                    RawPath = $rawPath
                })

                $imageDirectory = Join-Path $runDirectory "samples"
                New-Item -ItemType Directory -Path $imageDirectory | Out-Null
                foreach ($target in $scenario.Targets) {
                    $bestIndex = -1
                    $bestDistance = [int]::MaxValue
                    for ($index = 0; $index -lt $frameCount; $index++) {
                        $distance = [Math]::Abs([int64]$metadata[$index].modpos - [int64]$target.ModPos)
                        if ($distance -lt $bestDistance) {
                            $bestIndex = $index
                            $bestDistance = [int]$distance
                        }
                    }
                    if ($bestIndex -lt 0 -or $bestDistance -gt $target.Tolerance) {
                        throw "$runKey missed target ModPos 0x$('{0:X4}' -f $target.ModPos); nearest delta=$bestDistance"
                    }
                    & $Frames2Img $rawPath $imageDirectory ([string]$bestIndex) "1"
                    if ($LASTEXITCODE -ne 0) { throw "frames2img failed for $runKey" }
                    $allSamples.Add([pscustomobject]@{
                        Run = $runKey
                        Scene = $scenario.Key
                        Renderer = $mode.Name
                        Repeat = $repeat
                        Sample = $target.Name
                        TargetModPos = $target.ModPos
                        PresentIndex = $bestIndex
                        ActualModPos = [uint32]$metadata[$bestIndex].modpos
                        ModPosDistance = $bestDistance
                        FrameSha256 = $hashes[$bestIndex][2]
                        PngPath = Join-Path $imageDirectory ("frame_{0:D5}.png" -f $bestIndex)
                    })
                }
                Write-Host (("{0}: {1} frames, ModPos 0x{2:X4}..0x{3:X4}, " +
                    "present p50/p95={4}/{5} us") -f $runKey, $frameCount,
                    $minModPos, $maxModPos,
                    (Get-Percentile $deltas.ToArray() 0.50),
                    (Get-Percentile $deltas.ToArray() 0.95))
            }
        }
    }

    $comparisons = [System.Collections.Generic.List[object]]::new()
    foreach ($scenario in $scenarios) {
        foreach ($mode in $rendererModes) {
            $group = @($allRuns | Where-Object {
                $_.Scene -eq $scenario.Key -and $_.Renderer -eq $mode.Name
            } | Sort-Object Repeat)
            for ($repeatIndex = 1; $repeatIndex -lt $group.Count; $repeatIndex++) {
                $first = $group[$repeatIndex - 1]
                $second = $group[$repeatIndex]
                $left = @($allFrames | Where-Object { $_.Run -eq $first.Run } | Sort-Object PresentIndex)
                $right = @($allFrames | Where-Object { $_.Run -eq $second.Run } | Sort-Object PresentIndex)
                $common = [Math]::Min($left.Count, $right.Count)
                $mismatch = -1
                for ($index = 0; $index -lt $common; $index++) {
                    if ($left[$index].FrameSha256 -ne $right[$index].FrameSha256 -or
                        $left[$index].ModPos -ne $right[$index].ModPos -or
                        $left[$index].VblFrame -ne $right[$index].VblFrame) {
                        $mismatch = $index
                        break
                    }
                }
                if ($mismatch -ge 0) {
                    throw "Repeated output diverged for $($scenario.Key)/$($mode.Name) at present $mismatch"
                }
                foreach ($target in $scenario.Targets) {
                    $samples = @($allSamples | Where-Object {
                        $_.Scene -eq $scenario.Key -and $_.Renderer -eq $mode.Name -and
                        $_.Sample -eq $target.Name -and
                        ($_.Repeat -eq $first.Repeat -or $_.Repeat -eq $second.Repeat)
                    } | Sort-Object Repeat)
                    if ($samples.Count -lt 2 -or $samples[0].FrameSha256 -ne $samples[1].FrameSha256) {
                        throw "Repeated target sample changed for $($scenario.Key)/$($mode.Name)/$($target.Name)"
                    }
                }
                $comparisons.Add([pscustomobject]@{
                    Scene = $scenario.Key
                    Renderer = $mode.Name
                    FirstRepeat = $first.Repeat
                    SecondRepeat = $second.Repeat
                    CommonFrames = $common
                    ComparedFramesIdentical = $common
                    FrameCountDelta = $second.Frames - $first.Frames
                    Result = "identical common prefix and target samples"
                })
            }
        }
    }

    $allFrames | Export-Csv -LiteralPath (Join-Path $OutputDirectory "frames.csv") -NoTypeInformation -Encoding UTF8
    $allSamples | Export-Csv -LiteralPath (Join-Path $OutputDirectory "samples.csv") -NoTypeInformation -Encoding UTF8
    $allRuns | Export-Csv -LiteralPath (Join-Path $OutputDirectory "runs.csv") -NoTypeInformation -Encoding UTF8
    $comparisons | Export-Csv -LiteralPath (Join-Path $OutputDirectory "repeat-checks.csv") -NoTypeInformation -Encoding UTF8
    Write-Host "Capture report: $OutputDirectory"
} finally {
    [Environment]::SetEnvironmentVariable("VOODKA_NOAUDIO", $oldNoAudio, "Process")
}
