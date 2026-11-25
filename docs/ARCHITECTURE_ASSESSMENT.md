# VOODKA Architecture Assessment

**Audit date:** 2026-11-19  
**Scope:** Original DOS source, Windows port, validation and tooling, build graph, runtime architecture, and project documentation. The source review was read-only; no tests or builds were run.

## Executive assessment

VOODKA is a preservation-focused port with unusually strong source-level reconstruction, asset provenance work, and differential tests. Its central tradeoff is deliberate: the production runtime keeps legacy arithmetic and scene code in assembly, so the platform, audio player, renderer adapters, and lifecycle inherit assembly-level ABI and memory risks. The highest architectural concern is validation independence: `VOODKA_REFERENCE` links the same NASM core as production, so it is not an independent end-to-end scene oracle.

The enhanced C++ renderer is a module of `VOODKA_REFERENCE`, not a separate
production executable. The shipped `VOODKA.exe` continues to use the exact
NASM rendering path.

## Geometry processing update (2026-11-22)

The P0-P7 geometry-processing plan is complete for the measured Windows x64
reference-renderer scope. The enhanced renderer now has reusable geometry math
and tile-binning modules, frame-local P2/P5 clip outcodes, prepared triangle
setup, exact P4 arithmetic improvements, and benchmarked SIMD and perspective
candidates. SIMD transform candidates remain benchmark-only because their
small synthetic wins did not establish a repeatable whole-scene improvement.
P2/P5 coarse tile rejection is enabled by default after seven paired runs
showed raster reductions of 3.52% (95% CI 1.70%-5.19%) and 5.76% (4.39%-8.67%)
respectively, with matching render/resolve reductions of 3.31% (1.64%-5.17%)
and 5.66% (4.07%-8.66%). Frame-key, index, and palette parity remained exact
for the sampled forced-off comparisons. Results and reproduction details are
in [`GEOMETRY_PROCESSING_BASELINE.md`](GEOMETRY_PROCESSING_BASELINE.md); the
supported scene contracts remain documented in
[`GEOMETRY_NUMERIC_CONTRACTS.md`](GEOMETRY_NUMERIC_CONTRACTS.md).

The 2026-11-22 Release matrix registered 117 CTests: 116 passed and `pal.repro`
was skipped because archival P3/P4/P8 OMF inputs are absent. All renderer
checks and scene smokes passed. These results qualify the tested Windows x64
host and captured workloads only; the lower-end modern CPU qualification in
[`SOFTWARE_ANTIALIASING_ARCHITECTURE.md`](SOFTWARE_ANTIALIASING_ARCHITECTURE.md)
and DOS/386 performance remain open. The original 2026-11-19 and 2026-11-21
assessment sections below are retained as dated history.

## Current implementation update (2026-11-22)

This assessment's source audit is dated 2026-11-19 and did not run a build or
tests. The reference renderer defaults all 3D geometry in P1/P2/P3/P4/P5/P8
to the shared tiled C++ renderer. P2/P5 submit VR-world geometry after their
existing Q15 transforms. P1/P3/P4/P8 use a shared double Euler transform and
double camera-space submission by default; their original integer transforms
still run for visibility, ordering, other scene decisions, and exact recovery.
Authored UVs are promoted from 8.8, while P4/P8 normal-derived UVs can be
computed in double. `--enhanced-transform=legacy` selects the prior
integer/fixed-point transform and `--enhanced-input=projected` selects their
earlier affine route. P6/P7 remain indexed 2D effects and use the shared
compatibility output handoff. `--renderer=exact` explicitly selects the legacy
route, and the shipped `VOODKA.exe` remains exact-only.
Route limits and validation evidence are maintained in
[`ENHANCED_RENDERER.md`](ENHANCED_RENDERER.md) and
[`RENDERER_ARCHITECTURE.md`](RENDERER_ARCHITECTURE.md).

The reference renderer also exposes `none`, `coverage4`, `adaptive`, `ssaa2`,
and `ssaa4` geometry modes plus an opt-in stateless FXAA post-filter. SSAA2
remains the default; coverage4 and FXAA stay opt-in, adaptive is an offline
quality mode, and TAA remains deferred for missing motion/history inputs. The
quality and performance results are recorded in
[`SOFTWARE_ANTIALIASING_ARCHITECTURE.md`](SOFTWARE_ANTIALIASING_ARCHITECTURE.md);
its lower-end physical CPU qualification is still open.

