# CPU Software Anti-Aliasing Architecture

## Scope

This is an architecture proposal for the native x64 CPU renderer. It does not
change the DOS source, the shipped exact renderer, scene code, or renderer
implementation. The original 320x200 indexed image and its palette remain the
compatibility boundary. The D3D11 path presents that image; geometry,
coverage, shading, and antialiasing stay on the CPU.

The proposal builds on the tiled enhanced renderer in
[`ENHANCED_RENDERER.md`](ENHANCED_RENDERER.md), its material sampling work in
[`TEXTURE_FILTERING_ARCHITECTURE.md`](TEXTURE_FILTERING_ARCHITECTURE.md), and
the source-level renderer contracts in
[`RENDERER_ARCHITECTURE.md`](RENDERER_ARCHITECTURE.md). It applies to the
enhanced geometry path for P1/P2/P3/P4/P5/P8. P6/P7 are authored indexed image
effects; they should keep their scene-owned kernels unless a separate,
explicitly chosen image-space filter is shown to preserve their look.

## Recommendation

Add an enhanced-only four-sample coverage mode as the practical geometric AA
path. Rasterize four fixed subpixel positions per logical 320x200 pixel, retain
the color and visibility result for each covered sample, shade ordinary
interior pixels once at a valid centroid, and resolve the sample colors through
the existing palette-aware output path. Use per-sample shading only for
boundary pixels or materials whose texture footprint needs it. Keep the
existing texture filters responsible for texture minification and leave the
display enlargement point-sampled.

Keep the existing `scale` supersampling path as the reference-quality option:
scale 2 is a uniform 2x2 grid (four shaded samples per output pixel), while
scale 4 is a 4x4 grid (sixteen shaded samples per output pixel). A later
adaptive mode can spend more samples only around difficult edges. Treat
FXAA/SMAA-style image filters as optional presentation choices and defer
temporal AA until the renderer can provide reliable motion and history
invalidation data.

The eventual `VOODKA_REFERENCE.exe` quality default should be four-sample
coverage only after the visual and frame-time gates below pass on representative
scenes. Keep `--renderer=exact` as the unchanged legacy route and provide an
explicit no-AA enhanced setting. Do not make AA a dependency of the shipped
`VOODKA.exe` or the original DOS build.

## Existing pipeline and starting point

The renderer produces a 320x200 INDEX8 target and a 768-byte VGA palette.
Enhanced geometry is collected, prepared, binned into tiles, rasterized by the
CPU, and resolved back to the logical target. P1/P3/P4/P8 use projected scene
profiles; P2/P5 use the world adapter. Scene order, material index arithmetic,
palette events, water, mirrors, logos, and other ordered passes remain
scene-owned. The reference renderer already has bounded frame storage, worker
tiles, per-scene exact fallback, and indexed, ordered-dither, and RGBA8 output
modes.

