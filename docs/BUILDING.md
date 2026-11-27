# Building & running the VOODKA Windows port

`VOODKA.exe` is a native x64 image with a custom NASM entry point, an embedded
XZ/LZMA2 decoder, and a freestanding Engine C++ window service behind a C ABI.
The shipped image has no CRT or C++ runtime dependency.
`VOODKA_REFERENCE.exe` and the host tools remain separate C++ validation
programs so the port can continue to be compared against the original
behavior. Nothing in that reference graph is required at runtime by the demo.

## Prerequisites

| Requirement | Notes |
|---|---|
| Windows 10/11 x64 | the only supported target |
| Visual Studio 2022 (Build Tools suffice) | 2026 also accepted; `build.ps1` prefers 2022 and picks a matching CMake generator |
| CMake >= 3.24 | on PATH |
| PowerShell 7+ | for `build.ps1` |
| Python 3 | Required for payload-consuming areas (All/Exact/Reference/Validation); standard-library compressor generates the deterministic payload |
| NASM | **vendored** in `modules/` - the production demo core/platform is NASM |
| libxmp | **vendored** in `modules/` - reference/oracle tooling only; never linked into `VOODKA.exe` |

No package manager or DOS toolchain is required. The Windows SDK is supplied
with the supported Visual Studio installation; no separate graphics or audio
SDK is used.

## Build

```powershell
cd port
.\build.ps1 -Config Release          # configure + build
.\build.ps1 -Config Release -Test    # build + run the portable unit suite
.\build.ps1 -Config Release -Test -TestSuite Integration # runtime suite
.\build.ps1 -Config Release -Test -TestSuite All # complete local matrix
.\build.ps1 -Clean                   # remove local build/evidence tree (guarded)
```

Area profiles build named target closures from the shared CMake configure:

```powershell
.\build.ps1 -Config Release -Area Engine
.\build.ps1 -Config Release -Area Exact
.\build.ps1 -Config Release -Area Reference
.\build.ps1 -Config Release -Area Viewers -Test
.\build.ps1 -Config Release -Area Toolset
.\build.ps1 -Config Release -Area Validation -Test
```

`All`, `Exact`, `Reference`, and `Validation` require Python 3 to compress the
canonical archive and music payload embedded in the products. `Engine`,
`Viewers`, and `Toolset` configure and build without Python. Python-backed
CTest checks are omitted when no interpreter is available. `All` preserves the
full developer build by omitting CMake's `--target` option. Other areas map to
`voodka_area_engine`, `voodka_area_exact`,
`voodka_area_reference`, `voodka_area_viewers`, `voodka_area_toolset`, or
`voodka_area_validation`. Product dependencies and required code generators
are built through their declared dependency edges.
`-Test` defaults to Unit for `All` and `Validation`, and to the three viewer
checks for `Viewers`. Integration and full-matrix CTest runs require `-Area
All` because they launch both products and exercise cross-area dependencies.
CTest also exposes `area-validation` and `area-viewers` ownership labels. The
Validation profile intersects its Unit label with `area-validation`; the
Viewers profile selects `area-viewers`. These labels are orthogonal to Unit,
Integration, desktop, D3D11, WASAPI, parity, and performance labels. Raw CTest
without filters still runs every registered test, including
`presentation.layout`.

`-Clean` removes all of `port/build/`, including ignored captures, reports, and
packages. The script checks registered Git worktrees first and refuses without
changing files if any worktree is nested there. With an existing build tree,
this preflight requires Git on `PATH`; ordinary builds and tests do not.

### Current CMake ownership targets

The native build exposes source-owned Engine, Demo, and Toolset archives:

| Target | Current owner |
|---|---|
| `voodka_engine_core` | OS-independent NASM audio runtime primitives plus reusable fixed-point transform, visibility/depth-sort, bounded vertex-normal, and integer-square-root kernels with C/NASM contracts. |
| `voodka_engine_render` | OS-independent indexed textured-triangle rasterizer; consumes borrowed render-frame width, height, and pitch, with Engine worker-owned scratch. |
| `voodka_engine_win32` | Win32 audio runtime state/coordinator, producer, WASAPI worker, synchronization/seek transactions, title/file services, and D3D11 indexed presenter; links Engine.Core and Windows libraries. |
| `voodka_engine_platform_settings_win32` | Versioned process-local settings ABI for preferred graphics/audio devices, presentation layout/filter, monitor, resolution, and display mode. Product startup configures it before Engine initialization. |
| `voodka_engine_window_win32` | Freestanding C++ Win32 class/HWND lifecycle and message-dispatch service behind a versioned C ABI; no Demo or runtime imports. Linked through Engine.Win32 by exact and reference products. |
| `voodka_engine_audio_stream_win32` | Versioned callback-driven S16 stereo WASAPI stream for C++ reference hosts; owns COM/endpoint/thread lifetime, endpoint PCM/float conversion, and device counters. The shipped exact product does not link this target. |
| `voodka_demo_voodka` | 63 configured source entries for P1-P8 and shared scene code, Demo audio/window-event compatibility adapters, exact EOS/Win32 compatibility, content startup, and legacy geometry adapters. |
| `voodka_demo_reference` | 24 C++ reference host, libxmp (`demo/voodka/reference/audio_libxmp.cpp`), enhanced-renderer, and scene-policy source entries; private libxmp dependency. The product root links the Engine PCM stream separately. |
| `VOODKA`, `VOODKA_REFERENCE` | Product composition roots that link the Engine/Demo archives with their exact or reference bridge sources. |
| `voodka_runtime_test_support` | Test-only interface for cross-subsystem probes; not linked by either product. |

The area targets are `voodka_area_engine`, `voodka_area_exact`,
`voodka_area_reference`, `voodka_area_viewers`, `voodka_area_toolset`, and
`voodka_area_validation`. Engine builds may build `d3d11_shader_compile` as a
required shader-generation tool; it is a build-time prerequisite and is not
linked into Engine. These are build closures in one Windows x64 CMake project;
they do not configure as separate standalone projects. Exact and Reference are
product closures built on Engine and Demo.

### CMake module ownership

| CMake file | Responsibility |
|---|---|
| `port/CMakeLists.txt` | Single configure root; generated assets, test registration, tool targets, and named area closures. |
| `port/engine/CMakeLists.txt` | Engine library source membership and Engine dependencies. |
| `port/demo/CMakeLists.txt` | Exact Demo assembly library and Demo object materializer source membership. |
| `port/platform/CMakeLists.txt` | Exact and Reference product composition roots, native startup configuration dialog, and reference host sources. |
| `port/tools/validate/CMakeLists.txt` | Test-only Engine/Demo aggregate support; neither product links it. |

The configured target/source/test inventory is generated in
[`ENGINE_DEMO_TOOLSET_INVENTORY.md`](ENGINE_DEMO_TOOLSET_INVENTORY.md). The
target boundaries and dependency direction are explained in the
[architecture plan](ENGINE_DEMO_TOOLSET_ARCHITECTURE.md).

The script locates VS via `vswhere`, imports the x64 dev environment, then
configures with a CMake generator that **matches the detected Visual Studio
major version** (`Visual Studio 17 2022` for v17, `Visual Studio 18 2026` for
v18), x64, with the vendored NASM, and builds in parallel. The generator is
derived rather than hardcoded because a mismatch fails with `MSB8020` (a
v17 generator on a v18-only machine looks for the missing v143 toolset).
Repo paths are derived from the script location, so the checkout is
relocatable.

> **Gotcha:** if you ever run `cmake -B` by hand, pass
> `-DCMAKE_ASM_NASM_COMPILER=<repo>/modules/nasm/nasm.exe`. A system NASM
> 3.x silently miscompiles `[rel X]` high-VA references (see
> docs/PORTING_NOTES.md).