The earlier 2026-11-21 renderer-cleanup run registered 114 CTests and passed
114/114. It is superseded by the 2026-11-25 migration run: the Release graph
registers 160 CTests, and both Release and Debug full matrices report 158
passed, 2 expected skips, and 0 failures. The skips are the AVX2-dependent
vectorized branch and missing archival OMF input. The full matrices include P1-P8
reference scene smokes, exact P4 frame parity, renderer checks, and the
geometry-boundary assertions. Release/Debug production static verification
also passes with the exact executable retaining its no-CRT/no-C++/no-libxmp
closure. These results establish the local validation contracts; they do not
establish full DOS hardware behavior or lower-end CPU performance. Run the
matrix described in [`BUILDING.md`](BUILDING.md) for local validation.

## Engine/Demo geometry ownership update (2026-11-25)

The reusable enhanced clip, projection, edge, and triangle-setup algorithms now
live in `port/core/engine/render/geometry_pipeline.*`, built as the distinct C++
Engine.Render.Geometry target. Its API takes explicit viewport and projection
values, including four caller-provided side-plane equations. VOODKA's normalized
default-camera equations, unnormalized camera-profile equations, 1024-unit Euler
convention, and signed source-mesh transform live in
`port/demo/voodka/reference/scene_geometry_policy.*`. The exact `VOODKA` product
remains on the NASM-only renderer target and excludes this C++ dependency. See
the E05f record in `ENGINE_DEMO_TOOLSET_ARCHITECTURE.md` for the focused parity,
full-matrix, and production-verifier evidence. The legacy P2/P5 projection and
V3D object-preparation routines now live in Demo.SharedVR under descriptive
filenames, while their stable assembly call symbols delegate rotation and
camera-matrix work to Engine.Core.

## Architecture map

```mermaid
flowchart LR
  O[Original TASM source] --> D[DOS runtime: EOS and DIAMOND]
  O --> P[NASM x64 port]
  P --> E[Shared engine and scenes P1 to P8]
  P --> W[Windows platform: Win32 and D3D11]
  P --> A[NASM tracker and mixer]
  A --> H[WASAPI output]
  A -->|ModPos| E
  R[VOODKA_REFERENCE: C++ platform and libxmp] -. shares voodka_core .-> E
  T[Tests and development tools] --> P
```

