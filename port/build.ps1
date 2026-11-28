# build.ps1 - reproducible VS2022/VS2026 x64 build for the VOODKA Windows port.
#
# Locates a Visual Studio installation that carries the x64 VC++ toolset,
# prefers 2022 but accepts 2026, imports its x64 dev environment via
# VsDevCmd.bat, then configures and builds with CMake using a generator that
# matches the chosen instance and the vendored NASM. The C++ compiler is needed
# only for host tools and the non-shipped enhanced-renderer host; VOODKA.exe
# itself is a no-CRT native image with a small embedded XZ decoder. No external
# package manager or DOS toolchain is required.
#
# Usage:
#   .\build.ps1 -Config Release -Area Engine
#   .\build.ps1 -Config Release -Area Exact
#   .\build.ps1 -Config Release -Area Reference
#   .\build.ps1 -Config Release -Area Viewers -Test
#   .\build.ps1 -Config Release -Area Validation -Test
#   .\build.ps1 -Config Release -Area All -Test -TestSuite All

param(
    [ValidateSet("Debug", "Release")]
    [string]$Config = "Debug",
    [ValidateSet("All", "Engine", "Exact", "Reference", "Viewers", "Toolset", "Validation")]
    [string]$Area = "All",
    [switch]$Clean,
    [switch]$Test,
    [ValidateSet("Auto", "Unit", "Integration", "All", "Viewers")]
    [string]$TestSuite = "Auto",
    # Compatibility alias for callers of the former hardware-exclusion mode.
    [switch]$CiSafeTests
)

$ErrorActionPreference = "Stop"

# Capture Python before VsDevCmd replaces PATH. Only product areas that embed
# the compressed runtime payload require the standard-library LZMA2 compressor.
$pythonExecutable = (Get-Command python.exe -ErrorAction SilentlyContinue).Source
$root = Split-Path -Parent $PSScriptRoot
$port = Join-Path $root "port"
$buildDir = Join-Path $port "build"
$gitExecutable = (Get-Command git.exe -ErrorAction SilentlyContinue).Source

