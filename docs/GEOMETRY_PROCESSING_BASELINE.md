# Geometry Processing P0 Baseline

Recorded 2026-11-21 for the geometry-processing architecture work. This
baseline is a diagnostic reference for later items; it does not claim a
performance improvement from profiling instrumentation.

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
