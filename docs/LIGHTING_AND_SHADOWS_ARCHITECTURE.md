# CPU Lighting and Shadow Architecture

- **Document type:** source assessment and implementation architecture; no implementation changes made.
- **Review date:** 2026-11-29.
- **Scope:** original DOS rendering, the native exact port, the enhanced CPU renderer, and the scene-specific water effects.
- **Decision boundary:** new general lighting and shadow work belongs in the optional enhanced renderer. The shipped exact renderer remains an authentic indexed-color path.

## 1. Executive decision

VOODKA has several authored shading effects, but it does not have a reusable mesh-lighting or shadow system. The classic scenes use palette ramps, normal-derived texture coordinates, lookup maps, and indexed screen effects. The enhanced renderer adds a simple face-lighting pass, a tiled worker pipeline, inverse-depth testing, and palette-aware color conversion. A separate water subsystem has its own reflection, refraction, absorption, foam, and specular model.

The recommended target is a small, scene-driven lighting subsystem inside the enhanced renderer:

1. Preserve the DOS and native exact paths, indexed arithmetic, scene ordering, palette changes, and timeline behavior.
2. Keep the existing enhanced flat palette shading as an explicit compatibility material mode.
3. Add versioned light and material contracts, a defined normal-space contract, linear-light material evaluation, and a scalar correctness path.
4. Build on the current enhanced geometry preparation, depth buffer, tile bins, worker executor, SIMD dispatch, and palette resolver. Do not create a second renderer or a general-purpose scene graph.
5. Add one directional light and per-pixel Lambert diffuse first. Add specular response, point and spot lights, and shadow maps only as measured, opt-in quality features.
6. Use a single light-space depth map for directional or spot shadows as the first general shadow technique. Keep planar shadows for explicit planar effects. Do not start with shadow volumes, cascades, or screen-space AO.
7. Preserve water as a separate effect domain. Share low-level color conversion or lighting math only after a demonstrated benefit and without changing its scene profile semantics.

This architecture does not claim that new lighting is implemented or benchmarked. A per-scene baseline, fixtures, and acceptance gates are part of the first implementation phase below.

## 2. Existing implementation assessment

### 2.1 Renderer and scene paths

| Path or scene | Current shading-related behavior | What it is and is not |
|---|---|---|
| DOS and native exact renderer | Scene-authored indexed textures and palettes, per-face ordering, palette animation, and specialized raster/effect kernels. | This is the fidelity contract. It has no general light list, material BRDF, light visibility buffer, or shadow-caster pass. |
| [P1, oko + szklo](../port/demo/voodka/scenes/p1/eye_glass_scene.asm) | Mesh normals are rotated and can supply normal-derived UVs to the enhanced camera-triangle adapter. | Normal lookup/texturing is not a general diffuse or specular material. |
| [P2, swiatynia city](../port/demo/voodka/scenes/p2/temple_city_scene.asm) | Shared VR-world geometry and object rendering; screen-space water/picture and palette passes remain ordered scene effects. Some legacy object modes derive texture coordinates from normals. | Indexed or normal-driven surface appearance, not a shared scene-light system. |
| [P3, tunel + wygibasy](../port/demo/voodka/scenes/p3/tunnel_wiggles_scene.asm) | Dual indexed texture channels are sampled and combined with exact modulo-256 index arithmetic; selected geometry also supplies normal-derived UVs. | The two-texture index operation is a material contract that must remain intact. It must not be reinterpreted as RGB lighting before the index result is formed. |
| [P4, processorek Nevosolek](../port/demo/voodka/scenes/p4/processor_showcase_scene.asm) | Per-face records select planar texture coordinates, normal-derived lookup coordinates, or source position/ramp values; face palette offsets select authored ramps. | The source calls one mode “phong”, but it is a normal-driven texture/lookup mapping, not a per-pixel Phong BRDF. |
| [P5, torus ustep village](../port/demo/voodka/scenes/p5/torus_village_scene.asm) | Shared VR-world objects plus mirror-bake, water polygon, ripple, and palette passes. | The main geometry and water/effect paths have different material and depth semantics. |
| [P6, gratki](../port/demo/voodka/scenes/p6/bump_mapped_face_scene.asm) | An indexed 2D bump/environment lookup uses image-neighbor differences and a scene-owned lookup table. | It has no 3D normal field or shadow receiver geometry. This effect should remain on its own indexed path. |
| [P7, gratki + woda](../port/demo/voodka/scenes/p7/water_ripple_scene.asm) | Indexed phase mixing and ripple rendering over 2D pages. | It has no 3D mesh-lighting inputs. |
| [P8, nad czerwonym lampa](../port/demo/voodka/scenes/p8/red_lamp_scene.asm) | Per-face material records select authored/planar or normal-derived UVs, with palette offsets and ordered sun/flash/outro effects. | The legacy “phong” route is a lookup-texture mode; sun sprites and palette flashes are authored effects, not dynamic light sources. |

