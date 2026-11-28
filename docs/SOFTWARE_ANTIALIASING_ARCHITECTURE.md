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
CPU, and resolved back to the logical target. P1/P3/P4/P8 use camera-space
input by default and retain projected input as a compatibility mode; P2/P5 use
the world adapter. Scene order, material index arithmetic,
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
P1 through P8 with audio disabled for deterministic render timing, a 3.5 second run window, and five
selected PNG samples per run. Enhanced capture explicitly uses the current
defaults: scale 2, depth on, bilinear filtering, display RGB, indexed output.
The generated manifest, frame records, logs, hashes, and PNGs were transient
outputs in the ignored build directory
`port/build/Release/aa-baseline-captures-20261121/`. Repository cleanup removed
those local artifacts after their counts and visual findings were recorded
here. Regenerate them with `port/tools/validate/aa_scene_capture.ps1`. The
exact/enhanced run frame counts were:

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
manifest and exact/enhanced sample PNGs were temporary outputs in the ignored
`port/build/Release/aa-baseline-transitions-20261121/` directory and were
removed during cleanup.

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
| 1 | 0.239443 | 57.945 | 31.333 | 0.986251 | 23.689 | 1.041342 | 0.709204 |
| 2 | 0.100978 | 24.437 | 38.925 | 0.994847 | 9.995 | 0.995663 | 0.830902 |
| 4 | 0.047397 | 11.470 | 45.464 | 0.997895 | 4.770 | 1.009611 | 0.916493 |

The perspective-textured ramp fixture reports full-image color quality
separately:

| Scale | PSNR (dB) | SSIM | Boundary color MAE (index units) | Mean Delta E76 | Edge contrast ratio |
|---|---:|---:|---:|---:|---:|
| 1 | 26.9995 | 0.878300 | 22.603 | 8.720 | 0.954055 |
| 2 | 27.0867 | 0.845786 | 11.234 | 4.361 | 1.322200 |
| 4 | 27.0779 | 0.842427 | 8.534 | 3.230 | 1.117080 |

Boundary coverage MAE, color error, Delta E, and thin-feature recall are
computed from the flat silhouette fixtures. Candidate intensity is normalized
to an independently computed full-coverage flat-shade value. This avoids
treating the brightest partial pixel of a subpixel sliver as full intensity.
PSNR and SSIM use the full logical image. This keeps geometric coverage
separate from the perspective texture check and avoids averaging unlike failure
classes into a single score. Detailed per-fixture and per-phase rows plus raw
scale-2 and 32x-reference frame records were written under the ignored
`port/build/Release/aa-geometry-quality-corrected/` directory during
qualification. Those temporary outputs have been cleaned; the metrics and
fixture definitions remain in this document and the oracle source.

The corrected oracle confirms the expected scale trend on broad edges. The
sliver remains difficult for uniform sampling: scale 2 has 0.142068 boundary
coverage MAE and 0.497436 feature recall there; scale 4 reduces these to
0.068223 and 0.764103. Across fixtures, scale 4 averages 0.047397 MAE and
meets the 0.05 quality target. The corrected baseline is used for coverage4
and adaptive comparisons below.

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
were written to ignored `port/build/Release/aa-coverage4-*` directories during
qualification and removed during repository cleanup.

The fixed pattern averages 0.072370 boundary coverage MAE across the five
flat-color fixtures, compared with 0.100978 for scale 2 and 0.047397 for scale
4. Mean thin-feature recall is 0.905100 versus 0.830902 at scale 2. The
perspective-textured ramp scored 27.223 dB PSNR, 0.880342 SSIM, 13.006 indexed
levels boundary color MAE, 5.021 Delta E76, and 0.963881 edge-contrast ratio.
The sliver remains hardest at 0.069502 coverage MAE and 0.7615 recall. These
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

## Adaptive refinement, profiling, and post-filter implementation (2026-11-21)

All new modes remain confined to `VOODKA_REFERENCE.exe`. The shipped
`VOODKA.exe`, original DOS renderer, and exact callbacks are unchanged.
`none`, `coverage4`, `adaptive`, `ssaa2`, and `ssaa4` share the existing
enhanced raster path. `--aa-budget` bounds adaptive work. A separate
`--post-aa=fxaa` option enables a single truecolor post-filter; it selects
RGBA8 output automatically and can be combined with any geometry mode.
Without that option, indexed output and current behavior remain the default.

The versioned timing record now reports setup, raster, sampled material worker
time, resolve, post-filter, and presentation. Material time is sampled at
1/128 shade calls and summed across workers, so it is diagnostic and can
exceed raster wall time. Post-filter time is a component of presentation on
indexed compatibility scenes; those two fields overlap and must not be added
together. `metrics.csv` also records AA mode, sample counts, adaptive candidate
counts, work and budget saturation, allocation high-water, fallback state,
index/palette hashes, and QPC intervals. The profile path writes no raw frames.

