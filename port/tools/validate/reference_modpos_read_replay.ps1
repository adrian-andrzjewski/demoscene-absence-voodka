[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [ValidateSet("P1", "P2", "P3", "P4", "P5", "P6", "P7", "P8")]
    [string]$Scene,
    [string]$Executable,
    [Parameter(Mandatory = $true)]
    [string]$OutputDirectory,
    [switch]$CameraSourceReplay,
    [string]$NonuniformPaletteTransitionModPos,
    [string]$PresentedReadbackModPos,
    [string]$PresentedReadbackPresentIndex,
    [string]$PresentedReadbackPaletteHash,
    [string]$PresentedWhitePaletteReadbackModPos,
    [ValidateSet("off", "low", "high")]
    [string]$LightingGtao = "off",
    [ValidateRange(0.01, 100.0)]
    [float]$LightingGtaoRadiusMeters = 0.25,
    [ValidateRange(1, 8)]
    [int]$Workers = 4,
    [ValidateRange(60, 600)]
    [int]$TimeoutSeconds = 240
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$validationModule = Join-Path $PSScriptRoot "p2_lighting_profile_validation.psm1"
Import-Module -Name $validationModule -Force

$logicalFrameWidth = 320
$logicalFrameHeight = 200
$indexedPixelByteLength = [uint64]$logicalFrameWidth * $logicalFrameHeight
$dacPaletteEntryCount = 256
$dacColorComponentCount = 3
$dacPaletteByteLength = $dacPaletteEntryCount * $dacColorComponentCount
$indexedFrameRecordByteLength =
    $indexedPixelByteLength + $dacPaletteByteLength
$activeDepthStatus = 2 # VK_ENHANCED_DEPTH_STATUS_ACTIVE

function ReadIndexedFramePalette(
    [System.IO.FileStream]$Stream,
    [uint64]$PresentIndex
) {
    $paletteOffset = [int64](
        $PresentIndex * $indexedFrameRecordByteLength +
        $indexedPixelByteLength)
    $Stream.Position = $paletteOffset
    $palette = [byte[]]::new($dacPaletteByteLength)
    $offset = 0
    while ($offset -lt $palette.Length) {
        $read = $Stream.Read($palette, $offset, $palette.Length - $offset)
        if ($read -le 0) {
            throw "Indexed capture ended inside presentation $PresentIndex's palette"
        }
        $offset += $read
    }
    return ,$palette
}

function TestUniformDacPalette([byte[]]$Palette) {
    if ($Palette.Length -ne $dacPaletteByteLength) { return $false }
    for ($offset = 3; $offset -lt $Palette.Length; $offset += 3) {
        if ($Palette[$offset + 0] -ne $Palette[0] -or
            $Palette[$offset + 1] -ne $Palette[1] -or
            $Palette[$offset + 2] -ne $Palette[2]) {
            return $false
        }
    }
    return $true
}

function Test-RgbaFrameRangeEqual(
    [string]$LeftPath,
    [string]$RightPath,
    [uint64]$FrameIndex,
    [uint32]$Width,
    [uint32]$Height
) {
    $frameBytes = [uint64]$Width * $Height * 4
    $offset = [uint64]$FrameIndex * $frameBytes
    $left = [System.IO.File]::OpenRead($LeftPath)
    $right = [System.IO.File]::OpenRead($RightPath)
    try {
        if ($left.Length -lt $offset + $frameBytes -or
            $right.Length -lt $offset + $frameBytes) {
            return $false
        }
        $left.Position = [int64]$offset
        $right.Position = [int64]$offset
        $leftChunk = [byte[]]::new(65536)
        $rightChunk = [byte[]]::new(65536)
        [uint64]$remaining = $frameBytes
        while ($remaining -gt 0) {
            $requested = [int][Math]::Min($leftChunk.Length, $remaining)
            $leftRead = $left.Read($leftChunk, 0, $requested)
            $rightRead = $right.Read($rightChunk, 0, $requested)
            if ($leftRead -ne $requested -or $rightRead -ne $requested) {
                return $false
            }
            for ($index = 0; $index -lt $requested; $index++) {
                if ($leftChunk[$index] -ne $rightChunk[$index]) {
                    return $false
                }
            }
            $remaining -= [uint64]$requested
        }
        return $true
    } finally {
        $left.Dispose()
        $right.Dispose()
    }
}

function Test-RgbaFrameAvailable(
    [string]$Path,
    [uint32]$Width,
    [uint32]$Height
) {
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        return $false
    }
    $frameBytes = [uint64]$Width * $Height * 4
    return ([System.IO.FileInfo]::new($Path).Length -eq $frameBytes)
}

