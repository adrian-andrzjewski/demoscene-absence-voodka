# CPU Software Renderer Modernization Assessment and SIMD Results

## Scope and recommendation

This document records the architecture assessment of the original DOS renderer and its x64 port, plus the first implemented and measured AVX2 slice. Keep the original indexed-color renderer as the behavioral reference and any enhanced software-rendering backend separate. Geometry and rasterization stay on the CPU; D3D11 remains the presentation path.

> **Current routing update (2026-11-22):** this assessment predates the
> all-scene enhanced default. `VOODKA_REFERENCE.exe` now routes P1/P2/P3/P4/P5/P8
> geometry through the shared tiled renderer by default; P2/P5 use the VR-world
> adapter after their Q15 transforms, while P1/P3/P4/P8 use the shared double
> Euler transform and camera-space input by default. Their original integer
> transforms still run for scene logic and exact recovery. Use
> `--enhanced-transform=legacy` to select that prior transform or
> `--enhanced-input=projected` to select their previous affine adapter. P6/P7
> remain indexed effects. The exact path and shipped `VOODKA.exe` remain
> fidelity routes.
> See [`ENHANCED_RENDERER.md`](ENHANCED_RENDERER.md) for the current contract.

The renderer is a family of scene-specific kernels rather than one general engine. P2/P5 use the shared world renderer; P4/P8 use a face-centroid transform/sort path; P3, P6, and P7 have specialized tunnel, bump-map, and water kernels. Share asset decoding, frame setup, and explicit triangle/material records, but preserve specialized effects where their arithmetic defines the scene.

## Existing pipeline and constraints

### Geometry, projection, and ordering

