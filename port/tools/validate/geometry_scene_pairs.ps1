[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)] [string]$ControlExecutable,
    [Parameter(Mandatory = $true)] [string]$CandidateExecutable,
    [Parameter(Mandatory = $true)] [string]$SeedDirectory,
    [Parameter(Mandatory = $true)] [string]$OutputDirectory,
    [string[]]$ScenarioNames = @("p4", "p5"),
    [ValidateSet("none", "ssaa2", "ssaa4")] [string]$ModeName = "ssaa2",
    [ValidateSet("8", "16", "32")] [string]$ControlTileSize = "16",
    [ValidateSet("8", "16", "32")] [string]$CandidateTileSize = "16",
    [switch]$ControlCoarseTileReject,
    [switch]$CandidateCoarseTileReject,
    [switch]$ControlNoCoarseTileReject,
    [switch]$CandidateNoCoarseTileReject,
    [ValidateRange(7, 32)] [int]$Pairs = 7
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"
$ControlExecutable = (Resolve-Path -LiteralPath $ControlExecutable).Path
$CandidateExecutable = (Resolve-Path -LiteralPath $CandidateExecutable).Path
$SeedDirectory = (Resolve-Path -LiteralPath $SeedDirectory).Path
$ScenarioNames = @($ScenarioNames | ForEach-Object { $_ -split "," } |
    ForEach-Object { $_.Trim() } | Where-Object { $_ })
if (($ControlCoarseTileReject -and $ControlNoCoarseTileReject) -or
    ($CandidateCoarseTileReject -and $CandidateNoCoarseTileReject)) {
    throw "Coarse rejection on/off controls are mutually exclusive per renderer"
}
$controlCoarseTilePolicy = if ($ControlNoCoarseTileReject) { "off" }
    elseif ($ControlCoarseTileReject) { "on" } else { "default" }
$candidateCoarseTilePolicy = if ($CandidateNoCoarseTileReject) { "off" }
    elseif ($CandidateCoarseTileReject) { "on" } else { "default" }
$Runner = Join-Path $PSScriptRoot "aa_benchmark.ps1"
$OutputDirectory = [System.IO.Path]::GetFullPath($OutputDirectory)
if (Test-Path -LiteralPath $OutputDirectory) {
    if ((Get-ChildItem -LiteralPath $OutputDirectory -Force |
         Measure-Object).Count -ne 0) {
        throw "Output directory must be new or empty: $OutputDirectory"
    }
} else {
    New-Item -ItemType Directory -Path $OutputDirectory | Out-Null
}

function Invoke-Campaign([string]$Executable, [string]$Name,
                         [int]$Pair, [string[]]$Scenes,
                         [string]$TileSize, [string]$CoarseTilePolicy) {
    $directory = Join-Path $OutputDirectory ("pair-{0:D2}-{1}" -f $Pair, $Name)
    $runnerArgs = @{
        Executable = $Executable
        SeedDirectory = $SeedDirectory
        ScenarioNames = $Scenes
        ModeNames = $ModeName
        Repetitions = 2
        OutputDirectory = $directory
        TileSize = [int]$TileSize
    }
    if ($CoarseTilePolicy -eq "on") {
        $runnerArgs.CoarseTileReject = $true
    } elseif ($CoarseTilePolicy -eq "off") {
        $runnerArgs.DisableCoarseTileReject = $true
    }
    & $Runner @runnerArgs `
        | Out-Host
    $summaryPath = Join-Path $directory "summary.csv"
    if (-not (Test-Path -LiteralPath $summaryPath -PathType Leaf)) {
        throw "$Name pair $Pair did not produce summary.csv"
    }
    $rows = @(Import-Csv -LiteralPath $summaryPath | Where-Object {
        $_.Mode -eq $ModeName
    })
    if ($rows.Count -lt 2) {
        throw "$Name pair $Pair produced fewer than two requested mode rows"
    }
    foreach ($row in $rows) {
        $row | Add-Member -NotePropertyName FramesPath `
            -NotePropertyValue (Join-Path $directory "frames.csv")
    }
    foreach ($row in $rows) {
        if ([int]$row.RendererFrames -eq 0 -or
            [int]$row.FallbackFrames -ne 0 -or
            [double]::Parse($row.WarmRasterP50Ms,
                [Globalization.CultureInfo]::InvariantCulture) -le 0) {
            throw "$Name pair $Pair $($row.Scene) had no raster workload or fell back"
        }
    }
    return $rows
}

function Assert-FrameHashesMatch($ControlRows, $CandidateRows,
                                 [string]$Mode, [int]$Pair) {
    $controlPath = $ControlRows[0].FramesPath
    $candidatePath = $CandidateRows[0].FramesPath
    $controlFrames = @(Import-Csv -LiteralPath $controlPath | Where-Object {
        $_.Mode -eq $Mode
    })
    $candidateFrames = @(Import-Csv -LiteralPath $candidatePath | Where-Object {
        $_.Mode -eq $Mode
    })
    $keyFields = @("Scene", "Mode", "Repeat", "FrameKey")
    $candidateByKey = @{}
    foreach ($row in $candidateFrames) {
        $key = ($keyFields | ForEach-Object { [string]$row.$_ }) -join "|"
        if ($candidateByKey.ContainsKey($key)) {
            throw "candidate pair $Pair has duplicate frame key $key"
        }
        $candidateByKey[$key] = $row
    }
    if ($controlFrames.Count -ne $candidateFrames.Count) {
        throw "pair $Pair frame counts differ: control=$($controlFrames.Count) candidate=$($candidateFrames.Count)"
    }
    foreach ($row in $controlFrames) {
        $key = ($keyFields | ForEach-Object { [string]$row.$_ }) -join "|"
        if (-not $candidateByKey.ContainsKey($key)) {
            throw "candidate pair $Pair is missing frame key $key"
        }
        $candidate = $candidateByKey[$key]
        if ($row.IndexHash -ne $candidate.IndexHash -or
            $row.PaletteHash -ne $candidate.PaletteHash) {
            throw "pair $Pair output hashes differ at frame $key"
        }
    }
}