function Test-RgbaFrameSolidWhite(
    [string]$Path,
    [uint32]$Width,
    [uint32]$Height
) {
    $frameBytes = [uint64]$Width * $Height * 4
    if (-not (Test-RgbaFrameAvailable $Path $Width $Height)) {
        return $false
    }
    $stream = [System.IO.File]::OpenRead($Path)
    try {
        $chunk = [byte[]]::new(65536)
        while ($stream.Position -lt $frameBytes) {
            $requested = [int][Math]::Min(
                $chunk.Length, $frameBytes - $stream.Position)
            $read = $stream.Read($chunk, 0, $requested)
            if ($read -ne $requested) { return $false }
            for ($offset = 0; $offset -lt $read; $offset += 4) {
                if ($chunk[$offset] -ne [byte]::MaxValue -or
                    $chunk[$offset + 1] -ne [byte]::MaxValue -or
                    $chunk[$offset + 2] -ne [byte]::MaxValue) {
                    return $false
                }
            }
        }
        return $true
    } finally {
        $stream.Dispose()
    }
}

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..\..\..")).Path
if ([string]::IsNullOrWhiteSpace($Executable)) {
    $Executable = Join-Path $repoRoot "port\build\Release\bin\Release\VOODKA_REFERENCE.exe"
}
$Executable = (Resolve-Path -LiteralPath $Executable).Path