## Outputs (`port/build/<Config>/bin/<Config>/`)

```
VOODKA.exe          the complete demo (NASM x64 + minimal no-CRT XZ decoder)
VOODKA_REFERENCE.exe non-shipped C++/libxmp behavioral-oracle build
win32_runtime_probe.exe standalone no-CRT assembly Win32/thread validation probe
VIRTUAL.exe         the standalone VR-engine test viewer (Esc quits; --check loads+exits)
asset_viewer.exe   the V3D/V3M asset viewer (loads all 9 3D models from data/vodka.dat)
asset_viewer_selftest.exe  parse-only validation (CTest v3d.viewer_parse)
vr_world_loop_selftest.exe P2/P5 profile, visibility, stable-sort, and draw-trace cross-check (CTest vr_world_loop.crosscheck)
renderer_contract_layout_selftest.exe checks Engine and Demo C/NASM render sizes, field offsets, and shared IDs (CTest renderer_contract.layout)
data/               staged runtime assets required by reference/viewer tools
embedded_payload_check.exe  verifies one compressed payload and exact decoded bytes
*_selftest.exe      cross-check test binaries + tools
audio_oracle.exe    libxmp module/timing/PCM oracle for Phase 2 validation
audio_mod_parse_probe.exe  NASM-vs-libxmp module parser cross-check
audio_mod_trace_probe.exe  NASM-vs-libxmp tracker timing cross-check
audio_mod_event_probe.exe  NASM-vs-libxmp packed event cross-check
audio_mod_voice_probe.exe  NASM-vs-libxmp row voice identity cross-check
audio_mod_tick_probe.exe   NASM-vs-libxmp per-tick effect/state cross-check
audio_mod_mixer_probe.exe  native assembly PCM mixer vs libxmp tick-stream cross-check
audio_mod_stream_probe.exe  continuous bounded assembly mixer history gate
audio_live_tracker_probe.exe  persistent assembly tracker state equivalence gate
audio_live_ring_probe.exe  concurrent bounded live PCM/ModPos ring gate
audio_wasapi_asm_probe.exe assembly-owned COM/WASAPI endpoint and buffer gate
audio_thread_asm_probe.exe assembly-owned WASAPI worker-thread lifecycle gate
audio_pcm_thread_probe.exe native PCM handoff into the assembly worker
audio_live_wasapi_probe.exe live ring-to-assembly-WASAPI handoff gate
audio_live_wasapi_probe.exe --control pause/resume command-protocol gate
audio_live_wasapi_probe.exe --seek coordinated tracker/mixer seek gate
audio_live_wasapi_probe.exe --stress repeated live-seek/teardown stress gate
audio_live_wasapi_probe.exe --longrun sustained 15-second live handoff gate
```

Generated build artifacts are in `port/build/<Config>/data/` and
`port/build/<Config>/generated/`. The world archive is copied beside VIRTUAL and
the asset viewer; the canonical `vodka.dat` is copied beside the reference
executable and asset viewer. The shipped `VOODKA.exe` remains self-contained.

`VOODKA.exe` is self-contained: its image contains one deterministic VPK1
container with two XZ/LZMA2 streams. Startup decodes those streams directly
into the final archive arena allocation and soundtrack buffer; the resulting
`vodka.dat` and `amnezja2.mod` bytes are verified against the canonical inputs.
Production runtime loading does not probe the filesystem for either payload.
The loose archive lives at `port/build/<Config>/data/vodka.dat`; the module is
the canonical `music/amnezja2.mod`. They remain build/validation inputs. For the playable
release bundle, use `port\package_release.ps1`; the standalone VIRTUAL viewer
remains a development/validation tool and is not included in the demo release.

## Tagged release workflow

The canonical release tag is `voodka-port-v<major>.<minor>.<patch>`, for
example `voodka-port-v1.1.0`. Pushing such a tag starts
`.github/workflows/release.yml` on a Windows x64 runner. The workflow performs
a clean Release build, runs only the portable unit suite, validates the
no-CRT production PE/import/source contracts, and creates and validates the
one-executable release ZIP. Packaging uses `-SkipHardwareSmoke`; hosted runners
are not treated as a graphics/audio validation host and do not qualify a
D3D11 device, WASAPI endpoint, interactive window, or full playback.

### Unit and integration suites

CTest has two explicit, non-overlapping suite labels. The default `build.ps1
-Test` command is the unit suite; integration tests are still built, but are
not accidentally run by the release gate.

| Suite | Contents | Environment contract |
|---|---|---|
| `unit` | deterministic raster/math/parser checks plus ABI tests using in-process fakes and read-only build-object audits | no runtime archives, windows, GPU, audio endpoint, or wall-clock pacing |
| `integration` | archive/provenance checks, libxmp comparisons, Win32 sinks/threads, D3D11, WASAPI, asset loading, and production playback | Windows runtime; selected tests additionally require source/reference files, a desktop, D3D11/GPU, or a default WASAPI render endpoint |

The ABI tests that remain in `unit` deliberately replace platform callbacks
with C/C++ fakes and exercise only the assembly contract. Tests that call a
real Win32 service, read a repository/runtime file, create a worker, activate
graphics/audio, or launch the demo are integration tests. No coverage was
deleted; the integration labels preserve those checks for capable hosts.

Run the suites explicitly:

```powershell
.\port\build.ps1 -Config Release -Test -TestSuite Unit
.\port\build.ps1 -Config Release -Test -TestSuite Integration
.\port\build.ps1 -Config Release -Test -TestSuite All
```

After a build, the equivalent CTest filters are:

```powershell
ctest --test-dir port\build\Release -C Release --output-on-failure -L "^unit$"
ctest --test-dir port\build\Release -C Release --output-on-failure -L "^integration$"
```

The generated Visual Studio project also exposes `voodka_unit_tests`,
`voodka_integration_tests`, and `voodka_all_tests` targets. Build the
configuration first, then invoke the desired target from the IDE or with
`cmake --build`. An unfiltered `ctest` remains the complete local matrix.

The integration suite is the manual/validation workflow for this repository;
it is intentionally not part of tagged release CI. Run it on a Windows host
with the relevant resources before claiming hardware or playback coverage:

```powershell
.\port\build.ps1 -Config Release -Test -TestSuite Integration
.\port\verify_production.ps1 -Config Release -RunTests -TestSuite Integration -PackageRun -FullRun
```

The `requires-d3d11`, `requires-wasapi`, and `requires-desktop` labels remain
as capability annotations inside the integration suite:

| Capability label | Boundary exercised | Requirement |
|---|---|---|
| `requires-d3d11` | D3D11 probes and real `VOODKA` scene tests | working D3D11 device, swap chain, GPU readback, and window |
| `requires-wasapi` | WASAPI probes, live ring tests, and audio scene tests | default Windows render endpoint and usable device clock |
| `requires-desktop` | real HWND/message-pump and scene tests | interactive Windows desktop/window station |

These labels explain an integration failure; they are not a way to turn a
legitimate unit failure into a pass.

`verify_production.ps1 -SkipHardwareRuns` performs the static PE/source/import
audit used by hosted CI and refuses to combine that mode with `-PackageRun` or
`-FullRun`, so a skipped hardware gate cannot be mistaken for a passing
playback validation.

`pal.repro` is provenance-sensitive rather than hardware-sensitive: it
re-extracts palettes from the original DOS OMF `.OBJ` files. Those generated
objects are intentionally not part of the normal checkout. If they are
absent, CTest reports `pal.repro` as skipped with an explicit diagnostic; on a
provenance-enabled validation host, the same test runs and fails on any
byte-level mismatch.