The source-side scene details are in [ENHANCED_RENDERER.md](ENHANCED_RENDERER.md), [RENDERER_ARCHITECTURE.md](RENDERER_ARCHITECTURE.md), and the scene modules under [port/demo/voodka/scenes](../port/demo/voodka/scenes). The original P4/P8 per-face flags and the shared VR object rasterizer explain why the historical “Phong” label cannot be used as evidence of a conventional BRDF.

### 2.2 Enhanced geometry lighting today

The enhanced C++ renderer computes one shade value while preparing each triangle. It forms the face normal from the cross product of the camera-space triangle edges, normalizes it, and evaluates a fixed camera-space direction approximately equal to (-0.20, 0.30, -0.93). It takes the absolute dot product, making the calculation two-sided, then maps the result to 16 levels with a floor of 0.25 and a maximum of 1.0. Degenerate or very small normals return level 15, which is full brightness.

The triangle shade value is carried to texture sampling. The palette quantizer builds a 16-by-256 shade map, so a sampled palette index can be shaded and resolved through the active palette. This avoids evaluating a lighting equation for every covered sample, but it also means:

- Lighting is fixed relative to the camera, not defined by the scene.
- Every face is flat shaded; vertex normals are not interpolated for mesh lighting.
- The absolute dot product lights both face orientations instead of applying a one-sided diffuse term or a material double-sided policy.
- The constant 25-percent floor acts as ambient fill without a separately configurable ambient model.
- Specular response, emissive materials, point/spot lights, cast shadows, normal maps, and occlusion are absent.
- A degenerate face becomes brightest instead of using an explicit unlit, invalid-normal, or neighboring-normal policy.
- The factor and direction are embedded in the renderer, and the lighting result is reduced to a 4-bit shade level before palette lookup.

This is a reasonable low-cost compatibility effect for the enhanced reference path, but it is not a foundation for physically meaningful multi-light rendering without a distinct material mode.

### 2.3 Existing infrastructure that should be reused

The enhanced renderer already provides the most important substrate: shared geometry clipping and triangle setup, tiled rasterization, a worker executor, inverse-depth testing for enhanced opaque geometry, frame storage budgeting, and palette-aware output modes. P1/P3/P4/P8 submit camera-space triangles through shared preparation; P2/P5 submit VR-world geometry through their scene adapters. The exact path and enhanced path are intentionally distinct; see [DEPTH_ORDERING_ARCHITECTURE.md](DEPTH_ORDERING_ARCHITECTURE.md).

Color handling already supports compatibility, display RGB, and linear-light modes. Palette conversion has decoded linear palette data and indexed/high-color lookup structures. The current shade-map builder scales palette values directly in compatibility or display-encoded space unless linear-light mode is selected; display-space multiplication is not physically linear. New material lighting must decode to linear before evaluating light and encode or quantize only at resolve. The display-encoded and compatibility modes remain necessary for existing enhanced captures and should not silently change.

### 2.4 Separate water shading

