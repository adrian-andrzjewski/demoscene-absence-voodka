[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$Executable,
    [Parameter(Mandatory = $true)]
    [string]$OutputDirectory,
    [Parameter(Mandatory = $true)]
    [string]$TraceDirectory,
    [ValidateRange(1, 8)]
    [int]$Workers = 2,
    [ValidateSet("exact", "enhanced")]
    [string]$Renderer = "enhanced",
    [ValidateRange(60, 600)]
    [int]$TimeoutSeconds = 240,
    [ValidateRange(0, 65535)]
    [uint32]$PresentedReadbackModPos = 0x0D10
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"
Import-Module -Name (Join-Path $PSScriptRoot "p2_lighting_profile_validation.psm1") -Force

$Executable = (Resolve-Path -LiteralPath $Executable).Path
$TraceDirectory = (Resolve-Path -LiteralPath $TraceDirectory).Path
foreach ($requiredName in @("timeline.txt", "modpos-reads.txt", "frames.csv", "frames.raw")) {
    $requiredPath = Join-Path $TraceDirectory $requiredName
    if (-not (Test-Path -LiteralPath $requiredPath -PathType Leaf)) {
        throw "Frozen P3 trace is missing ${requiredName}: $requiredPath"
    }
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

$arguments = @(
    "--scene", "tunel-wygibasy",
    "--record-from-modpos=0x0B40",
    "--record-through-modpos=0x0D40",
    "--record-exit-through-modpos",
    "--auto-close-ms=$($TimeoutSeconds * 1000)",
    "--renderer=$Renderer",
    "--timeline-replay", (Join-Path $TraceDirectory "timeline.txt"),
    "--timeline-replay-fast",
    "--timeline-replay-modpos-reads", (Join-Path $TraceDirectory "modpos-reads.txt"),
    "--timeline", (Join-Path $OutputDirectory "timeline.txt")
)
if ($Renderer -eq "enhanced") {
    $arguments += @(
        "--enhanced-scale=1",
        "--enhanced-depth=on",
        "--enhanced-filter=bilinear",
        "--enhanced-color-space=linear",
        "--enhanced-output=rgba",
        "--enhanced-quality=fixed",
        "--enhanced-workers=$Workers",
        "--lighting-profile=camera-source-preview"
    )
}
$arguments += @(
    ("--diag-readback-modpos=0x{0:X4}" -f $PresentedReadbackModPos),
    "--diag", $OutputDirectory,
    "--record", $OutputDirectory
)
$argumentLine = ($arguments | ForEach-Object {
        ConvertTo-WindowsArgumentLine ([string]$_)
    }) -join " "
$process = Start-Process -FilePath $Executable -ArgumentList $argumentLine `
    -WorkingDirectory (Split-Path -Parent $Executable) -PassThru
if (-not $process.WaitForExit($TimeoutSeconds * 1000)) {
    Stop-Process -Id $process.Id -Force -ErrorAction SilentlyContinue
    throw "Profile replay exceeded $TimeoutSeconds seconds"
}
$process.Refresh()
if ($process.ExitCode -ne 0) { throw "Profile replay exited $($process.ExitCode)" }

$logPath = Join-Path (Split-Path -Parent $Executable) "voodka.log"
$log = Get-Content -LiteralPath $logPath -Raw
if ($log -notmatch (('\[app\] renderer={0}' -f [regex]::Escape($Renderer))) -or
    ($Renderer -eq "enhanced" -and
        $log -notmatch '\[lighting\] profile=camera-source-preview')) {
    throw "Profile replay did not select renderer mode $Renderer"
}
if ($log -notmatch '\[timeline\] ModPos read replay consumed=([0-9]+) expected=([0-9]+) overruns=0 valid=1') {
    throw "Profile replay did not consume the captured ModPos trace"
}
$consumed = [uint64]$Matches[1]
$expected = [uint64]$Matches[2]
if ($consumed -eq 0 -or $consumed -ne $expected) {
    throw "Profile replay read count mismatch: $consumed/$expected"
}

$exactRows = @(Import-Csv -LiteralPath (Join-Path $TraceDirectory "frames.csv"))
$profileRows = @(Import-Csv -LiteralPath (Join-Path $OutputDirectory "frames.csv"))
if ($exactRows.Count -eq 0 -or $exactRows.Count -ne $profileRows.Count) {
    throw "Exact/profile presentation count differs: $($exactRows.Count)/$($profileRows.Count)"
}
$mismatches = 0
$fallbackFrames = 0
for ($index = 0; $index -lt $exactRows.Count; $index++) {
    foreach ($column in @("modpos", "index_hash_fnv1a64", "palette_hash_fnv1a64")) {
        if ($exactRows[$index].$column -ne $profileRows[$index].$column) {
            $mismatches++
            break
        }
    }
    if ($profileRows[$index].fallback -ne "0") { $fallbackFrames++ }
}
if ($mismatches -ne 0) { throw "Exact/profile presentation metadata mismatches: $mismatches" }
if ($fallbackFrames -ne 0) { throw "Profile replay used $fallbackFrames fallback frames" }

$exactRawHash = (Get-FileHash -LiteralPath (Join-Path $TraceDirectory "frames.raw") -Algorithm SHA256).Hash.ToLowerInvariant()
$profileRawHash = (Get-FileHash -LiteralPath (Join-Path $OutputDirectory "frames.raw") -Algorithm SHA256).Hash.ToLowerInvariant()
if ($exactRawHash -ne $profileRawHash) {
    throw "Profile replay indexed frame/palette stream differs from the frozen exact capture"
}

$readbackPath = Join-Path $OutputDirectory "frame_gpu_modpos.raw"
if ($log -notmatch 'initPresent\([^,]+,([0-9]+),([0-9]+)') {
    throw "Profile replay did not report D3D presentation dimensions"
}
$width = [uint64]$Matches[1]
$height = [uint64]$Matches[2]
if (-not (Test-Path -LiteralPath $readbackPath -PathType Leaf) -or
    (Get-Item -LiteralPath $readbackPath).Length -ne $width * $height * 4) {
    throw "Presented D3D readback is missing or has an invalid RGBA size"
}

$summary = [ordered]@{
    executable_sha256 = (Get-FileHash -LiteralPath $Executable -Algorithm SHA256).Hash.ToLowerInvariant()
    renderer = $Renderer
    trace_read_count = $expected
    presentations = $profileRows.Count
    presentation_metadata_mismatches = $mismatches
    indexed_stream_sha256 = $profileRawHash
    fallback_frames = $fallbackFrames
    presented_readback_modpos = ("0x{0:X4}" -f $PresentedReadbackModPos)
    presented_readback_sha256 = (Get-FileHash -LiteralPath $readbackPath -Algorithm SHA256).Hash.ToLowerInvariant()
    readback_width = $width
    readback_height = $height
}
$summary | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $OutputDirectory "profile-replay-summary.json") -Encoding utf8
$summary.GetEnumerator() | Format-Table Name, Value -AutoSize
