# Original and Enhanced Renderer: Source Comparison

**Audit date:** 2026-11-22

**Scope:** the archival DOS renderer and the Windows port's exact/fidelity path versus the optional tiled CPU backend in VOODKA_REFERENCE. “Exact” here means the legacy scene raster route in the port; the name alone does not establish byte-for-byte parity with DOS output across platform presentation. This is a source analysis; no implementation files were changed.

## Conclusion

The enhanced renderer is a new triangle raster backend around the existing scene code. It consolidates the six 3D scenes into one CPU rasterizer, adds subpixel coverage, palette-aware color filtering, optional depth, camera-space clipping and perspective-correct UVs for P2/P5, and parallel tile execution. It is a real image-quality improvement where those features apply, especially for triangle edges and P2/P5 texture projection.

It is not a full replacement geometry engine. Scene transforms, projection, culling, face sorting, UV creation, indexed effects, and many overlays still come from the original-style assembly scenes. Four of the six 3D scenes submit integer screen-space triangles, so their new raster pass cannot recover camera depth, perspective-correct UVs, or subpixel transform precision that was discarded before submission. P6/P7 do not use the geometry backend.

“Enhanced” also does not mean “faster” or “pixel-identical.” The default reference mode uses 2x supersampling and bilinear filtering, which changes pixels and multiplies sample work. The exact route remains available, and the shipped VOODKA.exe stays assembly-only. The enhanced C++ sources are part of VOODKA_REFERENCE, which shares the NASM scene core with the shipped executable; it is not an independent port of the scenes.

## Pipeline comparison

| Stage | Original DOS / exact route | Enhanced reference route |
|---|---|---|
| Scene work | Scene-specific TASM/NASM transforms, visibility tests, face keys, ordering, UV generation, palette operations, and effect passes. | The same scene code still owns most of those jobs. P1/P3/P4/P8 submit projected triangles; P2/P5 submit camera-space world triangles. |
| Projection and clipping | Projection is scene-specific, often integer division into integer screen coordinates. Visibility and raster bounds are handled by scene code and the mapper; there is no shared six-plane polygon clip before all triangle rasterization. | P2/P5 camera-space input gets six-plane near/far/left/right/top/bottom clipping, projection, and viewport bounds. Projected P1/P3/P4/P8 input only gets raster-bound clipping; it is not sent back through camera-space clipping. |
| Triangle fill | Hand-written scanline/edge walkers split triangles into spans and step texture coordinates. P1 uses the shared tm_face; P3/P4/P8 have scene-local face routines. | A shared edge-function triangle setup uses 24.8 screen coordinates, winding normalization, and the top-left ownership rule. Triangles are binned into 16x16 tiles by default. |
| Pixel visibility | Painter ordering and per-scene visibility determine which indexed pixel is written. The triangle mapper has no per-pixel depth buffer. | Tile references preserve submission order. Projected scenes disable depth and remain painter ordered. P2/P5 use optional inverse-depth tests, enabled by the reference executable’s defaults. |
| Texture sampling | One 8-bit texture index is fetched at the interpolated nearest texel. P3’s special mapper adds two raw map indices. | Nearest and bilinear are available to built-in materials. Samples are interpreted through the VGA palette and resolved in the selected color space. More filters exist in the V1 API but are not wired into built-in scene materials. |
| Output | 320x200 indexed framebuffer and VGA palette; the Windows presenter enlarges the image with point sampling. | Raster at an internal scale of 1–4, resolve to the same logical 320x200 output, then present. Indexed remains default; ordered-dither and RGBA8 are optional. The window enlargement remains point sampled. |
| Parallel work | Serial scene and face loops. | Disjoint tiles can run on up to eight workers. A tile owns its color and depth writes; command order is retained within that tile. |