The water code is a specialized CPU shading path, not a general mesh-lighting subsystem. Its enhanced water renderer uses a water-specific profile and input model. The shading kernel normalizes a surface normal and view vector, evaluates Schlick Fresnel and a total-internal-reflection check, samples prebuilt per-channel Beer-Lambert absorption tables, adds scatter and caustic gain, and computes a fixed-direction Blinn-style specular term. Foam is derived from water-field Jacobian and slope inputs. The P2/P5/P7 scene profiles declare an exact-index tier and distinguish screen-water from world-patch domains; the enhanced water renderer also has its own configured color-shading path.

The water renderer currently supplies a display-RGB shading configuration to this specialized path. This is useful evidence that project-owned CPU material math can be expressed with explicit inputs and configuration, but also means its color-space choice needs its own review. It should not be treated as proof that mesh lighting, shadows, or arbitrary transparent water have already been solved. The dedicated assessment is [WATER_RENDERING_SYSTEM_ARCHITECTURE.md](WATER_RENDERING_SYSTEM_ARCHITECTURE.md).

### 2.5 Main architectural gaps

| Priority | Gap | Consequence |
|---|---|---|
| P0 | No general light, material, shadow-caster, or shadow-map contract. | Scene code cannot declare reusable lighting without adding another scene-specific path. |
| P0 | “Shade” is folded into indexed texture sampling and palette resolution. | A future RGB material evaluator needs a clear boundary so indexed operations and dynamic palette epochs remain correct. |
| P1 | No shared normal-space and normal-transform contract across the double camera path and Q15 VR-world path. | Interpolated lighting can flip, scale incorrectly, or vary between scene adapters. |
| P1 | No direct-light visibility test or shadow pass. | Depth testing of the camera view alone cannot determine whether another surface occludes a light. |
| P1 | Material inputs are largely texture selectors, UV lanes, palette offsets, and quality hints. | Albedo, emissive, roughness, metallic, opacity, alpha cutoff, and double-sided policy are not represented consistently. |
| P1 | Existing lighting is quantized face shading. | Smooth highlights and shadow edges are impossible without a separate evaluation path. |
| P2 | No lighting-specific counters or cross-scene benchmark matrix. | There is no evidence for selecting per-pixel versus per-vertex shading, shadow-map resolution, or filter cost. |
| P2 | “Phong” is used by legacy data paths for lookup mapping. | Reusing those names for new BRDF modes would blur compatibility behavior and new material semantics. |

## 3. Algorithm choices for a CPU renderer

### 3.1 Lighting

| Technique | CPU cost and strengths | Limitations | Recommendation |
|---|---|---|---|
| Constant ambient | Almost free and stable. | Flattens geometry and cannot represent direction. | Keep as a small baseline term; do not use it as the only “modern” lighting model. |
| Hemispherical ambient | A normal dot and lerp per vertex or pixel; gives a simple ground/sky gradient. | Still not visibility-aware; scene-tuned. | Optional replacement for constant ambient when a scene benefits. |
| Lambert diffuse | One normalized dot and clamp per light. | No view-dependent highlight or roughness. | First real mesh-lighting model and scalar reference implementation. |
| Gouraud diffuse/specular | Evaluates at vertices and interpolates; low raster cost. | Small highlights can vanish and interpolation is less accurate on large triangles. | Performance tier or fallback for high overdraw/low-resolution scenes. |
| Per-pixel Phong/Blinn-Phong | Adds view-dependent highlights; Blinn uses a half-vector and supports cheap specialization. | Specular exponent and normalization cost more; non-energy-conserving and artist-authored. | Balanced enhanced mode, opt-in per material. Prefer Blinn-Phong as the inexpensive specular option. |
| Cook-Torrance GGX | Better roughness and energy behavior with metallic response. | More math and data, especially geometry terms and normalization. | High-quality experimental tier only after per-scene benchmarks show a useful visual gain. |
| Normal mapping | Adds detail without extra triangles. | Requires normal-map assets, tangents, tangent handedness, correct transforms, and an agreed color/data format. | Later capability; do not infer normal maps from current normal-derived UVs. |
| Screen-space AO | Reuses depth and can add contact darkening. | Radius, edge, and temporal artifacts; consumes bandwidth and scales with resolution. | Defer. Prefer authored/baked vertex AO where assets support it. Add short-radius AO only as an optional high tier after shadow and depth validation. |

