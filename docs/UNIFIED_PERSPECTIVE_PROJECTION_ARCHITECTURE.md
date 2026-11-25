# Unified Floating-Point Projection Architecture

**Audit date:** 2026-11-22

**Scope:** the original DOS game renderer, the native Windows exact path, and
the enhanced reference renderer. This document began as an architecture
proposal. Its 2026-11-22 status update includes the implemented P1/P3/P4/P8
double transform and camera-input path, default selection, the shared source
matrix-sign correction that fixed P1's projected shape, and paired capture
evidence. The remaining checklist describes
work needed to extend that path to P2/P5 and complete visual and performance
qualification.

## Executive recommendation

The native port has a reusable enhanced triangle rasterizer and receives
camera-space triangles for every 3D scene by default in VOODKA_REFERENCE.
P1/P3/P4/P8 now calculate enhanced-path camera XYZ through a shared double
Euler transform and submit double XYZ/UV attributes. P2/P5 use the VR-world
contract after their current Q15 transforms. All six routes use shared
double-precision clipping and projection, but only P1/P3/P4/P8 have the new
floating scene transform so far.

The P1/P3/P4/P8 transform consumes signed 16-bit source vertices and the
scenes' existing integer 1024-unit angle values. It avoids Q15 matrix and
multiply/shift truncation, while authored UVs are promoted exactly from 8.8;
normal-derived UVs can be generated in double. Their original integer
transforms and projected records still run for visibility, ordering, scene
logic, and exact fallback. P2/P5 still transform with Q15 arithmetic. The
shared clip/project stage clips before division, carries reciprocal depth and
UV-over-depth, and feeds the tiled rasterizer. Scene adapters continue to own
culling, ordering, and effects. The projected input path remains an explicit
compatibility option, and the shipped VOODKA.exe remains exact-only.

This is stricter than the earlier
[geometry-processing proposal](GEOMETRY_PROCESSING_ARCHITECTURE.md), which
allows projected adapters in the enhanced policy. For this target, projected
adapters remain compatibility-only; they cannot be an enhanced-default input
or a transparent fallback.

P6/P7 are indexed 2D effects and are outside the 3D projection requirement.
The archival DOS source remains the fidelity reference. The native
VOODKA_REFERENCE target is the practical first default target. The shipped
VOODKA.exe is currently exact-only and assembly-only, so the literal
repository-wide default is not achieved until that release target is
separately migrated and qualified.

## Current renderer inventory

