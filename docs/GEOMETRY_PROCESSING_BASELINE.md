# Geometry Processing Baseline and P0-P7 Results

Recorded 2026-11-21 and extended 2026-11-22 for the geometry-processing
architecture work. P0 established the diagnostic reference for later items;
its opt-in profiling instrumentation does not itself claim a performance
improvement. P1 results compare prepared triangle setup against that
reference. P2 results compare frame-local P2/P5 outcodes against the committed
P1 control. P3 modularizes the enhanced geometry math and tile binning without
changing its C/NASM ABI; paired P2/P5 timing compares that refactor with the
committed P2 build. P4 records exact compatibility arithmetic improvements.
P5 records a benchmark-only native layout/SIMD trial. P6 records perspective
recovery and tile hierarchy experiments: approximate recovery and a universal
tile-size change were rejected, while exact coarse tile rejection was promoted
for the P2/P5 camera-space path after repeatable whole-render gains. P7 records
final integration verification and the unchanged scene-adapter boundaries.

## Machine and workload

- CPU: AMD Ryzen 5 3600 6-Core Processor.
- Build: x64 Release, Visual Studio 2026, vendored NASM; Windows SDK 10.0.26100.
- Logical framebuffer: 320x200 indexed color.
- Scenes: P1, P2, P3, P4, P5, and P8; P6/P7 are indexed 2D effects and do not
  enter the geometry path.
- Enhanced modes: `none` at scale 1, `ssaa2` at scale 2, `ssaa4` at scale 4.
- Geometry benchmark uses one raster worker to keep the workload repeatable.
  Frame profiling also records worker count so subsequent tests can compare
  serial and parallel execution explicitly.
- Warm-frame counts per repeat: P1 300, P2 444, P3 420, P4 420, P5 189, P8
  529. The first 30 enhanced frames are excluded from the warm distributions.

## Measurement contract

The versioned `VoodkaEnhancedGeometryProfileV1` record is collected through an
opt-in C/NASM boundary. NASM stage markers preserve live registers and flags;
when profiling is disabled, the marker exits without reading the clock. The
record includes scene transform, sort, projection and fused transform/project
time; clip/project, triangle setup and binning wall time; tile raster worker
time separated into sampled material shading and the remaining raster-worker
residual; resolve; presentation upload, draw and Present-call time; and
per-frame geometry counters.

`raster_non_sampling_worker_ns` is the sum of tile raster duration minus the
renderer’s sampled material-shading estimate. It includes coverage,
interpolation, tile traversal, and unsampled raster overhead; it is not a pure
coverage timer. Worker stage values are summed across tiles and are not wall
clock latency. `setup_wall_ns` includes primitive preparation and binning, so
it overlaps the separately reported clip/project, triangle-setup and binning
components. Do not add those values twice.

The geometry wall distribution below is computed per frame as:

```text
scene transform + scene sort + scene projection/fused transform-project
+ setup_wall + raster_wall + resolve_wall
```

Presentation and VBL pacing are excluded. These are instrumented numbers on
the named host, not uninstrumented promotion evidence and not a claim about a
386/DOS target.

## Results

The table reports the median of two repeat-level p50 values, the median of
two repeat-level p95 values, and the absolute difference between repeat p50
values. Times are milliseconds. Exact-enhanced fallback count was zero for all
measured enhanced frames.

| Scene | Mode | Geometry p50 | Geometry p95 | Repeat p50 spread | Median input triangles | Median tile references |
|---|---:|---:|---:|---:|---:|---:|
| P1 | none | 5.3408 | 7.1954 | 0.1172 | 522 | 1,469 |
| P1 | ssaa2 | 20.9591 | 25.8559 | 0.3407 | 522 | 3,042 |
| P1 | ssaa4 | 77.9462 | 97.0503 | 0.4394 | 522 | 8,136 |
| P2 | none | 15.4596 | 19.5756 | 0.3104 | 1,014 | 3,003 |
| P2 | ssaa2 | 57.8419 | 72.3970 | 2.0867 | 1,014 | 7,162 |
| P2 | ssaa4 | 224.8813 | 292.0924 | 0.1741 | 1,014 | 21,285 |
| P3 | none | 1.9760 | 2.7342 | 0.0918 | 309 | 1,034 |
| P3 | ssaa2 | 8.8155 | 11.7027 | 0.6793 | 309 | 2,182 |
| P3 | ssaa4 | 33.6626 | 44.7780 | 1.5008 | 309 | 5,627 |
| P4 | none | 11.9779 | 14.3197 | 0.2139 | 630 | 2,073 |
| P4 | ssaa2 | 48.0033 | 54.9862 | 0.0834 | 630 | 5,274 |
| P4 | ssaa4 | 191.2627 | 229.2793 | 0.4763 | 630 | 16,416 |
| P5 | none | 5.8764 | 13.5701 | 0.5029 | 314 | 539 |
| P5 | ssaa2 | 24.0067 | 52.7277 | 0.5335 | 314 | 1,699 |
| P5 | ssaa4 | 90.3127 | 196.8723 | 3.4632 | 314 | 6,070 |
| P8 | none | 9.7238 | 12.5370 | 0.3185 | 421 | 1,713 |
| P8 | ssaa2 | 39.8370 | 46.1934 | 1.3456 | 421 | 4,192 |
| P8 | ssaa4 | 154.8046 | 174.7311 | 6.1714 | 421 | 12,764 |