### Four-sample scene benchmark

Matched Release profiles used one worker, display color space, bilinear
filtering, depth enabled, indexed output, and identical replayed scene inputs.
Recording was off; exact and enhanced repeats retained matching palette
hashes. Values below are warm CPU render-plus-resolve p50/p95 milliseconds
from the first repeat. This is a serial diagnostic comparison; full playback
uses the renderer's automatic worker pool.

| Scene | SSAA2 p50/p95 (ms) | Coverage4 p50/p95 (ms) | p50 change | Coverage4 complete interval p95 (ms) |
| --- | ---: | ---: | ---: | ---: |
| P1 | 21.23 / 27.62 | 12.34 / 15.49 | -41.9% | 17.25 |
| P2 | 63.15 / 79.27 | 32.09 / 40.66 | -49.2% | 42.76 |
| P3 | 9.98 / 14.71 | 10.50 / 13.46 | +5.2% | 15.56 |
| P4 | 55.94 / 72.45 | 24.81 / 36.94 | -55.6% | 39.48 |
| P5 | 23.31 / 53.72 | 12.00 / 25.78 | -48.5% | 28.37 |
| P8 | 42.53 / 57.57 | 18.57 / 23.37 | -56.4% | 25.10 |

The fixed four-sample path is much cheaper than scale 2 on five measured
scenes. P3 is 5.2% slower at p50, so the per-scene 20% p50 target does not
pass for every workload. The single-worker representative intervals also
exceed the 14.29 ms 70 Hz budget in several scenes. Keep coverage4 opt-in for
now; do not change the default based only on the synthetic geometry benchmark.

The same synthetic Release benchmark compared all live candidates on one
worker (warm p50/p95 in milliseconds): `none` 13.63/15.33, SSAA2
52.58/56.44, SSAA4 217.87/257.07, coverage4 23.83/26.59, and adaptive
63.85/70.65 at a 262,144-work budget. This confirms the supersampling cost
curve and the four-sample advantage on that workload; high-quality adaptive
refinement costs more than SSAA2. The six-scene profile harness also records the
first 30 cold frames and remaining warm frames separately, with setup/raster/
resolve, shading-worker sum, presentation interval, allocation high-water,
sample counts, hashes, and fallback fields in `metrics.csv` for each paired
run. Scene CPU summaries above focus on the warm SSAA2-versus-coverage4
comparison; full CSV profiles are generated by
`port/tools/validate/aa_benchmark.ps1`.

The recording-off full playback check ran the complete sequence with the
automatic eight-worker pool, audio disabled, and the normal 70 Hz clock.
Coverage4 presented 17,632 frames in 4.16 minutes, used AA mode 1 throughout,
and reported no renderer or AA fallback. Its render-plus-resolve p50/p95 was
5.31/8.39 ms. Exact mode completed in the same 4.16 minutes with 17,633
presentations. Full presentation intervals were 14.28/14.40 ms p50/p95 for
coverage4 and 14.28/14.37 ms for exact. The 0.03 ms p95 difference is within
host scheduling noise; the one-frame count difference is retained as a
qualification note. This full-sequence run passes the 70 Hz playback gate on
this host, while the serial scene profiles remain useful for finding
worst-case stages.

The full-playback coverage4 stage distribution was setup 0.109/0.529 ms,
raster 3.642/6.206 ms, resolve 1.542/1.817 ms, and material worker sum
19.903/30.935 ms at p50/p95. The worker sum is concurrent diagnostic work,
not an additive wall-time stage. There were 435 distinct palette hashes over
the run. The profile CSVs were written under the ignored
`port/build/Release/aa-full-*` and `aa-benchmark-*` directories during
qualification and removed during repository cleanup. This document retains
the benchmark summaries; rerun `port/tools/validate/aa_benchmark.ps1` to
regenerate detailed profiles.

### Adaptive refinement

Adaptive mode retains the four geometric coverage tests, then selects
edge/sliver and high-variance pixels in deterministic priority order. Each
selected pixel is refined with a fixed 16x16 pattern. Selection uses a stable
row-major tie break and charges estimated primitive/pixel sample work before
allocation. The default `--aa-budget=262144` is included in storage
preflight; if the required scratch does not fit, the entire frame falls back
cleanly. The profile records edge candidates, high-variance candidates,
selected pixels, granted work, budget, and saturation for every frame.

| Scene | Edge candidates p50 | High-variance candidates p50 | Selected pixels p50 | Frames at budget limit |
| --- | ---: | ---: | ---: | ---: |
| P1 | 9,453 | 985 | 233 | 100% |
| P2 | 16,556 | 3,246 | 341 | 100% |
| P3 | 6,706 | 10,508 | 262 | 100% |
| P4 | 13,044 | 2,401 | 374 | 100% |
| P5 | 3,442 | 646 | 476 | 100% |
| P8 | 10,345 | 1,261 | 412 | 100% |

