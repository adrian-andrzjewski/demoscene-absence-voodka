Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

function New-P2LightingReplaySlice {
    [CmdletBinding()]
    param(
        [Parameter(Mandatory = $true)]
        [string]$TimelineFixture,
        [Parameter(Mandatory = $true)]
        [string]$OutputDirectory,
        [uint32]$StartModPos = 0x0510,
        [uint32]$StopModPos = 0x0525,
        [uint32]$RequiredFollowingModPos = 0x0526
    )

    $timelineRows = [System.Collections.Generic.List[object]]::new()
    [uint64]$expectedInputFrame = 1
    foreach ($line in [System.IO.File]::ReadLines($TimelineFixture)) {
        $trimmed = $line.Trim()
        if (-not $trimmed -or $trimmed.StartsWith("#")) { continue }
        $parts = @($trimmed -split '\s+')
        if ($parts.Count -ne 4) { throw "Invalid P2 timeline row: $line" }
        $frame = [uint64]$parts[0]
        $modpos = [uint32]$parts[2]
        if ($frame -ne $expectedInputFrame -or $modpos -gt [uint32]0xffff) {
            throw "P2 timeline rows must be contiguous and contain a 16-bit ModPos"
        }
        $timelineRows.Add([pscustomobject]@{
            QpcUs = $parts[1]
            ModPos = $modpos
            AudioUs = $parts[3]
        })
        $expectedInputFrame++
    }

    $startIndex = -1
    for ($index = 0; $index -lt $timelineRows.Count; $index++) {
        if ($timelineRows[$index].ModPos -ge $StartModPos) {
            $startIndex = $index
            break
        }
    }
    if ($startIndex -lt 0) {
        throw "P2 timeline does not reach ModPos 0x$('{0:x4}' -f $StartModPos)"
    }

    $selectedRows = @($timelineRows.GetRange(
        $startIndex, $timelineRows.Count - $startIndex).ToArray())
    if ($selectedRows[-1].ModPos -lt $RequiredFollowingModPos) {
        throw "P2 timeline must extend past the capture stop ModPos"
    }

    $lastCaptureIndex = -1
    for ($index = 0; $index -lt $selectedRows.Count; $index++) {
        if ($selectedRows[$index].ModPos -ge $StopModPos) {
            $lastCaptureIndex = $index
            break
        }
    }
    if ($lastCaptureIndex -lt 0) {
        throw "P2 replay slice does not reach ModPos 0x$('{0:x4}' -f $StopModPos)"
    }

    $trimmedFixture = Join-Path $OutputDirectory "p2-after-entry.timeline.txt"
    $fixtureLines = [System.Collections.Generic.List[string]]::new()
    $fixtureLines.Add("# frame qpc_us modpos audio_elapsed_us")
    [uint64]$frameNumber = 0
    foreach ($row in $selectedRows) {
        $frameNumber++
        $fixtureLines.Add("$frameNumber $($row.QpcUs) $($row.ModPos) $($row.AudioUs)")
    }
    Set-Content -LiteralPath $trimmedFixture -Value $fixtureLines -Encoding ascii

    # The P2 scene presents once at entry before replaying fixture timer rows.
    [uint64]$sceneEntryPresentations = 1
    [uint64]$captureRowsThroughStop = [uint64]$lastCaptureIndex + 1
    return [pscustomobject]@{
        Path = $trimmedFixture
        ExpectedPresentations = $captureRowsThroughStop + $sceneEntryPresentations
        CaptureRowsThroughStop = $captureRowsThroughStop
    }
}

function ConvertTo-WindowsArgumentLine {
    [CmdletBinding()]
    param([Parameter(Mandatory = $true)][string]$Value)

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

function Get-NearestRankPercentile {
    [CmdletBinding()]
    param(
        [Parameter(Mandatory = $true)][double[]]$Values,
        [Parameter(Mandatory = $true)][ValidateRange(0.0, 1.0)][double]$Fraction
    )

    if ($Values.Count -eq 0) { throw "Cannot calculate a percentile from no values" }
    $ordered = @($Values | Sort-Object)
    $index = [Math]::Max(0, [Math]::Min(
        $ordered.Count - 1, [int][Math]::Ceiling($Fraction * $ordered.Count) - 1))
    return [double]$ordered[$index]
}

function Get-MedianValue {
    [CmdletBinding()]
    param([Parameter(Mandatory = $true)][double[]]$Values)

    if ($Values.Count -eq 0) { throw "Cannot calculate a median from no values" }
    $ordered = @($Values | Sort-Object)
    $middle = [int][Math]::Floor($ordered.Count / 2)
    if (($ordered.Count % 2) -eq 1) { return [double]$ordered[$middle] }
    return ([double]$ordered[$middle - 1] + [double]$ordered[$middle]) / 2.0
}

Export-ModuleMember -Function New-P2LightingReplaySlice, ConvertTo-WindowsArgumentLine, `
    Get-NearestRankPercentile, Get-MedianValue