The 2x and 4x costs rise sharply with sample count. P2, P4 and P8 are the
largest measured scenes at 4x, while P3 is the least expensive. This gives
P1’s triangle-setup hoist a good coverage spread and makes P2/P5 a useful
target for transform and clipping reuse. These measurements identify work to
investigate; they do not predict the benefit of an optimization.

Scale-1 stage p50 values make the current cost distribution more concrete.
Each cell is the median of the two repeat-level medians. `T/S/P/TP` means
scene transform, sort, projection and fused transform/project. Raster residual
and sampling are summed worker time, so they are attribution aids rather than
serial wall-clock components.

| Scene | T / S / P / TP (ms) | Clip/project (ms) | Triangle setup (ms) | Binning (ms) | Raster wall (ms) | Raster residual / sampling worker sum (ms) | Resolve (ms) |
|---|---:|---:|---:|---:|---:|---:|---:|
| P1 | 0.0063 / 0.0262 / 0.0060 / 0.0000 | 0.0000 | 0.0585 | 0.0240 | 5.1817 | 1.0583 / 4.2062 | 0.0062 |
| P2 | 0.0297 / 0.0830 / 0.0144 / 0.0000 | 0.3765 | 0.1196 | 0.0394 | 14.7310 | 1.8943 / 13.6797 | 0.0060 |
| P3 | 0.0037 / 0.0149 / 0.0031 / 0.0000 | 0.0000 | 0.0301 | 0.0160 | 1.8915 | 0.5701 / 1.3591 | 0.0027 |
| P4 | 0.0013 / 0.0188 / 0.0000 / 0.0215 | 0.0000 | 0.0618 | 0.0229 | 11.8191 | 1.4976 / 11.0846 | 0.0058 |
| P5 | 0.0069 / 0.0237 / 0.0046 / 0.0000 | 0.0582 | 0.0061 | 0.0053 | 5.7745 | 0.7363 / 5.6550 | 0.0060 |
| P8 | 0.0016 / 0.0171 / 0.0000 / 0.0198 | 0.0000 | 0.0418 | 0.0217 | 9.5879 | 1.2857 / 8.8276 | 0.0053 |

The full stage distributions, frame counters and presentation timings are
reproduced by `geometry_profile_summary.py` from the generated
`geometry-stage-summary.csv` and `metrics.csv` files.

## Correctness and visual review

`aa_benchmark.ps1` ran two repeats per scene and mode from deterministic
timeline seeds, recorded palette/index hashes and geometry counters, and
checked that repeated runs matched on common VBL/frame keys. The script also
checked palette hashes against the exact renderer on overlapping timeline
frames. P2 and P5 use checked-in scene timeline fixtures, including their
palette/scene boundary checkpoints. Enhanced geometry is allowed to differ in
index output where its sampling contract requires it; this baseline does not
claim exact index parity for those modes.

`aa_scene_capture.ps1` recorded five representative images for each scene at
each of scales 1, 2, and 4 (90 PNG samples total). The reviewed samples cover
all six scenes at scale 1 and 4. Geometry, texture placement, ordering, scene
composition, and palette transitions remained plausible across the samples;
the P8 sample at scale 4 includes its expected bright palette transition.
Raw recordings, PNG captures, timelines, and full per-frame CSVs are generated
under ignored `port/build/Release/geometry-p0-*` directories and are not
committed.

The Release build and 45-test unit suite passed. Relevant coverage includes
`enhanced_renderer.unit`, `enhanced_renderer.geometry_quality`, renderer
contract layout, deterministic math-kernel checks, and indexed presentation
equality. The added profiling self-test verifies profile version/frame ID,
geometry counters and nonzero stage timings; existing serial/parallel
rendering parity remains green.

The first complete profile CSVs used `coverage_worker_ns` for the residual
field. Review showed that name overstated its precision, so the public field
and newly generated CSV header were renamed to
`raster_non_sampling_worker_ns`; the timer and recorded values are unchanged.
The summarizer accepts either spelling so the original complete baseline can
be reproduced without rewriting evidence.

## Reproduction

```powershell
rtk powershell -NoProfile -ExecutionPolicy Bypass -File .\port\build.ps1 -Config Release -Test
rtk powershell -NoProfile -ExecutionPolicy Bypass -File .\port\tools\validate\aa_benchmark.ps1 -ScenarioNames p1,p2,p3,p4,p5,p8 -ModeNames exact,none,ssaa2,ssaa4 -Repetitions 2 -OutputDirectory .\port\build\Release\geometry-p0-baseline
rtk python .\port\tools\validate\geometry_profile_summary.py .\port\build\Release\geometry-p0-baseline
```

Capture visual samples for all three scales with `aa_scene_capture.ps1`, using
`-Parts @(1,2,3,4,5,8)`, `-Renderers @('enhanced')`, and `-EnhancedAA none`,
`ssaa2`, or `ssaa4` in separate output directories.

## P1: prepared triangle setup

### Implementation

For enhanced raster scales above 1×, P1 computes winding-normalized area,
inverse area, edge X/Y increments, top-left ownership, perspective attribute
gradients, and texture-dimension reciprocals once after clipping and before
tile binning. `PreparedPrimitive` stores only a bounded sidecar index; the
larger `TriangleRasterSetup` records live in a separate vector whose capacity
is included in the renderer's frame-storage budget. A failed reserve aborts
enhanced preparation so the frame follows the existing exact fallback path.

