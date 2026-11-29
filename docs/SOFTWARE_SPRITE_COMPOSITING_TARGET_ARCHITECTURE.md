# Target Architecture: Software Sprite Rendering and Compositing

## Executive decision

Build one CPU-only 2D rendering subsystem for the enhanced renderer, with a
shared command model and specialized scalar/SIMD kernels. Keep the classic
renderer and its indexed framebuffer behavior as an isolated compatibility
path. The new system should preserve the existing palette-index operations
where they encode authored behavior, while adding a high-precision linear
color path for sprites that request smooth transforms, real alpha, or modern
blend modes.

The target has four important properties:

1. Scene code describes assets, transforms, layer order, and effects. It does
   not implement another per-pixel sprite loop.
2. The engine prepares and clips commands once, then routes them to a
   scanline, tiled, indexed, or RGBA kernel based on their declared semantics.
3. The enhanced renderer composites sprites into the same completed scene
   image as geometry, before post-processing and presentation.
4. Optimized kernels are accepted only against a scalar mathematical oracle
   and repeatable end-to-end benchmarks.

This document began as the target design. Implementation now exists in the
active Windows x64 port; the as-built status and remaining gates are recorded
below. The [sprite audit](SPRITE_RENDERING_COMPOSITING_ARCHITECTURE.md)
contains the pre-integration source inventory and the current implementation
summary.

## As-built implementation status

### Current architecture

The new subsystem lives in `port/engine/core/render/`. The bounded NASM
INDEX8 kernel is linked into both products; the scalar color compositor is
linked into the reference renderer and validation tools, while the shipped
exact product remains free of the C++ color path. It has two deliberately
distinct routes:

1. **Indexed compatibility route.** `VoodkaLegacyIndexedSpriteV1` describes a
   bounded INDEX8 operation. The scalar oracle and NASM kernel implement copy,
   key skip, and modulo index offset with stride validation, clipping, overlap
   handling, and scalar tails. Runtime selection checks SSE2/AVX2 and OS vector
   state once and caches the backend. The migrated P1/P2/P3/P4/P5/P8 call sites
   preserve their original keys, index operation, draw order, and timing.
2. **Enhanced color route.** `VoodkaSpriteAssetViewV1`,
   `VoodkaSpriteCommandV1`, and `VoodkaSpriteTargetV1` describe immutable source
   views, double-precision affine transforms, clip, filter, tint, blend, and
   optional depth. The scalar compositor uses linear-light premultiplied
   UNORM16, Q32.32 affine stepping, and checked target bounds. Camera-space
   quads share the enhanced camera frustum clipper and enter the same command
   stream as convex projective polygons carrying q/uq/vq. A dispatched
   exact SSE2/AVX2 span kernel accelerates linear-premultiplied RGBA16
   source-over for integer-positioned assets; transforms, filters, depth, and
   other blend modes retain the scalar reference. A specialized
   integer-positioned indexed-to-sRGB kernel handles the current opaque/keyed
   scene sprites without allocating a full-frame color scratch buffer.

The reference renderer records legacy indexed operations and generic V1
commands in one bounded, ordered stream. Legacy records retain their palette
snapshot and must replay to the final indexed framebuffer before the enhanced
route can use them. Generic commands validate without drawing and retain their
source view until frame preparation; indexed generic assets snapshot their
768-byte palette. On a matching enhanced frame, the ordered stream composes
into a retained linear-premultiplied RGBA16 surface before conversion to the
RGBA8 output and configured post-filter. Generic color batches use direct
ordered composition for small work and stable 32x32 bins for sufficiently
large multiworker batches; each tile owns its color and depth samples and
replays intersecting commands in submission order. At internal scale 1,
depth-enabled commands import the enhanced inverse-depth surface as
conventional `z=1/q`. This route is available only when the indexed frame
matches the enhanced frame's compatibility image. This general path currently
uses one full logical-frame scratch surface (512,000 bytes at 320x200). Legacy-only
frames keep the specialized direct or tiled palette kernel and avoid that
scratch. Depth-enabled sprite batches add one 256,000-byte float plane at this
logical resolution; both capacities participate in the enhanced renderer's
64 MiB frame-storage budget.

If unrecorded indexed writes, replay mismatch, or palette mismatch force the
compatibility route, legacy commands are omitted from the late layer because
they are already present in the indexed framebuffer; accepted generic commands
are applied over its resolved RGBA image. Malformed compatibility profiles
retain their established immediate fallback behavior. The stream holds at most
64 records. If the enhanced frame is ineligible and exact indexed output must be
selected, depth-enabled generic commands are discarded with the enhanced batch
rather than blended against invented depth; non-depth generic commands still
compose over the resolved compatibility image.

The generic V1 API supports INDEX8, MASK8, RGBA8, and linear premultiplied
RGBA16; source-over, add, subtract, multiply, screen, overlay, soft-light,
hard-light, min, max, difference, and custom factors; nearest, bilinear,
Mitchell bicubic, and linear-premultiplied trilinear mip sampling; tint; 2x2
edge coverage; and float depth test/read/write. Palette-aware sprite mip chains
use an 8 MiB bounded LRU and include asset identity and palette identity/epoch
in their cache key. These features are implemented and tested as reusable API
capabilities. Current P1-P8 scene adapters still request historical binary
coverage; no current scene requests arbitrary alpha or a new blend mode.
World-space sprite submission and depth are available to enhanced clients
through the camera-quad adapter; no authored demo scene has migrated to that
opt-in API.

The sprite mip implementation remains independent from the enhanced geometry
sampler's mip/filter code and cache. The two samplers intentionally share the
linear transfer tables, palette color interpretation, and capability
discovery, but retain their own filtering loops and mip caches. Geometry
sampling consumes perspective-correct derivatives and resolves indexed
material/shade state during rasterization; affine sprites use inverse mapping,
while projective sprites interpolate q/uq/vq and recover perspective-correct
texture coordinates. Both sprite paths filter alpha-safe linear-premultiplied
texels before compositing. Forcing geometry and sprites into one sampler would
add conversions and conditional work to both hot loops, while their storage
contracts remain different.
A cross-path palette-edge fixture now verifies their bilinear linear-light
results within one RGBA8 code value when geometry shading is matched. The
geometry filter and sprite filter workloads are benchmarked independently; the
numbers are not presented as a direct comparison because they rasterize
different primitives and output contracts. The sprite API does not expose
anisotropic or EWA filtering. The camera-quad adapter clips against the active
enhanced camera profile, projects to 24.8 screen coordinates, and submits up to
11 convex vertices to the sprite compositor. The compositor fans the polygon
into shared top-left edge setups, interpolates q/uq/vq, and reuses the sprite
sampler, blend modes, and optional float depth target. Weighted blended OIT is
not implemented; stable ordered compositing remains the behavior for
transparent sprites.

### Source map

| Layer | Current source |
| --- | --- |
| Versioned records, enums, ABI checks, math API | [software_sprite_compositor.h](../port/engine/core/render/software_sprite_compositor.h) |
| Scalar validation, transforms, sampling, mip generation, blending, SIMD dispatch and direct palette path | [software_sprite_compositor.cpp](../port/engine/core/render/software_sprite_compositor.cpp) |
| Sprite mip-chain identities, synchronized shared ownership, and bounded LRU eviction | [software_sprite_mip_cache.h/.cpp](../port/engine/core/render/software_sprite_mip_cache.h) |
| Exact SSE2 and AVX2 premultiplied source-over spans | [software_sprite_blend_sse2.cpp](../port/engine/core/render/software_sprite_blend_sse2.cpp), [software_sprite_blend_avx2.cpp](../port/engine/core/render/software_sprite_blend_avx2.cpp) |
| INDEX8 scalar oracle and x64 SIMD kernel | [software_sprite_blit.asm](../port/engine/core/render/software_sprite_blit.asm) |
| Shared NASM command layout/macros | [software_sprite_compositor.inc](../port/engine/core/render/software_sprite_compositor.inc) |
| Enhanced command capture, palette validation, batch composition and fallback | [enhanced_renderer.cpp](../port/platform/enhanced_renderer.cpp) |
| Generic affine and projective sprite submission ABI, camera-quad adapter, with exact-mode unsupported stubs | [enhanced_renderer.h](../port/platform/enhanced_renderer.h), [demo_compatibility_abi.h](../port/demo/voodka/compatibility/demo_compatibility_abi.h), [enhanced_renderer_stub.asm](../port/demo/voodka/compatibility/enhanced_renderer_stub.asm) |
| Post-filter handoff | [aa_post_filter.cpp](../port/platform/aa_post_filter.cpp) |
| Scalar, SIMD, color, transform and edge tests | [software_sprite_compositor_selftest.cpp](../port/tools/validate/software_sprite_compositor_selftest.cpp) |
| Enhanced integration, batch determinism and crossover tests | [enhanced_renderer_sprite_selftest.cpp](../port/tools/validate/enhanced_renderer_sprite_selftest.cpp), [enhanced_renderer_test_support.h/.cpp](../port/tools/validate/enhanced_renderer_test_support.h) |
| C ABI ownership and exact/reference sprite provider checks | [check_asm_abi.py](../port/tools/validate/check_asm_abi.py), [check_demo_compatibility_providers.py](../port/tools/validate/check_demo_compatibility_providers.py) |

