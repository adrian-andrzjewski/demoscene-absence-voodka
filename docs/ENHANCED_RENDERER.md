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
that satisfy the exact path's original visibility checks.

The synthetic contract test is part of the unit suite. The parallel worker test
and P2/P5 scene smokes are integration tests because they create threads or
require a desktop, D3D11, and WASAPI:

```powershell
ctest --test-dir port\build\Release -C Release --output-on-failure `
  -R "^enhanced_renderer\.unit$"
ctest --test-dir port\build\Release -C Release --output-on-failure `
  -R "^(enhanced_renderer\.parallel|render\.enhanced_p[25]_scene)$"
```

The renderer is implemented in `port/platform/enhanced_renderer.cpp` and is
linked only into `VOODKA_REFERENCE`. `p2draw.asm` submits camera-space triangle
records through the C ABI. `port/core/engine/enhanced_renderer_stub.asm` keeps
the production and exact assembly validation link graphs self-contained.