At 1×, the renderer retains the compact primitive and local tile setup. A
seven-pair sidecar trial at 1× did not show a repeatable improvement and added
resident setup memory, so the cache is not allocated for that mode. Scaled
passes use the active frame's AA mode to store only the needed gradient
evaluation order. The resolved texture row stride, wrap, filter, fast-repeat
flag, and material operation continue to come from the existing prepared
sampler/material state; P1 adds no duplicate material table.

The normal raster path evaluates edge and attribute planes at the first tile
sample, advances them across the row, and advances edge values between rows
with exact 64-bit integer additions. Attribute planes remain double precision;
coverage retains 1/256-pixel coordinates and the existing top-left rule.
Projection checks the subpixel value before narrowing to int32. Before area
math, prepared vertices are restricted to ±(2^30−1) subpixels. Within that
bound, the maximum two-product determinant magnitude stays below signed 64-bit
range, including subtraction across opposite-signed products. Out-of-range
geometry fails preparation before any enhanced pixels are committed.

### Correctness and stability

`testPreparedTriangleSetupTileParity()` covers shared-edge quads, degenerate
and tile-crossing triangles, tile sizes 8/16/32, workers 1/4, scales 1/2/4,
coverage4, and adaptive AA. Indexed output and guarded surfaces match the
16-pixel, one-worker reference. The new edge-bound test verifies the largest
accepted coordinate determinant and rejection of the first unsafe coordinate.
The final Release build and unit suite passed 45/45 tests.

The full two-repeat P0/P1 replay before adding the non-rendering safety guard
aligned 19,896 frames over P1/P2/P3/P4/P5/P8 in exact, `none`, `ssaa2`, and
`ssaa4`: no missing keys, indexed-hash differences, palette-hash differences,
or enhanced fallbacks. The final guarded binary was then compared on all six
scenes in exact and `none`: 9,948 common frames, again with zero missing keys
or hash differences. The safety guard only affects coordinates outside the
representable edge-math range; in-range projection and raster math are
unchanged.

### Paired raster timing

The uninstrumented `enhanced_renderer_bench --tile-sweep` workload uses 153
synthetic triangles, one worker, tile sizes 8/16/32, and identical sample
work. Seven P0/P1 pairs alternate execution order. Each pair checks checksums,
primitive count, covered/shaded sample counts, and indexed texture reads before
accepting timing. The following table is from the final guarded candidate on
an AMD Ryzen 5 3600, Windows x64 Release build; values are milliseconds per
warmed frame, and intervals are 95% intervals over seven paired percentage
changes.

| Scale | Tile | P0 p50 ms | P1 p50 ms | Median raster improvement | Paired 95% CI |
|---:|---:|---:|---:|---:|---:|
| 2 | 8 | 52.6638 | 50.6997 | 6.22% | [-8.01%, 12.84%] |
| 2 | 16 | 53.5856 | 48.6720 | 7.08% | [2.81%, 11.67%] |
| 2 | 32 | 52.0981 | 49.2388 | 2.45% | [-1.59%, 9.87%] |
| 4 | 8 | 214.8940 | 211.4502 | 5.76% | [0.29%, 9.44%] |
| 4 | 16 | 212.8664 | 194.6206 | 8.44% | [-1.11%, 12.24%] |
| 4 | 32 | 214.5380 | 197.2047 | 7.00% | [1.53%, 9.25%] |

The clearest result is at 2×/16-pixel tiles. Scale 4 is directionally faster,
with positive intervals for tile sizes 8 and 32 and an inconclusive interval
for 16. A separate seven-pair profiled P4/P5 `ssaa2` replay had near-zero
median changes: P4 raster +0.44% and render/resolve +0.29%; P5 raster +0.16%
and render/resolve −0.07%. Their 95% intervals were wide (approximately
−12% to +17%), so the scene replay does not establish a whole-render gain or
exclude every small regression. These are Windows x64 results and do not
predict DOS/386 performance.

This is an optimization within user-selected scaled enhanced modes; it does
not alter automatic renderer dispatch or the exact renderer. The raster-stage
win is below the architecture's 10% stage / 5% whole-geometry threshold for
automatic promotion. Treat whole-scene gains as unproven and remeasure on each
target CPU before changing dispatch policy. A 1× sidecar trial was neutral and
inconclusive, so the 1× path remains uncached.

### Reproduction

Build and run the full unit suite:

```powershell
rtk powershell -NoProfile -File .\port\build.ps1 -Config Release -Test
```

Compare captured scene hashes from the P0 deterministic seeds:

```powershell
rtk powershell -NoProfile -ExecutionPolicy Bypass -File .\port\tools\validate\aa_benchmark.ps1 `
  -Executable .\port\build\Release\bin\Release\VOODKA_REFERENCE.exe `
  -SeedDirectory .\port\build\Release\geometry-p0-baseline `
  -ScenarioNames p1,p2,p3,p4,p5,p8 -ModeNames exact,none,ssaa2,ssaa4 `
  -Repetitions 2 -OutputDirectory .\port\build\Release\geometry-p1-final-candidate
rtk python .\port\tools\validate\geometry_frame_compare.py `
  .\port\build\Release\geometry-p0-baseline `
  .\port\build\Release\geometry-p1-final-candidate
```

The P0 control renderer is commit `5be59c0`; its benchmark harness was updated
to accept the same scale and worker filters as the current benchmark. Reproduce
the uninstrumented raster pairs with:

```powershell
rtk powershell -NoProfile -ExecutionPolicy Bypass -File .\port\tools\validate\geometry_tile_pairs.ps1 `
  -ControlBenchmark .\port\build\geometry-p0-source\port\build\Release\bin\Release\enhanced_renderer_bench.exe `
  -CandidateBenchmark .\port\build\Release\bin\Release\enhanced_renderer_bench.exe `
  -OutputDirectory .\port\build\Release\geometry-p1-final-tile-pairs `
  -Scales 2,4 -Pairs 7
```

The paired P4/P5 profile campaign is reproduced with `geometry_scene_pairs.ps1`
using the same P0 control executable, candidate executable, and seed directory.
Raw timings, profiles, and captures stay in ignored `port/build/Release/`.

## P2 - P2/P5 frame-local visibility and outcode reuse

Implemented 2026-11-22 in the native x64 enhanced renderer. The legacy scene
adapter already computes the camera matrix once per frame and transforms every
indexed mesh vertex once per instance in `vk_prepare_object`; P2 therefore does
not add another matrix cache or repeat vertex transforms. The new work classifies
each transformed camera-space vertex once for the six canonical clip planes.
The per-instance common mask is the AND of every vertex outcode, so an instance
outside any shared plane can be rejected conservatively. Triangle common and
union masks reject outside faces, bypass clipping for inside faces, and run only
the plane passes needed for mixed faces.

`VoodkaEnhancedTriangleInputV2` carries six-bit masks through a versioned
assembly/C++ boundary. A bounded 1,024-byte worker scratch buffer is reused for
each instance and copied into immutable commands before raster preparation;
there is no persistent cache key to become stale when P5 deforms its torus.
Failed capacity checks use the existing six-plane path. Exact triangle commands
remain available for full-frame fallback. `object_rasterizer.asm` and
`vr_world_render_loop.asm` now
declare their `render_state.inc` build dependency in both production and
selftest targets; this prevents an incremental build from mixing old and new
P2 draw-state offsets.

### Correctness and scene parity

The active-outcode Release build passed the focused six-test set:
`enhanced_renderer.unit`, `enhanced_renderer.parallel`,
`enhanced_renderer.geometry_quality`, `render.enhanced_p2_scene`,
`render.enhanced_p5_scene`, and `render.enhanced_p5_exit`. The full frame matrix
compared P1 control to P2 candidate at exact, 1x, 2x, and 4x for both scenes.
All 5,539 common frame keys had identical index and palette hashes. P2 4x had
29 fewer captured frames than the control across two repeats due to real-time
frame cadence; all shared frames remained identical. The seven alternating
P2/P5 2x scene pairs independently checked equal frame keys and hashes before
accepting their timings.

### Visibility work and paired timings

Median warm P2 frames classify 998 vertices across 164 object instances, with
89 instances sharing an outside plane mask, 178 face submissions rejected by
those instance masks, 5 additional trivially rejected faces, and 772 fully
inside faces. The outcode pass costs 23.8 microseconds per frame. Median warm
P5 frames classify 244 vertices across 30 instances, reject 30 faces by common
instance masks, reject 2 more faces trivially, and use the all-inside fast path
for 14 faces; the outcode pass costs 6.6 microseconds.

Seven alternating control/candidate pairs at 2x used the same P2/P5 seeded
timelines, one raster worker, and two repeats per block. Stage deltas are paired
percentage changes; intervals are 95% confidence intervals over the mean
change. Whole-render intervals include zero and do not establish a speedup.

| Scene | Clip/projection median change | Clip/projection 95% CI | Setup median change | Render/resolve median change | Render/resolve 95% CI |
|---|---:|---:|---:|---:|---:|
| P2 | -46.44% | [-50.01%, -44.09%] | -26.41% | +1.32% | [-8.86%, +4.89%] |
| P5 | -54.77% | [-58.45%, -47.99%] | -34.80% | +2.18% | [-9.79%, +18.51%] |

The clip/projection reduction is repeatable, while whole-scene results are
within measurement spread and slightly positive at the median. Keep this as a
clip-stage optimization; do not claim an overall scene speedup or use these
results to change renderer dispatch. The host showed substantial thermal and
run-order drift, particularly in P5, so the broad whole-scene intervals are a
material limit on the conclusion.

The full P2/P5 capture matrix and paired profiles are reproducible with:

```powershell
rtk powershell -NoProfile -ExecutionPolicy Bypass -File .\port\tools\validate\aa_benchmark.ps1 `
  -Executable .\port\build\Release\bin\Release\VOODKA_REFERENCE.exe `
  -SeedDirectory .\port\build\Release\geometry-p1-final-candidate `
  -ScenarioNames p2,p5 -ModeNames exact,none,ssaa2,ssaa4 `
  -Repetitions 2 -OutputDirectory .\port\build\Release\geometry-p2-final-candidate
rtk python .\port\tools\validate\geometry_frame_compare.py `
  .\port\build\Release\geometry-p1-final-candidate `
  .\port\build\Release\geometry-p2-final-candidate --scenes p2,p5 `
  --modes exact,none,ssaa2,ssaa4