# -Clean removes the complete build root, including ignored captures and local
# worktrees if they are nested there. Refuse before mutating anything when a
# registered worktree would be removed by that operation.
if ($Clean -and (Test-Path -LiteralPath $buildDir)) {
    if (-not $gitExecutable) {
        throw "-Clean requires Git so it can protect linked worktrees below $buildDir. No files were changed."
    }
    $worktreeList = & $gitExecutable -C $root worktree list --porcelain
    if ($LASTEXITCODE -ne 0) {
        throw "Could not inspect linked worktrees; refusing -Clean. No files were changed."
    }
    $buildPrefix = [System.IO.Path]::GetFullPath($buildDir).TrimEnd('\', '/') + [System.IO.Path]::DirectorySeparatorChar
    $nestedWorktrees = @(
        $worktreeList |
            Where-Object { $_.StartsWith("worktree ", [System.StringComparison]::Ordinal) } |
            ForEach-Object { [System.IO.Path]::GetFullPath($_.Substring(9)) } |
            Where-Object { $_.StartsWith($buildPrefix, [System.StringComparison]::OrdinalIgnoreCase) }
    )
    if ($nestedWorktrees.Count -gt 0) {
        $paths = $nestedWorktrees -join [Environment]::NewLine
        throw "-Clean refused because registered Git worktree(s) are below port/build:`n$paths`nMove or remove them with git worktree before cleaning. No files were changed."
    }
}

$payloadAreas = @("All", "Exact", "Reference", "Validation")
if (-not $pythonExecutable -and $Area -in $payloadAreas) {
    throw "Python 3 is required for -Area $Area because it embeds the compressed runtime payload."
}

# Do not let an inherited DOS/Watcom toolchain contaminate MSVC detection.
# VsDevCmd supplies the correct INCLUDE/LIB values for the selected VS
# installation after these legacy variables are removed.
# PowerShell can inherit both PATH and Path from the host.  MSBuild treats
# those case variants as duplicate environment keys and refuses to launch
# cl.exe, so remove both before VsDevCmd reconstructs one canonical PATH.
foreach ($envName in @("WATCOM", "WATCOMC", "EDPATH", "INCLUDE", "LIB", "CC", "CXX", "PATH", "Path")) {
    Remove-Item -LiteralPath ("Env:{0}" -f $envName) -ErrorAction SilentlyContinue
}

if ($CiSafeTests) {
    if ($TestSuite -notin @("Auto", "Unit")) {
        throw "-CiSafeTests is an alias for -TestSuite Unit and cannot be combined with another test suite."
    }
    $TestSuite = "Unit"
    Write-Warning "-CiSafeTests is deprecated; the default -TestSuite Unit is now the portable unit suite."
}

$effectiveTestSuite = $TestSuite
if ($effectiveTestSuite -eq "Auto") {
    switch ($Area) {
        { $_ -in @("All", "Validation") } { $effectiveTestSuite = "Unit"; break }
        "Viewers" { $effectiveTestSuite = "Viewers"; break }
        default { $effectiveTestSuite = $null }
    }
}
if ($Test) {
    if ($Area -notin @("All", "Validation", "Viewers")) {
        throw "CTest is available for -Area All, Validation, or Viewers; build other areas and run their focused CTest probes separately."
    }
    if ($Area -eq "Validation" -and $effectiveTestSuite -ne "Unit") {
        throw "-Area Validation contains the self-contained unit probes; integration suites require -Area All."
    }
    if ($Area -eq "Viewers" -and $effectiveTestSuite -ne "Viewers") {
        throw "-Area Viewers uses -TestSuite Viewers (or omit -TestSuite)."
    }
    if ($Area -eq "All" -and -not $effectiveTestSuite) {
        throw "Choose -TestSuite Unit, Integration, All, or Viewers for -Area All."
    }
}
$EXE_PATH = $env:COMSPEC

# ---- locate VS instance via vswhere ----------------------------------------
$vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path $vswhere)) {
    throw "vswhere.exe not found - Visual Studio Build Tools / Community required (2022 or 2026)."
}

# Ask for every instance that actually carries the x64 VC++ toolset, with the
# metadata needed to pick both a usable toolset and a matching CMake generator.
$vsJson = & $vswhere -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -format json
if (-not $vsJson) {
    throw "No Visual Studio with the VC++ x64 toolset detected."
}
$vsInstances = @($vsJson | ConvertFrom-Json | Where-Object { $_.isComplete })
if ($vsInstances.Count -eq 0) {
    throw "No complete Visual Studio installation with the VC++ x64 toolset detected."
}

# Prefer VS2022 (v17) when present because the port is validated against it,
# but do not require it: a VS2026-only machine must still build. The CMake
# generator must match the chosen instance, otherwise MSBuild fails with
# MSB8020 for a missing v143 toolset.
$vs2022 = @($vsInstances | Where-Object { $_.installationVersion -match '^17\.' })
if ($vs2022.Count -gt 0) {
    $vsInstance = $vs2022[0]
} else {
    $vsInstance = @($vsInstances | Sort-Object { [version]$_.installationVersion } -Descending)[0]
}
$vsPath = $vsInstance.installationPath
$vsMajor = [int]($vsInstance.installationVersion.Split('.')[0])
Write-Host ("Using Visual Studio at: {0} (v{1})" -f $vsPath, $vsMajor)

switch ($vsMajor) {
    17 { $cmakeGenerator = "Visual Studio 17 2022" }
    18 { $cmakeGenerator = "Visual Studio 18 2026" }
    default {
        throw ("Visual Studio v{0} at {1} has no known CMake generator. " +
               "Install VS2022 (v17) or VS2026 (v18), or pass a supported toolset." -f $vsMajor, $vsPath)
    }
}
Write-Host "CMake generator: $cmakeGenerator"