The current `--enhanced-scale` option rasterizes at `logical width * scale` by
`logical height * scale` and resolves each scale-by-scale block. Coverage is
tested at one pixel-center position per internal raster pixel. Thus scale 1 is
single-sample rasterization, scale 2 shades four regular subpixel locations per
logical pixel, and scale 4 shades sixteen. This is true supersampling: edge
coverage and texture/material shading both run at the larger sample count.
`covered_samples` is a count of passing raster pixels, not a multisample mask.
See the [scale allocation](../port/platform/enhanced_renderer.cpp#L1645),
[pixel-center coverage](../port/platform/enhanced_renderer.cpp#L4704),
[logical resolve](../port/platform/enhanced_renderer.cpp#L5039), and
[renderer options](../port/platform/enhanced_renderer.h#L17).

The logical frame is enlarged for the window with point sampling. That keeps
each source texel crisp and makes AA resolution distinct from monitor
resolution. Material filtering is a separate operation: the enhanced path
already offers bilinear, mip-based, anisotropic, and EWA sampling, while a few
legacy material contracts intentionally require nearest sampling.

The existing synthetic oracle demonstrates why the two controls must remain
separate. On its checkerboard pattern, scale 4 with nearest sampling was much
closer to the high-sample reference than scale 1; applying bilinear at every
internal sample softened the pattern. Those measurements are useful for
texture aliasing but do not establish polygon-edge quality or whole-scene
performance. The current renderer's own
[quality oracle](ENHANCED_RENDERER.md#synthetic-filter-quality-oracle) already
provides patterns, subpixel phases, color metrics, and timing hooks to extend.

## Technique comparison

| Technique | What it improves | CPU cost and memory | Fit for this renderer |
|---|---|---|---|
| Uniform supersampling (SSAA) | Polygon edges, texture aliasing, thin detail, and much of the shimmer caused by subpixel motion | Shading and sample writes grow with sample count. Scale 2 is 4x pixel work; scale 4 is 16x. Intermediate color, depth, and resolve data grow with the internal pixel count. | Already implemented and best as the high-quality reference and capture mode. Keep it configurable; scale 4 is too expensive to assume as the live default. |
| Multisample coverage (MSAA) | Polygon silhouettes and geometric subpixel coverage | A 4x mode does four edge/depth tests and stores four visibility/color results, but can shade an ordinary pixel once. Sample storage is modest at 320x200. | Best first AA addition. It needs per-sample color ownership and must preserve each scene's depth or painter-order contract. It does not solve texture aliasing by itself. |
| Analytic area coverage | Polygon edge coverage with fewer explicit samples | Exact triangle-square clipping and area evaluation can reduce sample quantization but adds setup and edge arithmetic. Correct composition of multiple overlapping layers remains necessary. | Possible later quality backend for boundary pixels. Start with fixed 4x/8x patterns; they are simpler to validate against the renderer's current top-left fill rules. |
| Edge-aware image filtering (FXAA/SMAA/MLAA) | High-contrast edges in the completed image | Low memory and one or a few image passes. Edge searches and neighborhood loads are predictable but add work to every output pixel. | Optional fallback or style preset after RGBA reconstruction. It cannot distinguish a polygon edge from a one-pixel texture or palette feature without geometry metadata, so it can blur intended detail. |
| Temporal AA (TAA) | Subpixel detail and shimmer accumulated over multiple frames | Low sample count per frame but requires history color, motion/reprojection, depth or surface identity, disocclusion checks, and reset rules. | Defer. Current scene interfaces do not provide trustworthy per-pixel motion for all custom paths, and abrupt palette, scene, water, and flash changes can ghost. |
| Hybrid coverage + adaptive supersampling | Geometric edges at low cost, with extra work where a fixed pattern is uncertain | Four coverage tests per pixel; shade once in uniform interiors; refine only edge/high-variance pixels under a fixed budget. | Recommended end state. Add after a deterministic 4x coverage baseline exists and profiling identifies the difficult pixels. |

## Proposed architecture

### 1. Keep AA policy separate from texture sampling and presentation

Add an enhanced-renderer AA policy that is independent of
`VoodkaEnhancedRendererOptions::scale`, the global texture filter, sampler
filter overrides, color space, output mode, and window size. Preserve the
meaning of the existing scale option for callers and captures. A versioned
configuration can expose:

| Policy | Use |
|---|---|
| `none` | Enhanced single sample, useful for comparisons and low-cost playback. |
| `coverage4` | Four fixed geometric coverage samples with centroid shading where safe. Recommended live profile after validation. |
| `adaptive` | Four coverage samples everywhere; shade additional samples in selected edge or high-variance pixels under a deterministic frame budget. |
| `ssaa2`, `ssaa4` | Existing scale 2 and scale 4 behavior, clearly named as quality/reference modes. |
| `fxaa` or `smaa` | Optional final image filter for users who prefer a softer edge treatment. |
| `temporal` | Reserved for a later version with complete motion, identity, and reset contracts. |

The command line can offer a single `--aa` selector while retaining
`--enhanced-scale` as the explicit SSAA control. Invalid values should be
rejected. Logs and frame-capture metadata should record AA mode, sample count,
sample-shading rate, color space, output mode, renderer, and fallback state.

### 2. Reuse the tiled command stream and preserve sample ownership

Keep triangle clipping, scene adapters, tile bins, worker scheduling, and
ordered pass boundaries. Give each tile a fixed four-position sample pattern
per logical pixel. Use a deterministic, rotationally balanced pattern rather
than temporal jitter so repeated captures remain stable. Use the same
top-left/edge inclusion rule at each subpixel location.

Each sample must retain the currently visible surface result. For P2/P5,
visibility must follow the selected depth policy at each sample. For
P1/P3/P4/P8, preserve the scene's existing face submission order and
scene-owned culling; each covered sample is overwritten in that same order.
Do not resolve each triangle independently. A shared edge, overlapping face,
or later scene pass must produce the same ownership that the corresponding
single-sample pipeline would produce at that subpixel location.

Tile-local sample storage is preferable to full-frame high-resolution
surfaces. Workers already own tiles, so a worker can evaluate sample masks,
shade, and resolve its tile without writing another worker's pixels. Keep
enhanced output staged until the whole-frame preflight and render succeed, as
the current fallback design requires. If worker startup fails but serial
scratch fits, keep the existing serial tile path. If AA-specific storage or
preflight fails, retry the entire frame through non-antialiased enhanced
rendering; if that route also fails, use only the existing scene-eligible
exact fallback. Never expose a partially resolved frame.

### 3. Separate coverage tests from shading frequency

For each pixel and triangle, evaluate the four sample positions using the
existing incremental edge equations. The resulting 4-bit mask describes
which subpixels the primitive covers. Use the mask to update per-sample
ownership. Set up UV, perspective, and material gradients once per primitive
as today.

Shade a single covered centroid for fully covered interior pixels. For partial
coverage, shade a valid centroid of the covered sample set and share the
result across those samples for ordinary materials. Allow sample shading at
coverage boundaries for materials with strong texture variation or where
the centroid approximation fails the image-quality oracle. P3's dual-map
index addition and any other legacy arithmetic must keep their existing
sampling rules; a generic AA path must not silently replace them with color
filtering.

This reduces the main cost relative to scale 2: four coverage checks can
produce geometric coverage while ordinary interiors do one texture shade
instead of four. Full per-sample shading remains available for textured
reference captures. Existing trilinear, anisotropic, and EWA filters remain
responsible for minification inside a surface. Geometry AA must not be
misreported as a texture-filter improvement.

### 4. Resolve in color space, then quantize once

Do not average palette indices. For each logical output pixel, average the
visible sample colors in the selected working color space: compatibility,
display RGB, or linear light. If all samples have one identical palette index,
retain that index. Otherwise quantize the averaged color once through the
frame's palette snapshot or write RGBA8. If ordered dithering is selected,
apply it after the sample resolve, using logical output coordinates so the
dither pattern stays fixed when the window is resized.

History, if added later, should use linear RGB and should also be resolved
before palette quantization. Keep the existing point-sampled 320x200
presentation enlargement; do not add a second, implicit post-present filter.

### 5. Add adaptive work only after the baseline is measurable

Use coverage masks, neighboring edge masks, and the range of per-sample color
or depth to identify pixels that need more work. Refine only those pixels with
additional coverage or shading samples. Allocate refinement in stable order
under a per-frame budget, for example: polygon silhouettes first, thin or
high-contrast geometry second, and high-frequency texture edges only when the
material profile permits it. Record requested and granted refinements so the
budget cannot change silently with worker timing.

The initial implementation should use a fixed pattern and deterministic
selection. Avoid stochastic per-frame samples until temporal accumulation is
fully specified. The existing scale 2/4 path remains the independent
high-sample reference for deciding whether adaptive refinement is useful.

### 6. Reserve temporal accumulation for a later capability level

TAA should not be enabled from color history alone. Before enabling it, every
participating scene needs previous-to-current motion or a stable surface
identifier, enough depth/coverage data to reject disoccluded history, and
explicit invalidation on scene transitions, palette epochs, flashes, large
camera cuts, water target swaps, and output or renderer changes. P6/P7 should
opt in only if their image-space motion can be represented reliably.

When that contract exists, jitter the projection across a short fixed sample
sequence and accumulate in linear RGB with a bounded history weight. Clamp
history to the current neighborhood, and reject history across
surface/coverage discontinuities. Clear history on `ModPos` jumps and on
palette or scene identity changes. Compare static subpixel motion and moving
geometry separately; one cannot stand in for the other.

## Cost and compatibility model

The logical target contains 64,000 pixels. A four-sample buffer with one byte
of color per sample is 256,000 bytes (about 250 KiB); four 32-bit depth values
add 1,024,000 bytes (about 0.98 MiB). A four-sample RGBA8 color buffer is
1,024,000 bytes. These figures exclude tile metadata,
working-color precision, texture caches, and alignment. They are small for a
modern x64 process but should be charged to the renderer's existing 96 MiB
owned-storage budget. Tile-local buffers lower persistent traffic and improve
cache locality, but their worker scratch must be included in the same
preflight.

At scale 4, the existing full-frame path rasterizes 1,024,000 internal pixels
for each 64,000-pixel output frame. It runs every covered pixel's texture and
color logic at that resolution. The published synthetic mixed-triangle
benchmark on a Ryzen 5 3600 measured 37.62 ms median with automatic workers at
that scale; it excludes scene assembly and D3D presentation and is not a full
scene prediction. It is still enough evidence to keep full scale 4 as an
opt-in quality path rather than assume it can meet a 70 Hz budget. Four-sample
coverage can test four positions while shading many fully covered pixels only
once.

The original DOS target was a 386-class machine with 8 MiB RAM. Even if a
four-sample surface fits in memory, the extra edge work and resolve are not a
reasonable addition to the original 70 Hz contract. Preserve the original
assembly renderer and release image exactly. The AA proposal is for the native
reference path, where SIMD and worker tiles are available, and it must retain a
serial scalar fallback for machines without optional CPU features.

## Baseline capture and benchmark (2026-11-21)

The Release baseline used Visual Studio 2026, the vendored NASM executable,
and an AMD Ryzen 5 3600 (12 logical processors). `enhanced_renderer_bench
--color-space display` rendered the deterministic mixed-128 workload. Median
times in milliseconds were:

| Internal scale | Serial | Automatic workers | Checksum across worker counts |
|---|---:|---:|---|
| 1 (320x200) | 10.8119 | 2.3640 | `45a5d93e08d08760` |
| 2 (640x400) | 43.5048 | 9.9592 | `4435526e3a2cf80b` |
| 4 (1280x800) | 170.2264 | 38.1643 | `0793cd56655ffe2a` |

The benchmark's checksum and raster counters matched for serial and parallel
workers at each scale. These are synthetic renderer timings; they exclude
scene assembly and D3D presentation. The scale 2 row is the relevant software
render baseline for the proposed four-sample path, not a production scene
prediction.

`port/tools/validate/aa_scene_capture.ps1` captures exact and enhanced runs of
P1 through P8 with silent libxmp audio, a 3.5 second run window, and five
selected PNG samples per run. Enhanced capture explicitly uses the current
defaults: scale 2, depth on, bilinear filtering, display RGB, indexed output.
The generated manifest, frame records, logs, hashes, and PNGs are retained in
the ignored build directory
`port/build/Release/aa-baseline-captures-20261121/`. The exact/enhanced run
frame counts were:

| Scene | Exact | Enhanced |
|---|---:|---:|
| P1 | 125 | 125 |
| P2 | 261 | 255 |
| P3 | 228 | 229 |
| P4 | 247 | 251 |
| P5 | 262 | 260 |
| P6 | 271 | 261 |
| P7 | 262 | 262 |
| P8 | 260 | 260 |

The runs start from the same part seek but are not replayed from a locked
timeline, so their raw streams are evidence that both modes render every scene
and provide visual samples; they are not a paired pixel-parity oracle. The P7
recordings happen to be byte-identical because this scene follows the
indexed-effect compatibility path. P2/P3/P4/P5/P8 samples were visually
inspected. P1's short sample window remains in its dark fade-in and does not
qualify its later geometry appearance. P6/P7 have no triangle-AA expectation.

The deterministic timeline harness also captured and replayed the P2 palette
transition at ModPos `0x0400..0x0502` and P5 live water at `0x1600..0x1620`
twice per mode. Both exact runs per scene matched their retained baseline and
each repeated stream. Enhanced runs preserved the exact scene palette and
repeated byte-identically. The adapter comparison reported:

| Scene | Presentations | Exact p50/p95 interval (us) | Enhanced p50/p95 interval (us) | Exact baseline |
|---|---:|---:|---:|---|
| P2 | 474 | 6,943 / 7,128 | 13,900 / 17,569 | matched |
| P5 | 222 | 6,944 / 7,137 | 7,258 / 13,956 | matched |

This capture uses the exact timeline harness and enhanced scale 1. Its
intervals include timeline replay, D3D presentation, recording, and host
scheduling; they are not isolated raster or four-sample AA timings. The
manifest and exact/enhanced sample PNGs are in the ignored build directory
`port/build/Release/aa-baseline-transitions-20261121/`.

## Geometric quality oracle baseline (2026-11-21)

`port/tools/validate/aa_geometry_selftest.cpp` adds an independent geometric
reference and renderer ownership checks. Run it with
`ctest --test-dir port/build/Release -C Release -R
"^enhanced_renderer.geometry_quality$"`. Its 32x32 fixed-point sample grid
evaluates 1,024 positions per logical pixel with a top-left edge rule. It
measures a white indexed triangle on black so output intensity is also the
resolved geometric coverage. A perspective-UV fixture computes screen
barycentrics and reciprocal-depth interpolation independently for each of the
32x reference samples, samples a nearest-filtered texture ramp, applies the
independently calculated flat shade, and compares the final indexed color
image. It also checks a center texel against affine interpolation. A shared
rectangle fixture verifies that each reference sample on either side of the
diagonal has exactly one owner and compares the resolved color with the
32x mesh result. The oracle also checks clipped geometry, painter ordering,
depth ordering, outer framebuffer guards, and deterministic repeated renders.

The five flat-color silhouette fixtures cover shallow and steep diagonals,
vertical and near-horizontal edges, and a subpixel sliver. Each has eight
static fractional-pixel phase positions; scale 2 is rendered twice per phase.
Every repeated image matched, and the phase sweep produced distinct coverage
images. Mean measurements across the five base fixtures were:

| Scale | Boundary coverage MAE | Boundary color MAE (index units) | PSNR (dB) | SSIM | Mean Delta E76 | Edge contrast ratio | Thin-feature recall |
|---|---:|---:|---:|---:|---:|---:|---:|
| 1 | 0.239442 | 57.945 | 31.333 | 0.986251 | 23.689 | 1.041342 | 0.709204 |
| 2 | 0.149521 | 26.718 | 37.175 | 0.993525 | 14.518 | 1.199684 | 0.830902 |
| 4 | 0.057947 | 12.692 | 44.529 | 0.997476 | 5.854 | 1.070439 | 0.916493 |

The perspective-textured ramp fixture reports full-image color quality
separately:

| Scale | PSNR (dB) | SSIM | Boundary color MAE (index units) | Mean Delta E76 | Edge contrast ratio |
|---|---:|---:|---:|---:|---:|
| 1 | 26.9995 | 0.878300 | 22.603 | 8.720 | 0.954055 |
| 2 | 27.0867 | 0.845786 | 11.234 | 4.361 | 1.322200 |
| 4 | 27.0779 | 0.842427 | 8.534 | 3.230 | 1.117080 |

Boundary coverage MAE, color error, Delta E, and thin-feature recall are
computed from the flat silhouette fixtures, with candidate intensity
normalized to the brightest fully covered pixel (or the brightest observed
pixel for the sliver, which has no fully covered output pixel). PSNR and SSIM
use the full logical image. This keeps geometric coverage separate from the
perspective texture check and avoids averaging unlike failure classes into a
single score. Detailed per-fixture and per-phase rows plus raw scale-2 and
32x-reference frame records are retained under
`port/build/Release/aa-geometry-quality-20261121/` (ignored build output).

The baseline confirms the expected scale trend on broad edges, while the
sliver remains difficult: scale 2 has 0.384786 boundary coverage MAE and
0.497436 feature recall there; scale 4 reduces these to 0.120975 and 0.764103.
Across fixtures, scale 4 averages 0.057947 MAE, just above the original 0.05
quality target. The target remains an acceptance gate for the new coverage
and adaptive modes, not a claim about the current SSAA path.

## Four-sample coverage implementation (2026-11-21)

`VOODKA_REFERENCE.exe --aa=coverage4` now selects an enhanced-only fixed
rotated-grid pattern with sample positions `(6,2)`, `(14,6)`, `(2,10)`, and
`(10,14)` in sixteenths of a logical pixel. The public `scale` option remains
independent: coverage4 forces four raster sample slots per logical pixel while
`ssaa2` and `ssaa4` keep their original uniform grids. Each sample uses the
existing fixed-point top-left edge rule and owns its own painter result or
depth value. Geometry preparation, clipping, tile bins, scene submission order,
and exact replay are shared with the existing path. P3 dual-map material index
addition continues to shade each visible sample with its original arithmetic.

The implementation reuses the renderer's bounded scale-2 color and depth
storage as four sample slots per logical pixel. This avoids a second full
sample/depth allocation and keeps the frame within the existing 96 MiB
renderer budget. When statistics are enabled, a 64,000-byte logical-pixel mask
records distinct visible coverage. AA storage preflight happens before the
frame begins; an AA-only allocation or budget failure releases the larger
scratch and retries the complete enhanced frame at scale 1. If that retry
cannot begin, the existing exact fallback owns the frame. No partially
resolved AA image is committed. Versioned AA config and statistics APIs keep
the assembly-facing renderer-options layout unchanged. Capture CSV records
requested and active modes, coverage and shading counts, resolved edges,
allocation high-water, and fallback state. The launch log also names the
selected mode, scale, filter, color space, output, and worker count.

Shading runs once at the centroid of visible samples for ordinary full
coverage pixels. Boundary pixels can shade each visible sample. Materials with
the high-frequency hint can request the same behavior; P3 index-add materials
always sample individually. Existing mip, anisotropic, and EWA paths still
choose texture footprints independently. Resolve averages working palette
colors in the selected color space, quantizes once for indexed output, applies
ordered dither after resolve, or writes RGBA8 sRGB. The window enlargement
remains point sampled.

The independent geometry oracle and enhanced-renderer unit test pass the
following coverage4 checks: static phase repeatability, serial/four-worker
byte equality, shared-edge ownership without cracks, painter order, per-sample
depth order, clipping guards, indexed/ordered-dither/RGBA output, compatibility
and linear palette resolve, AA statistics, and injected allocation failure
with a complete scale-1 frame. Coverage4 was also captured through P1-P8; the
P6/P7 indexed effects remain on their existing scene paths. Replayed P2 palette
transition frames (474 total) and P5 live-water frames (222 total) matched
between repeated coverage4 runs, retained exact palette hashes on every frame,
and recorded the expected active mode without renderer fallback. Representative
P2, P4, P5, and P8 images were visually inspected. Capture and report files
remain in ignored `port/build/Release/aa-coverage4-*` directories.

The fixed pattern averages 0.083090 boundary coverage MAE across the five
flat-color fixtures, compared with 0.149521 for scale 2 and 0.057947 for scale
4. Mean thin-feature recall is 0.905100 versus 0.830902 at scale 2. The
perspective-textured ramp scored 27.223 dB PSNR, 0.880342 SSIM, 13.006 indexed
levels boundary color MAE, 5.021 Delta E76, and 0.963881 edge-contrast ratio.
The sliver remains hardest at 0.123102 coverage MAE and 0.7615 recall. These
results improve on scale 2 but do not meet the 0.05 coverage gate; that gate
remains assigned to adaptive refinement.

On the AMD Ryzen 5 3600, paired deterministic timeline captures reported
coverage4 P2 p50/p95 presentation intervals of 28.1/34.2 ms and P5 intervals
of 11.1/24.7 ms. Enhanced scale-1 comparison intervals were 15.7/20.3 ms on
P2 and 7.5/16.5 ms on P5; exact intervals were about 6.9/7.1 ms. These
captures include timeline replay, recording, D3D presentation, and host
scheduling, so they are not isolated CPU raster timings. Both coverage4 scene
p95 values exceed the 14.29 ms playback budget. Keep this mode opt-in until
P3 profiling and optimization establish the accepted quality/performance
trade-off.

## Prioritized implementation checklist

The checklist records implementation status and evidence. A checked item
means its deliverable is implemented and its local validation passes; each
phase gate records whether the resulting quality or performance target passes.
Future optional quality modes remain explicitly gated below.

### P0 — Freeze the AA contract and baseline

- [x] Define the enhanced-only mode/configuration contract, including
  `none`, `coverage4`, `adaptive`, and existing `ssaa2`/`ssaa4` modes.
- [x] Record baseline exact and enhanced captures for P1/P2/P3/P4/P5/P8,
  plus representative P6/P7 frames and palette transitions.
- [x] Extend frame statistics in the design with coverage tests, covered
  samples, distinct covered pixels, shaded pixels/samples, resolved edge
  pixels, refinement work, allocation high-water, and fallback reason.
- [ ] Separate raster, shading, resolve, and presentation timings. Retain
  checksums and palette hashes in every benchmark record.

**Gate:** exact mode remains byte-identical (indices and palette), repeat
captures are deterministic, and current `scale` values keep their documented
meaning. Exact/enhanced captures cover all eight scenes, and P2/P5 transition
replays passed retained-baseline and repeat-stream checks. The scale/worker
benchmark is recorded above. Per-stage timings remain open within this baseline
phase. The four-sample statistics are defined above; their implementation is
tracked in P2/P3 below.

### P1 — Establish a geometric quality oracle

- [x] Add synthetic triangles and meshes covering horizontal/vertical edges,
  shallow and steep diagonals, subpixel slivers, shared edges, clipped edges,
  intersecting painter-ordered faces, and depth overlap.
- [x] Render an independent 16x or higher supersampled reference with
  perspective-correct attributes where the scene contract supports them.
- [x] Compare coverage alpha separately from final RGB. Report mean absolute
  boundary coverage error, boundary-pixel color error, PSNR, SSIM, Delta E,
  edge contrast, and thin-feature recall. Do not use one aggregate score as
  the only quality decision.
- [x] Add static subpixel-phase sweeps and deterministic repeated-frame checks.

**Gate:** no cracks or double ownership on shared edges; mean absolute
boundary coverage error at most 0.05 against the high-sample oracle on the
defined fixture set; no meaningful loss of one-pixel feature recall compared
with the existing scale 2 path. The topology, clipping, painter/depth order,
phase repeatability, and perspective interpolation checks pass. The existing
scale-4 baseline averages 0.057947 boundary coverage MAE, while its 2x sliver
recall is 0.497436. These record the unresolved quality target that the new
coverage and adaptive modes must meet; candidate AA modes remain subject to
this gate.

### P2 — Implement four-sample coverage in the enhanced geometry path

- [x] Reuse triangle setup, tile bins, clipping, and scene order. Add a fixed
  four-position sample pattern and per-sample coverage mask.
- [x] Preserve per-sample painter ownership in P1/P3/P4/P8 and per-sample depth
  behavior in P2/P5.
- [x] Shade interiors once at a valid centroid. Add a material-controlled
  sample-shading option for boundaries and high-frequency cases.
- [x] Resolve palette colors through the captured palette and selected color
  space; quantize once or emit RGBA8.
- [x] Include all buffers and worker scratch in storage preflight. Fall back
  for the whole frame on resource failure and report the reason.
- [x] Preserve current exact callbacks and keep the DOS and shipped exact
  renderer paths untouched.

**Gate:** all synthetic ownership fixtures pass; serial and parallel outputs
are byte-identical; palette transitions, order, and frame capture metadata
remain deterministic; allocation-failure injection produces a complete
non-AA or exact frame without partial output. Coverage4 topology, order, depth,
clipping, worker parity, output modes, and injected allocation fallback pass.
Repeated deterministic P2/P5 runs are identical (474/474 and 222/222 frames);
coverage4 retains the exact palette on all replayed frames and reports active
mode without renderer fallback. The separate 0.05 quality gate remains open for
P4; P2 establishes a fixed coverage baseline at 0.083090 mean boundary MAE.

### P3 — Benchmark and qualify the four-sample mode

- [ ] Compare `none`, current scale 2, scale 4, and `coverage4` with the same
  Release build, worker counts, color space, output mode, and scene inputs.
- [ ] Measure warm and cold p50/p95 for P1/P2/P3/P4/P5/P8 representative
  frames. Report raster, shading, resolve, presentation, sample counts,
  allocations, and fallback separately.
- [ ] Run the full timeline with recording off for performance, then use
  deterministic capture runs for visual and palette comparison.
- [ ] Include at least one lower-end modern CPU and a scalar-only run; keep
  hardware and compiler details with each result.

**Gate:** at 320x200, `coverage4` should reduce p50 CPU render-plus-resolve
time by at least 20% versus current scale 2 on the same representative
geometry workloads, with no scene above a 5% p95 regression. The full
playback path should not add missed 70 Hz retraces on the qualified host
(14.29 ms per frame budget). If either gate fails, retain `coverage4` as an
opt-in and profile the responsible stage before changing the default.

### P4 — Add adaptive refinement

- [ ] Profile edge and high-variance pixel frequency per scene.
- [ ] Add deterministic refinement priorities and a bounded work budget.
- [ ] Compare adaptive output to scale 2 and scale 4 references on thin
  geometry, texture edges, and subpixel motion.
- [ ] Expose refinement work and budget saturation in logs/capture metadata.

**Gate:** adaptive mode improves boundary error or thin-feature recall over
`coverage4` while staying within its declared per-frame work budget. Its p95
render cost must be below scale 2 for the same fixture set; otherwise keep it
an offline quality option.

### P5 — Evaluate optional image filtering and temporal AA

- [ ] Prototype FXAA/SMAA only after the enhanced output is available in
  truecolor working space. Check pixel art, texture edges, palette flashes,
  and pure-black presentation bars for unintended blur.
- [ ] Add TAA only after every opted-in scene supplies motion/identity data,
  disocclusion rejection, and complete history reset triggers.
- [ ] Measure ghosting and edge stability through scene cuts, ModPos jumps,
  palette changes, water swaps, and fast geometry motion.

**Gate:** post filters remain explicit options unless the user-selected style
benefits. TAA stays disabled for scenes without complete motion and reset
contracts and must show lower static-edge shimmer without trails on the moving
and palette-transition fixtures.

## Benchmark and reporting rules

Use fixed scene inputs and exact frame alignment. Report both the enhanced
renderer time and the complete frame interval; they answer different
questions. Use paired runs with warm-up, enough frames for stable p50/p95,
alternating mode order to reduce thermal bias, and separate worker-count
checks. Report output hashes and visual metrics next to timings. Preserve
current CTest labels and classify any new deterministic oracle as unit or
integration deliberately; timing thresholds belong in a manual benchmark
report, not a flaky wall-clock test.

The required comparison set is exact, enhanced `none`, `coverage4`, scale 2,
scale 4, and each optional post filter. Run it on synthetic geometry, at least
one scene from each renderer adapter family, P5 live water, and P1/P8 palette
or outro transitions. A passing synthetic benchmark does not prove full-demo
visual parity, and a passing build does not prove frame-time or historical
hardware compatibility.
