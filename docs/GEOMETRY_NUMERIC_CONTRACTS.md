# Geometry Pipeline Modules and Numeric Contracts

This record accompanies the staged work in
[`GEOMETRY_PROCESSING_ARCHITECTURE.md`](GEOMETRY_PROCESSING_ARCHITECTURE.md).
The native x64 enhanced path is the only code covered by the new reusable
geometry math module. The shipped assembly renderer and the DOS/386-compatible
arithmetic remain on their existing compatibility paths.

## Module boundaries

`EnhancedRenderer` remains the frame owner and phase orchestrator. It retains
immutable commands, budget accounting, palette and generated-mip caches, tile
storage, worker dispatch, and exact fallback. The hot path is divided at these
boundaries:

| Phase | Implementation | Ownership |
|---|---|---|
| Command validation and collection | `submitTriangle*`, `submitProjectedTriangleV1`, `render_resource_adapter.cpp`, and the scene profile adapters | Validate versioned records and resource views, then copy accepted data into the frame command stream. |
| Transform, clip, and project math | Engine: `port/engine/core/render/geometry_pipeline.h/.cpp`; Demo.Reference policy: `port/demo/voodka/reference/scene_geometry_policy.h/.cpp`; frame adapter in `prepareTriangle` | Engine receives explicit viewport size, focal lengths, projection center, near/far depths, and four side-plane equations through `ProjectionParameters`. Demo.Reference owns the VOODKA Euler transform and projection factories. The default camera retains normalized side-plane distances; configured camera profiles retain their historical unnormalized equations. P2/P5 transforms remain in their Q15 scene adapter. |
| Triangle setup | `initializeTriangleRasterSetup`, `edgeFunction`, and checked bounds in `setTriangleBounds` | Winding normalization, fixed edge increments, top-left ownership, and attribute-plane gradients are prepared once per triangle. |
| Tile binning | `enhanced_tile_binner.h` plus `buildTileBins` | Reusable count/prefix/scatter logic; frame budget checks and storage remain with the renderer. |
| Raster kernels | `renderTile`, `rasterTriangle*`, and `rasterPoint` | Exclusive tile ownership and writes to private staging buffers. |
| Sampling and resolve | `sampleColor*`, mip/palette helpers, `resolveToLogicalFramebuffer`, and `aa_post_filter.cpp` | Material sampling retains palette/mip state; resolve runs only after geometry and raster succeed. |

The sampler and resolve methods intentionally remain within the frame owner for
now: they consume the same palette snapshots, mip cache, AA staging, and output
buffers as rasterization. Moving them into a second state owner would add data
copies or broaden APIs without a second production consumer. The phase
boundaries are explicit in source and can be extracted later if that ownership
changes. `VoodkaEnhancedRendererOptions` and all existing C/NASM record layouts
remain unchanged.

## Scene adapter contracts

The comments beside each projected material profile and the P2/P5 world profile
are the source-adjacent contract. This table summarizes those decisions:

| Scene | Coordinate and clipping contract | Interpolation, depth, and ordering | Material addressing |
|---|---|---|---|
| P1 | Legacy integer/fixed-point transform by default; `--enhanced-transform=floating` selects the shared double transform; `--enhanced-input=projected` selects integer screen XY. Original integer transform and visibility/culling still run. | Double UV lanes; authored 8.8 UVs are promoted exactly; perspective-correct interpolation. Enhanced camera input uses per-pixel reciprocal-depth testing; the exact path uses a corrected far-to-near painter key, while projected compatibility input remains depth-disabled. | `attr0`, 256x200 texture, repeat. |
| P2 | Signed 32-bit camera positions after the existing Q15 world transform; enhanced path applies six inclusive near/far/view planes before divide. | Perspective-correct UV and reciprocal-depth planes; source face order retained; depth follows configured world policy. | Packed unsigned 8.8 UV; repeating world texture views. |
| P3 | Double camera XYZ from the shared transform by default; legacy integer transform and projected-input modes remain available. The native exact painter key sorts `(zsum + 16000)` as the primary high-word key and face byte offset as the low-word tie key, preserving forward far-to-near traversal. | Double UV lanes; authored 8.8 UVs are promoted exactly; perspective-correct interpolation; enhanced camera input uses per-pixel reciprocal-depth testing, while projected compatibility input remains depth-disabled. | `attr1` samples `map` (256x152), `attr0` samples `lgmap` (256x200), nearest samples, raw byte addition modulo 256, repeat. |
| P4 | Double camera XYZ from the shared transform by default using the common source `ENGINE.ASM`/`prep_rot1/2` coefficient sign; legacy integer transform and projected-input modes remain available. Original visibility and depth sort still run. | Double UV lanes; authored 8.8 UVs are promoted exactly and normal-derived UVs can be generated in double; perspective-correct interpolation; enhanced camera input uses per-pixel reciprocal-depth testing. Exact and projected compatibility paths remain painter-ordered and depth-disabled. | `attr0`; four selectors for 256x172 / 256x200 textures; per-face palette offset; repeat. |
| P5 | Same camera-space clip and interpolation policy as P2 after the existing Q15 transform. Deformed torus geometry is prepared each frame. | Source order retained; configured world depth policy. | Packed unsigned 8.8 UV; repeating world texture views. |
| P6 | No triangle geometry; direct indexed bump-map effect. | Scene-owned pixel addressing and palette timing. | Scene lookup/index-bank rules; no UV or wrap policy. |
| P7 | No triangle geometry; ordered indexed phase mixer and water simulation. | Scene-owned source sampling, page swaps, and palette/frame ordering. | Scene-owned pixel and ripple addressing; no triangle material policy. |
| P8 | Legacy integer/fixed-point transform by default; `--enhanced-transform=floating` selects the shared double transform, while projected-input mode remains available. The native exact painter key sorts biased face-center Z `(p_z + 8000)` as the primary high-word key and face byte offset as the low-word tie key, preserving forward far-to-near traversal. | Double UV lanes; authored 8.8 UVs are promoted exactly and normal-derived UVs can be generated in double; perspective-correct interpolation; enhanced camera input uses per-pixel reciprocal-depth testing, while projected compatibility input remains depth-disabled. | `attr0`; 256x172 / 256x200 selectors; per-face palette offset; repeat. |

