# VOODKA Architecture Assessment

**Initial audit date:** 2026-11-19  
**Current status:** Updated 2026-11-25 after the Engine/Demo/Toolset ownership migration. The initial audit below was read-only; its dated measurements are historical where later updates supersede them.
**Scope:** Original DOS source, Windows port, validation and tooling, build graph, runtime architecture, and project documentation.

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

The 2026-11-21 renderer-cleanup run registered 114 CTests and passed 114/114.
The pre-G02d migration run on 2026-11-25 used a 160-test graph; its Release and
Debug matrices each reported 158 passed and two expected skips (the AVX2
vectorized branch and unavailable archival OMF input). G02d then preserved all
target/source/dependency membership while refreshing the configured graph to
170 tests. The current post-split inventory and latest Unit result are recorded
in the Engine/Demo/Toolset update below. These local checks do not establish
physical DOS behavior or lower-end CPU performance. See [`BUILDING.md`](BUILDING.md)
for the current suites and [`ENGINE_DEMO_TOOLSET_ARCHITECTURE.md`](ENGINE_DEMO_TOOLSET_ARCHITECTURE.md)
for migration gates.

## Engine/Demo geometry ownership update (2026-11-25)

The reusable enhanced clip, projection, edge, and triangle-setup algorithms now
live in `port/engine/core/render/geometry_pipeline.*`, built as the distinct C++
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

## Engine/Demo/Toolset build ownership update (2026-11-25)

The port now has owner-local source trees and CMake modules: `port/engine/`
owns reusable runtime code and Win32 providers; `port/demo/` owns P1-P8,
timeline, assets, and compatibility policy; and `port/tools/` owns generators,
converters, viewers, diagnostics, and tests. `port/engine/CMakeLists.txt` and
`port/demo/CMakeLists.txt` define their production libraries, while
`port/tools/validate/CMakeLists.txt` defines test-only aggregate support. The
root remains one CMake configure graph; named area targets select dependency
closures rather than separate standalone builds. The target/source/test
inventory is in [`ENGINE_DEMO_TOOLSET_INVENTORY.md`](ENGINE_DEMO_TOOLSET_INVENTORY.md).

After G02d, the configured Release graph contains 176 targets, 790 target
source entries, and 170 CTest tests (76 Unit, 93 Integration, and one
suite-unclassified layout test). Its target definitions, source membership,
direct dependencies, and test names match the pre-split snapshot. Release and
Debug full builds and all five area builds pass in both configurations. The
post-migration Release All matrix passed 168 tests with zero failures and two
explicit skips: AVX2-only `cpu_renderer.crosscheck` checks because AVX2 is
unavailable, and `pal.repro` because archived P3/P4/P8 OMF inputs are absent.
G05 subsequently passed supervised exact eight-scene playback on the supported
Windows desktop: the process exited 0, audio shutdown reported zero underruns,
and the terminal audio marker reached `0x2803`. The capture records 17,608
presented frames, 17,585 timeline rows, and 70.17 average FPS; scene checkpoints
and P8 outro fixtures were reviewed. This does not establish endpoint-audible
sync, DOS hardware compatibility, or a hard real-time bound. See the
[`ENGINE_DEMO_TOOLSET_RUNTIME_BASELINE.md`](ENGINE_DEMO_TOOLSET_RUNTIME_BASELINE.md)
for artifact hashes, timing details, and open limitations. G06's clean Release
build, production verifier, one-file package, and outside-checkout P4 run also
passed. G07 reconciles the retained exact-mode reference fixtures against the
current production capture and records per-scene frame/palette counts. The
Engine/Demo/Toolset implementation checklist is complete. The no-record D3D11
shutdown fault remains unresolved application behavior; P1 camera-look parity,
endpoint-audible sync, whole-scene cross-product parity, and physical DOS/EOS
hardware remain open qualification gates.

G02b also corrected P4's packed painter key: translated camera depth is now the
primary sort key and face offset is the secondary key. Engine's stable radix
sort and P4's reverse traversal are unchanged. Production exact output at VBL
485 / ModPos `0x0F00` shows the foreground model in front of the sphere
backdrop; six synchronized full-frame/palette P4 checkpoints match the
reference. See the migration ledger for detailed evidence and the remaining
qualification gates.

