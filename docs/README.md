# Documentation index

VOODKA is a preservation/reconstruction project: the 1996 MS-DOS demoscene
production and its 30th Anniversary native Windows x64 port. This directory
holds the reconstruction and validation notes for the active port.

## Active reference

| Document | Topic |
| --- | --- |
| [STARTUP_CONFIGURATION.md](STARTUP_CONFIGURATION.md) | native startup dialog options, persistence, ownership, fallback behavior, and validation |
| [ENGINE_DEMO_TOOLSET_ARCHITECTURE.md](ENGINE_DEMO_TOOLSET_ARCHITECTURE.md) | completed Engine/Demo/Toolset migration, verified current ownership, 109-item execution record, and remaining external qualification gates |
| [ENGINE_DEMO_TOOLSET_INVENTORY.md](ENGINE_DEMO_TOOLSET_INVENTORY.md) | generated configured CMake target/source/dependency and CTest inventory |
| [ENGINE_DEMO_TOOLSET_SYMBOL_BOUNDARIES.md](ENGINE_DEMO_TOOLSET_SYMBOL_BOUNDARIES.md) | active COFF imports/exports and Engine/Demo/Toolset dependency audit |
| [ENGINE_DEMO_TOOLSET_ASSET_BASELINE.md](ENGINE_DEMO_TOOLSET_ASSET_BASELINE.md) | generated VODKA/WORLD manifest mapping, original positional and port named-ID call sites, music identity, and protected-tree hashes |
| [ENGINE_DEMO_TOOLSET_RUNTIME_BASELINE.md](ENGINE_DEMO_TOOLSET_RUNTIME_BASELINE.md) | supervised eight-scene playback, per-scene frame/palette reconciliation, timing, and open runtime gates |
| [UNIFIED_PERSPECTIVE_PROJECTION_ARCHITECTURE.md](UNIFIED_PERSPECTIVE_PROJECTION_ARCHITECTURE.md) | source audit and staged plan for floating-point projection across all 3D scenes |
| [DEPTH_ORDERING_ARCHITECTURE.md](DEPTH_ORDERING_ARCHITECTURE.md) | source audit of painter sorting, per-pixel depth, scene coverage, and a prioritized migration plan |
| [LIGHTING_AND_SHADOWS_ARCHITECTURE.md](LIGHTING_AND_SHADOWS_ARCHITECTURE.md) | enhanced CPU lighting and shadow architecture, source audit, versioned input contract, implementation status, and remaining prioritized work |
| [ORIGINAL_VS_ENHANCED_RENDERER.md](ORIGINAL_VS_ENHANCED_RENDERER.md) | source-grounded side-by-side comparison of the DOS/exact and enhanced renderers |
| [`RENDERER_ARCHITECTURE.md`](RENDERER_ARCHITECTURE.md) | all-scene renderer assessment, current enhanced geometry routes, and migration record |
| [SPRITE_RENDERING_COMPOSITING_ARCHITECTURE.md](SPRITE_RENDERING_COMPOSITING_ARCHITECTURE.md) | pre-integration source audit plus the as-built sprite kernel, legacy scene routing, and enhanced composition pipeline |
| [SOFTWARE_SPRITE_COMPOSITING_TARGET_ARCHITECTURE.md](SOFTWARE_SPRITE_COMPOSITING_TARGET_ARCHITECTURE.md) | target architecture, implementation status, measured performance, open gates, and prioritized migration checklist |
| [MULTITHREADING_PERFORMANCE.md](MULTITHREADING_PERFORMANCE.md) | enhanced renderer worker scheduling, row resolve parallelism, matched per-scene and full-playback measurements, and open output-route limits |
| [MEMORY_PERFORMANCE.md](MEMORY_PERFORMANCE.md) | allocation ownership, arena/archive copy release, reusable FFT scratch, measured memory deltas, and remaining frame-path costs |
| [`ARCHITECTURE_ASSESSMENT.md`](ARCHITECTURE_ASSESSMENT.md) | whole-repository architecture review with dated current-status updates |
| [`NATIVE_CPP_MIGRATION_ARCHITECTURE.md`](NATIVE_CPP_MIGRATION_ARCHITECTURE.md) | read-only architecture analysis and incremental plan for migrating the Windows port from NASM to 100% MSVC C++ |
| [`CPU_RENDERER_MODERNIZATION.md`](CPU_RENDERER_MODERNIZATION.md) | CPU renderer kernel analysis, modernization options, and benchmark boundaries |
| [`GEOMETRY_PROCESSING_ARCHITECTURE.md`](GEOMETRY_PROCESSING_ARCHITECTURE.md) | geometry, clipping, precision, raster setup, and completed P0-P7 implementation checklist |
| [`GEOMETRY_PROCESSING_BASELINE.md`](GEOMETRY_PROCESSING_BASELINE.md) | P0 measurement baseline and verified P1–P7 geometry-processing results |
| [`GEOMETRY_NUMERIC_CONTRACTS.md`](GEOMETRY_NUMERIC_CONTRACTS.md) | enhanced geometry modules, per-scene contracts, numeric bounds, and failure rules |
| [`SOFTWARE_ANTIALIASING_ARCHITECTURE.md`](SOFTWARE_ANTIALIASING_ARCHITECTURE.md) | CPU anti-aliasing architecture, trade-offs, and prioritized validation plan |
| [TEXTURE_FILTERING_ARCHITECTURE.md](TEXTURE_FILTERING_ARCHITECTURE.md) | palette-aware filtering proposal, deterministic capture evidence, and implementation roadmap |
| [WATER_RENDERING_ARCHITECTURE_ASSESSMENT.md](WATER_RENDERING_ARCHITECTURE_ASSESSMENT.md) | source-grounded P2/P5/P7 water audit, bounds findings, and prioritized reusable-water roadmap |
| [WATER_RENDERING_SYSTEM_ARCHITECTURE.md](WATER_RENDERING_SYSTEM_ARCHITECTURE.md) | target architecture for a unified enhanced CPU water system: algorithms, interfaces, migration, and validation |
| [`BUILDING.md`](BUILDING.md) | Windows x64 prerequisites, CMake modules/build areas, run, test, and packaging guide |
| [AUDIO_ENGINE_IMPLEMENTATION.md](AUDIO_ENGINE_IMPLEMENTATION.md) | As-built dependency removal, tracker ownership, golden comparisons, benchmarks, validation, and remaining audio limitations |
| [AUDIO_ENGINE_ARCHITECTURE.md](AUDIO_ENGINE_ARCHITECTURE.md) | Superseded C99 tracker proposal retained for its asset and semantics analysis; implementation status is in the record above |
| [`ENHANCED_RENDERER.md`](ENHANCED_RENDERER.md) | default tiled CPU renderer for reference-executable 3D geometry and exact opt-out |
| [`PORTING_NOTES.md`](PORTING_NOTES.md) | Architecture, ABI, memory model, and hard-won invariants |
| [`ASSET_FORMATS.md`](ASSET_FORMATS.md) | reconstructed binary formats and color pipeline |
| [`ASSETS.md`](ASSETS.md) | the 76-entry archive inventory |
| [`2D_ASSET_CATALOG.md`](2D_ASSET_CATALOG.md) | source-grounded 2D format findings, lossless indexed-PNG export, and validation |
| [Offline 2D gallery](../assets/2d/index.html) | 468 generated PNG previews and palette swatches |
| [`WORLD_ARCHITECTURE.md`](WORLD_ARCHITECTURE.md) | swiatynia city and torus ustep village worlds |
| [`P4_P8_SCENES.md`](P4_P8_SCENES.md) | processorek Nevosolek and nad czerwonym lampa scene reconstruction |
| [`KNOWN_DIFFERENCES.md`](KNOWN_DIFFERENCES.md) | measured port differences and validation notes |
| [`FLASH_EFFECTS.md`](FLASH_EFFECTS.md) | palette/DAC flash timing |
| [`RECONSTRUCTION_PLAN.md`](RECONSTRUCTION_PLAN.md) | audit conclusions, decisions, and work ledger |