Use a linear-light diffuse/specular evaluation. For each surface, N is a unit normal, V points from the surface to the eye, and L points from the surface to a light. A compact model is:

    Lo = emissive + albedo * ambient_irradiance
         + sum(light_visibility * attenuation *
           (albedo * diffuse_weight * max(dot(N, L), 0) + specular))

Directional lights have constant L and no distance attenuation. A point light uses a bounded inverse-square term, for example:

    attenuation(d) = range_fade(d) / max(d*d, minimum_distance*minimum_distance)

The range fade reaches zero smoothly at the configured light radius. A spot light multiplies this by a smooth cone factor based on dot(-L, spot_direction) between its inner and outer cone cosines. Validate and normalize light direction once at submission, not for every pixel.

For Blinn-Phong, H = normalize(L + V), and specular is material specular color multiplied by max(dot(N, H), 0) raised to the material exponent. For a later GGX tier, use a documented Cook-Torrance implementation with GGX normal distribution, Smith masking-shadowing, and Schlick Fresnel; keep its scalar reference path and test finite inputs and grazing angles. Emissive color is added independently of direct-light visibility.

Avoid evaluating square roots, trigonometric functions, or general-purpose powers per pixel in the baseline model. Precompute light terms and use specialized material kernels. Approximation tables or reciprocal-square-root approximations require error tests against the scalar reference.

### 3.2 Shadows

| Technique | Suitability | Recommendation |
|---|---|---|
| Shadow mapping | General for moving triangle geometry; a depth-only pass and texture lookup fit a software rasterizer. Resolution and bias are visible limitations. | First general solution. Start with one directional or spot map per selected scene/light and reuse shared clipping, triangle setup, tile scheduling, and depth conventions where possible. |
| Planar projection | Very cheap for a known plane and a small caster set. | Keep for authored planar effects such as a ground-plane shadow when the scene contract is explicitly planar. It is not the general mesh shadow system. |
| Shadow volumes | Requires robust closed silhouettes, stencil/counting or equivalent per-pixel work, and additional geometry processing. | Do not start here. It is poorly matched to the current indexed software pipeline and scene asset guarantees. |
| Screen-space contact shadows | Reuses camera depth and can add local contact detail. | Optional later adjunct only. It misses off-screen casters and inherits depth discontinuity artifacts. |
| Baked shadow/light maps | Very cheap at runtime and stable. | Strong option for static authored scenes if a compatible asset pipeline exists; no evidence currently establishes those assets or formats. |

For a shadow map, transform caster triangles into light space and store the nearest normalized light depth. Start with 32-bit depth and a documented linear mapping for directional lights; choose and test the mapping for spot lights before narrowing precision. At a shaded sample, project into that map and compare receiver depth against the stored depth with a small constant plus slope-scaled bias. A normal offset may be added when validated against grazing-angle acne and detached-contact tests. Keep out-of-frustum behavior explicit; do not sample undefined memory or treat map borders inconsistently.

Hard shadows use one comparison. Percentage-closer filtering averages a small, fixed set of comparisons; it does not blur the depth map. Begin with hard shadows and measure a 2×2 or 3×3 PCF variant. Larger kernels multiply memory reads and soften contact edges. Avoid cascades until one stable light-space map demonstrably lacks coverage or resolution in a real scene. Avoid cubemap point-light shadows in the first version because six caster passes and six map faces are expensive.

Use a stable light projection fitted to scene bounds and snap its origin to shadow texels where practical. Start with one map resolution tier and benchmark 256², 512², and 1024² before fixing defaults. Bias is for numeric precision and surface slope, not a substitute for resolution; too much bias detaches contact shadows. Conventional depth comparison with PCF avoids variance-map light-bleed behavior, but it does not repair missing caster coverage or projection gaps. Cache only when both geometry and light-transform revisions are unchanged. The animated camera, geometry, palette, and ModPos state make unconditional per-scene caching unsafe.

Opaque geometry casts and receives shadows. Alpha-cutout geometry may cast when the caster pass uses the same texture and cutoff as the color pass. Blended sprites and water do not cast by default; any translucent-shadow approximation needs an explicit material policy and separate validation.