The shipped target is kept separate in [platform/CMakeLists.txt](../port/platform/CMakeLists.txt#L47): VOODKA’s platform source list contains assembly, while VOODKA_REFERENCE adds enhanced_renderer.cpp, geometry math, the AA filter, and AVX2 code in the reference source list. The command parser selects enhanced by default for VOODKA_REFERENCE and accepts exact as an opt-out ([app.cpp](../port/platform/app.cpp#L435)).

## What the original renderer does

### Architecture and geometry

The DOS renderer is not one uniform graphics pipeline. Scenes prepare their own transformed/projected vertices, decide visibility and drawing order, then call either the shared triangle mapper or a local face routine. For example, P1 projects with its p_calc routine and calls tm_face ([P1.ASM](../demoscene-absence-voodka-master/CODE/P1/P1.ASM#L559), [P1 face submission](../demoscene-absence-voodka-master/CODE/P1/P1.ASM#L648)). P3 has its own face routine and two-map material arithmetic ([P3.ASM](../demoscene-absence-voodka-master/CODE/P3/P3.ASM#L642), [P3 face](../demoscene-absence-voodka-master/CODE/P3/P3.ASM#L777)); P4 and P8 also contain local face walkers ([P4.ASM](../demoscene-absence-voodka-master/CODE/P4/P4.ASM#L1487), [P8.ASM](../demoscene-absence-voodka-master/CODE/P8/P8.ASM#L1573)).

Projection is usually performed on vertices before triangle rasterization. The shared persp helper divides each coordinate by a depth-plus-offset denominator and adds the 160,100 screen center; it uses integer IDIV and only adjusts an exactly zero denominator, rather than clipping a triangle against a near plane first ([PERSP.PM](../demoscene-absence-voodka-master/CODE/INC/PERSP.PM#L10)). Other scenes use their own zoom and depth constants. The output positions are integer screen coordinates, so the rasterizer cannot represent the original model’s fractional-pixel position.

Depth visibility is primarily a scene-level problem. Scene code removes backfaces or invisible objects and sorts face/object keys before drawing. The engine sort is a four-pass, 4-bit radix sort ([ENGINE.ASM](../demoscene-absence-voodka-master/CODE/INC/ENGINE.ASM#L584), [sort loop](../demoscene-absence-voodka-master/CODE/INC/ENGINE.ASM#L599)). The raster path then writes pixels in that chosen order; it does not test a depth value at each pixel.

### Triangle pixels and textures

The shared tm_face routine sorts a triangle’s vertices by Y, computes edge and texture-coordinate increments, walks the two triangle halves as scanlines, clips spans to the 320x200 target, and fetches one byte per covered pixel through the texture selector ([TXTR.ASM](../demoscene-absence-voodka-master/CODE/INC/TXTR.ASM#L79), [scanline work](../demoscene-absence-voodka-master/CODE/INC/TXTR.ASM#L252), [indexed fetch](../demoscene-absence-voodka-master/CODE/INC/TXTR.ASM#L295)). UVs are linearly stepped across screen-space edges and spans. There is no per-pixel reciprocal-depth recovery or texture footprint selection.

That common mapper is only a baseline: P3/P4/P8 have related scene-local scanline implementations because their materials need different texture/index rules. This makes the original compact and compatible with the authored palette effects, but means coverage and fill details can differ between scenes.

## What the enhanced renderer changes

### Two geometry contracts, not one

**P1/P3/P4/P8: projected-triangle adapter.** These scenes still transform, cull, order, and project in NASM. The adapter receives integer screen X/Y plus unsigned 8.8 UV attributes. It promotes those integer coordinates to the enhanced subpixel grid, assigns constant reciprocal depth, disables depth tests, and keeps affine screen-space UV interpolation and painter ordering ([prepareProjectedTriangle](../port/platform/enhanced_renderer.cpp#L4061), [scene material profiles](../port/platform/projected_scene_profile.cpp#L41)). This replaces the pixel filler, not the scene’s geometry pipeline.

**P2/P5: camera-space world adapter.** These scenes pass camera-space vertices and UVs. Enhanced preparation clips polygons against six frustum planes, projects the survivors to 1/256-pixel coordinates, and stores q=1/depth, u*q, and v*q. During rasterization, UV is recovered as u=(u*q)/q and v=(v*q)/q ([prepareTriangle](../port/platform/enhanced_renderer.cpp#L3909), [clip/project math](../port/platform/enhanced_geometry_math.cpp#L10), [projection](../port/platform/enhanced_geometry_math.cpp#L52)). The P2/P5 assembly path prepares transformed vertices and outcodes, then submits camera-space triangles ([P2 draw](../port/core/engine/p2draw.asm#L343), [world frame route](../port/core/engine/p2loop.asm#L148)).

This is the key geometry distinction: only P2/P5 gain the shared camera clip and perspective-correct interpolation. The other four 3D scenes retain affine UVs and integer screen positions even though the raster core itself supports higher precision.

### Rasterization and depth

The enhanced backend canonicalizes triangle winding, computes 64-bit edge equations and a top-left mask, clamps the raster bounds, and advances coverage and attribute planes incrementally across a tile. For each covered sample it performs the material lookup and, when enabled for that primitive, compares reciprocal depth. With q=1/z, a larger q is nearer. The generic triangle kernel is in [enhanced_renderer.cpp](../port/platform/enhanced_renderer.cpp#L6370); the fixed four-sample coverage kernel is at [coverage4](../port/platform/enhanced_renderer.cpp#L6040).

The backend bins primitives with count, prefix-sum, and scatter passes. The scatter writes primitive indices in ascending submission order, so each tile needs no extra painter sort ([tile bin build](../port/platform/enhanced_renderer.cpp#L4292), [tile execution](../port/platform/enhanced_renderer.cpp#L4645)). Workers own separate tiles and therefore do not race on pixel or depth writes. Parallelism is gated for small workloads; scale-4 frames may select 32-pixel tiles when the parallel-work threshold is met. The P2/P5 path also enables conservative coarse rejection when edge equations prove that every sample in a tile rectangle is outside.

This architecture can use multiple cores and skip empty or provably irrelevant tile work. It also adds setup, clipping, bin storage, synchronization, and per-sample buffers. Thin triangles and small workloads can pay that overhead without recovering it.

### Texture and color behavior

The legacy global texture choice is nearest or bilinear; the app defaults to bilinear. Scene profiles set P1/P4/P8 to inherit that choice and force P3 to nearest. P3 samples the two maps separately as raw indices, adds the bytes modulo 256, then resolves the result through the palette; filtering either input would change the legacy arithmetic ([P3 profile](../port/platform/projected_scene_profile.cpp#L54)).

Enhanced materials can describe INDEX8 or RGB8 textures, row stride, dimensions, wrap mode, optional mip chains, and palette/index transforms. Nearest and bilinear operate on texture colors in compatibility, display-RGB, or linear-light space. For indexed output, the renderer resolves the working color to the nearest palette entry; it does not average palette indices. P4/P8 per-face palette offsets are represented in the material contract, and the scene’s transformed-normal UV generation is still owned by the scene code.

Trilinear, bounded anisotropic, and capped EWA filters, palette-aware generated mips, and a deterministic anisotropic work budget are implemented for the versioned V1 submit API. Those filters require mip data (generated or supplied); requests without it fall back to base-level bilinear. The command line only exposes global nearest/bilinear. Built-in P1/P3/P4/P8 profiles inherit nearest/bilinear, the projected adapter maps non-nearest sampler requests to bilinear, and P2/P5 still use the legacy texture descriptor. Therefore the advanced samplers are renderer capabilities, not current scene defaults ([sampler contract](../port/platform/enhanced_renderer.h#L277), [projected sampler mapping](../port/platform/enhanced_renderer.cpp#L4090)).

The enhanced output defaults to 8-bit indexed pixels. Optional ordered dithering uses an 8x8 screen-anchored Bayer pattern; optional RGBA8 keeps truecolor through presentation. Both need extra working-color storage and are reference-only choices. FXAA is another opt-in spatial filter and forces RGBA output. These options can alter 2D compatibility output as presentation choices, but they do not replace the P6/P7 effect kernels.

### Anti-aliasing and visual accuracy

The default reference configuration rasterizes at scale 2 (640x400 internal samples for a 320x200 frame), resolves to the logical target, and then uses point sampling for window enlargement. This improves geometric edge coverage and can smooth texture sampling, but it is not a native 640x400 final image. It cannot restore subpixel geometry lost by the projected adapters.

Implemented geometry modes are:

| Mode | What it does | Status |
|---|---|---|
| none | One sample at scale 1. | Available; choose with --aa=none. |
| SSAA2 | Uniform 2x2 grid per logical pixel; default scale. | Active by default in VOODKA_REFERENCE. |
| SSAA4 | Uniform 4x4 grid per logical pixel. | Implemented, opt-in; sample work is approximately 16x scale 1. |
| coverage4 | Four fixed rotated-grid coverage samples, with boundary/material-aware shading. | Implemented, opt-in. |
| adaptive | Four coverage samples plus a budgeted 16x16 refinement on selected pixels. | Implemented, opt-in/offline quality mode. |
| FXAA | Stateless direction-aware pass over the resolved 320x200 RGBA image. | Implemented, opt-in; no temporal history. |

The corrected geometry oracle reports mean boundary coverage error of 0.100978 for SSAA2, 0.072370 for coverage4, 0.047397 for SSAA4, and 0.026138 for adaptive. The 0.05 target is met by SSAA4 and adaptive, but adaptive’s synthetic p95 is 70.65 ms versus 56.44 ms for SSAA2 on the recorded Ryzen 5 3600 workload. These are controlled geometry fixtures, not a whole-demo visual score. Coverage4 improved the oracle over SSAA2 but remains above the 0.05 target.

The newer fill rule gives shared triangle edges explicit single-sample ownership; the original scanline walkers do not share this common coverage contract. The enhanced output is still palette-limited by default, and bilinear filtering/SSAA can change intentional pixel-art edges and indexed colors. Use exact mode when the legacy image is the requirement.

### Performance and trade-offs

Raster complexity changes from per-scene scanline/span work to triangle setup plus tile references, candidate-sample coverage, shading, and resolve. If internal scale is s, uniform supersampling can visit about s² sample positions for each logical pixel. At scale 2 that is four positions; at scale 4 it is sixteen. Binning allows parallel work but also duplicates a triangle reference for every overlapped tile.

Existing one-worker SSAA2 geometry measurements on a Ryzen 5 3600 Release build were:

| Scene | p50 / p95 geometry time |
|---|---:|
| P1 | 20.96 / 25.86 ms |
| P2 | 57.84 / 72.40 ms |
| P3 | 8.82 / 11.70 ms |
| P4 | 48.00 / 54.99 ms |
| P5 | 24.01 / 52.73 ms |
| P8 | 39.84 / 46.19 ms |

These timings include scene geometry stages, enhanced setup/raster/resolve, and use one raster worker; they exclude presentation and VBL pacing. Five of six p50 values exceed the 14.29 ms 70 Hz frame budget. The runtime default uses automatic workers (up to eight), so single-worker results are not a prediction of the default playback rate; they do show that the quality settings are computationally expensive and need host-specific qualification.

Some optimization gains are demonstrated. P2/P5 coarse tile rejection reduced measured raster time by 3.52% and 5.76%, with paired intervals excluding zero, and is enabled for those camera-space frames. Conversely, the SSE2/AVX2 color and paired-perspective kernels do not win consistently on the recorded host. The automatic backend remains scalar; texture reads and palette lookup are scalar as well. SIMD code exists, but it is not an active whole-renderer acceleration. Lower-end CPU qualification is still open ([geometry baseline](GEOMETRY_PROCESSING_BASELINE.md#L554), [AA status](SOFTWARE_ANTIALIASING_ARCHITECTURE.md#adaptive-refinement)).

Enhanced frames use bounded private storage, with a 96 MiB renderer-owned frame cap, command/primitive/tile-reference caps, and exact replay paths when setup or rasterization fails. This is more memory than the original 320x200 indexed scanline path. Caller-owned texture buffers are outside the renderer cap.

## Scene compatibility

| Scene | Original-style work retained | Enhanced route and active changes |
|---|---|---|
| P1 — oko + szklo | Transform, culling, painter order, UV generation, logos and palette timing. | Projected shared raster; 256x200 texture, attr0 UVs, inherited nearest/bilinear, affine UVs, no depth. |
| P2 — swiatynia city | Scene/world transforms, visibility/sort records, water and picture/palette passes. | Camera-space shared raster; six-plane clipping, perspective UVs, inverse-depth testing by default, configured nearest/bilinear. |
| P3 — tunel + wygibasy | Tunnel lookup, rolling-screen copy, face order, and two-map byte arithmetic. | Projected shared raster; attr1 samples map and attr0 samples lgmap; raw indices add modulo 256 with nearest sampling; no depth or perspective UV. |
| P4 — processorek Nevosolek | Mesh transforms, visibility, depth-sort order, material/normal-derived UV production, logos and outro. | Projected shared raster; four material profiles and per-face palette offsets; affine UVs and painter order, no depth. |
| P5 — torus ustep village | World/camera transforms and scene scheduling; mirror bake, water polygon/ripple and palette passes. | Camera-space route like P2; six-plane clipping, perspective UVs, inverse-depth testing by default. |
| P6 — gratki | Indexed bump-map kernel and palette timing. | No 3D geometry migration; effect kernel remains indexed. Geometry AA modes do not change it. |
| P7 — gratki + woda | Indexed phase mixer, page swaps and water simulation. | No 3D geometry migration; effect kernel remains indexed. Geometry AA modes do not change it. |
| P8 — nad czerwonym lampa | Mesh transforms, painter sort, per-face material/UV setup, sun, flashes and outro. | Projected shared raster; two material profiles and per-face palette offsets; affine UVs and painter order, no depth. |

The pass order is still scene-owned. A logo, water layer, flash, palette transition, or outro is not silently converted into a triangle material by the shared rasterizer. P6/P7 use the compatibility presentation path, while the six 3D scenes use enhanced geometry in the reference executable ([per-scene contracts](ENHANCED_RENDERER.md#per-scene-backend-and-fallback-capabilities), [P6/P7 compatibility profiles](../port/platform/scene_indexed_compatibility_profile.cpp#L43)).

## How far this is from a state-of-the-art CPU renderer

The enhanced path modernizes triangle coverage, clipping and texture math in selected routes, but its product goal is still to run this 320x200 indexed demo with controlled image changes. Built-in materials keep scene-authored UVs, palette transforms and pass ordering; there is no shared general-purpose lighting/material pipeline connected to every scene, no temporal history, and no high-resolution final render path. The current scene timings also do not establish competitive performance against other CPU renderers, and lower-end CPU qualification remains open. Reaching a broader state-of-the-art goal first needs a defined image and workload target; the checklist below prioritizes the missing foundations and measurable gates without treating optional effects as proof of overall quality.

## Feature status: active, optional, and missing

| Status | Features |
|---|---|
| Implemented and active by default in VOODKA_REFERENCE | Shared tiled raster for P1/P2/P3/P4/P5/P8; SSAA2; bilinear inherited texture filter except P3 nearest; display-RGB working space; indexed output; automatic worker selection; inverse depth on P2/P5; conservative coarse tile rejection on P2/P5. |
| Implemented but opt-in | Exact-vs-enhanced selection; scale 1/3/4; SSAA4; coverage4; adaptive refinement and budget; FXAA; ordered dither; RGBA output; linear-light or compatibility color; nearest global filtering; advanced V1 mip filters; explicit SIMD filter/perspective backends in test/benchmark builds. There is no named --aa=ssaa3 option, but --enhanced-scale=3 is accepted when --aa is omitted. |
| Partially implemented / not connected to authored scenes | Camera-space clipping, perspective UVs, and depth are only used by P2/P5. V1 advanced samplers and mips are implemented but built-in scene profiles do not request them. P1/P3/P4/P8 have only integer projected vertices and affine UVs. P2/P5 still enter through the legacy texture descriptor rather than loader-provided V1 dimensions/mips. |
| Deferred or not implemented | TAA is deferred because the scenes do not supply motion vectors, stable surface IDs, disocclusion data, or complete history-reset triggers. No all-scene camera-space geometry contract, universally active SIMD raster kernel, or lower-end modern CPU qualification is present. |

The code and current project docs explicitly leave lower-end CPU qualification open and identify P2/P5 loader-provided texture dimensions as follow-up work. The additional items in the checklist below are engineering recommendations from this comparison, not claims about an already approved project schedule.

## Actionable remaining-work checklist

1. [ ] **Close the runtime performance gate.** Capture full-timeline p50/p95 render and end-to-end frame intervals with the default workers on a declared lower-end modern x64 CPU. Record scene, AA mode, filter, output mode, worker count, missed 70 Hz retraces, memory high-water, and fallback counts. Promotion gate: no missed retraces on the chosen host and no unreported scene whose p95 exceeds 14.29 ms.
2. [ ] **Preserve source precision through scene submission.** For P1/P3/P4/P8, make a camera-space or high-precision projected input contract available before the current integer screen-coordinate narrowing. Add common near/far/side clipping and perspective attributes where the scene has source depth/UV data. Keep the current exact and projected adapters as compatibility routes until paired scene captures establish the intended image change.
3. [ ] **Finish built-in material metadata.** Migrate P2/P5 from the legacy assumed 256x256 descriptor to loader-provided dimensions, stride, format, palette identity, wrap, and mip chain. Add per-material filter selection to the authored scene profiles. Keep P3 dual-map addition nearest and modulo-256; do not filter palette indices before this operation.
4. [ ] **Extend visibility/depth only with explicit scene data.** Supply depth for projected scenes if their transformed geometry can provide it, then define equal-depth ties and the interaction with logos, water, sun overlays, painter-sorted transparent faces, and palette passes. Acceptance requires shared-edge, near-plane, intersecting-geometry, overlay-order, and exact-fallback captures.
5. [ ] **Optimize measured hot loops before changing defaults.** Profile raster coverage, depth, texture sampling, palette resolve, binning, and worker scheduling independently. Any SIMD path should vectorize work that measurements show dominates, retain a scalar oracle, and show repeatable checksum-identical improvement in representative scenes across worker counts. Current SIMD color/perspective candidates do not meet that gate.
6. [ ] **Set AA defaults using both image and frame-time gates.** Keep the geometric quality target at boundary coverage MAE <= 0.05 and test texture detail, thin features, palette edges, and scene transitions. Before promoting a mode, require at least 20% p50 improvement over SSAA2 on representative scenes, no scene p95 regression above 5%, and no missed 70 Hz retraces. Coverage4 currently misses the 0.05 quality target; adaptive meets it but is too slow in recorded scene profiles.


## Source map

- Original shared triangle mapper: [TXTR.ASM](../demoscene-absence-voodka-master/CODE/INC/TXTR.ASM#L79); original perspective helper: [PERSP.PM](../demoscene-absence-voodka-master/CODE/INC/PERSP.PM#L10).
- Original object transforms and radix sort: [ENGINE.ASM](../demoscene-absence-voodka-master/CODE/INC/ENGINE.ASM#L332), [sort setup and passes](../demoscene-absence-voodka-master/CODE/INC/ENGINE.ASM#L584).
- Enhanced geometry API and scene material profiles: [enhanced_renderer.h](../port/platform/enhanced_renderer.h#L192), [projected_scene_profile.cpp](../port/platform/projected_scene_profile.cpp#L41).
- Enhanced clipping, setup, tile bins, and raster: [enhanced_geometry_math.cpp](../port/platform/enhanced_geometry_math.cpp#L10), [enhanced_renderer.cpp](../port/platform/enhanced_renderer.cpp#L3909), [tile binning](../port/platform/enhanced_renderer.cpp#L4292), [tile raster](../port/platform/enhanced_renderer.cpp#L4645).
- Current route, option and validation details: [ENHANCED_RENDERER.md](ENHANCED_RENDERER.md), [SOFTWARE_ANTIALIASING_ARCHITECTURE.md](SOFTWARE_ANTIALIASING_ARCHITECTURE.md), [GEOMETRY_PROCESSING_BASELINE.md](GEOMETRY_PROCESSING_BASELINE.md), [TEXTURE_FILTERING_ARCHITECTURE.md](TEXTURE_FILTERING_ARCHITECTURE.md).
