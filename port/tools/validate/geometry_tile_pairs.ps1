[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)] [string]$ControlBenchmark,
    [Parameter(Mandatory = $true)] [string]$CandidateBenchmark,
    [Parameter(Mandatory = $true)] [string]$OutputDirectory,
    [string[]]$Scales = @("1", "2", "4"),
    [ValidateRange(7, 32)] [int]$Pairs = 7
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"
$ControlBenchmark = (Resolve-Path -LiteralPath $ControlBenchmark).Path
$CandidateBenchmark = (Resolve-Path -LiteralPath $CandidateBenchmark).Path
$OutputDirectory = [System.IO.Path]::GetFullPath($OutputDirectory)
if (Test-Path -LiteralPath $OutputDirectory) {
    if ((Get-ChildItem -LiteralPath $OutputDirectory -Force | Measure-Object).Count -ne 0) {
        throw "Output directory must be new or empty: $OutputDirectory"
    }
} else {
    New-Item -ItemType Directory -Path $OutputDirectory | Out-Null
}
$Scales = @($Scales | ForEach-Object { $_ -split "," } | ForEach-Object { $_.Trim() } | Where-Object { $_ })
$invalidScales = @($Scales | Where-Object { $_ -notin @("1", "2", "4") })
if ($Scales.Count -eq 0 -or $invalidScales.Count -gt 0) {
    throw "Scales must be one or more of 1, 2, and 4"
}

function Get-Percentile([double[]]$Values, [double]$Fraction) {
    $sorted = @($Values | Sort-Object)
    return [double]$sorted[[Math]::Min($sorted.Count - 1,
        [Math]::Max(0, [int][Math]::Ceiling($Fraction * $sorted.Count) - 1))]
}

function Invoke-TileBenchmark([string]$Executable, [string]$Binary,
                              [int]$Pair, [int]$Scale) {
    $info = [System.Diagnostics.ProcessStartInfo]::new()
    $info.FileName = $Executable
    $info.WorkingDirectory = Split-Path -Parent $Executable
    $info.UseShellExecute = $false
    $info.CreateNoWindow = $true
    $info.RedirectStandardOutput = $true
    $info.RedirectStandardError = $true
    $info.Arguments = "--tile-sweep --tile-scale $Scale --tile-workers 1"
    $process = [System.Diagnostics.Process]::new()
    $process.StartInfo = $info
    if (-not $process.Start()) { throw "Could not start $Executable" }
    $stdout = $process.StandardOutput.ReadToEnd()
    $stderr = $process.StandardError.ReadToEnd()
    $process.WaitForExit()
    $exitCode = $process.ExitCode
    $process.Dispose()
    $stem = "pair-{0:D2}-{1}-scale-{2}" -f $Pair, $Binary, $Scale
    [System.IO.File]::WriteAllText((Join-Path $OutputDirectory "$stem.csv"), $stdout)
    [System.IO.File]::WriteAllText((Join-Path $OutputDirectory "$stem.log"), $stderr)
    if ($exitCode -ne 0) { throw "$stem failed with exit code $exitCode`n$stderr" }

    $lines = @($stdout -split "`r?`n")
    $headerIndex = -1
    for ($index = 0; $index -lt $lines.Count; $index++) {
        if ($lines[$index].StartsWith("tile_size,")) {
            $headerIndex = $index
            break
        }
    }
    if ($headerIndex -lt 0) { throw "$stem has no CSV header" }
    $csvText = $lines[$headerIndex..($lines.Count - 1)] -join "`n"
    $rows = @($csvText | ConvertFrom-Csv | Where-Object {
        [int]$_.scale -eq $Scale -and [int]$_.requested_workers -eq 1
    })
    if ($rows.Count -ne 3) { throw "$stem expected three worker-1 tile rows, got $($rows.Count)" }
    return $rows
}