### Measured evidence and open gates

The Release configuration used VS18/MSVC 14.52.37025, vendored NASM, and an
AMD Ryzen 5 3600. The compositor benchmark used eight warmups and seven
alternating sample pairs. In the recorded run, the assembly INDEX8 kernel was
16.98x faster than the scalar C++ oracle for the 64x50 keyed P4-sized workload,
19.13x for 64x64 keyed copy, 15.28x for 64x64 keyed index-add, 21.39x for
256x200 keyed copy, and 41.14x for 256x200 opaque index-add. The 8x8 opaque
case was 0.83x (slower), which is why small work remains on the scalar route.
The legacy sprite tile crossover is a synthetic batch of sixteen 64x50 sprites;
its paired measurements vary with host scheduling and are not used as a scene
speedup claim. The generic 16-sprite test uses 32x32 tile bins with depth writes
enabled and confirms byte-identical serial/four-worker output. Scene adapters
currently submit one sprite at a time and use the direct route.

The linear source-over span benchmark selects AVX2 on this Ryzen 5 3600. Four
Release runs measured 8x8 at 4.91x/4.94x/4.62x/4.68x, 64x50 at
5.14x/4.78x/4.53x/4.63x, and 256x200 at 4.86x/5.01x/4.47x/4.84x versus the
scalar span oracle. Paired medians were stable for the scene/large cases (up to
7.8% median absolute deviation). The kernel is exact
against the scalar oracle for 514 span lengths including unaligned input,
misaligned target storage, malformed premultiplied RGB components, and scalar
tails. The full compositor fast-path fixture also matches the scalar output
including clipping and row padding. These are operation-level measurements;
no current authored scene submits this RGBA16 asset format, so they do not
claim a whole-scene speedup.

The sprite sampler benchmark uses a 128x128 linear-premultiplied image scaled
to a clipped 64x50 target, with a warm mip cache and scalar compositor. The
measured median times were 124.5 us nearest, 317.6 us bilinear, 1,224.0 us
Mitchell bicubic, and 555.2 us trilinear (7 samples, 12 frames per sample).
MAD was 1.8-8.7%. This fixture measures the affine sprite sampler end to end;
the geometry sampler's independent stress measurements are in
[TEXTURE_FILTERING_ARCHITECTURE.md](TEXTURE_FILTERING_ARCHITECTURE.md), and are
not cross-compared as equivalent workloads.

On 2026-11-29, the sprite mip cache was moved behind its own internal module.
On the same Release host, warm trilinear affine sampling measured 557.6 us
before and 561.4 us after; the nearest, bilinear, bicubic, and projective cases
had mixed variation. All sampler and projective output checksums matched. This
was an ownership and maintenance refactor, with no performance gain claimed.

The projective-sprite stress benchmark rasterizes a 128x128 premultiplied image
over most of a 320x200 target. In the latest run on the same host, median time
was 6.34 ms for nearest/binary coverage, 9.46 ms for bilinear/binary, 34.07 ms
for bilinear/four-sample shading, and 12.33 ms for bilinear geometry coverage.
The geometry-coverage variant was 2.76x faster than four-sample shading for
this fixture, with 2.2% versus 1.2% MAD. These are microbenchmark results, not
a whole-scene claim; 12.33 ms uses most of a 70 Hz frame budget, so four-sample
shading remains available where independently filtered edge samples are
required and generic full-screen use is not enabled by default.

The pre-sprite baseline at commit `a3fc231` and the current revision were built
with the same VS18/MSVC 14.52.37025 and vendored NASM configuration on this
Ryzen 5 3600. Two 128-triangle `mixed-128` benchmark runs per revision used the
same deterministic workload and produced identical checksums and sample
counts at 320x200, 640x400, and 1280x800. Median-of-two p50 frame time changed
between -6.97% and +5.05% across worker counts and scales, with mixed direction
by worker count. Three sequentially alternating `--output-modes` baseline and
current captures measured RGBA8 p50 medians of 20.59 / 20.72 ms at 320x200,
78.38 / 77.67 ms at 640x400, and 313.13 / 302.47 ms at 1280x800 (+0.6%,
-0.9%, and -3.4% at 1x/2x/4x). The
corresponding median-of-capture p95 values were 22.22 / 22.53 ms, 84.14 /
85.69 ms, and 333.33 / 329.95 ms (+1.4%, +1.9%, and -1.0%). One 2x capture
still had a +24.0% paired p95 outlier, so the per-capture 5% p95 gate is not
qualified. These geometry-only cases submit no sprite commands, so they are a
non-regression control rather than a sprite throughput claim. They also exceed
the 14.29 ms 70 Hz budget. Earlier P2/P4/P5/P8 no-AA scene replays exceeded
that budget in several scenes, which remains a separate whole-scene performance
limitation. The kernel benchmarks demonstrate workload-specific sprite gains
only.

### Paired sprite-bearing scene timing

To measure the migrated sprite routes, the pre-sprite `a3fc231` worktree and
current Release build were run through the same `aa_benchmark.ps1` exact plus
enhanced `none` scenarios on P1/P2/P3/P4/P5/P8. Both builds used the same VS18,
MSVC 14.52.37025, vendored NASM, Ryzen 5 3600, one worker, and four repetitions.
P1/P3/P4/P8 reused the baseline-seeded QPC timelines; P2/P5 used their checked-in
timeline fixtures. The P1/P3/P4/P8 runs are under
`port/build/sprite-baseline-core-r4/` and
`port/build/sprite-current-core-r4/`; the P2/P5 runs are under
`port/build/sprite-baseline-p2p5-r4/` and
`port/build/sprite-current-p2p5-r4/`.

The cross-build comparison aligned 19,928 presentation records. It found no
unmatched records and no index-frame or palette-hash mismatches. The table
reports the median of the four per-capture warm render-plus-resolve p50/p95
values, and the paired relative change from baseline:

| Scene | p50 baseline / current (ms) | p50 change | p95 baseline / current (ms) | p95 change |
| --- | ---: | ---: | ---: | ---: |
| P1 | 6.393 / 6.742 | +5.47% | 7.904 / 8.278 | +4.73% |
| P2 | 18.209 / 18.740 | +2.91% | 23.186 / 23.194 | +0.03% |
| P3 | 2.941 / 2.706 | -8.01% | 4.002 / 3.784 | -5.45% |
| P4 | 15.262 / 15.519 | +1.68% | 17.826 / 18.097 | +1.52% |
| P5 | 6.841 / 6.700 | -2.05% | 16.384 / 16.034 | -2.14% |
| P8 | 12.654 / 12.094 | -4.43% | 14.853 / 14.555 | -2.01% |

All six scene p95 medians meet the 5% non-regression gate. P1's p50 median is
5.47% higher, and individual capture p95 values have more scheduling noise than
the four-capture median; retain the per-capture spread in the benchmark CSVs
before generalizing this result to other hosts. P2/P4 and parts of P5/P8 also
remain above the 14.29 ms 70 Hz CPU budget in this single-worker profile. This
is a CPU stage measurement with the presentation clock excluded, not a playback
miss count. P6/P7 were not included because their scene-specific effects are
not on the migrated sprite kernel path.

The current RGBA8 `coverage4` route was separately exercised on P2/P4/P5/P8
with no renderer or AA fallback. Single-worker p95 render-plus-resolve ranged
from 49.069 to 60.683 ms on P2/P4, 39.888 to 40.495 ms on P5, and 41.924 to
43.841 ms on P8 across two captures. Automatic-worker P2 measured 15.037 and
15.422 ms p95; P5 measured 19.983 and 20.146 ms. Those P2/P5 quality-mode
captures exceed 14.29 ms and are not a 70 Hz qualification. The existing
indexed-output full-playback coverage4 result in
[SOFTWARE_ANTIALIASING_ARCHITECTURE.md](SOFTWARE_ANTIALIASING_ARCHITECTURE.md)
is a separate configuration and must not be used as evidence for RGBA8 output.
These AA benchmark profiles establish route activation and timing; they do not
replace a reviewed RGBA visual reference comparison.

The enhanced output-mode benchmark reported working-color allocations of
384,000 / 1,536,000 / 6,144,000 bytes at scale 1/2/4, plus a 256,000-byte
logical RGBA8 output at every scale. Generic sprite composition adds its
512,000-byte logical linear-premultiplied target and, only for depth commands,
a 256,000-byte float depth plane; these capacities are included in the
renderer storage-budget check. This reports allocation capacity, not measured
DRAM bandwidth or process peak working set.