## Generated validation output

The ignored `port/build/` tree contains the current Release build and generated
evidence whose paths are recorded in active documentation, including selected
L15 capture/replay readbacks and P2 worker-scaling measurements. Preserve that
documented evidence while the associated lighting review gates remain open.
It is generated locally and is not part of the source-controlled deliverable;
rebuild or recreate it by following [`BUILDING.md`](BUILDING.md). Shareable
lighting review images in source control are under
[`lighting-shadow-captures/`](lighting-shadow-captures/).

Finalization audit (2026-12-03) removed 213 generated run directories that
were not referenced by active documentation (about 36.6 GB), along with the
generated Python bytecode cache. The current Release build and existing
documentation-referenced generated evidence were retained. A fresh Release
All build/test after cleanup passed 202 of 204 tests; the two skips were the
AVX2-only renderer crosscheck and the archival OMF repro, whose inputs are
unavailable. The cleanup does not close the open L15 visual, historical-parity,
synchronization, or performance gates. The build script's `-Clean` option
removes all of `port/build/`, including retained evidence. Release validation
and cleanup details are recorded in
[`LIGHTING_AND_SHADOWS_ARCHITECTURE.md`](LIGHTING_AND_SHADOWS_ARCHITECTURE.md).

A final maintenance pass removed one unreferenced generated PNG from the build
root and cleared the Python bytecode cache regenerated during validation. The
Release All build/test was rerun on 2026-12-03 with the same result: 202 passed,
two capability/input skips, and zero failures. Documented local rendering
evidence remains in place.

