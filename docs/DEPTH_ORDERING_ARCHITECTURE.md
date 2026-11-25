# Depth Ordering and Visibility Architecture

## Scope and conclusion

This report follows visibility and draw order through the original DOS demo,
the native port's exact compatibility renderer, the enhanced CPU renderer, and
the separate model inspection tools. The eight demo parts do not all render
3D: P1-P5 and P8 submit mesh geometry; P6 and P7 are indexed 2D effects.

The original DOS path and the native exact path are painter renderers. They
sort faces or object instances with compact scene-specific integer keys, then
write opaque indexed pixels in that order. They have no per-pixel depth test.
The enhanced renderer now uses per-pixel inverse-depth testing by default for
the main opaque mesh batches in P1-P5 and P8, on top of retained scene and face
painter sorting. P1/P3/P4/P8 camera-space submissions are clipped and projected
by the shared floating-point path, then marked depth-tested. P2/P5 main world
triangles use the same depth surface, and the shared P2/P5 object drawer sends
camera-space point primitives through it when those object types are present.
P5 also renders a separate 3D water-reflection image through the legacy painter
path before its depth-tested main world. The legacy integer screen-projected
adapter remains painter-ordered with constant reciprocal depth, and P6/P7
remain indexed 2D effects. Painter submission order still resolves equal-depth
ties and orders separate overlay/effect passes.

The rasterizer quantizes each reciprocal-depth candidate to the depth buffer's
float representation before both comparison and storage. A strict
greater-than comparison gives first-submitted ownership when encoded float
depths tie. Distinct double depths that round to the same float therefore also
tie; this finite-precision limit is explicit and must be considered by future
depth-format work.

| Status | What code currently does |
| --- | --- |
| **Implemented** | Original/exact scene-specific painter sorting; enhanced P1-P5/P8 camera-space clipping, projection, perspective UV interpolation, and per-pixel inverse-depth tests for opaque triangles; one positive view-depth convention with larger reciprocal depth always nearer; deterministic first-submitted ownership when reciprocal depths encode to the same float, including duplicate geometry and P4 palette-offset materials. |
| **Partially implemented** | P1/P3/P4/P8 scene adapters still transform source geometry and UVs using scene-specific code before camera submission, and retain scene-specific depth scale/offset values at that input boundary. Legacy integer screen-projected input remains depth-disabled and affine. Legacy scene sorts remain as deterministic tie and pass order. P5's off-screen 3D reflection still uses the legacy painter drawer. A blended-geometry policy is specified but no current scene submits blended 3D content, so there is no runtime transparent queue or no-write depth path. |
| **Not implemented** | Hierarchical Z/occlusion rejection; depth on the exact path; higher-precision depth storage for resolving distinct depths that collapse to the same float. No painter sort has been approved for production removal: the tested reorder regressed CPU and changed P1/P4 output. |

## Renderer paths and actual depth use

There are three materially different paths in the repository:

1. **Original DOS renderer:** TASM scene code, shared radix-sort support,
   indexed scan converters, and no Z buffer.
2. **Native exact renderer:** NASM x64 compatibility code preserves the
   scene-owned order and raster behavior. Its shared engine sort remains a
   four-pass radix sort; P2/P5's world-object sort is a stable insertion sort
   port. It also has no per-pixel depth surface.
3. **Enhanced reference renderer:** tiled C++ triangle preparation and
   rasterization. `VOODKA_REFERENCE.exe` defaults to this path with depth
   enabled globally; camera-space mesh triangles in P1-P5/P8 use per-pixel
   depth. The legacy screen-projected adapter has no source depth and remains
   painter-ordered. `--renderer=exact` selects the compatibility path and
   `--enhanced-depth=off` disables the enhanced depth surface.

The table describes what each scene actually uses. “Camera input” means the
enhanced default submission path; `--enhanced-input=projected` selects the
legacy projected adapter for P1/P3/P4/P8.

| Scene | DOS and exact ordering | Enhanced default | Effective occlusion |
| --- | --- | --- | --- |
| **P1 — oko + szklo** | The DOS source packs `zsum + 16000` in the low word and advances the face offset in the high word. The native port now uses the depth sum as the high word and face byte offset as the low-word tie key. Since `p_calc` divides by `z - 3600`, forward depth is `3600 - z`; ascending `zsum` and the forward `show` walk draw far-to-near. Integer projected-space backface culling remains scene-owned. | Double camera-space input reaches the shared clip/project path; prepared opaque polygons use per-pixel reciprocal-depth testing. The screen-projected compatibility adapter remains depth-disabled. | Enhanced per-pixel depth resolves opaque intersections. The native exact painter path uses corrected far-to-near order with source-face order for equal keys; the original DOS packed-key order remains unchanged in the protected reference tree. |
| **P2 — swiatynia city** | World instances are sorted far-to-near using camera-forward `zet`; each object then sorts faces by a biased sum of its three vertex depths shifted right four bits. Neither stage writes or tests per-pixel depth. | `vr_world_render_loop.asm` retains visibility and world ordering; `object_rasterizer.asm` retains face ordering and submits camera-space triangles. Type-0 point objects use the camera-space point adapter while the enhanced frame is active. Main-scene captures had no point submissions. | The captured main world uses per-pixel depth for opaque triangles. The shared point path uses the same depth surface, though the P2 capture window does not exercise it. `sloneczko` and the `pikus` water-picture stage are direct indexed 2D composition. |
| **P3 — tunel + wygibasy** | DOS packs `zsum + 16000` in the low word and face byte offset in the high word; its original four-nibble sorter uses only the low word. The native port sorts all 32 bits, so it now puts depth in the high word and face byte offset in the low word before the forward far-to-near walk. The two-map indexed face mapper and screen-space backface test remain scene-owned. | Camera-space clipping/projection and perspective interpolation use per-pixel depth; the two indexed maps still use nearest sampling for their byte-index addition. | Per-pixel depth resolves opaque intersections; the corrected native key is the exact-route far-to-near order and deterministic face tie-break. |
| **P4 — processorek Nevosolek** | DOS packs `(p_z + 12000)` in the low word and face byte offset in the high word; its original four-nibble sorter uses only the low word, then P4 walks backwards. The native port puts the biased center depth in the high word and face byte offset in the low word, sorts the full unsigned key, and walks backwards for far-to-near painter order. | Double camera input and shared clipping/projection use per-pixel depth. The corrected scene sort remains deterministic tie and pass order for equal-depth samples. | Per-pixel depth resolves opaque overlap; corrected center-depth order is retained for exact rendering and deterministic ties. |
| **P5 — torus ustep village** | Uses the P2 two-level painter scheme. The world key is shifted right four bits before sorting; the per-object face sort also discards four low bits from each vertex depth before summing. | Main-world triangles and any type-0 points submitted by `object_rasterizer.asm` use per-pixel inverse depth. Captured main-scene frames contained no point submissions. Before that batch, `rysujCiulusa` draws a mirrored object to `_screen` with `vk_prepare_object`/`vk_draw_object` outside an enhanced frame; it uses the legacy painter path and copies its result into `_waterWorld`. | Main-world opaque geometry is depth-resolved. The off-screen 3D reflection is not; it is a separate compatibility render and remains a known visibility limitation. Water ripple updates, sun sprite, and palette work are ordered auxiliary passes. |
| **P6 — gratki** | Indexed bump-map effect; no mesh, face sort, or depth test. | Compatibility indexed effect and presentation path. | No 3D visibility problem. |
| **P7 — gratki + woda** | Indexed image/ripple-page effect; no mesh, face sort, or depth test. | Compatibility indexed effect and presentation path. | No 3D visibility problem. |
| **P8 — nad czerwonym lampa** | DOS packs the per-face center key `p_z + 8000` in the low word and face byte offset in the high word; the original four-nibble sorter uses only the low word. The native port now puts the biased center depth in the high word and face byte offset in the low word for its full-width sort, then walks forward. Scene-specific bounds and face-specific backface exceptions remain. | Double camera input and shared clipping/projection use per-pixel depth. Existing traversal remains the tie and pass order. | Per-pixel depth resolves opaque overlap; the corrected native key is the exact-route far-to-near order and deterministic face tie-break. |

