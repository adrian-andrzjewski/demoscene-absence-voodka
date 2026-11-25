# CPU Texture Filtering Architecture

## Purpose and scope

This document records the texture-filtering implementation and evidence from the source reviewed on 2026-11-20. The Phase 0 capture oracles, V1 texture and palette contracts, perspective-gradient stepping, palette-aware mip generation, trilinear LOD, bounded opt-in anisotropy, capped EWA, deterministic anisotropic quality budgets, measured SSE2/AVX2 color and perspective-pair kernels, deterministic palette dithering, and enhanced RGBA output are implemented. Automatic filter dispatch remains scalar because synthetic measurements show no repeatable timing gain. The checklist is complete; P2/P5 loader-provided texture dimensions remain follow-up work. The original DOS source and release assets remain outside this effort.

The target is a high-quality CPU software renderer for all 3D geometry in
`VOODKA_REFERENCE`. P2/P5 use the shared VR-world adapter; P1/P3/P4/P8 use
camera-space input by default with material profiles shared by the camera and
projected compatibility paths. P6/P7 remain indexed effects. The shipped
exact renderer remains available for historical appearance and deterministic
comparisons.

## Executive recommendation

Build the enhanced renderer around explicit texture metadata, a palette snapshot, perspective-correct derivatives, and immutable palette-aware mip data. Select filters from the projected pixel footprint:

- Keep the exact assembly renderer as a distinct legacy mode.
- Keep point sampling for display enlargement of the 320x200 indexed framebuffer.
- Use bilinear sampling for enhanced-path magnification, trilinear mip filtering for isotropic minification, and capped 2x/4x anisotropic filtering for oblique surfaces.
- Use Feline-style mip-filtered samples along the footprint's major axis as the default practical anisotropic method. Keep EWA as an optional reference-quality mode.
- Keep indexed output as the default and preserve the exact renderer. Offer deterministic palette dithering and RGBA8 as explicit enhanced-path output choices when palette quantization limits quality.

## Current renderer and evidence

### Exact production path

