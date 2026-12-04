# VOODKA renderer architecture assessment

## Scope and decision

This document began as a source review of the original DOS demo, the native x64
port, the enhanced renderer, and the adjacent model tools. The current-status
section below records the 2026-11-22 camera-input follow-up;
historical audit sections retain the earlier evidence and decisions.

Audio commands recorded in historical captures below may contain the removed
`--libxmp-audio` selector. Since 2026-11-28 both native products use the shared
project-owned tracker; current audio architecture and playback evidence are in
[`AUDIO_ENGINE_IMPLEMENTATION.md`](AUDIO_ENGINE_IMPLEMENTATION.md).

VOODKA has eight authored scenes, but it does not have eight copies of one
renderer. It has several rendering families with different image contracts:
indexed 2D effects, two instances of a shared VR world renderer, and several
object or effect renderers with distinct projection, ordering, texture, and
palette rules. The most maintainable architecture is therefore a small shared
rendering core with explicit scene adapters and specialized kernels. It should
not force every effect through one triangle API or replace the exact path.

Keep the NASM renderer as the fidelity fallback and the renderer in the shipped
assembly-only `VOODKA.exe`. `VOODKA_REFERENCE.exe` now defaults to the enhanced
tiled C++ backend for all 3D scene geometry and keeps `--renderer=exact` as an
explicit opt-out. Consolidate rasterization and material handling where the
input contracts permit it, while preserving specialized scene transforms,
ordering, effects, and timing.

## Current implementation status (2026-11-22)

P1, P3, P4, and P8 use the shared double Euler transform and submit double
camera-space triangles through common clipping and projection by default.
Their original integer transforms still run for visibility, sorting, other
scene decisions, and exact recovery. `--enhanced-transform=legacy` selects the
previous integer/fixed-point transform; `--enhanced-input=projected` keeps the
earlier integer-XY adapter. P2 and P5 continue to use their enhanced VR-world
route after Q15 transforms. P6/P7 are indexed 2D effects and do not submit
geometry. Effect kernels and schedule remain scene-owned.

| Owner | Responsibility | Boundary and dependency |
|---|---|---|
| `port/demo/voodka/scenes/p1/eye_glass_scene.asm`, `p3/tunnel_wiggles_scene.asm`, `p4/processor_showcase_scene.asm`, and `p8/red_lamp_scene.asm` plus `p8/rotation.asm` | Submit enhanced camera XYZ/UV from the shared double Euler transform by default while keeping original transforms for scene logic and exact recovery. Retain projected coordinates for compatibility and scene decisions. | Depends on existing offsets, the versioned transform/camera records, and scene-owned worker scratch. Transform source positions are signed int16, angles retain existing integer units, and authored UVs promote from 8.8. P3 submits both UV lanes; all four use the source `ENGINE.ASM`/P4 coefficient sign. |
| `port/demo/voodka/reference/projected_scene_profile.cpp` | Publish immutable material dimensions, UV-lane selection, sampler policy, palette operation, and the scene's exact replay callback. | Selected by scene ID; depends on the P1/P3/P4/P8 assembly callback symbols. No profile is exposed for P2/P5 or the P6/P7 effects. |
| `port/platform/enhanced_renderer.h/.cpp` | Collect immutable double camera or projected commands; accept versioned double scene transform requests; run shared six-plane clip/project for camera input; rasterize tiled coverage; sample indexed textures; apply material index operations; resolve scale, palette, and output. | Receives frame, worker, profile, scene texture pointers, and palette from the reference platform. P1/P3/P4/P8 preserve painter order and bypass per-pixel depth testing. |
| Scene exact replay callbacks | Copy immutable commands into worker-owned scratch where exact kernels mutate input, then invoke the existing P1/P3/P4/P8 rasterizer. | Used when enhanced collection, preparation, storage, or tile-bin preflight fails. P2/P5 retain their own exact-eligibility callback contract. |
| `port/demo/voodka/scenes/p6/bump_mapped_face_scene.asm`, `port/demo/voodka/scenes/p7/water_ripple_scene.asm` and water includes | Keep bump-map, phase mixing, ripple update, and palette/page timing. | These paths remain serial indexed effects because they contain no 3D geometry. |

The default camera adapter for P1/P3/P4/P8 computes camera XYZ with double
matrix coefficients and products before legacy integer screen XY narrowing.
The common helper uses the original source sign for the coefficient that maps
source Z into camera Y (`cx*sy*sz - sx*cz`), matching both shared DOS
`ENGINE.ASM` and P4 `prep_rot1/2`. An earlier floating version applied the
opposite sign for P1/P3/P8 and visibly distorted P1's projected head; the
regression test now checks this coefficient in all four scenes.
The transform helper consumes signed int16 source vertices and existing
integer angle units; authored UVs promote from 8.8, while normal-derived UVs
can be calculated in double. The original transforms and UV paths still run
for scene decisions and exact recovery. The projected adapter remains
available for compatibility and uses affine UV interpolation. P3 uses nearest
sampling for both maps and adds raw indices modulo 256. P1 inherits the
configured texture filter; P4/P8 retain per-face palette-index offsets. Exact
callbacks use worker-local scratch so legacy mutable scan converters never
receive renderer-owned immutable commands directly.