$pairedRows = [System.Collections.Generic.List[object]]::new()
foreach ($scaleText in $Scales) {
    $scale = [int]$scaleText
    for ($pair = 1; $pair -le $Pairs; $pair++) {
        $controlRows = $null
        $candidateRows = $null
        if (($pair % 2) -eq 1) {
            $controlRows = Invoke-TileBenchmark $ControlBenchmark "control" $pair $scale
            $candidateRows = Invoke-TileBenchmark $CandidateBenchmark "candidate" $pair $scale
        } else {
            $candidateRows = Invoke-TileBenchmark $CandidateBenchmark "candidate" $pair $scale
            $controlRows = Invoke-TileBenchmark $ControlBenchmark "control" $pair $scale
        }
        foreach ($tileSize in @(8, 16, 32)) {
            $control = $controlRows | Where-Object { [int]$_.tile_size -eq $tileSize }
            $candidate = $candidateRows | Where-Object { [int]$_.tile_size -eq $tileSize }
            if ($control.checksum -ne $candidate.checksum -or
                $control.primitive_count -ne $candidate.primitive_count -or
                $control.covered_samples -ne $candidate.covered_samples -or
                $control.shaded_samples -ne $candidate.shaded_samples -or
                $control.indexed_texel_reads -ne $candidate.indexed_texel_reads) {
                throw "P0/P1 workload or indexed checksum changed at scale=$scale tile=$tileSize pair=$pair"
            }
            $controlMs = [double]$control.p50_ms
            $candidateMs = [double]$candidate.p50_ms
            $pairedRows.Add([pscustomobject]@{
                Pair = $pair
                Scale = $scale
                TileSize = $tileSize
                ControlP50Ms = $controlMs
                CandidateP50Ms = $candidateMs
                ImprovementPercent = 100.0 * ($controlMs - $candidateMs) / $controlMs
                ControlP95Ms = [double]$control.p95_ms
                CandidateP95Ms = [double]$candidate.p95_ms
                Checksum = $control.checksum
                PrimitiveCount = [uint64]$control.primitive_count
                TileReferences = [uint64]$control.tile_count
                CoveredSamples = [uint64]$control.covered_samples
                ShadedSamples = [uint64]$control.shaded_samples
                IndexedTexelReads = [uint64]$control.indexed_texel_reads
            })
        }
        Write-Host "Completed pair $pair scale $scale"
    }
}

$pairedPath = Join-Path $OutputDirectory "paired-results.csv"
$pairedRows | Export-Csv -LiteralPath $pairedPath -NoTypeInformation
Write-Host "scale tile control_p50_ms candidate_p50_ms improvement_p50_pct improvement_p95_pct paired_spread_pct paired_95pct_ci_pct"
foreach ($scaleText in $Scales) {
    $scale = [int]$scaleText
    foreach ($tileSize in @(8, 16, 32)) {
        $group = @($pairedRows | Where-Object {
            $_.Scale -eq $scale -and $_.TileSize -eq $tileSize
        })
        $improvements = @($group | ForEach-Object { [double]$_.ImprovementPercent })
        $mean = ($improvements | Measure-Object -Average).Average
        $sumSquares = 0.0
        foreach ($value in $improvements) {
            $sumSquares += [Math]::Pow($value - $mean, 2)
        }
        $sampleDeviation = [Math]::Sqrt($sumSquares / ($improvements.Count - 1))
        $ciHalfWidth = 2.447 * $sampleDeviation / [Math]::Sqrt($improvements.Count)
        $spread = ($improvements | Measure-Object -Maximum).Maximum -
                  ($improvements | Measure-Object -Minimum).Minimum
        $controlP50 = Get-Percentile @($group | ForEach-Object { [double]$_.ControlP50Ms }) 0.50
        $candidateP50 = Get-Percentile @($group | ForEach-Object { [double]$_.CandidateP50Ms }) 0.50
        Write-Host ("{0} {1} {2:F4} {3:F4} {4:F2} {5:F2} {6:F2} [{7:F2},{8:F2}]" -f `
            $scale, $tileSize, $controlP50, $candidateP50,
            (Get-Percentile $improvements 0.50),
            (Get-Percentile $improvements 0.95), $spread,
            ($mean - $ciHalfWidth), ($mean + $ciHalfWidth))
    }
}
Write-Host "wrote $pairedPath"