The 262,144-work limit held on every measured frame and saturated in all six
scenes. No frame fell back; peak renderer allocation was about 10.5 MB. The
larger 16x16 sampling grid produces stronger edge estimates but costs more CPU
work than SSAA2, so this remains an explicit offline quality setting.

The corrected deterministic geometry oracle reports aggregate boundary
coverage MAE of 0.026138 for adaptive, 0.072370 for coverage4, and 0.047397
for SSAA4. Mean thin-feature recall is 0.970616 for adaptive versus 0.905100
for coverage4 and 0.830902 for SSAA2. Adaptive also reduces sliver MAE to
0.024664 from coverage4's 0.069502. The synthetic adaptive p95 is 70.65 ms,
above SSAA2 at 56.44 ms.

| Scene | SSAA2 warm render+resolve p50/p95 (ms) | Adaptive p50/p95 (ms) across two repeats |
| --- | ---: | ---: |
| P1 | 21.23 / 27.62 | 31.51–32.14 / 38.06–38.08 |
| P2 | 63.15 / 79.27 | 74.89–77.67 / 87.24–94.93 |
| P3 | 9.98 / 14.71 | 30.11–31.15 / 38.59–38.92 |
| P4 | 55.94 / 72.45 | 59.31–63.52 / 68.37–103.37 |
| P5 | 23.31 / 53.72 | 32.58–32.72 / 63.85–65.74 |
| P8 | 42.53 / 57.57 | 52.59–52.93 / 60.90–63.62 |

The adaptive p95 gate fails on five scene workloads in both repeats and is
unstable on P4. Keep the mode as offline quality rendering despite its pass on
the 0.05 geometry target. The paired benchmark script verified exact timeline
overlap, repeat index/palette hashes, active AA mode, and zero renderer/AA
fallback for all six scenes.

### FXAA-style truecolor filter and TAA decision

`--post-aa=fxaa` applies one stateless, direction-aware edge pass to the
completed 320x200 RGBA8 sRGB image, after the palette or linear-light geometry
resolve. It uses local luma contrast thresholds, directional bilinear taps,
linear-light channel reconstruction, and a neighborhood range clamp. A
separate 320x200 RGBA scratch image is included in the 96 MiB frame-storage
budget. The filter has no access to the D3D presentation bars, so centered
pure-black bars remain outside its image domain.

The standalone oracle reduced diagonal-edge MAE from 26.1224 to 5.6463 over
294 edge pixels. It also verified exact preservation of a high-contrast
checkerboard, alpha and row-stride guards, immediate red-to-blue palette
changes, and deterministic output after a synthetic scene cut. A P1 D3D11
smoke test exercises the public CLI and truecolor handoff. Final paired
truecolor profiles (two repeats each) measured the isolated post-filter stage:

| Scene | Matched frames per repeat | FXAA p50 / p95 (ms) across repeats |
| --- | ---: | ---: |
| P1 | 330 | 2.87–3.00 / 3.91–4.13 |
| P2 | 474 | 7.33–7.61 / 8.58–9.26 |

P1 and P2 repeat streams retained matching indices and palette hashes. The
filter cost varies with edge density and consumes a substantial share of the
14.29 ms frame budget, especially in P2, so FXAA remains an explicit style
option rather than a default. Complete `presentation_wall_ns` includes this
stage when the presenter requests RGBA output; `post_filter_wall_ns` is
reported separately and overlaps that wall time. Filtering only the logical
image and having no temporal history prevents bar blur and temporal ghost
trails by construction; pixel-art and flash fixtures pass.

TAA was evaluated and deferred. A source audit found no per-pixel motion
vectors, stable surface identity, disocclusion rejection, or complete
history-reset contract for scene cuts, ModPos jumps, palette changes, water
swaps, and fast geometry motion. Enabling temporal accumulation without those
inputs would produce unbounded ghosting risk. The post-filter is deliberately
stateless; its palette-flash and scene-cut tests confirm that the current frame
fully replaces the previous one.

### Host and scalar-only qualification

All Release measurements above used Windows x64, Visual Studio 2026 / MSVC
14.51, and an AMD Ryzen 5 3600 (6 cores, 12 logical processors). The scalar
filter-backend run matched SSE2 and AVX2 checksums for nearest, bilinear,
trilinear, and anisotropic filters. On its 48x64 minified-index workload,
scalar bilinear p50 was 6.812 ms versus 7.541 ms SSE2 and 7.477 ms AVX2; the
automatic backend selected scalar. This is filter-kernel evidence, not a
scalar-only whole-renderer result. No lower-end modern CPU was available in
the workspace, so that hardware qualification remains open and the current
performance conclusions apply only to this host.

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
- [x] Separate raster, shading, resolve, post-filter, and presentation
  timings. Retain checksums and palette hashes in every benchmark record.

