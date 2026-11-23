[CmdletBinding()]
param(
    [string]$Executable,
    [string]$Frames2Img,
    [string]$OutputDirectory,
    [ValidateRange(1, 8)]
    [int[]]$Parts = @(1, 2, 3, 4, 5, 6, 7, 8),
    [ValidateSet("exact", "enhanced")]
    [string[]]$Renderers = @("exact", "enhanced"),
    [ValidateSet("none", "coverage4", "adaptive", "ssaa2", "ssaa4")]
    [string]$EnhancedAA = "ssaa2",
    [ValidateRange(256, 16777216)]
    [int]$AdaptiveBudget = 262144,
    [ValidateRange(2500, 30000)]
    [int]$AutoCloseMilliseconds = 3500
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

function Get-Sha256Hex([string]$Path) {
    $sha = [System.Security.Cryptography.SHA256]::Create()
    $stream = [System.IO.File]::OpenRead($Path)
    try {
        return ([BitConverter]::ToString($sha.ComputeHash($stream))).Replace("-", "").ToLowerInvariant()
    } finally {
        $stream.Dispose()
        $sha.Dispose()
    }
}

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..\..\..")).Path
if ([string]::IsNullOrWhiteSpace($Executable)) {
    $Executable = Join-Path $repoRoot "port\build\Release\bin\Release\VOODKA_REFERENCE.exe"
}
if ([string]::IsNullOrWhiteSpace($Frames2Img)) {
    $Frames2Img = Join-Path $repoRoot "port\build\Release\bin\Release\frames2img.exe"
}
$Executable = (Resolve-Path -LiteralPath $Executable).Path
$Frames2Img = (Resolve-Path -LiteralPath $Frames2Img).Path
if ([string]::IsNullOrWhiteSpace($OutputDirectory)) {
    $stamp = [DateTime]::UtcNow.ToString("yyyyMMdd-HHmmss")
    $OutputDirectory = Join-Path $repoRoot "port\build\aa-scene-capture-$stamp"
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

$records = [System.Collections.Generic.List[object]]::new()
$oldNoAudio = [Environment]::GetEnvironmentVariable("VOODKA_NOAUDIO", "Process")
$exeDirectory = Split-Path -Parent $Executable

try {
    [Environment]::SetEnvironmentVariable("VOODKA_NOAUDIO", "1", "Process")
    foreach ($part in ($Parts | Sort-Object -Unique)) {
        foreach ($renderer in $Renderers) {
            $runName = "{0}-p{1}" -f $renderer, $part
            $runDirectory = Join-Path $OutputDirectory $runName
            New-Item -ItemType Directory -Path $runDirectory | Out-Null
            $arguments = @(
                "--libxmp-audio",
                "--part", $part.ToString(),
                "--record", $runDirectory,
                "--auto-close-ms", $AutoCloseMilliseconds.ToString(),
                "--renderer=$renderer"
            )
            if ($renderer -eq "enhanced") {
                $enhancedScale = switch ($EnhancedAA) {
                    { $_ -in @("none", "coverage4", "adaptive") } { 1 }
                    "ssaa4" { 4 }
                    default { 2 }
                }
                $arguments += @(
                    "--aa=$EnhancedAA",
                    "--enhanced-scale=$enhancedScale",
                    "--enhanced-depth=on",
                    "--enhanced-filter=bilinear",
                    "--enhanced-color-space=display",
                    "--enhanced-output=indexed"
                )
                if ($EnhancedAA -eq "adaptive") {
                    $arguments += "--aa-budget=$AdaptiveBudget"
                }
            }
            Write-Host "Capturing $runName"
            $process = Start-Process -FilePath $Executable `
                -ArgumentList ($arguments -join " ") -WorkingDirectory $exeDirectory `
                -Wait -PassThru
            $exitCode = $process.ExitCode
            if ($exitCode -ne 0) {
                throw "$runName exited with status $exitCode"
            }

            $rawPath = Join-Path $runDirectory "frames.raw"
            $csvPath = Join-Path $runDirectory "frames.csv"
            if (-not (Test-Path -LiteralPath $rawPath -PathType Leaf) -or
                -not (Test-Path -LiteralPath $csvPath -PathType Leaf)) {
                throw "$runName did not produce both frame files"
            }
            $rawBytes = (Get-Item -LiteralPath $rawPath).Length
            $frameBytes = 320 * 200 + 768
            if ($rawBytes -eq 0 -or ($rawBytes % $frameBytes) -ne 0) {
                throw "$runName produced an empty or partial frame record"
            }
            $frameCount = [int]($rawBytes / $frameBytes)
            $sidecarRows = @(Import-Csv -LiteralPath $csvPath).Count
            if ($sidecarRows -ne $frameCount) {
                throw "$runName has $frameCount binary frames but $sidecarRows sidecar rows"
            }
            $logPath = Join-Path $exeDirectory "voodka.log"
            if (Test-Path -LiteralPath $logPath -PathType Leaf) {
                Copy-Item -LiteralPath $logPath -Destination `
                    (Join-Path $runDirectory "voodka.log") -Force
            }

            $visualDirectory = Join-Path $runDirectory "visual"
            New-Item -ItemType Directory -Path $visualDirectory | Out-Null
            $lastFrame = [Math]::Max(0, [int]$frameCount - 1)
            $sampleIndices = @(
                0,
                [int][Math]::Floor($lastFrame * 0.25),
                [int][Math]::Floor($lastFrame * 0.50),
                [int][Math]::Floor($lastFrame * 0.75),
                $lastFrame
            ) | Sort-Object -Unique
            foreach ($index in $sampleIndices) {
                $converter = Start-Process -FilePath $Frames2Img `
                    -ArgumentList "`"$rawPath`" `"$visualDirectory`" $index 1" `
                    -WorkingDirectory $exeDirectory -Wait -PassThru -WindowStyle Hidden
                if ($converter.ExitCode -ne 0) {
                    throw "$runName frame conversion failed at frame $index"
                }
            }

            $records.Add([pscustomobject]@{
                renderer = $renderer
                part = $part
                frame_count = $frameCount
                raw_bytes = $rawBytes
                raw_sha256 = Get-Sha256Hex $rawPath
                frame_csv = "{0}/frames.csv" -f $runName
            })
        }
    }
} finally {
    [Environment]::SetEnvironmentVariable("VOODKA_NOAUDIO", $oldNoAudio, "Process")
}

$manifestPath = Join-Path $OutputDirectory "manifest.csv"
$records | Export-Csv -LiteralPath $manifestPath -NoTypeInformation
Write-Host "Capture manifest: $manifestPath"