if ($CameraSourceReplay -and $Scene -notin @("P1", "P2", "P3", "P4", "P5", "P8")) {
    throw "The camera-source lighting profile supports P1, P2, P3, P4, P5, and P8; $Scene has no mesh lighting adapter"
}
if ($LightingGtao -ne "off" -and -not $CameraSourceReplay) {
    throw "GTAO replay requires -CameraSourceReplay"
}
if (-not [string]::IsNullOrWhiteSpace($NonuniformPaletteTransitionModPos) -and
    -not $CameraSourceReplay) {
    throw "Forced nonuniform palette replay requires camera-source replay"
}
if (-not [string]::IsNullOrWhiteSpace($PresentedReadbackModPos) -and
    -not $CameraSourceReplay) {
    throw "Presented-frame readback requires camera-source replay"
}
if (-not [string]::IsNullOrWhiteSpace($PresentedReadbackPresentIndex) -and
    -not $CameraSourceReplay) {
    throw "Presented-index readback requires camera-source replay"
}
if (-not [string]::IsNullOrWhiteSpace($PresentedReadbackPaletteHash) -and
    -not $CameraSourceReplay) {
    throw "Palette-hash readback requires camera-source replay"
}
if (-not [string]::IsNullOrWhiteSpace($PresentedWhitePaletteReadbackModPos) -and
    -not $CameraSourceReplay) {
    throw "White-palette readback requires camera-source replay"
}
if (@(
        -not [string]::IsNullOrWhiteSpace($PresentedReadbackModPos),
        -not [string]::IsNullOrWhiteSpace($PresentedReadbackPresentIndex),
        -not [string]::IsNullOrWhiteSpace($PresentedReadbackPaletteHash),
        -not [string]::IsNullOrWhiteSpace($PresentedWhitePaletteReadbackModPos)
    ).Where({ $_ }).Count -gt 1) {
    throw "Choose only one presented-frame readback selector"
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
$paletteTransitionArguments = @()
$paletteTransitionModPos = $null
if (-not [string]::IsNullOrWhiteSpace($NonuniformPaletteTransitionModPos)) {
    $transitionToken = $NonuniformPaletteTransitionModPos.Trim()
    if ($transitionToken -notmatch '^0x[0-9A-Fa-f]{1,4}$') {
        throw "Palette transition ModPos must use 0x-prefixed 16-bit hexadecimal: $transitionToken"
    }
    $paletteTransitionModPos = [Convert]::ToUInt32($transitionToken.Substring(2), 16)
    if ($paletteTransitionModPos -lt $startModPos -or
        $paletteTransitionModPos -gt $endModPos) {
        throw "Palette transition ModPos is outside the $Scene scene window"
    }
    $paletteTransitionArguments = @(
        ("--diag-nonuniform-palette-modpos=0x{0:X4}" -f $paletteTransitionModPos)
    )
}
$presentedReadbackArguments = @()
$readbackTargetModPos = $null
$readbackTargetPresentIndex = $null
$readbackTargetPaletteHash = $null
if (-not [string]::IsNullOrWhiteSpace($PresentedReadbackModPos)) {
    $readbackToken = $PresentedReadbackModPos.Trim()
    if ($readbackToken -notmatch '^0x[0-9A-Fa-f]{1,4}$') {
        throw "Presented readback ModPos must use 0x-prefixed 16-bit hexadecimal: $readbackToken"
    }
    $readbackTargetModPos = [Convert]::ToUInt32($readbackToken.Substring(2), 16)
    if ($readbackTargetModPos -lt $startModPos -or
        $readbackTargetModPos -gt $endModPos) {
        throw "Presented readback ModPos is outside the $Scene scene window"
    }
    $presentedReadbackArguments = @(
        ("--diag-readback-modpos=0x{0:X4}" -f $readbackTargetModPos)
    )
}
if (-not [string]::IsNullOrWhiteSpace($PresentedReadbackPresentIndex)) {
    $readbackIndexToken = $PresentedReadbackPresentIndex.Trim()
    if ($readbackIndexToken -notmatch '^[0-9]+$') {
        throw "Presented readback index must be an unsigned decimal integer: $readbackIndexToken"
    }
    try {
        $readbackTargetPresentIndex = [uint32]::Parse($readbackIndexToken)
    } catch {
        throw "Presented readback index is outside the 32-bit range: $readbackIndexToken"
    }
    $presentedReadbackArguments = @(
        ("--diag-readback-present-index={0}" -f $readbackTargetPresentIndex)
    )
}
if (-not [string]::IsNullOrWhiteSpace($PresentedReadbackPaletteHash)) {
    $readbackPaletteHashToken = $PresentedReadbackPaletteHash.Trim()
    if ($readbackPaletteHashToken -notmatch '^0x[0-9A-Fa-f]{16}$') {
        throw "Presented readback palette hash must be 16 hexadecimal digits with a 0x prefix: $readbackPaletteHashToken"
    }
    $readbackTargetPaletteHash = [uint64]::Parse(
        $readbackPaletteHashToken.Substring(2),
        [Globalization.NumberStyles]::HexNumber)
    $presentedReadbackArguments = @(
        ("--diag-readback-palette-hash=0x{0:X16}" -f
            $readbackTargetPaletteHash)
    )
}
$whitePaletteReadbackArguments = @()
$whitePaletteReadbackModPos = $null
if (-not [string]::IsNullOrWhiteSpace($PresentedWhitePaletteReadbackModPos)) {
    $whitePaletteReadbackToken = $PresentedWhitePaletteReadbackModPos.Trim()
    if ($whitePaletteReadbackToken -notmatch '^0x[0-9A-Fa-f]{1,4}$') {
        throw "White-palette readback ModPos must use 0x-prefixed 16-bit hexadecimal: $whitePaletteReadbackToken"
    }
    $whitePaletteReadbackModPos = [Convert]::ToUInt32(
        $whitePaletteReadbackToken.Substring(2), 16)
    if ($whitePaletteReadbackModPos -lt $startModPos -or
        $whitePaletteReadbackModPos -gt $endModPos) {
        throw "White-palette readback ModPos is outside the $Scene scene window"
    }
    $whitePaletteReadbackArguments = @(
        ("--diag-readback-white-palette-modpos=0x{0:X4}" -f
            $whitePaletteReadbackModPos)
    )
}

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
    if ($AdditionalArguments -notcontains "--diag") {
        $arguments += @("--diag", $RunDirectory)
    }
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

$captureArguments = @(
    "--timeline", $timelinePath,
    "--timeline-modpos-reads", $modPosReadTracePath
) + $paletteTransitionArguments
$captureArguments += $presentedReadbackArguments
$captureArguments += $whitePaletteReadbackArguments
$captureLog = Invoke-ReferenceCapture $captureDirectory $captureArguments "live-capture"
if ($captureLog -notmatch '\[app\] renderer=exact' -or
    $captureLog -notmatch '\[timeline\] ModPos read trace recorded=([0-9]+) overflow=0 valid=1') {
    throw "Live capture did not select exact mode or complete its ModPos read trace"
}
$capturedModPosReadCount = [uint64]$Matches[1]
if ($capturedModPosReadCount -eq 0) {
    throw "Live capture recorded no ModPos reads"
}

$replayArguments = @(
    "--timeline-replay", $timelinePath,
    "--timeline-replay-fast",
    "--timeline-replay-modpos-reads", $modPosReadTracePath,
    "--timeline", (Join-Path $replayDirectory "timeline.txt")
) + $paletteTransitionArguments
$replayLog = Invoke-ReferenceCapture $replayDirectory $replayArguments "event-replay"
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
$captureRawHash = Get-Sha256Hex -LiteralPath (Join-Path $captureDirectory "frames.raw")
$replayRawHash = Get-Sha256Hex -LiteralPath (Join-Path $replayDirectory "frames.raw")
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
    executable_sha256 = Get-Sha256Hex -LiteralPath $Executable
    forced_nonuniform_palette_transition_modpos = if ($null -ne $paletteTransitionModPos) {
        "0x$($paletteTransitionModPos.ToString('X4'))"
    } else { $null }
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
    $cameraSourceArguments = @(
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
    ) + $paletteTransitionArguments + $presentedReadbackArguments
    if ($LightingGtao -ne "off") {
        $cameraSourceArguments += "--lighting-gtao=$LightingGtao"
        $radiusToken = $LightingGtaoRadiusMeters.ToString(
            "R", [System.Globalization.CultureInfo]::InvariantCulture)
        $cameraSourceArguments += "--lighting-gtao-radius-meters=$radiusToken"
    }
    $cameraSourceArguments += $whitePaletteReadbackArguments
    $cameraSourceLog = Invoke-ReferenceCapture $cameraSourceDirectory `
        $cameraSourceArguments "camera-source-event-replay" "enhanced"

    $presentedReadbackCaptured = $false
    $presentedReadbackSha256 = $null
    if ($null -ne $readbackTargetModPos -or
        $null -ne $readbackTargetPresentIndex -or
        $null -ne $readbackTargetPaletteHash) {
        if ($null -ne $readbackTargetPresentIndex) {
            $readbackArmedPattern = '\[diag\] armed presented-frame readback at index {0}' -f $readbackTargetPresentIndex
            $readbackDescription = "presentation index $readbackTargetPresentIndex"
            $readbackFileName = "frame_gpu_modpos.raw"
        } elseif ($null -ne $readbackTargetPaletteHash) {
            $readbackArmedPattern = '\[diag\] armed presented-frame readback at palette hash {0}' -f
                $readbackTargetPaletteHash.ToString('x16')
            $readbackDescription = "palette hash 0x$($readbackTargetPaletteHash.ToString('x16'))"
            $readbackFileName = "frame_gpu_modpos.raw"
        } else {
            $readbackArmedPattern = '\[diag\] armed presented-frame readback at ModPos 0x{0:X4}' -f $readbackTargetModPos
            $readbackDescription = "ModPos 0x$($readbackTargetModPos.ToString('X4'))"
            $readbackFileName = "frame_gpu_modpos.raw"
        }
        if ($captureLog -notmatch $readbackArmedPattern -or
            $cameraSourceLog -notmatch $readbackArmedPattern) {
            throw "$Scene did not arm both exact and camera-source target readbacks at $readbackDescription"
        }
        $exactDimensions = [regex]::Match(
            $captureLog, 'initPresent\([^,]+,([0-9]+),([0-9]+)\)')
        $cameraDimensions = [regex]::Match(
            $cameraSourceLog, 'initPresent\([^,]+,([0-9]+),([0-9]+)\)')
        if (-not $exactDimensions.Success -or
            -not $cameraDimensions.Success -or
            $exactDimensions.Groups[1].Value -ne
                $cameraDimensions.Groups[1].Value -or
            $exactDimensions.Groups[2].Value -ne
                $cameraDimensions.Groups[2].Value) {
            throw "$Scene exact/camera target readback dimensions are missing or differ"
        }
        $exactTargetReadback = Join-Path $captureDirectory $readbackFileName
        $cameraTargetReadback = Join-Path $cameraSourceDirectory $readbackFileName
        $targetReadbackWidth = [uint32]$exactDimensions.Groups[1].Value
        $targetReadbackHeight = [uint32]$exactDimensions.Groups[2].Value
        if (-not (Test-RgbaFrameAvailable $exactTargetReadback `
                    $targetReadbackWidth $targetReadbackHeight) -or
            -not (Test-RgbaFrameAvailable $cameraTargetReadback `
                    $targetReadbackWidth $targetReadbackHeight)) {
            throw "$Scene exact/camera D3D target readback is missing or malformed at $readbackDescription"
        }
        $presentedReadbackCaptured = $true
        $presentedReadbackSha256 = Get-Sha256Hex -LiteralPath $cameraTargetReadback
    }
    $whitePaletteReadbackCaptured = $false
    $whitePaletteReadbackMatchesExact = $false
    $whitePaletteExactSolidWhite = $false
    $whitePaletteCameraSolidWhite = $false
    $whitePaletteReadbackSha256 = $null
    if ($null -ne $whitePaletteReadbackModPos) {
        $whitePaletteArmedPattern =
            '\[diag\] armed white-palette presented-frame readback at ModPos 0x{0:X4}' -f
            $whitePaletteReadbackModPos
        if ($captureLog -notmatch $whitePaletteArmedPattern -or
            $cameraSourceLog -notmatch $whitePaletteArmedPattern) {
            throw "$Scene did not observe a white DAC palette and arm exact/camera readbacks at ModPos 0x$($whitePaletteReadbackModPos.ToString('X4'))"
        }
        $exactDimensions = [regex]::Match(
            $captureLog, 'initPresent\([^,]+,([0-9]+),([0-9]+)\)')
        $cameraDimensions = [regex]::Match(
            $cameraSourceLog, 'initPresent\([^,]+,([0-9]+),([0-9]+)\)')
        if (-not $exactDimensions.Success -or
            -not $cameraDimensions.Success -or
            $exactDimensions.Groups[1].Value -ne
                $cameraDimensions.Groups[1].Value -or
            $exactDimensions.Groups[2].Value -ne
                $cameraDimensions.Groups[2].Value) {
            throw "$Scene exact/camera white-palette readback dimensions are missing or differ"
        }
        $targetReadbackWidth = [uint32]$exactDimensions.Groups[1].Value
        $targetReadbackHeight = [uint32]$exactDimensions.Groups[2].Value
        $exactWhiteReadback = Join-Path $captureDirectory `
            "frame_gpu_modpos.raw"
        $cameraWhiteReadback = Join-Path $cameraSourceDirectory `
            "frame_gpu_modpos.raw"
        if (-not (Test-RgbaFrameAvailable $exactWhiteReadback `
                    $targetReadbackWidth $targetReadbackHeight) -or
            -not (Test-RgbaFrameAvailable $cameraWhiteReadback `
                    $targetReadbackWidth $targetReadbackHeight)) {
            throw "$Scene exact/camera D3D white-palette target readback is missing or malformed"
        }
        $whitePaletteReadbackCaptured = $true
        $whitePaletteReadbackMatchesExact = Test-RgbaFrameRangeEqual `
            $exactWhiteReadback $cameraWhiteReadback 0 `
            $targetReadbackWidth $targetReadbackHeight
        $whitePaletteExactSolidWhite = Test-RgbaFrameSolidWhite `
            $exactWhiteReadback $targetReadbackWidth $targetReadbackHeight
        $whitePaletteCameraSolidWhite = Test-RgbaFrameSolidWhite `
            $cameraWhiteReadback $targetReadbackWidth $targetReadbackHeight
        $whitePaletteReadbackSha256 = Get-Sha256Hex `
            -LiteralPath $cameraWhiteReadback
        if (-not $whitePaletteReadbackMatchesExact -or
            -not $whitePaletteExactSolidWhite -or
            -not $whitePaletteCameraSolidWhite) {
            throw "$Scene D3D target output did not preserve the all-white DAC frame (exact-white=$whitePaletteExactSolidWhite camera-white=$whitePaletteCameraSolidWhite exact-match=$whitePaletteReadbackMatchesExact)"
        }
    }

    if ($cameraSourceLog -notmatch '\[app\] renderer=enhanced' -or
        $cameraSourceLog -notmatch '\[lighting\] profile=camera-source-preview scenes=P1,P2,P3,P4,P5,P8 light=camera-point') {
        throw "$Scene aligned replay did not select the enhanced camera-source profile"
    }
    if ($LightingGtao -ne "off") {
        $expectedGtaoRadiusLog = $LightingGtaoRadiusMeters.ToString(
            "F3", [System.Globalization.CultureInfo]::InvariantCulture)
        $expectedGtaoLogPattern = "\[lighting\] gtao={0} samples=\d+ radius_m={1} " -f `
            [Regex]::Escape($LightingGtao),
            [Regex]::Escape($expectedGtaoRadiusLog)
        if ($cameraSourceLog -notmatch $expectedGtaoLogPattern) {
            throw "$Scene aligned replay did not select GTAO quality $LightingGtao at $expectedGtaoRadiusLog m"
        }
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

    $exactFramesPath = Join-Path $captureDirectory "frames.raw"
    $cameraFramesPath = Join-Path $cameraSourceDirectory "frames.raw"
    $expectedIndexedRawBytes =
        $indexedFrameRecordByteLength * [uint64]$captureRows.Count
    foreach ($rawPath in @($exactFramesPath, $cameraFramesPath)) {
        if (-not (Test-Path -LiteralPath $rawPath -PathType Leaf) -or
            [uint64](Get-Item -LiteralPath $rawPath).Length -ne
                $expectedIndexedRawBytes) {
            throw "$Scene indexed capture has an unexpected size: $rawPath"
        }
    }
    $paletteByteMismatches = 0
    $uniformPalettePairs = 0
    $uniformPaletteResolvedRgbMatches = 0
    $exactIndexedStream = [System.IO.File]::OpenRead($exactFramesPath)
    $cameraIndexedStream = [System.IO.File]::OpenRead($cameraFramesPath)
    try {
        for ($index = 0; $index -lt $captureRows.Count; $index++) {
            $exactPalette = ReadIndexedFramePalette $exactIndexedStream $index
            $cameraPalette = ReadIndexedFramePalette $cameraIndexedStream $index
            $palettesMatch = [Convert]::ToBase64String($exactPalette) -ceq
                             [Convert]::ToBase64String($cameraPalette)
            if (-not $palettesMatch) { $paletteByteMismatches++ }
            if ((TestUniformDacPalette $exactPalette) -and
                (TestUniformDacPalette $cameraPalette)) {
                $uniformPalettePairs++
                if ($palettesMatch) {
                    # Every byte index resolves to the same captured RGB value
                    # for a uniform DAC palette, regardless of index surface.
                    $uniformPaletteResolvedRgbMatches++
                }
            }
        }
    } finally {
        $exactIndexedStream.Dispose()
        $cameraIndexedStream.Dispose()
    }
    if ($paletteByteMismatches -ne 0) {
        throw "$Scene exact/camera-source DAC palettes differ on $paletteByteMismatches presentations"
    }

    $paletteTransitionPresentationIndex = -1
    $paletteTransitionIndexHashMatched = $false
    $paletteTransitionPresentedFrameMatched = $null
    $paletteTransitionPresentedFrameCaptured = $false
    $paletteTransitionRendererRoute = $null
    if ($null -ne $paletteTransitionModPos) {
        $transitionLogPattern = '\[diag\] applied nonuniform DAC palette transition at ModPos 0x{0:X4}' -f $paletteTransitionModPos
        $routeMatch = [regex]::Match(
            $cameraSourceLog,
            '\[diag\] palette-transition renderer route=([0-9]+)')
        if ($cameraSourceLog -notmatch $transitionLogPattern -or
            -not $routeMatch.Success) {
            throw "$Scene camera-source replay did not apply the requested nonuniform transition"
        }
        $paletteTransitionRendererRoute = [uint32]$routeMatch.Groups[1].Value
        for ($index = 0; $index -lt $captureRows.Count; $index++) {
            if ([uint32]$captureRows[$index].modpos -eq $paletteTransitionModPos) {
                $paletteTransitionPresentationIndex = $index
                break
            }
        }
        if ($paletteTransitionPresentationIndex -lt 0) {
            throw "$Scene exact capture did not present at the requested palette transition ModPos"
        }
        $exactTransitionRow = $captureRows[$paletteTransitionPresentationIndex]
        $cameraTransitionRow = $cameraRows[$paletteTransitionPresentationIndex]
        $paletteTransitionIndexHashMatched =
            $exactTransitionRow.index_hash_fnv1a64 -ceq
            $cameraTransitionRow.index_hash_fnv1a64
        if ($exactTransitionRow.palette_hash_fnv1a64 -cne
            $cameraTransitionRow.palette_hash_fnv1a64) {
            throw "$Scene exact/camera palette mismatch at ModPos 0x$($paletteTransitionModPos.ToString('X4'))"
        }
        if ($paletteTransitionRendererRoute -eq 2) {
            if (-not $paletteTransitionIndexHashMatched) {
                throw "$Scene exact fallback index mismatch at ModPos 0x$($paletteTransitionModPos.ToString('X4')): exact=$($exactTransitionRow.index_hash_fnv1a64) camera=$($cameraTransitionRow.index_hash_fnv1a64)"
            }
            if ($null -ne $readbackTargetModPos -and
                $readbackTargetModPos -eq $paletteTransitionModPos) {
                if (-not $presentedReadbackCaptured) {
                    throw "$Scene forced palette-transition D3D readback is missing at ModPos 0x$($paletteTransitionModPos.ToString('X4'))"
                }
                $paletteTransitionPresentedFrameCaptured = $true
                $paletteTransitionPresentedFrameMatched =
                    Test-RgbaFrameRangeEqual $exactTargetReadback `
                        $cameraTargetReadback 0 $targetReadbackWidth `
                        $targetReadbackHeight
                if (-not $paletteTransitionPresentedFrameMatched) {
                    throw "$Scene exact/camera forced-transition D3D frame differs at ModPos 0x$($paletteTransitionModPos.ToString('X4'))"
                }
            }
        } elseif ($paletteTransitionRendererRoute -in @(1, 3)) {
            $exactDimensions = [regex]::Match(
                $captureLog, 'initPresent\([^,]+,([0-9]+),([0-9]+)\)')
            $cameraDimensions = [regex]::Match(
                $cameraSourceLog, 'initPresent\([^,]+,([0-9]+),([0-9]+)\)')
            if (-not $exactDimensions.Success -or
                -not $cameraDimensions.Success -or
                $exactDimensions.Groups[1].Value -ne
                    $cameraDimensions.Groups[1].Value -or
                $exactDimensions.Groups[2].Value -ne
                    $cameraDimensions.Groups[2].Value) {
                throw "$Scene exact/camera D3D readback dimensions are missing or differ"
            }
            $exactReadback = Join-Path $captureDirectory `
                "frame_gpu_modpos.raw"
            $cameraReadback = Join-Path $cameraSourceDirectory `
                "frame_gpu_modpos.raw"
            $readbackWidth = [uint32]$exactDimensions.Groups[1].Value
            $readbackHeight = [uint32]$exactDimensions.Groups[2].Value
            $exactReadbackCaptured = Test-RgbaFrameAvailable `
                $exactReadback $readbackWidth $readbackHeight
            $cameraReadbackCaptured = Test-RgbaFrameAvailable `
                $cameraReadback $readbackWidth $readbackHeight
            if (-not $exactReadbackCaptured -or -not $cameraReadbackCaptured) {
                throw "$Scene transition D3D readback is missing or malformed at ModPos 0x$($paletteTransitionModPos.ToString('X4'))"
            }
            $paletteTransitionPresentedFrameCaptured = $true
            if ($paletteTransitionRendererRoute -eq 3) {
                $paletteTransitionPresentedFrameMatched =
                    Test-RgbaFrameRangeEqual $exactReadback $cameraReadback `
                        0 $readbackWidth $readbackHeight
                if (-not $paletteTransitionPresentedFrameMatched) {
                    throw "$Scene exact/camera fallback D3D frame differs at ModPos 0x$($paletteTransitionModPos.ToString('X4'))"
                }
            }
        } else {
            throw "$Scene palette transition selected unsupported renderer route $paletteTransitionRendererRoute"
        }
    }

    $alignedPresentations = 0
    $presentationSequenceMismatches = 0
    $paletteHashMismatches = 0
    $firstPresentationMismatch = $null
    $cameraRendererFrame = [uint64]0
    $cameraLitFrames = 0
    $cameraFallbackFrames = 0
    $cameraDepthTestedFrames = 0
    $cameraDepthMissingFrames = 0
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
        if ($exactRow.palette_hash_fnv1a64 -ne
            $cameraRow.palette_hash_fnv1a64) {
            $paletteHashMismatches++
        }

        $rendererFrame = [uint64]$cameraRow.renderer_frame
        if ($rendererFrame -gt $cameraRendererFrame) {
            $cameraRendererFrame = $rendererFrame
            $cameraRenderedRows.Add($cameraRow)
            if ([uint64]$cameraRow.shaded_samples -gt 0) { $cameraLitFrames++ }
            if ([uint64]$cameraRow.fallback -ne 0) { $cameraFallbackFrames++ }
            if ([uint32]$cameraRow.depth_status -eq $activeDepthStatus -and
                [uint64]$cameraRow.depth_prepared_primitives -gt 0 -and
                [uint64]$cameraRow.depth_effective_primitives -gt 0) {
                $cameraDepthTestedFrames++
            } else {
                $cameraDepthMissingFrames++
            }
        }
    }
    if ($alignedPresentations -ne $captureRows.Count) {
        throw "$Scene exact/camera-source presentations are not fully VBL+ModPos aligned; $alignedPresentations of $($captureRows.Count) rows matched. Captures were retained for diagnosis."
    }
    if ($paletteHashMismatches -ne 0) {
        throw "$Scene exact/camera-source palette hashes differ on $paletteHashMismatches aligned presentations"
    }
    if ($cameraLitFrames -eq 0 -or $cameraFallbackFrames -ne 0) {
        throw "$Scene camera-source replay did not produce lit renderer frames without fallback"
    }
    if ($cameraDepthMissingFrames -ne 0 -or
        $cameraDepthTestedFrames -ne $cameraRenderedRows.Count) {
        throw "$Scene camera-source renderer frames did not all use active per-pixel depth testing ($cameraDepthTestedFrames active, $cameraDepthMissingFrames missing)"
    }
    if ($cameraRenderedRows.Count -lt 4) {
        throw "$Scene camera-source replay produced fewer than four enhanced frames for matched visual review"
    }

    $rgbaPath = Join-Path $cameraSourceDirectory "frame_cpu_rgba.raw"
    $expectedRgbaBytes = [uint64](
        4 * $logicalFrameWidth * $logicalFrameHeight * 4)
    if (-not (Test-Path -LiteralPath $rgbaPath -PathType Leaf) -or
        (Get-Item -LiteralPath $rgbaPath).Length -ne $expectedRgbaBytes) {
        throw "$Scene camera-source replay did not capture four complete CPU RGBA tail frames"
    }

    $pairedImageDirectory = Join-Path $cameraSourceDirectory "paired-images"
    $exactImageDirectory = Join-Path $pairedImageDirectory "exact"
    $cameraRgbaStagingDirectory = Join-Path $pairedImageDirectory "camera-source-rgba-staging"
    $cameraRgbaDiagnosticDirectory = Join-Path $pairedImageDirectory "camera-source-rgba-diagnostic"
    $cameraPresentedImageDirectory = Join-Path $pairedImageDirectory "camera-source-presented"
    New-Item -ItemType Directory -Path $exactImageDirectory | Out-Null
    New-Item -ItemType Directory -Path $cameraRgbaStagingDirectory | Out-Null
    New-Item -ItemType Directory -Path $cameraRgbaDiagnosticDirectory | Out-Null
    New-Item -ItemType Directory -Path $cameraPresentedImageDirectory | Out-Null

    $tailRows = @($cameraRenderedRows | Select-Object -Last 4)
    $frames2img = Join-Path (Split-Path -Parent $Executable) "frames2img.exe"
    if (-not (Test-Path -LiteralPath $frames2img -PathType Leaf)) {
        throw "frames2img is missing next to VOODKA_REFERENCE.exe: $frames2img"
    }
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
        $cameraPresentedImageName = "camera_{0:D5}_modpos_{1:X4}.png" -f $presentIndex, ([uint32]$row.modpos)
        $cameraRgbaDiagnosticImageName = "rgba_{0:D5}_modpos_{1:X4}.png" -f $presentIndex, ([uint32]$row.modpos)
        & $frames2img $cameraFramesPath $cameraPresentedImageDirectory ([string]$presentIndex) "1"
        if ($LASTEXITCODE -ne 0) {
            throw "$Scene presented camera-source frame conversion failed for presentation $presentIndex"
        }
        $generatedCameraImage = Join-Path $cameraPresentedImageDirectory $exactImageName
        Move-Item -LiteralPath $generatedCameraImage `
            -Destination (Join-Path $cameraPresentedImageDirectory $cameraPresentedImageName)
        $imagePairs.Add([pscustomobject]@{
            tail_index = $index
            present_index = $presentIndex
            vbl_frame = [uint64]$row.vbl_frame
            modpos = "0x{0:X4}" -f ([uint32]$row.modpos)
            renderer_frame = [uint64]$row.renderer_frame
            exact_image = "exact/$exactImageName"
            camera_source_image = "camera-source-presented/$cameraPresentedImageName"
            camera_source_rgba_diagnostic_image = "camera-source-rgba-diagnostic/$cameraRgbaDiagnosticImageName"
        })
    }
    & python $rgbaConverter $rgbaPath $cameraRgbaStagingDirectory `
        $logicalFrameWidth $logicalFrameHeight
    if ($LASTEXITCODE -ne 0) {
        throw "$Scene enhanced CPU RGBA image conversion failed"
    }
    $stagedImages = @(Get-ChildItem -LiteralPath $cameraRgbaStagingDirectory -Filter "frame_*.png" | Sort-Object Name)
    if ($stagedImages.Count -ne $tailRows.Count) {
        throw "$Scene camera-source image count does not match the captured renderer-frame tail"
    }
    for ($index = 0; $index -lt $stagedImages.Count; $index++) {
        $destinationName = $imagePairs[$index].camera_source_rgba_diagnostic_image.Split("/")[-1]
        Move-Item -LiteralPath $stagedImages[$index].FullName `
            -Destination (Join-Path $cameraRgbaDiagnosticDirectory $destinationName)
    }
    $imagePairs | Export-Csv -LiteralPath (Join-Path $pairedImageDirectory "aligned-tail-frames.csv") `
        -NoTypeInformation -Encoding utf8

    $cameraSummary = [ordered]@{
        scene = $Scene
        comparison = "exact-live-capture versus camera-source replay from identical timeline and per-read ModPos trace"
        renderer = "enhanced"
        lighting_profile = "camera-source-preview"
        lighting_gtao = $LightingGtao
        lighting_gtao_radius_m = $LightingGtaoRadiusMeters
        worker_count = $Workers
        exact_presentations = $captureRows.Count
        camera_source_presentations = $cameraRows.Count
        vbl_modpos_aligned_presentations = $alignedPresentations
        presentation_sequence_mismatches = $presentationSequenceMismatches
        palette_hash_mismatches = $paletteHashMismatches
        palette_byte_mismatches = $paletteByteMismatches
        uniform_palette_presentation_pairs = $uniformPalettePairs
        uniform_palette_resolved_rgb_matches = $uniformPaletteResolvedRgbMatches
        first_presentation_mismatch = $firstPresentationMismatch
        modpos_read_events = $capturedModPosReadCount
        replayed_modpos_read_events = $cameraReadCount
        replay_overruns = $cameraReplayOverruns
        lit_renderer_frames = $cameraLitFrames
        renderer_fallback_frames = $cameraFallbackFrames
        forced_nonuniform_palette_transition_modpos = if ($null -ne $paletteTransitionModPos) {
            "0x$($paletteTransitionModPos.ToString('X4'))"
        } else { $null }
        forced_nonuniform_palette_transition_present_index = if ($paletteTransitionPresentationIndex -ge 0) {
            $paletteTransitionPresentationIndex
        } else { $null }
        forced_nonuniform_palette_transition_index_hash_match = $paletteTransitionIndexHashMatched
        forced_nonuniform_palette_transition_presented_frame_captured = $paletteTransitionPresentedFrameCaptured
        forced_nonuniform_palette_transition_presented_frame_match = $paletteTransitionPresentedFrameMatched
        forced_nonuniform_palette_transition_renderer_route = $paletteTransitionRendererRoute
        presented_frame_readback_modpos = if ($null -ne $readbackTargetModPos) {
            "0x$($readbackTargetModPos.ToString('X4'))"
        } else { $null }
        presented_frame_readback_present_index = $readbackTargetPresentIndex
        presented_frame_readback_palette_hash = if ($null -ne $readbackTargetPaletteHash) {
            "0x$($readbackTargetPaletteHash.ToString('x16'))"
        } else { $null }
        presented_frame_readback_captured = $presentedReadbackCaptured
        presented_frame_readback_sha256 = $presentedReadbackSha256
        white_palette_readback_modpos = if ($null -ne $whitePaletteReadbackModPos) {
            "0x$($whitePaletteReadbackModPos.ToString('X4'))"
        } else { $null }
        white_palette_readback_captured = $whitePaletteReadbackCaptured
        white_palette_exact_solid_white = $whitePaletteExactSolidWhite
        white_palette_camera_solid_white = $whitePaletteCameraSolidWhite
        white_palette_readback_matches_exact = $whitePaletteReadbackMatchesExact
        white_palette_readback_sha256 = $whitePaletteReadbackSha256
        depth_tested_renderer_frames = $cameraDepthTestedFrames
        renderer_frames_without_active_depth = $cameraDepthMissingFrames
        aligned_tail_images = $imagePairs.Count
        tail_presentation_images = "indexed camera-source frame resolved with its captured DAC palette"
        rgba_diagnostic_images = "pre-presentation enhanced CPU RGBA samples; not final presented output"
        exact_capture_sha256 = $captureRawHash
        exact_timeline_sha256 = Get-Sha256Hex -LiteralPath $timelinePath
        modpos_read_trace_sha256 = Get-Sha256Hex -LiteralPath $modPosReadTracePath
        camera_source_capture_sha256 = Get-Sha256Hex -LiteralPath (Join-Path $cameraSourceDirectory "frames.raw")
    }
    $cameraSummaryPath = Join-Path $cameraSourceDirectory "aligned-capture-summary.json"
    $cameraSummary | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath $cameraSummaryPath -Encoding ascii
    $cameraSummary.GetEnumerator() | Format-Table Name, Value -AutoSize
    Write-Host "Aligned camera-source summary: $cameraSummaryPath"
}