Exact scene captures ran for all eight parts, and every first-frame
index-plus-palette record matches its checked-in P1-P8 fixture hash. The full
Release scene suite also passed enhanced and reference P1-P8 integration checks,
plus the classic P2/P4/P5 and full-frame P4 gates. This proves host exact-route
parity at the recorded checkpoints; it is not DOSBox, physical DOS hardware, or
analog VGA qualification. The current Release CTest registry has 174 tests:
172 passed, the CPU renderer SIMD check skipped because that target reports
AVX2 unavailable, and palette extraction skipped because the provenance OMF
inputs are absent. There were no failures. The
`port/build.ps1 -Config Release -Test -TestSuite All` wrapper could not identify
the installed VS18 instance in this environment; the configured VS18 2026 tree
was built successfully with CMake/MSBuild and the same full CTest registry was
run directly. Memory-capacity checks include the compositor's retained color
and depth buffers. Matched whole-scene timing now covers all six scenes that
submit the migrated indexed sprites, with the results above. Hardware-counter
memory-bandwidth measurement remains open: Windows Performance Recorder exposed
cache and AMD memory-controller PMC sources, but the unprivileged counter
configuration attempt failed; a follow-up session check confirmed no PMC
profile was left running. The failure means no measured DRAM bandwidth or cache
miss result is available. The seeded affine/clip canary corpus and generic
command integration passed their focused compositor and enhanced-renderer
tests; enhanced serial and parallel suites also pass mixed ordering and
indexed-fallback composition.

## Existing architecture and reusable work

### Pre-integration source-grounded state (2026-11-25)

The current sprite/effect path is predominantly 320x200 INDEX8 plus a
scene-owned RGB6 palette. Sprites are raw indexed frame planes with key values
tested by scene-specific loops. P7's phase mixer is a binary nonzero-index
select; P1/P3/P6 palette-index arithmetic and the DAC palette fades are
different operations, not general RGB blending. The audit documents the P1-P8
inventory, scene order, key values, and the P2/P3/P5/P8 edge-pixel invariant.

