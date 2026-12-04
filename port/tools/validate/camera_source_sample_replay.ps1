[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [ValidateSet("P1", "P2", "P3", "P4", "P5", "P8")]
    [string]$Scene,
    [Parameter(Mandatory = $true)]
    [string]$ExactCaptureDirectory,
    [Parameter(Mandatory = $true)]
    [string]$ThroughModPos,
    [Parameter(Mandatory = $true)]
    [string]$OutputDirectory,
    [string]$Executable,
    [ValidateSet("camera", "projected")]
    [string]$EnhancedInputMode = "camera",
    [ValidateSet("automatic", "floating", "legacy")]
    [string]$EnhancedTransformMode = "automatic",
    [ValidateSet("on", "off")]
    [string]$EnhancedDepthMode = "on",
    [ValidateSet("nearest", "bilinear")]
    [string]$EnhancedFilterMode = "bilinear",
    [ValidateSet("disabled", "camera-source-preview", "camera-source-legacy-p1-preview", "camera-source-legacy-look-preview")]
    [string]$LightingProfile = "camera-source-preview",
    [ValidateSet("off", "low", "high")]
    [string]$LightingGtao = "off",
    [ValidateRange(0.01, 100.0)]
    [float]$LightingGtaoRadiusMeters = 0.25,
    [ValidateSet("paired", "scalar")]
    [string]$LightingPairMode = "paired",
    [switch]$ValidateCrossExecutableExactControl,
    [ValidateRange(1, 8)]
    [int]$Workers = 4,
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
$ExactCaptureDirectory = (Resolve-Path -LiteralPath $ExactCaptureDirectory).Path

if ($LightingProfile -in @("camera-source-preview", "camera-source-legacy-p1-preview", "camera-source-legacy-look-preview") -and
    $EnhancedInputMode -ne "camera") {
    throw "camera-source-preview requires camera-space scene input"
}
if ($LightingGtao -ne "off" -and $LightingProfile -eq "disabled") {
    throw "GTAO requires an enabled lighting profile"
}
if ($LightingGtao -ne "off" -and $Scene -eq "P1" -and
    $LightingProfile -eq "camera-source-legacy-p1-preview") {
    throw "P1's legacy-palette profile does not run GTAO"
}
if ($LightingGtao -ne "off" -and
    (($Scene -eq "P1" -or $Scene -eq "P5" -or $Scene -eq "P8") -and
     $LightingProfile -eq "camera-source-legacy-look-preview")) {
    throw "$Scene's legacy-look profile does not run GTAO"
}

$sceneId = [int]$Scene.Substring(1)
$catalogPath = Join-Path $repoRoot "port\demo\voodka\timeline\scene_catalog.def"
$catalogPattern = '^VK_SCENE\([^,]+,\s*{0},\s*"([^"]+)",' -f $sceneId
$catalogLine = Get-Content -LiteralPath $catalogPath | Where-Object {
    $_ -match $catalogPattern
} | Select-Object -First 1
if (-not $catalogLine) { throw "Scene $Scene does not match the scene catalog" }
$slugMatch = [regex]::Match($catalogLine, '^VK_SCENE\([^,]+,\s*\d+,\s*"([^"]+)",')
$boundsMatch = [regex]::Match(
    $catalogLine,
    '^VK_SCENE\([^,]+,\s*\d+,\s*"[^"]+",\s*"[^"]+",\s*(0x[0-9A-Fa-f]+),\s*(0x[0-9A-Fa-f]+),')
if (-not $slugMatch.Success -or -not $boundsMatch.Success) {
    throw "Could not parse $Scene scene slug and ModPos bounds"
}
$sceneSlug = $slugMatch.Groups[1].Value
$sceneStartModPos = [Convert]::ToUInt32($boundsMatch.Groups[1].Value.Substring(2), 16)
$sceneEndModPos = [Convert]::ToUInt32($boundsMatch.Groups[2].Value.Substring(2), 16)
$sampleModPos = if ($ThroughModPos -match '^0[xX]([0-9A-Fa-f]+)$') {
    [Convert]::ToUInt32($Matches[1], 16)
} else {
    [uint32]$ThroughModPos
}
if ($sampleModPos -le $sceneStartModPos -or $sampleModPos -ge $sceneEndModPos) {
    throw ("Sample ModPos 0x{0:X4} must be inside the active scene range " +
           "0x{1:X4}..0x{2:X4} for {3}") -f `
        $sampleModPos, $sceneStartModPos, $sceneEndModPos, $Scene
}

$capturePaths = @{
    Frames = Join-Path $ExactCaptureDirectory "frames.raw"
    Metadata = Join-Path $ExactCaptureDirectory "frames.csv"
    Timeline = Join-Path $ExactCaptureDirectory "timeline.txt"
    ModPosReads = Join-Path $ExactCaptureDirectory "modpos-reads.txt"
    Log = Join-Path $ExactCaptureDirectory "voodka.log"
}
foreach ($path in $capturePaths.Values) {
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
        throw "The exact capture is missing required input: $path"
    }
}

$exactSummaryPath = Join-Path (Split-Path -Parent $ExactCaptureDirectory) "replay-summary.json"
if (-not (Test-Path -LiteralPath $exactSummaryPath -PathType Leaf)) {
    throw "The exact capture has no successful event-replay summary: $exactSummaryPath"
}
$exactSummary = Get-Content -LiteralPath $exactSummaryPath -Raw | ConvertFrom-Json
$executableHash = Get-Sha256Hex -LiteralPath $Executable
$exactFramesHash = Get-Sha256Hex -LiteralPath $capturePaths.Frames
if (-not $exactSummary.raw_capture_replay_match -or
    $exactSummary.capture_raw_sha256 -ne $exactFramesHash) {
    throw "The exact input capture does not match its successful replay summary"
}
$exactCaptureExecutableHash = [string]$exactSummary.executable_sha256
$crossExecutableExactControlValidated = $false
if ($exactCaptureExecutableHash -ne $executableHash -and
    -not $ValidateCrossExecutableExactControl) {
    throw "The exact input capture came from a different executable; opt in to cross-executable exact-control validation to compare safely"
}

$exactRows = @(Import-Csv -LiteralPath $capturePaths.Metadata)
if ($exactRows.Count -eq 0 -or $exactRows.Count -ne [uint64]$exactSummary.presentations) {
    throw "The exact capture metadata does not match its replay summary"
}
$exactReadLog = Get-Content -LiteralPath $capturePaths.Log -Raw
if ($exactReadLog -notmatch '\[timeline\] ModPos read trace recorded=([0-9]+) overflow=0 valid=1') {
    throw "The exact capture did not complete its ModPos read trace"
}
$expectedModPosReads = [uint64]$Matches[1]
if ($expectedModPosReads -ne [uint64]$exactSummary.modpos_read_events) {
    throw "The exact ModPos read trace count differs from the event-replay summary"
}

$frameBytes = [uint64](320 * 200 + 768)
$rawLength = [uint64](Get-Item -LiteralPath $capturePaths.Frames).Length
if (($rawLength % $frameBytes) -ne 0 -or
    ($rawLength / $frameBytes) -ne $exactRows.Count) {
    throw "The exact raw stream and metadata have different frame counts"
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

if ($exactCaptureExecutableHash -ne $executableHash) {
    $exactControlDirectory = Join-Path $OutputDirectory "exact-cross-executable-control"
    New-Item -ItemType Directory -Path $exactControlDirectory | Out-Null
    $exactControlTimelinePath = Join-Path $exactControlDirectory "timeline.txt"
    $exactControlArguments = @(
        "--scene", $sceneSlug,
        ("--record-from-modpos=0x{0:X4}" -f $sceneStartModPos),
        ("--record-through-modpos=0x{0:X4}" -f $sceneEndModPos),
        "--record-exit-through-modpos",
        ("--auto-close-ms={0}" -f ($TimeoutSeconds * 1000)),
        "--renderer=exact",
        "--timeline-replay", $capturePaths.Timeline,
        "--timeline-replay-fast",
        "--timeline-replay-modpos-reads", $capturePaths.ModPosReads,
        "--timeline", $exactControlTimelinePath,
        "--record", $exactControlDirectory,
        "--diag", $exactControlDirectory
    )
    $exactControlArgumentLine = ($exactControlArguments | ForEach-Object {
        ConvertTo-WindowsArgumentLine ([string]$_)
    }) -join " "
    $exactControlProcess = Start-Process -FilePath $Executable `
        -ArgumentList $exactControlArgumentLine `
        -WorkingDirectory (Split-Path -Parent $Executable) `
        -PassThru -ErrorAction Stop
    if (-not $exactControlProcess.WaitForExit($TimeoutSeconds * 1000)) {
        Stop-Process -Id $exactControlProcess.Id -Force -ErrorAction SilentlyContinue
        throw "Cross-executable exact control exceeded $TimeoutSeconds seconds"
    }
    $exactControlProcess.Refresh()
    if ($exactControlProcess.ExitCode -ne 0) {
        throw "Cross-executable exact control exited with code $($exactControlProcess.ExitCode)"
    }
    $exactControlLogPath = Join-Path $exactControlDirectory "voodka.log"
    $runtimeLogPath = Join-Path (Split-Path -Parent $Executable) "voodka.log"
    if (-not (Test-Path -LiteralPath $runtimeLogPath -PathType Leaf)) {
        throw "Cross-executable exact control log is missing"
    }
    Copy-Item -LiteralPath $runtimeLogPath -Destination $exactControlLogPath -Force
    $exactControlLog = Get-Content -LiteralPath $exactControlLogPath -Raw
    if ($exactControlLog -notmatch '\[app\] renderer=exact' -or
        $exactControlLog -notmatch '\[timeline\] ModPos read replay consumed=([0-9]+) expected=([0-9]+) overruns=([0-9]+) valid=1') {
        throw "Cross-executable exact control did not complete the exact route and ModPos replay"
    }
    $exactControlConsumedReads = [uint64]$Matches[1]
    $exactControlExpectedReads = [uint64]$Matches[2]
    $exactControlOverruns = [uint64]$Matches[3]
    $exactControlFramesPath = Join-Path $exactControlDirectory "frames.raw"
    if ($exactControlConsumedReads -ne $expectedModPosReads -or
        $exactControlExpectedReads -ne $expectedModPosReads -or
        $exactControlOverruns -ne 0 -or
        -not (Test-Path -LiteralPath $exactControlFramesPath -PathType Leaf) -or
        (Get-Sha256Hex -LiteralPath $exactControlFramesPath) -ne $exactFramesHash) {
        throw "Cross-executable exact control did not reproduce the complete exact frame/palette stream"
    }
    $crossExecutableExactControlValidated = $true
}

$outputTimelinePath = Join-Path $OutputDirectory "timeline.txt"
$colorSpace = if ($LightingProfile -in @("camera-source-preview", "camera-source-legacy-p1-preview", "camera-source-legacy-look-preview")) { "linear" } else { "display" }
$arguments = @(
    "--scene", $sceneSlug,
    ("--record-from-modpos=0x{0:X4}" -f $sceneStartModPos),
    ("--record-through-modpos=0x{0:X4}" -f $sampleModPos),
    "--record-exit-through-modpos",
    ("--auto-close-ms={0}" -f ($TimeoutSeconds * 1000)),
    "--renderer=enhanced",
    ("--enhanced-input={0}" -f $EnhancedInputMode),
    "--enhanced-scale=1",
    ("--enhanced-depth={0}" -f $EnhancedDepthMode),
    ("--enhanced-filter={0}" -f $EnhancedFilterMode),
    ("--enhanced-color-space={0}" -f $colorSpace),
    "--enhanced-output=rgba",
    "--enhanced-quality=fixed",
    ("--enhanced-workers={0}" -f $Workers),
    ("--lighting-profile={0}" -f $LightingProfile),
    "--timeline-replay", $capturePaths.Timeline,
    "--timeline-replay-fast",
    "--timeline-replay-modpos-reads", $capturePaths.ModPosReads,
    "--timeline", $outputTimelinePath,
    "--record", $OutputDirectory,
    "--diag", $OutputDirectory
)
if ($EnhancedTransformMode -ne "automatic") {
    $arguments += ("--enhanced-transform={0}" -f $EnhancedTransformMode)
}
if ($LightingProfile -ne "disabled") {
    $arguments += "--lighting-pair-mode=$LightingPairMode"
}
if ($LightingGtao -ne "off") {
    $arguments += "--lighting-gtao=$LightingGtao"
    $radiusToken = $LightingGtaoRadiusMeters.ToString(
        "R", [System.Globalization.CultureInfo]::InvariantCulture)
    $arguments += "--lighting-gtao-radius-meters=$radiusToken"
}
$argumentLine = ($arguments | ForEach-Object {
    ConvertTo-WindowsArgumentLine ([string]$_)
}) -join " "
Write-Host ("Replaying {0} enhanced {1} input with {2} lighting through active-geometry ModPos 0x{3:X4}" -f `
    $Scene, $EnhancedInputMode, $LightingProfile, $sampleModPos)
if ($LightingProfile -ne "disabled") {
    Write-Host "Lighting pair mode: $LightingPairMode"
}
$process = Start-Process -FilePath $Executable -ArgumentList $argumentLine `
    -WorkingDirectory (Split-Path -Parent $Executable) -PassThru -ErrorAction Stop
if (-not $process.WaitForExit($TimeoutSeconds * 1000)) {
    Stop-Process -Id $process.Id -Force -ErrorAction SilentlyContinue
    throw "$Scene enhanced sample replay exceeded $TimeoutSeconds seconds"
}
$process.Refresh()
if ($process.ExitCode -ne 0) { throw "$Scene enhanced sample replay exited with code $($process.ExitCode)" }

$runtimeLog = Join-Path (Split-Path -Parent $Executable) "voodka.log"
$savedLog = Join-Path $OutputDirectory "voodka.log"
if (-not (Test-Path -LiteralPath $runtimeLog -PathType Leaf)) {
    throw "Enhanced application log is missing: $runtimeLog"
}
Copy-Item -LiteralPath $runtimeLog -Destination $savedLog -Force
$logText = Get-Content -LiteralPath $savedLog -Raw
if ($logText -notmatch '\[app\] renderer=enhanced') {
    throw "$Scene sample did not select the enhanced renderer"
}
if ($LightingProfile -eq "camera-source-preview" -and
    $logText -notmatch '\[lighting\] profile=camera-source-preview scenes=P1,P2,P3,P4,P5,P8 light=camera-point') {
    throw "$Scene sample did not select the enhanced camera-source profile"
}
if ($LightingProfile -eq "camera-source-legacy-p1-preview" -and
    $logText -notmatch '\[lighting\] profile=camera-source-legacy-p1-preview P1=legacy-palette P2/P3/P4/P5/P8=camera-source') {
    throw "$Scene sample did not select the P1 legacy-look camera-source profile"
}
if ($LightingProfile -eq "camera-source-legacy-look-preview" -and
    $logText -notmatch '\[lighting\] profile=camera-source-legacy-look-preview P1/P5/P8=legacy-palette P2/P3/P4=camera-source') {
    throw "$Scene sample did not select the scene-aware legacy-look profile"
}
if ($LightingGtao -ne "off") {
    $expectedGtaoRadiusLog = $LightingGtaoRadiusMeters.ToString(
        "F3", [System.Globalization.CultureInfo]::InvariantCulture)
    $expectedGtaoLogPattern = "\[lighting\] gtao={0} samples=\d+ radius_m={1} " -f `
        [regex]::Escape($LightingGtao),
        [regex]::Escape($expectedGtaoRadiusLog)
    if ($logText -notmatch $expectedGtaoLogPattern) {
        throw "$Scene sample did not select GTAO profile $LightingGtao at $expectedGtaoRadiusLog m"
    }
}
if ($LightingProfile -ne "disabled" -and
    $logText -notmatch ("\[lighting\] pair_mode={0}" -f
        [Regex]::Escape($LightingPairMode))) {
    throw "$Scene sample did not select lighting pair mode $LightingPairMode"
}
if ($logText -notmatch ("renderer=enhanced[^\r\n]*input={0}" -f
        [Regex]::Escape($EnhancedInputMode))) {
    throw "$Scene sample did not select input mode $EnhancedInputMode"
}
if ($EnhancedTransformMode -eq "automatic" -and
    $logText -notmatch '\[enhanced\] scene-aware transform: P1/P8 legacy, P3/P4 floating, P2/P5 independent') {
    throw "$Scene sample did not select the scene-aware legacy-look transform default"
}
if ($logText -notmatch '\[timeline\] ModPos read replay consumed=([0-9]+) expected=([0-9]+) overruns=([0-9]+) valid=([01])') {
    throw "$Scene sample ModPos read replay summary is missing"
}
$consumedModPosReads = [uint64]$Matches[1]
$traceExpectedReads = [uint64]$Matches[2]
$modPosReadOverruns = [uint64]$Matches[3]
$traceReplayValid = [uint32]$Matches[4]
if ($traceExpectedReads -ne $expectedModPosReads -or
    $consumedModPosReads -eq 0 -or $consumedModPosReads -gt $traceExpectedReads -or
    $modPosReadOverruns -ne 0) {
    throw "$Scene sample consumed an invalid ModPos read trace prefix"
}

$cameraRows = @(Import-Csv -LiteralPath (Join-Path $OutputDirectory "frames.csv"))
if ($cameraRows.Count -eq 0 -or $cameraRows.Count -gt $exactRows.Count) {
    throw "$Scene sample metadata is empty or longer than the exact full-scene capture"
}
$expectedPrefixRows = [System.Collections.Generic.List[object]]::new()
$targetModPosPresent = $false
$nextExactModPos = $null
foreach ($exactRow in $exactRows) {
    $exactModPos = [uint32]$exactRow.modpos
    if ($exactModPos -lt $sceneStartModPos) { continue }
    if ($exactModPos -gt $sampleModPos) {
        $nextExactModPos = $exactModPos
        break
    }
    $expectedPrefixRows.Add($exactRow)
    if ($exactModPos -eq $sampleModPos) {
        $targetModPosPresent = $true
        break
    }
}
if ($cameraRows.Count -ne $expectedPrefixRows.Count) {
    throw ("$Scene sample recorded {0} presentations, but the verified exact " +
           "prefix through 0x{1:X4} has {2}") -f `
        $cameraRows.Count, $sampleModPos, $expectedPrefixRows.Count
}
$alignedPresentations = 0
$presentationMismatches = 0
$firstMismatch = $null
$cameraMaxModPos = [uint32]0
$cameraRendererFrame = [uint64]0
$cameraRenderedRows = [System.Collections.Generic.List[object]]::new()
$cameraActiveFrames = 0
$cameraFallbackFrames = 0
for ($index = 0; $index -lt $cameraRows.Count; $index++) {
    $exactRow = $expectedPrefixRows[$index]
    $cameraRow = $cameraRows[$index]
    $exactVbl = [uint64]$exactRow.vbl_frame
    $cameraVbl = [uint64]$cameraRow.vbl_frame
    $exactModPos = [uint32]$exactRow.modpos
    $cameraModPos = [uint32]$cameraRow.modpos
    if ($exactVbl -eq $cameraVbl -and $exactModPos -eq $cameraModPos -and
        [uint64]$exactRow.present_index -eq [uint64]$cameraRow.present_index) {
        $alignedPresentations++
    } else {
        $presentationMismatches++
        if (-not $firstMismatch) {
            $firstMismatch = [pscustomobject]@{
                presentation_index = $index
                exact_vbl_frame = $exactVbl
                exact_modpos = "0x{0:X4}" -f $exactModPos
                camera_vbl_frame = $cameraVbl
                camera_modpos = "0x{0:X4}" -f $cameraModPos
            }
        }
    }
    if ($cameraModPos -gt $cameraMaxModPos) { $cameraMaxModPos = $cameraModPos }
    $rendererFrame = [uint64]$cameraRow.renderer_frame
    if ($rendererFrame -gt $cameraRendererFrame) {
        $cameraRendererFrame = $rendererFrame
        $cameraRenderedRows.Add($cameraRow)
        if ([uint64]$cameraRow.shaded_samples -gt 0) { $cameraActiveFrames++ }
        if ([uint64]$cameraRow.fallback -ne 0) { $cameraFallbackFrames++ }
    }
}
if ($presentationMismatches -ne 0) {
    throw "$Scene sample has $presentationMismatches VBL/ModPos mismatches; captures were retained for diagnosis"
}
if ($cameraMaxModPos -gt $sampleModPos) {
    throw ("$Scene sample passed the requested ModPos window: reached 0x{0:X4}, " +
           "requested 0x{1:X4}") -f $cameraMaxModPos, $sampleModPos
}
if ($targetModPosPresent -and $cameraMaxModPos -ne $sampleModPos) {
    throw ("$Scene sample stopped at 0x{0:X4} before reaching requested ModPos " +
           "0x{1:X4}") -f $cameraMaxModPos, $sampleModPos
}
if (-not $targetModPosPresent -and
    ($null -eq $nextExactModPos -or $nextExactModPos -le $sampleModPos)) {
    throw ("$Scene sample stopped at 0x{0:X4} without crossing the requested " +
           "ModPos window 0x{1:X4}") -f $cameraMaxModPos, $sampleModPos
}
if ($cameraActiveFrames -eq 0 -or $cameraFallbackFrames -ne 0 -or
    $cameraRenderedRows.Count -lt 4) {
    throw "$Scene sample has no four-frame enhanced tail or reported fallback"
}
if ($traceReplayValid -eq 1 -and $sampleModPos -lt $sceneEndModPos) {
    throw "$Scene sample unexpectedly consumed the entire full-scene ModPos read trace"
}

$rgbaPath = Join-Path $OutputDirectory "frame_cpu_rgba.raw"
$expectedRgbaBytes = [uint64](4 * 320 * 200 * 4)
if (-not (Test-Path -LiteralPath $rgbaPath -PathType Leaf) -or
    (Get-Item -LiteralPath $rgbaPath).Length -ne $expectedRgbaBytes) {
    throw "$Scene sample did not capture four full-size enhanced CPU RGBA frames"
}

$pairedImageDirectory = Join-Path $OutputDirectory "paired-images"
$exactImageDirectory = Join-Path $pairedImageDirectory "exact"
$cameraImageDirectory = Join-Path $pairedImageDirectory "enhanced"
New-Item -ItemType Directory -Path $exactImageDirectory | Out-Null
New-Item -ItemType Directory -Path $cameraImageDirectory | Out-Null
$tailRows = @($cameraRenderedRows | Select-Object -Last 4)
$frames2img = Join-Path (Split-Path -Parent $Executable) "frames2img.exe"
if (-not (Test-Path -LiteralPath $frames2img -PathType Leaf)) {
    throw "frames2img is missing next to VOODKA_REFERENCE.exe: $frames2img"
}
$imagePairs = [System.Collections.Generic.List[object]]::new()
for ($index = 0; $index -lt $tailRows.Count; $index++) {
    $row = $tailRows[$index]
    $presentIndex = [uint64]$row.present_index
    & $frames2img $capturePaths.Frames $exactImageDirectory ([string]$presentIndex) "1"
    if ($LASTEXITCODE -ne 0) { throw "$Scene exact-frame conversion failed at presentation $presentIndex" }
    $exactImageName = "frame_{0:D5}.png" -f $presentIndex
    $cameraImageName = "enhanced_{0:D5}_modpos_{1:X4}.png" -f $presentIndex, ([uint32]$row.modpos)
    $imagePairs.Add([pscustomobject]@{
        tail_index = $index
        present_index = $presentIndex
        vbl_frame = [uint64]$row.vbl_frame
        modpos = "0x{0:X4}" -f ([uint32]$row.modpos)
        renderer_frame = [uint64]$row.renderer_frame
        exact_image = "exact/$exactImageName"
        enhanced_image = "enhanced/$cameraImageName"
    })
}
$rgbaConverter = Join-Path $repoRoot "port\tools\validate\lighting_profile_rgba_to_png.py"
& python $rgbaConverter $rgbaPath $cameraImageDirectory 320 200
if ($LASTEXITCODE -ne 0) { throw "$Scene enhanced RGBA image conversion failed" }
$stagedImages = @(Get-ChildItem -LiteralPath $cameraImageDirectory -Filter "frame_*.png" | Sort-Object Name)
if ($stagedImages.Count -ne $tailRows.Count) { throw "$Scene enhanced image count does not match the aligned tail" }
for ($index = 0; $index -lt $stagedImages.Count; $index++) {
    $destinationName = $imagePairs[$index].enhanced_image.Split("/")[-1]
    Move-Item -LiteralPath $stagedImages[$index].FullName `
        -Destination (Join-Path $cameraImageDirectory $destinationName)
}
$imageMapPath = Join-Path $pairedImageDirectory "aligned-sample-frames.csv"
$imagePairs | Export-Csv -LiteralPath $imageMapPath -NoTypeInformation -Encoding utf8
$lastGeometryRow = $cameraRenderedRows[$cameraRenderedRows.Count - 1]
$geometryRowsAtRequestedModPos = @($cameraRenderedRows | Where-Object {
    [uint32]$_.modpos -eq $sampleModPos
})

$summary = [ordered]@{
    scene = $Scene
    scene_slug = $sceneSlug
    enhanced_input = $EnhancedInputMode
    enhanced_transform_request = $EnhancedTransformMode
    enhanced_transform_effective = if ($EnhancedInputMode -eq "projected") {
        "not-applicable"
    } elseif ($EnhancedTransformMode -ne "automatic") {
        $EnhancedTransformMode
    } else { "scene-aware (P1/P8 legacy; P3/P4 floating; P2/P5 independent)" }
    enhanced_filter = $EnhancedFilterMode
    lighting_profile = $LightingProfile
    lighting_gtao = $LightingGtao
    lighting_gtao_radius_m = $LightingGtaoRadiusMeters
    lighting_pair_mode = if ($LightingProfile -eq "disabled") {
        "not-applicable"
    } else { $LightingPairMode }
    comparison = "enhanced replay versus the aligned prefix of the verified exact full-scene capture"
    requested_sample_modpos = "0x{0:X4}" -f $sampleModPos
    requested_modpos_was_presented = $targetModPosPresent
    requested_modpos_had_renderer_frame = ($geometryRowsAtRequestedModPos.Count -gt 0)
    last_presentation_modpos = "0x{0:X4}" -f [uint32]$cameraRows[-1].modpos
    highest_presentation_modpos = "0x{0:X4}" -f $cameraMaxModPos
    last_geometry_modpos = "0x{0:X4}" -f [uint32]$lastGeometryRow.modpos
    last_geometry_present_index = [uint64]$lastGeometryRow.present_index
    last_geometry_renderer_frame = [uint64]$lastGeometryRow.renderer_frame
    worker_count = $Workers
    exact_full_scene_presentations = $exactRows.Count
    enhanced_sample_presentations = $cameraRows.Count
    vbl_modpos_aligned_presentations = $alignedPresentations
    presentation_mismatches = $presentationMismatches
    first_mismatch = $firstMismatch
    modpos_read_events_consumed = $consumedModPosReads
    modpos_read_events_available = $traceExpectedReads
    modpos_read_trace_overruns = $modPosReadOverruns
    modpos_read_trace_complete = ($traceReplayValid -eq 1)
    active_renderer_frames = $cameraActiveFrames
    renderer_fallback_frames = $cameraFallbackFrames
    paired_tail_images = $imagePairs.Count
    exact_capture_sha256 = $exactFramesHash
    exact_capture_executable_sha256 = $exactCaptureExecutableHash
    cross_executable_exact_control_validated = $crossExecutableExactControlValidated
    replay_executable_sha256 = $executableHash
    exact_timeline_sha256 = Get-Sha256Hex -LiteralPath $capturePaths.Timeline
    modpos_read_trace_sha256 = Get-Sha256Hex -LiteralPath $capturePaths.ModPosReads
    enhanced_sample_sha256 = Get-Sha256Hex -LiteralPath (Join-Path $OutputDirectory "frames.raw")
    image_map = "paired-images/aligned-sample-frames.csv"
}
$summaryPath = Join-Path $OutputDirectory "aligned-sample-summary.json"
$summary | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath $summaryPath -Encoding ascii
$summary.GetEnumerator() | Format-Table Name, Value -AutoSize
Write-Host ("Aligned sample through requested ModPos 0x{0:X4}; last rendered geometry ModPos was 0x{1:X4}: {2}" -f `
    $sampleModPos, [uint32]$lastGeometryRow.modpos, $summaryPath)
