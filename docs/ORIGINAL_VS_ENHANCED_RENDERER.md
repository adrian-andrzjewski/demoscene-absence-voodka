# Original and Enhanced Renderer: Source Comparison

**Audit date:** 2026-11-22

**Scope:** the archival DOS renderer and the Windows port's exact/fidelity path versus the tiled CPU backend in VOODKA_REFERENCE. “Exact” here means the legacy scene raster route in the port; the name alone does not establish byte-for-byte parity with DOS output across platform presentation. This is a source analysis with paired enhanced-input scene captures.

Historical runs below that include `--libxmp-audio` predate the 2026-11-28
audio cutover. The selector was removed; the current Reference host shares the
project-owned tracker with the exact product. See
[`AUDIO_ENGINE_IMPLEMENTATION.md`](AUDIO_ENGINE_IMPLEMENTATION.md).

## Conclusion

The enhanced renderer is a shared triangle raster backend around the existing scene code. It consolidates all six 3D scenes into one CPU rasterizer, adds subpixel coverage, palette-aware color filtering, camera-space clipping and perspective-correct UVs for all six 3D scene routes, and parallel tile execution. P2/P5 submit camera-space geometry through their world adapter. P1/P3/P4/P8 use a shared double-precision pose transform and camera-space input by default in VOODKA_REFERENCE; `--enhanced-transform=legacy` keeps their prior integer/fixed-point transform, `--enhanced-input=projected` keeps their earlier affine adapter, and `--renderer=exact` selects the legacy scene rasterizers.

It is not a full replacement geometry engine. P1/P3/P4/P8 now compute enhanced-path camera positions with double matrix coefficients and vertex math before camera projection; their original integer transforms and projected records still run for culling, sorting, scene logic, and exact recovery. The floating transform starts from signed 16-bit model positions and the scenes' existing integer angle units, so it removes Q15 coefficient and multiply/shift truncation but does not add source-coordinate or animation-angle precision. Authored UVs are promoted exactly from 8.8 to double; P4/P8 normal-derived UVs can be generated in double. P2/P5 still transform through the VR path's Q15 matrices. P1/P3/P4/P8 preserve painter order without per-pixel depth testing. P6/P7 do not use the geometry backend.

“Enhanced” also does not mean “faster” or “pixel-identical.” The reference default uses 2x supersampling and generally bilinear filtering; P3 keeps nearest sampling for its dual-index material arithmetic. These settings change pixels and multiply sample work. The exact route remains available, and the shipped VOODKA.exe stays assembly-only. The enhanced C++ sources are part of VOODKA_REFERENCE, which shares the NASM scene core with the shipped executable; it is not an independent port of the scenes.

## Runtime smoke

On 2026-11-22, launched port/bin/Release/VOODKA_REFERENCE.exe with
--renderer=enhanced --libxmp-audio. The process opened the titled demo window
and remained running on the last check. Its log reported renderer=enhanced,
SSAA2, scale 2, depth on, bilinear filtering, display-RGB working space,
indexed output, automatic workers, and the reference presenter. Startup also
reported enhanced mesh geometry for P1/P2/P3/P4/P5/P8 and indexed effects for
P6/P7.

The log advanced through P1's texture-mapped head and logo overlay into P2's
Reflective water scene at ModPos 0x0730. Audio loaded and the D3D11 reference
presenter initialized. This confirms the requested enhanced launch and
progression into P2; it is not a full-playthrough result, frame-time
measurement, or visual-quality review. The computer-use screenshot helper was
unavailable in this session, so the evidence is the window handle and runtime
log rather than an inspected screenshot.

After the camera-input default was enabled, a Release launch of
`VOODKA_REFERENCE.exe --renderer=enhanced --libxmp-audio --part 3 --auto-close-ms 2500`
omitted `--enhanced-input`. The log reported
`renderer=enhanced input=camera`, entered P3 at ModPos 0x0b40, and exited with
status 0. The focused renderer unit test, default camera-input P1/P3/P4/P8
scene smokes, and exact opt-out smoke passed 6/6.