The local packaging command is equivalent to the CI packaging step:

```powershell
.\port\package_release.ps1 -Config Release -Version voodka-port-v1.2.0
```

The normal packaging command also runs an isolated packaged P4 smoke with a
visible window; the D3D11 presenter requires a visible HWND on the supported
validation desktop, and hidden-window shutdown has faulted after the scene.
The packager reads the ZIP directly and verifies its exact single-entry layout,
uncompressed executable size, and SHA-256 against the validated executable.
Hosted CI passes `-SkipHardwareSmoke`: it still validates the exact
executable-only file set, ZIP entry and hash, the single compressed payload,
and byte-exact decoded assets, but does not claim to validate a real packaged
D3D11/WASAPI session. Run the command without that switch on a hardware-capable
validation host.

The resulting archive is named `VOODKA-voodka-port-v1.2.0.zip` and contains:

```text
VOODKA-voodka-port-v1.2.0/
  VOODKA.exe
```

`VOODKA.exe` is the only repository-owned file in the release bundle. Windows
system libraries such as Win32,
COM, D3D11, DXGI, and WASAPI are supplied by the supported Windows platform;
the shipped executable does not intentionally depend on the C/C++ runtime,
STL, exception runtime, or libxmp. The packaging script starts the executable-only
P4 scene with the package as its working directory, checks the exact file set,
and expands the final ZIP again to verify that the archive preserves the same
self-contained layout. Development tools, reference binaries, source trees,
and test executables are not included.

For a release audit on the build host or on a Windows 11 validation machine,
run the PE/source/import checks and the live P4 smoke with:

```powershell
.\port\verify_production.ps1 -Config Release
.\port\verify_production.ps1 -Config Release -RunTests -TestSuite Integration -PackageRun -FullRun
```

The verifier also checks the x64/PE32+ GUI image contract, native entry,
ASLR, high-entropy VA, NX compatibility, and forbidden runtime imports. The
second command runs the integration CTest suite, the live P4 gate, and the complete
production playback from an isolated package containing only `VOODKA.exe`; it
records an A/V timeline under
`port/build/`, verifies frame/audio monotonicity and terminal ModPos `0x2803`,
repeats the packaged P4 smoke three times, then cleans up the temporary package.

The exact and reference products use the shared Engine provider in
`engine/platform/win32/engine_window_win32.cpp` for class registration,
monitor-aware geometry, HWND creation/destruction, WndProc translation, and
message dispatch. Exact host code and `app.cpp` retain product configuration;
the Demo callback adapter translates key/pause/quit events into existing Demo
policy. Production raw
command-line acquisition, module-handle acquisition, DPI setup, and direct
`/ENTRY` startup are implemented in `platform/voodka_product_entry.asm`;
that composition root binds `DemoStart32` and passes it to generic host code
through the `VoodkaDemoEntryFn` callback declared in `platform/demo_entry.h`;
the shipped image does not use CRT/STL initialization. Production raw command
line storage remains in the host/mode assembly. Engine owns the low-level file,
log-sink, and generic exception-filter services in
`engine/platform/win32/engine_file_writer.asm`,
`engine_log_sink_win32.asm`, and `engine_crash_filter_win32.asm`. The exact Demo
adapters in `demo/voodka/compatibility/demo_logging_win32.asm` and
`demo_crash_report.asm` select `voodka.log`, keep the session/crash formatting,
and return the existing exception disposition. Demo.Reference uses
`demo_logging_reference.cpp` and `demo_crash_report_reference.cpp`; it supplies
the same sidecar name and keeps its C++ formatter. The shared C++ `logInit`
accepts a UTF-16 basename and owns no product filename or startup banner.
Toolset VIRTUAL selects `virtual.log`, keeping its output separate when it runs
beside the demo executables. `engine_input_win32.cpp` owns the
generic Escape polling and automation workers; Demo adapters in
`demo_input_state.asm`, `demo_pause_policy.asm`, and
`demo_automation_policy.asm` retain key mapping and response policy. The generic
window, input-worker, file, log-sink, and exception-filter services have Engine
ownership. Crash callbacks use nonblocking sink access only while no sink
operation is active; if a fault occurs during file I/O, crash writes and the
final flush are skipped to avoid reentering the faulting operation.
Production arena, archive loading, Demo log formatting, progress, crash-trace,
fixed-point float, timeline record formatting, application bridge adapters,
and process entry remain NASM-owned. `VOODKA.exe` is linked with `/ENTRY` and
`/NODEFAULTLIB`; custom-entry startup is covered by the production-entry
smoke gate. The Engine window object in the production graph introduces no CRT
or C++ runtime imports; `verify_production.ps1` checks the shipped closure.

## Running

```
VOODKA.exe                     startup settings dialog, then full demo (all eight scenes)
VOODKA.exe --configure        force settings dialog before a command-line run
VOODKA.exe --no-startup-dialog skip dialog for automation/diagnostics
VOODKA.exe --fullscreen-1920x1080
                                borderless monitor output; centered integer scale
VOODKA.exe --scene <slug>      canonical scene selector (for example, gratki-woda)
VOODKA.exe --part N             historical numeric scene selector alias (1..8)
VOODKA.exe --modpos N          start at ModPos N  ((order<<8)|row)
VOODKA.exe --order N           start at order N
VOODKA.exe --ms N              start N milliseconds into the module
VOODKA.exe --music <file>      override the module path
VOODKA.exe --asm-audio          historical alias for the default assembly player
VOODKA_REFERENCE.exe --libxmp-audio  non-shipped C++/libxmp oracle path
VOODKA_REFERENCE.exe --libxmp-audio --renderer=enhanced
                                enhanced tiled geometry for P1/P2/P3/P4/P5/P8; P6/P7 keep indexed effects
VOODKA_REFERENCE.exe --libxmp-audio --renderer=enhanced --enhanced-output=rgba
                                RGBA output; P6/P7 enter through the compatibility handoff
VOODKA.exe --libxmp-audio       rejected: production has no libxmp path
VOODKA.exe --record <dir>      dump every frame (320x200 index + palette)
                                plus frames.meta (VPMD v2: VBL frame + scene ModPos)
VOODKA_REFERENCE.exe --record <dir>
                                same frames.raw plus a per-presentation frames.csv sidecar
VOODKA_REFERENCE.exe --timeline-replay <file> --timeline-replay-fast
                                replay a saved VBL ModPos trace without QPC pacing
VOODKA_REFERENCE.exe --record-from-modpos N --record-through-modpos N
                                limit recording to a ModPos window
VOODKA_REFERENCE.exe --record-exit-through-modpos
                                quit after the selected window (capture harness)
VOODKA.exe --diag <dir>        GPU readback diagnostics
VOODKA.exe --timeline <file>   per-frame QPC/ModPos/audio-clock witness
VOODKA.exe --audiocheck [sec]  audio subsystem self-check (default 20 s)
VOODKA.exe --selftest          render the built-in test pattern
Space                          pause/resume (freezes retrace + audio)
Esc                            quit immediately from any scene/loading state
```

The native dialog configures renderer, window/fullscreen mode, monitor,
rendering GPU, audio endpoint, resolution, pixel aspect, scale mode, and
nearest/bilinear filtering. Choices are saved in
`%LOCALAPPDATA%\Absence\VOODKA\settings.ini`. Existing invocations with
arguments skip the dialog to preserve automation; `--configure` forces it.
The Classic choice keeps the exact indexed renderer; Enhanced launches the
reference product. See [`STARTUP_CONFIGURATION.md`](STARTUP_CONFIGURATION.md)
for defaults, fallback behavior, ownership, and hardware-validation limits.