Before the implementation update above, there was no reusable sprite transform
or source-over interface.
P2/P3/P4/P5/P8 retain separate keyed blitters, and P1 has a separate
variable-sized logo path. The reference pass plan is metadata; the assembly
scene routines still own execution. In explicit enhanced RGBA output, sprites
written directly to the indexed target after geometry can be absent from the
already-produced RGBA frame. See the
[source audit](SPRITE_RENDERING_COMPOSITING_ARCHITECTURE.md#source-confirmed-limitations-and-defects).

### Enhanced facilities to extend

This design is an extension of existing software-renderer facilities, not a
second geometry or texture engine:

| Existing facility | Reuse in the sprite subsystem |
| --- | --- |
| Enhanced renderer accepts indexed textures with palette identity/epoch, immutable frame-lifetime views, wrap policy, and versioned sampler state. See [enhanced_renderer.h](../port/platform/enhanced_renderer.h#L354). | Extend the versioned texture/asset view with alpha mode and color encoding. Reuse palette epochs, content identity, validation, mip-cache invalidation, and sampler selection. Do not average palette indices. |
| The enhanced triangle sampler already supports nearest, bilinear, trilinear, bounded anisotropy, and capped EWA; mip levels may be generated or supplied. See [sampler contract](../port/platform/enhanced_renderer.h#L423) and [TEXTURE_FILTERING_ARCHITECTURE.md](TEXTURE_FILTERING_ARCHITECTURE.md). | Route transformed sprites through the same texel sampling and palette-aware filtering implementation. A sprite transform supplies its own UV derivatives; it does not need a duplicate filter stack. |
| The reference rasterizer has 16x16 tiles by default, a worker executor, optional depth, and tile work diagnostics. See [enhanced_renderer.cpp](../port/platform/enhanced_renderer.cpp#L64) and [tile binner](../port/platform/enhanced_tile_binner.h). | Reuse tile ownership, ordered per-tile work, worker contexts, depth storage, and frame timing. Add sprite command preparation and binning to the frame pipeline. |
| Enhanced output supports indexed, ordered-dither, and RGBA8 sRGB modes, plus compatibility/display-RGB/linear-light color modes. See [enhanced_renderer.h](../port/platform/enhanced_renderer.h#L77) and [RGBA output contract](../port/platform/enhanced_renderer.h#L460). | Keep indexed output as the exact-style route. Add a high-precision scene-color intermediate for enhanced composition, then use the existing final output and presentation modes. |
| Geometry antialiasing and the RGBA post-filter are configured separately. See [SOFTWARE_ANTIALIASING_ARCHITECTURE.md](SOFTWARE_ANTIALIASING_ARCHITECTURE.md). | Reuse the existing coverage/sample policy and run post-filters after all sprite and geometry layers are complete. |
| The reference renderer has scalar, SSE2, and AVX2 filter backends. Its measurements show that automatic dispatch can correctly retain scalar when SIMD is not faster. See [TEXTURE_FILTERING_ARCHITECTURE.md](TEXTURE_FILTERING_ARCHITECTURE.md). | Use the same measured-dispatch approach. Do not assume AVX2 or a wider vector path wins for sparse, tiny sprites. |
| The shared Engine CPU dispatcher currently exposes scalar/AVX2 selection for reusable math kernels. See [cpu_dispatch.asm](../port/engine/core/math/cpu_dispatch.asm#L1). | Consolidate feature discovery and dispatch policy with the existing reference filter backend over time; do not perform CPUID checks inside a draw loop. |

The enhanced geometry texture view remains indexed/RGB oriented and does not
define general sprite alpha or blend state. The new sprite V1 API is separate
from that geometry ABI. Existing D3D11 code remains presentation-only; sprite
sampling, rasterization, depth, and compositing stay on the CPU.

## Architectural decisions

| Decision | Choice | Reason |
| --- | --- | --- |
| Classic renderer | Keep the original indexed call paths unchanged. | Exact palette indices, ordering, retrace timing, and visible pixels are the compatibility contract. |
| Enhanced sprite API | One versioned command/asset model, with indexed and RGBA backends. | Scene adapters stop owning pixel loops while retaining animation and authored order. |
| Working color | Premultiplied linear UNORM16 RGBA for ordinary SDR compositing. | 16-bit channels give finer intermediate precision than RGBA8 while requiring half the storage of RGBA32F and avoiding per-operation 8-bit banding. |
| HDR | Defer a general HDR target. Add RGBA16F/float only if an authored effect needs values above 1 or negative intermediates. | Current assets and palette output are SDR; a second numeric model would add conversion and SIMD complexity without current content requiring it. |
| Sampling | Reuse the existing enhanced sampler, palette-aware mip generation, and bounded advanced filters. | The costly filter logic already exists and is validated for geometry textures. |
| Transforms | Double precision at submission/preparation; quantize prepared screen-space increments to signed 32.32 fixed point. | High subpixel precision and repeatable raster stepping without double arithmetic per pixel. |
| Antialiasing | Pixel-art mode stays integer-aligned/nearest. Smooth transformed sprites use the existing coverage sample policy. | These are different artistic goals; one global filter cannot satisfy both. |
| Transparency | Stable ordered compositing is the default. Weighted blended OIT is optional and explicitly approximate. | Painter order is the intended 2D behavior; exact order-independent transparency costs more memory and is unnecessary for current sprites. |
| Parallelism | Tile ownership with stable command order inside each tile. | Different tiles write disjoint pixels; overlapping transparent commands retain deterministic order. |
| SIMD | Scalar oracle, SSE2 baseline on supported x64, optional AVX2; any further ISA is benchmark-gated. | Existing measurements show that SIMD can regress some workloads. |
| Legacy palette | Palette-linked content carries a color-profile and palette epoch. Exact output keeps current DAC expansion unchanged. | Correct enhanced blending needs an explicit transfer function without silently changing the classic result. |

## High-level rendering pipelines

The compatibility and enhanced pipelines share asset descriptions and
diagnostics, but not the final pixel contract.

```mermaid
flowchart LR
    A[Raw indexed or RGBA asset] --> B[Immutable asset registry]
    B --> C[Scene submits versioned sprite command]
    C --> D[Validate, transform, cull, clip]
    D --> E{Renderer route}
    E -->|Classic or exact opt-out| F[Existing INDEX8 scene routines]
    F --> G[INDEX8 frame plus RGB6 palette]
    G --> H[Existing palette presenter]
    E -->|Enhanced reference renderer| I[Prepared sprite and geometry commands]
    I --> J[Stable tile bins and depth/layer passes]
    J --> K[INDEX8 compatibility plane when required]
    J --> L[Linear premultiplied RGBA16 scene color]
    K --> M[Palette epoch resolve and ordered composite]
    L --> M
    M --> N[Post-AA and final encode]
    N --> O[Existing window presenter]
```

The per-command path is:

```mermaid
flowchart TD
    A[Asset handle and immutable view] --> B[Check extent, format, key, palette and lifetime]
    B --> C[Build transform and conservative bounds]
    C --> D{Target-space class}
    D -->|2D affine| E[Inverse-map scanline or tile rasterizer]
    D -->|Camera-space quad| F[Shared frustum clip and q/uq/vq projection]
    E --> G[Sample: nearest, bilinear, mip, anisotropic or EWA]
    F --> G
    G --> H[Apply key or mask coverage and tint]
    H --> I[Depth test if explicitly enabled]
    I --> J[Blend in declared color space]
    J --> K[Linear scene-color target]
    K --> L[Post-processing, quantization or RGBA8 sRGB encode]
```

No operation in these diagrams requires GPU rendering. The platform presenter
only displays the completed CPU frame.

## Modules, ownership, and dependencies

| Module | Responsibility | Must not own |
| --- | --- | --- |
| Asset registry and decoder | Validate immutable source extent, format, alpha mode, palette identity/epoch, mip metadata, and content version; cache converted views by complete identity. | Scene animation, draw order, or per-frame heap allocation. |
| Sprite command API | Accept versioned POD commands and asset handles; validate enum ranges and retain commands in frame-owned fixed-capacity/arena storage. | Pixel loops or global mutable scene state. |
| Transform and visibility preparation | Compose local/world/camera transforms, reject singular transforms, clip to viewport/frustum, compute conservative bounds and UV/depth derivatives. | Color blending or asset decoding. |
| 2D rasterizer | Rasterize affine sprites with top-left edge rules and fixed-point incremental UV; prepare tile spans. | Palette policy or scene timing. |
| World-sprite adapter | Convert a camera-facing or arbitrary planar sprite to the existing clipped triangle path and perspective-correct UV attributes. | A second camera, projection, or mip/filter implementation. |
| Sampler | Reuse nearest/bilinear/trilinear/anisotropic/EWA and palette-aware lookup/mip code; expose RGBA and indexed sampling through one typed result. | Scene selection or destination blending. |
| Pixel conversion and color tables | Decode source transfer functions, expand DAC6 under the selected profile, apply tint, and encode the final output. Cache LUTs by profile and palette epoch. | Scene pass ordering. |
| Blend kernels | Implement exact indexed operations, premultiplied linear source-over, named blend modes, and validated factor blending. Provide scalar reference and dispatched optimized kernels. | Asset transforms or worker scheduling. |
| Layer/depth compositor | Execute palette barriers, opaque/cutout, transparent, and overlay passes in stable order; use optional depth according to the command. | Scene-specific animation logic. |
| Tile executor and diagnostics | Reuse current worker pool and tile ownership; collect opt-in command, overdraw, clip, cache, and stage timing counters. | Reordering noncommutative blend operations. |
| Demo scene adapters | Preserve P1-P8 frame choice, VBL/ModPos timing, and authored sequence; submit commands/effect kernels. | Reimplementing common sprite sampling or compositing loops. |
| Platform output | Run post-filters after composite, perform final indexed/RGBA conversion, and hand off a completed frame. | Drawing individual sprites or using GPU blend state. |

The dependency direction is Asset → Command → Preparation → Raster/Sampler →
Blend/Layer → Output. Scene adapters call into the command API; Engine modules
do not call back into P1-P8. The current static pass-plan metadata must become
either a diagnostic projection of commands that actually execute or be
retired. It must not become a competing scheduler.

## Asset and command contracts

### Sprite asset descriptor

Assets remain immutable and row-major. Existing archive bytes do not need to
change; descriptors attach interpretation to a bounded view.

```text
SpriteAssetV2
  handle: AssetId
  content_identity: uint64
  pixel_format: INDEX8 | MASK8 | RGBA8_SRGB | RGBA16_LINEAR
  alpha_mode: OPAQUE | COLOR_KEY | COVERAGE_MASK | STRAIGHT | PREMULTIPLIED
  width, height, row_stride, frame_count, frame_stride: uint32
  palette_identity, palette_epoch: uint64
  key_index: uint8, key_enabled: uint32
  color_encoding: VGA_DAC_COMPAT | SRGB | LINEAR
  quality_hint: PIXEL_ART | SMOOTH_COLOR | LOOKUP_DATA
  mip_chain: immutable optional view
SpriteCommandV2
  asset: AssetId; frame: uint32
  target: SCENE_INDEX | SCENE_COLOR | AUXILIARY
  coordinate_space: SCREEN | CAMERA | WORLD
  transform: affine 3x3 or world 4x4
  clip: signed integer rectangle
  layer_id, submission_ordinal: uint32
  sampler, wrap_u, wrap_v
  blend_state, tint_linear_rgba
  depth_policy: DISABLED | TEST_READ | TEST_WRITE
  coverage: OPAQUE | KEYED | MASKED | ALPHA
```

This is a contract sketch, not a source implementation. The shipped C ABI
should use struct_size, version, reserved-zero fields, fixed-width integers,
and static layout assertions, following existing enhanced API conventions.
Pointers and mip data must remain immutable until frame completion; an asset
handle is preferable to copying raw pointers into every command.

Validation rejects:

- overflow in frame offset, last-row extent, or palette lookup;
- row_stride smaller than width or frame_stride smaller than the full plane;
- a key mode on a format without indices, or alpha metadata on an opaque view;
- unsupported blend/filter/space enum values and nonzero reserved fields;
- a world-space command without a valid camera and declared depth policy;
- a nonfinite or singular transform and bounds outside representable limits.

### Command batching and scene state

Scene code computes animation frame, layer, and transform from its own state,
then submits commands in original order. The renderer assigns a monotonically
increasing frame-local ordinal. Submission is allocation-free after frame
capacity is prepared. Commands may be grouped by adjacent compatible state to
amortize setup, but no transparent or index-dependent command may be reordered
across an overlapping command.

Cache keys include content identity, pixel format, alpha mode, color profile,
palette identity and epoch, and mip-generation parameters. Replacing bytes
requires a new content identity. Palette changes invalidate only palette-
dependent resolved/mip data, not the original indexed asset.

## Coordinate transforms, rasterization, and visibility

### Screen-space affine sprites

The forward transform maps source edge coordinates to destination coordinates:

**x_d = a x_s + c y_s + t_x**

**y_d = b x_s + d y_s + t_y**

For a nonsingular transform, preparation computes the inverse once. Raster
samples are evaluated at destination pixel centers (x+0.5, y+0.5), inverse
mapped to source space, then sent to the selected sampler. The determinant
is ad-bc; a zero or configured near-zero determinant rejects the command.
The transform supports fractional translation, nonuniform scale, rotation,
reflection, and shear.

Preparation transforms the four source rectangle corners, computes a
conservative half-open integer bounding box, intersects it with the viewport
and caller clip, and rejects empty bounds. Each row computes the first inverse
sample and advances source U/V by fixed increments. Convert the prepared
inverse and increments to signed 32.32 fixed point with round-to-nearest-even.
Use checked setup arithmetic; no floating-point transform or division occurs
per pixel.

The affine quad uses a deterministic top-left edge rule so adjacent commands
do not double-cover a shared edge. A simple axis-aligned integer opaque sprite
may use the faster row-copy kernel after the same validation/clipping stage.
Pixel-art policy can snap the transform origin to integer coordinates; smooth
policy retains fractional positions.

### World-space and perspective sprites

World sprites are planar geometry, not a second camera system. The enhanced
camera-quad ABI accepts four camera-space XYZ/UV vertices and uses the same
active projection, depth conversion, frustum planes, and polygon clipper as
camera-space geometry. Clipped vertices are projected to signed 24.8 logical
pixels and queued as a convex 3..11 vertex polygon with reciprocal depth and
UV-over-depth values. The shared sprite compositor fans that polygon into
triangles and uses the geometry raster setup's fixed-point top-left edge rule;
the sprite asset formats, filters, alpha math, blend modes, layer order, and
depth policy remain in the sprite subsystem. This keeps camera clipping and
coverage consistent without routing a sprite through indexed material shading.

Screen-space projective polygons may use the lower-level projected-polygon
submission ABI. The caller owns the projected q/uq/vq values and must provide a
convex polygon in consistent winding. The renderer validates the bounds,
source rectangle, positive depth, and convexity before modifying its target.
Affine sprite commands remain the simpler route for translation, reflection,
scale, rotation, and shear.

### Clipping and culling

- Reject invalid/fully transparent frame metadata and off-screen transformed
  bounds before binning.
- Intersect the transformed bounding box with viewport, layer clip, and
  optional UI scissor once. Derive source start coordinates from the clipped
  destination; do not branch on bounds for every pixel.
- For world sprites, use frustum clipping and tile bounds before raster work.
- Per-tile opacity summaries or sparse row spans may skip empty blocks; build
  them at asset registration only when profiling shows value.
- Treat clip as half-open [left,right) × [top,bottom). Signed origins are
  valid; pointer arithmetic is formed only after the clipped rectangle is
  inside the target.

### Depth and visibility policy

Screen-space sprites default to no depth test and no depth write. World sprites
must choose one of:

- **Overlay:** ignore depth and draw in the declared overlay pass.
- **TestRead:** compare against opaque geometry depth; never modify it.
- **TestWrite:** compare and update depth for opaque/cutout texels.
- **TransparentTest:** compare against opaque depth but do not write; then
  participate in stable transparent ordering.

Depth uses the enhanced renderer's positive-view-depth/inverse-depth convention
and the same tie rule as geometry. For cutout sprites, key/mask rejection
happens before depth write. For blended sprites, depth-write is off by default.
If a scene has no reliable geometry depth, world sprites must use the declared
painter/layer route until that scene's depth contract is established.

## Texture sampling and antialiasing

### Filter policy

| Filter | Selection | Correctness and cost |
| --- | --- | --- |
| Nearest | Default for all existing VGA/pixel-art assets and exact compatibility. | Preserves palette indices and hard pixel edges; lowest cost. Integer-aligned positions give pixel-perfect output. |
| Bilinear | Smooth-color magnification and optional smooth subpixel sprite movement. | Four taps, visually smooth; must interpolate linear premultiplied color and coverage, never raw palette indices. |
| Bicubic | Explicit high-quality magnification preset for authored smooth images. | Sixteen taps; use a bounded Mitchell-Netravali kernel (B=C=1/3) to limit ringing. Clamp alpha to [0,1] and premultiplied RGB to [0,alpha] after reconstruction. Do not make it the default for pixel art. |
| Mipmapped trilinear | Isotropic minification using the existing palette-aware generated/supplied mip chain. | Prevents aliasing and reduces source bandwidth; mip levels are built in linear premultiplied color or with the existing palette-aware indexed policy. |
| Anisotropic/EWA | Oblique or strongly anisotropic footprints when requested and within the existing quality budget. | Reuse the current bounded probes/EWA taps and deterministic fallback. Avoid a new unbounded per-pixel filter. |
| Supersample/area | Optional quality mode for severe minification or reference capture. | High cost and temporary sample storage; allocate only under an explicit frame quality budget. |

The sprite sampler derives dU/dx, dV/dx, dU/dy, and dV/dy from the inverse
transform. The existing trilinear/anisotropic/EWA code consumes these
footprints. Bicubic can be a sprite magnification kernel; it does not replace
mipmap minification.

### Pixel-art and smooth-sprite presets

Pixel-art preset: integer-snapped origin by default, nearest filtering,
no post-image smoothing, binary coverage, and no palette interpolation in the
indexed backend. A scene may opt into a subpixel pixel-art mode, but nearest
sampling can visibly step as it moves; this is an explicit trade-off.

Smooth-color preset: subpixel transforms, linear-light premultiplied sampling,
bilinear magnification, mipmapped minification, and edge coverage. Bicubic
magnification or EWA is an explicit higher-cost quality selection. These
presets are asset hints with per-command overrides, not a renderer-wide
setting that forces every sprite to look alike.

### Edge antialiasing and transparency boundaries

For transformed sprite geometry, use the same 2x2 coverage positions and frame
quality policy as enhanced triangles. `EDGE_2X2` shades each covered sample
independently, including texture, key/mask alpha, tint, and blend. It preserves
subpixel texture and transparency boundaries at the cost of up to four sample
and blend evaluations per pixel. `GEOMETRY_2X2` counts covered, depth-passing
samples, shades once at their centroid, composites once, and interpolates the
full composite against the destination by coverage `c/4`. For projective
polygons, the centroid is reconstructed from the mean q, u/q, and v/q values;
for affine sprites, the pixel-center coordinate is clamped to the source
rectangle. This mode is substantially cheaper, but texture/key transitions
within the pixel use one representative sample and can differ from per-sample
shading. Use it for smooth geometry edges and use `EDGE_2X2` when texture
boundaries must also be evaluated per sample. An axis-aligned integer rectangle
has exact full-pixel coverage and uses no edge-AA work.

For a destination `D`, source `S`, blend result `B(D,S)`, and geometry coverage
`c` in `[0,1]`, geometry coverage stores `D + c * (B(D,S) - D)`. Applying
coverage to the completed blend result makes the edge behavior consistent for
source-over, multiply, and other blend operators; folding coverage into source
alpha would change the meaning of non-source-over modes.

Color-key comparison occurs on the original index before palette lookup or
filtering. A keyed texel becomes (RGB=0, alpha=0) in the enhanced sample.
Palette-resolved non-key texels become linear RGB with alpha 1. Filtering and
blending use premultiplied values, so the hidden RGB in a transparent texel
cannot bleed a key-color halo into its neighbor.

For indexed bilinear sampling, resolve each of the four source indices through
the correct palette epoch, decode to linear light, premultiply by per-texel
coverage, interpolate RGBA, then composite. Do not bilinearly average the
index bytes. For the exact path, retain nearest indexed sampling and the
original key test.

## Color science and numeric representation

### Transfer functions and palette interpretation

The exact indexed presenter keeps its current expansion exactly:

**display8 = floor((DAC6 × 255 + 31) / 63)**

No sRGB decode, rounding, palette, or dither change is permitted in the
classic route.

Enhanced assets declare their encoding. For sRGB byte channels, decode before
filtering or blending:

- If s ≤ 0.04045, linear = s / 12.92.
- Otherwise, linear = ((s + 0.055) / 1.055) ^ 2.4.

Encode only at final output:

- If linear ≤ 0.0031308, s = 12.92 × linear.
- Otherwise, s = 1.055 × linear^(1/2.4) - 0.055.

The legacy VGA6 palette requires an explicit profile. Exact output uses the
current display mapping. Enhanced composition can select the current
compatibility/display-RGB behavior or treat the expanded display values as
sRGB and decode them for linear compositing. The selected profile is captured
with the frame and palette epoch; do not silently change the profile during
scene migration. The enhanced default for newly authored true-alpha sprites
is linear-light compositing.

### Working and storage formats

| Data | Format | Role |
| --- | --- | --- |
| Legacy framebuffer | INDEX8, 320x200 or current internal scale | Exact color index and fallback evidence. |
| Legacy palette | 256 × RGB6 plus monotonically increasing epoch | Scene palette and cache identity. |
| Smooth source assets | RGBA8 sRGB straight on disk, or optional RGBA16 linear | Import format; keep straight-alpha metadata explicit. |
| Enhanced scene color | RGBA16 UNORM linear premultiplied | Persistent LDR composition target; each channel is 0..65535. |
| Final enhanced output | RGBA8 sRGB or requested indexed/dithered output | Post-AA input/presenter format. Alpha is preserved only if the output contract requires it. |
| Optional depth | Existing positive-view/inverse-depth representation | Shared with world sprites; not allocated for screen-only composition. |

At 320x200 one RGBA16 target is 512,000 bytes (500 KiB). At 1280x800 it is
8,192,000 bytes (7.82 MiB). Allocate the linear target only for enhanced
frames that need color composition or high-quality filtering; resolve once to
the final output. Do not keep full-size copies for every sprite layer. The
existing indexed target remains available for exact fallback and capture.

UNORM16 uses integer values [0,65535]. The scalar multiply primitive is:

**mul16(a,b) = floor((a × b + 32767) / 65535)**

An individual UNORM16-by-UNORM16 product plus rounding bias fits in unsigned
32-bit arithmetic; sums and multi-term blend expressions use widened or
checked accumulators. Clamp only at operations whose declared semantics
require saturation or at final UNORM storage. Source-over, mask, and tint do
not clamp each input channel independently before alpha has been applied.

### Premultiplied alpha and tint

Convert straight-alpha source color after transfer decoding:

**C_p = C_linear × A**

The effective source alpha is:

**A_s = A_texel × A_mask × A_primitiveCoverage × A_tint**

Apply RGB tint in linear light before premultiplication or equivalently to the
premultiplied source channels. A transparent sample is canonicalized to
(0,0,0,0). At every premultiplied store enforce 0 ≤ RGB ≤ A for LDR source-over
surfaces. This invariant prevents dark and colored fringes and simplifies
blend kernels.

### Dithering and indexed output

Do not dither the exact renderer. Enhanced RGBA output is encoded directly and
does not need palette quantization. If a caller requests indexed output from
true-color composition, resolve to the frame's palette in linear color space,
then use the existing deterministic ordered-dither policy or nearest palette
search. Quantize once at the final boundary. Error-diffusion dithering is not
the default because scanline dependencies impede tile parallelism and make
replay/order contracts harder.

## Blending, mixing, and compositing mathematics

All RGB math is performed in the declared linear working space. Keyed and
mask coverage are not blend modes; they determine whether/how much source
coverage reaches the blend kernel.

### Source-over

Inputs are premultiplied. Let source be (Cs, As) and destination be (Cd, Ad):

**Aout = As + Ad × (1 - As)**

**Cout = Cs + Cd × (1 - As)**

This is the native fast path. For straight-alpha public inputs, convert once
on asset load or sampler output. Do not store straight alpha in the
compositing target.

### Named blend modes

For multiply, screen, overlay, soft-light, hard-light, minimum, maximum, and
difference, evaluate the blend function B on unassociated linear colors, then
use the standard source-over blend-mode composition:

**Cout = (1 - As) × Cd_p + (1 - Ad) × Cs_p + As × Ad × B(Cd, Cs)**

**Aout = As + Ad × (1 - As)**

Here Cd and Cs are unassociated linear RGB, and Cd_p/Cs_p are their
premultiplied forms. For each channel in [0,1]:

| Mode | Blend function B(backdrop, source) |
| --- | --- |
| Multiply | backdrop × source |
| Screen | backdrop + source - backdrop × source |
| Overlay | 2 × backdrop × source when backdrop ≤ 0.5; otherwise 1 - 2 × (1 - backdrop) × (1 - source). |
| Hard-light | Overlay with the branch selected by source ≤ 0.5. |
| Soft-light | W3C soft-light curve; use the cubic D(backdrop) below 0.25 and sqrt(backdrop) otherwise. |
| Minimum / maximum | min(backdrop, source) / max(backdrop, source). |
| Difference | abs(backdrop - source). |

Soft-light uses:

- For source ≤ 0.5: B = backdrop - (1 - 2×source) × backdrop × (1 - backdrop).
- Otherwise: B = backdrop + (2×source - 1) × (D(backdrop) - backdrop).
- D(x) = ((16x - 12)x + 4)x when x ≤ 0.25; D(x) = sqrt(x) otherwise.

Clamp the blend-function result to [0,1] before composition. A reference
implementation uses double precision; production scalar and SIMD kernels
follow the same expression order and output quantization.

### Additive, subtractive, and configurable factors

Additive-light and subtractive effects are named blend functions evaluated
through the same source-over blend-mode equation:

- **Plus:** B = min(1, backdrop + source × intensity); alpha is source-over.
  On an opaque destination this adds source light and saturates at one.
- **Subtract:** B = max(0, backdrop - source × intensity); alpha is
  source-over. On an opaque destination this subtracts source color and
  saturates at zero.
- **Modulate:** multiply destination premultiplied RGB by a linear tint; alpha
  is unchanged unless the command explicitly requests alpha modulation.

The expert factor interface provides source/destination factors, separate
RGB/alpha factors, and Add/Subtract/ReverseSubtract/Min/Max operations. It
evaluates declared factors on unassociated linear source/destination channels
and the separately declared alpha channels, computes the straight output,
clamps to [0,1], then premultiplies by the computed alpha for storage.
Factors include Zero, One, SourceAlpha, InverseSourceAlpha, DestinationAlpha,
InverseDestinationAlpha, SourceColor, InverseSourceColor, DestinationColor,
InverseDestinationColor, and a declared constant color/alpha. Every command
also declares its alpha result policy. Reject undefined combinations; after a
custom operation, convert to canonical premultiplied form and force RGB to
zero when output alpha is zero. There is no arbitrary user callback inside a
pixel loop.

### Which operations are native or configurable

| Class | Operations | Execution policy |
| --- | --- | --- |
| Indexed compatibility | Opaque copy, keyed copy, index offset/add, mask-bank select, P7 nonzero-select, palette fade/flash | Dedicated exact byte kernels and palette events; never reinterpret as RGB alpha. |
| Native enhanced fast paths | Opaque copy, key/mask coverage, source-over, tint, plus, subtract, multiply | Specialized scalar reference and SSE2/AVX2 kernels with common command semantics. |
| Named optional modes | Screen, overlay, soft-light, hard-light, min, max, difference | Scalar mathematical oracle first; vectorize only after end-to-end measurements. |
| Configurable factors | Explicit source/destination factor equations and operations | Validated generic fallback, not a per-material arbitrary shader. Profile before adding SIMD. |
| Order-independent transparency | Weighted blended OIT for dense particle-like world content | Explicit approximate mode only; preserve ordered source-over as default. |

## Layering, depth, palette events, and post-processing

The frame graph contains stable pass classes:

1. opaque/cutout geometry and opaque sprites that may write depth;
2. scene-authored indexed effects and palette-linked image passes;
3. transparent geometry and sprites, ordered by layer and stable submission
   ordinal (or back-to-front depth where the scene declares it);
4. screen-space overlays/UI;
5. final palette/true-color resolve, post-AA, output conversion, and present.

This is a policy template, not permission to move an existing P1-P8 effect.
Each migrated scene first records its original sequence. Palette changes and
flash presentations are explicit barrier commands with a palette epoch and
retrace boundary. A palette change invalidates palette-dependent resolved
textures and causes indexed layers to resolve under the new palette before
the corresponding present.

Opaque geometry establishes depth first. A cutout texel that passes its key
test may write depth. Alpha sprites test opaque depth by default but do not
write depth. Transparent sprites preserve deterministic layer order. If
multiple world-space transparent objects require order-independent behavior,
weighted blended OIT may accumulate weighted premultiplied color and
revealage, but it is approximate and consumes additional tile buffers.
Per-pixel linked lists or an unbounded fragment buffer are rejected for the
initial design.

For the optional weighted mode, normalize positive view depth to z in [0,1]
and use the deterministic weight w = clamp(1 / (0.01 + z*z), 0.01, 8).
Each fragment adds straightRGB × alpha × w to a tile-local color accumulator,
alpha × w to the weight accumulator, and multiplies revealage by (1-alpha).
Resolve straight color as colorSum / max(weightSum, epsilon), coverage as
one minus revealage, premultiply the resolved color by that coverage, then
source-over the approximate layer on the opaque scene. The depth range,
weight, and accumulation precision are part of the quality profile and are
compared with a sorted reference. This mode is limited to authored
particle-like effects, never the default for logos, UI, or historical scene
overlays.

All post-filters, including the current FXAA path, consume the completed
composite. Palette resolve cannot happen before a palette-linked overlay, and
post-AA cannot happen before the overlay. The indexed exact path keeps its
existing palette-to-output timing.

## CPU performance architecture

### Work decomposition

- **Small/simple screen sprites:** clipped row/scanline loop, no tile queue,
  one prepared inverse transform, contiguous source and destination walks.
- **Many sprites or large transformed bounds:** bin command references into
  existing screen tiles. Each worker owns each output tile and executes that
  tile's commands in stable order.
- **World sprites:** use the existing triangle binner/rasterizer and its
  depth, perspective, and sampler paths.
- **Palette resolve and output:** fuse resolve with final composite when
  ordering permits. Avoid a full-frame resolve between every layer.

The crossover between direct scanline work and tile scheduling is measured
from command count and covered area; do not hardcode an unmeasured sprite-size
threshold. The existing 16x16 tile is the initial candidate, with 8/16/32
variants measured against representative sprite and geometry scenes.

### Memory and cache behavior

- Keep source assets row-major and immutable. Align asset rows and working
  surfaces to 64-byte boundaries where possible; retain explicit row stride.
- Store command references and tile bins in frame-arena memory with bounded
  capacity. Overflow must select a deterministic serial fallback or reject
  enhanced submission before partially drawing.
- Keep only the required scene-color target, final output, indexed
  compatibility plane, and existing depth/sample storage. Reuse tile-local
  scratch instead of allocating one surface per layer.
- Resolve palette/index data to color once per sample or cached palette epoch.
  A cache key missing palette epoch or color profile is incorrect.
- Use early empty-bounds and empty-tile rejection. For binary keys, optional
  precomputed row spans or transparent-block summaries may skip work; only
  retain them if registration cost plus memory is repaid by measured frames.
- Opaque row copies use memcpy/vector stores. Keyed INDEX8 uses compare masks
  and selects; do not add unpredictable per-pixel branches to the vector path.
- SIMD RGBA uses structure-of-arrays scratch only if measured benefits exceed
  its conversion and memory cost. The public target remains interleaved RGBA
  for low-bandwidth cache-friendly streaming.

### SIMD and runtime dispatch

The scalar kernel is the reference result and fallback. On x64, SSE2 is the
baseline vector backend; AVX2 is optional after CPUID and OS state checks.
Discover capabilities once at renderer initialization and store an immutable
backend table. The hot loop has no feature checks or indirect function lookup
per pixel.

Dispatch by kernel and workload, not one process-wide “fastest SIMD” label.
An opaque copy, sparse key mask, source-over, bilinear sample, and soft-light
have different crossover points. Use scalar for tiny tails and low-count
commands. Avoid AVX-512 until representative hardware proves a repeatable
whole-frame gain without regressions in frequency, latency, or portability.

Correctness rules:

- Integer indexed operations are bit-exact across scalar and vector paths.
- UNORM16 source-over and simple blend kernels are bit-exact where practical;
  otherwise maximum error is one UNORM16 unit per output component.
- Nonlinear named modes may use a maximum 2 UNORM16-unit component error
  between scalar and SIMD, and final RGBA8 output may differ by at most one
  code value. Record the measured tolerance per kernel.
- Fused multiply-add is disabled for kernels whose exact expression order is
  part of a tighter tolerance. Build flags cannot silently change the math.

### Branching, batching, and overdraw

Batch adjacent commands sharing asset format, sampler, blend, and target to
reduce setup. Preserve submission order for all overlapping noncommutative
commands. Reorder only opaque commands proven disjoint or mathematically
commutative, and retain the original ordinal for diagnostics.

Depth/coverage rejection happens before texture sampling. Fully clipped or
occluded samples do not invoke the sampler. Opaque and cutout work may be
front-to-back for early depth rejection only when the scene pass contract
allows it. Transparent work stays in defined back-to-front or authored order.
Measure overdraw and bytes moved; do not optimize command count at the cost of
additional full-frame copies.

## Classic and enhanced renderer integration

### Classic and exact route

- Do not change the original DOS source, release executable, or exact port
  kernels during this architecture phase.
- The classic path remains INDEX8 plus its current palette and frame timing.
  It never invokes RGBA alpha, smoothing, or new blend modes.
- Exact-mode frame and palette captures remain the oracle for any later shared
  indexed-kernel extraction.
- If a byte kernel is later shared with the enhanced compatibility backend,
  it must prove byte-identical results including key values, index wrapping,
  destination order, and palette transitions.

### Enhanced default route

In the reference renderer, all sprite-like draws use the common asset,
transform, clipping, sampler, layer, and blend contracts by default. The
selected asset hint preserves intended style:

- Existing archive sprites and image plates default to indexed palette
  sampling, per-asset key, nearest filtering, and authored layer order.
- Smooth RGBA assets default to linear premultiplied composition, bilinear
  magnification, mipmapped minification, and subpixel transforms.
- Bicubic, anisotropic/EWA, post-AA, and OIT remain explicit quality choices
  with bounded work budgets.
- A command that requires true alpha or non-index-representable color promotes
  the enhanced frame to scene-color composition. The promotion is visible in
  diagnostics and never changes the exact renderer.

Preserve each scene's animation and music synchronization in its adapter.
Replace the pixel loops, not the event timing. Migrate the P2/P3/P4/P5/P8
keyed overlays to the common sprite API. P1's logo uses a remap/index-offset
operation in the indexed backend plus a palette-resolved enhanced path.
P1's dissolve, P6 bump effect, and P7 ripple/phase mix remain typed indexed
effect operations because their semantics are not ordinary sprites. They use
the same layer barriers and output compositor without being forced into an
incorrect generic sprite abstraction.

Every affected scene submits actual commands to the execution stream.
Diagnostics/pass metadata are derived from that stream, eliminating the
current mismatch where descriptive coverage metadata cannot express P3's
0x60 key. A bounded failure before rendering chooses a complete exact or
indexed fallback; a partially composited enhanced frame is never presented.

## Testing and benchmarking strategy

The implementation has focused compositor and enhanced-renderer tests,
end-to-end exact scene captures, and a repeatable benchmark harness. The
observed results and limits are recorded in
[Measured evidence and open gates](#measured-evidence-and-open-gates). The
matrix below remains the validation contract for features not yet integrated
or not yet qualified end to end.

### Mathematical and pixel correctness

Build a slow independent double-precision reference for transforms, filtering,
alpha, and blend modes. Test:

- alpha 0 identity, alpha 1 replacement, source-over associativity within
  declared quantization, and premultiplied RGB ≤ alpha;
- all blend-mode endpoint/branch values, including 0, 0.25, 0.5, 1, and
  soft-light's 0.25 branch;
- sRGB transfer thresholds, 256 palette inputs, all DAC6 values, and all
  65,536 linear-to-sRGB output table entries;
- a transparent key texel with hostile/nonblack hidden RGB beside opaque
  colored pixels, masks at 0/1/half coverage, and source/destination alpha 0;
- transforms at integer, quarter-pixel, negative, offscreen, mirrored,
  rotated, sheared, extreme-scale, near-singular, and singular cases;
- nearest/bilinear/bicubic edges, clamp/repeat boundaries, mip LOD transitions,
  anisotropy budgets, and EWA tap-cap fallback;
- clip rectangles on every edge, negative origins, empty clip, padded stride,
  maximum legal dimensions, and checked pointer/extent arithmetic.

Every optimized kernel is compared against the scalar oracle using its
declared exact/tolerance contract. Multiworker output must be byte-identical
to one-worker output for deterministic modes.

### Deterministic scene regression

Use fixed scene, VBL, ModPos, palette epoch, and asset version. Capture:

- the 64,000-byte indexed plane and all 768 palette bytes for exact mode;
- the high-precision composite before encode plus final RGBA8 sRGB for
  enhanced mode;
- command list, layer order, blend mode, filter, depth policy, fallback state,
  and active CPU kernel.

Exact output requires zero index and palette differences for all baseline
captures. Enhanced visual changes require approved reference captures with
edge, color, alpha-halo, palette-transition, and post-filter inspection. Cover
every P1-P8 scene and the relevant transitions, not just a synthetic quad.

### Performance matrix

Benchmark the same build and fixed inputs at internal scales 1x, 2x, and 4x,
with output windows kept separate from raster time. Workloads include:

- 1, 16, and 128 sprites; small, 64x64, and full-screen sizes;
- opaque, 0-key sparse, 0x60-key sparse, masks, straight alpha, and overlap;
- integer move, subpixel move, scale up/down, rotate, shear, and world plane;
- nearest, bilinear, bicubic, trilinear, anisotropic, and capped EWA;
- every built-in blend class, single/threaded tile paths, and direct scanline;
- all affected scenes with matched music/VBL replay and compositor toggles.

Record command preparation, clip/bin setup, raster/sample, blend, palette
resolve, post-filter, present handoff, total CPU frame time, median/p95/p99,
pixels tested/covered/blended, overdraw, bytes read/written, worker utilization,
and available cache/branch counters. Report host CPU, compiler, build flags,
worker count, and cache state. A kernel microbenchmark is not a whole-frame
performance result.

### Measurable acceptance gates

1. Exact mode has zero differing index pixels and palette components at every
   established deterministic checkpoint.
2. Scalar blend outputs match the mathematical reference within 1 UNORM16
   unit for specified fixed-point paths; nonlinear approximations remain
   within their documented 2-unit/one-final-byte tolerance.
3. Scalar/SSE2/AVX2 and one/multiple workers are deterministic within those
   limits; indexed math is bit-identical.
4. No framebuffer write occurs outside validated target bounds under fuzzed
   signed transforms and clips.
5. All P1-P8 reference captures show sprites in the correct layer; P2/P4/P5/P8
   RGBA output includes late sprite writes; P1/P3 palette-linked effects
   match declared palette epochs.
6. Legacy enhanced presets regress by no more than 5% in p95 CPU frame time
   versus the same-build baseline on the named qualification host.
7. New quality modes meet the configured frame budget on the named host.
   Any budget reduction or filter fallback is deterministic and reported.
8. The compositor adds no per-sprite heap allocation and no unexplained
   full-frame copy. At 320x200, the color target is 512,000 bytes and optional
   float depth is 256,000 bytes; both are included in the memory budget. Any
   future sprite path above scale 1 or OIT scratch reports its actual storage
   separately before enablement.
9. Camera-space sprite fixtures match analytic perspective UV expectations,
   near-plane clipping, geometry depth rejection, and byte-identical serial and
   tiled output; exact-mode products retain the unsupported stubs.

## Prioritized implementation checklist

The phases are ordered to prove contracts before routing all scenes through
new code. Dependencies and gates are explicit so work can stop safely at each
reviewable point.

| Priority | Work | Depends on | Status | Acceptance gate |
| --- | --- | --- | --- | --- |
| P0 | Freeze indexed frame/palette contracts, per-sprite key/origin/dimensions/cadence/order, RGBA omission case, and baseline performance. | None. | **Implemented; host regression gate passes on the measured scenes.** Checked-in first-frame fixtures match P1-P8. The four-repeat pre-sprite/current sprite-bearing comparison aligned 19,928 P1/P2/P3/P4/P5/P8 records with zero index or palette mismatches; all six median p95 deltas were within 5%. The geometry-only `mixed-128` and output-mode controls remain separately documented, including a noisy single-capture p95 outlier. P1 p50 rose 5.47%, and P2/P4 plus part of P5/P8 exceed the 70 Hz render-plus-resolve CPU budget. Per-capture stability and other-host qualification remain open. | Preserve exact fixtures, matched timelines and pixel hashes; keep both per-capture spread and scene CPU time in reports. Qualify additional hosts before treating the result as portable. |
| P1 | Define versioned asset, palette/profile, command, transform, blend, layer, depth, and diagnostic POD contracts. | P0. | **Implemented.** V1 records, field validation, immutability/lifetime rules, format distinctions, static ABI sizes/offsets are in the shared header. | ABI and descriptor self-tests pass; unsupported metadata leaves targets unchanged. |
| P2 | Implement scalar reference math, sRGB conversion, linear premultiplied storage, source-over, named modes, custom factors, tint, key, and mask. | P1. | **Implemented.** Mathematical fixtures cover transfer tables, source-over, named modes, key/mask and indexed/RGBA paths. | All reference fixtures pass with declared UNORM16 tolerances; indexed operations remain bit-exact. |
| P3 | Implement clipped affine and projective rasterization, subpixel inverse mapping, coverage, sampling and checked bounds. | P1-P2. | **Implemented and boundary-tested.** Double affine transforms, Q32.32 stepping, and camera-space convex polygons with q/uq/vq, shared frustum clipping, 24.8 coverage, and perspective UV recovery are covered by curated fixtures plus 512 seeded affine/clip cases with outer and row-padding canaries. | Keep the deterministic canary corpus; add guard-page tests if the allocator/test harness gains a portable protected-page fixture. |
| P4 | Integrate mip/advanced sampling, bicubic, palette-epoch keys and alpha-safe filtering. | P2-P3. | **Implemented for the sprite V1 contract.** Mitchell bicubic, linear-premultiplied trilinear mip generation, an 8 MiB palette-epoch-aware LRU cache, and alpha-safe filtering are covered. A cross-path four-color palette-edge fixture matches geometry and sprite bilinear output within one RGBA8 code value after applying the same shade. Decision: retain separate sampling loops and mip caches because triangle sampling requires perspective derivatives and indexed material/shade handling, while sprites use affine inverse mapping and premultiplied alpha; keep shared sRGB transfer tables and CPU feature discovery. Separate sprite and geometry sampler benchmarks run and are documented without claiming equivalent workloads. Anisotropic/EWA remain geometry-material features and are not exposed on sprites. | Keep cache invalidation keyed to content and palette epochs, preserve transparent-edge fixtures, and re-evaluate shared texel primitives only if a common source-format contract appears. |
| P5 | Integrate affine and projective sprite commands into enhanced preparation, layer order, palette barriers, scene color and post-filter handoff. | P0-P4. | **Implemented for affine and camera-space quad commands, with scale-1 depth in eligible enhanced frames.** The camera adapter uses the active enhanced projection and shared frustum clipper, then records projective polygons in the ordered V1 sprite stream. Immutable source storage and indexed palettes are retained through preparation; compatibility-resolve fallback remains for non-depth commands. The 64-command bound remains. No authored scene submits the new generic camera-sprite API yet. | Keep mixed legacy/generic order, alpha math, invalid-command no-op, immutable-source lifetime, camera clipping, and enhanced/fallback paths covered. Add a palette barrier only if a real generic command sequence needs multiple indexed palette epochs in one frame. |
| P6 | Add direct/tiled execution, stable per-tile order, worker ownership and depth policy. | P3-P5. | **Implemented for affine and projective enhanced RGBA commands.** Batches switch from direct serial execution to stable 32x32 bins at eight visible commands, at least 32,768 estimated pixels, and multiple workers. Each tile replays intersecting affine and projective commands in queue order; projective depth imports the enhanced inverse-depth surface as conventional `z=1/q`. Fixtures cover near-plane clipping, opaque-geometry rejection, perspective UVs, and byte-identical serial versus multiworker tiled composition. | Keep serial/multiworker color and depth output byte-identical; test near/far ordering, clipping, tile boundaries, and scale eligibility. Confirm scene-specific crossover before raising the queue threshold or enabling generic command submission from authored scenes. |
| P7 | Add measured SSE2/AVX2 kernels, shared capability dispatch and workload-aware scalar fallback. | P2-P6. | **Implemented for measured linear-premultiplied source-over spans.** A baseline SSE2 object and separately compiled AVX2 object use the indexed kernel's cached CPU/OS capability result. `compositeSpriteV1` dispatches only the validated identity-transform, nearest, binary-coverage, source-over, no-depth RGBA16-linear-premultiplied case; all other commands retain the scalar sampler/compositor. Exact tests compare scalar, SSE2, AVX2 when available, and dispatched output for 514 lengths, unaligned buffers, malformed premultiplication, tails, clipping, and row padding. Four host benchmark runs measured 4.47x-5.14x across scene/large spans; authored scenes do not currently use this asset format. Geometry texture-filter kernels remain separate. | Keep backend selection guarded by the shared OS-aware capability result; preserve byte-exact scalar parity, tails, and safe fallback on machines without AVX2. Rebenchmark before expanding the fast-path predicate or claiming whole-scene gains. |
| P8 | Migrate P2/P3/P4/P5/P8 loops and P1 logos; retain typed P1 dissolve, P6 bump and P7 phase/water effects. | P5-P7. | **Implemented for existing scene operations.** P1/P2/P3/P4/P5/P8 use the shared bounded indexed kernel; P6/P7 semantic effects remain specialized. All eight checked-in exact entry fixtures match, and Release scene tests pass. | Keep all established exact fixtures identical and preserve VBL/ModPos behavior across P1-P8. |
| P9 | Enable enhanced quality modes by explicit asset/scene hint; add OIT only for suitable content. | P8 and approved references. | **Implemented as explicit opt-in policy; OIT correctly remains disabled.** Generic commands carry sampler, blend, coverage, tint, and depth policy per submission. Existing scenes retain their authored palette/key behavior; no audited scene contains the independent translucent layers needed to justify order-independent transparency. New modes require explicit commands and remain covered by scalar math and compatibility-path tests. | Only enable a new scene look through explicit metadata and reviewed captures. Add OIT only after a real overlapping-transparent workload demonstrates an ordering failure and a measured need. |
| P10 | Complete scene regression, memory profile, dispatch and whole-frame benchmarks, and API migration documentation. | P0-P9. | **Partial, with sprite-scene timing complete.** The full 174-test Release registry completed with 172 passes and two documented skips. Enhanced/reference P1-P8 integration gates and classic P2/P4/P5 plus full-frame P4 gates passed; first-frame fixtures match. The six migrated sprite scenes have four-repeat matched baseline/current timing and 19,928 identical indexed/palette records; median p95 deltas range from -5.45% to +4.73%. Capacity checks cover the 512,000-byte color target and optional 256,000-byte depth plane. The RGBA8 coverage4 mode activates without fallback, but its automatic-worker P2/P5 p95 render-plus-resolve exceeds 14.29 ms. Memory bandwidth/cache counters could not be configured with the unprivileged token, and DOS/EOS hardware qualification is outside host evidence. Focused dispatch/sampler/blend benchmarks and API migration notes are recorded. | Keep P0's timing guard and RGBA quality-mode budget explicit. Measure memory counters on an authorized profiling host and qualify DOS/EOS separately before claiming those platform gates. |

The checklist status is deliberately not summarized as “complete”: the reusable
compositor, generic RGBA command submission, depth-aware stable tile execution,
measured source-over SIMD, sprite/geometry palette-edge agreement, and legacy
scene migration are implemented. Geometry-specific anisotropic/EWA filters do
not have a sprite adapter; broader authored RGBA sprite fixtures and reviewed
RGBA scene captures, deterministic per-capture p95 on more hosts, RGBA8 quality
mode budget compliance in P2/P5, hardware-counter memory/cache profiling, and
DOS hardware qualification remain open. The paired sprite-bearing timing gate
passes its four-capture median on the named host, while P1 p50 and the remaining
platform-specific gates stay visible.

## Trade-offs, risks, and deferred work

- **Compatibility is a separate contract.** Routing exact mode through modern
  color math would alter palette lookup and blending. Keep it isolated even if
  some clipped indexed kernels are eventually shared.
- **Linear-light SDR is the chosen enhanced baseline.** It is correct for
  alpha/filter math but may differ from legacy display-space effects. Preserve
  an explicit display-RGB compatibility profile and compare captures before
  changing scene defaults.
- **UNORM16 is a throughput/memory balance, not HDR.** It provides ample
  precision for current palette/SDR material. HDR, negative light, and large
  additive accumulation require a separately justified float target.
- **Bicubic and EWA are not free.** Bilinear/mips cover most sprites; high-tap
  filters stay opt-in and budgeted. User-facing “best quality” must not hide
  unbounded CPU work.
- **Depth only works with a real scene depth contract.** Painter-ordered
  scenes cannot gain meaningful world-sprite occlusion by setting a flag.
- **Order-independent transparency is approximate or expensive.** Weighted
  OIT is appropriate only for dense translucent effects that tolerate
  approximation. Exact painter order remains the default for authored 2D.
- **Multithreaded transparency can expose hidden ordering assumptions.**
  Tile-local command order is mandatory; shared scanline writes and global
  blend sorting are disallowed.
- **Current enhanced filtering has measured regressions.** Automatic backend
  selection remains evidence-driven. A vector path is not accepted from
  instruction count or isolated throughput alone.
- **Command abstraction can cost more than a small sprite.** Fixed-capacity
  recording, adjacent-state batching, direct scanline execution, and workload
  crossover measurements keep the abstraction out of the pixel hot path.
- **Art intent is data.** Existing indexed assets default to pixel-art and
  palette-aware behavior. Smooth alpha, new tinting, and blend modes require
  explicit asset/scene declarations and visual approval.

## Related references

- [Sprite implementation audit and source inventory](SPRITE_RENDERING_COMPOSITING_ARCHITECTURE.md)
- [Current renderer architecture and scene execution contracts](RENDERER_ARCHITECTURE.md)
- [Enhanced texture filtering and measured kernels](TEXTURE_FILTERING_ARCHITECTURE.md)
- [Enhanced geometry coverage and post-processing](SOFTWARE_ANTIALIASING_ARCHITECTURE.md)
- [Asset formats and color pipeline](ASSET_FORMATS.md)
- [Enhanced renderer contract](ENHANCED_RENDERER.md)