Primary code references: [DOS nibble radix sort](../demoscene-absence-voodka-master/CODE/INC/ENGINE.ASM#L584), [native full-width radix sort](../port/engine/core/math/stable_radix_sort_u32.asm#L140), [P1 face ordering](../demoscene-absence-voodka-master/CODE/P1/P1.ASM#L529), [P3 face ordering](../demoscene-absence-voodka-master/CODE/P3/P3.ASM#L614), [native P3 full-width key](../port/demo/voodka/scenes/p3/tunnel_wiggles_scene.asm), [P4 face-center key and reverse walk](../demoscene-absence-voodka-master/CODE/P4/P4.ASM#L1143), [P4 Windows depth-first key](../port/demo/voodka/scenes/p4/processor_showcase_scene.asm), [P8 face-center key and forward walk](../demoscene-absence-voodka-master/CODE/P8/P8.ASM#L1230), [native P8 full-width key](../port/demo/voodka/scenes/p8/rotation.asm), [world visibility](../demoscene-absence-voodka-master/CODE/P5/VIRTUAL.INC#L103), [P2 world sort](../demoscene-absence-voodka-master/CODE/INC/VIRSORT.PM#L5), [P5 world sort](../demoscene-absence-voodka-master/CODE/P5/VIRSORT.PM#L5), and [P2/P5 face sort](../demoscene-absence-voodka-master/CODE/P5/BITSORT.PM#L32).

Port submission and pass boundaries: [P2/P5 enhanced world-frame traversal](../port/demo/voodka/scenes/shared_vr/vr_world_render_loop.asm), [camera-space point submission](../port/demo/voodka/scenes/shared_vr/object_rasterizer.asm), [camera-space triangle submission](../port/demo/voodka/scenes/shared_vr/object_rasterizer.asm), [P2 sun and water-picture effects](../port/demo/voodka/scenes/p2/temple_city_scene.asm), [P5 reflection pass and enhanced world batch](../port/demo/voodka/scenes/p5/torus_village_scene.asm), and [P5 reflection object drawer](../port/demo/voodka/scenes/p5/torus_village_scene.asm).

## Pass material and depth contract

The reference port now exposes a versioned, read-only depth policy for every
step in the eight immutable scene pass plans through
[`vk_render_get_scene_pass_depth_policy_v1`](../port/demo/voodka/reference/scene_pass_plan.h#L17).
The policy reports content class, color target, coverage rule, exact and
enhanced ordering, and depth-test/write state. It is diagnostic metadata; NASM
scene code still owns execution order, and the query does not schedule work or
change renderer behavior. `renderer_contract.pass_plan` validates each
published step and its policy.

| Current content/pass | Scenes and code path | Exact compatibility | Enhanced/default | Main scene depth |
| --- | --- | --- | --- | --- |
| Opaque 3D geometry | P1/P3/P4/P8 `OBJECT_DRAW`; P2/P5 `WORLD_DRAW` | Scene painter order; no test/write | Per-pixel nearest-surface test/write for camera-space inputs | Read and written by enhanced geometry |
| P5 opaque reflection geometry | P5 `OBJECT_DRAW` via `rysujCiulusa`, outside the active enhanced frame | Legacy painter into `_screen` | Same legacy painter; auxiliary image is copied into `_waterWorld` | Not read or written |
| Keyed cutout | P1/P4 logos; P2/P3/P5/P8 sun sprites; P7 phase mix; P5 `MIRROR_BAKE` composite | Source order; zero index skips the write where the source implements that key | Same ordered indexed operation; no depth state | Not read or written |
| Ordered 2D effects | P1 indexed effect; P2 water-picture; P3 tunnel/screen effects; P2/P7 water draw; P6 bump map; P8 outro image/effects | Source-defined indexed writes | Same ordered indexed writes | Not read or written |
| Auxiliary water updates | P2/P5/P7 `RIPPLE_UPDATE`; P5 water draw and mirror composite | Source-ordered writes to auxiliary water/image state | Same; auxiliary state is later sampled/composited | Not read or written |
| Palette state | Palette load/fade/flash/restore in the scene plans | Ordered palette mutation | Ordered palette mutation | Not read or written; changes indexed-color interpretation |
| Scene state, retrace, presentation | Setup/update/wait/present steps | Source/timeline order | Source/timeline order | No depth access |

The enhanced 3D material records do not expose alpha or cutout flags
([`VoodkaRenderMaterialViewV1`](../port/engine/core/render/render_state.h)), and
the triangle rasterizer shades and stores every covered sample
([`enhanced_renderer.cpp`](../port/platform/enhanced_renderer.cpp#L5414)). It
treats sampled palette indices as color rather than discarding index zero.
Current 3D materials are therefore opaque, including texels whose index is
zero. Zero-key tests are implemented in separate 2D
sprite/logo/composite code. P7's `mieszanie` is a nonzero-index selection
between two indexed images, not alpha blending. The `P2 SPRITE_DRAW` step is
present in descriptive metadata but has no scene-code call site; it is marked
`NOT_ENABLED` by the policy query and must not be counted as an active pass.

There is no blended 3D submission in the shipped scenes. For future blended
geometry, the policy contract is depth test on, depth write off, stable
back-to-front order. The metadata schema reserves ordering and depth-state
values for that policy, but no current pass instantiates them and it does not
implement a transparent command list or blend/composite operation. An
A-buffer or order-independent transparency path is not justified by current
scene content or captures. Revisit it only after a real blended asset/pass
shows sorting artifacts.

The source-order audit for auxiliary composition is backed by [`temple_city_scene.asm`](../port/demo/voodka/scenes/p2/temple_city_scene.asm) (zero-key sun and direct water-picture blit), [`processor_showcase_scene.asm`](../port/demo/voodka/scenes/p4/processor_showcase_scene.asm) (zero-key logo), [`torus_village_scene.asm`](../port/demo/voodka/scenes/p5/torus_village_scene.asm) (reflection and water ordering), [`palette_blend.asm`](../port/demo/voodka/scenes/p7/palette_blend.asm) (nonzero-index selection), and the static pass/policy mapping in [`scene_pass_plan.cpp`](../port/demo/voodka/reference/scene_pass_plan.cpp#L12).

The separate `VIRTUAL.exe` port loads and reports object records, then idles; it
does not render a 3D scene ([`virtual_main.cpp`](../port/platform/virtual_main.cpp#L1)).
The asset viewer is a diagnostic D3D11 model viewer, not the demo renderer. It
allocates a D24/S8 depth texture, clears it, and binds its view, but its source
does not explicitly create or bind a depth-stencil state, so it relies on the
D3D11 context's default state rather than an explicit viewer policy
([`renderer.cpp`](../port/tools/asset_viewer/renderer.cpp#L78)). The demo's D3D11
presentation layer displays the indexed frame; it does not render the demo's
3D triangles with a GPU Z buffer.

## Algorithms, keys, and precision

### Original DOS and exact compatibility path

#### Coordinate spaces and precision

The sort keys are formed before screen projection, but they are not expressed
in one common depth space. P1/P3 use transformed vertex Z words and then
project with scene offsets 3600 and 6200. P4/P8 transform object vertices into
their scene camera coordinates, derive a face center, and use distinct
projection denominators and key biases. P2/P5 compute camera-forward depth
from each world-record origin for world ordering, then use transformed
camera-space vertex depths for the per-object face key. Their authored world
and mesh coordinates use the legacy fixed-unit representation described in
[`WORLD_ARCHITECTURE.md`](WORLD_ARCHITECTURE.md#L249).

That means a “depth key” can refer to a transformed vertex sum, a face center,
or an object origin, depending on the stage. The values are not directly
comparable between scenes or even between the world and face sort stages of
P2/P5. The DOS source narrows scene-specific depth values through 16-bit words
before sorting. The native exact route repacks those depth words and the
16-bit face offset into the full-width Engine sort key; projection also writes
integer screen coordinates. P1/P3/P4/P8's
enhanced V2 camera contract instead carries double camera positions and double
UV lanes, although many authored UVs still originate as 8.8 values. P2/P5's
enhanced triangle contract carries int32 camera XYZ and packed 8.8 UVs, which
the C++ preparation promotes to double after the legacy scene transforms. The
enhanced arithmetic therefore preserves precision present at its input; it
cannot restore precision already lost in a scene transform or asset field.
The contracts are defined in
[`enhanced_renderer.h`](../port/platform/enhanced_renderer.h#L197) for P2/P5
and [`enhanced_renderer.h`](../port/platform/enhanced_renderer.h#L244) for the
double camera V2 route.

#### Sort structures and keys

The original DOS `ENGINE.ASM` sorter performs four stable nibble passes at
shifts 0, 4, 8, and 12. It sorts only bits 0-15; the scene depth is in that low
word, while the high word carries a face offset that remains unchanged through
the stable sort. The native Engine sorter instead performs four stable byte
passes at shifts 0, 8, 16, and 24 and orders the complete unsigned 32-bit
value. The Demo compatibility adapter therefore requires native scene keys to
put primary depth in the high word and the face offset in the low word. P1 and
P4 already used that native layout; P3 and P8 have now been corrected after
their DOS word layout let face index dominate the native full-width comparison.
P2/P5 sort macros use four nibbles with 1000-entry bucket capacity; their
descending variants gather buckets 15 down to 0.

The keys are heuristics, not geometric visibility tests:

- P1/P3 sum three transformed vertex Z words and add 16000 in a 16-bit
  register. This is proportional to a face centroid only while the sum does
  not wrap; no division is needed for ordering, but precision is limited to
  the wrapped 16-bit sum. The native full-width key stores this biased sum in
  its high word and the face byte offset in the low word.
- P4/P8 use a transformed face center, scene-specific bias, center bounds, and
  a direction encoded partly in traversal (P4 backwards, P8 forwards). The
  native key stores biased center depth high and face offset low. Scene depth
  offsets and signed ranges differ, so raw key values are not comparable
  between parts.
- P2/P5 first order world records by the camera-forward depth of each record's
  origin. They then order each object's faces by a sum of three `z >> 4`
  values plus 15000. P5 additionally shifts the world key by four. This loses
  low depth bits and allows one object's faces to interleave only with that
  object's other faces, not with faces from another object.

These routines have no per-fragment visibility data. A face center or world
origin can be a poor proxy for the depths of a large polygon. Sorting cannot
produce a valid total order for intersecting surfaces or cyclic overlap. A
16-bit wrap can invert distant keys, and quantized ties leave visibility to
source order. Scene-specific backface tests remove some faces but do not solve
front-to-back visibility; their 16-bit projected-area arithmetic has its own
overflow and winding constraints.

The exact scene paths also do not share a camera-space triangle clipper. They
use scene-specific center bounds, vertex rejection, projected scan bounds, or
mapper clipping. Those rules can reject or bound work, but they do not
consistently clip a partially visible triangle against the camera near, far,
and side planes before perspective division.

The exact port keeps these compatibility contracts. The P2/P5 world sorter in
the Demo adapter [`vr_visibility_compat.asm`](../port/demo/voodka/scenes/shared_vr/vr_visibility_compat.asm#L49)
calls Engine.Core [`stable_depth_sort_q15.asm`](../port/engine/core/math/stable_depth_sort_q15.asm), a stable insertion sort over
`(int16)low16(zet) >> shift`, using the profile's direction. Its worst case is
O(n²), compared with four radix passes in DOS. The measured scene sizes are
small (212 world records in P2 and 45 in P5), so this is bounded work; face
sorting still uses the ported four-pass radix path in
[`object_rasterizer.asm`](../port/demo/voodka/scenes/shared_vr/object_rasterizer.asm). P1/P3/P4/P8 use the shared
ported sorter. Exact triangle drawing remains painter-based throughout.
The insertion-sort worst-case comparison counts at those scene sizes are
22,366 for P2 and 990 for P5; this is not a likely frame bottleneck, but it is
quadratic if the world sizes grow.

### Enhanced renderer

The app initializes the enhanced options with `zbuffer=1` by default
([`app.cpp`](../port/platform/app.cpp#L451)). The renderer owns a float depth
array, clears it to 0 at frame start, and stores positive reciprocal view depth
`q=1/viewDepth`. Every camera-space input first passes through
`cameraDepthToViewDepth`: the default P2/P5 world adapter uses
`sourceZ + kProjectionDepthOffset`; P1/P3/P8 frame profiles use their
`-sourceZ + offset` adapters, and P4 uses `sourceZ + offset`. The common clipper
and rasterizer only consume positive camera-forward view depth; larger `q` is
always nearer. A fragment passes when its interpolated `q` is strictly greater
than the stored value. Raster interpolation uses double intermediates and
stores accepted depth as float. Equality fails, so the first submitted
fragment wins exact-depth ties. This is deterministic because the tile binner
scatters primitives in submission order and does not sort within a tile
([`enhanced_tile_binner.h`](../port/platform/enhanced_tile_binner.h#L81)).

The world-triangle route reaches `prepareTriangle`; its `PreparedPrimitive`
defaults to `depthTest=true` ([`enhanced_renderer.cpp`](../port/platform/enhanced_renderer.cpp#L883),
[`prepareTriangle`](../port/platform/enhanced_renderer.cpp#L4222)). P2/P5 submit
these camera-space inputs after their existing painter traversal
([`object_rasterizer.asm`](../port/demo/voodka/scenes/shared_vr/object_rasterizer.asm)). Camera points, triangles,
and the P2/P5 mesh outcode prepass all use the same frame-scoped source-Z
adapter. They then clip against the shared six-plane camera frustum, project,
and interpolate reciprocal depth and UV-over-depth values. Per-sample depth
testing rejects fragments behind the current opaque surface before texture
sampling and color resolve.

P1/P3/P4/P8 camera-space input now converges on `prepareProjectedPolygon` with
depth testing enabled. Their frame profile adapts the source camera Z to the
same positive view-depth convention before common clipping and projection;
the resulting reciprocal depth drives both perspective attribute recovery and
per-pixel opaque visibility. The legacy screen-projected adapter still uses
constant `invDepth=1` and depth testing off, preserving its affine UV mapping
and painter behavior. The renderer's pixel-level depth compare and write are
visible in [the raster loop](../port/platform/enhanced_renderer.cpp#L6685).

At default scale 2, a 320x200 frame has 640x400 internal samples, so the float
depth array occupies about 0.98 MiB; scale 4 uses about 3.91 MiB. The array is
allocated and cleared whenever global depth is enabled, including frames with
no depth-tested primitives or frames routed through the depth-disabled screen
adapter. Adaptive anti-aliasing has a separate per-refinement-sample depth
array when enabled.

## Accuracy, artifacts, and performance

### What improves

- **Opaque overlaps in P1-P5/P8:** per-pixel depth no longer depends solely on
  approximate face or world-origin order. Intersecting opaque triangles can
  choose the nearest surface independently at each covered sample, provided
  their submitted camera-space depths and clipping are valid.
- **Camera-space preparation:** enhanced scene inputs clip against near, far,
  and side planes before divide. That avoids projecting arbitrary behind-camera
  vertices as the old integer screen-coordinate routes did.
- **Perspective interpolation:** the camera-space path interpolates `1/z`,
  `u/z`, and `v/z`, then divides attributes by reciprocal depth. This reduces
  the affine texture distortion of the projected compatibility path.
- **Parallel ownership:** tiles have disjoint pixel writes, so depth comparison
  and update need no cross-worker atomic operation. Submission order remains
  deterministic within each tile.

### Remaining limitations

- **P5 reflection bypasses enhanced depth:** `rysujCiulusa` renders a mirrored
  3D object with `vk_prepare_object`/`vk_draw_object` before the enhanced world
  frame begins. The drawer sees no enhanced-active frame flag there, so its
  triangles use the exact-compatible painter rasterizer and write to `_screen`;
  that image is then copied into `_waterWorld`. This is separate from the main
  depth-tested world batch and is a remaining enhanced-visibility gap.
- **P2/P5 point coverage is code-supported but not scene-capture exercised:**
  `object_rasterizer.asm` submits type-0 object points with camera-space XYZ through
  `vk_enhanced_submit_point` during an active enhanced frame. The paired P2 and
  P5 main-scene captures contained no points. A renderer-level mixed
  point/triangle fixture now verifies that points and triangles share the same
  depth surface independent of submission order.
- **Ordered 2D composition bypasses scene depth by design:** P2's sun sprite
  and water-picture stage and P5's sun sprite, ripple target, and palette work
  run as direct indexed composition passes. Their ordering is supplied by the
  scene schedule; they are not depth-tested mesh submissions. P5's reflected
  3D object is distinct from those 2D effects and remains a bypass above.
- **Finite visual review remains bounded:** the P4 outer/inner sphere path uses
  per-pixel depth in captured mesh frames, but the finite capture window and
  spot review do not certify every pose or every separate pass.
- **Painter order still runs in P2/P5:** the Z buffer repairs opaque triangle
  visibility, but redundant sorting and per-object ordering remain. They can
  still affect equal-depth ties and scene effects outside the submitted
  triangle batch.
- **No runtime blended-geometry path:** current meshes are opaque and the
  separate keyed 2D effects bypass depth. The versioned pass metadata now
  states the future rule (depth-test, no depth-write, stable back-to-front),
  but no transparent queue, blend operator, or per-fragment resolve exists.
  A normal opaque Z write would incorrectly hide later transparent fragments.
- **No hierarchical Z:** current tile rejection proves that a triangle covers
  no sample in a tile; it does not prove that the tile is already occluded by
  nearer geometry. There is no per-tile depth range or early occlusion cull.
- **Depth is not infinite precision:** camera and interpolation math uses
  doubles in important enhanced paths, but the stored depth value is float.
  Very close surfaces, coplanar overlays, and equal-depth samples remain
  sensitive to input precision and the strict first-writer tie rule.
- **Unnecessary depth bandwidth:** the global depth array is cleared even when
  a frame has no depth-tested primitives or only the screen-projected
  compatibility adapter. Conversely, P2/P5's far-to-near painter submission
  is not arranged to maximize early rejection of hidden fragments; most
  fragments pass before nearer surfaces arrive.
- **The exact route stays legacy:** no software depth surface is present on the
  shipped exact path, by design. It preserves the original output contract
  rather than applying these visibility changes.

### Painter versus depth and other options

| Method | Strengths | Limitations | Fit here |
| --- | --- | --- | --- |
| Painter sorting | Small memory footprint; preserves the DOS image and intentional draw sequence; cheap when objects are simple and non-intersecting. | One scalar key cannot represent per-pixel order for intersecting or cyclically overlapping polygons. Object-center and face-center keys fail for large depth spans. | Keep for exact compatibility, transparent passes, deterministic tie policy, and scene scheduling. Do not use as the sole visibility mechanism for general opaque 3D. |
| Per-pixel Z buffer | Correct nearest opaque surface per sample; independent of submission order; handles intersecting triangles and partial occlusion. | Costs depth storage and bandwidth; needs reliable camera depth and clipping; coplanar geometry still ties or fights; not sufficient for transparency. | Recommended default for all enhanced opaque mesh scenes. Existing P2/P5 path establishes a usable implementation to generalize. |
| BSP / polygon splitting | Can establish an order for fixed polygon sets and some intersecting geometry without a per-pixel buffer. | Splitting can grow geometry; dynamic camera/object transforms require rebuilds; cyclic or translucent cases remain complex. | Poor primary fit for eight animated, camera-driven scenes. Consider only for static specialized effects. |
| A-buffer / order-independent transparency | Represents multiple fragments where conventional Z writes lose transparency order. | High and variable CPU memory/work; more complex resolve; likely too costly for the current DOS-style indexed effects without evidence of need. | Reserve for a measured transparent scene requirement. Start with explicit back-to-front transparent lists and no depth writes. |

## Recommended reusable architecture

1. **Make depth a batch/material contract.** Define explicit opaque,
   cutout, blended, and overlay policies: depth compare, depth write, tie rule,
   and color/index operation. Do not infer depth behavior from a scene ID or
   from one global `zbuffer` flag.
2. **Use one camera-space input contract for all enhanced 3D geometry.** Every
   scene should submit pre-narrowing positions, source UVs, and stable primitive
   identity. Centralize camera transform, six-plane clipping, projection,
   perspective division, and depth setup. Keep exact screen-space submission
   available for compatibility replay and legacy comparisons.
3. **Use per-sample depth for opaque triangles in every 3D scene.** Carry a
   single documented positive view-depth convention through clipping and
   projection. Interpolate reciprocal clip W (or equivalent positive view
   depth) and attributes-over-W; test and write depth with a documented
   monotonic comparison. Keep painter order only for equal-depth ties and
   explicit ordered passes, not as a competing opaque visibility rule.
4. **Separate transparency and scene composition.** Opaque world geometry
   writes depth. Transparent geometry depth-tests but normally does not write
   depth and is submitted back-to-front, or uses a separately justified
   order-independent method. Logos, palette flashes, water/picture stages,
   and full-screen effects remain explicit later passes with documented depth
   state.
5. **Keep tile determinism and optimize after correctness.** Preserve exclusive
   tile ownership. Measure tile-local depth storage or lazy tile clears,
   front-to-back opaque order, and conservative hierarchical-Z rejection. Any
   primitive reordering must leave material side effects and transparent
   scheduling unchanged.
6. **Retire legacy sorts only after evidence.** Keep their order for the exact
   renderer. In enhanced scenes, remove redundant world/face sorts only after
   depth-on captures prove the intended image at representative poses and full
   scene transitions. Preserve a stable submission ID for equal-depth output.

## Prioritized implementation and validation checklist

### Implementation progress

- **P0.1 — observable scene depth policy: complete.** The enhanced renderer
  now exposes `vk_enhanced_get_last_depth_stats_v1` when renderer statistics
  are enabled. `VoodkaEnhancedDepthStatsV1` reports the global
  `zbuffer_configured` option separately from the per-frame
  `prepared_depth_test_primitives` and `effective_depth_test_primitives`;
  `status` distinguishes disabled, configured-but-unused, active, and exact
  fallback frames, while `depth_buffer_bytes` reports the allocated float
  surface size. This does not change scene submission or rendering behavior.
  The renderer unit suite verifies a depth-active camera frame, a depth-off
  painter frame, and a projected scene configured for Z but submitting no
  depth-enabled primitives. Release build and all 48 unit tests passed on
  2026-11-22. Runtime scene captures and performance qualification remain open
  checklist items.
- **P0.2 — paired scene baseline: complete.** Captured exact and enhanced raw
  indexed frames with deterministic ModPos replay and matched VBL/repeated-
  present keys `(vbl_frame, modpos, occurrence)` for P1/P2/P3/P4/P5/P8.
  P1/P3/P4/P8 use the scene timeline seeds emitted by `aa_benchmark.ps1`;
  P2/P5 use the checked-in exact timeline fixtures. The P5 window is the main
  scene at `0x1600` (the next valid tracker position after its overlay intro),
  not its geometry-free opening at `0x1400`.

  | Scene | Paired frames | Enhanced raster frames | Fallbacks | Indexed hashes different | Palette hashes different |
  | --- | ---: | ---: | ---: | ---: | ---: |
  | P1 | 330 | 330 | 0 | 318 | 0 |
  | P2 | 474 | 474 | 0 | 474 | 0 |
  | P3 | 449 | 449 | 0 | 449 | 0 |
  | P4 | 453 | 452 | 0 | 452 | 0 |
  | P5 | 222 | 219 | 0 | 219 | 0 |
  | P8 | 560 | 559 | 0 | 559 | 0 |

  The captures and summaries are preserved under the ignored
  `port/build/depth-baseline-20261122/` validation directory. Exact/enhanced
  pixel differences are the pre-migration baseline, not a bit-parity failure;
  palette hashes match in every paired frame. Sampled images were visually
  reviewed, including P4 mid-scene, P2's transition, and P5's live-water
  entry/motion. The enhanced renderer had no fallback in the captured windows.
  “Enhanced raster frames” means `renderer_frame > 0`; it does not mean that
  every frame used the per-pixel depth test. At this baseline checkpoint,
  P1/P3/P4/P8 were configured-but-unused for depth, as established by P0.1.
  This is the pre-change comparison baseline; P1.1's visibility and visual
  checks are recorded below.
- **P0.3 — depth and clipping regression fixtures: complete.** The enhanced
  renderer unit suite now checks the existing near/far overlap in both draw
  orders, the strict equal-depth first-submitted tie rule, and two intersecting
  planes whose nearest surface changes across the image. An independent
  double-precision reciprocal-depth oracle checks more than 5,000 interior
  pixels and requires both planes to win substantial regions. Six separate
  triangle cases cross the near, far, left, right, top, and bottom planes; an
  independent double-precision Sutherland–Hodgman reference checks covered and
  uncovered sample centers at least 1.25 pixels from polygon edges. This edge
  margin isolates clipping and visibility from the rasterizer's separate
  top-left ownership rules. Release build and all 48 unit tests passed on
  2026-11-22; no renderer behavior changed.

- **P1.1 — camera-space opaque depth coverage: complete.** The shared
  `prepareProjectedPolygon` routine now receives an explicit depth-test policy:
  `prepareCameraProjectedTriangle` enables it, while the legacy integer
  `prepareProjectedTriangle` adapter keeps it disabled because it has no
  source depth. P1/P3/P8 map camera Z to positive view depth with their
  scene-specific `offset - cameraZ` convention; P4 uses `offset + cameraZ`.
  The common six-plane clipper rejects non-positive/near depth before
  projection, stores `q = 1 / viewDepth`, and the rasterizer selects the
  nearest fragment by larger q. Equal q remains first-submitted-wins (`q`
  must be strictly greater), so existing face traversal remains the stable tie
  rule. The exact renderer and its painter path were not changed.

  The camera-input unit fixture now verifies depth stats are active and checks
  overlapping near/far triangles in both orders; both produce the same near
  surface. The screen-projected adapter test still reports configured-but-unused
  depth. A non-finite camera vertex forces full-frame exact replay and verifies
  scene callbacks receive the original primitive list in source order. New
  `frames.csv` depth columns report per-frame depth status, prepared and
  effective primitive counts, and buffer bytes.

  Synchronized exact/enhanced captures were repeated for all six geometry
  scenes. Exact index and palette hashes match the pre-change baseline for all
  2,488 frames. P2/P5 enhanced hashes are also unchanged. Camera-space depth
  was active with no fallback on 330/330 P1 frames (352-553 tested primitives),
  449/449 P3 (157-323), 452/453 P4 geometry frames (410-525), and 559/560 P8
  geometry frames (388-440). The other P4/P8 presents contain no enhanced
  geometry. The 320x200 scale-1 depth surface reports 256,000 bytes. Enhanced
  hashes differ from their painter baseline on 41 P1, 449 P3, 357 P4, and 552
  P8 frames, as expected when camera-space visibility replaces painter-only
  visibility. Synchronized middle-frame previews for P1/P3/P4/P8 were reviewed
  against the exact output and pre-change enhanced previews; all retain their
  scene composition, with no broad clipping or missing-geometry regression
  observed. This is a spot review, not a full visual sign-off for every pose.

  Release build and all 48 unit tests passed; six focused integration tests
  passed (`render.enhanced_p1_scene`, P3, P4, P8, `render.exact_opt_out`, and
  `render.assembly_p4_scene`). A two-repeat scale-1 depth-on/off benchmark with
  identical scene timelines measured renderer-stage median changes of +7.4%
  (P1), +0.5% (P3), +4.8% (P4), and -9.9% (P8) for render+resolve; P3/P4/P8
  shade fewer samples with depth on, while P1 has almost no overdraw to reject.
  P4 present intervals exceeded 14.29 ms more often with depth on (621 vs 476
  across two runs), so its frame budget remains a performance concern. This
  small host run is directional only; scale 2/4, more repetitions, and the
  planned tile-level optimizations remain open. `aa_benchmark.ps1` now accepts
  `-DepthMode on|off` to reproduce the controlled comparison.

- **P1.2 — P2/P5 world, point, and auxiliary-pass audit: complete.** The
  shared `vr_world_render_loop.asm` visibility/world traversal opens and closes the enhanced
  frame around the main object walk. `object_rasterizer.asm` sends the main mesh faces as
  camera-space triangles and sends type-0 objects as camera-space points; both
  reach primitives whose default policy is depth-tested. Paired main-scene
  telemetry showed active depth in all 474 P2 geometry frames (327-1,022
  effective depth primitives) and all 219 P5 geometry frames (25-312); both
  capture windows had zero point submissions. The renderer unit fixture
  confirms point-only depth activation and point/triangle near-over-far
  ordering with both primitive types submitted first.

  The audit also found and documented a distinct exception: P5 calls
  `rysujCiulusa` before the enhanced world frame, renders the mirrored object
  with the exact-compatible painter drawer to `_screen`, then copies that
  indexed image into `_waterWorld`. P2's `sloneczko` and `pikus` water-picture
  stage, and P5's `sloneczko` and water ripple target, are separate ordered 2D
  passes. No P2/P5 main-world triangle or point path bypass was found; P5's
  reflection pass remains a known 3D depth gap for a later migration item.
  Validation: the targeted `render.enhanced_p2_scene`,
  `render.enhanced_p5_scene`, and `render.enhanced_p5_exit` integrations passed;
  all 48 Release unit tests passed on 2026-11-22.

- **P1.3 — common positive view-depth convention: implementation complete.**
  `cameraDepthToViewDepth` is now the single enhanced-renderer adapter from
  source camera Z to the depth coordinate consumed by clipping, projection,
  and rasterization. P2/P5 and the generic camera-space route default to
  `sourceZ + kProjectionDepthOffset`; P1/P3/P8 provide their existing
  `-sourceZ + offset` frame adapters, and P4 provides `sourceZ + offset`.
  The mesh outcode prepass, point path, integer camera triangle path, and
  double camera triangle path now call the same adapter. The shared clip
  vertex represents positive camera-forward view depth, and the visibility
  compare is always `q = 1/viewDepth`, where larger q is nearer, regardless
  of source-Z sign.

  Scene-specific world and face sorting remains at the submission boundary.
  It does not determine which non-tied opaque fragment wins; it supplies stable
  first-submitted ownership for exact-depth ties and preserves scheduled
  composition order. The original/exact renderer and its source conventions
  are unchanged. A unit fixture compares P1/P3/P4/P8 sign/offset adapters with
  the default world adapter: all produce identical coverage for equivalent
  view depths, and near/far visibility matches a near-only reference in both
  submission orders. Validation: the complete Release build succeeded and all
  48 Unit tests passed; all nine relevant scene integrations passed, including
  P1-P5, P8, the P5 exit boundary, exact opt-out, and the exact P4 scene.
  Replayed paired windows for P1/P2/P3/P4/P5/P8 and compared their raw indexed
  captures with the prior active-depth checkpoint: all 2,488 exact frames and
  all 2,488 enhanced frames were byte-identical scene by scene, frame keys
  matched, and enhanced geometry had zero fallbacks. Outputs are preserved in
  the ignored `port/build/depth-baseline-20261122/paired-depth-convention-20261122/`
  directory. A dedicated before/after CPU benchmark was not part of this
  convention refactor; the scale and full-scene performance matrix remains in
  the later optimization checklist.

- **P1.4 — explicit opaque depth ties: implementation complete.** All depth
  comparisons now convert the reciprocal-depth candidate to the depth buffer's
  stored `float` precision before comparing, then store that same value. This
  makes the strict `candidate > stored` rule consistent across scalar and
  perspective raster paths, coverage-4, adaptive refinement, camera points,
  and refinement depth. Equal encoded values keep the first submitted opaque
  primitive; distinct double values that round to the same float are explicitly
  treated as ties. No depth bias or material-dependent exception was added.

  Renderer tests cover two coplanar materials in both orders, exact duplicate
  triangles at a depth whose reciprocal previously rounded below its double
  candidate, full-frame equality against the first-drawn reference, mixed
  point/triangle ties, and P4 camera faces using different palette offsets.
  The P4 fixture compares full indexed images, so the material's scene-profile
  color-offset operation is exercised as part of depth ownership. The initial
  duplicate test failed before the fix at view depth 3000, reproducing the
  inconsistent float/double comparison; the renderer unit test passes after
  the correction. The Release build and all 48 Unit tests passed. Nine scene
  integrations passed (exact P4, enhanced P1-P5/P8, P5 exit, and exact opt-out).
  Replayed all six paired scene windows: 2,488 exact frames and 2,488 enhanced
  frames were byte-identical to the P1.3 checkpoint, timeline keys matched,
  and enhanced geometry had zero fallbacks. Captures are preserved under the
  ignored `port/build/depth-baseline-20261122/paired-depth-ties-20261122/`.
  The policy change fixes a synthetic duplicate case and does not change these
  scene captures. A dedicated before/after CPU benchmark is deferred to the
  P2 scale/depth performance matrix; any additional float-conversion cost
  remains unmeasured at this point.

- **P1.5.1 — double attributes through clipping: validation complete.** The
  existing `ClipVertex` already stores camera X/Y, positive view depth, and
  both UV pairs as doubles; `prepareCameraProjectedTriangle` copies the V2
  values directly before invoking the shared six-plane clipper. No renderer
  implementation change was required. Regression coverage now independently
  computes two edge intersections for every canonical plane and compares all
  seven output values (X, Y, depth, U0/V0, U1/V1), while checking finiteness
  and inside-plane results. A separate V2 scene submission crosses the near
  plane with fractional camera coordinates and UVs and verifies active depth,
  clipped-triangle telemetry, visible samples, and intact framebuffer guards.
  The Release renderer target built and `enhanced_renderer.unit` passed.

- **P1.5.2 — depth-range and projection stability: validation complete.** The
  clipping tests compare a near-edge crossing separated by only `1e-10`
  view-depth units and a far-edge crossing around the configured `262144`
  limit against an independent double interpolation oracle. They verify the
  generated positions, depths, and all UV lanes. A separate subpixel triangle
  occupies less than one logical pixel and is rendered at view depths `1.01`
  and `262143` through P1, P3, P4, and P8 adapters. Every combination writes
  exactly the expected center sample, preserves identical projected coverage,
  and reports active depth without fallback. The fixture also asserts that
  each scene's source camera Z spans its expected positive and negative signs
  while mapping to the same positive view-depth convention. The Release
  renderer target built and the complete renderer self-test passed.

- **P1.5.3 — scene material semantics under depth reordering: validation
  complete.** P3 camera submissions use separate patterned map/lightmap
  textures; the center texel is checked against an independent double
  barycentric and nearest-index oracle, and each UV lane is varied separately
  to prove both inputs contribute. A farther P3 surface with different map
  data is submitted before and after the near surface; both results equal the
  full near-only image. P4 and P8 camera submissions similarly compare
  palette-offset materials at view depths 5000 and 7000. Offsets 13 and 41
  yield indices 103 and 131 in isolation, while the near offset-13 image wins
  in both orders. All cases report active depth and zero fallback. The Release
  renderer target and `enhanced_renderer.unit` passed.

### P0 — Establish the observable contract

- [x] Document the current scene-to-depth policy in code-facing API terms;
  make a depth-enabled scene distinguishable from a globally enabled but
  depth-disabled one.
- [x] Capture exact and enhanced output with matching ModPos **and VBL/frame
  phase** for P1, P2, P3, P4, P5, and P8 before changing their visibility.
- [x] Add renderer-level cases for equal-depth ties, near/far overlap rendered
  in both submission orders, intersecting triangles, and triangles crossing
  each of the six clip planes. Compare against a double-precision reference.

### P1 — Complete opaque depth coverage

- [x] Enable and verify per-pixel depth for the default camera-space paths in
  P1/P3/P4/P8. Confirm those faces receive valid positive depth and that the
  exact fallback remains painter-compatible. Camera-space triangles are
  active in paired scene captures; exact-route frame hashes remain identical.
- [x] Audit P2/P5's world and face submission for any triangle or point path
  that bypasses depth, and document which separate scene passes intentionally
  remain ordered. Main triangles and supported point submissions use the
  shared depth surface; captured P2/P5 timelines contained no points. P5's
  off-screen mirror object remains a separate exact-compatible painter pass.
- [x] Replace per-scene depth offsets and sort-direction assumptions in the
  enhanced path with a common documented view-depth convention. Keep adapters
  for original scene conventions at submission boundaries. Source Z is mapped
  once to positive view depth; `q = 1/viewDepth` is nearer when larger. Legacy
  sorting remains only as tie and pass order, and the exact route is unchanged.
- [x] Define opaque depth ties explicitly; test coplanar faces, duplicate
  geometry, P4 palette-offset material overlays, and mixed point/triangle
  overlap. The strict compare operates on the same float value that is stored;
  the first submitted primitive wins when encoded depths match. Distinct
  double depths inside one float bucket remain order-sensitive by policy.

### P1 — Preserve attributes and clipping correctness

- [x] Keep source position and UV precision until shared clipping. Validate
  generated clip vertices preserve position, depth, and all four UV lanes
  through near/far/side intersections with an independent double reference;
  verify a fractional V2 camera triangle reaches the shared clip and depth path.
- [x] Verify double-precision reference results across near/far extremes,
  nearly parallel edges, subpixel triangles, and camera profiles with different
  source depth signs. The 1.01-to-262143 depth range rendered identically in all
  four P1/P3/P4/P8 adapters; near/far intersections match the double oracle.
- [x] Exercise P3's dual indexed-map operation and P4/P8 palette-offset
  materials under depth reordering; preserve their exact per-triangle color
  semantics. P3 is checked against a double UV/index oracle with independent
  lane variation; P4/P8 offsets retain their indices and nearest-surface
  ownership in either submission order.

### P2 — Add explicit non-opaque and overlay rules

- [x] Classify every current scene pass as opaque, cutout, overlay, or control
  through the versioned metadata query; no blended 3D pass exists. The P2
  `SPRITE_DRAW` plan entry is explicitly marked not enabled.
- [x] Audit transparent content and specify the conditional policy: there are
  no blended 3D submissions to route today; future blended geometry must depth
  test without depth writes and use stable back-to-front ordering. No runtime
  transparent queue was added without applicable content. A-buffer/OIT remains
  conditional on a captured sorting failure.
- [x] Record exact/enhanced depth state and targets for water, mirror, sun,
  logo, picture, flash, and palette passes. The P5 reflection remains an
  auxiliary painter pass; the other listed content is ordered indexed 2D or
  palette work outside scene depth.

### P2 — Optimize measured depth cost

- [x] Skip depth allocation/clear for frames with no depth-tested primitives;
  measure clear bandwidth by scene and configured scale. `prepareDepthSurface`
  now runs after primitive preparation, provisions and clears depth only when a
  prepared primitive actually tests depth, and leaves reusable capacity intact
  on unused frames. Empty-frame, projected-only, and active/empty/active tests
  verify zero unused-frame storage/clear work and no stale depth on reuse.
  Depth-stats V2 adds opt-in storage-resize and full-frame clear timings to
  `frames.csv` without changing the V1 ABI.

  Two-repeat P2/P5 timeline benchmarks (`aa_benchmark.ps1`, depth on/off,
  scales 1/2/4) produced repeat-stable index/palette hashes, matched VBL/ModPos
  keys, and no enhanced-renderer fallbacks. Active depth coverage was 474/474
  P2 frames and 219/219 P5 frames. The clear timing below is the median of warm
  depth-on frames from the first repeat; reported storage includes vector
  resize/value-initialization time and is distinct from the steady-state clear.

  | Scene | Scale | Depth bytes | Clear p50 / max (us) |
  | --- | ---: | ---: | ---: |
  | P2 | 1 | 256,000 | 15.3 / 50.8 |
  | P2 | 2 | 1,024,000 | 62.9 / 223.5 |
  | P2 | 4 | 4,096,000 | 271.9 / 562.7 |
  | P5 | 1 | 256,000 | 16.1 / 26.8 |
  | P5 | 2 | 1,024,000 | 65.0 / 112.4 |
  | P5 | 4 | 4,096,000 | 269.4 / 395.6 |

  Warm renderer CPU is setup+raster+resolve; present interval is reported
  separately. These are directional host measurements, not physical-hardware
  qualification:

  | Scene | Scale | CPU p50 on/off (ms) | CPU p95 on/off (ms) | Present interval p95 on/off (ms) |
  | --- | ---: | ---: | ---: | ---: |
  | P2 | 1 | 15.88 / 16.42 | 19.84 / 20.88 | 21.23 / 21.99 |
  | P2 | 2 | 59.00 / 59.12 | 75.73 / 77.37 | 77.77 / 79.28 |
  | P2 | 4 | 218.44 / 227.32 | 275.18 / 300.04 | 282.93 / 306.03 |
  | P5 | 1 | 5.89 / 6.18 | 13.21 / 12.23 | 15.72 / 15.07 |
  | P5 | 2 | 24.02 / 23.67 | 49.27 / 49.86 | 50.54 / 50.28 |
  | P5 | 4 | 89.65 / 85.21 | 187.35 / 178.25 | 189.90 / 182.54 |

  The steady-state clear is a small part of frame CPU even at scale 4. Depth
  rejects about 0.66% of covered P2 samples and 0.78% of covered P5 samples in
  these windows. P2 improves modestly with depth, while P5 is neutral at scale
  1 and slower at scales 2/4. Keep depth enabled for correctness; do not claim
  a general speedup from this allocation/clear optimization. The longer
  all-scene scale matrix remains under the later playback item.
- [x] Benchmark front-to-back opaque submission and conservative hierarchical
  tile depth rejection against the current painter order. **No candidate is
  retained:** the acceptance gate requires both unchanged indexed captures and
  a repeatable full-scene CPU win. The temporary reference-only experiments
  were removed after measurement.

  The front-to-back candidate grouped only depth-tested primitives whose
  outward-rounded reciprocal-depth intervals were disjoint, preserving source
  order within overlapping groups. It was compared against the painter-order
  path on P1/P2/P3/P4/P5/P8 at scale 1, two repeats, with synchronized exact
  timelines and no renderer fallbacks. It reordered 60,285 P2 slots, 20,655 P5
  slots, and smaller counts in P1/P3/P4; it moved no P8 slots. Despite fewer
  shaded samples in selected windows, average warm setup+raster+resolve p50
  regressed in every scene:

  | Scene | Painter p50 (ms) | Front-to-back p50 (ms) | Change |
  | --- | ---: | ---: | ---: |
  | P1 | 5.63 | 5.90 | +4.8% |
  | P2 | 16.08 | 16.57 | +3.0% |
  | P3 | 2.51 | 2.57 | +2.6% |
  | P4 | 13.53 | 14.52 | +7.3% |
  | P5 | 6.15 | 6.25 | +1.7% |
  | P8 | 11.19 | 11.91 | +6.4% |

  The candidate also changed index/palette hashes at shared VBL/ModPos keys in
  P1 (158 compared rows) and P4 (738 compared rows). P2, P3, P5, and P8 matched
  on their common keys. The cross-scene differences show that vertex-depth
  intervals alone are not a sufficient production proof of tie/material/pass
  equivalence. No scene opts into this reorder.

  The hierarchical-Z candidate required a tile to be fully covered, then used
  its conservative minimum stored reciprocal depth to reject a reference only
  when the primitive's expanded maximum reciprocal depth could not pass. A
  synthetic full-tile test and P2/P5 captures were hash-identical. In the
  original painter order it rejected only 62 P2 references across 474 frames
  and 148 P5 references across 219 frames. Combining it with front-to-back
  ordering raised those counts to 2,615 and 6,807, but did not improve P2 CPU
  and was neutral within noise for P5; per-tile scans and state therefore do
  not justify shipping this feature.
- [x] Compare full-frame and tile-local depth storage for cache behavior,
  memory use, worker scaling, and adaptive-AA samples.

  A temporary benchmark-only tile-local candidate was compared with the
  production full-frame vector using the same P2/P5 timelines, two repeats,
  the indexed-plus-palette frame hashes, and explicit one- and four-worker
  runs. The adaptive comparison used four workers. `aa_benchmark.ps1` now has
  a `-Workers` argument so these worker counts can be reproduced. The
  candidate kept one 16x16 depth scratch tile per worker; adaptive refinement
  used a separate per-worker 8x8 logical-pixel block with 256 depth samples
  per logical pixel. Exclusive tile ownership kept scratch accesses race-free.

  The table reports the mean of the two warm renderer CPU p50 values in
  milliseconds (`WarmRenderResolveP50Ms`). Negative change means tile-local
  was faster. The full and tile-local index/palette hashes matched for every
  paired frame in each of the three P2/P5 worker-and-AA run pairs (2,784 rows
  per pair, including both repeats and exact-route rows); every enhanced run
  had zero fallback frames.

  | Mode | Workers | Scene | Full-frame p50 | Tile-local p50 | Change |
  | --- | ---: | --- | ---: | ---: | ---: |
  | none | 1 | P2 | 17.12 | 16.53 | -3.4% |
  | none | 1 | P5 | 6.41 | 6.30 | -1.8% |
  | none | 4 | P2 | 4.92 | 4.87 | -1.0% |
  | none | 4 | P5 | 5.28 | 5.17 | -2.0% |
  | adaptive | 4 | P2 | 24.87 | 25.80 | +3.7% |
  | adaptive | 4 | P5 | 32.42 | 35.15 | +8.4% |

  On regular scale-1 frames, the main depth storage fell from 256,000 bytes
  to 1,024 bytes at one worker or 4,096 bytes at four workers. Adaptive mode
  rasterizes at scale 2: the main depth surface fell from 1,024,000 bytes to
  4,096 bytes at four workers. The maximum frame-storage high-water mark
  decreased by about 252 KB on regular frames and 1.81 MB on adaptive P2/P5
  frames. Adaptive refinement work was unchanged: P2 granted the full 262,144
  work units in each of 474 frames, and P5 did so in each of 219 frames.

  The full-frame vector already has linear row-major access within each tile;
  tile-local storage reduces the depth working set and lets each worker reuse
  its small scratch. No hardware cache-miss counters were available in this
  run, so the CPU timings are the measured cache-behavior proxy. They show no
  repeatable regular-raster gain and show a clear adaptive-AA regression.
  Per-tile scratch initialization also moves work into the parallel raster
  phase. The candidate was removed; production keeps full-frame depth storage
  because its measured adaptive cost is lower, its access path is simpler, and
  the 1–4 MB depth surfaces are small relative to the renderer's 96 MB frame
  memory budget. Benchmark summaries and captures are retained under
  `port/build/Release/depth-store-{full,tile}-*` (ignored build output).
- [x] Record performance at scale 1, 2, and 4 with depth on/off, including
  P2/P5 overdraw and all depth-active scene windows. Report CPU time and frame
  pacing separately.

  The Release `aa_benchmark.ps1` run covered P1/P2/P3/P4/P5/P8 with `none`,
  `ssaa2`, and `ssaa4`, two repeats, and `--enhanced-workers=0` (auto; eight
  effective workers on this AMD Ryzen 5 3600 host). The depth-off run reused
  the depth-on exact seed timelines for P1/P3/P4/P8 and the same checked-in
  timelines for P2/P5. Each depth setting produced 14,922 enhanced presents;
  all repeated index hashes matched, no presents were missing, and no frames
  fell back to the exact renderer. Palette hashes matched the exact reference
  at every common key. Across paired enhanced on/off rows, 12,386 of 14,922
  index hashes changed while all palette hashes stayed identical, confirming
  that depth changes visible indexed occlusion rather than palette timing.

  The benchmark now exports `CoveredSamples`, `ShadedSamples`,
  `CoveredNotShadedSamples`, `DepthBufferBytes`, and effective depth primitive
  totals in `summary.csv`. `CoveredNotShadedSamples` is the per-window sum of
  covered minus shaded samples. In the opaque P2/P5 camera paths, every covered
  sample has positive clipped reciprocal depth, so this measures samples
  rejected by depth. With depth disabled, the counter was zero. The table uses
  the mean of two repeat totals; the rejection share is nearly constant across
  scale:

  | Scene | Scale | Covered samples | Depth-rejected samples | Rejected share | Depth bytes |
  | --- | ---: | ---: | ---: | ---: | ---: |
  | P2 | 1 | 42,569,057 | 267,660 | 0.629% | 256,000 |
  | P2 | 2 | 170,269,355 | 1,070,337 | 0.629% | 1,024,000 |
  | P2 | 4 | 681,094,540 | 4,282,250 | 0.629% | 4,096,000 |
  | P5 | 1 | 9,850,833 | 67,443 | 0.685% | 256,000 |
  | P5 | 2 | 39,403,733 | 270,031 | 0.685% | 1,024,000 |
  | P5 | 4 | 157,615,020 | 1,080,079 | 0.685% | 4,096,000 |

  Warm renderer CPU is setup+raster+resolve in milliseconds. Each cell below
  is depth on/off; p50 and p95 are the means of the two per-run percentiles.
  CPU time excludes the separately reported presentation intervals.

  | Scene | Scale | CPU p50 on/off (ms) | CPU p95 on/off (ms) |
  | --- | ---: | ---: | ---: |
  | P1 | 1 | 1.22 / 1.15 | 1.50 / 1.48 |
  | P1 | 2 | 4.93 / 4.84 | 5.80 / 5.65 |
  | P1 | 4 | 19.59 / 16.57 | 24.72 / 19.16 |
  | P2 | 1 | 3.27 / 2.85 | 4.66 / 3.52 |
  | P2 | 2 | 12.93 / 11.11 | 16.30 / 14.30 |
  | P2 | 4 | 42.46 / 38.55 | 59.16 / 47.51 |
  | P3 | 1 | 0.67 / 0.60 | 0.87 / 0.76 |
  | P3 | 2 | 3.29 / 3.13 | 3.93 / 4.01 |
  | P3 | 4 | 11.38 / 10.35 | 13.42 / 12.04 |
  | P4 | 1 | 2.73 / 2.53 | 3.20 / 3.49 |
  | P4 | 2 | 11.21 / 10.22 | 13.00 / 11.54 |
  | P4 | 4 | 39.55 / 35.56 | 48.99 / 40.82 |
  | P5 | 1 | 5.68 / 4.88 | 7.85 / 5.77 |
  | P5 | 2 | 20.90 / 19.51 | 24.45 / 21.98 |
  | P5 | 4 | 80.94 / 74.66 | 95.42 / 83.69 |
  | P8 | 1 | 2.10 / 1.94 | 2.35 / 2.42 |
  | P8 | 2 | 9.61 / 8.42 | 11.79 / 9.17 |
  | P8 | 4 | 32.60 / 29.91 | 37.50 / 34.52 |

  Presentation intervals use QPC timestamps; each cell is depth on/off. The
  final column is the mean number of intervals per repeat over 14.29 ms (the
  70 Hz budget). All rows had zero missing presents; total skipped VBL ticks
  were 96 in each depth setting. Scale 4 exceeds the budget throughout these
  scene windows, even with depth disabled. P2/P5 scale 2 and P2/P4/P5/P8 scale
  4 are the largest pacing risks. P6/P7 are intentionally absent from this
  depth matrix: their passes are indexed 2D effects and use no 3D depth
  surface. This is full coverage of the six depth-active scene windows, not a
  continuous music-synchronized eight-scene playback qualification.

  | Scene | Scale | Present p50 on/off (ms) | Present p95 on/off (ms) | Intervals over budget on/off |
  | --- | ---: | ---: | ---: | ---: |
  | P1 | 1 | 6.94 / 6.94 | 6.99 / 6.97 | 0 / 0 |
  | P1 | 2 | 6.95 / 6.95 | 7.54 / 7.39 | 0 / 0 |
  | P1 | 4 | 25.14 / 22.16 | 31.02 / 24.59 | 328 / 328 |
  | P2 | 1 | 6.94 / 6.94 | 7.11 / 6.97 | 2 / 0 |
  | P2 | 2 | 14.85 / 12.92 | 18.54 / 16.42 | 312 / 101 |
  | P2 | 4 | 48.08 / 43.90 | 64.62 / 52.98 | 471 / 471 |
  | P3 | 1 | 6.94 / 6.94 | 6.97 / 6.96 | 0 / 0 |
  | P3 | 2 | 6.94 / 6.94 | 6.97 / 6.97 | 0 / 0 |
  | P3 | 4 | 16.97 / 15.89 | 18.95 / 17.43 | 448 / 357 |
  | P4 | 1 | 6.94 / 6.94 | 6.99 / 6.97 | 1 / 1 |
  | P4 | 2 | 12.89 / 11.87 | 14.87 / 13.25 | 38 / 6 |
  | P4 | 4 | 44.83 / 40.92 | 54.71 / 46.54 | 452 / 452 |
  | P5 | 1 | 7.04 / 6.94 | 11.46 / 7.95 | 2 / 0 |
  | P5 | 2 | 21.77 / 20.64 | 25.91 / 23.53 | 138 / 136 |
  | P5 | 4 | 82.52 / 76.29 | 100.70 / 88.90 | 219 / 219 |
  | P8 | 1 | 6.94 / 6.94 | 7.02 / 6.99 | 1 / 0 |
  | P8 | 2 | 11.53 / 10.12 | 14.81 / 13.44 | 36 / 14 |
  | P8 | 4 | 38.33 / 35.47 | 43.94 / 40.58 | 558 / 558 |

  Depth adds renderer CPU in every scale-4 scene; the on/off CPU gap widens
  with sample count, while the sample-rejection rate remains below 0.7% in
  P2/P5. The results therefore confirm a measurable, correctness-driven cost,
  not a general performance benefit. The captured windows use unpaced,
  audio-disabled timeline replay and automated worker selection. They qualify
  repeatable CPU throughput and presentation intervals per scene, not live
  audio synchronization or a continuous full-demo run. Reports are retained
  under `port/build/Release/depth-perf-{on,off}-all-*` (ignored build output).

### P3 — Preserve compatibility and retire redundant work safely

- [x] Require bit-identical exact-route frame captures before and after any
  shared-renderer change.

  The pre-depth source revision (`1654f0c`) and current enhanced-era source were
  rebuilt with the local VS2026/NASM toolchain. A paced exact run recorded a
  VBL/ModPos timeline for each scene; both builds then replayed that identical
  trace unpaced with `--renderer=exact`. The per-present VBL/ModPos sequences
  matched, and SHA-256 over each complete `frames.raw` stream matched. Each
  record includes all 64,000 indexed pixels and the 768-byte palette. Across
  P1-P8 this verifies 17,726 bit-identical presentations. This is source-revision
  parity: the rebuilt pre-depth executable SHA-256 was
  `a38f31aa4b23330a9eef6cdec9977de9ef5ec6109a25a1597785ac274d88c4c9`, and the
  current executable used for replay was
  `d7062e1485d8c0a556b93f1a99bd94faae02f4c0cabd137112adb1bd4b022c4c`. The
  rebuilt pre-depth executable is not byte-identical to the older executable
  (`d36041e3382559360ae7d6cebf4c8af98a2776a1b36f5a32b7540efb0ad7b35e`) whose
  hash is recorded in the archived capture fixture.

  | Scene | Frames | Identical raw-stream SHA-256 |
  | --- | ---: | --- |
  | P1 | 1,901 | `80b19c9ec0c0da342169c737d0ebc3adb85a2a8470feee11004742da6e72fa87` |
  | P2 | 3,536 | `6bf5d93642214fa35d5c5319b319433f5a7ecc1a38cedfca95ebd49316791efe` |
  | P3 | 973 | `063780cc17f2156008fb0a30d4318b8dcfb95bb0a936a3702163116e6c2c81b9` |
  | P4 | 2,648 | `08e18d542a0ee0ddfdff492fc003e3a020944e8d639b38c0ecb747fa63fca412` |
  | P5 | 3,434 | `74833fd16778b81c83aeff92640169fd87736302adba4be988b4f5a0db16af60` |
  | P6 | 541 | `ecc76ceb5faded99d00953ff2203375982d7f4f57a3056de9fa345aa440c2d41` |
  | P7 | 1,810 | `82b9bc2d512dafd7c78c35cf34f2951316855422f6e1edfce3ae90dd5c3fc94a` |
  | P8 | 2,883 | `baf1d9aa331db9023b68e21632ad234485c5eece1fec0ac3a7c71f7acd3f5f0b` |

- [x] Audit painter sorts after paired motion/transition captures; remove only
  sorts shown to be redundant.

  The enhanced depth-on/off captures exercise the full selected windows for
  every 3D scene (P1-P5 and P8), including their motion and scene-boundary
  transitions. P2.2 also tested front-to-back ordering across all six scenes.
  That candidate changed indexed output in P1 and P4 and regressed CPU p50 in
  every scene, so it was removed. No remaining sort met the evidence gate for
  removal. The P1/P3/P4/P8 face radix walks remain the exact-compatible
  submission order and deterministic equal-depth tie order; P2/P5 retain the
  world-instance and per-object face ordering used by their shared world walk;
  P5's off-screen reflection remains a separate legacy painter pass. No sort
  was removed from production.

- [x] Keep DOS source and exact-renderer behavior isolated from enhanced depth
  migration; document the observed visual differences.

  The source changes since `1654f0c` are confined to `docs/` and `port/`; the
  original DOS tree, its read-only mirror, and the shipped release were not
  changed. The paired exact captures above show no indexed-image or palette
  difference between the pre-depth source revision and the current exact path.
  DOS runtime behavior was not rebuilt or qualified because its external EOS
  toolchain is not part of this repository.

  Enhanced depth-on/off runs produced different indexed-image hashes in 12,386
  of 14,922 paired presentations; all 14,922 palette hashes matched. This is
  the expected image change when opaque overlaps select the nearest surface
  instead of following painter overwrite order. It is separate from exact-mode
  output. The captures establish where output changed, but a hash alone does
  not certify the artistic intent of every changed pixel. The P5 reflection
  remains painter-ordered, and there is no active blended 3D material; those
  visibility cases remain open architecture limits.

## Evidence boundary

P0-P3, the depth-tested scene integration, pass-policy audit, and benchmark
checklist are complete. The exact-route compatibility gate compared 17,726
presentations across all eight scenes using identical replayed VBL/ModPos
traces. Enhanced depth-on/off qualification covered 14,922 presentations per
setting across P1-P5/P8 at scales 1, 2, and 4, with two repeats, no renderer
fallbacks, stable repeated hashes, and separate CPU/pacing measurements.
These are bounded per-scene captures and host measurements, not an uninterrupted
audio-synchronized full-demo qualification, DOS hardware test, or visual sign-off
for every changed enhanced pixel.

The renderer unit suite submits camera-space near/far triangles in both orders
and checks that the active depth policy picks the same nearest surface. The
projected adapter fixture verifies that its depth policy remains unused.
Production-scene depth routing is checked through per-frame `frames.csv` depth
counters and synchronized captures. The P2 pass-policy test validates all 8
scene plans, every pass classification, main versus auxiliary depth access,
zero-key cutouts, and the disabled P2 sprite declaration. There is no active
blended 3D material to validate; the no-write/back-to-front rule remains a
future feature contract, not a rendering capability.