The default presentation remains the 1280×800 window. The explicit
`--fullscreen-1920x1080` option uses a borderless primary-monitor window; on a
1920×1080 display it presents the 320×200 image at integer 5× scale (1600×1000)
with centered pure-black bars. The presenter chooses the largest integer scale
for other monitor sizes, so the image keeps its aspect ratio and sharp pixels.

`frames2img.exe` converts a `--record` `frames.raw` into PNG stills.
The production `frames.meta` sidecar begins with the 8-byte `VPMD` version-2
header and has one 12-byte little-endian record per raw frame: `uint64` VBL
frame number followed by `uint32` last scene-requested ModPos.
`port\tools\validate\filter_capture.ps1` replays the complete checked-in P2/P5
VBL traces, captures exact and enhanced outputs, verifies the exact baseline
anchors, and compares repeated frame, palette, VBL, and ModPos checksums. Its
output directory must be new or empty; see
[ENHANCED_RENDERER.md](ENHANCED_RENDERER.md#deterministic-p2p5-capture-oracle)
for the command and CSV field meanings. These replay and filtered-record options
exist only in `VOODKA_REFERENCE.exe`; the shipped `VOODKA.exe` capture format is
unchanged.

The enhanced-renderer unit test includes the deterministic synthetic filtering
oracle. For optional CSV quality metrics, supersampled-reference captures, and
serial p50/p95 timings, run `enhanced_renderer_selftest.exe --serial
--quality-report <new-or-empty-directory>`. The report emits `frames.raw`
compatible pattern captures and an eight-phase motion sequence; convert selected
frames with `frames2img.exe`. See
[ENHANCED_RENDERER.md](ENHANCED_RENDERER.md#synthetic-filter-quality-oracle)
for the output order, metric definitions, command example, and measured snapshot.

## Tests

```powershell
ctest --test-dir port\build\Release -C Release --output-on-failure -L "^unit$"
```

The command above runs the portable unit suite. It contains
NASM-vs-C++ cross-checks (engine, CPU rasterizer, VR pipeline, swiatynia city
(P2) algorithms, toonel, palette), enhanced-renderer raster/filter/quality and
all-scene frame-adapter checks, the exact indexed-frame/palette baseline
integrity fixture, versioned render-contract C/NASM layout checks,
deterministic P4 raster and shared P3/P4/P8 scanline-setup checks, and
geometry SIMD and perspective candidate probes, and ABI/bridge checks backed
by in-process fakes. It does not open a window,
activate D3D11/WASAPI, or launch a demo executable; some cases exercise worker
pool code.

The `render.assembly_p4_fullframe` integration test explicitly selects
`--renderer=exact` for its C++ reference capture, so it compares the shipped
exact production rasterizer with the exact reference model after the enhanced
renderer became the default.

The configured Release matrix registers 170 tests: 76 unit tests, 93
integration tests, and one suite-unclassified layout test. The latest
architecture-migration validation results are recorded in
[`ENGINE_DEMO_TOOLSET_ARCHITECTURE.md`](ENGINE_DEMO_TOOLSET_ARCHITECTURE.md);
do not reuse counts from earlier snapshots after the test registry changes.
`pal.repro` requires archival P3/P4/P8 OMF inputs that are absent from this
checkout and reports an explicit skip. The Engine C++ D3D11 provider has a
direct live probe
(`engine.d3d11_presenter_live`) with two output sizes and full indexed/RGBA
readback checks; the reference assembly presenter is covered by separate P1-P8
scene smokes. CMake configuration is Python-optional; the
Python-driven checks are omitted when no interpreter is available.
Payload-consuming build areas still require Python for compression.
The opt-in renderer performance tests are not part of these counts; enabling
`VOODKA_REGISTER_PERFORMANCE_TESTS` adds four tests under the `performance`
label, outside both default suites.
Run the integration suite with
`-TestSuite Integration`; it contains the external/runtime checks below and is
expected to need a validation host:

```powershell
ctest --test-dir port\build\Release -C Release --output-on-failure -L "^integration$"
ctest --test-dir port\build\Release -C Release --output-on-failure # unit + integration
```

### Renderer acceptance labels

Acceptance labels are orthogonal to the `unit` and `integration` suites. Run
only the evidence class needed for a change; each label proves only its listed
tests. The coverage boundaries and current scene-level gaps are in
[`RENDERER_ARCHITECTURE.md`](RENDERER_ARCHITECTURE.md#acceptance-labels-and-evidence-boundaries).

```powershell
ctest --test-dir port\build\Release -C Release --output-on-failure -L "^math-kernel-equality$"
ctest --test-dir port\build\Release -C Release --output-on-failure -L "^indexed-frame-equality$"
ctest --test-dir port\build\Release -C Release --output-on-failure -L "^palette-timing-equality$"
ctest --test-dir port\build\Release -C Release --output-on-failure -L "^enhanced-visual-quality$"
ctest --test-dir port\build\Release -C Release --output-on-failure -L "^runtime-stability$"
```

Register and run the host-sensitive benchmarks separately. Reconfigure the
existing CMake build directory with `-DVOODKA_REGISTER_PERFORMANCE_TESTS=ON`,
build `cpu_renderer_bench`, `enhanced_renderer_bench`, `water_pass_bench`,
`water_enhanced_bench`, and
`vr_world_loop_selftest`, then run:

```powershell
ctest --test-dir port\build\Release -C Release --output-on-failure -L "^performance$"
```

The CPU benchmark is skipped when AVX2 or Windows YMM state is unavailable.
It reports host, CPU, logical processors, build, QPC frequency, renderer-kernel
mode, and disabled audio, then performs two alternating warmup pairs and seven
alternating scalar/AVX2 sample pairs. Median and MAD are reported; byte-exact
preflight and post-sample comparisons gate transform, visibility, and P7-mix
results.

`vr_world_loop_selftest --benchmark` reports P2/P5 profile traversal cost in
trace mode using the real world tables; it includes visibility, sorting, and
dispatch checks but excludes object preparation, face drawing, and
rasterization. Before timing, it runs independent legacy and P2/P5 profile
cross-checks. It reports host, build, 64 warmup iterations, seven measurement
batches, median/MAD, and a repeatable trace checksum. There is only one
implementation under measurement, so its batches are unpaired and it reports no
relative speedup.

`water_pass_bench` records host, CPU, logical processors, build, QPC frequency,
backend (`scalar-cpp-model`), disabled audio, warmup and sample counts, and the
source-order pass sequence for P2/P5/P7. It models the exact loop bounds and
arithmetic of the existing copy/draw/recurrence, mirror/draw/recurrence, and
mix/draw/recurrence passes, resets deterministic state before each sample, and
checks repeated output hashes. It reports median and p95 per pass; `--trace`
also prints all per-sample times. There is no automatic speedup threshold, and
it is not an instrumented production kernel.

`enhanced_renderer_bench` records CPU, logical processors, build, color
space, QPC, renderer/audio mode, warmup, sampling protocol, output validation,
and uncertainty in its mode-specific headers and result rows. The default
worker comparison uses nine alternating paired batches, MAD, and matching
pixel checksums. The tile sweep uses five paired batches and byte-exact pixel,
checksum, and work checks. The output-mode sweep uses five sequential samples
per mode, MAD, and stable per-mode checksums; output formats are not expected
to have equal checksums. The AA mode sweep uses three order-balanced blocks,
reports per-frame p50/p95 and batch MAD, and requires stable checksums with no
fallback or budget violation.

The `aa_benchmark.ps1` scene matrix writes
`run-metadata.json`, `summary.csv`, and `frames.csv` beside its captures. Its
metadata records the host, build configuration and executable SHA-256, audio
device suppression, selected modes and scenarios, repetitions, and warmup
policy. It validates exact/candidate palette hashes at common VBL/ModPos keys
and repeated index/palette hashes; the different renderers are not required to
produce identical indexed pixels. Runs are sequential rather than interleaved,
so their timing summaries are not paired samples.

Candidate probes such as `geometry.simd_candidates`,
`geometry.perspective_candidates`, and the P4 math/raster checks remain Unit
tests because independent output equality is their acceptance contract. Any
timings they print are diagnostic only. `compress_assets.py --benchmark` is a
codec-size/decoder-footprint comparison, not a runtime performance claim.
Benchmark completion has no automatic speedup threshold; retain the report and
compare equivalent workloads, build types, and hosts before making a
performance claim. Scene smoke tests retain their `runtime-stability` label
only.

Integration coverage includes archive/provenance checks such as
`vodka.golden_hash` (repacked archive SHA-256 == the canonical archive),
`embedded.payload` (one compressed container, no raw duplicate, and exact XZ
decode), and `v3d.crosscheck` (real .V3D/.V3M decode via
the ported loader), `tablica3.crosscheck` (generated NASM tables vs original
TASM text), `pal.integrity` + `pal.repro` (palette copies + optional
OBJ-extraction reproducibility), `build.addr32` (COFF relocation hygiene),
`virtual.world_golden` + `virtual.load` (the viewer's archive is
byte-identical to the original and decodes), and `v3d.viewer_parse` (the
asset viewer's parser vs all 27 original 3D assets: 9 archive V3D/V3M
headers, all 16 CODE/DATAS mesh pair counts, 2 VIRTUAL world objects).
`render.enhanced_p1_scene` through `render.enhanced_p8_scene` start each scene
through the enhanced reference path with RGBA output and a 2.5-second
auto-close. These are per-scene startup/presentation smoke checks; they do not
replace a full-timeline transition run.
`audio.oracle` inventories `amnezja2.mod` and records the current libxmp
44.1 kHz stereo PCM and row-transition baseline for the dedicated assembly
player. `audio.mod_parse` verifies that the native NASM module parser matches
libxmp on the module layout, samples, orders, patterns, events, and effects.
`audio.mod_trace` compares every NASM row transition and timing field with the
libxmp replay trace. `audio.mod_events` compares all packed MOD events, and
`audio.mod_voices` compares all chronological row-start note/instrument/sample
states against libxmp.
`audio.mod_ticks` compares every per-tick period, pitch bend, voice, volume,
pan, event, and logical sample-position state against libxmp.
`audio.mod_pcm` compares every direct-tick signed-16 stereo sample from the
native x64 assembly mixer against libxmp; the complete checked-in stream is
11,613,525 frames with FNV-1a `18C7451650A7C772`.
`audio.mod_stream` sends those same native states through 78 irregular bounded
assembly mixer calls while preserving caller-owned anti-click/ramp history;
the complete stream must retain the same PCM hash.
`audio.live_tracker` advances a persistent NASM tracker context one tick at a
time, compares every internal state byte with the offline oracle, verifies
completion, and preserves the PCM hash through the continuous mixer.
`audio.live_ring` runs that live tracker/mixer concurrently against a bounded
assembly SPSC PCM/timeline ring, verifies wrap-around, backpressure, marker
ordering, clean close, and exact PCM/ModPos transfer without underruns.
`audio.controller` validates the NASM ModPos/order-length/elapsed-time queries,
pause/resume pump, Win64 boolean ABI, helper-thread acknowledgement, and
self-check/report success and failure paths.
`audio.lifecycle` validates NASM dedicated-player initialization, fixed record
construction, null/forced-failure rollback, play/stop state publication,
worker teardown ordering, ring closure, and runtime clearing.
`audio.seek_controller` validates the public NASM ModPos/millisecond/order
wrappers, duplicate lower-bound behavior, negative-input rejection, and
status-0/status-2 seek metadata contracts.
`engine.win32_timer` validates Engine clock initialization, monotonic QPC, paced and unpaced frame advancement, phase reset, invalid flags, and cancellation without counter advance. `timer.asm_probe` validates the exact Demo adapter's pacing, pause/input, cancellation response, progress/profiling hooks, and frame-close order. `demo.timer_reference` validates reference paced playback, timeline-fast replay, pause, and cancellation policy. `bridge.timing_audio` separately validates that the EOS
`wait_vbl` adapter returns tick deltas (including first, multi-tick, and zero
progress) without polling audio; ModPos and elapsed-audio values have separate
sampling and units.
`bridge.services` validates the NASM selector table, arena forwarders,
interleaved/planar palette ABI, bounded palette-range updates, present
forwarding, and fixed framebuffer overlay pointers.
`bridge.timing_audio` validates the NASM wait-vbl delta state, separation from
audio polling, last-requested ModPos snapshot, elapsed-audio conversion,
playback controls, and seek forwarding.
`bridge.file` validates NASM archive-name/offset forwarding and preserves
unknown/null-file diagnostic logging. `bridge.input` validates the bounded
128-entry normalized key-map copy. `win32.input_abi` validates the decorated
`vk::` input namespace ABI, worker lifecycle, key transitions, ESC queue, and
quit publication. `bridge.shutdown` validates the ten native
assembly teardown forwarders and their exact coordinator order. `bridge.log`
validates the native variadic bridge with register and stack-passed arguments
through the production formatter and sink.
`win32.pause_abi` validates the decorated `vk::` pause namespace ABI, atomic
state transitions, exact diagnostics, and audio-pump handoff.
`win32.progress_abi` validates the decorated `vk::` progress namespace ABI,
scene thresholds, timeline cadence, elapsed formatting, and transition-only
logging.
`abi.asm_symbols` checks the Engine and Demo declaration-owner headers, locks the
29 legacy service/state names in `demo_compatibility_abi.h`, rejects Demo names
from Engine-owned headers, and rejects duplicate authoritative C declarations.
`abi.header_c` compiles the boundary headers as C; `abi.shared_layout` compares
the Engine.Memory, Demo startup, and P4 raster NASM constants with C
`sizeof`/`offsetof` values.
`abi.demo_compatibility_providers` inspects configured MSVC object symbols and
the exact/reference product linker maps. It requires one definition per Demo
target, verifies the exact product selects the NASM compatibility objects and
the reference product selects the C++ provider, and rejects Engine object
imports of Demo compatibility names. CMake emits `VOODKA-$<CONFIG>.map` and
`VOODKA_REFERENCE-$<CONFIG>.map` under the build directory for this check.
`audio.wasapi_asm_probe` performs the complete 44.1 kHz stereo PCM WASAPI
activation, event, buffer, stop/reset, and COM teardown sequence in NASM; the
C++ executable only validates its fixed-width report.
`audio.thread_asm_probe` creates an assembly-owned worker, runs the event-driven
WASAPI render loop for one second, and verifies priority, wakeups, buffer
service, stop/reset, join, and worker teardown.
`audio.pcm_thread_probe` pre-renders the exact native assembly tracker/mixer PCM,
hands it to that worker through immutable PCM/tick/ModPos arrays, verifies real
device-buffer copies and post-copy timeline snapshots, and repeats the one-
second handoff without involving libxmp.
Python-based tests skip cleanly if no interpreter is found.

## Tools (`port/tools/`)

| Tool | Purpose |
|---|---|
| `vodka_pack` | C++ port of LINKER.PAS; explicit manifest, DANE root, and output arguments produce `<build>/data/vodka.dat` from canonical VODKA.TXT + DANE |
| `compress_assets.py` | explicit archive/module/output/include arguments produce the deterministic VPK1 XZ/LZMA2 payload and size include under `<build>/generated/` |
| `world_pack` | C++ port of WORLD.PAS; WORLD.TXT and its listed V3D files produce `<build>/data/world` |
| `sin_tables` | generates `<build>/generated/sin_tables.asm` (`vkSin`, `sinus`); `toolset.sin_tables_baseline` checks it byte-for-byte against `tools/validate/fixtures/sin_tables_baseline.asm` |
| `d3d11_shader_compile` | compiles the built-in VS/PS sources to the two explicit `.cso` paths requested by CMake under `<build>/generated/` |
| `tabl2nasm` | explicit input/output paths convert TASM TABLICA3 water tables to NASM includes; the output comment records the supplied input path |
| `frames2img` | explicit `frames.raw` and output-directory arguments convert recordings to PNG (dependency-free encoder) |
| `extract_pals.py` | requires `--source-root` and `--output-dir`; recovers compile-time palettes from original OMF OBJs into a caller-selected directory |
| `audit_addr32.py` | COFF relocation hygiene audit (wired as `build.addr32`) |
| `extract_v3d` | explicit archive/output-directory arguments pull the 9 V3D/V3M assets (entries 12-15, 31-35) from `data/vodka.dat` into the asset-viewer build tree |
| `asset_viewer` | D3D11 viewer: flat-shaded/wireframe orbit view of every 3D asset in the original (9 archive V3D/V3M + 16 CODE/DATAS meshes + 2 VIRTUAL world objects) |
| `VIRTUAL` | standalone Toolset viewer; loads the generated WORLD archive and checks every object using Engine.Assets V3D views |
| `asset_viewer_selftest` | parse-only validation of all 27 assets (CTest `v3d.viewer_parse`) |
| `engine_selftest` | Engine math plus Demo legacy geometry adapter cross-checks using the Toolset ABI shim (CTest `engine.crosscheck`) |
| `engine_radix_sort_selftest` | Engine bounded stable uint32 radix sort vs `std::stable_sort`; unsigned boundaries, duplicates, randomized/count-boundary cases, aliasing and invalid-view checks (CTest `engine.radix_sort_crosscheck`) |
| `engine_radix_sort_abi_probe` | C and C++ view-layout and call probes for Engine's bounded uint32 radix-sort ABI (CTest `abi.engine_radix_sort`) |
| `engine_fixed_rotation_selftest` | Independent scalar-oracle checks for Engine fixed-word matrices, XYZ transforms, bounded spans, and XY normal transforms (CTest `engine.fixed_rotation_crosscheck`) |
| `engine_fixed_rotation_abi_probe` | C and C++ ABI probes for the Engine fixed-rotation view records and calls (CTest `abi.engine_fixed_rotation`) |
| `audio_oracle` | Phase 2A host-side libxmp module inventory, PCM hash, and row/tick trace oracle (CTest `audio.oracle`) |
| `audio_mod_parse_probe` | Phase 2B NASM module parser vs libxmp inventory cross-check (CTest `audio.mod_parse`) |
| `audio_mod_trace_probe` | Phase 2C NASM tracker timing vs libxmp row-transition cross-check (CTest `audio.mod_trace`) |
| `audio_mod_event_probe` | Phase 2D NASM MOD event decoder vs libxmp event cross-check (CTest `audio.mod_events`) |
| `audio_mod_voice_probe` | Phase 2D NASM row voice identity vs libxmp channel state cross-check (CTest `audio.mod_voices`) |
| `audio_mod_tick_probe` | Phase 2E NASM per-tick effect/state vs libxmp channel state cross-check (CTest `audio.mod_ticks`) |
| `audio_mod_stream_probe` | Phase 2J bounded continuous assembly mixer history gate (CTest `audio.mod_stream`) |
| `audio_live_tracker_probe` | Phase 2K persistent live tracker state equivalence gate (CTest `audio.live_tracker`) |
| `audio_live_ring_probe` | Phase 2L concurrent bounded PCM/ModPos ring gate (CTest `audio.live_ring`) |
| `audio_wasapi_asm_probe` | Phase 2G assembly COM/WASAPI endpoint, format, buffer, and teardown gate (CTest `audio.wasapi_asm_probe`) |
| `audio_thread_asm_probe` | Phase 2H assembly worker lifecycle and event-driven render gate (CTest `audio.thread_asm_probe`) |
| `audio_pcm_thread_probe` | Phase 2I native PCM-to-WASAPI handoff and timeline snapshot gate (CTest `audio.pcm_thread_probe`) |
| `engine_audio_pcm_stream_probe` | E03d Engine PCM C ABI/configuration contract (CTest `engine.audio_pcm_stream_contract`) and `--live` endpoint-start, frame-service, counter, and stop lifecycle check (CTest `engine.audio_pcm_stream_live`, requires WASAPI) |
| `audio_live_wasapi_probe` | Phase 2M live tracker/mixer ring into assembly-owned WASAPI with PCM-prefix and ModPos validation (CTest `audio.live_wasapi_probe`) |
| `audio_live_wasapi_probe --control` | Phase 2N ordered pause/resume acknowledgement, ring freeze, PCM-prefix, and teardown gate (CTest `audio.live_wasapi_control`) |
| `audio_live_wasapi_probe --seek` | Phase 2O pause, producer quiescence, PCM/marker ring flush, tracker/mixer reposition, post-seek refill, and A/V timeline validation (CTest `audio.live_wasapi_seek`) |
| `audio_live_wasapi_probe --stress` | Phase 2P three-seek live stress across one producer/ring/WASAPI worker, segment PCM/timeline validation, and clean teardown (CTest `audio.live_wasapi_stress`) |
| `audio_live_wasapi_probe --longrun` | Phase 2Q sustained 15-second assembly producer/ring/WASAPI transfer and teardown gate (CTest `audio.live_wasapi_longrun`) |
| `d3d11_asm_present_probe` | Engine indexed-view validation, padded-row upload, RGB6 palette conversion, GPU readback/scaling/bars, Present, and Release gate (CTest `d3d11.asm_present_probe`) |
| `engine_d3d11_presenter_probe` | Direct live checks of the Engine C++ D3D11 provider: invalid-view rejection, padded INDEX8/RGB6 and RGBA uploads, full backbuffer readback at 640x400 and 1920x1080, and indexed recovery after RGBA rejection (CTest `engine.d3d11_presenter_live`; requires desktop/D3D11) |
| `win32_runtime_probe` | Phase 3A no-CRT NASM process, HWND/WndProc, message pump, worker/event, exception-filter registration, and teardown gate (CTest `win32.runtime_probe`) |
| `engine_window_probe` | Direct Engine window-service checks for invalid dimensions, hidden HWND creation, event metadata/order, close/destroy, WM_QUIT, and idempotent destruction (CTest `engine.win32_window`) |
| `win32_crash_probe` | Exact Demo crash-format witness: registers the Engine filter, forwards synthetic `EXCEPTION_POINTERS`, and checks disposition plus exact NASM report bytes (CTest `win32.crash_report`) |
| `demo_reference_crash_probe` | Reference Demo logger/crash callback over the Engine filter and sink, with on-disk C++ formatting and disposition checks (CTest `demo.crash_report_reference`) |
| `win32_log_probe` | Engine sidecar sink, serialized concurrent complete-message writes, flush/close, and on-disk bytes (CTest `win32.log_sink`) |
| `engine_file_writer_probe` | Engine ANSI/UTF-16 file creation flags, full/short/error writes, flush, and clear-before-close behavior (CTest `engine.win32_file_writer`) |
| `engine_diagnostics_reentrancy_probe` | Deterministic exception-filter reentry from a held sink write; verifies nested report and flush skip without blocking (CTest `engine.win32_crash_lock`) |
| `win32_log_format_probe` | Phase 3B.6.4-5 byte-level MSVC-oracle comparison for NASM integer/string/pointer/fixed-float formatting (CTest `win32.log_format`) |
| `win32_log_api_probe` | Phase 3B.6.4 real production `vk::logPrint` va_list/formatter/sink integration witness (CTest `win32.log_api`) |
| `win32_timeline_probe` | Phase 3B.6.6 byte-level production NASM timeline formatter/file-sink witness (CTest `win32.timeline_sink`) |
| `win32_arena_probe` | Production NASM arena/embedded-archive service, live 64 MiB capacity, cached archive-copy identity, 16-byte alignment, and teardown witness (CTest `win32.arena_service`) |
| `win32_input_abi_probe` | Phase 3B.6.7C.6.2 production decorated `vk::` input ABI, worker, key-map, ESC, and quit-state witness (CTest `win32.input_abi`) |
| `win32_pause_abi_probe` | Phase 3B.6.7C.6.3 production decorated `vk::` pause ABI, atomic transitions, logging, and audio-pump witness (CTest `win32.pause_abi`) |
| `win32_progress_abi_probe` | Phase 3B.6.7C.6.4 production decorated `vk::` progress ABI, scene/timeline/formatting and transition-log witness (CTest `win32.progress_abi`) |
| `win32_application_abi_probe` | Phase 3B.6.7C.6.5 complete NASM application bridge, scene/seek/log/startup/WndProc/shutdown/path ABI witness (CTest `win32.application_abi`) |
| `win32_music_path_probe` | Phase 3B.6.7B.1 production NASM soundtrack override and embedded-module identity witness (CTest `win32.music_path`) |
| `win32_app_modes_probe` | Phase 3B.6.7B.2 production NASM seek precedence, part-start, self-test, audio-check, and result ABI witness (CTest `win32.app_modes`) |
| `win32_app_startup_probe` | Phase 3B.6.7B.3 production NASM subsystem order, Win64 POD arguments, quit checkpoints, and rollback witness (CTest `win32.app_startup`) |
| `win32_app_host_probe` | Phase 3B.6.7B.4 production NASM host configuration, window/startup failure, seek/run, arena-size, and final-shutdown witness (CTest `win32.app_host`) |
| `win32_platform_abi_probe` | Phase 3B.6.7B.5 exact MSVC-decorated `vk::log*`/`vk::timeline*` assembly ABI, variadic logger forwarding, timeline formatting, audio-clock sampling, flush, and close witness (CTest `win32.platform_abi`) |
| `processorek_nevosolek_raster_probe` | Phase 3B.6.7B.6 deterministic NASM-vs-C++ processorek Nevosolek (P4) textured-triangle scan-conversion comparison across sorting, clipping, degenerate, horizontal, and wrapped-UV cases (CTest `processorek_nevosolek.raster`) |
| `renderer_scanline_setup_selftest` | Deterministic NASM-vs-integer-model parity for shared P3/P4/P8 stable sorting, edge setup, one/two UV channels, and packed horizontal gradients (CTest `renderer.scanline_setup`) |
| `renderer_water_ripple_step_selftest` | Signed-16 NASM ripple recurrence vs an independent wrap-aware arithmetic model for P2/P5/P7 strides and damping (CTest `renderer.water_ripple_step`) |
| `renderer_contract_baseline.py` | Exact P1–P8 indexed frame/palette fixtures, previews, present-index-to-ModPos/VBL/QPC integrity, and complete P2/P5 VBL replay traces (CTest `renderer_contract_baseline.integrity`) |
| `water_frame_parity.py` | Exact-frame, 6-bit palette, preview, and ModPos-sidecar gate over the 14 frozen P2/P5/P7 water checkpoints (CTest `water.frame_parity`) |
| `VOODKA --part 4 --auto-close-ms 3000` | Phase 3B.6.7C P4 live-scene smoke gate covering the assembly face loop and rasterizer saved-register contract (CTest `render.assembly_p4_scene`) |
| `p4_production_frame_parity.py` | Production NASM vs C++ P4 complete indexed-frame/palette checkpoints, paired by VBL and ModPos from a production-trace replay (CTest `render.assembly_p4_fullframe`) |
| `win32_d3d_dispatch_probe` | Production Demo-to-Engine V1 target/palette view handoff, byte-identical frame/palette recording and VBL/ModPos metadata, readback diagnostics, Win32 file handles, and lifecycle witness (CTest `win32.d3d_dispatch`) |
| `audio_dispatch_probe` | Phase 3B.6.7B.8 production NASM namespace-vk audio forwarding, disabled-mode defaults, log ABI, and shutdown witness (CTest `audio.dispatch`) |
| `audio_lookup_probe` | Phase 3B.6.7B.9.1 NASM lower-bound seek-index primitive vs `std::lower_bound` over duplicate and boundary tables (CTest `audio.lookup`) |
| `audio_sync_probe` | Phase 3B.6.7B.9.3 NASM state publish/increment/acknowledgement loop with a real Win32 helper thread (CTest `audio.sync`) |
| `audio_seek_probe` | Phase 3B.6.7B.9.6 NASM pause/seek/producer-ack/ring-flush/prebuffer/resume transaction with real producer and consumer helpers (CTest `audio.seek`) |
| `audio_workers_probe` | Phase 3B.6.7B.9.5 NASM worker startup, prebuffer, rollback, join, `CreateThread`/wait/close ownership, early-exit and failure paths (CTest `audio.workers`) |
| `engine_audio_runtime_probe` | E03c3 real Engine runtime/state/control/query/seek assembly with deterministic Toolset service fakes; startup rollback, single-runtime `BUSY`, query snapshots, typed seek outcomes, and idempotent shutdown (CTest `audio.engine_runtime`) |
| `engine_timer_probe` | Engine QPC/retrace initialization, monotonic clock, paced/unpaced ticks, phase reset, invalid flags, and cancellation/no-advance contract (CTest `engine.win32_timer`) |
| `demo_timing_adapter_probe` | Exact Demo timing adapter pause/input/cancellation, progress/profiling, frame-close ordering, and compatibility behavior (CTest `timer.asm_probe`) |
| `demo_timer_reference_probe` | Reference timing adapter normal pacing, timeline-fast replay, pause, and cancellation policy (CTest `demo.timer_reference`) |
| `bridge_services_probe` | NASM selector, palette, present, and fixed-overlay-pointer ABI gate (CTest `bridge.services`); arena base/capacity is covered by `win32_arena_probe` |
| `bridge_reference_services_probe` | C++ Demo compatibility selector, palette, overlay, file-forwarding, timing/ModPos, key-map, and legacy audio ABI gate using platform fakes (CTest `bridge.reference_services`) |
| `check_demo_compatibility_providers.py` | COFF object and product-map ownership check for all 29 Demo compatibility ABI names and Engine import exclusion (CTest `abi.demo_compatibility_providers`) |
| `bridge_timing_audio_probe` | Phase 3B.6.7C.3 NASM wait-vbl delta, ModPos, elapsed-audio, playback, and seek ABI gate (CTest `bridge.timing_audio`) |
| `bridge_file_probe` | Phase 3B.6.7C.4 NASM archive/file forwarding and unknown/null diagnostic gate (CTest `bridge.file`) |
| `bridge_input_probe` | Phase 3B.6.7C.4 NASM 128-byte normalized key-map copy and bounds gate (CTest `bridge.input`) |
| `bridge_shutdown_probe` | Phase 3B.6.7C.5 NASM shutdown-forwarding and teardown-order gate (CTest `bridge.shutdown`) |
| `bridge_log_probe` | Phase 3B.6.7C.5 Win64 register/stack-varargs logging bridge gate (CTest `bridge.log`) |
| `VOODKA` lifecycle gates | Engine.Platform.Win32 WndProc/dispatch with synchronous events; Demo maps key, pause and close policy in `demo_window_events.asm` (CTest `engine.win32_window`, plus exact/reference close gates) |
| `VOODKA` window bootstrap | Engine.Platform.Win32 class registration, monitor geometry, HWND creation/focus and teardown; exact/reference roots supply policy and retain opaque handles |
| `VOODKA` host handoff | Phase 3B.3-4 production NASM module/command-line/DPI handoff and complete host coordination; reference retains the C++ host |
| `VOODKA` process entry | Phase 3B.6.7C.6.6 native NASM `/ENTRY`, `/NODEFAULTLIB`, direct Win32 startup, and `ExitProcess` handoff (CTest `win32.production_entry`) |
| `VOODKA` early host services | Phase 3B.4 production NASM raw-command-line storage and exception-filter entry; the Demo input adapter starts Engine's Escape worker before archive/module/scene loading and preserves stop status during teardown |
| `VOODKA` command-line/input bridge | Production Demo flag/value parsing, selector storage and 128-byte key map; exact and reference input adapters use Engine's main-thread message dispatcher and input service, while Demo retains scancode, pause, and quit policy |
| `VOODKA` lifecycle automation | Engine owns timed automation worker/event state, generic key/close message injection, join, and handle cleanup; Demo adapters retain CLI threshold and Space/close policy for exact and reference products. Each root retries a failed worker stop once and terminates before dependent teardown if it still fails |
| `VOODKA` shutdown coordinator | Phase 3B.6.1 production NASM atomic shutdown claim, teardown ordering, window destruction, log close, and quit-to-ExitProcess handoff; reference retains C++ behavior |
| `VOODKA` crash formatter | Engine installs and forwards the exception callback; exact Demo formats the exception record/context in NASM, reference Demo formats in C++, and each preserves its existing continue-search disposition |
| `VOODKA` log sink | Engine.Platform.Win32 owns the wide executable-sidecar path, synchronized sink, write/flush/close, and crash-time nonblocking policy. Exact Demo keeps NASM integer/string/pointer/fixed-float/timeline formatting; Demo.Reference uses C++ formatting. Both select `voodka.log`; VIRTUAL selects `virtual.log`. |
| `VOODKA` arena/archive service | Engine.Memory's exact NASM and reference C++ providers own the 64 MiB arena and aligned zeroed allocation; exact Demo `embedded_assets.asm` decodes/caches embedded archive/module data, while reference Demo `archive_reference.cpp` handles filesystem archive discovery/copy/cache and legacy adapters. `vk_arena_get`/`vk_arena_size` expose the live base/capacity to Demo entry. VIRTUAL reads WORLD data into its bounded Toolset-owned buffer and uses `voodka_toolset_world_archive` plus Engine.Assets without Engine.Memory or Demo content. `abi.engine_memory_selection` checks provider selection and the VIRTUAL linker-map boundary. |
| `VOODKA` soundtrack path service | Phase 3B.6.7B.1 production NASM embedded-module identity and stable `const char*` audio handoff; reference retains the C++ resolver |
| `VOODKA` mode/entry dispatcher | Phase 3B.6.7B.2 production NASM selector precedence, part-start ModPos table, self-test/audio-check modes, crash-filter handoff, and product-supplied Demo callback result propagation |
| `VOODKA` startup coordinator | Phase 3B.6.7B.3 production NASM progress/input/arena/timing/audio/presenter/diagnostic/automation order and ordinary-failure rollback; reference retains C++ behavior |
| `VOODKA --scene nad-czerwonym-lampa --auto-close-ms 30000` | Phase 1C shipped production assembly presenter later-scene lifecycle witness |
| `win32_d3d_dispatch.asm` | Phase 3B.6.7B.7 production namespace-vk presenter/recording/readback dispatch (supersedes the now-removed `d3d11_dispatch.cpp`) |
| `VOODKA_REFERENCE --asm-present` | Phase 1C reference-target comparison path using the NASM presenter |
| `VOODKA --asm-audio --scene oko-szklo` | Phase 2R real demo oko + szklo (P1) integration with assembly tracker/mixer/WASAPI and clean shutdown (CTest `audio.assembly_demo_oko_szklo`) |
| `VOODKA --asm-audio` | Phase 2T full eight-part assembly producer service witness: scene progression, seek/timeline behavior, and clean WASAPI teardown |
| `VOODKA --scene oko-szklo` | Phase 2W production-default assembly-audio oko + szklo (P1) integration and clean shutdown (CTest `audio.assembly_demo_oko_szklo`) |
| `VOODKA_REFERENCE --libxmp-audio --scene oko-szklo --auto-close-ms 2000` | Phase 2X non-shipped C++/libxmp reference-path initialization and teardown (CTest `audio.reference_demo_close`) |
| `VOODKA --libxmp-audio --scene oko-szklo` | Phase 2X production dependency-boundary rejection (CTest `audio.production_reference_rejected`) |
| `audio_dispatch.asm` | Phase 3B.6.7B.8 production namespace-vk audio ABI dispatch into the dedicated assembly player (supersedes the now-removed `audio_dispatch.cpp`) |
| `VOODKA_REFERENCE` | Phase 2X non-shipped host target compiling `demo/voodka/reference/audio_libxmp.cpp`, using `xmp_static` for music decoding and the separately linked `voodka_engine_audio_stream_win32` for WASAPI output |
| `engine_audio_wasapi_ring_worker` | E03b direct Engine.Platform.Win32 CreateThread entry with versioned arguments/runtime state; production passes no observer. Toolset probe modes call this same worker through `audio_thread_probe_host.cpp`. |
| `engine_audio_pcm_stream_*` | E03d versioned Win32 C ABI for callback-driven interleaved S16 PCM; Engine owns WASAPI COM/thread lifetime, endpoint format selection/conversion, and counters, while Demo.Reference owns the borrowed fill callback and libxmp/timeline policy. |
| `engine_audio_storage_prepare` | Engine.Audio Core module-view validation and initialization of fixed tracker/timeline storage, PCM ring buffers, producer scratch, and mixer history in `audio_runtime_storage.asm` |
| `engine_audio_runtime_*` | E03c3 Engine.Platform.Win32 runtime lifecycle, rollback, worker coordination, control, query, and seek API. The Demo lifecycle/controller/seek objects are legacy compatibility adapters over these versioned Engine calls. |
| `engine_audio_producer_thread` | Engine.Platform.Win32 `Sleep`-paced PCM producer loop in `audio_producer.asm`; the Engine coordinator joins it after the WASAPI consumer during teardown. |
| `VOODKA --asm-audio --scene oko-szklo --auto-pause-ms 1000` | Phase 2S real Win32 Space pause/resume injection through the assembly audio service (CTest `audio.assembly_demo_pause`) |
| `VOODKA --asm-audio --scene oko-szklo --auto-close-ms 2000` | Phase 2S real WM_CLOSE teardown during playback (CTest `audio.assembly_demo_close`) |
| `VOODKA_ASM_AUDIO_FAIL_DEVICE=1 VOODKA --asm-audio --scene oko-szklo` | Phase 2S deterministic assembly-device initialization failure and cleanup (CTest `audio.assembly_audio_fail_device`) |

## Troubleshooting

- **`voodka.log`** (next to VOODKA or VOODKA_REFERENCE) is the first place to
  look: subsystem init, archive/module paths, scene changes, crash registers.
  **`virtual.log`** is the separate Toolset VIRTUAL startup/archive log.
- Window is intentionally topmost; Alt+Tab works normally.
- `VOODKA_NOAUDIO=1` forces the headless (silent) timeline.
