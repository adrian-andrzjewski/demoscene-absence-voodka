# Unified Floating-Point Projection Architecture

**Audit date:** 2026-11-22

**Scope:** the original DOS game renderer, the native Windows exact path, and
the enhanced reference renderer. This is an architecture proposal based on the
current source and renderer contracts. No implementation files were changed.

## Executive recommendation

The native port already has a reusable enhanced triangle rasterizer, but the
geometry reaching it has two different contracts. P2/P5 submit camera-space
triangles; P1/P3/P4/P8 submit integer screen coordinates after their own
fixed-point transforms and projections. The P2/P5 clip/project code uses
double precision, but its input positions were already rounded by integer
scene transforms and its UVs are still packed unsigned 8.8 values. Therefore
the current implementation does not provide floating-point projection from
source geometry for all 3D scenes.

The required change is a new common scene-to-raster contract, not an inverse
projection of the existing screen-space triangles. All six 3D scenes must
provide pre-projection geometry, per-frame pose, camera parameters, and
material attributes to one double-precision transform, clip, and project
pipeline. That pipeline must clip before division, retain homogeneous W,
interpolate depth and attributes with perspective correction, and feed one
shared rasterizer. Scene adapters may preserve camera calibration, material
rules, culling, ordering, and effects; they must not pre-project vertices.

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
| P1 — oko + szklo | Projected triangle; integer screen XY and packed 8.8 UVs. | Shared integer rotate_shape/rotate_normals; p_calc divides by z−3600 using per-frame zoom and screen shifts. | Supply model-space or posed 3D vertices before p_calc. Preserve normal-derived UV generation, mesh sort, face culling, palette timing, dissolve, and logo passes. |
| P2 — swiatynia city | Camera-space triangle; signed int32 XYZ and packed 8.8 UVs. | Shared VR path: vprep/vrot use Q15 integer matrix arithmetic and integer camera translation. Exact vk_persp divides by z+2960; enhanced clipping/projection happens again in C++. | Replace Q15 position transforms with double transforms from source mesh and scene pose. Preserve world order, face rules, material selection, and later water/picture/palette passes. |
| P3 — tunel + wygibasy | Projected triangle with two packed UV lanes. | Shared integer shape rotation plus P3 preparation/deformation; p_calc divides by z−6200 and uses per-frame zoom and shifts. | Provide 3D vertices before projection and preserve both UV lanes. Keep the two nearest indexed fetches followed by modulo-256 index addition, plus tunnel lookup, rolling-screen, sun, palette, and retrace order. |
| P4 — processorek Nevosolek | Projected triangle; integer screen XY and packed UVs. | Scene-specific object/camera matrix work uses fixed-point multiply/shift; VK_P4_PROJECT_XY_V1 divides by z+7600 with focal scales 192/160 and center 160/100. | Export unprojected composed meshes and a double pose. Preserve mesh groups, morph preparation, legacy visibility flags, sort order, normal/environment UV generation, palette offsets, logo, and outro. |
| P5 — torus ustep village | Camera-space triangle; signed int32 XYZ and packed 8.8 UVs. | P2/P5 shared world transforms use Q15 integer matrix arithmetic. Enhanced clip/project is double after that integer transform. Torus deformation is scene/frame dependent. | Keep the shared world adapter, but feed it double transformed vertices and double deformed torus positions. Preserve mirror bake, world water polygon, ripple update, sun, and palette sequence. |
| P6 — gratki | No triangle geometry. | Indexed bump-map kernel and palette schedule. | Remain on the 2D compatibility path. |
| P7 — gratki + woda | No triangle geometry. | Indexed phase mixer, water simulation, and page swaps. | Remain on the 2D compatibility path. |
| P8 — nad czerwonym lampa | Projected triangle; integer screen XY and packed UVs. | Scene-specific fixed-point object/camera transforms; p8_rot projects with denominator z−7600, X scale +192, Y scale −160, and center 160/100. | Export unprojected mesh groups and double pose. Preserve P8's distinct axis signs, face visibility rule, painter sequence, environment UVs, per-face palette offsets, sun, flashes, and outro. |