The original entry point calls eight scene routines. The port preserves those scenes and substitutes EOS, VGA, and audio services with a Windows x64 runtime. The production platform sources are NASM, and the core links a freestanding C XZ decoder for the embedded payload. `VOODKA_REFERENCE` uses C++ platform code and libxmp but links the same `voodka_core` as production. [Original entry points](../demoscene-absence-voodka-master/CODE/DEMO.AS%5E#L18), [platform target graph](../port/platform/CMakeLists.txt#L43), [shared core linkage](../port/platform/CMakeLists.txt#L65), [XZ decoder linkage](../port/core/CMakeLists.txt#L68)

## Subsystem assessment

### Modularity and component boundaries

The top-level repository boundaries are clear: archival TASM source, port, reference materials, tools, and docs. Within the port, `voodka_core` groups scenes, renderer code, Windows startup, audio, and D3D presentation. Several interfaces rely on shared globals and fixed assembly offsets, so the file layout is more modular than the runtime contracts.

The C++ reference executable can compare selected platform and audio behavior, and the isolated engine selftests compare NASM routines against C++ implementations. Because full scene runs share the production core, those runs do not independently verify scene behavior end to end. [Core source list](../port/core/CMakeLists.txt#L3), [reference target](../port/platform/CMakeLists.txt#L105)

### Rendering pipeline and performance

Scene code renders indexed 320×200 frames. The video helper copies the backbuffer into the presented framebuffer; the D3D11 path uploads the index texture and palette, then performs palette conversion and output scaling. This keeps legacy color and raster semantics while using the GPU primarily as a presenter. [Frame copy and present](../port/core/inc/video.inc#L30), [D3D11 upload](../port/core/engine/platform/win32/d3d11_asm_present.asm#L757)

Scene-specific transforms, visibility rules, material setup, and timing remain
separate. In the reference executable, the enhanced tiled rasterizer now serves
all six 3D scenes through two adapters: P2/P5 provide VR-world commands, while
P1/P3/P4/P8 provide camera-space triangles by default; their previous
projected input remains a compatibility route. P6/P7 keep their effect-specific
rasterizers and share only the indexed output handoff. This consolidates
coverage, clipping, projection, and sampling without forcing the distinct
scene pipelines into one transform representation. [World-engine scope](WORLD_ARCHITECTURE.md#L20),
[enhanced routes](ENHANCED_RENDERER.md#L1), [P4/P8 details](P4_P8_SCENES.md#L879)

The repository documents approximately 70 fps, but this is not a bottleneck profile. A local, uncommitted profiler defines a PRESENT stage, while instrumentation calls appear around the framebuffer copy and pacing wait only. No present stamp appears in the presenter path, so presentation cost would be classified as COMPOSE. The profiler is included by the current modified core source list; its overhead also affects the path being measured. Do not use its stage breakdown for optimization until presenter timing and measurement overhead are validated. [Profiler stage definitions](../port/core/eos_replace/perf.asm#L60), [copy instrumentation](../port/core/inc/video.inc#L49), [Demo timing and wait instrumentation](../port/demo/voodka/timeline/demo_timing_adapter.asm)

### Audio and timeline synchronization

Production audio is a custom NASM subsystem: module parsing, tracker advancement, mixing, a bounded PCM/timeline ring, and a WASAPI worker. Engine.Core validates a versioned borrowed module view and the fixed supported profile; `audio_runtime_storage.asm` initializes storage from the view and does not import embedded payload symbols. Engine.Platform.Win32 owns the fixed runtime state, startup/rollback/shutdown, producer and consumer coordination, pause/seek transactions, and transport queries. Demo keeps the embedded bytes, forced-failure hook, diagnostic wording, application pause/self-check policy, and legacy `vk_*` adapters. Toolset owns the timed probe harness, reports, and PCM hashing; the exact production worker passes no observer. The runtime ABI uses one active instance, typed `BUSY`, typed initialization failure details, a final shutdown snapshot, and a distinct seek transaction status/reached-ModPos result. [Engine.Audio validator](../port/core/engine/audio/module_validate.asm#L1), [Engine storage initializer](../port/core/engine/audio/audio_runtime_storage.asm#L1), [Engine runtime ABI](../port/core/engine/audio/engine_audio_runtime.h#L1), [Engine runtime coordinator](../port/core/engine/platform/win32/audio_runtime.asm#L1), [Demo lifecycle adapter](../port/platform/audio_lifecycle.asm#L1), [Engine producer](../port/core/engine/platform/win32/audio_producer.asm#L1), [Engine WASAPI worker](../port/core/engine/platform/win32/audio_ring_worker.asm)

The Engine WASAPI worker publishes timeline markers after PCM is copied into the current render buffer and before `ReleaseBuffer`; scene code reads the published `ModPos`. The requested WASAPI buffer duration is 60 ms, and the path does not compensate the reported timeline for endpoint playback padding. Visual timing may therefore lead sound already heard by a device-dependent amount; this remains a source-based synchronization risk pending hardware measurement. The worker observer is synchronous and null in production. [WASAPI setup and render loop](../port/core/engine/platform/win32/audio_ring_worker.asm), [marker publication](../port/core/engine/platform/win32/audio_ring_worker.asm), [ModPos query](../port/platform/audio_controller.asm#L55)

The port’s scene transitions are documented as matching DOSBox within about 1.7 seconds over four minutes. The original’s playback rate is reported as about 5% slower; the suspected DIAMOND/SB16 cause is explicitly unverified because the player and EOS sources are unavailable. Scene-boundary agreement should not be treated as proof of identical audible timing. [Known timing differences](KNOWN_DIFFERENCES.md#L14)

### Memory and assets

The 64 MiB arena and 32-bit offsets preserve the original EOS memory model. Exact NASM and reference C++ Engine.Memory providers return typed status for aligned, zeroed bump allocation; Demo adapters retain fatal exhaustion because legacy EOS callers have no recoverable allocation path. VIRTUAL no longer initializes Engine.Memory: it borrows its WORLD archive buffer through the bounded Toolset reader and validates V3D records through Engine.Assets. The arena still has a hard capacity and no per-scene high-water telemetry. Add diagnostics before expanding the runtime and define a deliberate policy for future non-legacy Engine/Demo clients. [Exact Engine provider](../port/core/engine/arena_memory_win32.asm), [reference Engine provider](../port/core/engine/arena_memory_win32_reference.cpp), [Demo content adapters](../port/demo/voodka/content/embedded_assets.asm)

The asset pipeline is reproducible and embeds the archive and module into the executable. The original code uses numeric archive indexes whose meaning comes from manifest order. The port now generates named Demo indexes from the canonical manifest and validates their positions and consumer use; the golden archive check separately protects packaged bytes. [Original asset macro](../demoscene-absence-voodka-master/CODE/INC/VODKA#L5), [generated port asset IDs](../port/core/inc/vodka.inc#L20), [asset-ID validation](../port/CMakeLists.txt#L442)

### Windows integration and reliability

Win32, COM, D3D11, and WASAPI operations cross handwritten x64 ABI boundaries. Stack alignment, register preservation, argument layout, and fixed structure offsets are correctness requirements. The shutdown coordinator sequences worker stops and resource cleanup, then uses `ExitProcess` for quit paths because the assembly scene stack cannot unwind normally. Keep the assembly boundary explicit and mechanically validate its contracts. [ABI rules](PORTING_NOTES.md#L55), [shutdown coordinator](../port/core/eos_replace/win32_shutdown.asm#L59)

### Build, tests, and documentation

The Windows build pins vendored NASM and generates the packed runtime payload. The release workflow runs the portable unit suite and static production checks; integration coverage for a real desktop, D3D11, WASAPI, and full playback requires a capable host. Preserve this distinction in release records. [Release workflow](../.github/workflows/release.yml#L39), [integration host requirements](BUILDING.md#L138)

The root `AGENTS.md` opening was corrected on 2026-11-21 to distinguish the
archival DOS original from the active Windows port and its CMake test suites.
Its detailed build and validation guidance remains the local source of truth.

## Prioritized recommendations

| Priority | Recommendation | Impact | Risk if unresolved | Effort |
|---|---|---:|---:|---:|
| P1 | Clarify that `VOODKA_REFERENCE` shares the production scene core; add or identify an independent end-to-end scene and timing oracle. | High | High | Medium |
| P1 | Define whether visual sync targets queued or played audio. Compare `ModPos` against actual WASAPI playback position and account for endpoint padding if required. | High | Medium | Medium |
| P1 | Complete and validate the current profiler before using it: instrument presentation and measure observer overhead. | High | High | Low |
| P1 | Track arena high-water usage per scene and make allocation failure explicit and diagnosable. | High | Medium | Medium |
| P2 | Generate archive indexes and scene metadata from a single manifest to prevent drift among consumers, seek tables, progress labels, and reporting. | Medium | Medium | Medium |
| P2 | Centralize assembly/C/C++ ABI layouts and symbol contracts; generate offsets or assert them, and add systematic stack-alignment checks. | High | High | Medium–High |
| P2 | Keep portable release checks separate from hardware qualification, and retain full-run evidence from a Windows desktop host. | Medium | Medium | Medium |
| P2 | Correct stale contributor guidance and reconcile conflicting runtime-option descriptions. | Medium | Medium | Low |
| P3 | If an enhanced engine is desired, create a separate target with its own renderer and acceptance criteria; keep the faithful executable as the reference baseline. | High | High | High |

## Improvement roadmap

1. **Define product and validation boundaries.** Document the original DOS program, faithful Windows port, shared-core reference shell, and development viewers. Decide whether a separate enhanced engine is in scope.
2. **Repair measurement and synchronization evidence.** Complete presenter timing, then capture CPU, GPU, pacing, underrun, and playback-position data on a Windows desktop. Compare scene transitions and recorded frames against the DOSBox baseline.
3. **Harden runtime contracts.** Add arena high-water reporting, generated ABI definitions, systematic call-site checks, and generated archive indexes. Preserve original arithmetic and scene rasterizers during this phase.
4. **Improve release assurance and contributor guidance.** Correct stale instructions and retain full-playback results from a capable host alongside portable CI results.
5. **Continue reference-renderer validation.** The enhanced tiled geometry route is now implemented for all six 3D scenes in `VOODKA_REFERENCE`; the shipped exact executable remains separate. Focus follow-up work on complete-scene visual parity and representative frame-time measurements, not route coverage. See [`ENHANCED_RENDERER.md`](ENHANCED_RENDERER.md).

## Audit limits

At audit time, `main` was one commit ahead of `origin/main` and the working tree was dirty. The profiler observations above apply to the current uncommitted worktree and may not describe the committed release. Vendored NASM and libxmp internals were treated as dependencies; their integration and build boundaries were reviewed. This report was saved at the user's request; production and reference source files were not changed, and no tests were run.

## Follow-up implementation (2026-11-20, historical)

`VOODKA_REFERENCE.exe --renderer=enhanced` now uses a shared enhanced
presentation handoff for every presented frame. P2/P5 retain native tiled
geometry rendering. P1/P3/P4/P6/P7/P8 provide their completed indexed frame and
current VGA palette to a generic compatibility adapter; RGBA output expands
that palette with the same rounded VGA mapping as the legacy presenter and
leaves the indexed source unchanged. This is an all-scene presentation route,
not a claim that the custom scene rasterizers have been converted to enhanced
geometry. `--renderer=exact` and the shipped `VOODKA.exe` remain unchanged.

The enhanced renderer unit suite and per-part smoke tests for all eight scenes
passed, and the Release `VOODKA.exe` target built successfully. The
320x200 indexed-to-RGBA adapter measured 78 microseconds p50 and 96
microseconds p95 in the Release self-test on the validation host. A manual
full-timeline run exercised 1,528 enhanced-geometry and 6,350 compatibility
frames with zero adapter fallbacks, then was closed during P3; completion of
the later scene transitions and natural demo shutdown remains unverified.