| Scene | Current enhanced geometry input | Current transform and projection path | Requirement for the unified path |
|---|---|---|---|
| P1 — oko + szklo | Double camera XYZ/UV by default; `--enhanced-transform=legacy` selects integer scene transform, while `--enhanced-input=projected` retains integer screen XY. | Shared double Euler transform starts from int16 source vertices and integer angle units. Legacy rotate_shape/rotate_normals and p_calc still run for scene logic, visibility/order, and recovery; p_calc divides by z−3600 using per-frame zoom and screen shifts. Authored 8.8 UVs are promoted to double. | Remove duplicate legacy transform/projection only after visibility/order no longer depend on them; preserve normal-derived UV generation, mesh sort, face culling, palette timing, dissolve, and logo passes. |
| P2 — swiatynia city | Camera-space triangle; signed int32 XYZ and packed 8.8 UVs. | Shared VR path: vprep/vrot use Q15 integer matrix arithmetic and integer camera translation. Exact vk_persp divides by z+2960; enhanced clipping/projection happens again in C++. | Feed source V3D positions and camera pose to the shared double transform before Q15 narrowing. Preserve world order, face rules, material selection, and later water/picture/palette passes. |
| P3 — tunel + wygibasy | Double camera XYZ and two double UV lanes by default; legacy transform and projected compatibility input are selectable. | Shared double Euler transform feeds enhanced camera geometry. Original integer shape rotation, P3 preparation/deformation, and p_calc still run for scene logic and fallback; p_calc divides by z−6200 and uses per-frame zoom and shifts. Authored UV lanes are promoted from 8.8. | Remove duplicate legacy transform/projection only after scene decisions no longer depend on them. Preserve both UV lanes, two nearest indexed fetches followed by modulo-256 addition, tunnel lookup, rolling-screen, sun, palette, and retrace order. |
| P4 — processorek Nevosolek | Double camera XYZ/UV by default; legacy transform and projected compatibility input are selectable. | Shared double transform uses the source `ENGINE.ASM`/P4 `prep_rot1/2` coefficient sign, as do P1/P3/P8. Legacy fixed-point object/camera matrices and XY remain for visibility/order and recovery. The camera profile keeps focal scales 192/160, center 160/100, and depth z+7600. | Remove duplicate legacy matrices only after scene decisions no longer depend on them. Preserve mesh groups, morph preparation, legacy visibility flags, sort order, normal/environment UV generation, palette offsets, logo, and outro. |
| P5 — torus ustep village | Camera-space triangle; signed int32 XYZ and packed 8.8 UVs. | P2/P5 shared world transforms use Q15 integer matrix arithmetic. Enhanced clip/project is double after that integer transform. Torus deformation is scene/frame dependent. | Feed source V3D positions and camera pose to the shared double transform before Q15 narrowing; carry torus deformation in double. Preserve mirror bake, world water polygon, ripple update, sun, and palette sequence. |
| P6 — gratki | No triangle geometry. | Indexed bump-map kernel and palette schedule. | Remain on the 2D compatibility path. |
| P7 — gratki + woda | No triangle geometry. | Indexed phase mixer, water simulation, and page swaps. | Remain on the 2D compatibility path. |
| P8 — nad czerwonym lampa | Double camera XYZ/UV by default; legacy transform and projected compatibility input are selectable. | Shared double Euler transform feeds enhanced geometry; legacy fixed-point transforms/XY remain for visibility/order and recovery. The profile maps positive depth to 7600−z and preserves P8's zoom signs and center 160/100. Authored UVs promote from 8.8; normal-derived UVs can be generated in double. | Remove duplicate legacy matrices only after scene decisions no longer depend on them. Preserve P8's distinct axis signs, face visibility rule, painter sequence, environment UVs, per-face palette offsets, sun, flashes, and outro. |