Earlier validation for the projected adapter covered P1/P3/P4/P8 material
profiles, indexed pixels, P3 dual-map addition, and exact fallback callbacks.
The camera-input update adds custom near/far/side clipping and perspective-UV
tests. `render.enhanced_p1_scene` through `render.enhanced_p8_scene` omit
`--renderer=enhanced` and all enhanced quality overrides;
`render.exact_opt_out` covers explicit exact selection. The scene smokes verify
startup and execution under the configured defaults. A direct P1 launch also
confirmed the enhanced-default and six-scene geometry messages in
`voodka.log`. Captured P1/P3/P4/P8 frames had nonzero enhanced primitive counts
and zero fallback; selected images were inspected. Three full enhanced-default
playbacks completed before the P1 matrix-sign fix. Their profiled run reached
ModPos 9992, recorded 10,322 geometry presentations and 7,290 compatibility
presentations, and reported zero enhanced fallbacks. The earlier spot review
missed the P1 shape distortion later found in paired checkpoints. After the
fix, a profiled run was manually resumed from a Space pause at ModPos `0x3` and
completed all eight scenes through ModPos 9992. It reported 8,605 geometry
presentations, 8,735 compatibility presentations, and zero fallbacks. These
checks establish full-timeline routing, not image parity or hardware-
independent frame-time claims; detailed timing and intentional scene-transition
waits are documented in
[`ENHANCED_RENDERER.md`](ENHANCED_RENDERER.md#validation-status).
The shipped
`VOODKA.exe` remains exact-only by its assembly-only build contract.

Before the matrix-sign correction, `enhanced_renderer.unit`, default
camera-input launches for P1/P3/P4/P8, and `render.exact_opt_out` passed 6/6.
After the correction, `enhanced_renderer.unit` and default P1/P3/P4/P8 scene
smokes passed 5/5. Paired camera/projected captures were compared by VBL frame
and ModPos; sample images are in
[`camera-input-captures/README.md`](camera-input-captures/README.md). These
captures establish the input-route image changes but do not establish full
timeline or original-DOS parity.

The floating-transform regression test covers double vertex transforms,
fractional translation, normal UV generation, V2 camera submission, and the
source matrix sign for P1/P3/P4/P8. Enhanced P1 captures at ModPos `0x100` and
`0x200` show the broad head/eye silhouette restored rather than collapsed.
At `0x300`, geometry orientation is broadly aligned but the logo differs; the
captures share ModPos and presentation index, but are 10 VBL frames apart.
That overlay-phase comparison needs deterministic VBL replay. The separate P4
floating/legacy pair at ModPos `0x1000` / VBL 918 shows the cave and central
geometry at the expected location. These are checkpoint regressions, not
full-demo visual acceptance. P2/P5 still use Q15 transforms, and
P1/P3/P4/P8 still run their integer paths for scene logic and fallback.

The P5 boundary regression test, `render.enhanced_p5_exit`, exercises the
scene's return at ModPos `0x1b40`. It also guards a stack imbalance found during
full-playback validation: P5 reserved 0x38 bytes for its frame but restored
only 0x28 bytes. Its epilogue now restores the complete frame before returning;
both the default enhanced and explicit exact P5 exit runs pass.

## Current renderer inventory

| Scene | Scene-owned geometry/effect behavior | Behavior that remains explicit |
|---|---|---|
| P1, oko + szklo | Indexed 2D composition with textured triangle calls into `tm_face`; palette fades and image/shape operations. Port: [`eye_glass_scene.asm`](../port/demo/voodka/scenes/p1/eye_glass_scene.asm), [`texture_triangle_rasterizer.asm`](../port/engine/core/render/texture_triangle_rasterizer.asm). | Dissolve/shape sequence, logo selection, and palette timing. |
| P2, swiatynia city | 212-record VR world. Shared camera matrix, visibility, world painter sort, object preparation, face sorting/draw dispatch, then `tm_face`. Port: [`temple_city_scene.asm`](../port/demo/voodka/scenes/p2/temple_city_scene.asm), [`vr_world_render_loop.asm`](../port/demo/voodka/scenes/shared_vr/vr_world_render_loop.asm), [`object_rasterizer.asm`](../port/demo/voodka/scenes/shared_vr/object_rasterizer.asm). | Camera/still selection, world angles, sun, drops, and the stadium's distinct water/picture stage in [`reflective_floor_water.inc`](../port/demo/voodka/scenes/p2/reflective_floor_water.inc). World lighting is baked into indexed assets. |
| P3, tunel + wygibasy | Tunnel/mesh transforms and painter ordering use shared engine routines; a scene-local mapped face routine and palette ramp produce the tunnel image. Port: [`tunnel_wiggles_scene.asm`](../port/demo/voodka/scenes/p3/tunnel_wiggles_scene.asm). | Tunnel lookup/deformation, row/face mapping, palette construction, and scroll/copy order. |
| P4, processorek Nevosolek | Multi-mesh object composition. Reuses engine normal calculation, normal rotation, and sorting, but owns mesh assembly, camera/object transforms, projection, material selection, and draw order. Production raster entry is [`textured_triangle_rasterizer.asm`](../port/demo/voodka/scenes/p4/textured_triangle_rasterizer.asm); [`textured_triangle_raster_reference.h`](../port/demo/voodka/scenes/p4/textured_triangle_raster_reference.h) is its C++ parity model. | Composite mesh offsets, camera path, face palette offset, logo/picture passes, and the legacy painter traversal. |
| P5, torus ustep village | 45-record VR world routed through the same port loop and face mapper as P2. It has its own world/camera data and sort-key shift. Port: [`torus_village_scene.asm`](../port/demo/voodka/scenes/p5/torus_village_scene.asm), [`torus_village_world_records.inc`](../port/demo/voodka/scenes/p5/torus_village_world_records.inc). | Torus morphing, mirror bake, render-to-texture water, and the order of torus, mirror, and water passes in [`water_texture_ripple.inc`](../port/demo/voodka/scenes/p5/water_texture_ripple.inc). |
| P6, gratki | Direct indexed bump-map effect with scene-owned offset/state updates. Port: [`bump_mapped_face_scene.asm`](../port/demo/voodka/scenes/p6/bump_mapped_face_scene.asm). | Bump offsets, source image/palette, and frame-to-frame state. |
| P7, gratki + woda | Height-field ripple update and indexed image mapping; the 160x100 image is expanded to the 320x200 target. Port: [`water_ripple.inc`](../port/demo/voodka/scenes/p7/water_ripple.inc), [`water_ripple_scene.asm`](../port/demo/voodka/scenes/p7/water_ripple_scene.asm). | Seven phase-specific image/palette pairs, page swapping, draw-before-update ordering, and fades. The scene-owned `vk_p7_mix` selects scalar or AVX2 using Engine's generic selected-backend value. |
| P8, nad czerwonym lampa | Multi-group object renderer with shared low-level normal/sort routines, scene-specific transforms and projection, a local `show`/`face` scan converter, normal/environment lookup, sun, flashes, and outro. Port: [`red_lamp_scene.asm`](../port/demo/voodka/scenes/p8/red_lamp_scene.asm), [`rotation.asm`](../port/demo/voodka/scenes/p8/rotation.asm), [`scene_helpers.asm`](../port/demo/voodka/scenes/p8/scene_helpers.asm). | Group transforms, per-face map and palette selection, environment lookup, painter traversal, music-synchronized flashes, and explicit final-image presentation. |

The original sources confirm these are separate families: P1 calls the shared
`tm_face`; P3, P4, and P8 have their own `face` logic; P2/P5 use the VR world
includes; P6/P7 are direct indexed effects. P2/P5 are the only main-demo
scenes with a `World` instance table. P4/P8 are object compositions rather
than VR worlds. The source mirror under `reference/source/` and shipped release
under `reference/release/` remain provenance inputs and are outside any future
implementation scope.

### Per-scene renderer contracts

The following records are the baseline contract for future renderer work.
Each row separates the scene's data and raster semantics from its frame
schedule and backend route. UV precision and winding tests are recorded as
they are encoded at the call boundary; they are not interchangeable just
because more than one path uses scanlines.

#### Data and raster contract

| Scene | Source buffers, target, coordinates, and attributes | Visibility, culling, and ordering | Material and palette contract |
|---|---|---|---|
| **P1 — oko + szklo** | Indexed 320x200 backbuffer; transformed mesh points are projected to signed word screen XY. Each face carries two 8.8 UV values per vertex, built from rotated-normal coordinates with the scene's `(U+128, V+108)<<8` bias. The indexed map is 256x200; separate logo images are blitted by the scene. See [`eye_glass_scene.asm`](../port/demo/voodka/scenes/p1/eye_glass_scene.asm) and [`texture_triangle_rasterizer.asm`](../port/engine/core/render/texture_triangle_rasterizer.asm). | `bit_sort` builds a per-face depth order. `show` applies its signed 16-bit screen-space backface test before `vk_tm_face`; there is no z-buffer. Texture triangles are opaque; zero-as-transparent applies to the separate logo/sprite blit. | One indexed texture through `vk_tm_face`; the palette is `rm_eye.pal`. The dissolve is a pixel operation. The ModPos brightening interval changes the DAC palette, then restores it; it does not rewrite the rendered indices. |
| **P2 — swiatynia city** | 212 48-byte world records instance shared V3D meshes. World/object positions use the legacy ×16 integer unit and angles use 1/1024 turns; V3D face UVs are word U/V pairs. The renderer writes projected faces to the indexed target; P2's stadium water/picture stage has its own surface and buffers. See [`temple_city_scene.asm`](../port/demo/voodka/scenes/p2/temple_city_scene.asm), [`vr_world_render_loop.asm`](../port/demo/voodka/scenes/shared_vr/vr_world_render_loop.asm), and [`WORLD_ARCHITECTURE.md`](WORLD_ARCHITECTURE.md). | Camera-space `zet >= 1` is visible. World painter order is stable far-to-near on low 16-bit depth with shift 0; each object also sorts faces and applies its 16-bit backface test. No depth buffer. | `world+44` selects `textury[]`; world color is baked into the selected texture and `jjdj` palette. The later water/picture pass installs its own palette and is not a world-material lighting pass. |
| **P3 — tunel + wygibasy** | Indexed tunnel lookup (`_yayo` plus `_tableToonel`), `map` and `lgmap` textures, rolling `scr_tab` screens, and a 320x200 output. Projected screen XY are signed words. Mesh faces carry two UV pairs per vertex (both 8.8): the `map` channel and the `lgmap` channel. See [`tunnel_wiggles_scene.asm`](../port/demo/voodka/scenes/p3/tunnel_wiggles_scene.asm). | Shared engine transforms and per-face depth radix sort feed a scene-local face loop. Faces use a signed 16-bit backface test. The face rasterizer clips and scan-converts spans; it has no z-buffer. | The face kernel samples both indexed maps and sums the two texel indices with legacy byte semantics. `jup.pal` expands to the 0..239 ramp and `tn.pal` occupies 240..255. Sprite and tunnel pixels use that same indexed palette. |
| **P4 — processorek Nevosolek** | Composite mesh tables total 567 vertices and 994 faces. Geometry/camera transforms and projection are fixed-point; screen XY are signed words. Face input selects packed 8.8 UVs from `pkt`, normal-derived coordinates, or `pos` according to the face group. The target is the indexed frame target. See [`processor_showcase_scene.asm`](../port/demo/voodka/scenes/p4/processor_showcase_scene.asm) and [`P4_P8_SCENES.md`](P4_P8_SCENES.md). | Face centres are rejected against P4-specific bounds, then sorted by depth. `show` walks the sorted table backwards (far-to-near). Visibility-enabled faces reject a negative 16-bit cross product; visibility-disabled faces bypass that test. No per-pixel depth. | Material groups select `sw`, `v_txr1`, `proc`, or `metal`; the palette is assembled from their indexed ramps. The face's color offset is added to the fetched texel index. The chrome group uses normal/environment lookup, not a dynamic light loop. |
| **P5 — torus ustep village** | 45 48-byte world records use the same ×16 positions, 1/1024-turn angles, V3D word UVs, and indexed target as P2. The live water polygon samples a separate 128x128 ripple/render target, with mirror buffers and the scene's 256x256 water resources. See [`torus_village_scene.asm`](../port/demo/voodka/scenes/p5/torus_village_scene.asm) and [`water_texture_ripple.inc`](../port/demo/voodka/scenes/p5/water_texture_ripple.inc). | Same camera visibility and face rules as the shared P2 path; world sort applies shift 4 before its stable far-to-near painter order. P5's no-depth contract means the water polygon's position in that ordered draw stream matters. | `world+44` selects the texture slot; slot 0 is the live water target. Other surfaces use indexed textures and the P5 world palette. Lighting remains baked. The water/mirror material is scene-specific. |
| **P6 — gratki** | Direct indexed bump pass over the 320x200 target's inner 318x197 area. It reads the bump-gradient table, source picture, and `jaszczur` mask; coordinates are target pixel offsets with neighboring source-pixel samples, not mesh UVs. See [`bump_mapped_face_scene.asm`](../port/demo/voodka/scenes/p6/bump_mapped_face_scene.asm). | No triangle visibility, face culling, or sorting. The row/column traversal and ±128 bump-coordinate clipping define which pixels are written; the border remains outside the effect's write region. | Gradient differences select a texel from the indexed bump table. A nonzero mask selects the second 128-index bank by adding 128. `death.pal` supplies the two banks; the scene fades from white toward the loaded palette. |
| **P7 — gratki + woda** | A 160x100 indexed source image and two signed 16-bit ripple pages feed a 320x200 indexed target (each water cell becomes a 2x2 output block). Page buffers include guarded padding for edge reads. See [`water_ripple_scene.asm`](../port/demo/voodka/scenes/p7/water_ripple_scene.asm) and [`water_ripple.inc`](../port/demo/voodka/scenes/p7/water_ripple.inc). | No geometry culling or depth sort. The page index alternates between ripple buffers; drawing the current page precedes updating the next page. Raster bounds and the padded edge policy are part of the contract. | The ripple field offsets source-image lookup; the result is an index under `woda.pal`. Each of seven phases mixes its own image/palette inputs and issues a white palette flash; the ending fade returns to the mixed palette. |
| **P8 — nad czerwonym lampa** | Composite mesh groups render to the indexed target. Fixed-point object/camera transforms produce signed screen coordinates; projection is scene-specific (`denom = p_z-7600`, `x=((160+32)*p_x)/denom+160`, `y=(-160*p_y)/denom+100`). UVs come from `pos` or rotated normals in 8.8 form. See [`red_lamp_scene.asm`](../port/demo/voodka/scenes/p8/red_lamp_scene.asm), [`scene_helpers.asm`](../port/demo/voodka/scenes/p8/scene_helpers.asm), and [`P4_P8_SCENES.md`](P4_P8_SCENES.md). | Face-centre bounds and key `p_z+8000` feed the painter sort; `show` traverses forwards. Visibility-enabled faces reject a nonpositive 16-bit cross product; the explicitly unflagged ring faces always draw. No z-buffer. | `con3` selects `sw`/`metal`, UV source, and color offset. Metal faces use rotated-normal/environment lookup; fetched indexed colors receive the per-face offset with byte semantics. The working palette has separate `sw` and metal ramps; the outro loads `last.pal`. |

#### Scheduling and backend contract

| Scene | Ordered pass and palette events | Timing/synchronization source | Backend and fallback support |
|---|---|---|---|
| **P1** | Commit the completed backbuffer when the scene phase requests `Ekran`; clear, rotate/project, sort, and rasterize the next mesh; overlay the active logo in its later phase. Brighten/restore the palette only after the indexed frame commit. | `WaitVbl` paces frames; `GetModPos` selects dissolve/logo phases and the `0x0300` palette interval. | Reference default uses the legacy integer/fixed-point transform with camera-space clipping/projection; explicit `--enhanced-transform=floating` selects the shared double transform. `--enhanced-input=projected` retains the projected compatibility route. `--renderer=exact` uses `vk_tm_face`; bounded enhanced failures replay through the P1 exact callback. |
| **P2** | Update camera/world state; render the VR world; draw the sun; wait/present; apply the scheduled palette commit. At the `0x0730` transition, fade to white, show the water picture/flash, then enter the separate Main2 world-and-water sequence. | Audio `GetModPos` selects camera, fade, flash, and phase boundaries; `WaitVbl` provides the retrace cadence. | Reference default submits P2 triangles. The exact route uses `vk_tm_face`; later enhanced setup/binning failures replay exact-eligible commands. Water and effect passes stay scene-specific. |
| **P3** | Per loop, sample ModPos and update the tunnel parameters; build the tunnel lookup and scrolling copy, draw the sun, and present the current rolling-screen image. Then clear and prepare the next mesh frame, transform/sort/draw its dual-texture faces, and roll the screen ring for the next commit. Keep the palette flash at its existing retrace boundary. | One `WaitVbl` per frame; ModPos selects table-driven motion, palette ramp, flash flags, and exit. The port deliberately avoids a second retrace wait in the same iteration. | Reference default uses the shared double Euler transform and V2 camera-space input for both texture-coordinate lanes, then shared clipping/projection. The original integer path remains for scene logic and exact recovery; `--enhanced-transform=legacy` and `--enhanced-input=projected` retain compatibility routes. `--renderer=exact` uses the scene face kernel; resource/budget failures replay exact commands through the P3 callback. |
| **P4** | Wait/sample ModPos; update camera path and composed meshes; rotate/project and cull face centres; rotate normals; sort and draw faces; draw logo; then perform palette/picture outro events at their source positions. | `WaitVbl` plus audio ModPos drive camera records, flashes, and outro gates. | Reference default uses the shared double Euler transform and V2 camera-space input with the source `ENGINE.ASM`/P4 coefficient convention before shared clipping/projection. Original integer work remains for scene logic and exact recovery; `--enhanced-transform=legacy` and `--enhanced-input=projected` retain compatibility routes. `--renderer=exact` uses the bounded P4 rasterizer (NASM in production, C++ parity implementation in reference); enhanced failures replay through its exact callback. |
| **P5** | Run the scene's palette/text intro passes; update camera and morph state; draw the torus from its fixed camera into the screen; bake the mirrored strip into the water target; clear and render the shared VR world, including its water polygon; draw water and update the next ripple page; wait, draw sun, and present. Keep torus, mirror bake, world water polygon, and ripple update tied to the same frame. | `GetModPos` selects flight/fade/scripted camera phases; `WaitVbl` and the scene's frame delta advance morph, angles, and ripple state. | Reference default submits P5 world triangles. Exact fallback remains available for eligible commands; mirror and water passes remain on their dedicated scene kernels. |
| **P6** | Initialize white palette and fade toward `death.pal`; each frame select bump offsets, run `CalculateBump`, wait/present the indexed target, then sample ModPos for exit. | `WaitVbl` controls the per-frame bump animation; `GetModPos` gates fade and scene exit. | Enhanced mode uses compatibility presentation around the exact bump effect; no triangle backend route. |
| **P7** | At each phase boundary, mix/load that phase's images and palette and perform the scheduled flash. Per frame: draw the current water page, calculate the next page, advance the page index, wait/present, then evaluate ModPos and the ending fade. | `WaitVbl` paces page updates; `GetModPos` selects phase, flash, and ending fade boundaries. | Enhanced mode uses compatibility presentation around the exact water effect; no triangle backend route. |
| **P8** | Wait/sample ModPos and perform any flash; consume the camera record; update normal lookup and object/camera transforms; sort/draw faces; draw sun and control pass; advance rotation/fade. Outro pictures and palette changes explicitly present at their source boundaries. | `WaitVbl` drives frames; ModPos selects camera path, music-synchronized flashes, fades, and outro. | Reference default uses the legacy integer/fixed-point transform with camera-space clipping/projection; explicit `--enhanced-transform=floating` selects the shared double transform. `--enhanced-input=projected` retains the projected compatibility route. Enhanced `camera-source-legacy-look-preview` preserves the authored P8 palette response by default; explicit `camera-source-preview` uses neutral ambient fill and camera-point light. Exact rendering remains unchanged. `--renderer=exact` uses its scene-local face kernel; enhanced failures replay through the P8 exact callback. |

Across all rows, the shipped `VOODKA.exe` uses the exact indexed route. In
`VOODKA_REFERENCE.exe`, enhanced geometry is the default for P1/P2/P3/P4/P5/P8;
P6/P7 retain their indexed effects and use the shared compatibility output
handoff. P2/P5 exact replay remains limited to commands whose legacy
visibility decision is available.

Evidence reviewed for the table: the port scene loops and kernel call sites
linked above, [`ASSET_FORMATS.md`](ASSET_FORMATS.md),
[`WORLD_ARCHITECTURE.md`](WORLD_ARCHITECTURE.md),
[`P4_P8_SCENES.md`](P4_P8_SCENES.md),
[`FLASH_EFFECTS.md`](FLASH_EFFECTS.md), and
[`ENHANCED_RENDERER.md`](ENHANCED_RENDERER.md). Inference was not used to
normalize scene-specific arithmetic: where equivalent behavior has not been
proven, the table records separate UV, palette, culling, or pass rules.

### Other renderer implementations

- The **exact port** is NASM x64, including the platform-facing raster entry
  points. The shipped `VOODKA.exe` uses it.
- The **enhanced renderer** is a tiled C++ path in
  [`enhanced_renderer.cpp`](../port/platform/enhanced_renderer.cpp). P2/P5
  submit world geometry; P1/P3/P4/P8 submit camera-space triangles by default
  and keep a projected compatibility mode. Their materials use
  [`projected_scene_profile.cpp`](../port/demo/voodka/reference/projected_scene_profile.cpp).
  P6/P7 retain indexed effect kernels. It is the reference executable's
  default, with `--renderer=exact` as an explicit opt-out. The shipped
  `VOODKA.exe` remains the separate exact-only assembly target.
- [`render_state.h`](../port/engine/core/render/render_state.h) and
  [`render_state.inc`](../port/engine/core/render/render_state.inc) define the
  generic Engine frame, material, effect, triangle, worker, and versioned view
  ABIs. Demo scene IDs, P2/P5 world profiles, pass/depth plans, P4/P8 mesh
  plans, and indexed-effect compatibility profiles live in
  [`demo_render_contract.h`](../port/demo/voodka/render/demo_render_contract.h)
  and its NASM include. The established offsets are preserved.
  The enhanced API also has versioned texture, sampler, quality, and output records in
  [`enhanced_renderer.h`](../port/platform/enhanced_renderer.h).
- The **V3D asset viewer** is a separate Win32/D3D11 diagnostic renderer with
  its own parser and GPU depth/raster behavior. It is useful for asset
  inspection, but its shading and depth rules are not the demo's visual
  contract. The original `VIRTUAL` viewer is a development harness; the port
  currently uses its world packer and decode/check path rather than a second
  gameplay renderer.
- `tools/validate` contains reference models and probes. They are validation
  dependencies, not production renderer modules. Keep this separation so a
  test oracle does not become a hidden runtime dependency.

## Findings

### 1. Shared math is split between shared files and scene-local implementations

The original `CODE/INC/ENGINE.ASM` provides reusable normal calculation,
rotation, normal rotation, and face sorting. P2/P5 also share the VIRTUAL
camera, object, visibility, and texture-mapping pipeline. The port improves
this boundary with `vr_world_render_loop.asm` and `object_rasterizer.asm`, which are already common to
both worlds.

Other code repeats similar work with different arithmetic contracts. P4 and
P8 build related object/camera matrices and both sort/project face groups, but
use different bounds, projection constants, traversal direction, and scene
materials. P3 has its own tunnel transform/map path. P1 and P2/P5 can reuse
`vk_tm_face`; P3/P4/P8 each retain a scene-specific triangle scan converter.
P4's production NASM raster and its C++ parity model are a deliberate second
implementation for cross-checking, not a reason to add a third copy.

**Recommendation:** consolidate policy and shared edge/span mechanics where
parity proves equivalence. Keep scene-specific projection, texture fetch,
palette arithmetic, coverage, and draw-order choices as explicit policies or
specialized kernels. Do not replace all four texture paths with one generic
per-pixel callback.

### 2. P2/P5 share a profile-driven world pipeline

The original P2/P5 loop differences are now explicit immutable data. Each
scene passes a `VoodkaVrWorldProfileV1` to
`vk_vr_world_render_frame_profiled`; the shared loop still packs positions to
worker scratch, computes the exact legacy visibility/depth values, writes the
visibility field back, stably sorts record indices, resolves object and
texture slots, and prepares/draws each object. Native scene calls no longer
depend on `virsort_shift` ambient state.

The ten-argument `vk_vr_world_render_frame` entry and the original
`vk_virsort` entry remain compatibility adapters. They preserve the old
global-shift behavior for callers that still use those ABIs. P2/P5 scene code
uses the explicit profile entry, so this compatibility state is outside their
frame path.

### 3. Raster state and geometry contracts vary by scene

`tm_face`, P3's face mapper, P4's bounded scan converter, and P8's local face
routine all do scan conversion and indexed texture writes, but their inputs
and rules differ: screen coordinate width, packed UV precision, clipping,
texture addressing, shade/index adjustment, and overflow behavior. P4/P8 also
use different backface conditions and painter traversal details. P2/P5 have
per-object and per-world sorting; P4/P8 use their own face sort and draw
sequence. The enhanced path can use a z-buffer, while exact scenes rely on
their legacy order.

**Recommendation:** define a common triangle/material description at the
boundary, but select a raster policy once per batch or material. Preserve the
legacy path's exact primitive order and specialized raster kernels. In the
enhanced backend, retain `draw_sequence` for painter mode and parallelize only
work whose output is independent or whose per-tile order is stable.

### 4. Texture, material, and lighting semantics are not uniform

Exact scenes resolve DOS selectors through the port's selector table and use
scene-owned indexed texture layouts. The enhanced renderer has a richer,
versioned texture view that can describe indexed or RGB data, row stride,
palette/content identity, mip levels, transforms, and sampler state. These
contracts are not interchangeable without an adapter. Likewise, P2/P5 world
illumination is largely baked into palettes/textures; P4/P8 use palette ramps
or normal/environment lookups; P3 builds a scene palette ramp. None of this is
a conventional shared dynamic-lighting model.

**Recommendation:** use a material descriptor that states the actual indexed
operation (`raw index`, `lookup`, `add/wrap index`, or `palette ramp`) and the
texture/sampler semantics. Keep “lighting” as an optional material operation,
not a required stage. Adapt selector-backed legacy resources to read-only
views without copying their bytes. Keep the existing enhanced texture ABI
versioned and enhanced-only until a compatibility adapter has parity evidence.

### 5. Effects are coupled to scene timing and target layout

The three water implementations are deliberately different: P2's stadium
strip/picture water, P5's 128x128 ripple and render-to-texture mirror, and
P7's 160x100 indexed height field. P6's bump map and P3's tunnel mapping are
also effects, not ordinary geometry. Several scenes update palettes and
present at sub-frame points for flashes or outros.

**Recommendation:** share the pass context, target/scratch ownership, and
small verified helpers. Keep each effect's update and draw sequence as a
scene-owned pass recipe. Do not merge the three water simulations or move
palette commits across their existing wait/present boundaries.

### 6. Mutable state and language boundaries need an explicit owner

The port has already moved mutable texture scan state into per-worker scratch
for `vk_tm_face`, while scene state and some engine configuration remain
module globals. `VoodkaRenderFrameContext` is shared by NASM and C++ using
parallel field definitions. Selector handles, 32-bit arena offsets, and
64-bit pointers also cross these boundaries.

**Recommendation:** make per-frame and per-worker ownership explicit. Treat
the existing `render_state` record as a legacy ABI; add new sized/versioned
sidecar records instead of silently changing its offsets. Keep all address
resolution in adapters, before hot loops. Do not let renderer kernels read
audio/timeline services or change scene state.

### 7. Historical audit: enhanced coverage initially meant presentation coverage

At the time of this earlier audit, the enhanced CLI routed all presented frames
through a common output handoff, but only P2/P5 fed native scene geometry to the
tiled triangle renderer. The other six scenes used a lossless compatibility
adapter around their existing indexed output. The boundary was correctly
described as separate geometry and effect capabilities.

**Historical recommendation:** publish per-scene capability flags (geometry
backend, filtering, output mode, fallback support), add adapters against scene
contracts, and keep compatibility presentation for indexed effects. The
2026-11-21 implementation above follows this boundary: it adds projected
adapters for P1/P3/P4/P8, leaves P2/P5 on the world route, and keeps P6/P7 on
their indexed effects.

## Proposed architecture

```mermaid
flowchart TD
    T[ModPos and retrace tick] --> S[Scene state and script]
    S --> A[Scene adapter and static render profile]
    A --> P[Ordered pass list]
    P --> G[Geometry preparation: transform, cull, sort]
    P --> E[Indexed effect kernels: tunnel, bump, water, overlays]
    G --> R[Raster/material interface]
    R --> X[Exact NASM kernels]
    R --> H[Optional tiled enhanced backend]
    E --> C[Indexed target and palette operations]
    X --> C
    H --> C
    C --> O[Resolve, palette commit, record, present]
```

Use a small, ordered pass list rather than a general-purpose render graph.
There are eight authored scripts and a small set of fixed effects; arbitrary
graph scheduling would add indirection without helping the critical path. A
profile can describe the supported pass order and data choices, while the
scene still advances its own script and effects on the original ModPos/VBL
cadence.

### Module responsibilities

| Module | Owns | Must not own |
|---|---|---|
| Scene driver (`port/demo/voodka/scenes/p1/` through `p8/`) | ModPos state, camera/morph/bump/water state, asset selection, ordered scene passes and explicit palette/present events. | Generic raster math or backend allocation policy. |
| Scene adapter/profile | Converts the legacy world/object/effect records into explicit frame, material, and command inputs; declares projection, culling, sort, raster, and output policies. | Asset ownership, simulation advancement, or per-pixel behavior. |
| Transform/visibility/sort | Fixed-point transforms, camera-space visibility, projection setup, object/face sort helpers. SIMD implementation selected once at setup. | Scene timeline or texture/palette state. |
| Raster kernels | Coverage, clipping, interpolation, texture lookup, index/palette operations. Exact kernels specialize legacy contracts; enhanced kernel implements its own quality contract. | Platform services, scene switches, or implicit global target selection. |
| Material/resource adapter | Read-only texture view, format, dimensions/stride, palette identity, sampler, indexed shade/lookup operations, resource lifetime. | Decoding archive formats in the pixel loop or forcing RGB conversion on exact mode. |
| Effect kernels | Specialized tunnel, bump, water, sprite, and image operations using explicit frame/effect resources. | Owning ModPos/VBL timing or reordering palette/present events. |
| Frame/output service | Logical indexed target, palette state/epoch, output resolve, frame recording, and one presentation boundary. | Changing scene state or changing the 320x200 logical scene contract. |
| Validation tools | Golden/cross-check references, probes, render captures, and diagnostics. | Production calls or scene-specific runtime behavior. |

### Interfaces

Keep the cross-language boundary C-compatible and versioned. These records
are a target contract, not a request to rewrite the current ABI in one step.

1. **Frame descriptor:** a sized/versioned sidecar to
   `VoodkaRenderFrameContext`, with frame ID, 320x200 dimensions and pitch,
   target/palette views, palette epoch, selected backend/output mode, and
   scene-supplied tick metadata. The scene supplies its existing ModPos and
   retrace delta; the renderer never samples audio or advances time.
2. **Scene profile:** a static descriptor chosen once per scene/pass. Include
   transform/projection variant and constants, clipping bounds, culling rule,
   face/world sort mode and key shift, painter direction/tie rule, raster
   coverage/UV mode, material operations, and supported backend/output
   capabilities. Validate enum values and ranges at scene setup.
3. **Material view:** immutable texture view plus format/dimensions/stride,
   wrap/filter policy, optional palette or lookup table, and a compact indexed
   shading operation. Existing DOS selectors are resolved by the scene
   adapter. Existing `VoodkaEnhancedTextureViewV1` remains the enhanced
   adapter's richer view; do not pass selector handles into the enhanced
   sampler.
4. **Geometry input:** contiguous arrays or a stream of typed vertices and
   triangles with explicit coordinate space, packed attributes, material ID,
   and draw sequence. P2/P5 can adapt their existing objects/world records;
   P4/P8 need mesh-group adapters and must not be forced into the 48-byte
   world-instance format.
5. **Effect input:** effect kind, immutable resources, writable target, bounded
   scratch/page state, and scene-provided phase. Preserve current call order
   for stateful effects such as draw/update water. Do not route an effect
   through geometry just to satisfy one API.
6. **Backend operations:** `begin_frame`, `submit_geometry` (batch or stream),
   `run_effect`, and `end_frame` are pass-level operations. The exact NASM
   backend can keep direct calls and stream triangles; enhanced mode can
   collect/bucket commands. Backend selection happens once per frame/pass,
   not once per pixel. No C++ virtual call, heap allocation, or capability
   switch belongs in an inner raster loop.
7. **Presentation:** preserve the existing `vk_present_frame` boundary and
   the current indexed output. Optional RGBA/dither resolve remains an
   enhanced-only capability until a separate product decision changes that.
   Represent flash/outro palette transitions as ordered commit events, not a
   single end-of-frame palette snapshot.

Use integer IDs and fixed-width fields in ABI records. Keep NASM offset
constants beside C declarations and add compile-time size/offset checks for
each new version. Pointer ownership must be explicit: views remain valid and
immutable through the end of their submitted frame, while writable targets
and scratch belong to the frame/worker owner.

### Dependencies and configuration

Allowed dependency direction:

```text
scene script -> scene adapter/profile -> renderer interfaces -> kernels
                                            |                    |
                                            +-> resource views   +-> frame-owned scratch
platform timing/presentation -------------------------------> frame boundary
validation tools -> interfaces and pure/reference kernels (never runtime)
```

Renderer kernels should not depend on `parts/pN`, `GetModPos`, EOS dispatch,
windowing, audio, or archive packing. Scene adapters may depend on legacy
asset layouts and engine records. The platform owns timing and presentation;
it reports tick inputs but does not decide visual scene order.

Configuration should be data-driven at scene setup and pass boundaries:

- Store the default exact profile as constant data close to the adapter. Keep
  enhanced quality choices in the existing renderer options and CLI.
- Encode differences as small validated enums/parameters. Examples include
  P2/P5 `virsort_shift`, P4/P8 projection constants and face traversal, and
  indexed material operations. Avoid free-form scripts or string lookup in
  the hot path.
- Resolve selectors, offsets, and resource versions before rendering; cache
  immutable views for the scene lifetime. A changed texture/palette content
  identity must invalidate only its dependent enhanced caches.
- Allow each scene to declare `exact`, `enhanced geometry`, and
  `compatibility presentation` capabilities separately. Unsupported enhanced
  features or allocation/binning failure must leave a complete exact frame
  available for fallback; do not mix a partially written enhanced frame with
  exact pixels.

## Performance, memory, and fidelity rules

- Keep the current 64 MB arena and 32-bit relative offsets as compatibility
  storage. Resolve them once at the adapter boundary. Keep the two fixed
  backbuffer/framebuffer overlays and 320x200 indexed target semantics.
- Preallocate bounded command, tile-bin, and per-worker scratch only for the
  selected backend. Reuse it across frames. The exact renderer should keep
  streaming directly from scene records where collection would add a copy.
- Use contiguous arrays/SoA for bulk transform and visibility work. Keep
  scalar fallbacks and select SIMD before the frame; the current scalar/AVX2
  transform and visibility paths and enhanced scalar/SSE2/AVX2 filter paths
  are useful examples of this boundary.
- Retain integer widths, sign extension, truncation, wrap, and divide behavior
  in exact policies. Do not convert exact scene math to float as a cleanup.
- Treat depth testing, perspective-correct UV, bilinear/mip/EWA sampling,
  supersampling, and truecolor output as enhanced capabilities. They can
  change the original's coverage or indexed palette result and must remain
  explicitly selected.
- Preserve P2/P5 object sort plus per-object face sort, P4/P8 face traversal,
  and scene-specific transparency/index rules. Parallel workers may own
  disjoint tiles, but each tile must retain stable command order where
  blending or painter behavior is visible.
- Palette values and palette commits are render inputs. Preserve six-bit DAC
  conversion, palette epoch/cache invalidation, and flash timing. Do not
  combine a transient palette flash into a later frame resolve.
- Keep effect simulation and draw passes bounded and scene-owned. P5's water
  mirror bake ordering and P7's draw-then-update page cadence are observable
  behavior, not scheduling suggestions.

## Prioritized implementation checklist

The tasks below can be delivered independently. Each starts with no visual
change and leaves the exact path selectable. Remove or replace legacy code
only after its callers and parity obligations are clear.

### P0 — Record contracts and establish per-scene evidence

- [x] Create a renderer contract table for every scene: source buffers,
  coordinate/UV formats, sort/cull rule, material operation, palette events,
  pass order, timing source, and fallback support. Recorded in
  [Per-scene renderer contracts](#per-scene-renderer-contracts), checked against
  the current scene sources and active renderer documents.
- [x] Capture exact indexed frames and palettes at scene entry/exit and at
  visually sensitive points: P2/P5 water transitions, P3 palette ramp, P4/P8
  camera changes, and P8 flashes/outro. Record ModPos and retrace frame beside
  each capture. The curated records and timing sidecars are in
  [`reference/captures/renderer-contract-baseline`](../reference/captures/renderer-contract-baseline/README.md).
- [x] Separate acceptance labels: math/kernel equality, indexed-frame
  equality, palette/timing equality, enhanced visual quality, runtime
  stability, and performance. CTest labels are orthogonal to unit/integration
  suites; host-sensitive performance tests are opt-in. Coverage limits are
  recorded below so a build or smoke run cannot imply all six.
- [x] Keep the source mirror and release tree read-only; this change touched
  only `port/` and `docs/`, and the protected source/release trees were verified
  unchanged.

#### Completed capture baseline decisions

The baseline contains 44 named indexed-frame-plus-palette samples across eight
scene-selector runs. Each frame record is 64,768 bytes (320x200 indices plus a
768-byte DAC palette); each has a `frames2img` preview. Eight complete
per-present CSV sidecars preserve the join from `present_index` to actual
ModPos, VBL retrace counter, and QPC time. The full source raw streams are
represented by their SHA-256 and frame/byte counts in `capture_runs.csv`; only
the selected records are retained to keep the checked-in fixture compact.

| Scene | Presents in source run | Observed ModPos range | Median interval between recorded presents |
|---|---:|---|---:|
| P1 | 1,900 | `0x0010`–`0x0400` | 15,695 µs |
| P2 | 3,534 | `0x0400`–`0x0B3F` | 15,943 µs |
| P3 | 955 | `0x0C00`–`0x0D3E` | 15,929 µs |
| P4 | 2,646 | `0x0E00`–`0x133E` | 15,982 µs |
| P5 | 3,433 | `0x1400`–`0x1B3F` | 14,285 µs |
| P6 | 461 | `0x1C00`–`0x1C3F` | 15,981 µs |
| P7 | 1,809 | `0x1D00`–`0x203E` | 15,979 µs |
| P8 | 3,130 | `0x2100`–`0x2708` | 15,975 µs |

These intervals describe the capture environment and are retained for timing
context; they are not a renderer performance comparison. VBL and QPC counters
are process-local, so the ModPos/sample-index join is the cross-run key. A
scene's first recorded frame is the first explicit presentation after the
direct selector reaches its seek position. Invalid row-`0x40` seek positions
advance to the next valid tracker order; P5's final intro row `0x153F` is
followed by its first live-water presentation at `0x1600`. P4's last presented
frame is `0x133E`; its next scene boundary is `0x1400`.

All runs used `VOODKA_REFERENCE.exe --renderer=exact --libxmp-audio`; enhanced
geometry and filtering were not enabled. The reference build uses the C++
presenter and its paired C++ P4 raster parity model, while the shipped
executable uses the production NASM P4 raster. P4 capture output is therefore
an exact-mode reference fixture, not a replacement for the
`processorek_nevosolek.raster` production-kernel comparison. Per-present
recording also does not represent analog palette changes that exist only
between explicit presentations. These constraints are recorded with the
fixture in its README.

`renderer_contract_baseline.integrity` validates that all scenes and required
event samples are present, frame and palette hashes match, the selected
`present_index` maps back to the recorded ModPos/VBL/QPC row, and every PNG
decodes to the exact RGB expansion of its indexed record and palette. The
Release unit suite passed 37/37 tests; the P4 production raster comparison and
live-scene smoke also passed, and the previews were visually inspected. The
QPC intervals are synchronized presentation cadence, not an uncapped kernel
throughput benchmark.

#### Acceptance labels and evidence boundaries

The CTest labels are independent of `unit`, `integration`, and host-capability
labels. Select one evidence class with `ctest -L`; do not infer another class
from a successful build or smoke test.

| Acceptance label | Current evidence | What it does not establish |
|---|---|---|
| `math-kernel-equality` | Engine, transform, projection, visibility, P2/P5 world, and P4 NASM/C++ raster cross-checks. | Complete scene images, palette schedules, or runtime stability. |
| `indexed-frame-equality` | Scalar/AVX2 deterministic 320x200 index-plus-palette replay and enhanced serial/parallel output equality. | Equality of every live P1–P8 scene against the captured scene samples. `renderer_contract_baseline.integrity` validates fixture bytes and previews; it does not rerender the scenes. |
| `palette-timing-equality` | Palette-range/assets plus tracker trace/tick, QPC timer, and wait-VBL/ModPos component oracles. | Per-scene runtime palette-write sequences matched to every ModPos/retrace checkpoint. |
| `enhanced-visual-quality` | Enhanced renderer synthetic reference-image metrics, filter quality budgets, and deterministic output checks. | Whole-scene visual approval for enhanced geometry in P1/P2/P3/P4/P5/P8 or indexed-effect output in P6/P7. |
| `runtime-stability` | Production P4 smoke, P1–P8 reference scene smokes, and selected Win32/audio lifecycle and long-run probes. | Pixel fidelity, all-scene production playback for the full soundtrack, or performance. |
| `performance` | Opt-in Release benchmarks for scalar/AVX2 CPU kernels, enhanced tiled rendering, and P2/P5 world-loop trace traversal. | A pass/fail speedup threshold; the world-loop trace excludes object preparation, face drawing, and rasterization. Retain output and compare the same host/build/workload. |

The first five labels are available in the normal build. Register the
host-sensitive benchmarks with `VOODKA_REGISTER_PERFORMANCE_TESTS=ON`; they
remain outside the default unit and integration suites. The baseline artifact
and current component tests intentionally expose the remaining all-scene frame
and palette/timing comparison gaps instead of treating artifact integrity or a
scene launch as proof of those properties.

Label verification ran math/kernel (17/17), indexed-frame (2/2), palette/timing
(8/8), enhanced visual quality (1/1), and the original two opt-in renderer
benchmarks. The P2/P5 world-profile trace benchmark added below also passed. The
runtime label lists 24 tests; the P4 production scene smoke passed during this
verification, while the complete runtime group was not run here. On the AMD
Ryzen 5 3600 Release host, the synthetic P7 mix benchmark reported 26.15x
AVX2/scalar speedup while the transform cases were slower with AVX2. The
enhanced mixed-triangle benchmark reported 8-worker/serial median speedups of
4.91x, 4.75x, and 4.65x at 320x200, 640x400, and 1280x800; worker checksums
matched at each scale. This single host-specific synthetic run does not set a
scene performance threshold or prove whole-demo speedup.

### P1 — Make the existing P2/P5 profile explicit

- [x] Add a sized profile for world stride/layout, visibility threshold,
  sort shift/direction, and object/texture slot mapping.
- [x] Pass the profile through `vk_vr_world_render_frame_profiled`; migrate
  P2/P5 scene callers and retain the old ten-argument entry as a compatibility
  wrapper. Native P2/P5 paths no longer read or write `virsort_shift`; the
  legacy wrapper and `vk_virsort` keep the old global behavior for ABI users.
- [x] Preserve visibility write-back, stable ordering, and P5's per-instance
  texture-0 water polygon behavior.
- [x] Test P2/P5 records and draw traces independently from raster output and
  compare representative exact frames.

#### P1 implementation decisions and evidence

`VoodkaVrWorldProfileV1` is an 80-byte versioned C/NASM contract declared in
[`demo_render_contract.h`](../port/demo/voodka/render/demo_render_contract.h)
and mirrored in
[`demo_render_contract.inc`](../port/demo/voodka/render/demo_render_contract.inc).
C++ size/offset assertions and the shared C/NASM manifest guard the layout.
Immutable P2/P5 descriptors live in
[`world_profile.asm`](../port/demo/voodka/scenes/shared_vr/world_profile.asm): both use a
48-byte record, visibility at `+0`, XYZ at `+4/+8/+12`, object slot at `+16`,
texture slot at `+44`, and angles at `+20`. Both retain visibility threshold 1,
stable far-to-near painter order, four-byte object entries (four slots),
two-byte texture selectors (ten slots), and the existing 256-record worker
capacity. P2 uses key shift 0; P5 uses shift 4.

[`vr_world_render_loop.asm`](../port/demo/voodka/scenes/shared_vr/vr_world_render_loop.asm) validates the sized profile,
table strides/counts, record offsets, and worker capacity before touching
scene state. It copies the descriptor values into the existing worker-owned
scratch, then uses the unchanged fixed-point visibility kernel and stable
sort. Visibility is written back at the configured field. Non-default
thresholds reuse the exact depth output and recompute only the visibility
flags. The native loop allocates no per-frame memory. Invalid profile/workspace
inputs return failure before frame mutation. The compatibility wrapper uses
a local profile copy and preserves the prior global shift behavior; only the
old ABI can still use that ambient state.

P2 and P5 pass their immutable profiles directly from their scene adapters.
P5 still resolves record type 0 through `textury[0]`; its mirror bake,
per-instance water polygon, draw, and ripple-update order remain in
[`torus_village_scene.asm`](../port/demo/voodka/scenes/p5/torus_village_scene.asm).

`vr_world_loop.crosscheck` now compares the real 212-record P2 and 45-record
P5 tables against an independent C++ visibility/sort/dispatch reference. It
also covers both legacy shifts, a custom 64-byte record with non-default
offsets/threshold/sort direction/table strides/biases, and rejection of
invalid size, version, stride, field range, shift, direction, capacity, and
render-base inputs. This trace test does not invoke rasterization. `render.enhanced_p2_scene`,
`render.enhanced_p5_scene`, and the P4 production smoke passed.

Exact-mode checks against the pre-change `HEAD` build matched P2 entry
(`46ca48c0a4bab0d98b07e88d88c3a5a0780eb5550e3f673b8708be0295938a28`) and P5
entry (`e40838cc1c882445499e779c7da0aaece502c8bb41cdc0a322501f92dd2eaaa6`).
Across bounded P5 entry-to-water runs, 826 of 849 frames sharing the same
`present_index`/ModPos/VBL tuple were byte-identical; all 23 differing frames
were in the unchanged intro before ModPos `0x1600`. At the first live-water
boundary (`ModPos 0x1600`, present index 804, VBL 917), the old and profiled
builds matched exactly (`286bf2e41cf813196ea0bcd4b3268245c726eae9b19deca9efbb30796f57b24f`).
The checked-in live-water sample was captured two retraces later in a different
run, so its hash is not directly comparable without aligning the recorded
frame/timing tuple.

The opt-in `vr_world_loop.performance` trace benchmark's latest Release sample
measured median profiled traversal at 29.7 microseconds for P2's 212 records
and 1.52 microseconds for P5's 45 records. It includes setup validation,
visibility, stable ordering, and trace dispatch; it excludes object
preparation, face drawing, and rasterization and sets no global performance
threshold. A repeat on this host measured 28.1 and 1.42 microseconds
respectively, so these figures are workload evidence rather than a pass/fail
budget.

### P2 — Formalize frame and resource views

- [x] Add versioned sidecar frame/profile/material records without changing
  existing `render_state.h`/`.inc` offsets.
- [x] Make current target, palette epoch, texture format/stride, sampler, and
  lifetime explicit at scene adapter entry. Resolve selector handles and
  arena offsets once.
- [x] Add one shared adapter for legacy indexed resources and a separate
  adapter to `VoodkaEnhancedTextureViewV1`; do not duplicate archive decoding
  in renderer code.
- [x] Add C/NASM layout checks and invalid-version/range checks at setup, not
  inside pixel loops.

#### P2 sidecar schema decisions and evidence

Added `VoodkaRenderFrameDescV1` (96 bytes), `VoodkaRenderSceneProfileV1`
(120 bytes), `VoodkaRenderTargetViewV1` (48 bytes),
`VoodkaRenderPaletteViewV1` (48 bytes), `VoodkaRenderTextureViewV1` (64
bytes), and `VoodkaRenderMaterialViewV1` (88 bytes) in
[`render_state.h`](../port/engine/core/render/render_state.h). Their matching NASM
sizes, IDs, and field offsets are appended to
[`render_state.inc`](../port/engine/core/render/render_state.inc); existing frame,
material, worker, and P2/P5 profile offsets were not changed.

The frame sidecar carries scene-supplied ModPos/retrace values, logical output
dimensions, selected backend/output IDs, palette epoch, and pointers to target,
palette, scene profile, and frame-lifetime materials. The scene profile carries
backend/output capability masks, policy IDs, half-open clip bounds, sort
policy, and immutable fixed-point transform/projection constant arrays.
Resource views specify byte lengths, extents, byte strides, formats, and
content identities; material views select texture/palette/lookup views,
sampling policy, and indexed shading operation. Descriptor and resource
lifetime rules are stated beside the types. The IDs for indexed/RGB formats,
sampler filters, wrap modes, and output modes agree with the existing enhanced
renderer IDs.

`renderer_contract.layout` builds a test-only NASM manifest and compares every
V1 field offset and record size with C++ `sizeof`/`offsetof`, plus the shared
policy IDs. The existing `VoodkaRenderFrameContext` and `VoodkaRenderMaterial`
remain the established draw call records. The P2/P5 scene entry populates the
sidecars at the frame boundary, and the enhanced submission adapter consumes
the prepared texture/sampler views by material index. The established material
record remains the exact fallback input.

The Release build completed and all 38 unit tests passed. The exact-mode entry
records still match the checked-in baseline byte-for-byte: P2 at ModPos
`0x0400` hashes to
`46ca48c0a4bab0d98b07e88d88c3a5a0780eb5550e3f673b8708be0295938a28`; P5 at
`0x1400` hashes to
`e40838cc1c882445499e779c7da0aaece502c8bb41cdc0a322501f92dd2eaaa6`.
`render.assembly_p4_scene`, both enhanced P2/P5 scene smokes, and the
`vr_world_loop.performance` trace benchmark also passed. It exercises world
traversal and is not a performance claim for adapter setup or the new
descriptors. The layout and setup-validation details for P2 item 4 are recorded
below.

#### P2 scene adapter decisions and evidence

`vk_vr_world_render_frame_scene_v1` adds scene ID, ModPos, and retrace delta to
the P2/P5 call boundary while the existing profiled entry retains its ABI for
other callers. P2/P5 pass their current timing values directly; the renderer
does not query audio state or advance scene timing. The shared world loop
validates the ten-slot profile once, resolves each selector through
`sel_base_table` into fixed worker scratch once per frame, and uses the cached
pointer during object dispatch. Selector values outside the 512-entry table
and profiles with a different slot count are rejected during setup. Archive
loading and selector allocation remain scene-owned; no archive decoder or
per-object selector lookup was added to the renderer.

The enhanced scene entry accepts P2/P5 only and checks the profile version,
sort policy, texture table stride/count, and logical frame dimensions before
starting. Its target view selects `current_target` when supplied and otherwise
uses `backbuffer`, retaining the frame pitch and byte extent needed for the
last logical row. It snapshots the renderer's DAC RGB6 palette and epoch,
then describes each populated world texture as 256x256 INDEX8 with a 256-byte
row stride. Empty selector slots carry empty pixel extents. Scene materials
retain the legacy shading operation, inherit the configured filter, and use
repeat wrapping. Fixed renderer-owned arrays keep descriptor addresses stable
for the active frame; they are invalidated at `vk_enhanced_end_frame`, while
the underlying texture bytes retain their scene-owned lifetime.

The exact-only binary supplies a matching no-enhanced stub. P2/P5 use the new
scene entry in both modes, but only enhanced frames create the sidecar and
submit enhanced geometry; exact mode retains the existing raster output. No
heap allocation or per-pixel work was added for descriptor construction, and
the bounded selector cache replaces repeated selector-table lookups while
walking visible objects.

The scene contract self-test covers a separate current-target buffer with a
324-byte row stride, target byte length/format, palette bytes and epoch,
texture dimensions/stride/format/palette dependency, sampler policy, scene
timing/profile, and descriptor lifetime through frame end. It also rejects an
unsupported scene and an over-capacity slot range. On 2026-11-21, the Release
build and all 38 unit tests passed; `vr_world_loop.performance` passed. The
focused `vr_world_loop.crosscheck`, `renderer_contract.layout`,
`render.assembly_p4_scene`, and enhanced P2/P5 scene smokes passed. Exact-mode
P2 at ModPos `0x0400` and P5 at `0x1400` remained byte-identical to their
checked-in baselines. Enhanced P2 at `0x0400` submitted 1,065 primitives with
no fallback; enhanced P5 at `0x1601` submitted 309 with no fallback. The
world-loop benchmark does not isolate selector caching, so these results make
no quantitative performance claim for that optimization.

#### P2 resource adapter decisions and evidence

[`render_resource_adapter.h`](../port/platform/render_resource_adapter.h) and
[`render_resource_adapter.cpp`](../port/platform/render_resource_adapter.cpp)
now own the resource boundary. `makeLegacyIndexedTextureViewV1` describes
already-resolved INDEX8 bytes with explicit dimensions, row stride, byte length,
content identity, and palette epoch. It validates the last-row byte extent
with overflow checks and does not load or copy archive data. The enhanced
adapter maps that generic view to `VoodkaEnhancedTextureViewV1`, including the
separate enhanced format ID and cache identity; RGB/RGBA views are rejected by
the current enhanced sampler, which accepts INDEX8 only. Sampler filter and
wrap IDs are mapped explicitly. Shared storage validation is also used by the
enhanced texture/mip validator, avoiding a second stride/extent implementation.

P2/P5 build enhanced texture and sampler views once into fixed per-frame
storage. `vr_world_render_loop.asm` carries the profile-validated texture slot through the
existing `VoodkaRenderTriangle.material_index`; `object_rasterizer.asm` sets it for
enhanced submissions. The submit adapter indexes the prepared view directly,
so the P2/P5 triangle path does not scan texture pointers or resolve selectors
per face. View and sampler validation sets a fixed per-slot validity mask at
setup, avoiding a full descriptor walk for each submitted face. Existing
callers without a scene frame contract go through the same legacy INDEX8 and
enhanced-view adapters. The established C records and
archive-loading ownership are unchanged. A zero texture content identity
retains the legacy base-level-only mip behavior rather than inventing a cache
identity from a reusable pointer.

The self-test covers padded INDEX8 storage, format/identity/epoch mapping,
sampler mapping, short buffers, undersized strides, unsupported RGB, invalid
samplers, and unchanged outputs after rejected conversions. Its P5 contract
case gives slot 3 a valid texture while slot 0 is empty, submits with material
index 3, and verifies one prepared primitive, indexed reads, and no fallback.
It then compares every indexed pixel with the legacy-submit adapter under the
same triangle, texture, palette, and initial target. The Release exact-only and
reference targets build; all 38 unit tests, `enhanced_renderer.parallel`,
both enhanced P2/P5 scene smokes, and `vr_world_loop.performance` pass.

`enhanced_renderer_bench --output-modes` completed its five-sample workload
through the legacy submit adapter on a Ryzen 5 3600 Release build. Median frame
times were 15.376 ms indexed, 25.941 ms ordered-dither, and 22.094 ms RGBA8 at
320x200; at 1280x800 they were 236.949, 250.621, and 248.131 ms respectively.
These are current-host workload measurements, not a before/after speedup
claim. A P2 frame at ModPos `0x0400` matched the pre-adapter capture
byte-for-byte (SHA-256
`30a5fd4cdd1311fc45c1d1c9872edfc55ef4fe7c514231b324d52ab1ab488819`). P5's
live `0x1601` capture remained fallback-free. Two repeated live P5 captures
at that ModPos differed by 501 indexed pixels despite equal primitive and
sample counters; their QPC/retrace timing differed, so ModPos alone is not a
deterministic whole-scene image oracle. The synthetic same-input parity check
is the pixel-exact adapter evidence for this item.

#### P2 contract validation decisions and evidence

The Toolset's test-only NASM manifest in
[`render_contract_abi.asm`](../port/tools/validate/render_contract_abi.asm)
exports every V1 sidecar size, version, field offset, and shared policy ID.
The C++ comparison uses each record's actual `sizeof` and every `offsetof`;
Engine-owned layouts are declared in `render_state.h`, and Demo-owned layouts
are declared in `demo_render_contract.h`. The companion mesh manifest also
lives under `port/tools/validate/`. This checks the actual C/NASM records in
addition to checking that the published size constants remain correct.

Input profiles are rejected at the P2/P5 scene-entry boundary before a frame
starts: the entry checks the world-profile version and minimum size, supported
scene ID, matching nonzero texture-slot count within the fixed ten-slot
capacity, 16-bit texture-table stride, scene-specific sort-depth range, valid
sort direction, and logical frame dimensions/stride. The shared world-loop
entry independently checks profile version, field offsets and record stride,
object/texture table capacities, sort range, and record count before reading
world records. Explicit enhanced texture and sampler descriptors are validated
at the submit boundary before command collection; P2/P5's adapted views are
validated and cached once at frame setup, so triangle and pixel loops only
consume prepared views.

The P2/P5 scene contract test now independently rejects unsupported scene IDs,
undersized profiles, unknown profile versions, over-capacity or mismatched
texture-slot counts, invalid table strides, scene-incompatible sort ranges,
and invalid sort enums. After every rejected setup, it starts and ends a fresh
frame to prove the renderer was not left active. Existing world-loop tests
exercise invalid profile size/version, record layout/ranges, sort shift and
direction, and record capacity. Enhanced resource tests reject invalid texture
version/size, byte range/stride, format, mip range, and sampler values through
the submit boundary. On 2026-11-21, the Release build succeeded, all 38 unit
tests passed, including `renderer_contract.layout` and `vr_world_loop.crosscheck`.
The layout check and rejection checks run once at ABI or frame/submit setup;
they add no per-pixel validation.

### P3 — Isolate scene adapters from kernel selection

- [x] Define ordered pass descriptions for scene setup, draw/effect, palette
  commit, and present. Preserve current inline call order initially.
- [x] Convert P2/P5 first because their object path is already shared. Keep
  their water passes outside the world geometry adapter.
- [x] Add adapters for P4/P8 object groups and material records without
  rewriting their mesh generation, matrix arithmetic, or painter traversal.
- [x] Add compatibility adapters for P1/P3/P6/P7 so the frame/output service
  can identify their indexed effects without treating them as triangles.

#### P3 ordered pass plan decisions and evidence

[`demo_render_contract.h`](../port/demo/voodka/render/demo_render_contract.h)
owns the sized, versioned `VoodkaRenderPassPlanV1`,
`VoodkaRenderPassStepV1`, and `VoodkaRenderPassDepthPolicyV1` records without
changing established Engine offsets. Matching NASM constants and offsets are
in [`demo_render_contract.inc`](../port/demo/voodka/render/demo_render_contract.inc),
and the Toolset's [`render_contract_abi.asm`](../port/tools/validate/render_contract_abi.asm)
exports their sizes, field offsets, and policy IDs to
`renderer_contract.layout`. The reference renderer's
[`scene_pass_plan.h`](../port/demo/voodka/reference/scene_pass_plan.h) query
`vk_render_get_scene_pass_plan_v1` returns an immutable process-lifetime plan
for P1 through P8 and null for unsupported scene IDs. The exact-only
executable keeps its existing assembly-owned schedule and does not link this
optional metadata query.

Each step labels its scene phase, source ordinal, pass kind, scene-specific
operation, and cadence (`once`, `per frame`, or conditional). Phase labels may
recur, which describes P7's phase mix/load/flash between water-loop runs.
Conditional steps do not duplicate ModPos or retrace gates: the assembly scene
driver retains timeline ownership, and the static plan is descriptive metadata
rather than a scheduler. Setup, geometry/effect, palette commits, waits, and
presents stay in the existing inline order. In particular the plan preserves
P1's palette change after presentation, P2's scheduled palette commit after
present, P3's presentation before preparing the next mesh image, P5's fixed-
camera torus draw then mirror bake then world/water path, and P7's water draw
before ripple update and page advance.

The Release exact `VOODKA` and reference targets build. The new
`renderer_contract.pass_plan` unit test validates all eight plan versions,
IDs, step fields, phase-block ordinals, cadence and pass-kind values, range
rejection, and source-order invariants for P1/P2/P3/P5/P7. The extended
`renderer_contract.layout` test compares the new records' actual C++ sizes and
field offsets against the NASM manifest. All 39 Release unit tests and all
eight `render.enhanced_pN_scene` runtime smokes passed. The plan lookup is not
called by scene or pixel loops and performs no work unless a caller requests
metadata; no render-timing or performance claim is made for this data-only
contract.

#### P3 P2/P5 scene adapter split decisions and evidence

P2 and P5 already enter the shared object path through
`vk_vr_world_render_frame_scene_v1` in `temple_city_scene.asm` and
`torus_village_scene.asm`; it passes the
scene ID and scene-owned ModPos/retrace values into the shared
`vr_world_render_loop.asm`/`object_rasterizer.asm` adapter. P2 and P5 retain separate world profiles,
resource tables, camera/timeline updates, and painter policies while using
that same geometry pipeline.

Water work remains scene-owned around the shared world pass. P2's separate
screen-space stadium water stage runs from `reflective_floor_water.inc` after its world
sequence. P5 draws the fixed-camera torus, bakes the mirrored strip, then runs
the shared world draw (whose water plane is an ordinary texture-slot-0 world
material); its 128x128 render-to-texture draw and ripple update remain in
`water_texture_ripple.inc` around that world pass. In the pass plan, `WATER_DRAW` denotes
those dedicated scene-effect operations; P5's world water polygon remains
part of `WORLD_DRAW`.

`renderer_contract.pass_plan` now asserts P2's water effect is separate from
world geometry and that P5's mirror, water-target draw, and ripple update are
effect steps ordered around the shared world draw. `render.enhanced_p2_scene`
and `render.enhanced_p5_scene` passed after the adapter boundary review. This
uses the existing shared loop and frame-resource adapter; it adds no scene
dispatch, water simulation work, palette operation, or render-loop call.

#### P3 P4/P8 composite-mesh adapter decisions and evidence

[`processor_mesh_plan.inc`](../port/demo/voodka/scenes/p4/processor_mesh_plan.inc) and
[`red_lamp_mesh_plan.inc`](../port/demo/voodka/scenes/p8/red_lamp_mesh_plan.inc) describe the existing
source-order face groups and their material records as sized V1 C/NASM data.
Their face counts, texture slots, and palette-index offsets are the same
constants used to emit each scene's legacy `con3` face-material table. Group
records also name the prepared combined-vertex range, UV source, back-face
policy, and scene-owned animation group. P4 retains its static 440-face base
and four `make_chip`-animated source groups. P8 retains the static shell/cap
and closure plus three independently animated hero groups. Face ranges are
metadata in source connectivity order; `draw_tab` and each scene's current
sorted painter traversal still determine execution order.

`vk_render_get_scene_mesh_plan_v1` exposes immutable group/material arrays for
P4 and P8 through the reference renderer's adapter interface. The material
records declare the selector-table slot, current indexed-offset operation,
nearest sampling, repeat wrapping, and palette-index offset; UV policy stays
on the group because the P4/P8 plane subsets share texture resources with
ordinary textured faces. The query and arrays are process-lifetime metadata;
the exact draw paths still resolve `con3` into their existing worker-local
triangle/material scratch and call the existing P4/P8 rasterizers. No matrix,
mesh-generation, face-sort, raster, or scene-timing code changed. The records
are not queried from per-face or per-pixel loops; the NASM group/material
arrays occupy 972 bytes of static data and add no frame or worker allocation.

`renderer_contract.layout` checks C/NASM sizes, offsets, versions, and IDs.
`renderer_contract.mesh_plan` verifies complete contiguous face coverage,
prepared vertex spans, scene transform groups, UV/cull policies, texture slots,
and all current material settings. The Release exact `VOODKA` and reference
targets build with the vendored NASM. All 40 unit tests passed, including
`processorek_nevosolek.raster`; `render.assembly_p4_scene`,
`render.enhanced_p4_scene`, and `render.enhanced_p8_scene` passed. Those scene
smokes establish runtime startup/presentation, not a new raster parity or
performance claim; the adapter is descriptive and does no frame-loop work.

#### P3 indexed-effect compatibility adapter decisions and evidence

The Demo-owned `VoodkaRenderIndexedCompatibilityProfileV1` gives P1, P3, P6, and P7 a
process-lifetime description of their indexed target and DAC6 palette,
compatibility output capability, and effect-family mask. P1 identifies its
mask fade, logos, and palette events. P3 identifies the tunnel lookup,
custom dual-texture face raster, sun sprite, rolling screen, and palette
events. P6 identifies the bump map and palette events. P7 identifies phase
image mixing, water simulation, and palette events. These profiles describe
the existing kernels; they carry no triangle commands or copied effect
resources. The pass plan now also tags P1's conditional indexed fade operation
so the compatibility mask remains connected to the ordered scene description.

The central `SCENE_ENTRY` dispatch tag selects the active scene ID when a
scene starts and resets it on return. The reference output service queries the
matching profile once at each present boundary and passes it to
`vk_enhanced_prepare_present_frame_v1`. A valid profile selects compatibility
presentation from the indexed framebuffer even if an enhanced geometry frame
is pending; malformed metadata selects indexed fallback. The indexed scene
work, worker effect resources, ModPos decisions, palette writes, retrace waits,
and per-scene presentation order remain owned by the existing assembly paths.
The shipped executable keeps its assembly-only presenter and does not link the
reference profile query.

`renderer_contract.layout` checks the profile C/NASM layout and effect IDs.
`renderer_contract.compatibility_profile` validates all four masks, format and
capability fields, process lifetime, unsupported scene IDs, and links each
profile to its pass-plan operations. `enhanced_renderer.unit` exercises a
pending geometry frame followed by a P1 compatibility profile, checks that the
indexed route wins, verifies every source pixel's DAC-to-RGBA expansion, and
rejects nonzero reserved data to indexed fallback. All 41 Release unit tests
passed, as did the P1/P3/P6/P7 enhanced scene smokes. A Release boundary
microbenchmark measured p50/p95 at 3/5 ns for the legacy indexed handoff and
5/7 ns with profile validation (10,000 calls per batch); the delta is at the
timer's practical resolution and does not support a whole-frame performance
claim. The scene smokes establish startup and presentation, not independent
scene-kernel parity captures.

### P4 — Consolidate proven scanline mechanics

- [x] Compare the edge ordering, flat-top handling, clipping, span endpoints,
  UV increments, and byte/index operations in P3, P4, and P8 against their
  source/reference kernels.
- [x] Extract shared edge/span setup only for behavior proven identical. Keep
  a specialized pixel/shading kernel selected once per triangle/material.
- [x] Keep P4 NASM production raster and C++ parity model paired until the new
  shared core passes `processorek_nevosolek.raster` and full-frame fixtures.
- [x] Inventory live `vk_tm_face` routes and retain scene-local rasterizers
  unless both coverage and texel/index identity are proven. No P3/P4/P8 route
  currently meets that bar.

#### P4 scanline comparison findings and evidence

The working P3/P4/P8 TASM files have the same hashes as their protected
`reference/source/` copies. Their source `face` labels are at
`CODE/P3/P3.ASM:777`, `CODE/P4/P4.ASM:1487`, and `CODE/P8/P8.ASM:1573`;
the corresponding port paths are `port/demo/voodka/scenes/p3/tunnel_wiggles_scene.asm`,
`port/demo/voodka/scenes/p4/textured_triangle_rasterizer.asm` plus its paired
`port/demo/voodka/scenes/p4/textured_triangle_raster_reference.h`, and
`port/demo/voodka/scenes/p8/red_lamp_scene.asm`.

| Mechanic | P3 | P4 | P8 |
|---|---|---|---|
| Vertex order and edge setup | Stable ascending-Y compare/swaps preserve ties. Zero-height upper/lower edges use a one-row divisor; the flat-top marker selects the horizontal edge start. The long X edge is 16.16. | Same stable order and flat-top/zero-height rules in the source and the bounded production/reference pair. The long X edge is 16.16. | Same stable order, zero-height divisors, flat-top marker, and 16.16 long-edge setup in the source-local `face`. |
| Vertical coverage | Rejects top at or below row 199 and bottom above row 0. Starts from the signed row offset, skips negative rows while advancing edge/UV state, and excludes row 199 by shortening the bottom span. | Source uses the same viewport and bottom-exclusive convention. Production `textured_triangle_rasterizer.asm` performs a bounded closed-form skip over negative rows, splitting at the middle edge; the C++ reference models the same arithmetic. | Source-local loop skips negative row offsets while advancing the edge and UV state, and uses the same bottom-exclusive row-199 limit. |
| Horizontal coverage | Chooses right-to-left or left-to-right from the middle vertex relative to the long edge. It signed-clips the span to columns 0..319 and advances attributes for clipped pixels; both ends are inclusive. | The bounded scanner keeps the same two directions and inclusive 0..319 coverage. It advances attributes for clipped pixels; the right-to-left path deliberately advances once when its starting edge is exactly x=319, covered by the P4 boundary test. | Same two directional spans, signed edge reads, inclusive endpoints, and clipped-pixel attribute stepping as the source P4 single-texture kernel. |
| Attributes and pixel operation | Two independent packed 8.8 UV streams are interpolated, one for `map` and one for `lgmap`. Each row updates both channels; each pixel samples both 256x256 indexed maps and adds the two bytes modulo 256. | One packed 8.8 UV stream is interpolated with 16-bit component updates and the source's 32-bit packed horizontal step/wrap. The texel index receives the per-face color offset modulo 256. | One packed 8.8 UV stream and one indexed texture sample; the fetched byte receives the per-face palette offset modulo 256. |

The original P4 and P8 single-texture `face` routines use the same edge and
directional-span structure, but P4's live route now calls the bounded
`vk_processorek_nevosolek_draw_triangle` NASM scanner and keeps the TASM
routine only as a source reference. Its C++ model and the NASM routine are
compared by `processorek_nevosolek.raster` over 621 deterministic triangles,
including flat, clipped, signed-coordinate, and overflow cases plus an
explicit x=319 right-to-left boundary assertion. This establishes parity
between those two port implementations; it is not a full-scene comparison
against the original DOS renderer.

The comparison supported a setup-only extraction while confirming that the
pixel kernels are not interchangeable. P3 requires two UV streams and a
wrapping dual-index sum; P4/P8 require the single-texture offset operation
and their directional clipping semantics. The evidence does not justify
sending any of these scenes through `vk_tm_face`; clipping, span transitions,
and pixel writes remain in their specialized kernels.

#### Shared exact-face route boundary

The live exact call-site audit finds `vk_tm_face` in P1
([`eye_glass_scene.asm`](../port/demo/voodka/scenes/p1/eye_glass_scene.asm)) and the shared VR face walker
([`object_rasterizer.asm`](../port/demo/voodka/scenes/shared_vr/object_rasterizer.asm), used by P2/P5). The
`texture_triangle_rasterizer_test_shim.asm` is test-only. P3, P4, and P8 call their own face
routines; none calls `vk_tm_face`.

This is a behavior boundary, not a record-layout limitation. `vk_tm_face`
samples one texture with one UV stream and writes the fetched index directly.
P3 samples `map` and `lgmap` with independent UV streams and stores their
8-bit wrapping sum. P4 uses the bounded P4 scanner, whose packed UV stepping,
face color offset, directional span handling, and x=319 right-to-left edge
case are covered by its own raster parity test. P8 selects a per-face map and
plane/phong path, then applies the face color offset in its local rasterizer.
Converting those inputs to `RenderTriangle` can describe coordinates and
attributes, but does not make the destination coverage or resulting palette
index identical. No call was rerouted; a future route change needs targeted
coverage and texel/index differential fixtures before changing these owners.

The unchanged route audit was checked against `renderer.texture_triangle.crosscheck`,
`swiatynia_city.world.crosscheck`, `vr_object_draw.crosscheck`,
`vr_world_loop.crosscheck`, `processorek_nevosolek.raster`, and the synchronized
P4 full-frame gate. These validate the existing shared exact face path and P4
specialization; they do not establish P3/P8 full-scene parity with DOS.

#### Shared setup implementation and validation

[`scanline_setup.inc`](../port/demo/voodka/render/shared_raster/scanline_setup.inc) now provides
inline NASM macros for stable ascending-Y vertex ordering, zero-height edge
divisors, long-edge and vertical UV setup, flat-top/middle-edge initialization,
and packed horizontal UV gradients. The UV channel count is an assembly-time
argument (one for P4/P8 and two for P3), so the generated triangle path has no
runtime channel or scene dispatch and makes no setup helper calls. P3 keeps
both texture streams; P4/P8 keep their own viewport clipping, row transitions,
span direction, and specialized indexed-pixel kernels.

The macro callers are P3 [`tunnel_wiggles_scene.asm`](../port/demo/voodka/scenes/p3/tunnel_wiggles_scene.asm), P4's bounded
NASM scanner [`textured_triangle_rasterizer.asm`](../port/demo/voodka/scenes/p4/textured_triangle_rasterizer.asm), and P8
[`scene_helpers.asm`](../port/demo/voodka/scenes/p8/scene_helpers.asm). Their source files declare
the include dependency in CMake so an incremental build reassembles every
consumer when the shared arithmetic changes. The direct test
[`scanline_setup_selftest.cpp`](../port/tools/validate/scanline_setup_selftest.cpp)
compares the assembled macros with an independent integer model over 10,006
deterministic triangles in both one- and two-channel modes and 10,004 packed
gradient cases. Sentinel state checks the source's partial-word stores and
single-channel untouched fields.

Validation at this change: all 42 Release unit tests passed, including the
621-triangle `processorek_nevosolek.raster` comparison. The P4 exact assembly
scene and enhanced P3/P4/P8 scene smokes passed. The full-frame parity gate
described below now covers the shared setup in the live P4 production route.
An interleaved five-run P4 Release scanner microbenchmark compared the
pre-extraction assembly with the shared-macro build (2,048 repetitions over
eight triangles per run). The median of run medians was 16.28 us/triangle
before and 15.72 us/triangle after, with ranges of 15.00-17.94 and
15.43-16.36 us/triangle. The spread overlaps substantially, so this is a
no-regression sanity check, not evidence of a speedup or a whole-scene
performance result.

#### P4 synchronized full-frame parity

`render.assembly_p4_fullframe` runs the production `VOODKA.exe` P4 path with
frame recording and a VBL/ModPos timeline, then starts `VOODKA_REFERENCE.exe`
with that trace in unpaced replay mode. It compares all 64,768 bytes of the
indexed image and palette at six P4 checkpoints: the entry-order sample, the
`0x0F00`, `0x1100`, and `0x1200` camera points, the `0x133A` palette flash,
and the final `0x133E` present. The camera sample positions come from the
checked-in renderer-contract manifest. The production recorder in
[`win32_d3d_dispatch.asm`](../port/platform/win32_d3d_dispatch.asm) writes a
`frames.meta` sidecar with a `VPMD` version-2 header and one 12-byte
little-endian record `(uint64 VBL, uint32 ModPos)` per raw presentation.

Matching only ModPos is insufficient for P4: `processor_showcase_scene.asm` advances the camera
path by the VBL delta (`frames`) on each scene iteration, so the same tracker
row can correspond to different camera records under independently paced
audio runs. The paired test joins on both VBL and the last ModPos requested by
the scene core, then replays the captured production timeline through the C++
parity executable. This tests the production NASM kernel against its C++ model
with identical frame progression and avoids treating the separate libxmp
baseline capture as if it had the production audio clock. The reference side
does not feed back into production rendering; the metadata is emitted only
when frame recording is enabled, apart from a single cached ModPos store at
the existing EOS query boundary.

The `processorek_nevosolek.raster` randomized/deterministic triangle test and
the six synchronized complete frame+palette comparisons passed in Release.
This closes the P4 shared-scanline parity gate. The shared exact-face route
boundary remains explicit: no equivalence evidence justifies routing P3/P4/P8
through `vk_tm_face`.

### P5 — Give effects a common ownership contract

- [x] Describe bump, tunnel, each water variant, and sprite/image operations
  with explicit source views, target, palette operation, scratch, and phase.
- [x] Keep simulation updates and draws in their original order. Use shared
  helpers only for identical row-copy, bounds, palette, or fixed-point
  operations.
- [x] Gate parallel execution per effect capability; keep stateful ripple
  updates serial unless a separate deterministic update model is proven.

#### P5 effect source, target, palette, scratch, and phase inventory

This inventory describes the exact indexed paths currently owned by each
scene. The `RenderEffect` resource record is used by P6 and P7; P2 and P5
water still resolve scene-owned arena offsets through module globals. Similar
field equations do not make their dimensions, stride, update order, or output
target interchangeable. Asset dimensions and archive identities are detailed
in [`ASSET_FORMATS.md`](ASSET_FORMATS.md) sections 3.3, 3.4, and 5.

| Effect owner | Source views | Destination | Palette and index operation | Scratch and lifetime | Ordered phase |
|---|---|---|---|---|---|
| [P3 tunnel and rolling composition](../port/demo/voodka/scenes/p3/tunnel_wiggles_scene.asm) | `_tableToonel` supplies two 32,000-entry UV lookup planes; `_yayo` is the 256x256 tunnel texture. `scr_tab` is the rolling set of 320x200 mesh images. | Tunnel pixels first fill `skrin`; the transparent rolling-screen copy and sun are composited into the same 320x200 indexed image. Mesh faces draw into `scr_tab[0]`; `skrin` is copied to the presented framebuffer. | The tunnel lookup samples two texture indices per output word. `copy` skips source index 0. The 64x64 `s2.dat` sun skips key `0x60`. `mypal` is active with `tunel_pal` installed in entries 240..255; no per-pixel palette write occurs. | Scene state includes `_tableToonel`, `_yayo`, `skrin`, the `scr_tab` ring, `licznik`, `p_x/p_y`, `_mulek`, `step`, and `sun_step`; face interpolation uses the worker's `RWS_P3` slice. | Wait/sample ModPos; run tunnel lookup; scroll/copy nonzero pixels from the selected rolling screen; blit sun; copy `skrin` to framebuffer and present; clear and draw the next mesh into the ring head; roll the ring. This one-frame pipeline is intentional. |
| [P6 bump map](../port/demo/voodka/scenes/p6/bump_mapped_face_scene.asm) | `death.dat` is a 320x200 height field; `mapa.dat` is a 128x128 lighting LUT; `jaszczur.dat` is a 320x200 bank-select mask. `TABLICA3` supplies the per-frame light position. | `RF_CURRENT_TARGET`, interior columns 1..318 and rows 1..197. The outer border is not written by the bump kernel. | The LUT result is the indexed pixel; a nonzero mask adds 128 to select the second bank. The scene installs white first, then fades the two-bank `death.pal` into the DAC. The bump kernel itself does not mutate the palette. | P6 passes resolved height/LUT/mask views and the two bump offsets through `RWS_EFFECT`; its worker-local `P6_STATE` tail layout is Demo-owned in `demo_render_contract.inc`. `licznik`, `plee`, `ramki`, and the fade counter remain scene state. | Fade palette if due; select the table light position; select the screen target and calculate bump pixels; wait one retrace and present; query ModPos for the `0x1C3F` exit. |
| [P2 reflective strip water](../port/demo/voodka/scenes/p2/reflective_floor_water.inc) | Two 320x200 signed-16 ripple pages; the `P2/WATER/TAB` 3x2-word drop path; `absence.dat` sampled from row 60; `water.abc` as the full-frame backdrop. | Scene `_screen`: copy the full 320x200 backdrop, then write one pixel per field cell into rows 61..140 (320x80 strip). | `out = (sample * ((128-vgrad)&255)) >> 8`; `absence.pal` is installed for this phase. The drawing pass writes indices only. | `_bufor1/2` and `nPage` are shared legacy symbols, allocated as two 320x200 int16 pages by this phase. `licznik`, `water_x/y`, and `inner` are scene-local state. | Inject the drop into page 1; copy `water.abc`; draw from the current page; calculate the next page; increment `nPage`; wait and present; query ModPos through `0x073F`. The outer transition then restores the saved stadium frame under its white-palette retrace before the world palette resumes. |
| [P5 reflective water texture](../port/demo/voodka/scenes/p5/water_texture_ripple.inc) | Two 128x128 signed-16 ripple pages; `do_water` (128x128); the current `_screen` image for the torus reflection; `P5/TABLICA3` for RIP drops. | `_waterWorld`, a 256x256 indexed texture bound as `textury[0]`. The reflection is OR-merged into it; the water draw writes a 2x2 block per ripple cell. | Reflection input is masked to 5 bits before OR. The water draw stores `((sample*inner)>>8)&31`; `2WORLD.PAL` remains scene-owned. | P5 allocates the shared `_bufor1/2` symbols as 128x128 int16 pages. `torus_ustep_village_page`, `water_x/y`, `inner`, and the RIP cursor are P5 state; its source-defined duplicate `+256` drop poke is preserved. | Draw torus/reflection; OR the reflection into `_waterWorld`; render the VR world, which samples that texture; draw the next 2x2 water field into `_waterWorld`; update the other ripple page and page index; advance the camera; wait, draw sun, and present. The world draw must stay between the reflection merge and the water rewrite. |
| [P7 seven-phase water](../port/demo/voodka/scenes/p7/water_ripple.inc) | A 160x100 indexed picture per phase, built by choosing nonzero bytes from that phase's overlay over `woda.dat`; a 160x100 int16 initial field per phase; two padded 160x100 ripple pages; a one-byte `TABLICA3` drop path. | `RF_CURRENT_TARGET`, 2x2 upscale of the 160x100 field into screen rows 1..198 (99 output rows). | The picture index is multiplied by `((128-vgrad)&255)` and the high byte is written to four pixels. `woda.pal` is the active palette; each phase flashes/steps the DAC toward white at its ModPos gates. | P7 passes picture/page views and page index through `RWS_EFFECT`; its worker-local `P7_STATE` tail layout is Demo-owned in `demo_render_contract.inc`. `nPage`, phase counters, drop cursor, and resource allocations are scene state. Page allocations include the 640-byte guard padding required by the source neighbor reads. | For each phase, load its image overlay and initial state, mix the image, perform the palette transition, then inject a drop, draw the current page, calculate the next page, increment `nPage`, wait and present. The six phase exits and final fade remain at their existing ModPos thresholds. |

P2, P5, and P7 import the shared arena-offset symbols `_obrazek`, `_bufor1`,
`_bufor2`, and `nPage` from the Demo-owned
[`water_state.asm`](../port/demo/voodka/scenes/shared_water/water_state.asm).
Each scene allocates and sizes its own pages: P2 uses 320x200 pages, P5 uses
128x128 pages, and P7 uses padded 160x100 pages. The symbols are storage
plumbing only and do not define a shared water layout. P2/P5's direct global
access and the P6/P7 resource-record split are current integration boundaries,
not a reason to merge their simulation kernels in this item.

#### P5 sprite, image, and dissolve contracts

| Operation | Source view and destination | Palette/index operation | Scratch and lifetime | Ordered phase |
|---|---|---|---|---|
| [P1 dissolve and logo](../port/demo/voodka/scenes/p1/eye_glass_scene.asm) | The three 320x200 `_wlk` masks gate the live indexed `scr_addr` in place. The selected `_logo1..4` view is blitted into `scr_addr`; `cut_tab1` supplies the two frame-arm boundaries. | Dissolve keeps only indices 80..159 whose mask byte is at or below the current level, otherwise writing index 0. The arms add 80/160 to their source indices and write 132/212 at their boundary pixels. Logo index 0 is transparent; nonzero logo indices receive `+240`. The scene palette owns the resulting indices. | `_Znik1..3`, their three byte levels, `cut_tab1`, `l_addr`, `l_add`, `l_x/y`, and `l_sub` are scene-local. | Each main-loop iteration rebuilds the frame arms and current logo, then applies the ModPos-selected dissolve window; the 3D object draw and the later present/flash gates keep their existing order. |
| [P2 sun](../port/demo/voodka/scenes/p2/temple_city_scene.asm) | `klatki.dat`, 36 64x64 frames, blitted to `_screen` at `(254,141)`. | Index 0 is transparent; all other indices are copied unchanged under the active P2 palette. The existing linear blit is not clipped at the 320x200 bottom edge. | `sun_step` selects/advances the frame using the VBL delta; the animation blob is loaded once at scene setup. | After the VR world draw and before `Ekran` presents each regular P2 frame. |
| [P3 sun](../port/demo/voodka/scenes/p3/tunnel_wiggles_scene.asm) | `s2.dat`, 36 64x64 frames, blitted to `skrin` at `(254,142)`. | Index `0x60` is transparent; other indices are copied unchanged under the P3 palette. The existing linear blit extends past row 199. | `sun_step` and the loaded frame stack are P3 scene state. | After tunnel and rolling-screen composition, before `skrin` is copied to the framebuffer and presented. |
| [P4 logo](../port/demo/voodka/scenes/p4/processor_showcase_scene.asm) | `logo_a.dat`, 15 64x50 frames, blitted to `scr_addr` at `(255,4)` after the mesh. | Index 0 is transparent; other indices are copied without remapping under the active P4 palette. | `sun_step` selects the frame and advances from the scene's retrace delta; the archive view is loaded once. | After each sorted P4 mesh draw; the palette/picture outro starts only after the P4 ModPos exit gate. |
| [P5 intro plates and sun](../port/demo/voodka/scenes/p5/torus_village_scene.asm) | `w1.dat`..`w4.dat` are full 320x200 views copied to `_screen`; `2world.inc` supplies 19 64x64 sun frames at `(254,141)`. | Plate bytes are copied as palette indices while `_pal` fades in and `intro_fade` performs its timed brighten. Sun index 0 is transparent; other sun indices are copied unchanged. | `_adr1`, `znikanie`, the selected image offset, and `sun_step` are scene state. The separately loaded `voodka.dat`/`h1..h4.dat` blobs have no live blit consumer and are not image sources in this contract. | During each intro plate, copy the image, call `napis1` (retrace wait plus sun), then present and run its palette/ModPos step. After the intro gates, the live loop draws the sun after water update and before `Ekran`. |
| [P8 sun](../port/demo/voodka/scenes/p8/scene_helpers.asm) | `log.inc`, 19 64x64 frames, blitted to `scr_addr` at `(254,-2)`. | Index `0` is transparent; other indices are copied unchanged. The negative top origin and legacy linear placement are retained; the 64-row loop has no clipping branch. | `sun_step` and the loaded frame stack are P8 state. | After mesh faces and before the scene's control/fade and presentation sequence. |
| [P4 picture outro](../port/demo/voodka/scenes/p4/processor_showcase_scene.asm) | `tull.inc` plus its `pic_pal`; copy the 320x200 image to `framebuffer_off`. | The indexed image remains fixed. The DAC begins at white and steps its 768 components toward `pic_pal`; the later ModPos flash is a palette operation. | `white`, `pic_pal`, and `ile_fade` are P4 outro state. | Begins after the P4 main-render gate; each palette step is retrace-paced and explicitly presented, followed by the `0x1338`-gated flash sequence. |
| [P8 picture outro](../port/demo/voodka/scenes/p8/red_lamp_scene.asm) | `last.dat` (320x199) and `last.pal`; copy slices to `framebuffer_off`: rows 0..99, then 100..159, then 160..198. | Index bytes are copied unchanged. `bialy` brackets the reveals, `last_pal` is installed between slices, and the final fade mutates the DAC through the `white` buffer. | `last_pic`, `last_pal`, `white`, and `ile_fade` live through the outro; the cleared row 199 remains black. | Starts after the P8 main phase at ModPos `0x2700`; each reveal and palette fade is explicitly retrace-paced/presented, with the existing `0x2705` and `0x2708` waits. |

These contracts make target, palette, scratch, and ordering explicit without
introducing a generic effect dispatcher or changing code ownership. Existing
asset indexes, sizes, palette semantics, and frame extents remain defined by
the asset references above; the next P5 item separately governs which
identical low-level helpers may be shared and forbids changing simulation/draw
order while doing so.

Validation at this inventory update: `tablica3.crosscheck`,
`renderer_contract_baseline.integrity`, and all eight enhanced P1..P8 scene
smokes passed in Release. These scene smokes prove startup and presentation,
not full-frame visual parity. This item changes documentation only, so no
renderer benchmark or performance claim was added.

#### P5 shared ripple arithmetic decision

P2, P5, and P7 contained the same signed-16 four-neighbor recurrence, with
scene-specific vertical byte strides and damping shifts. The recurrence now
lives in [`water_ripple_step.inc`](../port/engine/core/render/water_ripple_step.inc)
as `VK_WATER_RIPPLE_STEP_I16_V1`; the production loops inline it with
`(stride, shift)` values `(640, 6)`, `(256, 6)`, and `(320, 4)` respectively.
Every add, subtract, and arithmetic shift remains 16-bit, preserving the
legacy wrap and signed-shift behavior.

Only this arithmetic was shared. The scene call sites still own page choice,
drop injection, traversal bounds and row advances, water drawing, palette
changes, and the order of simulation, world/mirror composition, presentation,
and retrace waits. No common row-copy, clipping, or palette routine was found
whose source/destination and index semantics matched across these effects, so
those operations remain scene-specific. This keeps the helper from becoming
an effect dispatcher or changing the frame schedule.

NASM expands the macro directly at each inner-loop site to the same ten
arithmetic instructions previously written there; stride and damping are
assembly-time operands. There is no added runtime call, branch, allocation,
or configuration load. This is code-generation evidence for zero abstraction
overhead, not a whole-scene performance benchmark.

Validation after the change: the Release build passed; the new
`renderer.water_ripple_step` test passed 32,768 exhaustive combinations of
eight signed edge values across all five recurrence inputs plus 16,384
deterministic randomized cases for each P2/P5/P7 specialization. At that
validation snapshot, all 43 then-registered unit tests and the P2, P5, and P7
enhanced scene smoke gates passed. These smokes establish that those paths
start and present; they do not claim
complete per-frame parity. The recurrence oracle validates the extracted
arithmetic directly, and scene-owned ordering code was left in place.

#### P5 effect scheduling and parallelism decision

Worker dispatch is currently confined to `rasterizeTiles()`: prepared
geometry is binned in submission order, and each worker owns disjoint output
tiles while replaying each tile's primitive references in that order. The
parallel threshold is checked after geometry preparation and depends on tile
count, primitive count, and available workers. This is the only production
path into `WorkerExecutor::run`.

Scene-owned effects stay outside that executor. P2/P5 world geometry can use
the tile path, but their separate ripple draw/update routines remain direct,
serial calls at their original frame boundaries. P6 bump and P7 phase mix,
water draw, and ripple update also run in their owning assembly scene loops.
P1/P3/P6/P7 indexed compatibility profiles label those source-owned effects
and require the exact plus compatibility-presentation backend; they do not
create geometry commands. Profile validation rejects an enhanced-geometry
capability on that route. No effect-specific parallel update model is
introduced, so the ripple pages, drop state, palette events, and frame
sequence retain one serial owner.

The available checks cover both sides of this boundary:
`enhanced_renderer.parallel` compares serial and multithreaded tile output;
`renderer_contract.pass_plan` locks draw, ripple-update, wait, and presentation
order; and `renderer_contract.compatibility_profile` checks P6/P7 effect masks
and compatibility-only capabilities. `enhanced_renderer.unit` now also
passes a P7 water-simulation profile through indexed compatibility output and
rejects that profile when it advertises enhanced geometry.
The P2/P5/P7 smoke gates passed with the worker-capable enhanced renderer
configured. No benchmark of effect parallelism was added because these effects
remain serial and no alternate parallel implementation exists to measure.

### P6 — Extend enhanced geometry by measured scene need

- [x] Publish per-scene backend capabilities and fallback eligibility.
- [x] Keep P6/P7 on indexed compatibility presentation; route P1/P3/P4/P8
  camera-space meshes through shared clipping/projection by default and retain
  projected input as a compatibility option.
- [x] For each added adapter, compare exact baseline, enhanced indexed output,
  palette output, and timing. Keep enhanced-only filtering/depth/output
  options opt-in.
- [x] Preflight bounded memory and tile bins before selecting enhanced output;
  preserve an intact exact frame on failure.

#### P6 per-scene capability publication decision

[`ENHANCED_RENDERER.md`](ENHANCED_RENDERER.md#per-scene-backend-and-fallback-capabilities)
publishes the active reference-renderer backend, scene-level filtering and
output support, and the actual fallback scope for P1 through P8. The table
distinguishes the native P2/P5 VR-world route and camera-input P1/P3/P4/P8 default
from the P6/P7 indexed effects.

The scope uses separate adapter contracts: P2/P5's
`VoodkaRenderSceneProfileV1` contains frame backend/output masks, while
`projected_scene_profile.cpp` describes P1/P3/P4/P8 material layouts and exact
callbacks. The indexed compatibility profiles still describe P1/P3/P6/P7
scene-owned effects and palette work. P4/P8 mesh plans remain metadata for
their source mesh groups. P2/P5 replay remains limited to faces carrying the
legacy exact-eligibility flag; projected-scene callbacks replay only submitted
faces into the unchanged indexed target.

Validation for this publication: `renderer_contract.layout`,
`renderer_contract.compatibility_profile`, `renderer_contract.mesh_plan`,
`enhanced_renderer.unit`, and default-route scene smokes for P1 through P8
passed in Release. Synthetic indexed fixtures cover projected material results
and fallback callbacks; scene smokes do not claim full-timeline image parity.

#### P6 compatibility-only scene entry gate

The versioned VR-world scene entry accepts P2/P5 only. P1/P3/P4/P8 use the
versioned scene-input entry, which selects camera-space input by default and
the projected-scene route for compatibility; P6/P7 stay on indexed effects.
P4/P8 mesh plans remain descriptive metadata, separate from material
registration. `enhanced_renderer.unit` attempts the VR-world entry with
non-world scene IDs and verifies rejection occurs before frame activation,
with the renderer still reusable afterward. It validates the four material
profiles and the custom camera clip/project math.

Validation: `enhanced_renderer.unit`,
`renderer_contract.compatibility_profile`, `renderer_contract.mesh_plan`, all
eight default-enhanced P1..P8 scene smokes, and `render.exact_opt_out` passed
in Release. The 2026-11-22 focused run also passed camera-input launches for
P1/P3/P4/P8 and the exact opt-out, 6/6. Paired ModPos/VBL captures compare the
projected and camera input modes; they establish image changes but not
original-DOS parity or whole-scene performance. Scene smokes establish route
execution and presentation only.

#### P6 exact-baseline, indexed-output, and timing comparison

The capture harness replays complete checked-in P2/P5 VBL traces from
[`reference/captures/renderer-contract-baseline/metadata`](../reference/captures/renderer-contract-baseline/README.md).
Per-present sidecars omit waits between presentations; rebuilding an input
timeline from them shifted P5's animated water state and produced a false
baseline failure. The complete traces retain each wait and audio-elapsed value,
so the harness compares both adapters against the intended exact samples.

The Release capture checked P2 at ModPos `0x0400` and P5 at `0x1600`; each
exact index-plus-palette record matched its baseline SHA-256. Across 474 P2 and
222 P5 paired frames, exact/enhanced presentation indices, VBL values, and
ModPos values aligned. Palette hashes matched on all 696 enhanced frames;
enhanced indexed output differed on 474 P2 frames and 219 P5 frames, with 3
P5 frames identical. Repeated runs were byte-identical within each renderer,
and enhanced geometry reported no exact fallbacks. Enhanced scale, depth,
bilinear filtering, worker count, color space, and indexed output were passed
explicitly by the enhanced capture command; exact capture runs selected
`--renderer=exact`. The reference default was later changed to enhanced on
2026-11-21; the shipped executable remains exact-only.

Whole capture-path present interval p50/p95 was 6.943/7.155 ms exact versus
13.659/17.985 ms enhanced for P2, and 6.948/7.840 ms exact versus
7.327/13.098 ms enhanced for P5. The intervals include replay, D3D presentation,
recording/file I/O, and host scheduling; they are not isolated renderer
benchmarks. PNG pairs for the P2 palette transition and P5 water-motion sample
were visually inspected. The report is in
[`ENHANCED_RENDERER.md`](ENHANCED_RENDERER.md#p6-exact-baseline-and-adapter-comparison-snapshot).
`renderer_contract_baseline.integrity` now also validates the replay fixture
headers, complete row counts, sequential frame numbers, QPC/audio ordering, and
ModPos coverage. The Release unit suite passed 43/43.

#### P6 bounded frame storage and exact fallback

The enhanced renderer now enforces a 96 MiB ceiling across its renderer-owned
frame-vector capacities, generated-mip storage, and fixed tile-count preflight
table. Command storage is capped at 131,072 entries, prepared primitives at
262,144, and tile references at 8,388,608. Frame-buffer sizes are checked
before `vk_enhanced_begin_frame` activates the enhanced route. Prepared-vector
growth and optional mip-cache admission are budgeted before allocation; when a
generated mip chain cannot fit, its existing deterministic base-bilinear
quality fallback remains available.

Before any tile-bin vector is reserved, the renderer counts the exact tile
references and per-tile counts in a fixed-size table. It then checks the full
bin footprint, reserves counts, offsets, cursors, references, and optional
statistics together, and only then rasterizes into its private color/depth
staging. The indexed caller target is committed after rasterization succeeds.
If setup cannot begin, P2/P5 continue through their normal exact route. If a
later bounded allocation, bin preflight, or raster preparation fails, the
enhanced staging is discarded and all exact-eligible submitted commands are
replayed in painter order into the still-unmodified indexed target. The budget
covers renderer-owned storage; caller-owned textures/targets and worker stacks
are outside the limit.

`enhanced_renderer.unit` now exercises a scale-4, 600-triangle frame under a
23 MiB test-only limit. It confirms that all 1,200 clipped primitives reach
tile preparation, over-budget bins select fallback, each exact-eligible face
is replayed once, the resulting indexed frame matches the deterministic exact
callback output, and row/prefix/suffix guards remain intact. The Release
unit suite passed 43/43. `ENHANCED_RENDERER.md` records the runtime bounds and
fallback contract. The full synchronized Release capture was rerun: exact
baseline anchors matched for P2/P5; 474 P2 and 222 P5 frames per mode aligned
by VBL/ModPos, all 696 palettes matched across exact/enhanced pairs, and both
enhanced repeats were deterministic. P2/P5 scene smokes also passed. Exact and
enhanced index images differ as expected from the existing geometry/shading
upgrade; representative palette-transition and water-motion images were
visually inspected.

The five-pair `enhanced_renderer_bench --tile-sweep --color-space display`
before/after run retained identical checksums and raster-work counts at scales
1, 2, and 4 for all tile sizes and worker counts. Representative p50 results
were 44.06/44.89 ms for 640x400, 16-pixel tiles, serial, and 42.13/38.03 ms
for 1280x800, 16-pixel tiles, eight workers (before/after). These are
host-specific synthetic timings with normal run variance, not whole-demo
performance claims; the count-and-fill traversal remains two passes over
primitive/tile references.

### P7 — Retire duplicated code only after proof

- [x] Use call-site inventory and build graph to identify superseded kernels;
  do not remove historical source, the source mirror, or test reference code
  as part of a runtime cleanup.

#### P7.1 Runtime kernel inventory and cleanup decision

`port/demo/CMakeLists.txt` compiles the scene entry points, shared NASM engine,
and Demo P4 raster module into `voodka_demo_voodka`; `port/platform/CMakeLists.txt`
composes that archive into `VOODKA` and `VOODKA_REFERENCE`. Demo.Reference's
bridge uses the C++ parity implementation in `textured_triangle_raster_reference.h`. Renderer probes and self-tests are
separate targets in `port/CMakeLists.txt` and remain available as references.

The call-site inventory found one superseded production kernel: the historical
`face` routine in `port/demo/voodka/scenes/p4/processor_showcase_scene.asm`. P4's active `show` loop builds the
worker draw arguments and calls `vk_processorek_nevosolek_draw_triangle`; there
was no call or jump to the duplicate routine. The unused body, viewport
constants, and scratch storage have now been removed from the port. The
canonical TASM source, bounded P4 implementation, and C++ parity reference
remain available. This removes duplicated source without changing the active
P4 raster path.

The remaining triangle and effect kernels have live or intentionally retained
roles and were not removed:

| Kernel | Call-site/build evidence | Decision |
|---|---|---|
| `texture_triangle_rasterizer.asm:vk_tm_face` | Called directly by P1; called by the shared P2/P5 object drawer for the exact indexed route and exact fallback. | Keep in Engine.Render. It consumes the borrowed render-frame layout; the enhanced route submits a separate immutable triangle while exact replay still needs this kernel. |
| `object_rasterizer.asm` | Called from the P2/P5 VR-world render loop; selects exact `vk_tm_face` or enhanced submission at the object-draw boundary. | Keep. It owns shared face traversal and route selection, not a redundant raster implementation. |
| P3 `face` | Called from P3's rolling-screen mesh pass; performs the two-texture wrapping sum and its own directional spans. | Keep. Its attributes and byte operation differ from the single-texture routes. |
| P4 `vk_processorek_nevosolek_draw_triangle` | Called from P4 `show`; production NASM entry in `port/demo/voodka/scenes/p4/textured_triangle_rasterizer.asm`, parity implementation in Demo.Reference. | Keep. This is the active bounded P4 rasterizer and has independent raster and complete-frame parity coverage. |
| P8 `face` | Called by P8's sorted mesh draw; uses P8-owned texture and screen state. | Keep. Similar coverage setup does not establish the same traversal or pixel contract. |
| P2/P5/P7 water and P6 bump/P7 phase mix | Called in scene-owned update/presentation order. P2/P5/P7 share only the already-extracted ripple recurrence. | Keep scene-local loops. Their dimensions, buffers, palette timing, composition, and synchronization differ. |

Validation for this cleanup: the `processorek_nevosolek.raster` probe,
`render.assembly_p4_scene`, and `render.assembly_p4_fullframe` passed. Full-frame
validation matched all six indexed-frame-plus-palette checkpoints against the
C++ parity model on the captured VBL/ModPos timeline. No test oracle or reference
implementation was removed.
- [x] Keep `asset_viewer` and `VIRTUAL` decode/check utilities independent
  unless sharing a parser has a demonstrated correctness/maintenance benefit.

#### P7.2 Tool decoder boundary

The build graph keeps these programs independent. `port/tools/asset_viewer/CMakeLists.txt`
builds the visualizer from its C++ V3D/V3M and DATAS parsers plus the D3D11
renderer; its parse self-test reuses those parsers and validates all 27 models.
`VIRTUAL` is a separate target in `port/platform/CMakeLists.txt`: it links
`voodka_demo_object_loader` (`object_loader.asm` plus the PHONG normal kernel), copies the
`world_pack` archive into the demo arena, and calls the real `vk_load_object`
entry. `v3d.crosscheck` also links that assembly loader directly.

The asset viewer parser produces floating-point display geometry, validates
indices, accepts headerless V3M morph payloads, builds face normals, and reads
compile-time DATAS meshes. `VIRTUAL --check` invokes the production object
loader for each `objects/world` entry. `v3d.crosscheck` then checks the assembly
loader's type/count fields, arena-relative data offsets, in-place x16 vertex
scaling, and PHONG normal generation. The viewer self-test independently parses
the two `objects/world` V3Ds as part of its model corpus. Keeping both
implementations independent provides two distinct checks over the same assets
and protects the actual engine loader from being replaced by a tool-only
parser. No shared parser was justified by the current interfaces or
responsibilities.

Validation: `v3d.viewer_parse`, `virtual.load`, and `v3d.crosscheck` passed
against the current Release build. No parser or utility dependency was added.
- [x] Update `ENHANCED_RENDERER.md`, `WORLD_ARCHITECTURE.md`,
  `P4_P8_SCENES.md`, `PORTING_NOTES.md`, and this document when contracts or
  capability claims change.

The cross-document review records the bounded P2/P5 reference-renderer failure
contract in `ENHANCED_RENDERER.md` and `WORLD_ARCHITECTURE.md`, the active P4
scanner and removal of its uncalled duplicate in `P4_P8_SCENES.md` and
`PORTING_NOTES.md`, and the source/build evidence and decisions here.
`WORLD_ARCHITECTURE.md` also distinguishes the real assembly loader used by
`VIRTUAL --check` from the independent asset-viewer parser. No scene capability
or exact-rendering claim changed.

## Risks and mitigations

| Risk | Why it applies here | Mitigation |
|---|---|---|
| Raster consolidation changes pixels | The existing kernels differ in coverage, integer width, UV format, clipping, and index wrapping. | Keep exact specialized implementations initially; use indexed full-frame differential fixtures for each scene. |
| “Generic” config slows the hot path | Scene and material switches in a per-pixel loop would replace direct assembly with repeated branching. | Validate and specialize policy once per pass/material; use direct kernel entry points in inner loops. |
| World abstractions erase P4/P8 shape | Their scenes are composite mesh groups, not P2/P5 `World` tables. | Use a separate mesh-batch adapter; do not force a shared world record layout. |
| Effects become incorrectly reorderable | Palette flashes, water pages, mirror bakes, and image overlays are synchronized with music/retrace. | Keep an ordered pass list with explicit commit points and scene-owned tick updates. |
| Enhanced failure produces a mixed frame | Tile allocation/binning can fail after scene submission. | Preflight allocations and render enhanced output into a separate target before commit; fall back to the complete indexed frame. |
| ABI or pointer bugs at NASM/C++ boundary | Existing ABI uses fixed offsets, selector handles, and 32-bit arena offsets alongside qword pointers. | Version sidecar structures, assert offsets, resolve addresses once, and test invalid inputs at boundaries. |
| Parallelism changes painter order | P2/P5/P4/P8 rely on sorted opaque draw order; effect kernels may update shared state. | Parallelize only disjoint tiles with stable per-tile sequence or independent effect work. Keep unsupported passes serial. |
| Scope expands into tools or legacy sources | Asset viewer and original source have different goals and protected provenance. | Keep runtime renderer migration scoped to `port/`; share format parsers only as a separate, evidenced task. |

## Existing validation hooks to reuse

These are available acceptance tools for implementation work. Completed-item
evidence and run results are recorded in the corresponding checklist sections.

- Transform, normals, projection, visibility/sort, object preparation, face
  draw, and texture raster probes: `mrotate_selftest`, `normals_selftest`,
  `vr_projection_selftest`, `vr_object_prepare_selftest`, `vrot_selftest`, `vvis_selftest`,
`vr_object_draw_selftest`, `texture_triangle_rasterizer_selftest`, and
`vr_world_loop_selftest`.
- P4 raster parity: `processorek_nevosolek.raster` compares the production
  NASM implementation with the C++ integer model; `render.assembly_p4_fullframe`
  compares complete indexed frames and palettes at synchronized P4 checkpoints.
- Enhanced renderer determinism/quality and performance tools:
  `enhanced_renderer_selftest`, `enhanced_renderer_bench`.
- Scene-level runs: `render.assembly_p4_scene`, `render.assembly_p4_fullframe`,
  `render.enhanced_p1_scene` through `render.enhanced_p8_scene`,
  `render.exact_opt_out`, and the `--record` frame capture path. The enhanced
  scene tests verify default selection plus scene startup; they do not prove
  full-timeline parity or scene-level performance.
- Asset contracts: `v3d.crosscheck`, `v3d.viewer_parse`, `virtual.load`,
  `vodka.golden_hash`, `pal.repro`, and `jjdj.repro`.

## Primary source map

| Area | Original source | Port implementation / contract |
|---|---|---|
| Shared engine and painter sorting | `demoscene-absence-voodka-master/CODE/INC/ENGINE.ASM`, `MROTATE.PM`, `PERSP.PM`, `BITSORT.PM` | Reusable rotation/sort kernels: `port/engine/core/math/fixed_rotation_q15.asm`, `stable_radix_sort_u32.asm`; Demo compatibility/state: `port/demo/voodka/compatibility/voodka_legacy_geometry_state.asm`, `voodka_legacy_rotation_adapter.asm`, `voodka_legacy_sort_adapter.asm`, `voodka_legacy_sort_setup_adapter.asm`; P2/P5-specific projection, object preparation, and descending painter sort: `port/demo/voodka/scenes/shared_vr/vr_project_vertices.asm`, `vr_object_prepare.asm`, `object_rasterizer.asm`. |
| Demo object materialization | `CODE/INC/OBJECTS.PM`, `NORMALS.PM` | `port/demo/voodka/content/object_loader.asm`, `object_normals.asm` |
| VR worlds | `CODE/INC/VIRTUAL.INC`, `VIRTUAL2.INC`, `OBJECTS.PM`, `OBJECTS2.PM`, `CODE/P2/P2.AS^`, `CODE/P5/P5.AS^` | Engine.Core kernels: `port/engine/core/math/fixed_rotation_q15.asm`, `rotation_q15.asm`, `camera_matrix_q15.asm`, `xyz_transform_q15.asm`, `visibility_q15.asm`, and `stable_depth_sort_q15.asm`; Demo.SharedVR adapters: `port/demo/voodka/scenes/shared_vr/engine_math_compat.asm`, `vr_visibility_compat.asm`, `vr_object_prepare.asm`, `vr_project_vertices.asm`, `vr_world_render_loop.asm`, and `object_rasterizer.asm`; P2 records: `port/demo/voodka/scenes/p2/camera_path.asm`, `temple_city_world_state.asm`, and `temple_city_world_records.inc`; P2/P5 entry points: `temple_city_scene.asm` and `port/demo/voodka/scenes/p5/torus_village_scene.asm`. |
| Shared textured face | `CODE/INC/TXTR.ASM`; P1 and `OBJECTS.PM` calls | Engine: `port/engine/core/render/texture_triangle_rasterizer.asm`; Demo: `port/demo/voodka/scenes/p1/eye_glass_scene.asm` |
| P3/P4/P8 renderers | `CODE/P3/P3.ASM`, `CODE/P4/P4.ASM`, `CODE/P8/P8.ASM` | `port/demo/voodka/scenes/p3/tunnel_wiggles_scene.asm`, `port/demo/voodka/scenes/p4/processor_showcase_scene.asm`, `port/demo/voodka/scenes/p8/red_lamp_scene.asm`, and `port/demo/voodka/scenes/p4/textured_triangle_rasterizer.asm` with its reference model |
| Water and bump effects | `CODE/P2/WATER`, `CODE/P5/WATER.PM`, `CODE/P6/P6.AS^`, `CODE/P7/WATER.PM` | `port/demo/voodka/scenes/p2/reflective_floor_water.inc`, `port/demo/voodka/scenes/p5/water_texture_ripple.inc`, `port/demo/voodka/scenes/p6/bump_mapped_face_scene.asm`, `port/demo/voodka/scenes/p7/water_ripple.inc`, `port/demo/voodka/scenes/p7/water_ripple_scene.asm` |
| Enhanced/render output | N/A | Demo policy: `port/platform/enhanced_renderer.h/.cpp`, `port/demo/voodka/reference/d3d11_presenter_coordinator.cpp`; Engine ABI/provider: `port/engine/core/render/render_state.h/.inc`, `port/engine/platform/win32/engine_d3d11_presenter.h/.cpp`; P4 raster reference model: `port/demo/voodka/scenes/p4/textured_triangle_raster_reference.h` |
| Adjacent model tools | `VIRTUAL/OBJECTS/WORLD.PAS`, `CODE/WORLD` | `port/tools/world_pack`, `port/tools/asset_viewer` |