The shipped VOODKA executable uses the assembly renderer. The shared triangle mapper steps fixed-point texture attributes along scanlines and spans, then fetches one 8-bit texel index. P4 has a separate mapper with its own palette-index shade arithmetic. Those semantics are part of the legacy image and must remain available. See [texture triangle rasterizer](../port/core/engine/render/texture_triangle_rasterizer.asm#L1) and [P4 raster reference](../port/demo/voodka/scenes/p4/p4_raster_reference.h#L123).

The D3D11 assembly and C++ presenters use point sampling with clamp addressing to enlarge the indexed framebuffer. This is presentation scaling, separate from material texture filtering. Keep it point-filtered to preserve the source pixel grid. See [assembly presenter](../port/core/engine/platform/win32/d3d11_asm_present.asm#L649) and [Engine C++ presenter](../port/core/engine/platform/win32/engine_d3d11_presenter.cpp).

### Enhanced reference path

`VOODKA_REFERENCE.exe` defaults the tiled CPU renderer for P1/P2/P3/P4/P5/P8
geometry. It supports internal scale 1–4, depth on/off, nearest/bilinear
renderer defaults, up to eight workers, and compatibility, display-RGB, or
linear-light color reconstruction. The app selects display-RGB mode by default;
API callers that zero-initialize options retain compatibility mode. V1
materials can opt into nearest, bilinear, trilinear, adaptive anisotropic, or
capped EWA sampling; V2 adds scheduling hints and a versioned per-frame probe
budget without changing sampling semantics. P1/P3/P4/P8 provide versioned
projected-scene material profiles; P2/P5 retain their legacy 256x256 repeat
submit descriptor. P6/P7 use the indexed compatibility handoff. See
[ENHANCED_RENDERER.md](ENHANCED_RENDERER.md).

The enhanced renderer clips in camera space, stores Q=1/depth, UQ, and VQ at vertices, and reconstructs perspective-correct U/V during rasterization. The rasterizer steps those planes across scanlines and uses two-pixel blocks. At each block anchor it shares one reciprocal across U/V and evaluates quotient-rule derivatives; the adjacent sample uses a second-order correction only when its predicted UV error is at most 1/4096 texel, otherwise it uses the unapproximated per-sample reciprocal path. Nearest sampling also uses that path near texel boundaries. Bilinear filters four palette-resolved texels; trilinear selects LOD from the major singular value, while anisotropic filtering uses the minor singular value for its mip level and samples along the major texture-space singular vector. Capped EWA also chooses LOD from the minor axis, then weights texels inside the per-sample ellipse. The anisotropic mode smoothly transitions through one, two, and four probes and caps work at four; EWA separately caps its source taps and candidate traversal. V2 material hints prioritize deterministic pre-dispatch budget allocation without changing sampling semantics. The LOD and footprint analysis is reused at a two-pixel block anchor when Q changes by at most 1/256 across a pixel; steeper perspective evaluates it per sample. The legacy submit path and default global filters remain unchanged. See [rasterization](../port/platform/enhanced_renderer.cpp#L2029), [anisotropic sampling](../port/platform/enhanced_renderer.cpp#L2397), and [footprint analysis](../port/platform/enhanced_renderer.cpp#L184).

### Constraints that shape the design

1. The framebuffer is 320x200 with 8-bit palette indices. Display expansion is point-sampled.
2. The shared material record carries texture pointers, lookup data, flags, and offsets, but no texture dimensions, stride, format, wrap mode, filter state, or mip-chain reference. See [render_state.h](../port/core/engine/render_state.h#L21).
3. The legacy enhanced submit entry still assumes a 256x256 image and 256-byte stride. The V1 entry accepts validated dimensions and strides, including the asset set's 256x128, 256x152, 256x172, and 256x200 images. P1/P3/P4/P8 use versioned material profiles; P2/P5 assembly call sites still use the legacy descriptor and need loader-provided dimensions before migrating. See [ASSET_FORMATS.md](ASSET_FORMATS.md#3-raw-bitmaps-textures-dat-inc-in-dane).
4. VGA palette components arrive as 6-bit values. The enhanced renderer now snapshots and clamps them to the 0..63 DAC domain, expands them to display RGB8, and offers a defined sRGB-decoded linear-light mode. Compatibility mode preserves the previous raw-component 16x16x16 lookup; the new modes use a 32x32x32 nearest-palette lookup. See [Engine palette conversion](../port/core/engine/platform/win32/engine_d3d11_presenter.cpp) and [ENHANCED_RENDERER.md](ENHANCED_RENDERER.md#palette-domains-and-color-space).
5. The enhanced renderer uses 16x16 tiles by default, with 32x32 tiles selected for parallel 4x rendering, and a bounded worker pool. Existing transform/image kernels use AVX2 dispatch. Filter color arithmetic has SSE2/AVX2 implementations; steep-Q V1 mip spans can batch two adjacent samples for Q/UQ/VQ stepping, reciprocal recovery, quotient derivatives, and LOD/footprint preparation. Coverage edges, depth rejects, block tails, and shallow-Q spans stay scalar; indexed byte fetches remain scalar. Color and perspective backend controls are limited to validation and benchmark builds. AUTO stays scalar until representative P2/P5 V1 frame timings show a repeatable gain. See [enhanced_renderer.cpp](../port/platform/enhanced_renderer.cpp) and [enhanced_renderer_avx2.cpp](../port/platform/enhanced_renderer_avx2.cpp).
6. Internal scale multiplies shaded pixels: scale 2 shades four times as many positions as scale 1; scale 4 shades sixteen times as many. Supersampling helps spatial coverage but does not replace texture-footprint filtering.

Point sampling can alias high-frequency textures into moiré patterns and frame-to-frame shimmer. Perspective footprints vary across a surface, so the filter must adapt to the local mapping. EWA models the projected footprint as a space-varying ellipse; a real-time path should bound its work using prefiltered levels. See Heckbert's [Fundamentals of Texture Mapping and Image Warping](https://www.cs.cmu.edu/~ph/texfund/texfund.pdf).

## Target architecture

### Texture and palette contracts

The enhanced path now exposes `VoodkaEnhancedTextureViewV1` and `VoodkaEnhancedSamplerStateV1` in `port/platform/enhanced_renderer.h`. The versioned view carries:

- Base pointer, byte length, width, height, row stride, and texel format.
- U/V wrapping modes such as repeat and clamp.
- Palette identity and epoch, plus any material index transform.
- Optional mip-chain pointer, level count, and per-level dimensions/strides.
- Optional quality hints such as pixel-art, color texture, light map, or lookup texture.

`vk_enhanced_submit_triangle_v1` validates structure size/version, the INDEX8 base format, overflow-safe byte extent, stride, optional mip count and dimensions, and sampler enums before queueing work. Nearest/bilinear sample the base INDEX8 image; V1 trilinear, anisotropic, and EWA modes sample caller-provided INDEX8/RGB8 levels or generated palette-aware levels. INDEX8 levels use the palette and index transform; RGB8 levels are display-encoded and converted into the selected working space. With no caller mips, a nonzero `palette_identity` opts into generated mip preparation. It must uniquely identify the texture content version and change whenever source bytes are replaced; zero disables generation and caching. The renderer keys generated chains by this identity, both producer and renderer palette epochs, dimensions/stride, transform, wrap modes, and color space. The index-offset transform adds modulo 256 before palette lookup and before mip reduction. Sampling uses the declared row stride and dimensions, with independent repeat/clamp behavior on U and V; a null sampler inherits the global nearest/bilinear filter and repeats both axes. If no mip chain is available, all three mip filters resolve to base-level bilinear during primitive preparation.

Texture and mip pointers must remain immutable and valid through `vk_enhanced_end_frame`. Invalid descriptors invoke the existing exact fallback. The exact material ABI and legacy assembly submit symbol remain unchanged; its wrapper synthesizes the prior 256x256 repeat view. The P1/P3/P4/P8 material profiles in `projected_scene_profile.cpp` provide dimensions to both camera and projected input modes; P2/P5 still use the legacy descriptor until their loader boundary can provide validated dimensions. Resolve descriptors once per triangle, not per pixel.

The renderer captures the raw 768-byte VGA palette at frame start. A changed palette increments a 64-bit epoch and rebuilds its derived tables before tile work begins; changing color-space mode also rebuilds the tables but does not change the palette epoch. The snapshot stores both the exact compatibility bytes and normalized display RGB8 values, plus sRGB-decoded Q16 linear values. Values outside the VGA DAC range are clamped before expansion. The palette epoch is exposed to enhanced clients and forms part of the generated-mip cache key. Texture resources remain immutable during tile execution.

Compatibility mode retains its 16x16x16 lookup and raw palette arithmetic. Display-RGB and linear-light modes use a 32x32x32 lookup (32 KiB) built against the active palette with exact nearest-color selection at each table cell; intermediate colors are interpolated in their selected working space. Linear-light mode uses the standard sRGB transfer curve decoded through a 256-entry Q16 table. Both modes keep the indexed framebuffer and choose a palette index only at final resolve. The compatibility mode remains available for enhanced-path image comparisons; the exact assembly renderer is not changed.

Filtering must operate on colors, never arithmetic averages of palette indices. Apply material-specific index transforms, palette lookups, or texture combinations in a defined order before color reconstruction. P4-style wrapped index offsets and P3 light-map composition need explicit material operations; not every indexed texture is a flat albedo map.

### Perspective-correct gradients and LOD

For each triangle, step planes for Q = 1/depth, UQ = U/depth, and VQ = V/depth. Recover U = UQ/Q and V = VQ/Q. Derive texture gradients by the quotient rule:

- dU/dx = (dUQ/dx * Q - UQ * dQ/dx) / Q²
- dV/dx = (dVQ/dx * Q - VQ * dQ/dx) / Q²
- Compute the corresponding Y derivatives the same way.

Use the Jacobian's major and minor singular values as estimates of the projected texture footprint. For isotropic mip selection, choose a continuous level of detail from the footprint size. For anisotropic filtering, use the minor footprint to choose a mip level, then sample along the major-axis direction. Blend neighboring mip levels continuously to avoid visible level transitions.

The Jacobian changes across a perspective triangle. The current scalar path evaluates the footprint per two-pixel block when the relative Q change is at most 1/256, and per pixel for steeper perspective. Trilinear uses the major singular value for isotropic LOD. Anisotropic filtering uses the minor value for the base mip footprint and caps the major-axis integration at four probes; when the ratio exceeds the cap, the chosen LOD also accounts for `major / 4`. LOD is clamped to available levels and its fractional part is rounded to Q12 before blending. No LOD bias is exposed yet; preserve zero bias as the default and add any control through a future versioned sampler extension. Compute LOD at the active raster resolution and validate its interaction with supersample resolve; filtering at final logical-pixel width and then downsampling the same footprint can blur twice.

### Filter modes and policy

Keep the exact renderer as a separate mode. Enhanced nearest sampling does not reproduce exact rendering because coverage, UV stepping, painter order, and palette operations also differ.

| Mode | Use | Expected cost |
|---|---|---|
| Nearest | Pixel-art or exact texel selection | One indexed texel read |
| Bilinear | Magnification and mild minification | Four texel reads |
| Trilinear | Isotropic minification | Eight texel reads across two levels |
| Anisotropic V1 | Elongated perspective footprints | One, two, or at most four mip-filtered probes |
| Auto | Select from footprint and material hint | Bounded by configured tap budget |
| EWA | Reference captures and highest quality | Variable footprint work; cap taps |

The initial Auto policy should use bilinear for magnification, trilinear for ordinary minification, and 2x/4x anisotropic filtering when the footprint is elongated. Cap default anisotropy at 4x. Keep 8x and EWA selectable for comparison; bound their per-pixel work.

Feline-style filtering takes a small number of mip-filtered samples along the footprint's major axis. Its authors report quality close to EWA with lower setup and texel-fetch cost. See [Feline: Fast Elliptical Lines for Anisotropic Texture Mapping](https://citeseerx.ist.psu.edu/document?doi=2150e1032f281c7b253d1f927027b4947a82624c&repid=rep1&type=pdf). EWA remains useful as a slower oracle and optional mode. Summed-area tables are not a default: they handle rectangular averages well but consume more memory and approximate rotated footprints poorly. Ripmaps can improve axis-aligned anisotropy, but their storage is about four times the base image for a square texture pyramid.

### Palette-aware mip chain

Keep original indexed texture data as the authoritative base level. For a versioned V1 texture view with no caller-supplied mip levels, generate upper levels from the frame's captured palette in the selected working space. Compatibility mode stores the original VGA component domain in three bytes per texel; display RGB stores expanded RGB8; linear light stores three Q16 components. Do not quantize generated levels back to palette indices.

A 256x256 texture has 21,845 upper-level texels. RGB8 adds 65,535 payload bytes; linear Q16 adds 131,070 bytes. Generated dimensions use ceil-halving, `max(1, (extent + 1) / 2)`, so odd source texels are retained. Each parent uses a rounded 2x2 box; repeat wraps the odd final tap across the seam, while clamp duplicates the last texel. This generated-chain rule is independent of the existing floor-halved validation for caller-provided V1 mip metadata.

Mip data is palette-dependent. The enhanced renderer caches by nonzero texture content identity, producer palette epoch, renderer palette epoch, dimensions/stride, index transform, wrap modes, and color space. A producer must change the identity whenever source bytes are replaced; identity zero disables generated caching. Cache payload is capped at 8 MiB and entry count at 128, both with LRU eviction. Entries referenced in the current frame are pinned until presentation; a chain that cannot fit is skipped and base-level rendering continues. Palette changes create a new epoch key and rebuild lazily on first use; stale entries are reclaimed by LRU rather than forcing a global flush. The transform order is index offset modulo 256, palette lookup, mip box filtering in the working space, then per-sample shade and final palette quantization.

The normalized display-RGB and linear-light paths support bilinear, trilinear, and anisotropic reconstruction. The 32x32x32 table uses exact nearest-palette results at its grid points; compatibility mode retains the old 16x16x16 table and mapping. The table is rebuilt when palette bytes or selected color space change. Palette-aware generated levels and caller-provided INDEX8/RGB8 levels are sampled by V1 trilinear and anisotropic modes. Current P2/P5 assembly submissions use the legacy view with no identity and do not opt into those filters, so their output and build cost remain unchanged.

Optional deterministic ordered or blue-noise dithering can reduce color banding after quantization. Anchor the pattern consistently in screen space and keep it disabled in compatibility mode. Dithering does not replace minification filtering.

### CPU execution and memory behavior

Keep sampling setup out of the fragment loop:

- Build immutable texture descriptors and mip chains before tile execution.
- Resolve trilinear LOD once per safe two-pixel block; fall back to per-sample LOD when perspective curvature exceeds the bound.
- Resolve anisotropic singular values and major-axis direction once per safe two-pixel block; cap probe work at four samples.
- Store plane starts and X/Y increments in a compact prepared-triangle record.
- Reuse palette lookup, shade, and material tables across pixels.
- Group span work by material and level where that does not alter painter order.
- Keep tiles as exclusive output regions and preserve deterministic primitive order inside each tile.
- Bound quality by a per-frame sample budget; degrade 8x anisotropy to 4x before reducing render scale.

Optimize the scalar algorithm first. Then add SSE2 and AVX2 paths for attribute stepping, reciprocal refinement, level calculation, and color arithmetic. Byte texture gathers are awkward for AVX2; retain scalar byte loads at the indexed base level or decode active palette colors into packed 32-bit cache data when profiling justifies the added memory. Keep a scalar oracle and runtime dispatch. Ensure SIMD rounding and palette quantization are deterministic.

The original 386/DOS target cannot use modern SIMD or worker threads. Keep the historical renderer isolated; modern filtering belongs to the Windows x64 enhanced path.

## Trade-offs and expected costs

Nearest is the lowest-cost mode and preserves deliberate pixelation, but aliases under minification. Bilinear smooths magnification but still aliases when many texels map to one pixel. Trilinear filtering suppresses isotropic minification aliasing and removes hard mip transitions; it softens oblique surfaces. Anisotropic sampling preserves more detail along those surfaces at a cost proportional to sample count. EWA models the projected ellipse more directly, but work can vary substantially with footprint size.

Approximate texel reads per shaded sample are one for nearest, four for bilinear, eight for trilinear, and up to 32 for four trilinear anisotropic probes. Cache reuse can reduce memory traffic, while palette conversion and color quantization add arithmetic. These are algorithmic estimates, not measured Voodka timings.

At 70 Hz, full-frame sampling at scale 1 is about 4.5 million positions per second; scale 2 is about 17.9 million; scale 4 is about 71.7 million. Actual texture coverage is scene-dependent. Use measured p50/p95 frame time and coverage counters to set defaults. A target is to remain within the roughly 14.3 ms 70 Hz frame budget on the chosen x64 reference machine, with automatic quality reduction when a configured filter budget is exceeded.

The 8-bit palette remains a quality ceiling for indexed output. The reference enhanced renderer now has opt-in screen-anchored ordered dithering and an RGBA8 output contract. Both require a 16-bit-per-channel working-color buffer; RGBA adds a logical-resolution output buffer and presenter texture. Keep these modes optional because they add measurable resolve cost and memory, and continue to use the unchanged indexed path by default.

## Prioritized implementation checklist

Completed items include their evidence below. The prioritized checklist is complete; future production-scene wiring and new filter research should be tracked separately.

### Phase 0 — establish image and timing oracles

- [x] Capture deterministic exact and enhanced frames for P2/P5 at fixed ModPos values, including palette transitions, texture wrap seams, and P5 water motion.
  - **Dependencies:** None.
  - **Steps:** Record framebuffer indices and palettes; add stable scene/camera inputs; record scalar timings, coverage, and filter counts.
  - **Benefit:** Separates legacy compatibility evidence from enhanced quality measurements.
  - **Validation:** Repeated runs produce identical per-frame index/palette checksums; record p50/p95 timing and exact build/configuration.

  **Completed 2026-11-20:** Added the Reference-only capture harness at
  `port/tools/validate/filter_capture.ps1`. It records a VBL-indexed ModPos
  trace, replays it unpaced, and compares the exact and enhanced render modes.
  `frames.raw` keeps its existing index-plus-palette layout; `frames.csv` adds
  per-presentation QPC time, VBL/ModPos, and enhanced-renderer counters. The
  script emits PNG samples, per-run CSVs, SHA-256 hashes, and repeat checks.

  P2 captures use `swiatynia-city`, ModPos `0x0400..0x0502` (the tracker jumps
  from `0x043f` directly to `0x0502`). P5 captures use
  `torus-ustep-village`, `0x1600..0x1620`; the water-motion sample is `0x1610`.
  Two repeated runs matched every frame index, palette, ModPos, and VBL number:
  474 presentations for P2 and 222 for P5, in both renderer modes. Exact and
  enhanced samples were visually inspected for both scenes; the P5 sample shows
  the water scene. A unit test verifies nearest repeat sampling at U=255.5 and
  bilinear blending across U=256.

  **Measured snapshot:** Release build on an AMD Ryzen 5 3600 (12 logical
  processors). Presentation interval p50/p95 in microseconds, across the two
  repeated captures:

  | Scene | Exact p50 / p95 | Enhanced p50 / p95 |
  |---|---:|---:|
  | P2 | 6936-6953 / 7127-7585 | 11934-12042 / 15749-15930 |
  | P5 | 6942-6947 / 7114-7355 | 7117-7188 / 11022-11299 |

  These intervals include frame recording and metadata work; use the renderer
  benchmark for raster cost. Enhanced P2 rendered 472 instrumented frames with
  42,144,769 shaded bilinear samples and 168,579,076 indexed texel reads.
  Enhanced P5 rendered 219 instrumented frames with 9,783,390 shaded bilinear
  samples and 39,133,560 indexed reads. Exact-mode counters are zero by design.
  The `enhanced_renderer.unit`, `enhanced_renderer.parallel`, and both enhanced
  P2/P5 scene integration tests passed in the Release build.

- [x] Add synthetic filter scenes: checkerboard, chirp, diagonal line, colored high-frequency grid, and subpixel camera motion.
  - **Dependencies:** Phase 0 capture harness.
  - **Steps:** Render each pattern at known scales, rotations, and perspective gradients; create a high-sample offline reference.
  - **Benefit:** Exposes aliasing, moiré, level popping, and shimmer without relying only on authored demo scenes.
  - **Validation:** Measure high-pass residual energy as an aliasing proxy, temporal variance, SSIM/PSNR, edge contrast, and perceptual color error against the reference.

  **Completed 2026-11-20:** Extended `enhanced_renderer_selftest` with 256x256
  checkerboard, horizontal chirp, diagonal-bar, and colored 3-3-2 grid textures.
  Each is rendered at internal scales 1, 2, and 4 with nearest and bilinear
  sampling, rotated UVs, and constant or tilted perspective planes. The oracle
  reconstructs packed camera-space inputs and evaluates 64 point samples per
  logical pixel, using perspective-correct UVs and the renderer's flat-shade
  factor. It averages encoded palette RGB and quantizes through a matching
  4096-entry palette cube. Eight 1/8-pixel-equivalent horizontal phases measure
  temporal luminance variance. Every scene checks framebuffer guards and exact
  repeat-frame equality.

  The suite reports PSNR, local 8x8 luminance SSIM, mean CIE76 Delta E, mean
  gradient contrast ratio, and four-neighbor Laplacian residual MSE. The latter
  is a deterministic high-frequency aliasing proxy, not an FFT band-power
  measurement. `--quality-report <existing-directory>` additionally writes
  `synthetic_quality.csv` and `frames.raw`-compatible captures for every
  pattern/scale plus the 24-frame motion sequence. Each timed case has one
  warm-up and seven render samples; p50/p95 timing excludes renderer
  configuration and image metric work. See
  [ENHANCED_RENDERER.md](ENHANCED_RENDERER.md#synthetic-filter-quality-oracle)
  for the command, metric definitions, visual results, and the complete
  measurement snapshot.

  **Measured result:** On the AMD Ryzen 5 3600 (12 logical processors), the
  checker motion sequence had mean per-pixel temporal luminance variance
  3324.54 for nearest, 317.04 for bilinear, and 585.32 for the supersampled
  reference. Bilinear reduced nearest's variance by 90.5%, while also reducing
  variation below the reference. At scale 4, nearest sampling produced
  substantially closer synthetic checker/chirp/diagonal results than bilinear;
  applying bilinear at each supersample can over-soften high-frequency detail.
  These are diagnostic synthetic results, not a universal filter ranking.
  Render-only median p50 times for the synthetic quad were 1.18/4.03 ms at
  320x200, 5.58/16.90 ms at 640x400, and 20.92/64.95 ms at 1280x800
  (nearest/bilinear). The 8x8 oracle is intentionally expensive and is outside
  the timed region. The Release unit test, worker determinism test, production
  entry smoke, and enhanced P2/P5 scene smokes passed (5/5 focused CTests).

### Phase 1 — make texture and palette data explicit

- [x] Add a versioned texture-view and sampler-state contract for the enhanced path.
  - **Dependencies:** Phase 0 captures.
  - **Implemented:** Added V1 texture and sampler records plus `vk_enhanced_submit_triangle_v1`; validates descriptor versions, storage extents, dimensions, stride, optional mip metadata, and sampler modes. Generic sampling supports nearest/bilinear, repeat/clamp, and modulo index offset. The legacy assembly API and exact ABI remain unchanged and retain 256x256 repeat behavior.
  - **Benefit:** The V1 path no longer assumes 256x256 storage and rejects truncated/invalid views before raster access. Scene-loader migration is still required to use real V1 descriptors in production P2/P5 submissions.
  - **Validation:** Release unit tests covered 256x128, 256x152, 256x172, 256x200, padded rows, repeat/clamp edges, explicit filter override, index wrapping, optional mip validation, truncated storage, and invalid versions/formats. The focused unit, parallel, production-entry, and enhanced P2/P5 tests passed 5/5 on 2026-11-20. Repeated capture hashes matched for 473/473 P2 and 223/223 P5 frames in both exact and enhanced modes; inspected P2 palette-transition and P5 water-motion captures. The legacy workload benchmark showed +1.8% to +14.5% p50 changes in one before/after run with matching checksums; it does not exercise V1 sampling and is insufficient to attribute timing changes. Results and limits are in [ENHANCED_RENDERER.md](ENHANCED_RENDERER.md#v1-descriptor-change-comparison).

- [x] Normalize palette domains and define filter color space.
  - **Dependencies:** Texture-view contract; Phase 0 palette captures.
  - **Steps:** Convert raw VGA 6-bit components to the selected working representation; add palette epochs; generate a higher-precision color quantizer; specify compatibility and linear-light paths.
  - **Benefit:** Prevents low-precision or range-mismatched color reconstruction and makes mip generation well-defined.
  - **Validation:** Test all 256 palette entries, dark and bright ramps, fades, palette swaps, and exact nearest-palette results; compare color error with the existing cube.

  **Completed 2026-11-20:** Enhanced frame setup now snapshots the raw DAC palette, expands each 6-bit component to 8-bit display RGB using rounded `code*255/63`, and precomputes standard sRGB-to-linear Q16 values. The public palette epoch starts at zero and increments only when captured palette bytes change. Compatibility mode preserves its former 16x16x16 lookup; display-RGB and linear-light modes use a 32x32x32 palette quantizer whose table entries match brute-force nearest-palette search. The application defaults enhanced rendering to display-RGB and accepts `--enhanced-color-space=compatibility|display|linear`; zero-initialized C API options remain in compatibility mode. Exact rendering is unchanged.

  **Validation and results:** Unit coverage checks all 256 palette entries and channels, DAC clamping, dark/bright ramp values, sRGB conversion, palette-epoch transitions, color-space table rebuilds, invalid modes, and every cell in the 16^3 compatibility and 32^3 display/linear tables against brute-force nearest-color oracles. Bilinear red/blue tests distinguish all three modes. Repeated enhanced P2/P5 captures matched exactly within each mode: display mode 472/472 P2 and 222/222 P5 frames; linear mode 474/474 P2 and 223/223 P5 frames. Inspected palette-transition P2 and water-motion P5 captures showed coherent output. The latest direct nine-change palette benchmark measured begin-frame p50 of 1.845 ms (compatibility), 2.217 ms (display), and 1.969 ms (linear). A subsequent full benchmark measured 1.895, 2.833, and 1.930 ms, respectively. The mixed-triangle linear benchmark measured 8.07/1.76 ms serial/eight-worker at 320x200, 33.06/8.30 ms at 640x400, and 133.67/32.05 ms at 1280x800. The 8-worker 640x400 result is below the 14.3 ms 70 Hz target; all 1280x800 results exceed it. See [ENHANCED_RENDERER.md](ENHANCED_RENDERER.md#palette-domains-and-color-space) for the three-mode comparison and measurement limits. The focused unit, parallel, production-entry, and enhanced P2/P5 tests passed 5/5 after the change.

### Phase 2 — optimize perspective setup before adding filter work

- [x] Move enhanced UV recovery and derivative work from per-pixel division to incremental planes and short blocks.
  - **Dependencies:** Phase 1 descriptors and Phase 0 image oracles.
  - **Steps:** Step Q/UQ/VQ across spans; estimate reciprocals per lane or short block; compute quotient-rule derivatives; retain a scalar division oracle.
  - **Benefit:** Establishes footprint information while reducing the current per-covered-pixel arithmetic cost.
  - **Validation:** Compare U/V and final indices against scalar reference over randomized triangles, near-plane clips, and steep perspective; report reciprocal error and frame time.

  **Completed 2026-11-20:** Triangle setup now derives screen-space Q, UQ, and VQ plane increments. The rasterizer advances those values per sample instead of recomputing all three from barycentric weights. Two-pixel blocks share the anchor reciprocal for U/V, evaluate quotient-rule X/Y gradients, and apply a second-order X correction to the adjacent sample only when a conservative error bound is at most 1/4096 texel. Higher-curvature spans and nearest samples near integer texel boundaries use the reciprocal path. A test-only direct-division oracle remains available.

  **Validation and results:** The unit suite finite-differences the four quotient-rule derivatives over 50,000 deterministic random plane cases and checks every accepted correction against the original barycentric UQ/Q and VQ/Q division oracle. Its 144-frame comparison spans three color spaces, both filters, 24 varied-perspective triangles, and near-plane-clipped cases. It produced 73 differing indices (0.0008% of 9.2 million pixels); all differences were bilinear palette quantization at tiny UV deltas, while nearest output was pixel-identical. Repeated display-mode P2/P5 captures matched frame-for-frame in both renderer modes: 153 P2 and 218 P5 frames. Palette-transition and water-motion images were inspected without visible span seams.

  **Performance snapshot:** One AMD Ryzen 5 3600 Release run compared the display-mode mixed-triangle workload with the previous committed renderer. Serial/eight-worker p50 at 320x200 changed 9.79/2.17 to 9.42/1.95 ms; at 640x400, 36.67/8.60 to 36.75/8.57 ms; at 1280x800, 150.33/34.60 to 150.22/34.16 ms. The 320x200 parallel case improved 10.3%; larger-scale changes were within run variance, so this change establishes the incremental path without a broad frame-time speedup claim. Checksums matched across worker counts. The focused unit, parallel, production-entry, and enhanced P2/P5 tests passed 5/5 on the final rerun.

### Phase 3 — add palette-aware mipmapping

- [x] Generate and cache color-aware mip levels for active enhanced materials.
  - **Dependencies:** Phases 1 and 2.
  - **Steps:** Build upper levels from the normalized palette snapshot; cache by texture and palette epoch; keep base indices authoritative; apply material transforms in a documented order.
  - **Benefit:** Establishes bounded, reusable color-aware levels for the forthcoming LOD filters while keeping palette behavior explicit.
  - **Validation and results:** `enhanced_renderer.unit` checks even/odd dimensions, repeat and clamp edges, transform-before-palette order, display/linear/compatibility storage, palette-epoch and color-space rebuilds, cache hits, LRU eviction, the 8 MiB and 128-entry limits, and over-budget base-level rendering. A 2x2 generated level exactly matches the rounded four-sample working-space box reference. Generated-chain creation leaves indexed output byte-identical to the identity-zero base-only path. The complete unit-labeled suite passed 36/36; `enhanced_renderer.parallel`, `render.enhanced_p2_scene`, and `render.enhanced_p5_scene` passed. The deterministic capture harness repeated 475/475 P2 frames and 222/222 P5 frames identically in exact and enhanced modes. Inspected P2 palette-transition and P5 water-motion captures remained coherent. On an AMD Ryzen 5 3600 Release build, `enhanced_renderer_bench.exe --mip-cache` reported 256x256 cold/warm/fade frame p50 of 4.86/3.05/4.74 ms (compatibility), 5.49/3.10/4.62 ms (display RGB), and 4.58/2.87/4.66 ms (linear light). Each fade p50 includes rebuilding one chain on each changed palette epoch; these are full one-triangle frame timings, not isolated generator timings, and multiple active textures add work. One 256x256 payload used 65,535 bytes in compatibility/display or 131,070 bytes in linear light. This cache item supplied the immutable levels consumed by the following trilinear item.

- [x] Implement continuous level of detail and trilinear filtering.
  - **Dependencies:** Mip-chain generation and gradient planes.
  - **Steps:** V1-only `TRILINEAR` selects LOD from the UV Jacobian's major singular value, clamps to available authored or generated levels, and rounds the blend fraction to Q12. Palette lookup, material index offsets, shade, and final index conversion follow the documented color-space order. Missing or unavailable mips resolve to the existing base bilinear sampler. No LOD bias is exposed; adding one requires a versioned sampler extension.
  - **Benefit:** Reduces isotropic minification shimmer and avoids hard transitions between adjacent mip levels while preserving the legacy global filter and assembly rendering paths.
  - **Validation:** The selftest swept a one-pixel checker through 16 UV phases and measured palette-index variance of 1.806414 for bilinear versus 0.000000 for trilinear. It swept footprint rho from 1.80 to 2.20 in 0.05 steps (maximum adjacent palette delta: 2), compared block LOD reuse with a per-sample oracle (0 differing pixels), checked generated and caller INDEX8/RGB8 levels, verified base-bilinear fallback, exercised all three color spaces, and compared serial with four active workers. The 36-test unit suite and the four focused parallel/production/P2/P5 CTests passed. The capture harness produced identical repeat frames across 481 P2 and 222 P5 frames for both exact and enhanced renderers. A rendered checker comparison was converted with `frames2img` and inspected: bilinear retained phase-dependent texture, while trilinear resolved to a stable average.
  - **Performance snapshot:** On an AMD Ryzen 5 3600 Release build, a 48-overlapping-triangle 64x64 minification workload (9 samples, 8 measured frames per sample, one worker) measured bilinear/trilinear p50 of 13.62/32.48 ms (compatibility), 13.65/30.89 ms (display RGB), and 15.98/40.85 ms (linear light). Trilinear cost was 2.26x–2.56x this synthetic bilinear workload. Cold first-use frames took 33.13–40.46 ms, including chain generation and rendering all 48 triangles. This mode remains material opt-in pending broader scene profiling and later SIMD work. P2/P5 continue through the legacy submit path and are unaffected.

### Phase 4 — add adaptive anisotropy

- [x] Implement adaptive Feline-style samples along the projected footprint's major axis.
  - **Dependencies:** Trilinear path and verified Jacobian math.
  - **Steps:** V1-only `ANISOTROPIC` derives the Jacobian's major/minor singular values and major texture-space direction. It uses one probe through effective ratio 1.5, smoothly moves to two probes by 2.5 and four by 4.5, and interpolates probe positions and minor-based mip LOD between classes. Above four, it raises LOD to cover `major / 4`; the per-pixel cap remains four probes. Each probe bilinearly/trilinearly samples the active working space, with tap averaging before shade and palette quantization. Missing mips fall back to base bilinear. Quality budgets and material hints are handled by the following item.
  - **Benefit:** Retains detail across the minor footprint on oblique surfaces while limiting work to four mip-filtered probes and avoiding EWA's higher per-pixel tap budget.
  - **Validation:** The oblique 5.0:0.4 checker had mean absolute palette-index error 6.395 for trilinear and 3.799 for four-probe anisotropy against a 32-probe line reference; horizontal detail energy was 0 versus 18,158. Major-axis phase variance was 55.1799 for bilinear and 11.4303 for anisotropy (79.3% lower); trilinear was 0.0000. The ratio 1.0..5.0 sweep's largest adjacent palette delta was 8. The perspective block path differed from per-sample evaluation at 20 pixels; generated and authored RGB8 output matched, base-bilinear fallback matched exactly, all three working spaces passed, and serial/four-worker output was identical. The rendered trilinear, anisotropic, and dense-reference images were converted and inspected. The full unit suite passed 36/36; the focused parallel, production-entry, and P2/P5 CTests passed 4/4.
  - **Performance snapshot:** The same four-run benchmark used to measure the quality budget reports median run-level trilinear p50/p95 of 30.55/34.22 ms and unlimited anisotropic p50/p95 of 70.57/79.68 ms. Median cold first-use was 73.65 ms including mip generation and all 48 triangles. These are stress-workload timings, not P2/P5 estimates. The feature remains material opt-in pending representative production-material profiling and SIMD work.

- [x] Add adaptive quality budgets and material hints.
  - **Dependencies:** Anisotropic counters and filter modes.
  - **Steps:** Added sampler V2 material hints and a versioned frame quality policy. The budget counts additional anisotropic probes above one using the sum of clipped primitive bounding-box areas as a conservative deterministic estimate. Classes upgrade as a whole from trilinear to two probes (one extra probe per estimated pixel), then to four probes (two additional probes per estimated pixel), with priority ordinary-color, pixel-art, lookup/light-map. If a class tier does not fit, it keeps its current tier and the remaining budget can serve lower-priority classes. `UINT64_MAX` or a null policy is unlimited; zero selects trilinear when mips exist. Existing `vk_enhanced_begin_frame` callers remain unlimited; V1 samplers used with the new finite frame policy default to ordinary-color priority. The legacy submit wrapper and sampler V1 ABI are unchanged. The renderer is capped at 4x, so this item uses 4x → 2x → trilinear rather than the proposed 8x → 4x → trilinear tiers. Allocation runs before tile dispatch and uses no worker-side atomics.
  - **Benefit:** Bounds incremental anisotropic work deterministically and gives ordinary color, pixel-art, and lookup/light-map materials explicit budget priority without changing their requested sampling or color semantics.
  - **Validation:** The unit fixture rendered 354 samples across three identical authored-INDEX8-mip primitives. Indexed reads were 1,416 at zero budget, 11,328 unlimited, 4,720 at budget 720, 5,192 at 960, and 5,664 at 1,200; these values verify trilinear, 4-probe, ordinary-color priority, pixel-art tier, and lookup/light-map tier. Zero-budget V2 matched V1 trilinear; unlimited V2 matched V1 anisotropic; budgeted serial and four-worker frames and counters matched. Tests reject unsupported policy versions and V2 material hints. Unit suite: 36/36 passed. Focused parallel, production-entry, and P2/P5 integration checks: 4/4 passed. One/two/four-probe captures were converted and inspected; their full-frame pairwise differences were 764/679/385 pixels, with MAE under 0.05 and changes confined to the textured triangle.
  - **Performance snapshot:** Four Ryzen 5 3600 Release runs of the 48-overlapping-triangle 64x64 checker benchmark (9 batches of 8 frames per mode, one worker) measured median run-level p50/p95 of 30.55/34.22 ms trilinear, 70.57/79.68 ms unlimited anisotropy, and 50.44/55.47 ms with a 300,000 extra-probe-pixel budget. Budgeted p50 was 28.5% below unlimited anisotropy and 65.1% above trilinear. Its checksum matched trilinear on this stress texture; the indexed-mip selftest separately verifies two-probe sampling. The synthetic workload remains above the 14.29 ms 70 Hz target even in trilinear mode, so this work budget is deterministic but does not guarantee a wall-clock deadline. Calibrating against production V1 materials and meeting 70 Hz remain open performance work for profiling/SIMD phases; no blanket policy is applied to legacy scenes.

### Phase 5 — vectorize and tune memory locality

- [x] Add measured SSE2 and AVX2 color-filter kernels with safe dispatch and a scalar oracle.
  - **Dependencies:** Stable scalar filter behavior and deterministic rounding.
  - **Steps:** Vectorize the four-tap color interpolation, trilinear mip blend, and shade scale. Keep indexed byte fetches and palette resolution scalar. Compile AVX2 in a separate object; gate it with CPUID, OSXSAVE, and XCR0 checks. Expose backend selection only to validation and benchmark builds.
  - **Benefit:** Establishes a bit-exact SIMD comparison path and a repeatable performance gate without changing the legacy renderer or the default enhanced output.
  - **Validation:** `enhanced_renderer.unit` compares every pixel and checksum for scalar/SSE2/AVX2 across nearest, bilinear, trilinear, and anisotropic filters in compatibility, display-RGB, and linear-light modes. On the Ryzen 5 3600 Release host, the saved trilinear display-RGB captures were identical. `enhanced_renderer_bench.exe --simd --color-space display` checksums matched and measured 40 warm plus 30 64-MiB-cache-flushed frames per backend/filter. Warm p50 milliseconds (scalar / SSE2 / AVX2) were nearest 2.943 / 3.354 / 2.939, bilinear 6.023 / 6.522 / 6.610, trilinear 14.965 / 15.445 / 16.298, and anisotropic 19.192 / 20.159 / 20.207. Cold-cache p50s were 2.954 / 3.050 / 2.999, 5.967 / 6.670 / 6.728, 14.656 / 15.873 / 16.605, and 18.974 / 19.725 / 20.622 respectively. The AVX2 trilinear/aniso paths were 8.9%/5.3% slower than scalar; SSE2 was also slower on the mip-filtered modes. Compatibility and linear-light runs retained exact checksums and showed the same general result. The color kernels remain opt-in; the paired perspective measurements are recorded in the following checklist item. These are synthetic timings, not P2/P5 frame predictions.

- [x] Batch perspective-plane stepping, reciprocal recovery, and LOD/footprint math.
  - **Dependencies:** Existing two-pixel block boundaries, scalar UV oracle, and deterministic coverage/depth rules.
  - **Steps:** Added paired SSE2 and AVX2 kernels for steep-Q V1 mip-filtered spans. They step Q/UQ/VQ for two eligible adjacent samples, recover perspective U/V and quotient-rule derivatives, then batch derivative products before the existing scalar `hypot`/`log2` decisions. Partial coverage, depth rejects, tails, shallow-Q reuse, and non-mip filters keep the scalar path. The batch is accepted only when both samples pass top-left coverage and depth eligibility; indexed fetches and painter order are unchanged. Color and perspective backend selection can be benchmarked independently.
  - **Benefit:** Measures SIMD work in the expensive per-sample footprint path without changing the default enhanced output or legacy renderer.
  - **Validation:** `enhanced_renderer.unit` asserts the pair kernel runs for steep-perspective trilinear/aniso fixtures and compares every framebuffer index plus checksums for scalar/SSE2/AVX2 across nearest, bilinear, trilinear, anisotropic, and all three color spaces. The 36-test unit suite passed; `enhanced_renderer.parallel`, `win32.production_entry`, and enhanced P2/P5 scene tests passed 4/4. `simd_filter_parity.raw` converted to three PNGs; the scalar, SSE2, and AVX2 display-RGB trilinear images were inspected and are pixel-identical.
  - **Performance snapshot:** `enhanced_renderer_bench.exe --perspective --color-space display` isolates the perspective backend with scalar color arithmetic and measures 40 warm plus 30 64-MiB-cache-flushed frames per backend/filter. On the AMD Ryzen 5 3600, one run measured warm p50/p95 and cold-cache p50/p95 (ms), scalar / SSE2 / AVX2: trilinear 15.79/17.10 + 15.84/16.99; 15.75/17.26 + 15.89/18.12; 15.87/18.18 + 15.91/16.75. Anisotropic 20.38/22.01 + 20.38/22.48; 20.64/22.31 + 20.37/22.57; 20.40/22.58 + 20.47/21.65. Repeated runs shifted the p50 rankings, and compatibility/linear-light runs also showed mixed results. Checksums matched, but the small and inconsistent changes do not establish a gain; AUTO remains scalar pending representative P2/P5 V1 measurements. These are synthetic timings, not full-scene predictions.

- [x] Tune tile size, material ordering, and cache placement from profiling.
  - **Dependencies:** SIMD measurements and stable worker output.
  - **Implementation:** Added a benchmark-only 8/16/32 tile override and `--tile-sweep`. Production selects 32x32 only for scale-4 frames with more than one active worker and at least 48 prepared primitives, matching the parallel-dispatch threshold; all other frames use 16x16. Tile size is selected after primitive preparation and before binning. Tile lists still append prepared primitives in submission order, so no material sorting changes painter order. Palette tables and generated mip chains are ready before tile dispatch; mip chains remain pinned and read-only while workers run. The pixel loop does no cache allocation or locking.
  - **Validation:** Three Release sweeps on an AMD Ryzen 5 3600 compared tile sizes 8/16/32, 1/2/4/8 workers, and scales 1/2/4. All candidates matched checksums and coverage/shading/texture-read counters; the latter two sweeps also compared indexed framebuffers byte-for-byte. At 1280x800, the eight-worker 16x16 vs 32x32 p50/p95 (ms) across the three runs was 49.15/76.51 vs 41.66/67.97, 42.39/57.64 vs 37.89/50.59, and 43.00/50.19 vs 39.41/46.99. Tile 32 reduced p50 by 8.4–15.3% and p95 by 6.4–12.2% for that case. Scale 1/2 and single-worker results were small or inconsistent, so those cases keep 16x16. `enhanced_renderer.unit` checks the grid policy; the 36-test unit suite and focused parallel/production/P2/P5 tests passed 4/4. P2 also completed a recorded 4x scene run with four workers, 1,000 tiles, and no fallback; the final capture was visually inspected. The benchmark is synthetic and host-specific, so this is not a whole-scene speedup claim. See [ENHANCED_RENDERER.md](ENHANCED_RENDERER.md#tile-size-and-cache-placement) for the worker table and measurement limits.

### Phase 6 — evaluate high-cost quality extensions

- [x] Add a capped EWA mode as an image-quality oracle and optional user mode.
  - **Dependencies:** Texture descriptors, mip chain, derivative tests, and benchmark harness.
  - **Implementation:** Added `VK_ENHANCED_SAMPLER_FILTER_EWA` to the existing V1/V2 sampler enum without changing either sampler record layout. EWA derives a mip-space ellipse from the perspective UV Jacobian, selects LOD from its minor singular value, and blends adjacent levels with the existing Q12 rule. A constexpr 256-entry parabolic radial-weight table (`(1-q)^2`) and incremental quadratic row stepping evaluate each ellipse. Each sample gathers at most 64 source texels across both levels; the bounding-box scan is separately limited to 256 candidates. Invalid, magnified, oversized, or over-cap ellipses use the existing trilinear path; missing mip data keeps the existing base-bilinear fallback. Palette/index transforms, color-space conversion, shading, and final palette quantization retain their existing order. EWA is available through the material sampler API only; the exact renderer, global CLI defaults, and V1/V2 structure sizes remain unchanged.
  - **Benefit:** Supplies a higher-quality reference for validating faster anisotropic approximations while bounding both source reads and ellipse traversal.
  - **Validation:** `enhanced_renderer.unit` compares a 5.0:0.4 oblique checker against Feline four-probe anisotropy and a 128-sample reference. Display-RGB mean absolute palette error was 3.001 for EWA, 3.799 for Feline, and 6.395 for trilinear. Major-axis phase variance was 1.0900 for EWA, 11.4303 for Feline, and 55.1799 for bilinear. The measured footprint averaged 7.69 taps with a maximum of 10; an over-cap stress footprint selected pixel-identical trilinear fallback. Tests cover generated and authored RGB8/INDEX8 mip levels, repeat/clamp edges, all three color spaces, absent-mip fallback, V1/V2 parity, worker determinism, and scalar/SSE2/AVX2 parity. Converted trilinear/Feline/EWA/128-sample comparison PNGs were visually inspected. The full unit suite passed 36/36; focused parallel, production-entry, and enhanced P2/P5 checks passed 4/4.
  - **Performance snapshot:** `enhanced_renderer_bench.exe --ewa` ran five batches of eight measured frames per filter on an AMD Ryzen 5 3600 Release build, with 24 overlapping 64x64 oblique-checker triangles and one worker. Median p50/p95 milliseconds (trilinear / Feline / EWA) were compatibility 24.31/26.29, 57.15/68.42, 35.77/43.28; display RGB 25.11/28.62, 56.20/60.25, 36.41/39.44; linear light 25.11/27.87, 58.59/62.93, 37.22/38.85. EWA was 35–37% faster than four-probe Feline in this synthetic workload, while costing 45–48% more than trilinear. This is a dense stress fixture, not a P2/P5 frame prediction or a 70 Hz guarantee. EWA remains opt-in; representative scene profiling and further gather optimization remain open.

- [x] Prototype deterministic palette dithering and enhanced truecolor output.
  - **Dependencies:** Palette-aware filtering and quantified palette error.
  - **Implementation:** Added opt-in `INDEXED`, `ORDERED_DITHER`, and `RGBA8` output modes without changing the options record layout. Ordered output uses an 8x8 Bayer matrix anchored to logical pixels and an amplitude derived from median positive palette spacing. An exact-color key lookup preserves palette colors; the existing color cube resolves perturbed display/linear colors. RGBA output averages the working-space channels across internal samples, converts to sRGB bytes, and presents through a reference-only D3D11 point-sampled texture. Texture or shader setup failure retains indexed presentation. The indexed framebuffer remains available in RGBA mode, and failed enhanced frames fall back to indexed presentation. Blue-noise dithering is not part of this first prototype.
  - **Benefit:** Reduces block-average palette error on sub-palette gradients and removes the 256-color output ceiling for users who choose RGBA.
  - **Validation:** `enhanced_renderer.unit` compares a black/white sub-palette blend against the RGBA reference: 32x32 ROI mean error fell from 121 to 1 display level, with 480/1,024 dither samples white. Tests verify exact-color preservation, deterministic output in all three working spaces and across workers, stable screen phase at scale 1/4, sRGB conversion, indexed-framebuffer parity, and single-consumption RGBA frame metadata. `palette_output_comparison.raw` and `palette_output_truecolor.ppm` were generated; indexed, dithered, truecolor, and reference D3D11 captures were visually inspected. Release validation passed all 36 unit tests and four focused renderer/production integrations (including P2 and P5); a `VOODKA_REFERENCE.exe --renderer=enhanced --enhanced-output=rgba --part 2` readback smoke exited successfully with four captured GPU frames. Exact renderer defaults and assembly output are unchanged.
  - **Memory and performance:** The working buffer costs 6 bytes per internal pixel: 384,000 / 1,536,000 / 6,144,000 bytes at scales 1/2/4. RGBA adds a 256,000-byte CPU surface; the reference presenter reserves a 320x200 D3D11 texture at startup, even when indexed output is selected. The shipped assembly binary has no RGBA presenter resources. On the AMD Ryzen 5 3600 Release host, the one-worker 128-triangle stress benchmark measured p50/p95 milliseconds at 320x200: indexed 12.43/13.74, dither 20.16/22.10, RGBA 16.94/18.22; at 640x400: 48.09/51.09, 67.74/73.27, 65.45/69.55; at 1280x800: 186.96/201.35, 269.26/276.81, 286.06/329.94. These synthetic measurements include raster and resolve work but exclude presentation, and are not P2/P5 predictions. The higher cost is why both modes remain opt-in.

## Acceptance gates

1. LegacyExact remains byte-identical in framebuffer and palette for deterministic captures across all eight scenes.
2. Every modern filter has a scalar reference and deterministic output across worker counts.
3. Texture dimensions, strides, wrap modes, palette epochs, and material transforms are covered by tests.
4. Quality gains are reported against high-sample references with objective aliasing, color, sharpness, and temporal-stability metrics.
5. Performance reports include p50/p95 frame time, coverage, filter mode and tap counts, mip-build time, and memory consumption at scales 1/2/4.
6. Enhanced fallback remains available if descriptor, cache, or worker setup fails. The exact renderer remains the default shipped path unless a separate compatibility decision changes it.