$pairedRows = [System.Collections.Generic.List[object]]::new()
for ($pair = 1; $pair -le $Pairs; $pair++) {
    if (($pair % 2) -eq 1) {
        $control = Invoke-Campaign $ControlExecutable "control" $pair $ScenarioNames `
            $ControlTileSize $controlCoarseTilePolicy
        $candidate = Invoke-Campaign $CandidateExecutable "candidate" $pair $ScenarioNames `
            $CandidateTileSize $candidateCoarseTilePolicy
    } else {
        $candidate = Invoke-Campaign $CandidateExecutable "candidate" $pair $ScenarioNames `
            $CandidateTileSize $candidateCoarseTilePolicy
        $control = Invoke-Campaign $ControlExecutable "control" $pair $ScenarioNames `
            $ControlTileSize $controlCoarseTilePolicy
    }
    Assert-FrameHashesMatch $control $candidate $ModeName $pair
    foreach ($scene in $ScenarioNames) {
        $controlScene = @($control | Where-Object { $_.Scene -eq $scene })
        $candidateScene = @($candidate | Where-Object { $_.Scene -eq $scene })
        foreach ($repeat in 1..2) {
            $controlRow = $controlScene | Where-Object { [int]$_.Repeat -eq $repeat }
            $candidateRow = $candidateScene | Where-Object { [int]$_.Repeat -eq $repeat }
            if ($null -eq $controlRow -or $null -eq $candidateRow -or
                [int]$controlRow.RendererFrames -ne [int]$candidateRow.RendererFrames) {
                throw "$scene pair $pair repeat $repeat has mismatched renderer frame counts"
            }
        }
        $controlRaster = ($controlScene | ForEach-Object {
            [double]::Parse($_.WarmRasterP50Ms,
                [Globalization.CultureInfo]::InvariantCulture)
        } | Measure-Object -Average).Average
        $candidateRaster = ($candidateScene | ForEach-Object {
            [double]::Parse($_.WarmRasterP50Ms,
                [Globalization.CultureInfo]::InvariantCulture)
        } | Measure-Object -Average).Average
        $controlRender = ($controlScene | ForEach-Object {
            [double]::Parse($_.WarmRenderResolveP50Ms,
                [Globalization.CultureInfo]::InvariantCulture)
        } | Measure-Object -Average).Average
        $candidateRender = ($candidateScene | ForEach-Object {
            [double]::Parse($_.WarmRenderResolveP50Ms,
                [Globalization.CultureInfo]::InvariantCulture)
        } | Measure-Object -Average).Average
        $pairedRows.Add([pscustomobject]@{
            Scene = $scene
            Pair = $pair
            ControlTileSize = [int]$ControlTileSize
            CandidateTileSize = [int]$CandidateTileSize
            ControlCoarseTilePolicy = $controlCoarseTilePolicy
            CandidateCoarseTilePolicy = $candidateCoarseTilePolicy
            ControlRasterP50Ms = $controlRaster
            CandidateRasterP50Ms = $candidateRaster
            RasterRegressionPercent = 100.0 * ($candidateRaster - $controlRaster) / $controlRaster
            ControlRenderP50Ms = $controlRender
            CandidateRenderP50Ms = $candidateRender
            RenderRegressionPercent = 100.0 * ($candidateRender - $controlRender) / $controlRender
        })
    }
    Write-Host "Completed alternating scene pair $pair for $($ScenarioNames -join ',')"
}

$pairPath = Join-Path $OutputDirectory "paired-scenes.csv"
$pairedRows | Export-Csv -LiteralPath $pairPath -NoTypeInformation
Write-Host "scene mode raster_regression_median_pct raster_regression_95pct_ci render_regression_median_pct render_regression_95pct_ci"
foreach ($scene in $ScenarioNames) {
    $group = @($pairedRows | Where-Object { $_.Scene -eq $scene })
    foreach ($field in @("RasterRegressionPercent", "RenderRegressionPercent")) {
        $values = @($group | ForEach-Object { [double]$_.$field })
        $mean = ($values | Measure-Object -Average).Average
        $sumSquares = 0.0
        foreach ($value in $values) {
            $sumSquares += [Math]::Pow($value - $mean, 2)
        }
        $deviation = [Math]::Sqrt($sumSquares / ($values.Count - 1))
        $halfWidth = 2.447 * $deviation / [Math]::Sqrt($values.Count)
        if ($field -eq "RasterRegressionPercent") {
            $rasterMedian = [double](@($values | Sort-Object)[3])
        } else {
            $renderMedian = [double](@($values | Sort-Object)[3])
        }
        $ci = "[{0:F2},{1:F2}]" -f ($mean - $halfWidth), ($mean + $halfWidth)
        if ($field -eq "RasterRegressionPercent") { $rasterCi = $ci }
        else { $renderCi = $ci }
    }
    Write-Host ("{0} {1} {2:F2} {3} {4:F2} {5}" -f `
        $scene, $ModeName, $rasterMedian, $rasterCi,
        $renderMedian, $renderCi)
}
Write-Host "wrote $pairPath"