### 3.3 Color and materials

Decode palette and texture albedo into linear RGB before lighting. Keep texture/index operations that are part of scene semantics intact, then evaluate lighting on the resolved material color. This is especially important for P3's modulo-256 dual-index combination. Keep palette changes ordered and attach the correct palette epoch to any cached material conversion.

Accumulate the small number of light contributions in float32 linear color. This supports values above display white without adding a full-resolution HDR target if the renderer accumulates a sample in registers and stores only the format required by later compositing. Define a bounded exposure/tone-map step only when output values exceed display range; otherwise avoid tone mapping. Convert to display-encoded RGB or quantize to the active palette at the final resolve. Palette quantization and optional dithering happen after lighting and compositing, not once per light.

The first material contract should support albedo, emissive, opacity/alpha cutoff, shading model, normal source, and explicit two-sided state. Add roughness/metallic only with the GGX tier. Preserve palette index offsets and legacy lookup modes as separate material operations. A texture used as a normal map is data, not sRGB color.

## 4. Target architecture

### 4.1 Frame pipeline

~~~mermaid
flowchart TD
    A[Scene adapters submit geometry, materials, and lights] --> B[Transform and clip geometry; prepare world/camera positions and normals]
    B --> C[Build shadow maps for enabled shadow-casting lights]
    C --> D[Build screen tiles and compact per-tile light lists]
    D --> E[Rasterize opaque samples with depth, material sampling, lighting, and shadow visibility]
    E --> F[Composite ordered transparent sprites and authored scene effects]
    F --> G[Post-process in linear color where enabled]
    G --> H[Resolve to RGBA or active palette; present]
~~~

This is the enhanced-renderer path only. Exact indexed commands continue through their existing ordered rasterizers and palette operations. Existing scene-specific water and other authored effects keep their declared order and domain.

### 4.2 Components and ownership

| Component | Responsibility | Ownership boundary |
|---|---|---|
| Scene light/material adapter | Declares immutable lights and maps existing face/object material records to explicit material IDs. | Scene code supplies values and IDs; it does not run pixel lighting or allocate frame buffers. |
| Lighting contracts | Versioned light, material, normal, and quality structures with finite/range validation. | C-compatible where NASM submits data; append-only version/size rules protect assembly callers. |
| Geometry lighting preparation | Produces camera/world positions and normalized normals; applies the correct normal matrix and handedness policy. | Reuses existing geometry transforms and clipping. Static source data may be cached; animated transforms are frame state. |
| Light tiler | Bins conservative light screen bounds into existing raster tiles. Stores compact contiguous indices. | Frame-owned, preflighted against the renderer budget, stable order, no per-pixel locks or allocation. |
| Shadow renderer | Builds light-space depth for eligible casters and exposes shadow visibility samples. | Reuses triangle coverage rules and worker scheduling; owns bounded depth-map storage and cache keys. |
| Lighting evaluator | Scalar reference and specialized SIMD kernels for ambient, Lambert, optional Blinn, and later GGX. | Called by raster kernels with already validated material/light state; no virtual dispatch per sample. |
| Palette/color resolver | Converts indexed albedo and final linear color using the active palette epoch. | Extends/reuses the current quantizer; legacy palette modes retain their existing lookup behavior. |
| EnhancedRenderer | Owns stage ordering, tile execution, frame budgets, fallback, and presentation state. | Remains the single frame orchestrator; no second renderer or scene graph. |

Suggested internal data is compact and immutable for the duration of a frame:

- Light array: type, flags, world position/direction, linear color and intensity, range/cone terms, shadow-map index, and stable ID.
- Material table: texture/index bindings, albedo/emissive factors, alpha policy, normal source, shading-model ID, and optional roughness/metallic.
- Per-vertex prepared data: position, transformed normal, and perspective-correct interpolation terms required by the current rasterizer.
- Per-tile light ranges: offset/count into a contiguous light-index array, with a defined overflow path.
- Shadow-map record: dimensions, light view-projection, depth storage, bias parameters, filter mode, and geometry/light revision key.

