# build.ps1 - reproducible VS2022/VS2026 x64 build for the VOODKA Windows port.
#
# Locates a Visual Studio installation that carries the x64 VC++ toolset,
# prefers 2022 but accepts 2026, imports its x64 dev environment via
# VsDevCmd.bat, then configures and builds with CMake using a generator that
# matches the chosen instance and the vendored NASM. The C++ compiler is needed
# only for host tools and the non-shipped reference oracle; VOODKA.exe itself
# is a no-CRT native image with a small embedded XZ decoder. No external
# package manager or DOS toolchain is required.
#
# Usage:
#   .\build.ps1                # configure + build Debug
#   .\build.ps1 -Config Release
#   .\build.ps1 -Clean
#   .\build.ps1 -Test                       # portable unit suite
#   .\build.ps1 -Test -TestSuite Integration # runtime/filesystem integration suite
#   .\build.ps1 -Test -TestSuite All         # complete local matrix

param(
    [ValidateSet("Debug", "Release")]
    [string]$Config = "Debug",
    [switch]$Clean,
    [switch]$Test,
    [ValidateSet("Unit", "Integration", "All")]
    [string]$TestSuite = "Unit",
    # Compatibility alias for callers of the former hardware-exclusion mode.
    [switch]$CiSafeTests
)

$ErrorActionPreference = "Stop"

# Capture Python before VsDevCmd replaces PATH. The compressor uses only
# Python's standard-library LZMA2 encoder; Python is build-time only.
$pythonExecutable = (Get-Command python.exe -ErrorAction SilentlyContinue).Source
if (-not $pythonExecutable) {
    throw "Python 3 is required to generate the deterministic compressed payload."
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
    if ($TestSuite -ne "Unit") {
        throw "-CiSafeTests is an alias for -TestSuite Unit and cannot be combined with another test suite."
    }
    Write-Warning "-CiSafeTests is deprecated; the default -TestSuite Unit is now the portable unit suite."
}
# Repo root derived from this script's location (port/build.ps1 -> repo root);
# keeps the build relocatable across machines/checkouts.
$root = Split-Path -Parent $PSScriptRoot
$port = Join-Path $root "port"
$buildDir = Join-Path $port "build"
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
$importFile = Join-Path $port "build_vs_env.cmd"
New-Item -ItemType Directory -Force -Path $buildDir | Out-Null
$inner = @"
@echo off
call "$devcmd" -arch=x64 -host_arch=x64
if errorlevel 1 exit /b 1
"@
$inner | Set-Content -LiteralPath $importFile -Encoding Ascii

if ($Clean -and (Test-Path $buildDir)) {
    Remove-Item -LiteralPath $buildDir -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $buildDir | Out-Null

# ---- configure + build via cmd so VsDevCmd env propagates ------------------
$cmakeD = Join-Path $buildDir $Config
New-Item -ItemType Directory -Force -Path $cmakeD | Out-Null

$nasmpath = Join-Path $root "modules\nasm\nasm.exe"

$scriptLines = @(
    "call `"$importFile`""
    'if errorlevel 1 exit /b 1'
    "set `"NASM=$nasmpath`""
    "cmake -S `"$port`" -B `"$cmakeD`" -G `"$cmakeGenerator`" -A x64 `"-DCMAKE_ASM_NASM_COMPILER=$nasmpath`" `"-DPython3_EXECUTABLE=$pythonExecutable`""
    'if errorlevel 1 exit /b 1'
    "cmake --build `"$cmakeD`" --config $Config --parallel"
    'if errorlevel 1 exit /b 1'
)
if ($Test) {
    switch ($TestSuite) {
        "Unit" {
            $scriptLines += "ctest --test-dir `"$cmakeD`" -C $Config --output-on-failure --label-regex `"^unit$`""
        }
        "Integration" {
            $scriptLines += "ctest --test-dir `"$cmakeD`" -C $Config --output-on-failure --label-regex `"^integration$`""
        }
        "All" {
            $scriptLines += "ctest --test-dir `"$cmakeD`" -C $Config --output-on-failure"
        }
    }
    $scriptLines += 'if errorlevel 1 exit /b 1'
}
$driver = Join-Path $buildDir "run_build.cmd"
$scriptLines | Set-Content -LiteralPath $driver -Encoding Ascii
& $EXE_PATH /d /c $driver
exit $LASTEXITCODE
