# VOODKA Geometry Processing and Math Architecture

## Scope and architectural decision

This proposal analyzes geometry, projection, clipping, raster setup, and
interpolation across the original DOS renderer and the native Windows port. It
does not change production code. Its recommendation is a staged software
geometry pipeline with explicit scene adapters and two arithmetic policies:

1. **Compatibility policy** preserves each scene's existing integer widths,
   rounding, fill rules, painter order, texture address behavior, and indexed
   output. The original DOS build remains suitable for its 386+ / x87 / 8 MB
   constraints. The native x64 exact renderer remains the port's fidelity
   route.
2. **Enhanced policy** provides bounded clipping, canonical triangle setup,
   tile ownership, optional depth, configurable sampling, and optional SIMD
   for the Windows reference executable. It may use modern arithmetic only
   where the selected visual contract allows it.

SIMD is a kernel choice inside a policy, not a third image contract. Scalar
math remains the oracle. Scene-specific adapters keep control of motion,
materials, order-sensitive effects, and exact replay. The architecture should
share stable data contracts and reusable kernels without forcing every scene
or effect through one generalized shader.

Implementation update (2026-11-22; transform defaults updated 2026-12-04): all
six 3D geometry routes submit camera-space input to shared clipping/projection
in VOODKA_REFERENCE. P1/P3/P4/P8 use the camera adapter; P1/P8 default to
their legacy integer/fixed-point transform and P3/P4 use the shared double
Euler transform. Scene-aware mode preserves original transforms for
visibility, ordering, scene decisions, and exact recovery; explicit
`--enhanced-transform=floating|legacy` forces one transform, while
`--enhanced-input=projected` selects the older integer-XY adapter. P2/P5
continue to use Q15 scene transforms, so
the shared double pose path does not yet cover those two scenes. P6/P7 remain
indexed 2D effects. See the current
[renderer inventory](RENDERER_ARCHITECTURE.md#current-renderer-inventory) and
[enhanced renderer contract](ENHANCED_RENDERER.md#per-scene-backend-and-fallback-capabilities).

## Current pipeline and source findings

### Compatibility and scene-specific math

The P2/P5 path builds world visibility and stable painter order, prepares each
object in camera space, projects its vertices, sorts faces, performs its
scene-owned visibility checks, and calls the indexed textured-face mapper.
Relevant port code is in [vr_world_render_loop.asm](../port/demo/voodka/scenes/shared_vr/vr_world_render_loop.asm),
[vr_object_prepare.asm](../port/demo/voodka/scenes/shared_vr/vr_object_prepare.asm#L1),
[Engine rotation](../port/engine/core/math/fixed_rotation_q15.asm) through the
Demo adapter [engine_math_compat.asm](../port/demo/voodka/scenes/shared_vr/engine_math_compat.asm#L94),
[vr_project_vertices.asm](../port/demo/voodka/scenes/shared_vr/vr_project_vertices.asm#L1), and
[object_rasterizer.asm](../port/demo/voodka/scenes/shared_vr/object_rasterizer.asm). The original units use
scaled integer world coordinates, turn-table angles, fixed-point matrices,
and integer projection. Legacy triangle mapping uses scanline edge and
attribute stepping; see
[texture_triangle_rasterizer.asm](../port/engine/core/render/texture_triangle_rasterizer.asm).

P4/P8 are composite object renderers, not P2/P5 world tables. Their projection,
normal/environment mapping, face sorting, visibility, and material selection
remain scene-owned. P1 and P3 also submit screen-space coordinates and
legacy-packed UV values. Their raster inputs are compatible enough to share
coverage and sampling infrastructure, but their transform, culling, texture
channel, and index arithmetic rules are not interchangeable. P6 bump mapping
and P7 water remain direct pixel kernels rather than geometry stages.

The exact route is therefore not one general-purpose pipeline today. It is a
set of specialized math paths selected by the scene. Preserve that property
until a candidate proves both semantic equivalence and a measurable win.

### Enhanced geometry and raster path

The enhanced renderer stores commands, camera-space clip vertices, quantized
screen vertices, and prepared primitives in
[enhanced_renderer.cpp](../port/platform/enhanced_renderer.cpp#L386). P2/P5
triangles are clipped against six near/far and view bounds using double
precision, projected, quantized to 1/256-pixel screen coordinates, and
triangulated as a fan. Projected legacy commands bypass that camera-space
clipping and retain affine UV interpolation. The preparation path is at
[preparePrimitives and prepareTriangle](../port/platform/enhanced_renderer.cpp#L3073).

The renderer bins prepared primitives into tiles in two passes: count and
preflight references, then prefix-sum and scatter primitive IDs in submission
order. Workers own disjoint tiles, so they need no pixel locks and each tile
retains deterministic painter order. See
[tile binning and raster dispatch](../port/platform/enhanced_renderer.cpp#L3436).

One concrete setup opportunity is visible in the current code. Each tile calls
the triangle rasterizer for every referenced primitive, and
[rasterTriangle](../port/platform/enhanced_renderer.cpp#L4585) recalculates
triangle area, reciprocal area, top-left flags, edge increments, and
attribute-plane gradients on that call. A triangle spanning several tiles
therefore repeats setup. These values depend on the triangle, not the tile;
move them into prepared-triangle state, then evaluate the planes at each
tile's first sample. This is a high-confidence optimization because it removes
known repeated arithmetic without changing the coverage algorithm.

Coverage uses integer edge functions and top-left ownership. Screen locations
are stored in 1/256-pixel units; edge products use 64-bit integers. Attribute
planes use doubles. Reciprocal depth is used for world triangles, while the
depth buffer is float. The data model is already a useful foundation, but
setup policy and execution are still concentrated in a large renderer
translation unit.

### SIMD evidence and P4 arithmetic correction

The current enhanced AVX2 file accelerates color filtering, scaling, and a
two-pixel perspective-derivative calculation. It does not establish that
general geometry transforms benefit from AVX2. The latest documented CPU
kernel comparison found the current 12-byte XYZ AoS AVX2 transform 1.56–1.67x
slower than its scalar counterpart for shipped mesh sizes of 33–602 vertices;
visibility was near parity or slower. P7 byte blending, by contrast, measured
about 25.7x faster. These results favor measured, kernel-specific dispatch over
an AVX2-wide default. See
[the SIMD assessment](CPU_RENDERER_MODERNIZATION.md#implemented-initial-simd-slice-2026-11-19).

The current [P4 exact rasterizer](../port/demo/voodka/scenes/p4/textured_triangle_rasterizer.asm) uses
signed integer division to calculate slopes during setup and advances packed
UV values with integer additions in the pixel loop. It contains no floating
point division in that loop. An older statement in the CPU modernization
assessment described a per-pixel double divide; that statement has been
corrected to match the current source. Keep measuring setup cost, but do not
optimize a hot-loop division that is not present.

## Recommended staged architecture

```mermaid
flowchart LR
    A[Scene adapter and ordered pass plan] --> B[Immutable geometry commands]
    B --> C[Frame math context and instance bounds]
    C --> D[Transform and visibility]
    D --> E[Clip and project]
    E --> F[Triangle setup]
    F --> G[Stable tile bins]
    G --> H[Scalar or SIMD tile raster]
    H --> I[Material sampling and indexed shading]
    I --> J[Resolve and ordered scene effects]
    H -. bounded failure .-> K[Scene exact replay]
```

### 1. Scene adapter and command contract

Each scene adapter should provide a compact immutable command stream with:

- geometry input mode: object/local, camera-space, or already projected;
- a stable submission sequence number and optional depth/order key;
- indexed positions, face indices, and only the attributes used by that
  material (one UV lane, two UV lanes, normal/environment coordinates, or
  palette operation);
- explicit winding, culling, clipping, interpolation, and depth policy;
- a material ID resolved once per pass, plus an exact fallback token where
  the legacy callback can safely replay the primitive.

Do not copy all possible shader inputs into every primitive. Use compact
material-specialized records so P3's dual-map addition, P4/P8 palette offsets,
and P2/P5 perspective UVs stay explicit. Keep the existing versioned
C/NASM sidecar boundary and assert its sizes and offsets if these records cross
the language boundary. Keep scene effects as ordered passes around geometry;
palette changes, mirror bakes, water page updates, and presentation timing
must not become reorderable geometry commands.

### 2. Per-frame and per-instance math context

Create the camera basis, projection constants, viewport bounds, clip planes,
scale, and math policy once per frame. Compose each instance's local-to-world
and world-to-view transforms once per object. For rigid transforms, transform
positions and normals through their appropriate matrices; if nonuniform scale
is introduced, normals require inverse-transpose treatment. Avoid recalculating
camera terms per vertex or material terms per pixel.

Use immutable source meshes and indexed faces. Transform each referenced mesh
vertex once per instance and reuse the transformed position for every face.
Store the transformed view positions, normal data when needed, and clip outcode
in frame-local scratch. Cache only with explicit mesh generation, instance
transform version, and frame epoch; invalidate deformed geometry such as the
P5 torus. A cache keyed only by a raw pointer risks stale results when arena
storage is reused.

For compatibility math, preserve the original fixed-width and fixed-point
operations exactly. For the enhanced path, benchmark an aligned SoA or small
AoSoA sidecar for XYZ, normals, and other batched attributes. Keep the asset
format and loader unchanged. The existing 12-byte XYZ AoS input is compact, but
the documented AVX2 transform result shows that converting or shuffling this
layout can cost more than vector arithmetic for the current small meshes.

### 3. Transform, hierarchical culling, and clipping

Run inexpensive instance-level bounds tests before visiting faces. A sphere or
axis-aligned bound can reject a whole object against the camera frustum. For
surviving objects, calculate per-vertex clip outcodes during transform:

- if all triangle vertices share an outside plane, reject it without clipping;
- if all are inside, skip intersection work;
- otherwise clip the polygon and carry every active attribute through each
  generated intersection.

Clip in camera or homogeneous space before perspective divide. Near-plane
clipping must be explicit; never divide by a near-zero depth and then attempt
to repair enormous screen coordinates. Keep viewport clipping bounded and
check arithmetic before narrowing to subpixel coordinates. Preserve exact
scene-specific clipping behavior in compatibility mode.

Do not cull twice. The adapter declares whether legacy visibility has already
been decided. For enhanced object-space input, perform conservative instance
culling first, then per-face winding/backface rejection once the coordinate
space and winding convention are known. Keep two-sided or explicitly
visibility-disabled faces. Retain stable painter order for order-sensitive
content; allow depth testing for opaque enhanced surfaces only when the scene
profile opts in.

### 4. One-time triangle setup and tile traversal

Prepare each final triangle into a compact setup record containing:

- quantized screen vertices, positive winding area, pixel bounds, and the
  top-left edge biases;
- three 64-bit edge equations or their incremental start values and X/Y
  steps;
- depth and attribute plane start values and X/Y gradients;
- resolved material/sampler specialization and texture bases;
- source command index and stable sequence.

Calculate this record once after clipping and before binning. At each tile,
intersect the triangle bounds with the tile bounds and evaluate edge and
attribute planes at the tile's first pixel center. Do not recompute area,
slopes, reciprocal dimensions, or material mapping for each tile reference.

Use the same 1/256-pixel quantization and top-left fill rule for the enhanced
coverage reference. For a tile, evaluate edge extrema at its four corners:
reject a tile if one edge excludes all samples; mark an edge as fully covered
when all corners pass; use the full pixel test only for intersecting edges.
This hierarchical test can reduce coverage work for large triangles while
preserving exact per-sample decisions.

Keep the current stable prefix-sum binning design as the baseline. It bounds
memory before allocation, preserves submission order within each tile, and
supports exclusive tile ownership. Add coarse tile masks or hierarchical
subtiles only when counters show substantial empty coverage inside binned
triangles. Do not choose a new tile size from one synthetic workload; retain
per-scene and per-scale evidence.

### 5. Attribute interpolation and numerical precision

Use a single triangle-plane setup for depth and attributes. For perspective
correct texture coordinates, interpolate q = 1/z, u·q, and v·q as planes,
then recover u = (u·q)/q and v = (v·q)/q at the sample. Derivatives used for
mip selection follow the quotient rule. For already projected legacy
triangles, retain affine UV planes where that is their input contract. P3's
second UV lane and modulo-256 texture-index addition remain a specialized
material operation.

Select arithmetic by stage:

| Stage | Compatibility policy | Enhanced policy |
| --- | --- | --- |
| World/object transforms | Existing integer widths, table angles, shifts, and wrap | Batched float or double transform candidate; preserve a scalar reference |
| Clipping and projection | Existing scene behavior and truncation | Double reference for intersections and projection; narrow only after bounds checks |
| Coverage | Existing scene rasterizer's exact edge and endpoint rules | 1/256-pixel fixed subpixel coordinates and 64-bit edge functions |
| UV interpolation | Scene's affine/fixed-point behavior | Affine for projected adapters; perspective-correct planes for camera-space input |
| Depth | Preserve painter/depth decisions already made by the scene | Reciprocal-depth comparison with tested, deterministic ties |
| Pixel/index arithmetic | Byte wrap, shifts, and palette indexing exactly as authored | Explicit material operation; scalar oracle for any vector implementation |

Do not replace compatibility fixed point with floating point or FMA. The
original truncation and overflow behavior can be visible. For enhanced
transforms, retain a double scalar reference and test float results after
subpixel quantization; float is acceptable only if it stays within a stated
error budget on near-plane, far-plane, and large-coordinate cases. Avoid
changing coverage coordinates and interpolation precision in the same
experiment.

Do not use double barycentric recomputation for every sample. Calculate plane
gradients once and advance by additions across a row or pixel block. Perspective
recovery still needs a reciprocal. Start with the current precise divide as
oracle; evaluate hardware reciprocal plus one Newton-Raphson refinement only
if profiles show division is material and the UV/depth error bounds are met.
Intel's optimization manual describes the accuracy/performance trade between
approximate reciprocal, refinement, and full divide
([Intel Optimization Reference Manual](https://cdrdv2-public.intel.com/821612/248966-Optimization-Reference-Manual-V1-050.pdf)).

### 6. SIMD, lookup tables, and memory layout

On the original 386-compatible DOS build, use scalar integer/FPU kernels and
avoid any instruction newer than the declared CPU target. The native x64
build can use its baseline SIMD plus runtime-gated AVX2. Select a backend once
at startup, check OS vector-state support, and keep scalar fallback. The
existing [SIMD dispatch](../port/engine/core/math/cpu_dispatch.asm) already
provides a model for that boundary.

Best native SIMD targets are independent vertices in a batch, edge/attribute
plane evaluation across several pixels, and simple regular pixel operations.
Test AoS-to-SoA conversion cost as part of the complete stage. Start with
coverage masks and interpolation arithmetic before indexed texture gathers:
indirect palette texture reads are data-dependent and may not map well to
wide-vector gather. Keep P3's two index fetches and byte addition in a
dedicated sampler path. Compare SSE2 and AVX2; do not assume the wider vector
wins for small 320x200 workloads.

Keep existing sine tables for compatibility-angle math. Cache per-frame
camera matrices, per-instance combined matrices, projection constants,
material dimensions, row strides, texture bases, wrap masks, and reciprocal
texture dimensions. Resolve sampler and material policy before entering the
pixel loop. Do not add large reciprocal or perspective lookup tables for
continuous values without evidence: table lookup can add cache pressure and
quantization error. For power-of-two indexed textures, use a proven mask fast
path; retain general wrap for other dimensions.

Use a frame arena or bounded vectors for clip polygons, prepared triangles,
and tile references. Keep hot setup records compact and separate large or
rarely used sampling metadata. Process triangles and tile lists linearly;
workers write only their tile's color and depth ranges. Reuse a persistent,
bounded worker pool and fall back to serial work if startup fails. The DOS
memory envelope, the 64 MB port arena, and the enhanced renderer's separate
frame-storage budget are distinct limits and should remain explicit.

## Expected benefits and trade-offs

| Recommendation | Expected benefit | Main risk or cost |
| --- | --- | --- |
| Triangle setup once per primitive | Removes repeated edge, area, gradient, and reciprocal setup for every overlapped tile | Setup-record growth; careful equality at tile edges |
| Instance bounds and vertex outcodes | Rejects whole instances or triangles before clipping/projection | Bounds and scene visibility conventions must be conservative |
| Transform each vertex once and reuse by index | Removes duplicate face-vertex transforms and projection | Requires explicit scratch lifetime and invalidation for deformed meshes |
| SoA/AoSoA native batch kernels | Enables contiguous loads and useful SIMD lanes | Conversion/shuffle overhead can exceed gains at current mesh sizes |
| Incremental plane interpolation | Replaces repeated multiply/divide setup with additions and bounded reciprocal work | Approximate reciprocal or block interpolation can change UV samples |
| Tile corner classification | Skips most per-sample coverage checks for fully outside/inside tiles | Adds setup and branch work for tiny triangles |
| Policy-specialized material/raster loops | Removes repeated mode checks while keeping scene behavior explicit | Too many variants increase code size and maintenance cost |
| Retain scalar exact and enhanced oracles | Makes optimizations reviewable and regressions diagnosable | Requires focused differential fixtures and benchmark upkeep |

The most reliable near-term gain is triangle setup hoisting, because the
current tile walk visibly repeats triangle-invariant math. Transform SIMD is
not yet justified: the latest documented transform measurements show a
regression for the current AoS kernel. The enhanced renderer's documented
synthetic 320x200 triangle benchmark did scale with automatic workers, but it
does not establish a whole-scene geometry or presentation gain. Treat all
historical figures as hypotheses to remeasure on the target machine; do not
project them into a 386/DOS performance claim.

## Promotion gates

- Compatibility changes must match every indexed pixel and all 768 palette
  bytes on the captured frames, transition checkpoints, and boundary fixtures.
- SIMD kernels that claim identical arithmetic must match the scalar output
  hash across lane tails and supported worker counts. Approximate math must
  publish a numeric error bound, preserve coverage/depth decisions, stay within
  the renderer's declared UV tolerance, and have reviewed scene captures.
- Compare at least seven alternating, uninstrumented candidate/control pairs
  after warmup on the same CPU and build. Report median, p95, paired spread,
  and stage timings with present/vsync excluded. Promote to automatic dispatch
  only when the target stage improves by at least 10%, whole geometry improves
  by at least 5%, and the paired 95% confidence interval excludes zero.
  No enabled scene may regress by more than 2% in median geometry time.
- DOSBox-X timing may rank 386-compatible candidates; it does not establish
  physical 386 performance. Report emulator and hardware results separately.

## Risks and dependencies

- **Image drift:** winding, signed area, 16-bit wrap, 8.8 UVs, inclusive
  endpoints, top-left ownership, palette byte arithmetic, and painter order
  differ by scene. Keep scene-specific parity modes and compare indexed
  frames plus palettes.
- **Near-plane instability:** clipping intersections can overflow or become
  non-finite. Use bounded clip buffers, finite checks, double reference math,
  and explicit divide guards.
- **Overflow in edge math:** prove coordinate bounds after viewport clipping;
  use 64-bit coverage products and validate extreme triangles before narrowing.
- **Depth/order mismatch:** equal depth and intersecting geometry can expose
  different behavior from painter order. Define a deterministic tie rule and
  keep legacy ordering unless the scene explicitly enables enhanced depth.
- **SIMD semantic drift:** FMA, reciprocal approximation, lane tails, and
  packed integer width change results. Keep scalar oracles and per-frame
  deterministic hashes; dispatch only to verified kernels.
- **Memory growth:** prepared records, bins, caches, and worker scratch compete
  with the DOS 8 MB constraint, port arena, and enhanced frame budget. Bound
  every allocation and preserve exact fallback before committing enhanced
  pixels.
- **Incomplete exact replay:** P2/P5 replay is currently limited to commands
  whose legacy visibility decision is available. Until an adapter can replay
  the complete ordered command stream, resource failure must not commit a
  partial enhanced frame; fail closed or preserve a complete pre-rendered
  compatibility frame.
- **Scene over-generalization:** P2/P5 worlds, P4/P8 composite objects, P3's
  dual map, and P6/P7 effects have different contracts. Keep adapters and
  material kernels specialized behind small stable interfaces.

Dependencies for implementation are limited to the existing renderer ABI,
versioned profile records, exact callbacks, scalar validation kernels, capture
tools, and benchmark probes. No new package, GPU API, or third-party renderer
is required. Changes to the DOS assembly path must remain compatible with the
external TASM/EOS build constraints recorded in [AGENTS.md](../AGENTS.md).

## Prioritized implementation checklist

### P0 — Establish workload and parity baselines `[complete 2026-11-21]`

- [x] Record representative P1/P2/P3/P4/P5/P8 frames, transition frames,
  palettes, and scene command counts at scale 1, 2, and 4.
- [x] Add or reuse stage timing for scene transform, clipping/projection, sorting,
  triangle setup, binning, coverage, sampling, resolve, copy, and presentation.
- [x] Report median, p95, and run-to-run spread with presentation/vsync excluded
  from CPU geometry timing. Include vertices, input/output triangles,
  clipped triangles, tile references, covered samples, and shaded samples.
- [x] Acceptance: baseline replay is deterministic; each measured stage has
  counters and timing boundaries that can be reproduced on the target CPU.

Evidence and reproducible measurements are in
[GEOMETRY_PROCESSING_BASELINE.md](GEOMETRY_PROCESSING_BASELINE.md). P0 adds an
opt-in versioned profile record and assembly markers; it does not change the
geometry or raster output. The named Windows CPU results are diagnostic
baselines, not DOS/386 performance evidence.

### P1 - Move triangle-invariant setup out of tile raster calls `[complete 2026-11-22]`

- [x] Add a bounded setup sidecar for scaled enhanced passes with edge
  increments, top-left ownership, normalized area, and active depth and
  attribute gradients. Keep the 1x path uncached because its seven-pair test
  showed no reliable win and the sidecar consumes resident memory.
- [x] Calculate setup once after clipping and before binning for 2x/4x raster
  scales; evaluate at each tile's first sample and advance edge values by exact
  integer steps across rows. Keep only the gradient order needed by active AA.
- [x] Reuse prepared texture/material state for row stride, wrap, repeat,
  material operation, and sampler selection; precompute texture-dimension
  reciprocals with triangle setup.
- [x] Bound screen coordinates before 64-bit edge math and check projected
  subpixel values before narrowing. Out-of-range geometry follows exact
  fallback before enhanced pixels are committed.
- [x] Acceptance: tile/worker parity fixtures cover shared edges, degenerates,
  tile crossings, 1x/2x/4x, coverage4, and adaptive AA. All six scene hashes
  match across the full pre-guard mode matrix; the final guarded binary matches
  exact/1x hashes. Seven-pair 2x/4x QPC sweeps show a repeatable raster win at
  2x/16-pixel tiles and 4x/8- and 32-pixel tiles. Seven paired P4/P5 2x replay
  medians show no material median regression, though their wide intervals do
  not prove a whole-scene speedup.

Implementation, the 1x cache rejection, limits, and reproducible measurements
are recorded in [GEOMETRY_PROCESSING_BASELINE.md](GEOMETRY_PROCESSING_BASELINE.md).
P1 optimizes user-selected 2x/4x modes in the native x64 enhanced renderer; it
does not alter automatic renderer dispatch, the DOS/386 renderer, or the exact
renderer contract. Its measured stage gains remain below the global threshold
for automatic dispatch changes.

### P2 — Add conservative hierarchical visibility and cache reuse `[complete 2026-11-22]`

- [x] Reuse the existing once-per-frame camera matrix and once-per-instance
  transformed indexed vertices; build a conservative common-plane instance
  bound from their camera-space outcodes.
- [x] Produce six-plane vertex outcodes alongside transformed positions,
  reject common-outcode instances/faces, bypass clipping for inside faces, and
  evaluate only mixed-face planes.
- [x] Keep the scratch frame/transform safe by recomputing masks for each
  transformed instance and copying them into the submitted command. P5 cannot
  reuse stale torus masks. Capacity failure uses the legacy clip path.
- [x] Acceptance: exact mode and exact fallback retain the old behavior;
  P2/P5 exact/1x/2x/4x indexed and palette hashes match on every common frame;
  counters confirm vertex reuse and rejected work; seven paired 2x scene runs
  provide whole-scene timing evidence. Clip/projection time improves by 46%
  (P2) and 55% (P5), while whole-scene intervals include zero and show no
  statistically established speedup or regression.

Implementation, C ABI and scratch layout, incremental-build dependency, parity
coverage, performance intervals, and reproducible commands are recorded in
[GEOMETRY_PROCESSING_BASELINE.md](GEOMETRY_PROCESSING_BASELINE.md). Existing
camera/instance transform reuse meant no second matrix cache was introduced;
frame-local outcodes are copied into commands instead of retaining a persistent
cache across P5 deformation frames.

### P3 — Separate math modules and formalize numeric contracts `[complete 2026-11-22]`

- [x] Extract pure clip/project/edge/setup math into the current
  `port/engine/core/render/geometry_pipeline.h/.cpp` Engine module (originally
  `enhanced_geometry_math.h/.cpp`) and stable count/prefix/scatter into
  `enhanced_tile_binner.h`. Keep frame-state, palette/mip/AA ownership in the
  orchestrator; command validation, raster, sampler, and resolve phases are
  explicitly grouped without introducing another state owner.
- [x] Record P1/P2/P3/P4/P5/P6/P7/P8 coordinate, winding, clip, UV, depth,
  wrap, and ordering policies beside the relevant projected/world/effect
  adapter profiles.
- [x] Define camera clip, 8.8 UV, 1/256-pixel, 64-bit edge, reciprocal-depth,
  and polygon-capacity ranges with fail-closed exact replay policy in
  [GEOMETRY_NUMERIC_CONTRACTS.md](GEOMETRY_NUMERIC_CONTRACTS.md).
- [x] Acceptance: direct math/binner boundary and failure tests pass; overflow
  after a valid command replays the complete ordered exact frame; P1/P2/P3/P4/
  P5/P8 scene and P5 exit smokes pass; seven paired P2/P5 capture runs have
  identical frame keys and index/palette hashes. Whole-render timing intervals
  include zero; no speedup is claimed.

The extraction keeps the public C/NASM ABI and exact route unchanged. Palette
and mip-coupled sampling/resolve remain with the frame owner to avoid duplicate
state. Module map, scene contracts, numeric bounds, validation, and paired timing
evidence are recorded in [GEOMETRY_NUMERIC_CONTRACTS.md](GEOMETRY_NUMERIC_CONTRACTS.md)
and [GEOMETRY_PROCESSING_BASELINE.md](GEOMETRY_PROCESSING_BASELINE.md).

### P4 — Optimize compatibility math only against its integer oracle `[complete 2026-11-22]`

- [x] Keep distinct frame-profile markers for P4 transform/project, normal
  transform, sort, and face submission; add separate projection-math and
  scanline/pixel-loop probes where the fused exact kernels cannot be split
  without changing their assembly contract.
- [x] Remove duplicate face-offset loads and the two unsigned divisions by six
  in P4's face submission loop using exact multiply/shift quotient math. Factor
  the existing signed integer XY projection into a shared port-only macro; do
  not replace its signed divide with an approximate reciprocal.
- [x] Keep all new assembly and arithmetic probes under `port/`; leave the
  TASM DOS source, protected mirror, and shipped release unchanged.
- [x] Acceptance: production P4 exact frame checkpoints and indexed pixel /
  palette comparisons match; all unsigned 16-bit face offsets match `/6`; the
  native exact face-submit stage improves in a seven-pair comparison. Build
  and target boundaries are audited. Native Windows timing is reported
  separately; no DOSBox or physical 386 performance result is claimed because
  the external TASM/EOS toolchain and physical target are unavailable here.

Implementation, probe methods, measurements, target boundaries, and
reproduction commands are recorded in
[GEOMETRY_PROCESSING_BASELINE.md](GEOMETRY_PROCESSING_BASELINE.md).

### P5 — Trial native SoA/SIMD geometry batches `[complete 2026-11-22; no production promotion]`

- [x] Add a benchmark-only SoA/AoSoA transform candidate for P2/P5 mesh
  cardinalities and carry the layout through transform, outcode generation,
  and face-indexed reads. Normals remain separate because the legacy normal
  transform has a distinct object-space arithmetic contract.
- [x] Compare scalar, SSE2, and runtime-gated AVX2 with 4/128/346-vertex
  workloads plus a 347-vertex safe-tail case. Time packing, transform,
  outcodes, and downstream face reads together.
- [x] Compare scalar/SSE2/AVX2 edge-mask batches at 8/16/32 sample spans.
  Perspective-plane stepping already has a separate tested SSE2/AVX2 pair
  path; its full-render benchmark has not justified automatic dispatch.
- [x] Acceptance evaluation: candidate output hashes and transformed values
  match the production scalar oracle. The 346-vertex AVX2 SoA/AoSoA synthetic
  pipeline is about 2.3% faster and AVX2 16/32-sample edge masks improve their
  isolated kernel, but there is no measured whole-scene win. SSE2 and smaller
  mesh candidates do not show a repeatable gain. Keep all new candidates in
  benchmark-only code; do not add them to production dispatch. This closes the
  trial, not the production-promotion gate.

Methods, exactness coverage, timings, limitations, and reproduction commands
are recorded in [GEOMETRY_PROCESSING_BASELINE.md](GEOMETRY_PROCESSING_BASELINE.md).

### P6 — Tune perspective recovery and tile hierarchy `[complete 2026-11-22; P2/P5 coarse rejection promoted]`

- [x] Measure reciprocal cost, tile-edge classification rate, tile occupancy,
  and triangles per tile. Tile classification telemetry is opt-in, and the
  normal profile path does not include its extra edge-evaluation cost.
- [x] Compare scalar divide, shared double reciprocal, float reciprocal plus
  Newton-Raphson, and two/four/eight pixel blocks against the double oracle.
  Add a conservative coarse tile rejection candidate and compare both policy
  settings against the unchanged scalar per-sample coverage oracle.
- [x] Keep stable order and deterministic depth ties. Benchmark tile size per
  scene and scale; do not hardcode a new universal size from a single case.
- [x] Acceptance: classifier and coarse-rejection output match the per-sample
  top-left coverage path, including randomized and worker/scale parity cases.
  Sampled P2/P5 captures remain index- and palette-hash exact. Coarse
  rejection improves raster time on both scenes in seven paired captures, with
  95% confidence intervals excluding zero, so it is enabled for the P2/P5
  camera-space route only. The nearest-sample reciprocal guard prevents all
  tested sample-index changes, but its cost overwhelms any divide savings.
  Tile-size intervals include zero; the existing tile policy remains.

Methods, timing intervals, candidate rejection, sampling limits, and replay
commands are in [GEOMETRY_PROCESSING_BASELINE.md](GEOMETRY_PROCESSING_BASELINE.md).

### P7 — Integrate by scene and maintain the evidence `[complete 2026-11-22]`

- [x] Keep P2/P5 on their camera-space clipping/projection path. The 2026-11-21
  baseline retained projected P1/P3/P4/P8 adapters; the 2026-11-22 follow-up
  added camera-space input by default while retaining the projected route for
  compatibility. The later floating-transform follow-up adds double pose math
  to P1/P3/P4/P8 while preserving their integer scene path for scene decisions
  and recovery. P2/P5 transforms and P6/P7 effects remain on their existing
  arithmetic paths.
- [x] Validate the P2/P5 coarse-rejection default against forced-off indexed
  captures (124 P2 and 56 P5 frame keys matched), exercise tile scales/workers
  in the renderer parity matrix, and run the complete Release test matrix including
  scene transitions, exact opt-out, fallback, memory-budget, and enhanced
  visual-quality checks.
- [x] Update the renderer index, architecture proposal, and baseline with the
  measured result, rejected candidates, supported boundaries, and CPU.
- [x] Acceptance: `-TestSuite All` completed with 116 passed and one skipped;
  the skipped `pal.repro` check requires archival P3/P4/P8 OMF inputs absent
  from this checkout. Worker/failure tests, all enhanced scene smokes, and the
  exact path passed. Performance claims name the CPU, resolution, path,
  workload, and measurement boundary. No DOS/386 qualification is inferred.

Final integration details and the provenance-test skip are recorded in
[GEOMETRY_PROCESSING_BASELINE.md](GEOMETRY_PROCESSING_BASELINE.md).

## References

- Project source and contracts: [renderer architecture](RENDERER_ARCHITECTURE.md),
  [enhanced renderer](ENHANCED_RENDERER.md),
  [CPU renderer modernization](CPU_RENDERER_MODERNIZATION.md),
  [world architecture](WORLD_ARCHITECTURE.md),
  [P4/P8 reconstruction](P4_P8_SCENES.md), and
  [asset formats](ASSET_FORMATS.md), and
  [geometry numeric contracts](GEOMETRY_NUMERIC_CONTRACTS.md).
- Juan Pineda, [A Parallel Algorithm for Polygon Rasterization](https://doi.org/10.1145/54852.378457),
  SIGGRAPH 1988. Edge equations support incremental coverage evaluation and
  independent sample tests, which motivate the enhanced tile setup described
  here.
- Intel, [64-IA-32 Architectures Optimization Reference Manual](https://cdrdv2-public.intel.com/821612/248966-Optimization-Reference-Manual-V1-050.pdf).
  The manual discusses SIMD data layout, gather trade-offs, and the precision
  cost of approximate reciprocal and refinement.
- The architecture proposal reflects source inspection and prior renderer
  evidence. Completed P0-P7 implementation and validation results are tracked in
  [GEOMETRY_PROCESSING_BASELINE.md](GEOMETRY_PROCESSING_BASELINE.md).