## Architecture map

```mermaid
flowchart LR
  O[Original TASM source] --> D[DOS runtime: EOS and DIAMOND]
  O --> T[Toolset packers and asset checks]
  T --> M[Demo content and asset IDs]
  B[Root CMake configure] --> E[Engine module]
  B --> M
  B --> T
  P[VOODKA exact product root] --> E
  P --> M
  R[VOODKA_REFERENCE product root] --> E
  R --> M
  R --> X[Reference renderer and libxmp]
  V[Validation targets] --> E
  V --> M
  V --> T
  M -->|Engine contracts| E
```

The original entry point calls eight scene routines. The exact product preserves
those scenes and substitutes EOS, VGA, and audio services with Windows x64
providers. Its scene/audio implementation is NASM, with bounded freestanding C
XZ decoding and a freestanding C++ Engine window provider; neither CRT nor C++
runtime code is imported. `VOODKA_REFERENCE` shares the Demo scene library but
has a separate C++ host and enhanced renderer, and uses the same project-owned tracker service.
It remains a useful alternate host and scene-callback oracle, not an independent whole-scene
implementation. [Original entry points](../demoscene-absence-voodka-master/CODE/DEMO.AS%5E#L18), [product target graph](../port/platform/CMakeLists.txt), [Engine and Demo module definitions](../port/engine/CMakeLists.txt) and [Demo module](../port/demo/CMakeLists.txt)

## Subsystem assessment

### Modularity and component boundaries

The port now separates reusable Engine implementations, VOODKA-specific Demo
policy and scenes, and development/validation tools in both its source tree and
production CMake modules. The migration retains fixed assembly offsets and
legacy globals at compatibility boundaries, so source ownership is clearer
than the underlying legacy data representation. The root CMake configure still
registers all areas together; area targets provide selectable build closures,
not independently configured projects.

The C++ reference executable compares selected platform and audio behavior,
and isolated Engine tests compare NASM routines against C++ models. Full scene
runs share the Demo scene library, so they do not independently verify all
scene behavior end to end. [Demo source list](../port/demo/CMakeLists.txt),
[Engine source list](../port/engine/CMakeLists.txt), [product roots](../port/platform/CMakeLists.txt)

### Rendering pipeline and performance

Scene code renders indexed 320×200 frames. The video helper copies the backbuffer into the presented framebuffer; the D3D11 path uploads the index texture and palette, then performs palette conversion and output scaling. This keeps legacy color and raster semantics while using the GPU primarily as a presenter. [Frame copy and present](../port/demo/voodka/compatibility/indexed_video.inc), [D3D11 upload](../port/engine/platform/win32/d3d11_asm_present.asm)

Scene-specific transforms, visibility rules, material setup, and timing remain
separate. In the reference executable, the enhanced tiled rasterizer now serves
all six 3D scenes through two adapters: P2/P5 provide VR-world commands, while
P1/P3/P4/P8 provide camera-space triangles by default; their previous
projected input remains a compatibility route. P6/P7 keep their effect-specific
rasterizers and share only the indexed output handoff. This consolidates
coverage, clipping, projection, and sampling without forcing the distinct
scene pipelines into one transform representation. [World-engine scope](WORLD_ARCHITECTURE.md#L20),
[enhanced routes](ENHANCED_RENDERER.md#L1), [P4/P8 details](P4_P8_SCENES.md#L879)

The repository documents approximately 70 fps, but that is not a bottleneck profile. The source-controlled Demo profiler defines a PRESENT stage, while its instrumentation records framebuffer-copy and pacing boundaries; no stamp appears inside the presenter. Presentation cost therefore remains folded into COMPOSE, and the observer affects the path being measured. Do not use its stage breakdown for optimization until presenter timing and measurement overhead are validated. [Profiler stage definitions](../port/demo/voodka/diagnostics/demo_stage_profiler.asm), [copy instrumentation](../port/demo/voodka/compatibility/indexed_video.inc), [Demo timing and wait instrumentation](../port/demo/voodka/timeline/demo_timing_adapter.asm)

### Audio and timeline synchronization

Production audio is a custom NASM subsystem: module parsing, tracker advancement, mixing, a bounded PCM/timeline ring, and a WASAPI worker. Engine.Core validates a versioned borrowed module view and the fixed supported profile; `audio_runtime_storage.asm` initializes storage from the view and does not import embedded payload symbols. Engine.Platform.Win32 owns the fixed runtime state, startup/rollback/shutdown, producer and consumer coordination, pause/seek transactions, and transport queries. Demo keeps the embedded bytes, forced-failure hook, diagnostic wording, application pause/self-check policy, and legacy `vk_*` adapters. Toolset owns the timed probe harness, reports, and PCM hashing; the exact production worker passes no observer. The runtime ABI uses one active instance, typed `BUSY`, typed initialization failure details, a final shutdown snapshot, and a distinct seek transaction status/reached-ModPos result. [Engine.Audio validator](../port/engine/core/audio/module_validate.asm), [Engine storage initializer](../port/engine/core/audio/audio_runtime_storage.asm), [Engine runtime ABI](../port/engine/core/audio/engine_audio_runtime.h), [Engine runtime coordinator](../port/engine/platform/win32/audio_runtime.asm), [Demo lifecycle adapter](../port/platform/audio_lifecycle.asm#L1), [Engine producer](../port/engine/platform/win32/audio_producer.asm), [Engine WASAPI worker](../port/engine/platform/win32/audio_ring_worker.asm)

The Engine WASAPI worker publishes timeline markers after PCM is copied into the current render buffer and before `ReleaseBuffer`; scene code reads the published `ModPos`. The requested WASAPI buffer duration is 60 ms, and the path does not compensate the reported timeline for endpoint playback padding. Visual timing may therefore lead sound already heard by a device-dependent amount; this remains a source-based synchronization risk pending hardware measurement. The worker observer is synchronous and null in production. [WASAPI setup and render loop](../port/engine/platform/win32/audio_ring_worker.asm), [marker publication](../port/engine/platform/win32/audio_ring_worker.asm), [ModPos query](../port/platform/audio_controller.asm#L55)

The port’s scene transitions are documented as matching DOSBox within about 1.7 seconds over four minutes. The original’s playback rate is reported as about 5% slower; the suspected DIAMOND/SB16 cause is explicitly unverified because the player and EOS sources are unavailable. Scene-boundary agreement should not be treated as proof of identical audible timing. [Known timing differences](KNOWN_DIFFERENCES.md#L14)

### Memory and assets

The 64 MiB arena and 32-bit offsets preserve the original EOS memory model. Exact NASM and reference C++ Engine.Memory providers return typed status for aligned, zeroed bump allocation; Demo adapters retain fatal exhaustion because legacy EOS callers have no recoverable allocation path. VIRTUAL no longer initializes Engine.Memory: it borrows its WORLD archive buffer through the bounded Toolset reader and validates V3D records through Engine.Assets. The arena still has a hard capacity and no per-scene high-water telemetry. Add diagnostics before expanding the runtime and define a deliberate policy for future non-legacy Engine/Demo clients. [Exact Engine provider](../port/engine/core/memory/arena_memory_win32.asm), [reference Engine provider](../port/engine/core/memory/arena_memory_win32_reference.cpp), [Demo content adapters](../port/demo/voodka/content/embedded_assets.asm)

The asset pipeline is reproducible and embeds the archive and module into the executable. The original code uses numeric archive indexes whose meaning comes from manifest order. The port now generates named Demo indexes from the canonical manifest and validates their positions and consumer use; the golden archive check separately protects packaged bytes. [Original asset macro](../demoscene-absence-voodka-master/CODE/INC/VODKA#L5), [generated port asset IDs](../port/demo/voodka/content/archive_asset_lookup.inc), [asset-ID validation](../port/CMakeLists.txt#L442)

### Windows integration and reliability

Win32, COM, D3D11, and WASAPI operations cross handwritten x64 ABI boundaries. Stack alignment, register preservation, argument layout, and fixed structure offsets are correctness requirements. The shutdown coordinator sequences worker stops and resource cleanup, then uses `ExitProcess` for quit paths because the assembly scene stack cannot unwind normally. Keep the assembly boundary explicit and mechanically validate its contracts. [ABI rules](PORTING_NOTES.md#L55), [shutdown coordinator](../port/demo/voodka/application/demo_shutdown.asm)

### Build, tests, and documentation

The Windows build pins vendored NASM and generates the packed runtime payload. The release workflow runs the portable unit suite and static production checks; integration coverage for a real desktop, D3D11, WASAPI, and full playback requires a capable host. Preserve this distinction in release records. [Release workflow](../.github/workflows/release.yml#L39), [integration host requirements](BUILDING.md#L138)

The root `AGENTS.md` records checkout invariants and quick build commands;
[`BUILDING.md`](BUILDING.md) is the detailed, current build and validation guide.

## Prioritized recommendations

| Priority | Recommendation | Impact | Risk if unresolved | Effort |
|---|---|---:|---:|---:|
| P1 | Clarify that `VOODKA_REFERENCE` shares the production scene core; add or identify an independent end-to-end scene and timing oracle. | High | High | Medium |
| P1 | Define whether visual sync targets queued or played audio. Compare `ModPos` against actual WASAPI playback position and account for endpoint padding if required. | High | Medium | Medium |
| P1 | Complete and validate the current profiler before using it: instrument presentation and measure observer overhead. | High | High | Low |
| P1 | Track arena high-water usage per scene and make allocation failure explicit and diagnosable. | High | Medium | Medium |
| P2 | Keep archive IDs and scene metadata generated from their canonical manifests; route new consumers through those contracts and their drift checks. | Medium | Medium | Low |
| P2 | Continue auditing assembly/C/C++ call sites against the centralized ABI contracts, especially stack alignment and ownership of borrowed buffers. | High | High | Medium |
| P2 | Keep hosted release checks separate from Windows desktop/D3D11/WASAPI qualification, and retain full-run evidence from a capable host. | Medium | Medium | Medium |
| P2 | Keep build and developer guidance synchronized with the owner-local CMake modules and current CLI behavior. | Medium | Medium | Low |
| P3 | Keep enhanced geometry confined to the Reference product; exact and Reference products share the validated project-owned tracker. | High | High | Low |

## Improvement roadmap

1. **Keep product boundaries explicit.** Engine and Demo source ownership and product composition now have separate CMake modules; the Reference product continues to share Demo scene code and is not an independent full-scene oracle.
2. **Close runtime synchronization evidence.** Compare render-buffer-published ModPos with endpoint playback position on a Windows desktop and retain the full audio-enabled eight-scene run record.
3. **Continue runtime diagnostics.** Add arena high-water and presenter-stage measurements only with bounded ownership and documented observer overhead.
4. **Maintain release assurance.** Run deterministic suites and static package checks separately from desktop, D3D11, WASAPI, performance, and physical DOS qualification.
5. **Keep Reference rendering independently configurable.** Preserve its enhanced geometry and AA modes behind Reference-only targets and options; the shipped executable remains exact-only. See [`ENHANCED_RENDERER.md`](ENHANCED_RENDERER.md).

## Initial audit limits (2026-11-19)

At audit time, `main` was one commit ahead of `origin/main` and the working tree was dirty. The profiler observations above apply to the current uncommitted worktree and may not describe the committed release. Vendored NASM and libxmp internals were treated as dependencies; their integration and build boundaries were reviewed. This report was saved at the user's request; production and reference source files were not changed, and no tests were run.

## Audio dependency follow-up (2026-11-28)

The C++ Reference host now forwards tracker operations to the same project-owned
NASM service used by exact VOODKA. The duplicate playback implementation,
`xmp_static` build edge, old libxmp-linked probes, and vendored libxmp tree have
been removed; XZ Embedded decoder sources are now owned under
`port/engine/core/assets/xz/`. Live differential results, frozen audio reports,
native benchmarks, the remaining old-reference PCM limitation, and current
validation status are tracked in
[`AUDIO_ENGINE_IMPLEMENTATION.md`](AUDIO_ENGINE_IMPLEMENTATION.md).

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