$devcmd = Join-Path $vsPath "Common7\Tools\VsDevCmd.bat"
if (-not (Test-Path $devcmd)) {
    throw "VsDevCmd.bat not found at $devcmd"
}

# ---- import VS x64 environment into this process & children ---------------
if ($Clean -and (Test-Path -LiteralPath $buildDir)) {
    Remove-Item -LiteralPath $buildDir -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $buildDir | Out-Null

$invocationId = [Guid]::NewGuid().ToString("N")
$tempRoot = [System.IO.Path]::GetTempPath()
$importFile = Join-Path $tempRoot "voodka2-vsenv-$invocationId.cmd"
$driver = Join-Path $tempRoot "voodka2-build-$invocationId.cmd"
$inner = @"
@echo off
call "$devcmd" -arch=x64 -host_arch=x64
if errorlevel 1 exit /b 1
"@
$inner | Set-Content -LiteralPath $importFile -Encoding Ascii

# ---- configure + build via cmd so VsDevCmd env propagates ------------------
$cmakeD = Join-Path $buildDir $Config
New-Item -ItemType Directory -Force -Path $cmakeD | Out-Null

$nasmpath = Join-Path $root "modules\nasm\nasm.exe"
$configureCommand = "cmake -S `"$port`" -B `"$cmakeD`" -G `"$cmakeGenerator`" -A x64 `"-DCMAKE_ASM_NASM_COMPILER=$nasmpath`""
if ($pythonExecutable) {
    $configureCommand += " `"-DPython3_EXECUTABLE=$pythonExecutable`""
}
$buildTarget = switch ($Area) {
    "All" { $null }
    "Engine" { "voodka_area_engine" }
    "Exact" { "voodka_area_exact" }
    "Reference" { "voodka_area_reference" }
    "Viewers" { "voodka_area_viewers" }
    "Toolset" { "voodka_area_toolset" }
    "Validation" { "voodka_area_validation" }
}
$buildCommand = "cmake --build `"$cmakeD`" --config $Config"
if ($buildTarget) {
    $buildCommand += " --target $buildTarget"
}
$buildCommand += " --parallel"

$scriptLines = @(
    "call `"$importFile`""
    'if errorlevel 1 exit /b 1'
    "set `"NASM=$nasmpath`""
    $configureCommand
    'if errorlevel 1 exit /b 1'
    $buildCommand
    'if errorlevel 1 exit /b 1'
)
if ($Test) {
    switch ($effectiveTestSuite) {
        "Unit" {
            if ($Area -eq "Validation") {
                $scriptLines += "ctest --test-dir `"$cmakeD`" -C $Config --output-on-failure --label-regex `"^unit$`" --label-regex `"^area-validation$`""
            } else {
                $scriptLines += "ctest --test-dir `"$cmakeD`" -C $Config --output-on-failure --label-regex `"^unit$`""
            }
        }
        "Integration" {
            $scriptLines += "ctest --test-dir `"$cmakeD`" -C $Config --output-on-failure --label-regex `"^integration$`""
        }
        "All" {
            $scriptLines += "ctest --test-dir `"$cmakeD`" -C $Config --output-on-failure"
        }
        "Viewers" {
            $scriptLines += "ctest --test-dir `"$cmakeD`" -C $Config --output-on-failure --label-regex `"^area-viewers$`""
        }
    }
    $scriptLines += 'if errorlevel 1 exit /b 1'
}
$scriptLines | Set-Content -LiteralPath $driver -Encoding Ascii
try {
    & $EXE_PATH /d /c $driver
    $buildExitCode = $LASTEXITCODE
}
finally {
    Remove-Item -LiteralPath $driver -Force -ErrorAction SilentlyContinue
    Remove-Item -LiteralPath $importFile -Force -ErrorAction SilentlyContinue
}
exit $buildExitCode
