[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [ValidateSet("P1", "P2", "P3", "P4", "P5", "P6", "P7", "P8")]
    [string]$Scene,
    [string]$Executable,
    [Parameter(Mandatory = $true)]
    [string]$OutputDirectory,
    [ValidateRange(60, 600)]
    [int]$TimeoutSeconds = 240
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$validationModule = Join-Path $PSScriptRoot "p2_lighting_profile_validation.psm1"
Import-Module -Name $validationModule -Force

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..\..\..")).Path
if ([string]::IsNullOrWhiteSpace($Executable)) {
    $Executable = Join-Path $repoRoot "port\build\Release\bin\Release\VOODKA_REFERENCE.exe"
}
$Executable = (Resolve-Path -LiteralPath $Executable).Path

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

function Invoke-ExactCapture(
    [string]$RunDirectory,
    [string[]]$AdditionalArguments,
    [string]$RunName
) {
    $arguments = @(
        "--scene", $sceneSlug,
        ("--record-from-modpos=0x{0:X4}" -f $startModPos),
        ("--record-through-modpos=0x{0:X4}" -f $endModPos),
        "--record-exit-through-modpos",
        ("--auto-close-ms={0}" -f ($TimeoutSeconds * 1000)),
        "--renderer=exact",
        "--record", $RunDirectory
    ) + $AdditionalArguments
    $argumentLine = ($arguments | ForEach-Object {
        ConvertTo-WindowsArgumentLine ([string]$_)
    }) -join " "
    Write-Host ("Running {0} exact playback for {1}" -f $RunName, $Scene)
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

$captureLog = Invoke-ExactCapture $captureDirectory @(
    "--timeline", $timelinePath,
    "--timeline-modpos-reads", $modPosReadTracePath
) "live-capture"
if ($captureLog -notmatch '\[app\] renderer=exact' -or
    $captureLog -notmatch '\[timeline\] ModPos read trace recorded=([0-9]+) overflow=0 valid=1') {
    throw "Live capture did not select exact mode or complete its ModPos read trace"
}
$capturedModPosReadCount = [uint64]$Matches[1]
if ($capturedModPosReadCount -eq 0) {
    throw "Live capture recorded no ModPos reads"
}

$replayLog = Invoke-ExactCapture $replayDirectory @(
    "--timeline-replay", $timelinePath,
    "--timeline-replay-fast",
    "--timeline-replay-modpos-reads", $modPosReadTracePath,
    "--timeline", (Join-Path $replayDirectory "timeline.txt")
) "event-replay"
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
$captureRawHash = (Get-FileHash -LiteralPath (Join-Path $captureDirectory "frames.raw") -Algorithm SHA256).Hash.ToLowerInvariant()
$replayRawHash = (Get-FileHash -LiteralPath (Join-Path $replayDirectory "frames.raw") -Algorithm SHA256).Hash.ToLowerInvariant()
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
    executable_sha256 = (Get-FileHash -LiteralPath $Executable -Algorithm SHA256).Hash.ToLowerInvariant()
}
$summaryPath = Join-Path $OutputDirectory "replay-summary.json"
$summary | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath $summaryPath -Encoding utf8
$summary.GetEnumerator() | Format-Table Name, Value -AutoSize
Write-Host "Replay summary: $summaryPath"
if ($mismatchCount -ne 0 -or $captureRawHash -ne $replayRawHash) {
    throw "$Scene exact event replay changed $mismatchCount rendered frame/palette hashes"
}