The source inventory is documented in the current
[renderer architecture](RENDERER_ARCHITECTURE.md#current-renderer-inventory),
[P4/P8 reconstruction](P4_P8_SCENES.md), and
[enhanced renderer contract](ENHANCED_RENDERER.md#per-scene-backend-and-fallback-capabilities).
P1/P3/P4/P8 use the shared enhanced rasterizer only after their own
projection. P2/P5 reach the shared camera-space path, but their transform
results are integers. The current enhanced numeric contract confirms both
boundaries: projected-scene inputs are integer pixels, while camera-space
inputs are int32 positions and 8.8 UVs, converted to double only in the
enhanced preparation stage ([numeric contracts](GEOMETRY_NUMERIC_CONTRACTS.md#scene-adapter-contracts)).

The original DOS executable and the native VOODKA.exe exact route retain
scene-specific integer projection and raster behavior. In the native port,
P1/P2 use the shared textured mapper, P3 has its dual-map span routine, P4
uses the bounded NASM P4 rasterizer, and P8 has a local face routine; the DOS
P4/P8 paths are scene-local as well. The reference executable's enhanced
default already routes all six 3D scenes through one tile rasterizer, but
four arrive only after projection. Consequently, replacing the enhanced
pixel filler alone cannot meet the requested geometry contract; the
scene-to-raster inputs and transforms must change.

### Existing projection equations to preserve as camera profiles

The unified pipeline must keep each scene's authored view direction, scale,
screen center, and axis signs. It should express them as per-frame camera
profiles, not replace them with one arbitrary FOV:

| Scene | Current screen mapping in the native port | Profile data to retain |
|---|---|---|
| P1 | D = z - 3600; sx = sh_x + zoomx*x/D; sy = sh_y + zoomy*y/D. | Frame-varying zoomx/zoomy and sh_x/sh_y; establish the visible sign of D from scene culling before mapping it to positive camera W. |
| P2/P5 | D = z + 2960; sx = 160 + 185*x/D; sy = 100 + 185*y/D. | Shared camera basis, 185 focal scale, center 160/100, and near/far range. |
| P3 | D = z - 6200; sx = sh_x + (zoom+32)*x/D; sy = sh_y + zoom*y/D. | Frame-varying zoom and center; retain the scene's axis signs and dual-map UV semantics. |
| P4 | D = z + 7600; sx = 160 + 192*x/D; sy = 100 + 160*y/D. | Positive screen Y factor and scene-specific camera/object transform composition. |
| P8 | D = z - 7600; sx = 160 + 192*x/D; sy = 100 - 160*y/D. | P8's opposite denominator/Y signs; its view transform must preserve the current orientation and winding. |

These equations are calibration constraints, not a recommendation to retain
integer division. In the new path, each adapter must map its legacy camera
coordinates into one declared positive-forward view space, put the offsets
and sign changes into matrices/profile fields, and then use the same
homogeneous projection and clipping implementation. P1/P3 zoom and shifts
remain per-frame state. Near-plane rules must be explicitly chosen from the
visible geometry; replacing a zero divisor with one or allowing signed
division through zero is not a clipping policy.

## Proposed architecture

### 1. One versioned geometry contract

Add a new versioned POD sidecar for enhanced geometry. Do not change the
established C/NASM frame, triangle, worker, or render-state layouts in place.
The current triangle record stores integer XY and packed attribute lanes, and
the current world input stores int32 camera XYZ plus packed 8.8 UVs; neither
can carry the precision needed by this proposal
([render_state.h](../port/core/engine/render_state.h#L220),
[enhanced_renderer.h](../port/platform/enhanced_renderer.h#L188)).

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

The existing enhanced_geometry_math module is a starting point for shared
geometry math, not the entire proposed module: it currently starts with
camera-space int32 inputs. Keep the new responsibility boundaries explicit
even if the first implementation retains EnhancedRenderer as the frame owner.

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
3D scene ([enhanced_geometry_math.cpp](../port/platform/enhanced_geometry_math.cpp#L10),
[projection](../port/platform/enhanced_geometry_math.cpp#L52)).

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
| Implemented and reusable | Shared enhanced tile rasterization, six-plane P2/P5 clipping, double projection and attribute planes, reciprocal-depth interpolation, indexed material resolve, worker-safe bins, bounded staging. |
| Partially implemented | P2/P5 begin enhanced clipping/projection in double, but their positions were produced by Q15/integer transforms and their UV inputs are 8.8. Raster X/Y are quantized to 1/256 pixel and depth storage is float. |
| Not connected to the unified path | P1/P3/P4/P8 float transforms, camera-space submission, clip-plane clipping, perspective-correct UVs, and depth testing. Their enhanced path still receives projected integer XY and packed 8.8 UVs. |
| Not implemented | Common double transform API, double UV input records, shared per-scene camera profiles, all-six-scene FP default, all-scene depth policy, and unified scalar failure fallback. |

The existing [numeric contract tests](GEOMETRY_NUMERIC_CONTRACTS.md#validation-coverage)
already cover clip planes, double clipping/intersection, checked projection,
viewport quantization, edge bounds, and enhanced setup failure. They do not
prove double transforms for any scene, perspective-correct sampling for P1/P3/
P4/P8, or a no-projected-input default route.

## Prioritized implementation checklist

1. [ ] **Freeze the mathematical and visual contract.** Record handedness,
   axis direction, world units, matrix order, clip-space convention, W sign,
   near/far values, pixel center, projection signs, material lanes, depth
   direction, and per-scene draw order. Capture deterministic scene
   checkpoints at camera cuts, near-plane crossings, animation/deformation
   extremes, palette changes, and outro boundaries. Keep exact captures as
   the authored-look reference.

2. [ ] **Add the versioned double geometry ABI and scalar math oracle.**
   Define source vertices, double pose/camera records, UV lanes, material
   operations, command sequence, and explicit capacities without changing
   existing C/NASM offsets. Add analytic projection and independent
   high-precision reference fixtures before routing a scene.

3. [ ] **Move P2/P5 transforms to the shared double path.** These scenes
   already provide camera-space geometry to enhanced clipping, so they
   validate the new transform boundary first. Convert immutable V3D
   positions and frame pose before Q15 truncation; keep per-frame torus
   deformation in double. Acceptance: every submitted P2/P5 triangle reports
   the new input mode, existing pass timing is unchanged, and deterministic
   captures show no geometry disappearing at the near/far planes.

4. [ ] **Migrate P1 and P3 before their p_calc projection.** Export their
   source or prepared 3D vertices and frame zoom/shift to the shared context.
   Preserve their rotation order and normal-derived UV construction. For P3,
   test both UV planes and modulo-256 palette-index addition separately.
   Acceptance: zero enhanced calls to the projected-triangle API from either
   scene and identical ModPos/VBL event and pass-order checkpoints. Compare
   image changes with per-scene fidelity metrics, not exact pixel hashes.

5. [ ] **Migrate P4 and P8 pose builders.** Convert their composed object and
   camera transforms, animation/morph state, and per-vertex positions to
   double before projection. Preserve their distinct focal/Y signs, visibility
   flags, face order, and palette offsets. Acceptance: all mesh groups and
   intentionally unculled faces are present; no triangle reaches the
   default renderer as screen XY.

6. [ ] **Make the unified path the reference default and close bypasses.**
   Route all six 3D scene IDs and 3D point primitives through the same
   transform/clip/project/raster contract. Keep P6/P7 on indexed effects.
   Add counters/assertions proving that a default 3D frame has no projected
   geometry submissions and no exact fallback. Exact mode remains the
   explicit compatibility opt-out.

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
  [p1.asm](../port/core/parts/p1.asm#L773),
  [p3.asm](../port/core/parts/p3.asm#L861),
  [projected_scene_profile.cpp](../port/platform/projected_scene_profile.cpp#L35).
- P2/P5 transforms, legacy projection, and camera-space submission:
  [vprep.asm](../port/core/engine/vprep.asm#L37),
  [vrot.asm](../port/core/engine/vrot.asm#L1),
  [persp.asm](../port/core/engine/persp.asm#L1),
  [p2draw.asm legacy projection](../port/core/engine/p2draw.asm#L158),
  [enhanced camera-space submission](../port/core/engine/p2draw.asm#L379).
- P4/P8 transforms and projection:
  [p4.asm](../port/core/parts/p4.asm#L1464),
  [p4_math.inc](../port/core/parts/p4_math.inc#L13),
  [p8_rot.asm](../port/core/parts/p8_rot.asm#L667).
- Archival DOS projection and shared transform sources:
  [P1.ASM](../demoscene-absence-voodka-master/CODE/P1/P1.ASM#L559),
  [P3.ASM](../demoscene-absence-voodka-master/CODE/P3/P3.ASM#L642),
  [ENGINE.ASM](../demoscene-absence-voodka-master/CODE/INC/ENGINE.ASM#L332),
  [PERSP.PM](../demoscene-absence-voodka-master/CODE/INC/PERSP.PM#L10),
  [P4.ASM](../demoscene-absence-voodka-master/CODE/P4/P4.ASM),
  [P8.ASM](../demoscene-absence-voodka-master/CODE/P8/P8.ASM).
- Current enhanced projection math and input contracts:
  [enhanced_geometry_math.h](../port/platform/enhanced_geometry_math.h#L10),
  [enhanced_geometry_math.cpp](../port/platform/enhanced_geometry_math.cpp#L10),
  [enhanced_renderer.h](../port/platform/enhanced_renderer.h#L188).
- Exact versus reference build boundary:
  [platform CMake source lists](../port/platform/CMakeLists.txt#L14),
  [reference renderer selection](../port/platform/app.cpp#L435).