The compatibility renderer may use different integer clipping, projection,
rounding, and scanline coverage. These enhanced contracts must not be copied
into exact rendering or used to infer byte-level compatibility.

## Numeric ranges and failure policy

| Quantity | Representation and supported range | Safety rule |
|---|---|---|
| Enhanced camera-space source position | P2/P5 use signed `int32_t` after the existing world transform. P1/P3/P4/P8 V2 submits `double` from a double matrix batch over signed int16 model vertices and existing integer angle units. | Reject non-finite or unrepresentable values; near/far clipping precedes divide and all side-plane distances are evaluated in camera space. |
| Source UV | V1/world authored UVs use two unsigned 16-bit 8.8 values packed in a `uint32_t`, hence `[0, 255.99609375]`; P1/P3/P4/P8 V2 transports double lanes. | Authored V2 values are exact promotions from 8.8; normal-derived values can originate in the double transform. Clip intersections interpolate every active lane in `double`. |
| Floating scene transform | Signed int16 XYZ and optional normals, signed integer angle units in 1/1024-turn steps, double translations and outputs. P1/P3/P4/P8 use the shared source `ENGINE.ASM` coefficient convention (`cx*sy*sz - sx*cz` for camera Y from source Z). | Input/output pointers and stride are validated; non-finite translation or results fail the request. The legacy scene transform still runs for scene decisions and exact recovery. |
| Clip polygon | Two frame-local arrays of 12 `ClipVertex` records; no heap allocation. | A plane pass writes at most 11 output vertices; invalid plane, capacity overflow, or degenerate crossing fails preparation and triggers whole-frame exact replay. |
| Projected camera-space screen position | Clipped projection lies in the 320x200 viewport, scaled by 1..4 and represented in signed 1/256-pixel units; ideal maxima are 327,680 in X and 204,800 in Y. | Projection rejects non-finite values, invalid depth, unsupported scale, and any unrepresentable `int32_t` result before `llround`. `llround` preserves the existing round-to-nearest quantization. |
| Projected-scene input | Signed 32-bit integer pixel coordinates, multiplied by scale and 256 using `int64_t`. | Narrowing to `int32_t` is checked before triangle setup. Offscreen bounds are intersected with the target extent. |
| Raster fixed coordinates | Signed `int32_t`; accepted triangle vertices satisfy `abs(x), abs(y) <= 2^30 - 1`. Coordinates are subpixels, not pixels. | Larger values fail preparation before edge math. Zero-area triangles are culled; negative area is normalized by swapping two vertices. |
| Edge area and increments | `int64_t` edge products and increments. With `M = 2^30 - 1`, `|dx|, |dy| <= 2M`; triangle double-area is bounded by `(2M)^2 < 2^62`. Multiplying a coordinate delta by 256 stays below `2^39`. | Raster sample centers are bounded by the scaled viewport. A conservative two-product edge bound `2 * (2M) * (M + 327680) < 2^63` fits signed 64-bit arithmetic. |
| Interpolation and clip-plane math | IEEE-754 `double`; source depth is bounded after clipping; reciprocal depth is in `[1/262144, 1/2961]`. | Reject non-finite projection or non-positive recovered `q`; do not replace the exact path with approximate reciprocal math. |
| Depth buffer | `float` reciprocal depth; interpolation and plane evaluation remain `double`. | Only enabled for world-space enhanced triangles when the selected renderer options request it. Projected adapters keep painter order and disable depth. |

The `2^30 - 1` fixed-coordinate limit is intentionally conservative for signed
64-bit edge math, not a promise that such a triangle is visually meaningful.
For standard camera-space geometry, frustum clipping keeps projected values
far inside this bound. For projected adapters, the bound rejects hostile or
corrupt offscreen coordinates before raster loops. Failure selects exact replay
before enhanced staging is committed; it must not silently wrap or clamp
geometry.

## Validation coverage

`enhanced_renderer.unit` directly tests every clip-plane sign and inclusive
boundary, near-plane polygon interpolation, projection scale/quantization and
invalid depth, the accepted edge-coordinate limit, stable tile offsets/order,
negative bounds, and tile-reference budget failure. It also submits one valid
and one overflowing projected triangle and verifies that neither partial
enhanced output nor partial exact replay is exposed: both commands replay once
through P1's exact callback. Existing unit coverage exercises scene profile
validation, texture/sampler rejection, exact callbacks, allocation failure,
and tile-memory preflight. P1/P2/P3/P4/P5/P8 scene smokes and the P5 transition
smoke validate the integrated boundaries.