Three full enhanced-default playbacks completed before the P1 matrix-sign fix.
After the fix, a fourth profiled run was resumed after a Space pause at ModPos
`0x3` and completed all eight scenes through ModPos `9992`; the final log
reported 8,605 geometry presentations, 8,735 compatibility presentations,
and zero enhanced fallbacks. It verifies full-sequence routing after the fix,
not complete image parity. The run's timing caveats, including the manual
pause, P3 pre-roll, and P4 palette-flash holds, are documented in
[`ENHANCED_RENDERER.md`](ENHANCED_RENDERER.md#validation-status).

## Pipeline comparison

| Stage | Original DOS / exact route | Enhanced reference route |
|---|---|---|
| Scene work | Scene-specific TASM/NASM transforms, visibility tests, face keys, ordering, UV generation, palette operations, and effect passes. | P1/P3/P4/P8 enhanced camera geometry uses a shared double-precision Euler transform, then a versioned double XYZ/UV submission. Their assembly transform still runs for scene visibility/order and exact fallback. P2/P5 submit world geometry after their existing Q15 transforms; P6/P7 remain indexed effects. |
| Projection and clipping | Projection is scene-specific, often integer division into integer screen coordinates. Visibility and raster bounds are handled by scene code and the mapper; there is no shared six-plane polygon clip before all triangle rasterization. | Camera-space input for P1/P2/P3/P4/P5/P8 gets six-plane near/far/left/right/top/bottom clipping and double-precision projection onto a 1/256-pixel grid. P1/P3/P4/P8 can select the prior integer transform with `--enhanced-transform=legacy`, or the earlier projected route with `--enhanced-input=projected`. |
| Triangle fill | Hand-written scanline/edge walkers split triangles into spans and step texture coordinates. P1 uses the shared tm_face; P3/P4/P8 have scene-local face routines. | A shared edge-function triangle setup uses 24.8 screen coordinates, winding normalization, and the top-left ownership rule. Triangles are binned into 16x16 tiles by default. |
| Pixel visibility | Painter ordering and per-scene visibility determine which indexed pixel is written. The triangle mapper has no per-pixel depth buffer. | Tile references preserve submission order. P1/P3/P4/P8 retain painter order and do not test depth per pixel. P2/P5 use inverse-depth tests, enabled by the reference executable's defaults. |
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

**P1/P3/P4/P8: floating camera transform by default, two compatibility controls.** The scene callbacks provide source vertices, per-frame Euler angles, and camera translation to the Demo.Reference transform helper. It computes object/camera matrices and transformed camera positions in double precision, then submits double XYZ and UV attributes through camera-input V2 before the legacy integer XY projection. Engine.Render.Geometry applies double-precision clipping with the explicit VOODKA projection policy and projects survivors onto the raster's 1/256-pixel grid. Rasterization interpolates reciprocal depth and UV-over-depth, then recovers perspective-correct texture coordinates. Scene visibility, painter order, and exact callbacks remain scene-owned; per-pixel depth testing is disabled for these four scenes. `--enhanced-transform=legacy` selects the previous integer/fixed-point scene transform while retaining camera-space clipping, and `--enhanced-input=projected` selects the earlier integer-screen, affine-UV adapter. `--renderer=exact` is a separate legacy raster route ([V2 camera ABI](../port/platform/enhanced_renderer.h#L255), [transform request](../port/platform/enhanced_renderer.h#L269), [Demo scene transform](../port/demo/voodka/reference/scene_geometry_policy.cpp#L57), [P4 transform submission](../port/demo/voodka/scenes/p4/processor_showcase_scene.asm), [shared clip/project path](../port/platform/enhanced_renderer.cpp#L4176)).

**P2/P5: camera-space world adapter.** These scenes pass camera-space vertices and UVs. Enhanced preparation clips polygons against six frustum planes, projects the survivors to 1/256-pixel coordinates, and stores q=1/depth, u*q, and v*q. During rasterization, UV is recovered as u=(u*q)/q and v=(v*q)/q ([prepareTriangle](../port/platform/enhanced_renderer.cpp#L3909), [Engine clip/project math](../port/engine/core/render/geometry_pipeline.cpp), [Demo projection policy](../port/demo/voodka/reference/scene_geometry_policy.cpp)). The P2/P5 assembly path prepares transformed vertices and outcodes, then submits camera-space triangles ([P2 draw](../port/demo/voodka/scenes/shared_vr/object_rasterizer.asm), [world frame route](../port/demo/voodka/scenes/shared_vr/vr_world_render_loop.asm)).

All six 3D routes share clip/project math but retain separate scene contracts and ordering. P1/P3/P4/P8 add a shared double transform before submission; their compatibility scene calculations still produce integer transforms and projected records for visibility, ordering, scene behavior, and exact fallback. P2/P5 still use integer/Q15 scene transforms. The new transform API consumes int16 model positions and existing integer angle units, and authored 8.8 UVs are promoted rather than reconstructed at higher source precision. Thus the enhanced camera route avoids screen-XY narrowing and transform-matrix truncation on P1/P3/P4/P8, but it has not replaced all scene math or removed legacy work.

### Floating transform behavior and the P1 matrix-sign regression

`--enhanced-transform=floating` is the reference default for P1/P3/P4/P8 when camera input is selected. The shared batch helper evaluates the existing 1024-unit Euler angles with double trigonometry, keeps matrix coefficients and vertex products in double, and applies the scene translation before V2 submission. `--enhanced-transform=legacy` preserves the former integer/fixed-point transform. If `--enhanced-input=projected` is selected, the transform option does not affect the projected compatibility input.

The source matrix convention is shared: both DOS `ENGINE.ASM` and P4's
`prep_rot1/2` compute the camera-Y-from-source-Z coefficient as
`cx*sy*sz - sx*cz` ([shared source matrix](../demoscene-absence-voodka-master/CODE/INC/ENGINE.ASM#L395),
[P4 matrix setup](../demoscene-absence-voodka-master/CODE/P4/P4.ASM#L944)).
The earlier floating helper used the opposite sign for P1/P3/P8 and selected
the source sign only for P4. In active poses, that reversed the source-Z
contribution to camera Y and visibly distorted the P1 head. The helper now
uses the source sign for all P1/P3/P4/P8 scenes, including normal-derived UV
transforms; the regression test checks all four scene IDs.

Enhanced P1 captures after the fix show the broad head/eye silhouette again at
ModPos `0x100` and `0x200` (presentation indices 330 and 778), rather than the
collapsed/thin shape seen before the correction. At `0x300` (index 1227),
geometry orientation is broadly aligned, but the exact and enhanced logos
differ (`SZUDI` versus `WARLOCK`). These captures share ModPos and presentation
index but are 10 VBL frames apart because recording replays ModPos, not VBL.
This leaves exact overlay-phase pairing open; the captures are visual
checkpoints, not synchronized pixel-parity evidence.

At a separate P4 floating/legacy checkpoint (ModPos `0x1000` / VBL 918), both
paths submit 565 input triangles and clip 179, with 420 floating-path raster
primitives versus 427 legacy-transform primitives. At sampled active vertices
at P4 entry, corrected double positions differ from retained legacy integer
camera positions by at most 2.966 source units. The [P4 floating/legacy capture
pair](camera-input-captures/README.md#p4-transform-regression-pair) makes that
comparison reviewable. This is checkpoint evidence, not full DOS-image parity.
P4 still uses painter-sorted opaque faces with per-pixel depth disabled.

The V1 profiles encode the corresponding legacy screen equations in a shared
positive-depth convention:

| Scene | Focal X/Y | Center X/Y | Positive view depth | UV input |
|---|---|---|---|---|
| P1 | `-zoomx`, `-zoomy` | `sh_x`, `sh_y` | `3600 - camera_z` | `attr0` |
| P3 | `-(zoom+32)`, `-zoom` | `sh_x`, `sh_y` | `6200 - camera_z` | `attr0` / `attr1` for `lgmap` / `map` |
| P4 | `192`, `160` | `160`, `100` | `camera_z + 7600` | `attr0` |
| P8 | `-(zoom+32)`, `zoom` | `160`, `100` | `7600 - camera_z` | `attr0` |

These values preserve each scene's existing sign and zoom conventions. Near
and far depth are currently 1 and 262144 source units for all four profiles;
side planes derive from the profile's focal length and image center.

### Paired projected-versus-camera captures

On 2026-11-22, each P1/P3/P4/P8 scene was captured once with
`--enhanced-input=projected` while recording a frame-by-frame ModPos timeline,
then again with `--enhanced-input=camera` replaying that timeline. Captures
used `VOODKA_NOAUDIO=1`, the enhanced renderer, and a 2500 ms auto-close.
Startup and record-window offsets differed, so comparisons use only rows with
the same `vbl_frame` and `modpos`. Each raw record has 64,000 indexed pixels
and a 768-byte palette.

| Scene | Paired frames | Frames with pixel changes | Indexed pixels changed | Mean absolute index delta | Camera clip/project time across pairs |
|---|---:|---:|---:|---:|---:|
| P1 | 50 | 49/50 | 32,975 / 3,200,000 (1.0%) | 0.5023 | 9.76 ms |
| P3 | 163 | 163/163 | 4,351,983 / 10,432,000 (41.7%) | 10.7342 | 18.95 ms |
| P4 | 130 | 128/130 | 5,598,599 / 8,320,000 (67.3%) | 35.8061 | 26.33 ms |
| P8 | 175 | 171/175 | 4,450,491 / 11,200,000 (39.7%) | 8.7254 | 28.79 ms |

All matched palette records were identical. The measured clip/project stage
averaged approximately 0.12 to 0.20 ms per paired frame in these captures;
this does not represent full render cost or a controlled performance test.
Pixel percentages and index delta are exact indexed-buffer comparisons, not
perceptual quality scores. These pairs show that the camera path clips and
perspective-corrects the scene inputs, but do not establish parity against
original DOS captures or prove which visual change is preferred.
Representative paired samples are saved in
[`camera-input-captures/`](camera-input-captures/README.md). Clip/project
timings are instrumentation totals for these capture frames, not a controlled
performance benchmark.

### Rasterization and depth

The enhanced backend canonicalizes triangle winding, computes 64-bit edge equations and a top-left mask, clamps the raster bounds, and advances coverage and attribute planes incrementally across a tile. For each covered sample it performs the material lookup and, when enabled for that primitive, compares reciprocal depth. With q=1/z, a larger q is nearer. The generic triangle kernel is in [enhanced_renderer.cpp](../port/platform/enhanced_renderer.cpp#L6370); the fixed four-sample coverage kernel is at [coverage4](../port/platform/enhanced_renderer.cpp#L6040).

The backend bins primitives with count, prefix-sum, and scatter passes. The scatter writes primitive indices in ascending submission order, so each tile needs no extra painter sort ([tile bin build](../port/platform/enhanced_renderer.cpp#L4292), [tile execution](../port/platform/enhanced_renderer.cpp#L4645)). Workers own separate tiles and therefore do not race on pixel or depth writes. Parallelism is gated for small workloads; scale-4 frames may select 32-pixel tiles when the parallel-work threshold is met. The P2/P5 path also enables conservative coarse rejection when edge equations prove that every sample in a tile rectangle is outside.

This architecture can use multiple cores and skip empty or provably irrelevant tile work. It also adds setup, clipping, bin storage, synchronization, and per-sample buffers. Thin triangles and small workloads can pay that overhead without recovering it.

### Texture and color behavior

The legacy global texture choice is nearest or bilinear; the app defaults to bilinear. Scene profiles set P1/P4/P8 to inherit that choice and force P3 to nearest. P3 samples the two maps separately as raw indices, adds the bytes modulo 256, then resolves the result through the palette; filtering either input would change the legacy arithmetic ([P3 profile](../port/demo/voodka/reference/projected_scene_profile.cpp#L54)).

Enhanced materials can describe INDEX8 or RGB8 textures, row stride, dimensions, wrap mode, optional mip chains, and palette/index transforms. Nearest and bilinear operate on texture colors in compatibility, display-RGB, or linear-light space. For indexed output, the renderer resolves the working color to the nearest palette entry; it does not average palette indices. P4/P8 per-face palette offsets are represented in the material contract, and the scene’s transformed-normal UV generation is still owned by the scene code.

Trilinear, bounded anisotropic, and capped EWA filters, palette-aware generated mips, and a deterministic anisotropic work budget are implemented for the versioned V1 submit API. Those filters require mip data (generated or supplied); requests without it fall back to base-level bilinear. The command line only exposes global nearest/bilinear. Built-in P1/P3/P4/P8 profiles inherit nearest/bilinear, the projected adapter maps non-nearest sampler requests to bilinear, and P2/P5 still use the legacy texture descriptor. Therefore the advanced samplers are renderer capabilities, not current scene defaults ([sampler contract](../port/platform/enhanced_renderer.h#L277), [projected sampler mapping](../port/platform/enhanced_renderer.cpp#L4090)).

The enhanced output defaults to 8-bit indexed pixels. Optional ordered dithering uses an 8x8 screen-anchored Bayer pattern; optional RGBA8 keeps truecolor through presentation. Both need extra working-color storage and are reference-only choices. FXAA is another opt-in spatial filter and forces RGBA output. These options can alter 2D compatibility output as presentation choices, but they do not replace the P6/P7 effect kernels.

### Anti-aliasing and visual accuracy

The default reference configuration rasterizes at scale 2 (640x400 internal samples for a 320x200 frame), resolves to the logical target, and then uses point sampling for window enlargement. This improves geometric edge coverage and can smooth texture sampling, but it is not a native 640x400 final image. On P1/P3/P4/P8, floating camera input avoids transform-matrix and integer-pixel XY narrowing before clipping/projection; source positions and animation angles still have integer precision, and authored UV inputs still originate in 8.8. P2/P5 still use their Q15 scene transforms. The optional projected adapter starts from integer screen coordinates.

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

These scene timings were collected before the shared floating transform became
the P1/P3/P4/P8 default. They do not include its per-frame matrix construction
and per-vertex double transform work, so they are not current floating-path
cost estimates. The transform adds computation alongside the retained integer
scene path; updated whole-scene timing and low-end CPU qualification remain
open.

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
| P1 — oko + szklo | Integer transform, culling, painter order, UV generation, logos and palette timing still run for scene decisions/recovery. | Shared double transform and camera-space raster by default; 256x200 texture, attr0 UVs, six-plane clip/project, perspective UV, painter order; `legacy` transform and `projected` input options. |
| P2 — swiatynia city | Scene/world transforms, visibility/sort records, water and picture/palette passes. | Camera-space shared raster; six-plane clipping, perspective UVs, inverse-depth testing by default, configured nearest/bilinear. |
| P3 — tunel + wygibasy | Integer transform, tunnel lookup, rolling-screen copy, face order, and two-map byte arithmetic still run for scene decisions/recovery. | Shared double transform and camera-space raster by default; attr1 samples map and attr0 samples lgmap; both UV lanes are perspective-correct, raw indices add modulo 256 with nearest sampling; `legacy` transform and `projected` input options. |
| P4 — processorek Nevosolek | Integer mesh transforms, visibility, depth-sort order, material/normal-derived UV production, logos and outro still run for scene decisions/recovery. | Shared double transform using the common source matrix sign, camera-space clipping/raster, four material profiles, per-face palette offsets, perspective UV and painter order; `legacy` transform and `projected` input options. |
| P5 — torus ustep village | World/camera transforms and scene scheduling; mirror bake, water polygon/ripple and palette passes. | Camera-space route like P2; six-plane clipping, perspective UVs, inverse-depth testing by default. |
| P6 — gratki | Indexed bump-map kernel and palette timing. | No 3D geometry migration; effect kernel remains indexed. Geometry AA modes do not change it. |
| P7 — gratki + woda | Indexed phase mixer, page swaps and water simulation. | No 3D geometry migration; effect kernel remains indexed. Geometry AA modes do not change it. |
| P8 — nad czerwonym lampa | Integer mesh transforms, painter sort, per-face material/UV setup, sun, flashes and outro still run for scene decisions/recovery. | Shared double transform and camera-space raster by default; two material profiles and per-face palette offsets, perspective UV and painter order; `legacy` transform and `projected` input options. |

The pass order is still scene-owned. A logo, water layer, flash, palette transition, or outro is not silently converted into a triangle material by the shared rasterizer. P6/P7 use the compatibility presentation path, while the six 3D scenes use enhanced geometry in the reference executable ([per-scene contracts](ENHANCED_RENDERER.md#per-scene-backend-and-fallback-capabilities), [P6/P7 compatibility profiles](../port/demo/voodka/reference/scene_indexed_compatibility_profile.cpp#L43)).

## How far this is from a state-of-the-art CPU renderer

The enhanced path modernizes triangle coverage, clipping and texture math in selected routes, but its product goal is still to run this 320x200 indexed demo with controlled image changes. Built-in materials keep scene-authored UVs, palette transforms and pass ordering; there is no shared general-purpose lighting/material pipeline connected to every scene, no temporal history, and no high-resolution final render path. The current scene timings also do not establish competitive performance against other CPU renderers, and lower-end CPU qualification remains open. Reaching a broader state-of-the-art goal first needs a defined image and workload target; the checklist below prioritizes the missing foundations and measurable gates without treating optional effects as proof of overall quality.

## Feature status: active, optional, and missing

| Status | Features |
|---|---|
| Implemented and active by default in VOODKA_REFERENCE | Shared tiled raster and camera-space clipping/projection for P1/P2/P3/P4/P5/P8; shared double scene transforms and double camera XYZ/UV input for P1/P3/P4/P8; perspective-correct UVs; SSAA2; bilinear inherited filter except P3 nearest; display-RGB working space; indexed output; automatic worker selection; inverse depth and coarse tile rejection on P2/P5. |
| Implemented but opt-in | Legacy P1/P3/P4/P8 integer transform (`--enhanced-transform=legacy`); projected P1/P3/P4/P8 compatibility input; exact renderer (`--renderer=exact`); scale 1/3/4; SSAA4; coverage4; adaptive refinement and budget; FXAA; ordered dither; RGBA output; linear-light or compatibility color; nearest global filtering; advanced V1 mip filters; explicit SIMD filter/perspective backends in test/benchmark builds. There is no named `--aa=ssaa3`, but `--enhanced-scale=3` is accepted when `--aa` is omitted. |
| Partially implemented / not connected to authored scenes | P1/P3/P4/P8 double transforms still start with int16 model positions and discrete integer angle units; source-authored UVs are promoted from 8.8, and these scenes retain painter order without per-pixel depth tests. P2/P5 still use Q15 position transforms. V1 advanced samplers and mips are not requested by built-in profiles. P2/P5 still enter through the legacy texture descriptor rather than loader-provided V1 dimensions/mips. |
| Deferred or not implemented | Shared double source transform of P2/P5 meshes and a single all-scene transform interface; explicit homogeneous matrix/W pipeline; P1/P3/P4/P8 per-pixel depth policy; original-DOS visual acceptance; lower-end modern CPU qualification. TAA remains deferred because the scenes do not supply motion vectors, stable surface IDs, disocclusion data, or complete history-reset triggers. |

The code and current project docs explicitly leave lower-end CPU qualification open and identify P2/P5 loader-provided texture dimensions as follow-up work. The additional items in the checklist below are engineering recommendations from this comparison, not claims about an already approved project schedule.

## Actionable remaining-work checklist

1. [ ] **Close the runtime performance gate.** Capture full-timeline p50/p95 render and end-to-end frame intervals with the default workers on a declared lower-end modern x64 CPU. Record scene, AA mode, filter, output mode, worker count, missed 70 Hz retraces, memory high-water, and fallback counts. Promotion gate: no missed retraces on the chosen host and no unreported scene whose p95 exceeds 14.29 ms.
2. [x] **Preserve floating precision through P1/P3/P4/P8 submission.** The shared transform helper computes double camera positions with the common source matrix convention and normal-derived UVs where requested. Camera V2 carries double XYZ/UV values into six-plane clipping, projection, and perspective-correct interpolation. The legacy integer transform, projected input, and exact renderer remain available. Authored positions/angles and 8.8 UV sources still limit source precision.
3. [ ] **Extend the double transform to P2/P5.** Convert source V3D positions and scene poses before Q15 truncation; carry torus deformation in double. Preserve world order, scene timing, water/mirror passes, and the current depth policy. Validate paired frames at near/far/side crossings and through scene transitions.
4. [ ] **Validate the intended image against original DOS captures.** Review near/side clipping and perspective UV changes for each scene against original reference frames across representative camera states, transitions, and overlays. The P1 silhouette checkpoints and P4 floating/legacy pair cover targeted regressions only; they do not establish whole-scene DOS visual parity. Add deterministic VBL-synchronized capture replay before drawing conclusions about P1's ModPos `0x300` logo phase.
5. [ ] **Finish built-in material metadata.** Migrate P2/P5 from the legacy assumed 256x256 descriptor to loader-provided dimensions, stride, format, palette identity, wrap, and mip chain. Add per-material filter selection to the authored scene profiles. Keep P3 dual-map addition nearest and modulo-256; do not filter palette indices before this operation.
5. [ ] **Extend visibility/depth only with explicit scene data.** Define equal-depth ties and the interaction of per-pixel depth with logos, water, sun overlays, painter-sorted transparent faces, and palette passes before enabling depth in P1/P3/P4/P8. Acceptance requires shared-edge, near-plane, intersecting-geometry, overlay-order, and exact-fallback captures.
6. [ ] **Optimize measured hot loops before changing defaults.** Profile raster coverage, depth, texture sampling, palette resolve, binning, and worker scheduling independently. Any SIMD path should vectorize measured hot work, retain a scalar oracle, and show repeatable checksum-identical improvement across worker counts. Current SIMD color/perspective candidates do not win consistently on the recorded host.
7. [ ] **Set AA defaults using both image and frame-time gates.** Keep the geometric quality target at boundary coverage MAE <= 0.05 and test texture detail, thin features, palette edges, and scene transitions. Before promoting a mode, require at least 20% p50 improvement over SSAA2 on representative scenes, no scene p95 regression above 5%, and no missed 70 Hz retraces. Coverage4 currently misses the 0.05 quality target; adaptive meets it but is too slow in recorded scene profiles.


## Source map

- Original shared triangle mapper: [TXTR.ASM](../demoscene-absence-voodka-master/CODE/INC/TXTR.ASM#L79); original perspective helper: [PERSP.PM](../demoscene-absence-voodka-master/CODE/INC/PERSP.PM#L10).
- Original object transforms and radix sort: [ENGINE.ASM](../demoscene-absence-voodka-master/CODE/INC/ENGINE.ASM#L332), [sort setup and passes](../demoscene-absence-voodka-master/CODE/INC/ENGINE.ASM#L584).
- Enhanced geometry API and scene material profiles: [enhanced_renderer.h](../port/platform/enhanced_renderer.h#L192), [projected_scene_profile.cpp](../port/demo/voodka/reference/projected_scene_profile.cpp#L41).
- Enhanced clipping and projection: [Engine geometry pipeline](../port/engine/core/render/geometry_pipeline.cpp) with [Demo.Reference scene policy](../port/demo/voodka/reference/scene_geometry_policy.cpp#L57); triangle setup, tile bins, and raster remain in [enhanced_renderer.cpp](../port/platform/enhanced_renderer.cpp#L3909) ([tile binning](../port/platform/enhanced_renderer.cpp#L4292), [tile raster](../port/platform/enhanced_renderer.cpp#L4645)).
- Current route, option and validation details: [ENHANCED_RENDERER.md](ENHANCED_RENDERER.md), [SOFTWARE_ANTIALIASING_ARCHITECTURE.md](SOFTWARE_ANTIALIASING_ARCHITECTURE.md), [GEOMETRY_PROCESSING_BASELINE.md](GEOMETRY_PROCESSING_BASELINE.md), [TEXTURE_FILTERING_ARCHITECTURE.md](TEXTURE_FILTERING_ARCHITECTURE.md).
