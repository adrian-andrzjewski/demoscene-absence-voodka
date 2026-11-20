# Optional Enhanced CPU Renderer

The reference executable includes an opt-in tiled renderer for the P2/P5 world
engine. It remains separate from the exact assembly renderer; the shipped
`VOODKA.exe` always uses the exact path. The enhanced path collects world
triangles, clips them in camera space, rasterizes with fixed-point edge
coverage and perspective-correct UVs, then resolves the result to the original
320x200 indexed framebuffer.

Run it from a Release build of `VOODKA_REFERENCE.exe`:

```powershell
.\port\build\Release\VOODKA_REFERENCE.exe --renderer=enhanced
```

Options:

| Option | Values | Default | Effect |
|---|---|---|---|
| `--renderer` | `exact`, `enhanced` | `exact` | Select the renderer in the reference executable. |
| `--enhanced-scale` | `1` to `4` | `2` | Internal supersampling scale before palette-aware resolve. |
| `--enhanced-depth` | `on`, `off` | `on` | Enable inverse-depth testing; `off` preserves painter order. |
| `--enhanced-filter` | `nearest`, `bilinear` | `bilinear` | Select indexed nearest sampling or palette-space bilinear filtering. |
| `--enhanced-workers` | `0` to `8` | `0` | Total worker count; `0` selects up to eight available CPUs and `1` runs serially. |

For example, `--renderer=enhanced --enhanced-scale=3
--enhanced-depth=off --enhanced-filter=nearest --enhanced-workers=1` runs a
single-threaded 3x path with painter ordering and nearest texture samples.
Other scenes continue to use their existing renderer. Material shading in the
enhanced path is a palette-aware flat diffuse approximation; it does not
reproduce the exact renderer's coverage, filtering, or appearance. A bounded
allocation or tile-bin failure falls back to the exact rasterizer for commands
that satisfy the exact path's original visibility checks. If worker startup
fails, the enhanced renderer keeps its selected output and runs tiles serially.

## Worker scaling benchmark

Build and run the manual Release benchmark from the configured build directory:

```powershell
cmake --build <build-dir> --config Release --target enhanced_renderer_bench
.\port\bin\Release\enhanced_renderer_bench.exe > enhanced-renderer.csv
```

It uses a fixed seeded batch of mixed-size textured triangles and reports CSV
for internal scales 1, 2, and 4 (320x200, 640x400, and 1280x800). Each scale
compares total worker counts 1, 2, 4, 8, and automatic selection. The timed
region includes frame setup, primitive preparation, tile binning, rasterization,
and resolve; thread-pool configuration and presentation are reported/excluded.
Nine alternating QPC batches report median frame time, MAD, and paired speedup
against the serial path. Output checksums must match across worker counts at a
given scale. Timing is host-dependent, so this executable is not a CTest gate.

The synthetic contract test is part of the unit suite. The parallel worker test
and P2/P5 scene smokes are integration tests because they create threads or
require a desktop, D3D11, and WASAPI:

```powershell
ctest --test-dir port\build\Release -C Release --output-on-failure `
  -R "^enhanced_renderer\.unit$"
ctest --test-dir port\build\Release -C Release --output-on-failure `
  -R "^(enhanced_renderer\.parallel|render\.enhanced_p[25]_scene)$"
```

The unit suite includes a texture-repeat seam check: nearest sampling at
U=255.5 selects texel 255, while bilinear sampling blends the 255/0 texels
across the U=256 boundary. On 2026-11-20, both renderer unit tests and both P2
and P5 scene smokes passed in the Release build.

## Deterministic P2/P5 capture oracle

Build `VOODKA_REFERENCE` and `frames2img`, then run the desktop capture harness
with a new or empty output directory:

```powershell
powershell -ExecutionPolicy Bypass -File port\tools\validate\filter_capture.ps1 `
  -OutputDirectory port\build\filter-capture-run
```

The harness seeds VBL-to-ModPos traces for `swiatynia-city` and
`torus-ustep-village`, then replays the same trace unpaced for two exact and two
enhanced runs per scene. It captures P2 at `0x0400..0x0502` (the module skips
from `0x043f` to `0x0502`) and P5 water at `0x1600..0x1620`, with a sample at
`0x1610`. It does not need an audio device. Inspect `repeat-checks.csv`,
`runs.csv`, `samples.csv`, and the per-run PNGs. The harness fails if repeated
frame/palette hashes, VBL numbers, or ModPos values differ.

`frames.raw` retains the existing 320x200 indexed image plus 768-byte palette
record. Reference capture adds `frames.csv`, one row per saved presentation,
with `present_index`, VBL frame, QPC microseconds, ModPos, and enhanced renderer
statistics. The exact path reports zero enhanced statistics by design. Counters
are enabled only while the sidecar is open; the disabled path still checks a
null statistics pointer at covered pixels.

The counter meanings are: `primitive_count` is prepared primitives;
`tile_count` is the full screen tile grid; `covered_samples` passes edge
coverage before depth rejection; `shaded_samples` passes depth; nearest and
bilinear counts are successful texture samples; `indexed_texel_reads` counts
the indexed texture loads (four per bilinear sample); `fallback` indicates an
exact-renderer fallback. Tile-local counters are summed after workers finish.

## Measurement snapshot

On the AMD Ryzen 5 3600 host (12 logical processors), the Release benchmark
reported the following medians. Timing covers renderer setup, preparation,
binning, rasterization, and resolve; the counter pass is outside the timed
region.

| Output | Serial | 8 workers | Paired speedup |
|---|---:|---:|---:|
| 320x200 | 8.1595 ms | 2.0599 ms | 4.2383x |
| 640x400 | 31.7163 ms | 7.5148 ms | 4.1685x |
| 1280x800 | 132.3075 ms | 29.7085 ms | 4.4663x |

All worker-count checksums remained identical. Against the pre-instrumentation
snapshot, serial results changed by -0.3%, -6.0%, and +5.0% at these sizes, with
no consistent direction across one-run comparisons. Treat these host timings as
a baseline, not a performance claim; repeat the benchmark before tuning.

The renderer is implemented in `port/platform/enhanced_renderer.cpp` and is
linked only into `VOODKA_REFERENCE`. `p2draw.asm` submits camera-space triangle
records through the C ABI. `port/core/engine/enhanced_renderer_stub.asm` keeps
the production and exact assembly validation link graphs self-contained.