Do not persist raw asset pointers in a cache beyond their owner lifetime. Use existing frame budgeting and preallocation patterns. If a tile exceeds its light-list capacity, use a correct slower fallback or reject the configured light set before rendering; never silently drop lights or allocate from the pixel loop.

### 4.3 Normal, depth, and order contracts

Define normal spaces explicitly: asset/object, world, camera, and tangent. Transform normals with the inverse-transpose of the position transform when non-uniform scaling exists; orthonormal rotation may use its rotation matrix. Normalize after transformation and after interpolation. Define whether imported face winding is front-facing and represent two-sided materials explicitly. A zero-length or non-finite normal gets a documented fallback, never an implicit full-bright response.

Reuse the enhanced camera depth test for visible opaque samples. Shadow depth is in light space and has an independent format, projection, quantization, and bias contract. Document conversion and comparison direction so camera inverse-depth values are never accidentally compared with light depth. Respect the existing equal-depth tie and ordered-overlay rules.

## 5. Performance design

- Keep the current tile executor as the work scheduler. Render independent tiles in parallel; each output pixel and shadow-map tile has one writer.
- Build conservative light bounds once per frame. Use compact tile-local lists so each pixel evaluates only relevant lights. Keep list construction deterministic and bounded.
- Prepare normalized directional vectors, cone cosines, attenuation coefficients, material constants, palette-decoded colors, and shadow transforms once per frame or material revision.
- Fuse material sampling, depth test, and lighting in the existing raster loop to avoid full-frame intermediate light buffers. Keep a scalar kernel as the reference and add SIMD after the data contract stabilizes.
- Specialize common paths: unlit indexed, legacy shade-map, one directional Lambert, and directional Lambert plus specular. Avoid per-pixel branches on unrelated material features.
- Use existing CPU dispatch conventions for SSE2/AVX2. Keep pixels within a tile owned by one worker; use worker-local counters and scratch to avoid atomics and false sharing.
- Preflight all per-frame light lists and shadow storage against the existing renderer memory budget. Shadow storage grows with map resolution and light count; expose this as a quality budget.
- Cache static transforms, palette decodes, and shadow maps only with explicit revision keys. Dynamic scene state is driven by the demo timeline, so cache invalidation must include geometry, object transform, light transform, and relevant material/palette revisions.
- Make quality choices explicit: unlit/legacy compatibility, one-light core, multi-light balanced, and optional shadow/specular high quality. Quality fallback must be deterministic and visible in profiling counters.
- Do not enable lighting on P6/P7 indexed 2D effects or the exact renderer. P2/P5 water remains in its water-specific pipeline unless a separate compatibility-preserving integration is designed.

## 6. Validation and benchmark strategy

No lighting-specific baseline, benchmark, or visual comparison was run for this architecture-only review. Establish one before implementation and record machine, compiler, build configuration, renderer mode, scale, worker count, and scene/ModPos for every result.

### Correctness fixtures

Create deterministic CPU fixtures for:

- A diffuse plane at front, back, and grazing orientations; non-uniform transforms; degenerate and non-finite normals.
- Directional, point, and spot lights at known distances, range boundaries, and cone boundaries.
- Shadowed and unshadowed receivers, thin/overlapping casters, contact edges, grazing angles, map borders, bias extremes, and moving light projections.
- Hard shadow and PCF footprints, including comparison against a slow scalar implementation.
- Linear-light palette decoding, palette-epoch changes, bright values above display white, final tone mapping/quantization, and colored emissive materials.
- Alpha-cutout caster agreement and blended-material no-cast defaults.
- P3 dual-index arithmetic, P4/P8 palette offsets, and legacy shade-map operation remaining byte-for-byte unchanged.

### Scene and full-demo validation