```

The seven-pair data is produced by `geometry_scene_pairs.ps1` with control
commit `f4b8213`, candidate executable, P2/P5 scenarios, `ssaa2`, and
`-Pairs 7`. Raw profiles and capture artifacts remain in ignored
`port/build/Release/`.

## P3 - Geometry math modules and numeric contracts

At the original P3 extraction, `enhanced_geometry_math.h/.cpp` owned camera
clip distances, outcodes, polygon clipping, checked projection quantization,
edge arithmetic, and one-time triangle-plane setup. E05f has since moved the
generic code to Engine.Render.Geometry in
`port/engine/core/render/geometry_pipeline.h/.cpp`; VOODKA's Euler transform
and projection factories now live in Demo.Reference at
`port/demo/voodka/reference/scene_geometry_policy.h/.cpp`. The Engine contract
requires explicit projection values and caller-supplied side-plane equations.
`enhanced_tile_binner.h` owns reusable bounded
tile counts, exclusive offsets, and stable submission-order scatter. The
renderer remains the frame owner for allocation preflight and palette/mip/AA
state. Command validation/resource adaptation, raster, sampling, and resolve
are explicit phases in the orchestrator; palette-coupled sampling and resolve
remain in that shared owner to avoid adding copies or a second state API. No
public C/NASM record or exact renderer path changed. The exact product continues
to use the NASM-only `voodka_engine_render` target and does not link the C++
geometry target.

Scene-adjacent adapter comments and the supported ranges, formulas, and failure
policy are recorded in
[`GEOMETRY_NUMERIC_CONTRACTS.md`](GEOMETRY_NUMERIC_CONTRACTS.md). Direct unit
coverage checks all six inclusive frustum boundaries, near-plane interpolation
across every UV lane, projection rounding and rejection, safe edge extrema,
tile offset/order and reference-budget failures, plus a valid command followed
by an overflowing projected command. That failure fixture confirms both
commands replay through P1's exact callback and no partially rendered enhanced
surface is exposed.

Release build completed. The updated `enhanced_renderer.unit`,
`enhanced_renderer.parallel`, and `enhanced_renderer.geometry_quality` tests
passed. The P1/P2/P3/P4/P5/P8 scene smokes and P5 exit smoke passed in the
focused integration run. Seven alternating P2/P5 pairs at scale 2 compared the
refactor against control commit `be028ad`; the harness accepted every block
only after equal frame keys, index hashes, palette hashes, and renderer frame
counts:

| Scene | Raster median change | Raster 95% CI | Render/resolve median change | Render/resolve 95% CI |
|---|---:|---:|---:|---:|
| P2 | +3.71% | [-0.96%, +8.68%] | +3.80% | [-0.82%, +8.68%] |
| P5 | +0.85% | [-3.67%, +5.17%] | +0.77% | [-3.74%, +4.86%] |

Both whole-render intervals include zero. P2's wider interval does not rule out
a moderate slowdown; the host showed substantial run-order/thermal drift. The
refactor therefore claims no speedup and does not change renderer dispatch. It
is retained for the clearer checked math/binner boundaries and verified output
parity. The captures and paired timing rows are in ignored
`port/build/Release/geometry-p3-refactor-ab/`.

Reproduce the P2/P5 timing comparison with the P2 control executable at
`be028ad`, the current Release candidate, the existing seeded workload, and:

```powershell
rtk powershell -NoProfile -ExecutionPolicy Bypass -File .\port\tools\validate\geometry_scene_pairs.ps1 `
  -ControlExecutable .\port\build\geometry-p2-control-worktree\port\build\Release\bin\Release\VOODKA_REFERENCE.exe `
  -CandidateExecutable .\port\build\Release\bin\Release\VOODKA_REFERENCE.exe `
  -SeedDirectory .\port\build\Release\geometry-p1-final-candidate `
  -ScenarioNames p2,p5 -ModeName ssaa2 -Pairs 7 `
  -OutputDirectory .\port\build\Release\geometry-p3-refactor-ab
```

## P4 - Exact compatibility math and stage accounting

P4's fixed-point transform, sort, scanline interpolation, and byte-indexed
texture semantics remain the compatibility contract. The native x64 port
already marks `rotate` (transform plus projection), normal transform, and
`bit_sort` separately. Projection shares the `rotate` loop, so its two signed
`IDIV`s are measured with the production arithmetic macro in a standalone
probe rather than adding a per-vertex profiling callback. The `show` face
submission loop has its own opt-in stage timer. The scanline probe compares a
fully clipped/off-screen triangle with an equivalent large visible fill to
estimate the incremental per-covered-pixel cost; it reports the setup/row-walk
base and the pixel-loop delta separately.

`port/demo/voodka/scenes/p4/processor_showcase_scene.asm` now maps the unsigned face byte offset to the same
`con3` record once. The previous loop divided the same u16 offset by six twice,
reloaded it, and repeated the record-address calculation. The new
`VK_P4_FACE_INDEX_FROM_OFFSET_V1` uses `imul 0xAAAB` and `shr 18`; its result is
exact for all 65,536 unsigned 16-bit inputs. A retained offset and one computed
record index feed the existing material reads. `VK_P4_PROJECT_XY_V1` factors
the exact camera-space integer projection used by the original port loop. It
retains both signed divisions and 16-bit destination wrap; it is not an
approximate reciprocal path. Both macros are NASM-only and live under
`port/demo/voodka/scenes/`; no original DOS TASM source, protected mirror, or release
file changed.

### P4 measured results

The Release probes and exact P4 captures ran on the Windows host CPU recorded
for this session (AMD Ryzen 5 3600, 6 cores / 12 threads). The profiling rows
exclude presentation from the named `show` stage but include its face/material
submission work. Seven alternating exact control/candidate pairs, two replay
repeats per pair, matched every captured index and palette hash (6,314 exact
frame keys). After ignoring the first 30 presents of each repeat, the P4 face
submission median changed from 202,400 ns to 192,550 ns, a paired median
improvement of 4.51%; the paired 95% confidence interval is [-6.17%, -3.12%].
Every pair improved (2.30% to 7.59%). This is a named stage result, not a
whole-frame or DOS/386 speedup claim.