**Gate:** exact mode remains byte-identical (indices and palette), repeat
captures are deterministic, and current `scale` values keep their documented
meaning. Exact/enhanced captures cover all eight scenes, and P2/P5 transition
replays passed retained-baseline and repeat-stream checks. Scale/worker
benchmarks and presentation profiles record index/palette hashes. The profile
API reports setup, raster, sampled material-shading worker sum, resolve,
post-filter, and complete presentation wall time. The worker sum is concurrent
work and must not be added to wall stages. Four-sample counters are reported
through the AA statistics API and are implemented in P2.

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

**Gate:** topology, clipping, painter/depth order, phase repeatability, and
perspective interpolation checks pass. The target mean absolute boundary
coverage error of at most 0.05 passes for 16x16 adaptive refinement: its
aggregate is 0.026138 and its worst fixture is 0.033279. SSAA4 also passes at
0.047397; coverage4 is 0.072370 and remains above target. Adaptive thin-feature
recall is 0.970616 versus SSAA2's 0.830902. The sliver fixture now measures
0.024664 MAE and 0.958974 recall after correcting the oracle's full-intensity
normalization. The quality gate passes for the high-budget adaptive mode; its
performance gate is tracked in P4, so it is not promoted to a default.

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
mode without renderer fallback. The separate 0.05 quality gate remains open
for the quality oracle; P2 establishes a fixed coverage baseline at 0.072370
mean boundary MAE, above the 0.05 threshold.

### P3 — Benchmark and qualify the four-sample mode

- [x] Compare `none`, current scale 2, scale 4, and `coverage4` with the same
  Release build, worker counts, color space, output mode, and scene inputs.
- [x] Measure warm and cold p50/p95 for P1/P2/P3/P4/P5/P8 representative
  frames. Report raster, shading, resolve, presentation, sample counts,
  allocations, and fallback separately.
- [x] Run the full timeline with recording off for performance, then use
  deterministic capture runs for visual and palette comparison.
- [ ] Run full renderer qualification on a lower-end modern CPU. This
  workspace has no second physical CPU; the Ryzen 5 3600 result is not
  presented as low-end hardware.
- [x] Run the scalar-only filter-kernel comparison and record its checksums,
  timings, CPU, and compiler above. This is kernel evidence, not a scalar-only
  whole-renderer result.

**Gate:** at 320x200, `coverage4` should reduce p50 CPU render-plus-resolve
time by at least 20% versus current scale 2 on the same representative
geometry workloads, with no scene above a 5% p95 regression. The full
playback path should not add missed 70 Hz retraces on the qualified host
(14.29 ms per frame budget). If either gate fails, retain `coverage4` as an
opt-in and profile the responsible stage before changing the default.

### P4 — Add adaptive refinement

- [x] Profile edge and high-variance pixel frequency per scene.
- [x] Add deterministic refinement priorities and a bounded work budget.
- [x] Compare adaptive output to scale 2 and scale 4 references on thin
  geometry, texture edges, and subpixel motion.
- [x] Expose refinement work and budget saturation in logs/capture metadata.

**Gate:** adaptive mode improves boundary error or thin-feature recall over
`coverage4` while staying within its declared per-frame work budget. Adaptive
improves aggregate boundary error and thin-feature recall over coverage4 and
stays within the 262,144-work budget. Its synthetic p95 (70.65 ms) exceeds
SSAA2 (56.44 ms), and adaptive p95 exceeds SSAA2 on five of six scene
workloads in both repeats; P4 also varies substantially between repeats. The
refinement mode is implemented and remains an offline quality option; the
performance gate to treat it as an interactive default fails.

### P5 — Evaluate optional image filtering and temporal AA

- [x] Prototype a truecolor FXAA-style filter after enhanced output is
  available in truecolor working space. Check pixel art, texture edges,
  palette flashes, and pure-black presentation bars for unintended blur.
- [x] Audit TAA prerequisites and defer implementation because no scene
  supplies motion vectors, stable surface identity, disocclusion data, or
  complete history reset triggers.
- [x] Verify the spatial filter has no temporal history: checkerboard,
  palette-flash, scene-cut, alpha/stride, and P1 output checks pass. TAA motion
  stability and ghosting remain unmeasured because TAA is not enabled.

**Gate:** post filters remain explicit options unless the user-selected style
benefits. FXAA remains opt-in. TAA remains a future item behind the missing
scene-data contract; motion stability and trail reduction have not been
claimed or measured.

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