- Capture the exact renderer and compare indexed pixels plus palette state at representative and transition ModPos values for all eight scenes. Exact output must remain identical.
- Capture the current enhanced renderer as the pre-lighting baseline, then compare each opt-in material mode for P1-P5 and P8. P6/P7 remain exact indexed effects.
- Add known-light reference captures for each migrated scene. Report mean, 95th-percentile, and maximum pixel error only for modes intended to preserve a known image; new lighting requires reviewed reference images rather than pretending it is pixel-identical to the old art.
- Exercise water, mirror, sun, flash, logo, sprite, and outro passes around their ordering boundaries.
- Run a complete demo playback with audio and verify that ModPos/timeline progression, scene transitions, and shutdown are unchanged. Separate visual/audio acceptance from unit math tests.
- Repeat captures with 1, 2, 4, and 8 workers. Image output must be deterministic for a fixed build/configuration, and there must be no flicker or stale shadow cache across scene changes.

### Performance matrix and gates

Benchmark every scene and full playback at internal scales 1, 2, and 4 and worker counts 1, 2, 4, and 8. For mesh scenes, compare lighting off, one directional light, multiple lights, hard shadows, and filtered shadows; for P6/P7, verify that the new mesh features are bypassed and indexed output stays unchanged. Record median, p95, and p99 frame time, FPS, CPU utilization, per-stage time, tile-work distribution, shaded samples, light evaluations, shadow-map samples, allocations per frame, and peak frame storage. Collect cycles, instructions, cache misses, and memory-bandwidth counters where the target profiler supports them.

Use a repeatable Release build, warm-up frames, alternating baseline/variant runs, identical ModPos inputs, and enough paired runs for confidence intervals. Include 256², 512², and 1024² shadow-map experiments before selecting a default. Report whole-frame and stage costs separately.

Proposed go/no-go gates for implementation review:

- Zero dynamic allocations in the raster, light-evaluation, and shadow-sampling loops after frame setup.
- No exact-path indexed pixel or palette differences.
- One directional light adds no more than 15% to p95 frame time in scenes where lighting covers most visible geometry; revise this threshold only with measured baseline evidence.
- One hard-shadow directional map adds no more than 30% to p95 frame time in the selected pilot scene; PCF cost is reported separately and remains opt-in unless its visual benefit justifies it.
- No worker-count-dependent output changes, deadlocks, stale map reuse, or audio/timeline drift.
- Any memory-budget failure selects a documented fallback before committing partial enhanced output.

These are proposed acceptance thresholds, not benchmark results.

## 7. Migration plan and actionable checklist

| ID | Priority and action | Dependencies | Acceptance criteria |
|---|---|---|---|
| L0 | **P0 — Baseline and fixture set.** Record current exact/enhanced captures, per-scene frame-time profiles, memory budget, worker configuration, and full-playback timeline. Add scalar math fixtures before any optimized kernel. | None | Reproducible commands and machine metadata; all scenes represented; exact indexed captures include palette state; no implementation performance claim without paired results. |
| L1 | **P0 — Lighting/material and color contracts.** Specify versioned light/material structures, normal-space convention, double-sided and alpha policies, palette epoch, and overflow behavior. Separate legacy shade-map mode from new lighting mode. | L0 | ABI layout and validation are documented; scene adapters can submit immutable state without modifying exact rendering; invalid/non-finite input fails safely. |
| L2 | **P1 — Normal preparation.** Reuse geometry transforms, add correct normal transforms and deterministic normalization/fallbacks, and define camera/world/tangent inputs for P1-P5/P8. | L1 | Fixture normals agree with scalar reference within fixed tolerance; front/back and non-uniform-scale cases are correct; thread-count images match. |
| L3 | **P1 — Linear material path and one-light diffuse.** Decode palette albedo to linear, add ambient plus directional Lambert, then quantize/output once. Keep current legacy shade path selectable. | L1, L2 | Color-chart and plane tests pass; P3 index combination and P4/P8 palette offsets remain exact in legacy mode; proposed p95 budget is met or the feature remains opt-in. |
| L4 | **P1 — Per-vertex and per-pixel quality kernels.** Add Gouraud as a low-cost mode and per-pixel Lambert/Blinn as the balanced mode, with shared material evaluation and a scalar oracle. | L3 | Highlight/grazing fixtures pass; image results are deterministic; both modes have measured frame-time and quality comparison on each applicable scene. |
| L5 | **P1 — Tile light lists and SIMD.** Bin point/spot bounds to existing tiles, add bounded compact storage, and vectorize only after scalar correctness is stable. | L3 | Light-list overflow is correct and bounded; scalar/SIMD outputs satisfy documented tolerances; 1/2/4/8-worker scaling and cache behavior are recorded. |
| L6 | **P1 — Shadow-map core.** Add one directional/spot light-space depth map and reuse clipping, triangle setup, coverage rules, and worker scheduling. Begin with hard compare and opaque casters. | L0, L1, L2, L3, L5 | Occluder/receiver and bias fixtures pass; no camera-depth/light-depth confusion; map storage is preflighted; selected pilot scene shows no leaks, acne, or detached shadows at approved capture points. |
| L7 | **P2 — Bias, filtering, stability, and cache.** Add slope/normal bias, optional small PCF, stable projection/texel snapping, and revision-keyed static map reuse. | L6 | Grazing-angle and temporal motion captures pass; cache invalidation tests cover ModPos, transform, material, and palette state; PCF cost and visual benefit are measured separately. |
| L8 | **P2 — Scene migration.** Bind explicit material IDs and lighting profiles incrementally for mesh scenes. Keep water and indexed 2D effects under their existing contracts. | L3-L7 | All scenes and full demo pass; no scene-order/timeline regressions; fallback remains available per scene; exact renderer remains unchanged. |
| L9 | **P3 — Optional advanced features.** Evaluate point/spot shadows, normal maps, emissive/roughness/metallic materials, GGX, baked AO, and short-radius screen-space AO one at a time. | L4-L8 | Each feature has an asset contract, scalar test, visual capture, measured CPU/memory cost, and an explicit enable/default decision. Remove any feature that has no measurable visual value or exceeds its budget. |