| Probe | Result | Meaning |
|---|---:|---|
| u16 face offset oracle | 65,536 / 65,536 exact | Multiply/shift quotient equals unsigned `/6` throughout the input domain. |
| Face lookup microbenchmark | 10.29 ns/face old; 1.68 ns/face new; 6.11x | Controlled record lookup kernel, not full scene timing. |
| Production P4 face submission | 202,400 ns -> 192,550 ns; -4.51% paired median | Seven exact replay pairs; 95% CI [-6.17%, -3.12%]. |
| Integer projection kernel | 9.60 ns/vertex pair | 567 camera-space vertices; shared production macro; all emitted XY words compared to an independent 64-bit signed-division oracle. |
| Scanline probe | 535.2 ns setup/row walk; 32,807.2 ns for 31,940 pixels; 1.010 ns/pixel delta | The delta is estimated by subtracting matched setup/row-walk cost; it includes texture indexing and byte access. |

The arithmetic probe's CTest is `processorek_nevosolek.math`; the raster parity
and boundary suite is `processorek_nevosolek.raster`. The Release unit suite
passed 46/46. `render.assembly_p4_scene`,
`render.assembly_p4_fullframe`, and `render.enhanced_p4_scene` passed. The
full-frame check compared six complete indexed frame and palette checkpoints
under the captured ModPos trace (2,589 production presents). The source-boundary
audit confirms changes are confined to the native x64 `port/` path plus
documentation; this environment has neither the external TASM/EOS DOS build
setup nor a physical 386. No DOS emulator or physical-hardware timing is
inferred from host results.

Recheck the archived face-stage comparison and rerun the arithmetic/raster
probes with the commands below. The paired campaign and validator are stored under
`port/build/Release/geometry-p4-face-quotient/exact-pairs/`:

```powershell
rtk python .\port\tools\validate\p4_profile_compare.py `
  .\port\build\Release\geometry-p4-face-quotient\exact-pairs