The source inventory is documented in the current
[renderer architecture](RENDERER_ARCHITECTURE.md#current-renderer-inventory),
[P4/P8 reconstruction](P4_P8_SCENES.md), and
[enhanced renderer contract](ENHANCED_RENDERER.md#per-scene-backend-and-fallback-capabilities).
P1/P3/P4/P8 now use the common double camera-input path by default.
`--enhanced-transform=legacy` selects their old integer/fixed-point pose while
keeping camera clipping/projection; `--enhanced-input=projected` selects the
earlier integer-pixel compatibility input. P2/P5 remain on their world route
with Q15 transforms. All six 3D scenes share clipping/projection and
perspective-correct UV interpolation, but the shared floating transform is not
yet connected to P2/P5. Authored P1/P3/P4/P8 UVs still originate in 8.8
([numeric contracts](GEOMETRY_NUMERIC_CONTRACTS.md#scene-adapter-contracts)).

The original DOS executable and the native VOODKA.exe exact route retain
scene-specific integer projection and raster behavior. The reference
executable now routes all six 3D scenes through shared tiled rasterization and
camera-space clipping/projection. P1/P3/P4/P8 also use shared double transform
math before legacy integer XY narrowing; their original transforms,
visibility, and ordering still run. P2/P5 still use Q15 position transforms.
The remaining target is to move P2/P5 source transforms into the shared
floating stage, retire duplicate legacy work safely, and verify scene profiles
against DOS reference frames.

### Existing projection equations to preserve as camera profiles

The unified pipeline must keep each scene's authored view direction, scale,
screen center, and axis signs. It should express them as per-frame camera
profiles, not replace them with one arbitrary FOV:

| Scene | Current screen mapping in the native port | Profile data to retain |
|---|---|---|
| P1 | D = z - 3600; sx = sh_x + zoomx*x/D; sy = sh_y + zoomy*y/D. | The enhanced profile maps forward depth to `3600 - z` and focal lengths to `-zoomx/-zoomy`, which is algebraically identical. Preserve frame-varying zoomx/zoomy and sh_x/sh_y. |
| P2/P5 | D = z + 2960; sx = 160 + 185*x/D; sy = 100 + 185*y/D. | Shared camera basis, 185 focal scale, center 160/100, and near/far range. |
| P3 | D = z - 6200; sx = sh_x + (zoom+32)*x/D; sy = sh_y + zoom*y/D. | Frame-varying zoom and center; retain the scene's axis signs and dual-map UV semantics. |
| P4 | D = z + 7600; sx = 160 + 192*x/D; sy = 100 + 160*y/D. | Positive screen Y factor and scene-specific camera/object transform composition. |
| P8 | D = z - 7600; sx = 160 + 192*x/D; sy = 100 - 160*y/D. | P8's opposite denominator/Y signs; its view transform must preserve the current orientation and winding. |

These equations are calibration constraints, not a recommendation to retain
integer division. The P1 mesh in `head_vertices.inc` has a maximum source radius
of 1424.9, well inside its camera plane at z=3600. Its forward view depth is
therefore `3600 - z`; smaller z is farther away. The current camera profiles
map the legacy depth signs/offsets and focal lengths into positive view depth,
then use the shared double-precision near/far/side clipper and projection.
P1/P3 zoom and shifts remain per-frame state. The current P1/P3/P4/P8 profiles
use near depth 1 and far depth 262144; original-DOS capture review must confirm
those clipping limits. The legacy scene XY calculations still run for existing
visibility/culling and fallback behavior. The remaining target is to remove
those duplicate integer divides only after scene decisions no longer depend on
them.

## Proposed architecture

### 1. One versioned geometry contract

Add a new versioned POD sidecar for enhanced geometry. Do not change the
established C/NASM frame, triangle, worker, or render-state layouts in place.
The projected triangle record stores integer XY and packed attribute lanes.
The existing V1 camera input stores int32 camera XYZ and packed 8.8 UVs. V2
adds double camera XYZ/UV lanes for P1/P3/P4/P8, and a versioned transform
request describes int16 source positions, normals, integer Euler angles,
translations, and double output buffers. Keep both ABIs while the exact and
legacy-transform adapters remain supported
([render_state.h](../port/engine/core/render/render_state.h),
[enhanced_renderer.h](../port/platform/enhanced_renderer.h#L249)).

The new input should describe:

- immutable source positions and indexed faces, with source integer assets
  converted once to double before any transform;
- a scene/instance pose and camera profile for the current frame;
- active UV lanes, normals, and per-face material or palette operations;
- culling, winding, clipping, opaque-depth, and stable-order policy;
- ordered non-geometry passes and an exact-mode fallback token.

Use explicit size/version fields, fixed-width integer IDs, double fields,
checked capacities, and stable ownership for frame lifetime. Never pass C++
containers or allocator ownership through the NASM ABI. Keep an old exact
triangle callback available only to the explicit exact renderer; it must not
be the failure fallback for the unified floating-point default.

### 2. Shared frame math context and scene profiles

Build one immutable math context per frame containing:

- double-precision local-to-world, world-to-view, and projection matrices;
- viewport, focal scales, principal point, positive-forward convention,
  near/far clip values, and raster scale;
- scene pose values derived from the original angle, camera-path, and
  animation state;
- the explicit cull, depth, sample, and attribute policies.

Use one documented matrix ABI and multiplication convention. A recommended
contract is column vectors with clip = P * V * M * position;
legacy matrices must be adapted explicitly instead of being reinterpreted by
layout. Compute matrix products once per frame/instance, transform each source
vertex once, and share the result across indexed faces. Preserve the original
angle sequence and timing; evaluate the same authored pose in double rather
than repeatedly truncating each multiply to Q15 or an integer screen value.

Scene profiles translate legacy constants into the shared context. They are
data and pose adapters, not alternative projection implementations. The
profile may supply signed focal scales and axis conversions where that is
required to preserve P1/P3/P4/P8 orientation. P4/P8 visibility bits and
scene-specific winding rules remain explicit.

Transform normals in double with the corresponding normal matrix; use the
inverse transpose if a scene introduces nonuniform scale, and normalize only
where that scene's material requires it. P1/P4/P8 normal-derived environment
coordinates must be generated from the double transformed normals before
projection rather than from the current integer rotated-normal buffers.

| Proposed module boundary | Responsibility |
|---|---|
| Scene geometry adapters | Export source/deformed mesh positions, per-frame pose values, material IDs, UV/normal lanes, and ordered pass markers. Never emit screen XY. |
| Frame math context and camera profiles | Build double model/view/projection matrices and scene-specific lens, center, depth, axis, clipping, and viewport settings once per frame/instance. |
| Shared geometry math | Transform positions/normals, classify outcodes, clip in homogeneous coordinates, divide by W, and validate projected bounds. |
| Triangle setup | Convert projected doubles to the chosen sample grid once; prepare top-left coverage, depth, and perspective attribute planes once per primitive. |
| Shared tile renderer | Reuse current bounded bins and workers for coverage, depth test, perspective attribute recovery, material sampling, palette resolve, and output. |
| Scene pass scheduler | Preserve original geometry/effect/overlay ordering, ModPos gates, VBL waits, palette changes, and presentation events. |

The generic clipping and projection code has since moved into Engine.Render.Geometry
(`port/engine/core/render/geometry_pipeline.*`). It receives explicit viewport,
projection, near/far, and side-plane equation inputs; VOODKA transform and camera
policy stays in Demo.Reference (`port/demo/voodka/reference/scene_geometry_policy.*`).
EnhancedRenderer remains the frame owner. This separation preserves the original
proposal's responsibility boundaries without introducing a second frame-state owner.

### 3. Homogeneous transform, clip, and project

For every 3D scene, transform each double source position to clip coordinates
(Xc,Yc,Zc,Wc). Clip triangles against all six homogeneous view-frustum planes
before division. Use common-plane outcodes to reject fully outside triangles
and skip clipping for fully inside triangles, then clip crossing polygons
with a bounded buffer. Every generated intersection must interpolate every
active vertex attribute with the same edge parameter. Reject NaN, infinity,
invalid W, capacity overflow, and coordinates outside documented numeric
bounds before raster preparation.

Choose one clip convention in the ABI. The recommended convention is positive
forward W with -W <= Xc <= W, -W <= Yc <= W, and 0 <= Zc <= W; the projection
matrix encodes each scene's near/far interval. Scene-specific axis reversals
belong in the view/profile transform, not in separate clipping code.

Only after clipping, divide Xc/Yc/Zc by Wc and map to the viewport. Keep W
and reciprocal W for later depth and attribute interpolation. The current
P2/P5 helper already clips in double and projects to 1/256-pixel screen
coordinates; retain its proven clip-plane tests, but move the start of double
precision earlier to the source transform and expand the contract to every
3D scene ([Engine geometry pipeline](../port/engine/core/render/geometry_pipeline.cpp),
[Demo.Reference projection policy](../port/demo/voodka/reference/scene_geometry_policy.cpp)).

### 4. One perspective-correct raster contract

At triangle setup, construct screen-space planes for reciprocal W, depth, and
each active attribute. For screen barycentric weights λ, recover an attribute
as:

  attribute = sum(lambda_i * attribute_i / W_i) / sum(lambda_i / W_i)

Texture U and V use this rule for every scene and every active UV lane. Do not
interpolate raw UV affinely after projection. P3 evaluates perspective-correct
U/V for both texture reads, then retains its legacy nearest fetch and
modulo-256 index addition. P4/P8 retain palette offsets and environment-map
coordinates as material inputs. P1 normal-derived UVs are computed before
projection and carried as attributes.

Use one depth convention. For a positive-forward camera where clip W is
camera depth, reciprocal depth q=1/W is a practical choice: interpolate q
linearly across the raster, compare larger q as nearer, and use a double
depth buffer as the correctness reference. Define equal-depth ties with a
stable command sequence. Opaque geometry uses depth testing by default;
painter-only behavior requires an explicit scene/pass reason. Logos, sun,
flashes, water composition, palette changes, and outros stay in their
existing ordered passes around the 3D draw.

Keep double precision for projected positions, plane setup, reciprocal depth,
and attribute interpolation through sample evaluation. The final sample grid
is necessarily discrete. It may quantize screen coordinates once to the
existing 1/256-pixel subpixel grid and use 64-bit top-left edge functions for
deterministic coverage; this is a final raster coverage rule, not an early
integer projection. Keep a double-edge reference mode until parity tests
prove the quantized coverage path has no cracks, double ownership, or changed
depth decisions.

### 5. Shared CPU execution and failure behavior

Reuse the existing tile bins, exclusive tile ownership, material sampling,
palette resolve, and output staging. Triangle transforms, clipping, and setup
run once before binning; raster workers only advance depth and attribute
planes over their tiles. Transform-vertex reuse and clip outcodes are
frame-local and keyed by instance/pose/frame, not raw pointers that may be
reused by the arena. SIMD is a later kernel choice; double scalar math is the
reference implementation and is always available.

Scene-specific effects may continue to generate indexed textures and update
water or palette state in their original order. Any 3D triangle that displays
those resources, including a water surface, must still enter the shared
transform/clip/project path. Only actual 2D overlays and the P6/P7 pixel
effects stay outside it.

The unified default must never send a projected triangle to an exact callback
when the new setup fails. Failure must discard the incomplete enhanced frame
and either re-render through the same double-precision scalar path or report a
bounded frame failure. Preserve the existing exact renderer as an explicit
compatibility selection. This avoids a silent per-frame switch back to an
approximate projection.

### 6. CPU performance without early precision loss

Use double precision for the correctness path, but keep it out of work that
does not need to be repeated. Build camera and instance matrices once per
frame/object, transform each vertex once, reuse outcodes, clip only crossing
triangles, prepare plane gradients once, and let the existing disjoint tile
workers advance those planes. Do not perform matrix operations in the pixel
loop. Profile transform, clip, triangle setup, perspective recovery, texture
sampling, and resolve independently at scales 1/2/4.

The larger double-vertex and attribute records increase frame scratch and
bandwidth. Include transformed vertices, clipped polygons, commands, tile
references, and double depth storage in the bounded-memory budget before
raising scene limits. Keep the double scalar path as the oracle. SIMD,
single-precision storage, fused operations, and approximate reciprocals are
candidate implementations only after they preserve the declared screen,
texture, and depth error bounds and improve measured whole-scene p50/p95.

## Compatibility and target boundaries

Keep the scene timeline, ModPos/VBL scheduling, mesh composition, animation
state, face visibility flags, material IDs, and ordered 2D passes unchanged.
Map the old projection scales, centers, signs, and depth offsets into scene
profiles before considering any visual redesign. Correct perspective UVs and
subpixel coordinates will change some pixels by design; parity means the
objects, motion, composition, palette operations, and authored timing remain
correct, not that perspective-correct samples equal legacy affine output.

The original DOS tree is a reference-only source and should remain
byte-identical. The native VOODKA_REFERENCE executable is the first
implementation target because it already links the enhanced C++ renderer and
defaults to enhanced rendering. The shipped VOODKA.exe is separately built
with an assembly-only platform source list. If “by default” includes that
binary, a later release phase must explicitly revise that build contract or
provide and qualify a no-CRT floating-point geometry core. Until then, describe
the guarantee as reference-renderer-only; do not claim every distributed
renderer uses the new projection.

The V3D asset viewer and VIRTUAL loader/check utility are separate tools, not
gameplay scene routes. They may adopt the camera module later if shared
diagnostic views are desired, but they are not part of the six-scene runtime
acceptance gate.

## Implementation status

| Status | Current evidence |
|---|---|
| Implemented and reusable | Shared enhanced tile rasterization and double-precision six-plane clipping/projection for all six 3D scene routes; P1/P3/P4/P8 shared double Euler transform and V2 double camera XYZ/UV input; reciprocal-depth and perspective UV planes; indexed material resolve, worker-safe bins, bounded staging. |
| Partially implemented | P1/P3/P4/P8 transforms still start from int16 vertices and integer angle units; authored UVs promote from 8.8. P2/P5 positions still come from Q15 transforms. Raster X/Y quantize to 1/256 pixel. Enhanced camera-space input uses per-pixel depth for P1-P5/P8; projected compatibility input remains depth-disabled. Original transforms and XY projection still run in P1/P3/P4/P8 for scene decisions and fallback. |
| Compatibility paths | `--enhanced-transform=legacy` retains integer/fixed-point camera transforms for P1/P3/P4/P8; `--enhanced-input=projected` preserves affine integer-XY input; `--renderer=exact` selects the scene's exact rasterizer. These are not the enhanced camera-input default. |
| Not implemented | Double source transform for P2/P5; retirement of duplicate P1/P3/P4/P8 legacy transform/projection work; explicit homogeneous matrix/W pipeline; full original-DOS visual acceptance; and lower-end CPU performance qualification. |

The [numeric contract tests](GEOMETRY_NUMERIC_CONTRACTS.md#validation-coverage)
cover the custom camera profiles' side, near, and far clipping, projection
signs, and interpolation of both UV lanes. The renderer self-test also covers
fractional double transforms, normal UV output, the source matrix sign across
P1/P3/P4/P8, and double camera V2 submission. Enhanced P1 checkpoints at
ModPos `0x100` and `0x200` show the broad head/eye silhouette restored rather
than collapsed. At `0x300`, geometry is broadly aligned but logos differ; the
captures are 10 VBL frames apart, so deterministic VBL replay remains
necessary. A synchronized P4 floating/legacy camera capture at ModPos
`0x1000` / VBL 918 showed the full cave and central geometry aligned. These
checks do not establish whole-timeline original-DOS visual parity or lower-end
CPU performance.

## Prioritized implementation checklist

1. [ ] **Freeze the mathematical and visual contract.** Record handedness,
   axis direction, world units, matrix order, clip-space convention, W sign,
   near/far values, pixel center, projection signs, material lanes, depth
   direction, and per-scene draw order. Capture deterministic scene
   checkpoints at camera cuts, near-plane crossings, animation/deformation
   extremes, palette changes, and outro boundaries. Keep exact captures as
   the authored-look reference.

2. [x] **Add the versioned camera-input and floating transform path.**
   P1/P3/P4/P8 submit double camera XYZ/UV lanes through V2 records and use a
   shared double Euler batch transform by default. The regression test covers
   fractional translation, normal-derived UVs, and the source matrix sign for
   all four scenes; its original P1/P3/P8 sign error is fixed.
   Integer source positions/angles and promoted 8.8 authored UVs remain the
   input precision limits. P2/P5 are not yet connected to this transform API.

3. [ ] **Move P2/P5 transforms to the shared double path.** These scenes
   already provide camera-space geometry to enhanced clipping, so they
   validate the new transform boundary first. Convert immutable V3D
   positions and frame pose before Q15 truncation; keep per-frame torus
   deformation in double. Acceptance: every submitted P2/P5 triangle reports
   the new input mode, existing pass timing is unchanged, and deterministic
   captures show no geometry disappearing at the near/far planes.

4. [x] **Submit P1 and P3 through the shared double transform.** Their
   transformed camera coordinates and UV lanes reach V2 camera input by
   default; P3 carries both map UV lanes and keeps nearest sampling plus
   modulo-256 index addition. The projected and legacy-transform adapters
   remain selectable. Original transforms and legacy XY records still run for
   compatibility and scene visibility/order logic.

5. [x] **Submit P4 and P8 through the shared double transform.** Their double
   XYZ and UV attributes reach common clipping/projection by default. P4 uses
   the same `prep_rot1/2` coefficient sign used by the shared source engine;
   P1/P3/P4/P8 now use that sign consistently. The paired P4 scene capture
   confirms its earlier full-model displacement is corrected at the measured
   checkpoint. P8 retains its axis conventions. Scene visibility, sorting,
   and palette offsets remain intact; original transforms still run for those
   decisions and exact recovery.

6. [x] **Make camera input the enhanced reference default.** P1/P3/P4/P8 now
   use camera input; P2/P5 keep their world route. All six 3D geometry routes
   use the shared clip/project/raster math, while P6/P7 remain indexed effects.
   `--enhanced-input=projected` and `--renderer=exact` remain explicit
   compatibility selections. Extending the transform to P2/P5 and complete
   full-demo acceptance remain open.

7. [ ] **Validate projection, clipping, interpolation, and depth.** Add tests
   for known camera points, each scene's legacy camera mapping, shared-edge
   coverage, every clip plane and corner, W near zero, non-finite and extreme
   values, intersecting triangles, reversed submission order, equal-depth
   ties, and correct near/far occlusion. Render oblique checkerboards and
   compare perspective-correct UVs against an analytic ray/plane or dense
   supersample oracle. Require serial and worker outputs to match.

8. [ ] **Validate scene fidelity and runtime performance.** Compare full
   timeline recordings at the same ModPos/VBL checkpoints. Require calibration
   landmarks within 0.25 logical pixels and stable-frame silhouettes with IoU
   of at least 0.995 unless a reviewed scene change explains the difference.
   Track palette/frame order and intentional overlays; approve
   perspective-driven texture changes per scene instead of hiding them behind
   a global image hash. On declared low-end and reference x64
   CPUs, report transform, clip, setup, raster, resolve, memory, p50/p95
   frame time, and missed 70 Hz retraces. Promotion gate: no missed retraces
   and p95 end-to-end frame time within 14.29 ms on the declared minimum
   target.

9. [ ] **Qualify optimized arithmetic and release scope.** Keep double scalar
   transforms and interpolation as the oracle. Promote float32, SIMD, FMA,
   or approximate reciprocal kernels only when they meet published screen,
   UV, depth, and image error bounds and improve measured whole-scene time.
   Separately decide whether the shipped VOODKA.exe build contract will adopt
   the new core; preserve the DOS source and exact renderer until that
   release migration passes ABI, visual, and performance gates.

## Source map

- Scene inventory and current default routes:
  [RENDERER_ARCHITECTURE.md](RENDERER_ARCHITECTURE.md),
  [ENHANCED_RENDERER.md](ENHANCED_RENDERER.md).
- P1/P3 projection and enhanced submissions:
  [eye_glass_scene.asm](../port/demo/voodka/scenes/p1/eye_glass_scene.asm),
  [tunnel_wiggles_scene.asm](../port/demo/voodka/scenes/p3/tunnel_wiggles_scene.asm),
  [projected_scene_profile.cpp](../port/demo/voodka/reference/projected_scene_profile.cpp#L35).
- P2/P5 transforms, legacy projection, and camera-space submission:
  [vr_object_prepare.asm](../port/demo/voodka/scenes/shared_vr/vr_object_prepare.asm#L37),
  [Demo math adapters](../port/demo/voodka/scenes/shared_vr/engine_math_compat.asm#L94),
  [Engine Q15 transforms](../port/engine/core/math/xyz_transform_q15.asm),
  [vr_project_vertices.asm](../port/demo/voodka/scenes/shared_vr/vr_project_vertices.asm#L1),
  [object_rasterizer.asm legacy projection](../port/demo/voodka/scenes/shared_vr/object_rasterizer.asm),
  [enhanced camera-space submission](../port/demo/voodka/scenes/shared_vr/object_rasterizer.asm).
- P4/P8 transforms and projection:
  [processor_showcase_scene.asm](../port/demo/voodka/scenes/p4/processor_showcase_scene.asm),
  [projection_math.inc](../port/demo/voodka/scenes/p4/projection_math.inc),
  [rotation.asm](../port/demo/voodka/scenes/p8/rotation.asm).
- Archival DOS projection and shared transform sources:
  [P1.ASM](../demoscene-absence-voodka-master/CODE/P1/P1.ASM#L559),
  [P3.ASM](../demoscene-absence-voodka-master/CODE/P3/P3.ASM#L642),
  [ENGINE.ASM](../demoscene-absence-voodka-master/CODE/INC/ENGINE.ASM#L332),
  [PERSP.PM](../demoscene-absence-voodka-master/CODE/INC/PERSP.PM#L10),
  [P4.ASM](../demoscene-absence-voodka-master/CODE/P4/P4.ASM),
  [P8.ASM](../demoscene-absence-voodka-master/CODE/P8/P8.ASM).
- Current enhanced projection math and input contracts:
  [geometry_pipeline.h](../port/engine/core/render/geometry_pipeline.h),
  [geometry_pipeline.cpp](../port/engine/core/render/geometry_pipeline.cpp),
  [scene_geometry_policy.cpp](../port/demo/voodka/reference/scene_geometry_policy.cpp),
  [enhanced_renderer.h](../port/platform/enhanced_renderer.h#L188).
- Exact versus reference build boundary:
  [platform CMake source lists](../port/platform/CMakeLists.txt#L14),
  [reference renderer selection](../port/platform/app.cpp#L435).