The P2/P5 world loop packs world origins, calculates camera-space depth, sorts records far-to-near, then prepares and draws each visible instance. Preparation copies source vertices into a working array, rotates them, adds instance translation, subtracts camera position, and applies the camera matrix. Projection then performs two signed integer divisions per vertex. Faces are sorted again, projected vertices are tested against the near threshold, backfaces are rejected in screen space, and surviving triangles go to `tm_face`. See [`vr_world_render_loop.asm`](../port/demo/voodka/scenes/shared_vr/vr_world_render_loop.asm), [`vr_object_prepare.asm`](../port/demo/voodka/scenes/shared_vr/vr_object_prepare.asm#L37), the [Demo math adapter](../port/demo/voodka/scenes/shared_vr/engine_math_compat.asm#L117) and [Engine Q15 transform](../port/engine/core/math/xyz_transform_q15.asm), [`vr_project_vertices.asm`](../port/demo/voodka/scenes/shared_vr/vr_project_vertices.asm#L24), and [`object_rasterizer.asm`](../port/demo/voodka/scenes/shared_vr/object_rasterizer.asm).

The original matrices and much of the raster math use integer fixed point. The P4/P8 path uses Q15 sine-table matrices, culls/sorts face centers, and lazily projects shared vertices. Both paths use painter ordering, not a depth buffer. Painter order is part of the authored look, but fails for intersecting geometry and increases sort work as scene size grows. See [`ENGINE.ASM`](../demoscene-absence-voodka-master/CODE/INC/ENGINE.ASM#L332) and [`P4_P8_SCENES.md`](P4_P8_SCENES.md#L122).

### Rasterization, texture, and shading

The original `tm_face` is a two-sided scanline triangle mapper. It sorts vertices by Y, computes fixed-point edge and UV slopes, clips spans against the 320x200 surface, and writes indexed bytes directly. Texture coordinates are affine, 8.8 values with 256-wide wrapping; texels are opaque and unfiltered. The innermost loop performs dependent texture-index arithmetic, an indexed byte read, and a framebuffer byte write. P3 adds a second texture/light-map lookup per pixel; P6 computes a bump-map lookup from neighboring image samples. These kernels should not be forced into a single generalized shader. See [`TXTR.ASM`](../demoscene-absence-voodka-master/CODE/INC/TXTR.ASM#L79), [`ASSET_FORMATS.md`](ASSET_FORMATS.md#L163), [`tunnel_wiggles_scene.asm`](../port/demo/voodka/scenes/p3/tunnel_wiggles_scene.asm), and [`bump_mapped_face_scene.asm`](../port/demo/voodka/scenes/p6/bump_mapped_face_scene.asm).

The current production P4 helper uses the fixed-point scanline form: it calculates integer slopes during setup and advances packed 8.8 UV values with integer additions in the pixel loop. The current [`textured_triangle_rasterizer.asm`](../port/demo/voodka/scenes/p4/textured_triangle_rasterizer.asm) contains no per-pixel `divsd`; the earlier claim of a double divide in that loop was stale. Continue to profile setup and scanline work, and preserve the signed division, wrap, coverage, and palette-index semantics documented by the assembly source. See [`processor_showcase_scene.asm`](../port/demo/voodka/scenes/p4/processor_showcase_scene.asm), [`textured_triangle_rasterizer.asm`](../port/demo/voodka/scenes/p4/textured_triangle_rasterizer.asm), and [`P4_P8_SCENES.md`](P4_P8_SCENES.md#L148).

### Clipping, memory, and presentation

World visibility is primarily a camera-space depth test. P2/P5 do not use a full view frustum or z-buffer; `vk_draw_object` projects vertices before face checks, and a face is rejected when any vertex has z below 1 rather than being split at the near plane. Horizontal clipping in the scanline mapper advances texture state across off-screen spans. This preserves old behavior but can waste work for extreme projected coordinates. A modern path should clip triangles against near and screen planes before raster setup.

Renderer scratch is held in module globals (`x_1..p_3`, sort state, selectors, and per-object pointers). Calls mutate shared inputs, so the current raster path is not reentrant and cannot safely be called by workers. Geometry is mostly array-of-structures with 12-byte XYZ vertices; P2/P5 copy and transform each instance serially. The 64 MB arena and 320x200 indexed surfaces are appropriate for compatibility, but higher resolutions and depth buffers should use separate dynamically sized renderer storage.

The output path copies 64,000 bytes from backbuffer to framebuffer each frame and then presents an R8 indexed image with a 256-entry palette. At 70 frames/sec the explicit copy is about 4.5 MB/sec, so it is unlikely to be the primary limit at native resolution; presentation synchronization and per-pixel work deserve measurement first. See [`indexed_video.inc`](../port/demo/voodka/compatibility/indexed_video.inc), [`d3d11_asm_present.asm`](../port/engine/platform/win32/d3d11_asm_present.asm), and [`WORLD_ARCHITECTURE.md`](WORLD_ARCHITECTURE.md#L340).

## Modernization options

| Approach | Performance potential | Complexity / risk | Compatibility |
| --- | --- | --- | --- |
| Exact scalar cleanup: per-call render context, row pointers, hoisted bases/constants, bounded clipping | Low to high where setup and clipping dominate; easy to measure | Low to medium | High if arithmetic and fill rules stay unchanged |
| SIMD geometry batches (SSE2 baseline, optional SSE4.1/AVX2) | Medium to high for many vertices/instances; predictable | Medium; AoS conversion and exact integer-width behavior need care | High when each kernel preserves original overflow and shift semantics |
| SIMD scan conversion | Medium; coverage/interpolation vectorize better than indexed byte texture fetches | Medium to high; gathers and edge rules complicate wins | Medium; requires pixel-by-pixel differential checks |
| Tiled CPU rasterizer with a depth buffer | High at larger resolutions and dense scenes; improves clipping and overdraw control | High; new setup, tile lists, memory, and tie rules | Low for the exact mode; a possible future mode, distinct from the current painter-order tiled renderer |
| Multithreading by tile ownership | High scalability after resolution and workload rise | High; requires isolated worker state, deterministic bins, and lifecycle handling | High for exact output if each tile preserves the original draw order |

### SIMD and assembly strategy

Batch independent vertices rather than vectorizing the current one-vertex-at-a-time loop. A load-time or frame-cache SoA representation (`x[]`, `y[]`, `z[]`) avoids repeated 12-byte AoS shuffles; retain the original asset format and loader. Transform, visibility, and P6 neighbor-difference loops are the strongest first SIMD targets. For exact output, match the actual instruction semantics: `sar eax,15` after a 32-bit low-product and `shrd eax,edx,15` after a full 64-bit product are not interchangeable. Do not replace the legacy fixed-point path with float/FMA arithmetic.

Keep scalar code as the fallback and dispatch once at startup. Windows x64 targets have SSE2 available by default; AVX2 must be gated on CPU support and OS-enabled XMM/YMM state, including `OSXSAVE` and `XGETBV`. Avoid an AVX-512-first design. NASM kernels must also follow the Windows ABI: `XMM6`–`XMM15` are nonvolatile and must be preserved when used. See [Microsoft's x64 `/arch` guidance](https://learn.microsoft.com/en-us/cpp/build/reference/arch-x64?view=msvc-160), [Intel's AVX detection procedure](https://cdrdv2-public.intel.com/874240/325462-090-sdm-vol-1-2abcd-3abcd.pdf), and [Microsoft's x64 register conventions](https://learn.microsoft.com/en-us/cpp/build/x64-software-conventions).

### Implemented initial SIMD slice (2026-11-19)

`port/engine/core/math/cpu_dispatch.asm` probes CPUID leaf 1 and 7, checks `OSXSAVE`, `AVX`, `AVX2`, and verifies XCR0 XMM/YMM state before selecting a backend. The production CLI accepts `--cpu-renderer=auto|scalar|avx2`. Auto falls back to scalar on unsupported hosts; a forced unsupported AVX2 request exits before scene rendering with a log message. `--cpu-renderer=avx2` enables every candidate kernel for comparison.

The exact scalar `vk_transform`, `vk_calc_visibility`, and P7 blend paths remain available as oracles. Separate AVX2 entry points retain the existing 12-byte XYZ layout, low-32-bit transform products, signed full-width visibility products, painter order, and byte-exact P7 nonzero-overlay rule. The AVX2 routines use only volatile YMM0–YMM5; XMM6–XMM15 remain untouched per the Windows ABI.

Three repeated Release QPC runs on an AMD Ryzen 5 3600 used seven alternating scalar/AVX2 pairs per workload. The transform and visibility samples used shipped asset vertex counts from 33 through 602, plus the 8-vertex minimum; P7 used its production 16,000-byte blend. P7 measured 25.67×, 25.70×, and 25.75× faster (median 25.70×), with 0.4–0.5% within-run paired MAD. For shipped mesh counts from 33 through 602, transform measured 0.60×–0.64× scalar/AVX2 speedup, so AVX2 was 1.56×–1.67× slower. Visibility measured 0.91×–0.94×; at the 8-vertex minimum it was about 1.0×, within the 0.9–3.4% run noise. Auto therefore enables AVX2 only for the P7 blend and keeps transform/visibility scalar. Forced AVX2 remains available for diagnosis and benchmarking.

`cpu_renderer_selftest` checks dispatch feature masks, scalar-versus-AVX2 outputs, tail counts, unaligned buffers, guard bytes, and eight deterministic test frames. Each frame hashes the 64,000 indexed pixels plus the 768-byte palette; both backends produced `78ec4bca`, `f8540e30`, `5c62f8d6`, `28c71dab`, `512a479c`, `9ff6e000`, `8c136b2c`, and `23491eb1`. This is an in-memory synthetic replay, not a full-scene capture or visual acceptance test. `frames.raw` and the normal runtime path incur no checksum work.

### Tiling and parallelism

The most robust parallel design is ordered tile ownership. Build the frame's ordered triangle list, clip and bin triangles into small screen tiles, then give each worker exclusive ownership of complete tiles. Preserve submission order within every tile for the exact painter backend; use depth testing only in the enhanced backend. Workers then write disjoint color/depth ranges without locks. Start single-threaded: at 320x200 there are only 64,000 output pixels, so task scheduling can cost more than rendering. Enable worker parallelism only when measured workloads at larger internal resolutions justify it.

## Prioritized roadmap

1. **Define parity and measurement gates (low effort, low risk).** Record DOS/reference indexed frames and palette state for representative P2, P4, P5, P6, and P8 scenes. Add offscreen, uncapped timing by stage for transform, projection, sorting, setup, raster, copy, and present. Report covered pixels and cycles/pixel; exclude wait/present time from raster throughput.
2. **Extract explicit render state (medium effort, medium risk).** Replace implicit globals at the renderer boundary with frame, worker, triangle, and material records. Keep one serial exact path first. This is a prerequisite for safe SIMD batching, parallel work, and useful unit-level comparisons.
3. **Optimize the exact scalar backend (medium effort, medium risk).** Remove per-pixel floating division in the P4 production helper; use incremental fixed-point attributes, row-base increments, pre-resolved texture/screen pointers, and early bounded clipping. Preserve the original 8-bit wrap, painter order, coverage rules, and overflow behavior. Recheck the port's insertion sort against the original bucket/radix sort before scaling object counts; current scenes are small enough that sort replacement alone is unlikely to dominate.
4. **Add measured SIMD kernels (medium effort, medium risk; initial slice implemented).** Keep the measured P7 blend active in auto mode. Keep transform/visibility scalar in auto until a better AoS strategy demonstrates a repeatable gain; the current AVX2 candidates remain forced-only. Preserve the scalar oracle, runtime dispatch, and validation-only per-frame checksums. Vectorize texture address math only if profiling shows it matters; byte-indexed texture fetches may remain scalar.
5. **Enhanced tiled renderer (implemented; high compatibility risk remains).** The reference executable now routes geometry from all six 3D scenes through scene adapters into the shared tiled rasterizer. It adds clipping, perspective-correct UVs, configurable filtering/output, and optional depth testing while preserving painter order by default. Keep the exact path separate because these coverage, depth, and filtering choices can change scene output; scene-level parity and frame-time evidence remain open.
6. **Parallelize tile jobs (high effort, medium/high risk).** After state isolation and single-thread tile validation, add a bounded worker pool with deterministic per-tile order, frame barriers before presentation, and a serial fallback. Compare scaling at 320x200, 640x400, and 1280x800; do not assume native-resolution gains.

## Acceptance criteria

- Exact mode matches reference indexed pixels and palette on selected frames, including scene transitions and near-plane/off-screen cases.
- Enhanced mode documents intentional visual differences and remains CPU-rasterized.
- Measurements separate CPU render time from frame pacing, presentation, and audio; report median and tail frame times across repeated runs.
- Parallel output is deterministic, workers only write owned tiles, and shutdown waits for all renderer jobs before releasing buffers.

The implementation was built in Release with vendored NASM. All 35 unit CTests passed. The benchmark results above are microbenchmarks of the named kernels; they do not establish whole-demo frame-rate gains or visual parity for a complete captured scene. The original DOS source, source mirror, and release copy remain untouched.