rtk .\port\build\Release\bin\Release\processorek_nevosolek_math_probe.exe --bench
rtk .\port\build\Release\bin\Release\processorek_nevosolek_raster_probe.exe --bench-stages 512
rtk ctest --test-dir .\port\build\Release -C Release -R "assembly_p4_scene|assembly_p4_fullframe|enhanced_p4_scene" --output-on-failure
```

## P5 - Native geometry layout and pixel-kernel trial

`geometry_simd_probe` is a validation-only executable. It compares packed
structure-of-arrays (SoA) and eight-lane array-of-structures-of-arrays (AoSoA)
layouts against the production scalar vertex transform. SSE2 is tested as the
x64 baseline; the AVX2 translation unit is isolated and called only after the
existing CPUID, OSXSAVE, and XCR0 YMM-state checks succeed. AVX2 transform tails
fall back to scalar. Normal lanes were not fused: the original normal matrix
uses a separate object-space contract and is not consumed by the camera-space
transform/outcode/face-read pipeline measured here.

The geometry workloads use the shipped common-wall, P5 torus, and P2 torus
cardinalities (4 vertices/2 faces, 128/256, and 346/688). Input coordinates
and face index patterns are seeded synthetic values, not decoded production
mesh records. The timer includes AoS-to-SoA/AoSoA packing, transform, exact
six-plane outcodes, and downstream face-indexed reads/checksum in the chosen
layout. The scalar baseline includes its AoS copy, `vk_transform_scalar`, the
same outcodes, and reads. An additional 347-vertex case verifies a non-vector
tail. Verification compares transformed coordinates and outcodes element by
element as well as the face consumer hash.

One seven-pair Release run on the AMD Ryzen 5 3600 measured the following best
AVX2 pipeline layout per cardinality. Negative pipeline changes are faster;
the interval is the paired 95% confidence interval.

| Vertices / faces | Candidate | Median change | 95% CI | Interpretation |
|---:|---|---:|---:|---|
| 4 / 2 | SoA AVX2 | +21.12% | [+19.19%, +27.11%] | Packing and dispatch dominate this small mesh. |
| 128 / 256 | AoSoA AVX2 | -1.86% | [-3.68%, +0.43%] | Interval includes zero; no established gain. |
| 346 / 688 | AoSoA AVX2 | -2.32% | [-3.41%, -1.10%] | Small synthetic pipeline gain; SoA measured -2.28% [-3.67%, -0.71%]. |

Separate geometry-derived coverage rows test 1,024 seeded triangle spans at
each width with exact top-left comparisons, 64-bit edge boundaries around
2^40, and row tails. Positive values in this table are the scalar/SIMD kernel
speedup. SSE2 was slower at every width (-23.89%, -33.97%, and -33.30% for
8/16/32 samples). AVX2 measured:

| Span width | AVX2 coverage speedup | 95% CI | Interpretation |
|---:|---:|---:|---|
| 8 | +1.07% | [-16.39%, +8.95%] | Within run variance. |
| 16 | +18.39% | [+16.92%, +20.76%] | Isolated kernel gain. |
| 32 | +30.03% | [+23.36%, +38.67%] | Isolated kernel gain; wider than the common tile width. |

The coverage kernel advances edge values in two- or four-sample vectors, and
the parity test checks its masks against the scalar top-left rule. This does
not include attribute-plane evaluation, texture reads, shading, or a complete
tile worker. The production renderer's two-pixel perspective-plane/recovery
kernel is a separate tested SSE2/AVX2 implementation; its measurements and
parity evidence are in [ENHANCED_RENDERER.md](ENHANCED_RENDERER.md#paired-perspective-batch).
That path remains opt-in because repeated whole-frame synthetic rankings were
inconsistent.

No candidate was connected to production tile dispatch, so there is no
whole-scene SIMD comparison, no measured production frame gain, and no reason
to alter CPU feature selection. The trial therefore satisfies the architectural
experiment and correctness gates but does not satisfy production promotion.
Keeping benchmark-only code makes the result reproducible without exposing a
new output path or regression risk to users. A future promotion requires a
scene adapter and repeated full-frame equality/timing on representative P2/P5
captures. P5 does not claim a DOS/386 result; its AVX2 candidate is native x64
only.

Run the exactness test and paired local kernels with:

```powershell
rtk ctest --test-dir .\port\build\Release -C Release -R "^geometry.simd_candidates$" --output-on-failure
rtk .\port\build\Release\bin\Release\geometry_simd_probe.exe --bench
```

## P6 - Perspective recovery and tile hierarchy candidates

P6 adds a conservative sample-rectangle classifier to the extracted geometry
math module. It uses the same quantized 1/256-pixel vertices, edge equations,
and top-left inclusion rule as raster coverage. For a tile rectangle it
returns `Outside`, `Intersecting`, `Inside`, or `Invalid`. Coarse rejection
skips per-sample edge tests only when all rectangle samples are proven outside.
It is enabled by default for the P2/P5 camera-space world path after seven-pair
timings showed a repeatable gain; projected scene adapters remain unchanged.
The reference executable and test harness can explicitly force it on or off.
Tile work counters and edge-classification counters are separately opt-in so
diagnostic instrumentation does not inflate normal profile timings. Stable
primitive order and tile ownership are unchanged.

The renderer benchmark can select tile sizes 8, 16, or 32 and compare the
coarse rejection candidate. Correctness coverage includes 512 randomized
rectangle classifications against per-sample edge evaluation, exact frame
hash parity for P2/P5, and raster parity at scales 1/2/4, coverage4/adaptive,
and one/four workers. The perspective probe compares two full double divides,
a shared double reciprocal, float reciprocal plus one double Newton step,
and 2/4/8-pixel blocks. Approximate paths are guarded against the double
reference at the enhanced UV error boundary; nearest-sampled recovery also
checks the exact floor index.

### P6 candidate results

All timings below are native Windows x64 Release on the AMD Ryzen 5 3600. The
indexed logical framebuffer is 320x200. Scene pairs used P2 and P5 samples
from seeded replay timelines with matching frame keys, index hashes, palette
hashes, and renderer frame counts. Seven alternating pairs were run with two
repeats each. The reported confidence intervals are paired 95% intervals;
negative timing change means the candidate was faster.

| Candidate | P2 raster change (95% CI) | P5 raster change (95% CI) | Result |
|---|---:|---:|---|
| 8-pixel tiles vs 16 | +1.26% [-1.62%, +3.73%] | +3.80% [-1.18%, +6.64%] | No repeatable gain; median regresses slightly. |
| 32-pixel tiles vs 16 | -1.43% [-4.45%, +3.64%] | -1.87% [-5.31%, +0.77%] | Median improves; intervals include zero. |
| Coarse rejection on vs off, 16-pixel tiles | -3.52% [-5.19%, -1.70%] | -5.76% [-8.67%, -4.39%] | Repeatable raster improvement; enabled on P2/P5. |

The matching render/resolve changes are +1.12% [-1.68%, +3.66%] on P2 and
+3.31% [-1.59%, +6.62%] on P5 for 8-pixel tiles; -1.38% [-4.29%, +3.51%]
and -1.78% [-5.29%, +0.94%] for 32-pixel tiles. All tile-size intervals
include zero, so the existing policy remains. Coarse rejection's render/resolve
change is -3.31% [-5.17%, -1.64%] on P2 and -5.66% [-8.66%, -4.07%] on P5.
Both its raster and render intervals exclude zero, meeting the adoption gate
for this camera-space workload. The default path now uses it on P2/P5; its
explicit off switch remains available for parity and benchmark controls.

A synthetic single-worker tile sweep, five pairs per point, produced these
raster p50 times in milliseconds:

| Scale | 8-pixel tiles | 16-pixel tiles | 32-pixel tiles |
|---:|---:|---:|---:|
| 1x | 12.7258 | 12.0533 | 11.9417 |
| 2x | 50.3825 | 48.6239 | 49.3975 |
| 4x | 198.4459 | 187.4232 | 185.6483 |

This workload weakly favors 32 pixels at 1x/4x and 16 pixels at 2x. The
spread is small enough that no universal tile size change is justified.

With the optional edge profiler at 16-pixel tiles, the sampled P2 workload
averaged 1,000 tiles/frame: 778.8 occupied, 221.2 empty, 7,115.5 triangle
references, and a maximum of 134.7 references in one tile. The triangle-edge
classifier reported 2,109.5 outside (29.6%), 4,265.3 intersecting (59.9%),
and 740.6 inside (10.4%) references. P5 averaged 674.95 occupied and 325.05
empty tiles, 4,267.65 references, and at most 23.25 references/tile; its
edge classifications were 1,680 outside (39.4%), 2,420.75 intersecting
(56.7%), and 166.9 inside (3.9%). Separate rejection-enabled diagnostic
passes observed 2,109.5 / 1,680 coarse-rejected references per P2/P5 frame,
respectively. These counters show potential skipped coverage tests, not
equivalent saved covered samples. Profiling mode is diagnostic and its timing
is excluded from acceptance.

The reciprocal probe found shared double reciprocal within measurement noise
of two divides (-0.54% median speed change, 95% CI [-28.40%, +23.57%]); float
reciprocal plus Newton was 36.30% slower on the tested workload (CI
[-53.29%, +4.66%]). Adding the nearest-sample guard made it 2,473.16% slower.
For 2/4/8-pixel blocks, guarded bilinear variants were 88.77%, 180.49%, and
169.13% slower than the divide baseline; nearest variants were 719.92%,
844.25%, and 640.23% slower. Confidence intervals for the reported timings
overlap substantially, but none suggests a practical win.

The maximum observed float-reciprocal UV error was 2.1584e-5, below the
1/4096 enhanced tolerance. Raw approximate nearest sampling nevertheless
changed 686 of 4,096 adversarial boundary indices. The conservative nearest
guard produced zero index changes in those probes. In block tests, guarded
nearest recovery also produced zero changes while raw block evaluation
changed 1 / 118 / 3,011 samples for widths 2 / 4 / 8, respectively. The
guard's correction cost removes the approximate reciprocal benefit. Exact
projected-adapter output is therefore preserved; no approximate recovery is
enabled in the production path.

The focused Release build succeeded. `enhanced_renderer.unit`,
`enhanced_renderer.parallel`, and `geometry.perspective_candidates` passed
(3/3). All sampled P2/P5 paired captures had matching frame counts and index /
palette hashes across 8/16/32 tiles and rejection on/off. The benchmark also
verified telemetry CSV header/row alignment. This validates the candidate's
correctness, not a general visual certification of every frame or target.

Reproduce the arithmetic candidates, focused tests, tile sweep, and scene
pair controls with:

```powershell
rtk .\port\build\Release\bin\Release\geometry_perspective_probe.exe --bench
rtk ctest --test-dir .\port\build\Release -C Release -R "enhanced_renderer.unit|enhanced_renderer.parallel|geometry.perspective_candidates" --output-on-failure
rtk .\port\build\Release\bin\Release\enhanced_renderer_bench.exe --tile-sweep --tile-scale 1 --tile-workers 1
rtk .\port\build\Release\bin\Release\enhanced_renderer_bench.exe --tile-sweep --tile-scale 2 --tile-workers 1
rtk .\port\build\Release\bin\Release\enhanced_renderer_bench.exe --tile-sweep --tile-scale 4 --tile-workers 1
```

The seven-pair scene experiments use `geometry_scene_pairs.ps1` with the P2/P5
sample fixture. Tile-size runs select `-ControlTileSize 16` and a candidate
size of 8 or 32 with coarse rejection disabled for both sides, isolating tile
size. The rejection run compares `-ControlNoCoarseTileReject` against the
P2/P5 scene-default policy. All three timing campaigns were repeated after
moving occupancy accounting behind the explicit tile-profile control. The
fixture captures representative replay windows, not a full-length visual
inspection. Candidate details and generated captures are kept in ignored
`port/build/Release/` outputs.

## P7 - Final integration verification

No scene adapter migration was justified by the geometry evidence. P2/P5 keep
their camera-space input and clipping/projection path; P1/P3/P4/P8 keep their
projected scene-owned transforms and raster contracts; P6/P7 remain indexed 2D
effects. The exact coarse rejection classifier is enabled by default only
while the P2/P5 world-scene frame contract is active. Forcing it off in the
reference executable reproduced the same sampled frame keys and index /
palette hashes (124 P2 and 56 P5 frame keys over two repeats). Explicit tile
profiling confirmed the new default rejects an average 2,109.5 P2 and 1,680
P5 tile references per sampled frame; forced-off reports zero.

On 2026-11-22, P1/P3/P4/P8 gained a default camera-space input contract with
common clipping/projection and a selectable projected compatibility path. That
follow-up was requested for precision and perspective-correct attributes; it
is separate from the tile-rejection benchmark above. The measurements here do
not qualify its full-scene performance.

The final Release build and complete local matrix ran as:

```powershell
rtk powershell -NoProfile -ExecutionPolicy Bypass -File .\port\build.ps1 `
  -Config Release -Test -TestSuite All
```

CTest registered 117 cases: 116 passed and one was skipped. The skipped
`pal.repro` provenance check reports missing archival
`reference/source/demoscene-absence-voodka-master/CODE/P3/P3.OBJ`,
`P4/P4.OBJ`, and `P8/P8.OBJ`; the asset-byte extraction check requires those
original object files. It is not a renderer failure. All renderer-relevant
checks passed, including enhanced geometry unit/parallel/quality tests,
perspective and SIMD candidate probes, P1/P2/P3/P4/P5/P6/P7/P8 enhanced scene
smokes, P5 exit, exact opt-out, exact P4 full-frame parity, and the memory /
fallback contract suite. The run also exercised D3D11 and WASAPI integrations.

This establishes compatibility on the measured Windows x64 host and the
captured replay windows. It does not claim a full-length visual review or
performance result on DOSBox, a physical 386, or other CPUs. Scene-specific
performance claims remain limited to P2/P5 at 320x200 logical resolution on
the AMD Ryzen 5 3600.
