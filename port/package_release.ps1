# package_release.ps1 - build the self-contained playable VOODKA release.
#
# The production executable is the complete runtime artifact. This script
# packages only VOODKA.exe, validates its embedded payloads, runs it from an
# otherwise empty directory, and creates a versioned ZIP archive.

[CmdletBinding()]
param(
    [ValidateSet("Debug", "Release")]
    [string]$Config = "Release",
    [Parameter(Mandatory = $true)]
    [ValidatePattern("^voodka-port-v[0-9]+\.[0-9]+\.[0-9]+$")]
    [string]$Version,
    [string]$OutputDirectory,
    [switch]$SkipHardwareSmoke
)

$ErrorActionPreference = "Stop"

function Fail([string]$Message) {
    throw "Release packaging failed: $Message"
}

function Get-RelativeEntry([string]$BasePath, [string]$Path) {
    $base = [IO.Path]::GetFullPath($BasePath).TrimEnd('\')
    $full = [IO.Path]::GetFullPath($Path)
    if (-not $full.StartsWith($base + '\', [StringComparison]::OrdinalIgnoreCase)) {
        Fail "path '$full' is outside package root '$base'"
    }
    return $full.Substring($base.Length + 1).Replace('\', '/')
}

function Assert-FileSet([string]$Root, [string[]]$Expected) {
    $actual = @(
        Get-ChildItem -LiteralPath $Root -File -Recurse |
            ForEach-Object { Get-RelativeEntry $Root $_.FullName } |
            Sort-Object
    )
    $expectedSorted = @($Expected | Sort-Object)
    $differences = @(Compare-Object -ReferenceObject $expectedSorted -DifferenceObject $actual)
    if ($differences.Count -ne 0) {
        $detail = ($differences | ForEach-Object {
            "$($_.SideIndicator) $($_.InputObject)"
        }) -join "; "
        Fail "package file set differs from the declared release layout: $detail"
    }
}

function Assert-DirectorySet([string]$Root, [string[]]$Expected) {
    $actual = @(
        Get-ChildItem -LiteralPath $Root -Directory -Recurse |
            ForEach-Object { Get-RelativeEntry $Root $_.FullName } |
            Sort-Object
    )
    $expectedSorted = @($Expected | Sort-Object)
    $differences = @(Compare-Object -ReferenceObject $expectedSorted -DifferenceObject $actual)
    if ($differences.Count -ne 0) {
        $detail = ($differences | ForEach-Object {
            "$($_.SideIndicator) $($_.InputObject)"
        }) -join "; "
        Fail "package directory set differs from the declared release layout: $detail"
    }
}

function Invoke-IsolatedSmoke([string]$Executable, [string]$WorkingDirectory) {
    Write-Host "Running packaged P4 smoke from: $WorkingDirectory"
    # D3D11's assembly presenter requires a visible HWND on the supported
    # validation desktop; hidden-window shutdown can fault after the scene.
    $process = Start-Process -FilePath $Executable `
        -ArgumentList @("--part", "4", "--auto-close-ms", "3000") `
        -WorkingDirectory $WorkingDirectory -PassThru
    Wait-Process -InputObject $process -Timeout 45 -ErrorAction SilentlyContinue | Out-Null
    $process.Refresh()
    if (-not $process.HasExited) {
        Stop-Process -Id $process.Id -Force -ErrorAction SilentlyContinue
        Fail "packaged P4 smoke exceeded the 45 second timeout"
    }
    if ($process.ExitCode -ne 0) {
        Fail "packaged P4 smoke exited with code $($process.ExitCode)"
    }
}

$repoRoot = [IO.Path]::GetFullPath((Split-Path -Parent $PSScriptRoot))
$portRoot = Join-Path $repoRoot "port"
$buildRoot = Join-Path $portRoot "build\$Config"
$binRoot = Join-Path $buildRoot "bin\$Config"
$sourceExe = Join-Path $binRoot "VOODKA.exe"
$sourceData = Join-Path $buildRoot "data\vodka.dat"
$sourceMusic = Join-Path $repoRoot "music\amnezja2.mod"
$sourcePayload = Join-Path $buildRoot "generated\voodka_payload.bin"
$payloadCheck = Join-Path $binRoot "embedded_payload_check.exe"

foreach ($requiredSource in @($sourceExe, $sourceData, $sourceMusic, $sourcePayload, $payloadCheck)) {
    if (-not (Test-Path -LiteralPath $requiredSource)) {
        Fail "missing required build or documentation input: $requiredSource"
    }
}

if (-not $OutputDirectory) {
    $OutputDirectory = Join-Path $portRoot "release"
}
$outputRoot = [IO.Path]::GetFullPath($OutputDirectory)
$packageName = "VOODKA-$Version"
$packageRoot = Join-Path $outputRoot $packageName
$archivePath = Join-Path $outputRoot "$packageName.zip"

# Only remove the exact generated package and archive. Never remove the output
# directory itself, which may be a caller-owned temporary directory.
New-Item -ItemType Directory -Force -Path $outputRoot | Out-Null
if (Test-Path -LiteralPath $packageRoot) {
    Remove-Item -LiteralPath $packageRoot -Recurse -Force
}
if (Test-Path -LiteralPath $archivePath) {
    Remove-Item -LiteralPath $archivePath -Force
}

New-Item -ItemType Directory -Force -Path $packageRoot | Out-Null

Copy-Item -LiteralPath $sourceExe -Destination (Join-Path $packageRoot "VOODKA.exe")

& $payloadCheck $sourceExe $sourceData $sourceMusic $sourcePayload
if ($LASTEXITCODE -ne 0) {
    Fail "VOODKA.exe does not contain the exact compressed payload and decoded canonical archive/module"
}

$expectedFiles = @(
    "VOODKA.exe"
)
$expectedDirectories = @()

Assert-FileSet $packageRoot $expectedFiles
Assert-DirectorySet $packageRoot $expectedDirectories
foreach ($runtimeFile in @("VOODKA.exe")) {
    $runtimePath = Join-Path $packageRoot ($runtimeFile.Replace('/', '\'))
    if ((Get-Item -LiteralPath $runtimePath).Length -le 0) {
        Fail "runtime file is empty: $runtimeFile"
    }
}

if ($SkipHardwareSmoke) {
    Write-Host "Skipping packaged P4 runtime smoke (hardware/session capability not guaranteed)"
} else {
    Invoke-IsolatedSmoke (Join-Path $packageRoot "VOODKA.exe") $packageRoot
}

# The executable writes diagnostics beside itself during a run. They are
# useful during validation but are not release inputs and must never enter the
# deterministic archive.
foreach ($generatedDiagnostic in @("voodka.log", "voodka-crash.log")) {
    $diagnosticPath = Join-Path $packageRoot $generatedDiagnostic
    if (Test-Path -LiteralPath $diagnosticPath) {
        Remove-Item -LiteralPath $diagnosticPath -Force
    }
}
Assert-FileSet $packageRoot $expectedFiles
Assert-DirectorySet $packageRoot $expectedDirectories

Compress-Archive -LiteralPath $packageRoot -DestinationPath $archivePath -CompressionLevel Optimal
if (-not (Test-Path -LiteralPath $archivePath)) {
    Fail "ZIP archive was not created: $archivePath"
}

# Read the ZIP directly to validate its exact entry set and executable bytes.
# This is independent of the PowerShell Archive module's .NET-specific
# ExtractToDirectory overloads and avoids creating a second extraction tree.
Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip = [System.IO.Compression.ZipFile]::OpenRead($archivePath)
try {
    $expectedZipEntries = @("$packageName/VOODKA.exe")
    $actualZipEntries = @($zip.Entries | ForEach-Object { $_.FullName } | Sort-Object)
    $zipDifferences = @(Compare-Object `
        -ReferenceObject @($expectedZipEntries | Sort-Object) `
        -DifferenceObject $actualZipEntries)
    if ($zipDifferences.Count -ne 0) {
        $detail = ($zipDifferences | ForEach-Object {
            "$($_.SideIndicator) $($_.InputObject)"
        }) -join "; "
        Fail "ZIP entries differ from the declared release layout: $detail"
    }
    $entry = $zip.GetEntry("$packageName/VOODKA.exe")
    if (-not $entry -or $entry.Length -ne (Get-Item -LiteralPath $runtimePath).Length) {
        Fail "ZIP executable is missing or has the wrong uncompressed size"
    }
    $sha256 = [Security.Cryptography.SHA256]::Create()
    $entryStream = $entry.Open()
    try {
        $entryHash = [BitConverter]::ToString($sha256.ComputeHash($entryStream)).Replace('-', '')
    } finally {
        $entryStream.Dispose()
        $sha256.Dispose()
    }
    $sha256 = [Security.Cryptography.SHA256]::Create()
    $sourceStream = [IO.File]::OpenRead($runtimePath)
    try {
        $sourceHash = [BitConverter]::ToString($sha256.ComputeHash($sourceStream)).Replace('-', '')
    } finally {
        $sourceStream.Dispose()
        $sha256.Dispose()
    }
    if ($entryHash -ne $sourceHash) {
        Fail "ZIP executable SHA-256 does not match the validated package executable"
    }
} finally {
    $zip.Dispose()
}

Write-Host "Release package: $archivePath"
Write-Host ("Package size: {0:N0} bytes; files: {1}" -f
    (Get-Item -LiteralPath $archivePath).Length, $expectedFiles.Count)