Do not move the new mode to the enhanced default until the per-scene and full-demo gates pass. Do not remove or repurpose legacy shade-map, normal-derived UV, palette-ramp, or indexed bump behavior as part of this migration.

## 8. Known limitations and open questions

- Source normals and material semantics are not uniform across the camera-space and VR-world scene adapters. Each migration needs a source-grounded normal and material audit.
- Current historical “Phong” records often select normal-driven texture coordinates. They cannot be converted to a specular model without preserving the existing lookup mode separately.
- No reusable shadow-caster topology or static baked-light asset format was established in this review.
- Point-light shadowing, transparent shadows, cascades, temporal filtering, and general SSAO are intentionally outside the first implementation.
- The enhanced pipeline is palette-oriented. True RGB materials need a measured memory and quantization policy, particularly at 4× scale and under animated palette changes.
- Existing water shading is a specialized model with its own configuration and domain rules; merging it into mesh lighting could change P2/P5/P7 behavior.
- This review did not run builds, tests, benchmarks, or full playback because the requested task is architecture-only. Those remain L0 validation work, not completed acceptance criteria.

## 9. Source and related architecture references

- [Enhanced renderer](../port/platform/enhanced_renderer.cpp), [palette quantizer](../port/platform/enhanced_palette_quantizer.cpp), [tile binner](../port/platform/enhanced_tile_binner.h), and [tile executor](../port/platform/enhanced_tile_executor.h)
- [Water shading and water renderer](../port/engine/core/water/water_shading.cpp) and [water profiles](../port/demo/voodka/reference/water_scene_profiles.cpp)
- [Shared VR object rasterizer](../port/demo/voodka/scenes/shared_vr/object_rasterizer.asm) and [object preparation](../port/demo/voodka/scenes/shared_vr/vr_object_prepare.asm)
- [Scene capability matrix](ENHANCED_RENDERER.md)
- [Depth ordering and visibility](DEPTH_ORDERING_ARCHITECTURE.md)
- [Geometry numeric contracts](GEOMETRY_NUMERIC_CONTRACTS.md)
- [Water system architecture](WATER_RENDERING_SYSTEM_ARCHITECTURE.md)
- [Original P4 and P8 source](../demoscene-absence-voodka-master/CODE/P4/P4.ASM), [P8.ASM](../demoscene-absence-voodka-master/CODE/P8/P8.ASM)