Finalization validation after the paired lighting-kernel work rebuilt Release
All and passed 202 of 204 tests. The only skips remain the AVX2-only renderer
crosscheck and archival OMF repro with unavailable inputs. The paired GGX
microbenchmark and its renderer-integration limitation are recorded in
[`LIGHTING_AND_SHADOWS_ARCHITECTURE.md`](LIGHTING_AND_SHADOWS_ARCHITECTURE.md#12.143).

The paired GGX evaluator now has a capability-gated enhanced-raster path. Its
P2 correctness gate and focused renderer/math tests pass. Same-binary full P2
profiles show lower paired lighting-worker cost, while stable whole-scene p99
qualification and broader visual approval remain open.
See [§12.144](LIGHTING_AND_SHADOWS_ARCHITECTURE.md#12144-capability-gated-paired-ggx-raster-integration-2026-12-03).
The paired/scalar renderer-fixture comparison matches the complete RGBA frame
and shows lower paired medians at one and four workers in three processes; the
evidence is documented in
[§12.146](LIGHTING_AND_SHADOWS_ARCHITECTURE.md#12146-pairedscalar-p2-adapter-fixture-benchmark-2026-12-03).
The full P2 profile evidence is recorded in
[§12.147](LIGHTING_AND_SHADOWS_ARCHITECTURE.md#12147-full-p2-pairedscalar-lighting-stage-profile-2026-12-03).
Three current-binary P3 paired four-worker runs now pass the pinned playback
and exact-control endpoint checks, with presentation and lit-renderer p99
below 16.667 ms on the Ryzen 5 3600; this is a single-scene, single-CPU result.
See [§12.148](LIGHTING_AND_SHADOWS_ARCHITECTURE.md#12148-current-binary-p3-paired-four-worker-playback-repeat-2026-12-03).
Current-binary P2 six-worker fixed and eight-worker adaptive repeats still miss
the 16.667 ms p99 goal; the adaptive lighting-rate action was active in all
three timing-only runs. The current-binary tile-claim sweep did not establish
a stable scheduler change. See [§12.149](LIGHTING_AND_SHADOWS_ARCHITECTURE.md#12149-current-binary-p2-worker-and-adaptive-follow-up-2026-12-03) and
[§12.150](LIGHTING_AND_SHADOWS_ARCHITECTURE.md#12150-current-binary-p2-tile-claim-batch-sweep-2026-12-03).
The current binary also completed a full paced P2 exact-control playback
smoke with 3,402 lit frames, no fallbacks or audio underruns, and inspected
moving 3D captures; see [§12.145](LIGHTING_AND_SHADOWS_ARCHITECTURE.md#12145-p2-playback-smoke-after-paired-ggx-integration-2026-12-03).

Generated evidence paths in older reports describe local run outputs and may
not be present in a later checkout. Check the path before relying on a capture;
the recorded test and benchmark results remain in the report text.

## Historical records

[`history/`](history/) holds superseded migration phases and planning records
kept for provenance. They document how the current port was reached but are
not active references; the authoritative state lives in the active documents
above and the release notes in the repository root.

- [`ENGINE_DEMO_TOOLSET_E03C_RUNTIME_VALIDATION.md`](ENGINE_DEMO_TOOLSET_E03C_RUNTIME_VALIDATION.md) — intermediate post-E03c playback checkpoint, retained as migration evidence and superseded for current runtime qualification by
  [`ENGINE_DEMO_TOOLSET_RUNTIME_BASELINE.md`](ENGINE_DEMO_TOOLSET_RUNTIME_BASELINE.md).

- `history/ASSEMBLY_MIGRATION_BASELINE.md` — Phase 0 baseline
- `history/ASSEMBLY_MIGRATION_PLAN.md` — the migration plan and risk ledger
- `history/ASSEMBLY_MIGRATION_PHASE1.md` — Phase 1 (D3D11/COM)
- `history/ASSEMBLY_MIGRATION_PHASE2.md` — Phase 2 (audio/tracker)
- `history/ASSEMBLY_MIGRATION_PHASE3.md` — Phase 3 (Win32/threads, callback
  integration)
- `history/RELEASE_COMPLETION.md` — migration completion record
- `history/EMBEDDED_COMPRESSION.md` — VPK1/XZ runtime payload design

## Release notes

The Windows port, its visual showcase, build instructions, and changelog live
in the root [`README.md`](../README.md).
