Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

function Get-Sha256Hex {
    [CmdletBinding()]
    param([Parameter(Mandatory = $true)][string]$LiteralPath)

    $stream = $null
    $sha256 = $null
    try {
        $stream = [System.IO.File]::OpenRead($LiteralPath)
        $sha256 = [System.Security.Cryptography.SHA256]::Create()
        $digest = $sha256.ComputeHash($stream)
        return [System.BitConverter]::ToString($digest).Replace("-", "").ToLowerInvariant()
    } finally {
        if ($null -ne $sha256) { $sha256.Dispose() }
        if ($null -ne $stream) { $stream.Dispose() }
    }
}

function New-VrWorldCameraLightReplaySlice {
    [CmdletBinding()]
    param(
        [Parameter(Mandatory = $true)]
        [string]$TimelineFixture,
        [Parameter(Mandatory = $true)]
        [string]$OutputDirectory,
        [ValidateSet("P2", "P5")]
        [string]$Scene = "P2",
        [uint32]$StartModPos = 0x0510,
        [uint32]$StopModPos = 0x0525,
        [uint32]$RequiredFollowingModPos = 0x0526
    )

    $sceneLabel = $Scene.ToUpperInvariant()

    $timelineRows = [System.Collections.Generic.List[object]]::new()
    [uint64]$expectedInputFrame = 1
    foreach ($line in [System.IO.File]::ReadLines($TimelineFixture)) {
        $trimmed = $line.Trim()
        if (-not $trimmed -or $trimmed.StartsWith("#")) { continue }
        $parts = @($trimmed -split '\s+')
        if ($parts.Count -ne 4) { throw "Invalid $sceneLabel timeline row: $line" }
        $frame = [uint64]$parts[0]
        $modpos = [uint32]$parts[2]
        if ($frame -ne $expectedInputFrame -or $modpos -gt [uint32]0xffff) {
            throw "$sceneLabel timeline rows must be contiguous and contain a 16-bit ModPos"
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
        throw "$sceneLabel timeline does not reach ModPos 0x$('{0:x4}' -f $StartModPos)"
    }

    # P5's water and mirror state must be replayed from its scene entry. P2's
    # profile capture has no such pre-window state, so it can start at the
    # first camera-light checkpoint to keep the focused replay short.
    if ($Scene -eq "P5") {
        $selectedRows = @($timelineRows.ToArray())
    } else {
        $selectedRows = @($timelineRows.GetRange(
            $startIndex, $timelineRows.Count - $startIndex).ToArray())
    }
    if ($selectedRows[-1].ModPos -lt $RequiredFollowingModPos) {
        throw "$sceneLabel timeline must extend past the capture stop ModPos"
    }

    [uint64]$expectedPresentations = 0
    if ($Scene -eq "P5") {
        $expectedPresentations = @($selectedRows | Where-Object {
            $_.ModPos -ge $StartModPos -and $_.ModPos -le $StopModPos
        }).Count
        if ($expectedPresentations -eq 0) {
            throw "$sceneLabel timeline contains no rows in the capture ModPos window"
        }
    } else {
        $lastCaptureIndex = -1
        for ($index = 0; $index -lt $selectedRows.Count; $index++) {
            if ($selectedRows[$index].ModPos -ge $StopModPos) {
                $lastCaptureIndex = $index
                break
            }
        }
        if ($lastCaptureIndex -lt 0) {
            throw "$sceneLabel replay slice does not reach ModPos 0x$('{0:x4}' -f $StopModPos)"
        }
        $captureRowsThroughStop = [uint64]$lastCaptureIndex + 1
        # P2 presents once at scene entry before replaying its trimmed rows.
        $expectedPresentations = $captureRowsThroughStop + 1
    }

    $trimmedFixture = Join-Path $OutputDirectory `
        ("{0}-replay.timeline.txt" -f $Scene.ToLowerInvariant())
    $fixtureLines = [System.Collections.Generic.List[string]]::new()
    $fixtureLines.Add("# frame qpc_us modpos audio_elapsed_us")
    [uint64]$frameNumber = 0
    foreach ($row in $selectedRows) {
        $frameNumber++
        $fixtureLines.Add("$frameNumber $($row.QpcUs) $($row.ModPos) $($row.AudioUs)")
    }
    Set-Content -LiteralPath $trimmedFixture -Value $fixtureLines -Encoding ascii

    return [pscustomobject]@{
        Path = $trimmedFixture
        ExpectedPresentations = $expectedPresentations
        CaptureRowsThroughStop = if ($Scene -eq "P5") {
            $expectedPresentations
        } else {
            $captureRowsThroughStop
        }
    }
}

function New-P2LightingReplaySlice {
    [CmdletBinding()]
    param(
        [Parameter(Mandatory = $true)][string]$TimelineFixture,
        [Parameter(Mandatory = $true)][string]$OutputDirectory,
        [uint32]$StartModPos = 0x0510,
        [uint32]$StopModPos = 0x0525,
        [uint32]$RequiredFollowingModPos = 0x0526
    )

    return New-VrWorldCameraLightReplaySlice `
        -TimelineFixture $TimelineFixture -OutputDirectory $OutputDirectory `
        -Scene P2 -StartModPos $StartModPos -StopModPos $StopModPos `
        -RequiredFollowingModPos $RequiredFollowingModPos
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

Export-ModuleMember -Function New-VrWorldCameraLightReplaySlice, `
    New-P2LightingReplaySlice, ConvertTo-WindowsArgumentLine, `
    Get-NearestRankPercentile, Get-MedianValue, Get-Sha256Hex
