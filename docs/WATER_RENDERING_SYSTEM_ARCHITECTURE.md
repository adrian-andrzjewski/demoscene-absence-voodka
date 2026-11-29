# Unified CPU Water System Architecture (Enhanced Renderer)

- **Document type:** architecture and implementation plan. No implementation was performed for this document; no source files were changed.
- **Date:** 2026-11-27
- **Scope:** the enhanced (`VOODKA_REFERENCE.exe`) CPU renderer and the three water effects in P2/P5/P7. The shipped `VOODKA.exe` and the classic exact path are explicitly out of scope for behavior changes.
- **Evidence base:** source inspection of the current port, the existing water assessment, the enhanced renderer, and the validation infrastructure. Performance figures below are **analytic cost estimates and design budgets**, not measurements; every claim of that kind is labeled.

## 1. Executive decision

VOODKA does not need a general-purpose fluid simulator. It needs one **reusable CPU water subsystem with three authored profiles** and a strict compatibility boundary:

1. **Exact profile (unchanged).** Keep the current signed-16 ripple recurrence, byte-level drop writes, palette-index arithmetic, page cadence, and ModPos gates in NASM. This is the only path in the shipped executable.
2. **Enhanced Core profile (new default in enhanced mode).** One signed/floating height-field solver, analytic Gerstner superposition, typed resource views, palette-resolve-before-filter sampling, Fresnel/refraction shading in linear light, and depth-aware compositing. P2/P5/P7 submit one water command type with scene-authored profiles; they no longer own independent simulation code.
3. **Enhanced Quality tiers (opt-in, measured).** Adaptive water geometry LOD for P5, half-resolution planar reflection, procedural caustics, and an optional FFT spectrum provider. Each tier is admitted only when it passes a visual gate and a measured per-pass cost gate.

The FFT ocean simulation is **not** the default. At 320x200 logical resolution, with three small authored effects and a 70 Hz retrace-paced timeline, a 2D spectral transform per frame is not justified by visual benefit. It is specified as a bounded, optional provider for the P5 open-water surface, admitted only by measurement (Section 5.4).

The single most important architectural rule is that **water behavior is data, not scene code**: field extents, strides, border policy, damping, drop pattern, tick cadence, source/target formats, palette policy, and shading tier live in a versioned profile. A scene may choose a profile; it may not bypass resource validation or invent a private simulation.

## 2. Current implementation assessment

### 2.1 What exists today

| Scene | Effect today | Simulation | Output | Enhanced involvement |
|---|---|---|---|---|
| P2 swiatynia city | 320x80 screen-space displaced picture strip over a copied 320x200 backdrop | 320x200 int16 pages, stride 640 B, interior 318x80 at word 321, damping shift 6 | Opaque indexed pixels; `(source_index * intensity) >> 8` | World geometry only; water is NASM; static pass metadata exists |
| P5 torus ustep village | 128x128 ripple field writes a 256x256 indexed texture; screen crop is OR-masked into that texture | 128x128 int16 pages, stride 256 B, interior 126x126 at word 129, damping shift 6 | Indexed texture sampled by the world water polygon via `textury[0]` | World geometry only; water/mirror are NASM; static pass metadata exists |
| P7 gratki + woda | 160x100 ripple field; 2x2 output blocks over 320x200; seven phase image/palette pairs | 160x100 int16 pages, stride 320 B, interior 158x98 at word 161, damping shift 4 | Opaque indexed pixels; same index-brightness multiply | Compatibility presentation; only the phase mixer has a scalar/AVX2 path |

Sources: P2 [`temple_city_scene.asm`](../port/demo/voodka/scenes/p2/temple_city_scene.asm#L723-L796) and [`reflective_floor_water.inc`](../port/demo/voodka/scenes/p2/reflective_floor_water.inc#L53-L211); P5 [`torus_village_scene.asm`](../port/demo/voodka/scenes/p5/torus_village_scene.asm#L347-L517) and [`water_texture_ripple.inc`](../port/demo/voodka/scenes/p5/water_texture_ripple.inc#L40-L215); P7 [`water_ripple_scene.asm`](../port/demo/voodka/scenes/p7/water_ripple_scene.asm#L53-L245) and [`water_ripple.inc`](../port/demo/voodka/scenes/p7/water_ripple.inc#L28-L196).

The only shared simulation primitive is [`water_ripple_step.inc`](../port/engine/core/render/water_ripple_step.inc#L1-L23), a NASM inline macro:

```text
s   = wrap16(up + down + left + right)
v   = wrap16((s >>a 1) - old_center)       ; arithmetic shift, 16-bit wrap
new = wrap16(v - (v >>a damping_shift))
```

P2/P5 use damping shift 6; P7 uses 4. The macro deliberately leaves page selection, traversal, bounds, and border handling to each call site. This is necessary for exact parity and is the root cause of the duplication: the three scenes independently own drop cursors, page counters, clipping, source addressing, and shading.

`shared_water/water_state.asm` holds three 32-bit arena offsets (`_obrazek`, `_bufor1`, `_bufor2`) used as sequential scene storage slots, not as an owning interface. P1.3 moved page and drop-cursor state into one 24-byte record per scene ([`water_types.h`](../port/engine/core/water/water_types.h)), reset at scene entry; there is no longer a shared `nPage` ([`water_state.asm`](../port/demo/voodka/scenes/shared_water/water_state.asm#L1-L16)).

### 2.2 Integration with the enhanced renderer

- The enhanced renderer has **only triangle and point commands**; there is no effect command execution path ([`enhanced_renderer.cpp`](../port/platform/enhanced_renderer.cpp#L417-L445), `submit*` entries at `:2459-2842`).
- `VK_RENDER_PASS_OP_WATER_DRAW`, `MIRROR_BAKE`, and `RIPPLE_UPDATE` exist as enum values in [`demo_render_contract.h`](../port/demo/voodka/render/demo_render_contract.h#L55-L69) and are emitted only by the static [`scene_pass_plan.cpp`](../port/demo/voodka/reference/scene_pass_plan.cpp#L161-L380). Validation tools consume them; runtime code does not.
- `VoodkaRenderEffect` is consumed only by P6/P7 scene assembly, not by C++ dispatch. P7's `VK_RENDER_INDEXED_EFFECT_WATER_SIMULATION` bit is used for presentation routing ([`scene_indexed_compatibility_profile.cpp`](../port/demo/voodka/reference/scene_indexed_compatibility_profile.cpp#L53-L66)).
- The shipped exact product links no-op enhanced stubs ([`enhanced_renderer_stub.asm`](../port/demo/voodka/compatibility/enhanced_renderer_stub.asm#L44-L52)). Any new enhanced water entry point is therefore reference-only by construction.
- The enhanced renderer already owns the machinery a water subsystem needs: 16x16 tile bins with stable submission order ([`enhanced_tile_binner.h`](../port/platform/enhanced_tile_binner.h#L20-L127)), a bounded `TileExecutor` pool ([`enhanced_renderer.cpp`](../port/platform/enhanced_renderer.cpp#L1111-L1235)), a float inverse-depth surface allocated on demand (`:5102-L5160`), palette-resolve-before-filter sampling (`:6721-L6751`), a 96 MiB frame-storage budget with `FrameStoragePlan` (`:3919-L4053`), and a full exact fallback that replays untouched indexed commands (`:4555-L4561`).
- The sprite compositor resolves into the completed scene after geometry and before post-filter/present ([`software_sprite_compositor.h`](../port/engine/core/render/software_sprite_compositor.h#L225-L363)). Water must join that ordered color pipeline, not write the indexed target directly in enhanced mode.

### 2.3 Defects and limits the architecture must not inherit

These are source-confirmed properties of the current exact implementation; they are a separate safety track and must not be silently "fixed" inside a fidelity change:

- P5 writes up to 256 bytes past its 65536-byte `_waterWorld` in the final output row; the next allocation is `_bufor1`, so the spill aliases a live ripple page ([`water_texture_ripple.inc`](../port/demo/voodka/scenes/p5/water_texture_ripple.inc#L201-L215), [`torus_village_scene.asm`](../port/demo/voodka/scenes/p5/torus_village_scene.asm#L173-L183)).
- P5 reads 254 bytes past a 32768-byte page while computing right/bottom gradients ([`water_texture_ripple.inc`](../port/demo/voodka/scenes/p5/water_texture_ripple.inc#L142-L163)).
- P2 and P5 mask picture offsets to 16 bits; a large displacement can index beyond the 64000-byte and 16384-byte assets while remaining inside the arena ([`reflective_floor_water.inc`](../port/demo/voodka/scenes/p2/reflective_floor_water.inc#L180-L187), [`water_texture_ripple.inc`](../port/demo/voodka/scenes/p5/water_texture_ripple.inc#L184-L193)).
- P5's mirror bake ORs into an uncleared texture and is followed by a full texture rewrite in the same frame; P0.5 names this exact rule `VK_WATER_P5_MIRROR_OR_TRANSIENT_V1` and proves the OR is consumed by the world draw before the rewrite, not accumulated across frames ([`torus_village_scene.asm`](../port/demo/voodka/scenes/p5/torus_village_scene.asm#L417-L439)).
- The exact recurrence advances once per displayed frame, not by elapsed time; P7's initial phase field range does not exercise int16 wrap ([`ASSET_FORMATS.md`](ASSET_FORMATS.md#L485-L502)).
- The P7 phase mixer has scalar/AVX2 dispatch; no ripple simulation or water draw is SIMD, and no water-specific benchmark exists.

Full detail, including finding classification and existing test coverage, is in [`WATER_RENDERING_ARCHITECTURE_ASSESSMENT.md`](WATER_RENDERING_ARCHITECTURE_ASSESSMENT.md). The design below assumes those findings remain valid until captures prove otherwise.

## 3. Design principles

1. **Exact is irreversible; enhanced is additive.** No change to exact arithmetic, byte writes, palette timing, presentation order, or ModPos gates. Enhanced water is a new command path in the reference executable, selected by profile.
2. **Music owns the timeline.** P2 water gate `0x073F`, P5 `0x1B3F`, and P7 `0x203F` remain scene-owned. Enhanced simulation uses a deterministic tick derived from the retrace delta; it never samples wall-clock time inside a kernel and never changes phase boundaries.
3. **Resource views, not arena offsets.** Every field, source, target, and table is passed with pointer, byte length, row stride, format, extent, and border policy. Only adapters resolve 32-bit arena offsets and selectors.
4. **Profile-driven variation.** P2 strip, P5 surface, and P7 full-screen are three profiles over one subsystem. Hidden scene branches inside the water kernels are forbidden.
5. **Determinism across worker counts and SIMD backends.** Identical input records and tick sequence produce byte-identical output with 1, 2, 4, or 8 workers and on scalar/SSE2/AVX2 paths. No FMA contraction, no cross-thread reductions with data-dependent order.
6. **Bounded memory, zero per-frame allocation.** All water scratch is planned before the frame and charged to the existing frame-storage budget; failure degrades tier or falls back to exact, never partially composes a frame.
7. **Palette-resolve before filtering.** Palette indices are never interpolated as colors. Enhanced shading works in the renderer's linear working space from the same 768-byte DAC snapshot; conversion back uses the existing palette quantizer/dither path.
8. **Measure before optimizing.** SIMD, FFT, threading, and caustics are gated by per-pass timings and paired captures, not by their theoretical sophistication.

## 4. Target architecture

### 4.1 Layer and dependency diagram

```mermaid
flowchart TD
    S[Scene script P2/P5/P7<br/>ModPos gates, retrace delta, palette events] --> P[Water scene profile<br/>dimensions, drop map, tick policy, quality tier]
    P --> C[WaterSurfaceCommand<br/>typed resource views + phase + shading policy]
    C --> V[Resource validation<br/>extents, strides, formats, identity, epochs]
    V --> SIM[Simulation providers<br/>exact int16 oracle / float ripple / Gerstner / optional FFT]
    V --> G[Geometry and LOD provider<br/>surface patch, UVs, projected footprint]
    SIM --> N[Normal and flow field<br/>analytic derivatives + finite differences]
    N --> SH[Tile shading kernel<br/>reflection, refraction, Fresnel, absorption, foam, caustics]
    G --> SH
    SH --> COMP[Frame working color<br/>depth-tested, blended, sprite order preserved]
    COMP --> RES[Existing resolve / dither / present]
    P -. exact profile .-> EX[Legacy NASM water passes<br/>byte-identical, unchanged]
    EX --> RES
    VAL[Validation tools and scalar oracles] -. reads pure kernels only .-> SIM
```

Allowed dependency direction:

```text
demo scene profile -> water types / simulation math -> platform water renderer -> frame output
                                    ^                              ^
                                    |                              |
                          validation oracles             existing tile/sample/AA helpers
```

Water kernels must not call `GetModPos`, EOS dispatch, windowing, audio, or archive services. The scene supplies tick and phase records at frame begin.

### 4.2 Proposed module ownership

No existing source file is moved; new modules are added beside their owner's current tree.

| Proposed file (new) | Owner | Responsibility |
|---|---|---|
| `port/engine/core/water/water_types.h` | Engine | Versioned field/source/target/command/profile records, enums, fixed-width fields; paired `.inc` for NASM constants |
| `port/engine/core/water/water_field.h/.cpp` | Engine | Float height-field state, pipelined ping-pong, impulse injection, fixed-step accumulator, halo policy, stats (P2.1 implemented) |
| `port/engine/core/water/water_gerstner.h/.cpp` | Engine | Wave component tables, constraints, height/gradient/Jacobian evaluation (P2.2 implemented) |
| `port/engine/core/water/water_spectrum.h/.cpp` | Engine | Optional FFT provider: plan, twiddles, spectrum evolution, inverse transform, spectral derivatives |
| `port/engine/core/water/water_geometry.h/.cpp` | Engine | Parametric surface patch, screen-space error LOD, crack-free refinement, UV generation |
| `port/engine/core/water/water_sampler.h/.cpp` | Engine | INDEX8 palette-resolve-before-filter sampler with address modes (P2.3 implemented) |
| `port/engine/core/water/water_shading.h/.cpp` | Engine | Pure per-pixel shading functions (Fresnel, Beer-Lambert, foam, caustics sampling); Fresnel/refraction/absorption/foam implemented in P2.5 |
| `port/engine/core/water/water_simd.h` + `water_*_sse2.cpp` / `water_*_avx2.cpp` | Engine | Row kernels selected once per pass; scalar oracle stays authoritative |
| `port/platform/water_renderer.h/.cpp` | Platform | Frame-owned buffers, tile integration, reflection/refraction targets, sampling adapters, composition into working color, budget/fallback (P2.4 initial P5 patch path) |
| `port/demo/voodka/reference/water_scene_profiles.h/.cpp` | Demo | P2/P5/P7 authored profiles, drop table mapping, phase behavior, tier defaults (P1.2 implemented) |
| `port/tools/validate/water_*` | Toolset | Scalar oracles, boundary tests, determinism hashes, paired benchmark |

The current `water_ripple_step.inc` remains in `port/engine/core/render/` as the exact scalar oracle. P1.4 added a profile-keyed test wrapper around it; the macro itself was not edited and must never be "improved" to change enhanced behavior.

### 4.3 Versioned ABI contract

New records are sidecars; existing `render_state.h/.inc` and `demo_render_contract.h/.inc` offsets are not changed. Follow the established pattern of `version` + `struct_size` + `static_assert` ([`enhanced_renderer.h`](../port/platform/enhanced_renderer.h#L810-L870)). P1.1 defined these records in [`water_types.h`](../port/engine/core/water/water_types.h) and [`water_types.inc`](../port/engine/core/water/water_types.inc).

```text
VoodkaWaterFieldViewV1:
    uint16 version, struct_size, format, border_mode
    uint16 width, height; uint32 row_stride_bytes, allocation_bytes, halo_cells
    void*  samples[2]        ; read page / write page, explicit ownership
    uint32 identity          ; palette/content identity for cache invalidation

VoodkaWaterSourceViewV1:
    uint16 version, struct_size, pixel_format, address_mode
    uint16 width, height; uint32 row_stride_bytes, allocation_bytes
    void*  pixels; uint64 palette_identity; uint32 palette_epoch

VoodkaWaterSurfaceCommandV1:
    uint16 version, struct_size, scene_id, profile_id, phase
    uint16 domain_kind       ; SCREEN_RECT | WORLD_PATCH | INDEXED_TEXTURE
    uint16 tick_policy, shading_tier, depth_policy, reflection_mode
    uint16 field_count, wave_component_count, flags
    rect/clip, world transform id, UV basis
    views: field, source, target, depth, reflection, refraction, palette

VoodkaWaterEffectProfileV1:
    immutable authored parameters: extents, strides, damping, drop map id,
    displacement scale, gradient scale, absorption coefficients,
    foam thresholds, caustic enable, tick divisor, tier defaults
```

Validation at setup: reject any view whose maximum legal address exceeds `allocation_bytes`, any mismatched stride/dimension, any unsupported enum, any palette identity with stale epoch. In validation builds these checks are assertions; in release they return `false` and select exact fallback.

## 5. Algorithm selection and mathematical foundations

### 5.1 Decision matrix

| Requested capability | Decision | Justification |
|---|---|---|
| Preserve classic water | Mandatory, unchanged | Authored palette arithmetic and timing are the production image; [`KNOWN_DIFFERENCES.md`](KNOWN_DIFFERENCES.md) records the deliberate port differences |
| Signed int16 ripple recurrence | Keep as exact oracle | Required for byte parity; already cross-checked by `renderer.water_ripple_step` |
| Float dynamic ripple solver | **Adopt** for enhanced | Small, stable, cheap O(W*H); supports arbitrary impulse amplitudes and clean normals |
| Gerstner superposition | **Adopt** for enhanced | Analytic crests, horizontal displacement, and analytic derivatives at 4-8 components; no solver |
| FFT ocean spectrum | **Optional Tier 3** | O(N^2 log N) work and large temporary transforms; only justified for P5 open water if paired captures and the cost gate pass |
| Dynamic drops / disturbances | **Adopt** as normalized impulse kernel | One shared emitter with authored maps; exact byte poke retained separately |
| Adaptive mesh / LOD | **Adopt for P5 only**, Tier 2+ | P2/P7 are screen-space; a mesh would change their composition. P5's world polygon can use footprint-driven refinement |
| Perspective-correct mapping | **Adopt** | Reuse existing clip/project and perspective recovery; no new math |
| Fresnel / TIR | **Adopt** | Schlick approximation plus a transmission cutoff is cheap and visually decisive |
| Reflection / refraction | Reflection Tier 2+, refraction Tier 1 | Refraction reuses the existing color+depth buffers; planar reflection costs a second geometry pass |
| Absorption / scattering | **Adopt** | Beer-Lambert is a few exponential lookups per pixel via LUT |
| Foam / shoreline | Crest foam Tier 1; shoreline only where authored | P7 has no shoreline; inventing one would change art direction |
| Procedural caustics | Tier 2, low-resolution, amortized | Per-pixel ray focusing is too expensive; a small coherent field is enough |
| Underwater transition | Capability only, no current scene uses it | Implement the interface, gate it behind a profile flag |
| SIMD / threads / tiles | **Adopt within existing infrastructure** | Reuse TileExecutor, tile bins, SIMD dispatch; never for the tiny exact kernels |

### 5.2 Surface model

Use one additive surface model with independently selectable terms:

```text
H(x,z,t) = H_gerstner(x,z,t) + H_fft(x,z,t) + H_ripple(x,z,t)
P(x,z,t) = (x + DX_gerstner, H, z + DZ_gerstner)
n        = normalize(-dH/dx, 1, -dH/dz)
```

`H` is the height sampled for shading; `P` is the displaced vertex position used for geometry. Keeping the shading lookup at undisturbed `(x,z)` avoids the non-invertibility problem of horizontal Gerstner displacement while retaining its silhouette. The steepness constraint is enforced per component:

```text
sum_i Q_i * k_i * A_i <= 1        (no crests folding back)
J = det(I + dDX/dx  dDX/dz; dDZ/dx dDZ/dz) > J_min
```

`J` is also the crest-foam signal (Section 5.7). When the constraint is violated the profile reduces `Q_i`, never the component count, so wave direction and phase remain stable.

### 5.3 Gerstner component set

Each component holds direction `(dx,dz)`, wavenumber `k = 2*pi/lambda`, angular frequency `omega = sqrt(g*k)` (deep-water dispersion), amplitude `A`, steepness `Q`, and phase. Precompute `cos(omega*t)`, `sin(omega*t)`, `k*A*Q`, and the gradient scale once per tick in a compact SoA table; the per-vertex/per-pixel kernel then evaluates only multiplies and adds.

```text
phase_i = k_i * (dx_i*x + dz_i*z) - omega_i*t + phi_i
DX += (Q_i*A_i*dx_i) * cos(phase_i)
DZ += (Q_i*A_i*dz_i) * cos(phase_i)
H  += A_i * sin(phase_i)
dH/dx += A_i*k_i*dx_i * cos(phase_i)
dH/dz += A_i*k_i*dz_i * cos(phase_i)
```

Use 4 components for Tier 1, 8 for Tier 2/3. Directions are authored per scene profile with irrational ratios to prevent visible periodicity; seeds are fixed integers so captures are reproducible.

### 5.4 FFT provider (optional Tier 3)

Only for the P5 world patch. Specification:

- Spectrum size 64x64 (Tier 3 default) or 128x128; power of two only.
- Initial spectrum from a fixed-seed Phillips-like distribution; evolve `h~(k,t) = h~(k,0) * exp(i*omega(k)*t)` with drift terms if needed.
- Separable radix-2 FFT with precomputed twiddles and bit-reversal tables; pack two real rows into one complex FFT to halve transform work; AVX2 complex butterfly kernels with a scalar oracle.
- Compute `h` and slopes `dH/dx = i*kx*h~`, `dH/dz = i*kz*h~` in the same inverse pass (spectral derivatives are free).
- Enforce Hermite symmetry; validate Parseval energy and round-trip error in tests.
- Update cadence: every 2 retrace ticks at 64x64, with linear blending of the two most recent fields; phase boundaries force a deterministic reset from the seed.

Cost estimate (to be measured, not a claim): a 128x128 2D FFT is roughly 1.1e5 butterflies per transform; one forward-plus-inverse update per frame is roughly 0.5-1.5 ms single-threaded AVX2 on a modern x64 CPU. That is a significant fraction of a 14 ms frame and is why this tier is opt-in. Admission gate: median p95 pass cost within the Tier 3 budget **and** reviewed paired captures show broadband detail that Gerstner alone cannot provide.

### 5.5 Dynamic ripple solver (enhanced)

Use a damped 2D wave equation on a regular grid, two history planes and one output plane:

```text
lap = h[x-1,z] + h[x+1,z] + h[x,z-1] + h[x,z+1] - 4*h[x,z]
v   = (v_prev + C2 * lap) * damping
h_next = h + v
```

with `C2 = (c*dt/dx)^2 <= 0.5` (2D CFL stability), `damping = exp(-lambda*dt)` via LUT, and absorbing border cells (one-cell halo with extrapolation). Steps are fixed-count per retrace tick; a bounded accumulator absorbs retrace delta jitter and caps catch-up steps to avoid spiral-of-death. Remove DC drift every N steps by subtracting the mean or applying a high-pass boundary condition; this prevents a slowly rising offset that would corrupt Fresnel and depth.

Drops are band-limited impulses: a small signed Gaussian-derivative kernel (radius 2-3 cells, zero net volume) instead of the exact single-byte poke. Exact profile retains the byte poke unchanged. One shared emitter consumes authored drop tables; the exact and enhanced maps are stored separately in the profile so neither alters the other.

### 5.6 Normals, gradients, and geometry LOD

Normals combine analytic Gerstner/FFT slopes with central differences of the ripple field. Normalize once per vertex for geometry and per pixel for shading; use a precomputed reciprocal-sqrt approximation with a scalar oracle check.

For P5's world patch, refine a quad based on projected height error:

```text
e = curvature_bound(cell) * pixels_per_world_unit(cell)
if e > 0.5 px and depth < max_depth: split into 4 children
```

- `pixels_per_world_unit` comes from the existing projected camera transform; `curvature_bound` from the second derivative of `H` at cell corners.
- Enforce 2:1 balancing and add skirts at coarse/fine edges to hide cracks.
- Stable tie-break by cell hash; rebuild only when the camera or wave phase moves beyond a threshold; cache command buffers across ticks.
- Cap refinement depth to 3 and total water triangles to a profile limit; exceeding the cap reduces LOD globally rather than producing an unstable mix.

P2 and P7 do not use mesh LOD; they use sample-rate LOD: simulate at the authored resolution, upsample with palette-resolved bilinear/bicubic sampling, and keep the authored output footprint.

### 5.7 Shading model

Per pixel, in linear working color:

```text
N   = normalized surface normal
V   = normalized view direction
cosT = max(dot(N,V), 0)
F   = F0 + (1-F0) * (1-cosT)^5              ; Schlick, F0 ~ 0.02 for water
sinT2 = (1-F0^2) * (1-cosT^2)
T   = 0 when sinT2 > 1                      ; total internal reflection
T   = 1 - F otherwise

Lr  = sampleReflection(reflect(-V,N), reflectionBuffer)
Lt  = sampleRefraction(refract(-V,N,eta), sceneColorBuffer)   ; distorted UV
d   = clamp(depthBuffer - surfaceDepth, dmin, dmax)
Lt *= exp(-absorption * d) + scatter * (1 - exp(-scatterCoeff * d))
L   = F * Lr + T * Lt + specular(N,V,L) + foam + caustic
```

- Refraction uses the already-rendered opaque scene color and enhanced depth; no second scene pass. If the depth surface is unavailable (exact scenes, missing depth-tested geometry), use the profile's `defaultDepth`; do not guess from host state.
- Reflection is a half-resolution planar render from a mirrored camera for P5's water plane, performed before water shading. The scene's exact mirror bake is untouched. If the reflection target cannot be allocated, fall back to an analytic sky/environment color from the profile.
- Specular uses the scene's authored light direction, Blinn-Phong or GGX chosen by tier; one light only, matching the demo's single-source aesthetic.
- Foam: `foam = smoothstep(Jmin,Jmax,J) * crestNoise + slopeTerm * k + shallowMask`. `shallowMask` is enabled only when a shoreline is authored; P7 has none.
- Caustics: a 128x128 grayscale field updated every 4 ticks from the refracted-ray divergence of the same height field, sampled bilinearly into the refracted term. It is additive, bounded, and disabling it changes no geometry or timing.
- Underwater: when the camera is below the plane, skip reflection, use absorption-only transmission with view-dependent path length, and apply `smoothstep` over a small height band with hysteresis. No current scene supplies this flag; it is a capability, not a visual change.

All constants (absorption, scatter, F0, foam thresholds, caustic gain, light direction) are profile data with authored defaults. No universal constant is imposed on P2/P5/P7.

### 5.8 Sampling, filtering, and color

- Reuse the enhanced renderer's palette-resolve-before-filter samplers ([`enhanced_renderer.cpp`](../port/platform/enhanced_renderer.cpp#L6721-L6751)): resolve INDEX8 taps through the 6-bit DAC snapshot to linear working color, filter colors, quantize once at resolve.
- Exact profile keeps nearest sampling and the integer `(index * intensity) >> 8` formula.
- Micro-detail is a deterministic procedural normal perturbation derived from fixed-seed noise in surface-space coordinates, scaled by a profile parameter; it modifies `N` only, never the authored palette indices or the height field used for geometry. It replaces a stored normal-map asset without adding an archive entry.
- Wrap/clamp/mirror modes are explicit in the source view. No water effect may rely on adjacent arena bytes.
- Reflection/refraction buffers are RGBA16 linear-premultiplied, matching the sprite compositor's working format; resolve to indexed or RGBA8 at the existing end-of-frame boundary.
- Palette epochs: the water command captures a palette snapshot at frame begin. Scene-authored palette flash commits stay in the scene script; if a commit occurs mid-frame, split the water pass at the commit boundary rather than sampling mixed epochs.

## 6. Data structures, pipeline, and scheduling

### 6.1 Frame flow

```mermaid
sequenceDiagram
    participant S as Scene (P2/P5/P7)
    participant E as Enhanced renderer
    participant W as Water renderer
    participant T as Tile workers
    S->>E: begin scene frame (ModPos, VBL delta, palette, views)
    S->>W: submit WaterSurfaceCommand (profile + resources)
    W->>W: validate views, plan scratch, resolve tick
    W->>W: advance simulation (Gerstner + ripple + optional FFT)
    opt P5 Tier 2+
        W->>E: render mirrored camera into half-res reflection target
    end
    S->>E: submit opaque geometry (existing path)
    E->>T: prepare, bin, rasterize geometry
    W->>T: water surface tiles (depth test on, depth write off)
    T->>W: per-tile shaded linear color
    W->>E: composite into working color in submission-stable order
    E->>E: sprites, post-filter, resolve, palette/present
```

Ordering rules:

- P5: mirror/reflection must complete **before** the world draw consumes the water surface; the exact one-frame texture latency remains only in the exact profile.
- P7: phase image mixing remains a scene-driven event before water shading; palette flashes remain at their ModPos boundaries.
- P2: strip placement, backdrop copy, and palette events remain scene-owned; enhanced shading replaces only the strip's color derivation.
- Sprites composite after water, before post-filter, preserving the current renderer contract.

### 6.2 Simulation pseudocode

```text
advance_water(cmd, tick_delta):
    steps = accumulator.add(tick_delta, cmd.tick_policy)
    steps = min(steps, MAX_CATCHUP_STEPS)
    for step in 1..steps:
        time_tick += 1
        update_gerstner_table(time_tick)        ; one-thread, once per frame
        emit_drops(profile.drop_map, time_tick)  ; deterministic cursor
        for row in parallel_rows(field):
            ripple_step_row(row, halo, damping)  ; row-owned, no atomics
        if profile.fft_enabled and time_tick % fft_divisor == 0:
            spectrum_step()                      ; single owner, stable order
        if time_tick % drift_period == 0:
            remove_dc(field)                     ; deterministic tree reduction
        swap(field.read, field.write)
```

### 6.3 Per-tile shading pseudocode

```text
shade_water_tile(tile, cmd, scene_color, depth, reflection, palette):
    for y, x in tile (SIMD 4/8 pixels, scalar tail):
        P = surface_point(x, y, cmd.transform)       ; perspective-correct
        H, dHdx, dHdz = sample_height_and_slopes(P, cmd)
        N = normalize(-dHdx, 1, -dHdz)
        F = schlick_fresnel(dot(N,V), F0)
        refractUV = project(P) + normal_perturbation(dHdx,dHdz)
        Lt = sample(scene_color, refractUV)
        d  = thickness(depth, P)
        Lt = absorb_and_scatter(Lt, d, profile)
        Lr = reflection ? sample(reflection, mirrored_uv(P,N)) : profile.sky
        L  = F*Lr + (1-F)*Lt + specular + foam(J,slope,depth) + caustic
        out[y,x] = premultiply_linear(L)
    annotate_tile_stats(tile, pixels, waves, fallback)
```

No per-pixel allocations, virtual calls, capability tests, or palette lookups through global state. Table lookups (absorption, caustic, noise) are precomputed and immutable for the frame.

### 6.4 Memory and threading

- Water scratch is charged through `FrameStoragePlan`; proposed sub-budgets: Tier 1 <= 4 MiB, Tier 2 <= 16 MiB, Tier 3 <= 48 MiB, all within the existing 96 MiB renderer cap ([`enhanced_renderer.cpp`](../port/platform/enhanced_renderer.cpp#L104)). These are design caps, not measured usage.
- SoA layout: one float array per field plane with 64-byte-aligned rows and a halo on all four sides; component coefficients in separate arrays; drop table as fixed records.
- Threading: rows for simulation, tiles for shading; partition boundaries are computed from worker count before dispatch, so results do not depend on scheduling. Per-worker stats use distinct array slots; no shared counters in the hot loop.
- Parallelism thresholds mirror the existing renderer: enable workers only when the field has enough rows or the water tile count is high enough; Tier 1 at 320x200 is expected to stay serial unless measurement shows otherwise.
- Overdraw is limited by submitting water only to tiles with nonzero surface coverage and by rejecting tiles fully occluded by the enhanced depth surface before shading; rejected tiles still preserve their exact fallback record.
- SIMD dispatch uses the existing scalar/SSE2/AVX2 registry pattern, selected once per pass. SIMD must reproduce the scalar order: no FMA contraction, explicit rounding, scalar tails, and bit-identical output for the exact profile; enhanced profiles are hashed across backends.

## 7. Performance considerations and trade-offs

Analytic estimates (to be replaced by measurement):

| Workload | Tier 1 | Tier 2 | Tier 3 |
|---|---|---|---|
| Ripple field | O(W*H), e.g. 160x100 = 1.6e4 cells | 256x256 = 6.5e4 cells | 256x256 plus FFT update |
| Gerstner | 4 components, table-driven | 8 components | 8 components + spectrum |
| Shading | 320x200 tiles | same logical target, higher sample rate | same, with reflection |
| Reflection | none | one half-res mirrored geometry pass | configurable |
| FFT | none | none | 64x64 or 128x128 per 2 ticks |
| Traffic | 2 field planes + scene color | + reflection + depth | + spectrum planes |

Trade-offs accepted by this design:

- **Refraction over a second scene pass:** less cost, less physical accuracy; sufficient at 320x200.
- **Planar reflection over ray-traced reflection:** correct for the P5 water plane, not for arbitrary waves; normals perturb the lookup to hide the plane assumption.
- **Amortized caustics over per-pixel focusing:** avoids unstable per-pixel noise; updated at a fixed cadence for temporal coherence.
- **Height-field sampling for Gerstner geometry:** keeps sampling invertible; sacrifices exact geometric self-shadowing.
- **No temporal accumulation by default:** host captures and music sync are authoritative; optional TAA-lite would need its own gate and is not part of this design.
- **No worker threads for exact profile:** dispatch cost would dominate; exact parity also depends on a single deterministic order.

## 8. Quality tiers and configuration

New options live in the existing enhanced option validation path ([`enhanced_renderer.cpp`](../port/platform/enhanced_renderer.cpp#L1295-L1425)) and are rejected or ignored by the shipped executable:

| Flag | Values | Meaning |
|---|---|---|
| `--water` | `exact`, `enhanced` | Profile selection; default `enhanced` in enhanced renderer, `exact` in shipped build |
| `--water-tier` | `core`, `high`, `ultra` | Tier 1/2/3; default per scene: P2/P7 `core`, P5 `core` upgrading to `high` only if the budget and visual gate pass |
| `--water-waves` | `0..8` | Gerstner component count; 0 disables analytic waves |
| `--water-fft` | `off`, `64`, `128` | Optional spectrum provider; default `off` |
| `--water-reflection` | `off`, `half` | Planar reflection target; default `off` in Tier 1, `half` in Tier 2+ |
| `--water-caustics` | `0`, `1` | Amortized caustic field; default `0` Tier 1, `1` Tier 2+ |
| `--water-tessellation` | `0..3` | P5 patch refinement depth; default `0` |
| `--water-threads` | `0..8` | Worker override; 0 follows renderer worker count |

Unsupported combinations (e.g. FFT on P7, reflection without geometry, caustics on the exact profile) are validated at setup and logged; they do not silently alter scene behavior.

## 9. Migration and integration strategy

1. **Safety track (no visual change):** bound P5's texture writes and field reads, add canaries, and capture exact baselines first. This isolates pre-existing defects from water enhancements.
2. **Contract track (no visual change):** introduce the versioned records and scene profiles; keep dispatching to the legacy NASM routines. Prove profiles reproduce current extents, drops, and page cadence.
3. **Enhanced Core track:** add the float field solver, Gerstner provider, and tile shading; route P2/P5/P7 enhanced submissions through them. Exact submissions still call NASM. Resolve the P7 presentation-mask interaction explicitly with a new enhanced-water presentation route rather than clearing the compatibility bit globally.
4. **Enhanced Quality track:** add reflection, LOD, caustics, then the FFT provider, each behind its own option and gate.
5. **Optimization track:** SIMD row kernels and worker partitioning only after per-pass benchmarks exist.
6. **Removal track (optional, late):** retire duplicated scene-owned water arithmetic only after exact captures prove equivalence; keep the scalar oracle even then.

Fallback contract: any validation failure, allocation failure, unsupported format, budget overflow, or exception degrades to the complete exact water pass and exact presentation. No partially shaded water pixels may be committed. This mirrors the renderer's existing `fallbackAll()` discipline and its final indexed-frame consistency gate.

## 10. Risks, dependencies, and mitigations

| Risk / dependency | Impact | Mitigation |
|---|---|---|
| P5 confirmed out-of-bounds write into `_bufor1` | Enhanced work built on an unstable base | Safety track first; canary tests; exact captures before and after |
| P7 indexed-effect compatibility mask forces compatibility presentation | Enhanced water may be routed away | Add explicit enhanced-water presentation route; scoped profile change with selftest |
| Palette-index art direction interpreted as color | Enhanced image looks wrong | Palette resolve before filtering; scene profile selects display-space legacy look by default |
| Mid-frame palette flashes | Mixed epochs in one water tile | Palette epoch captured at begin; split pass at commit boundary |
| FFT cost on 70 Hz timeline | Frame-time regression and audio drift | Opt-in, low resolution, amortized cadence, hard per-pass budget |
| Gerstner folding / drifting normals | Visual NaNs, black tiles | Steepness constraint, Jacobian check, normal clamp, drift removal |
| Thread-count-dependent results | Non-reproducible captures | Deterministic row/tile partitions, fixed reduction order, hash tests across worker counts |
| SIMD backend differences | Parity failures | No FMA contraction, scalar tails, per-backend hash gates |
| Reflection doubles geometry work | P5 frame-time regression | Half resolution, optional, budget-gated, exact fallback |
| Scene attribution of P5 mirror OR unknown | Enhanced reflection could "fix" authored art | Exact OR preserved; enhanced replacement is opt-in and capture-reviewed |
| New records drifting from NASM offsets | ABI crashes | Sidecar records only; `static_assert` size/offset checks; contract layout selftest |
| Hidden coupling to demo globals | Water module unusable outside scenes | Dependency direction in Section 4.1; lint/review check; no timeline service calls in kernels |

## 11. Validation and benchmarking strategy

### 11.1 Test inventory to add

Follow existing conventions: `add_executable(<name>_selftest tools/validate/<name>_selftest.cpp ...)`, `add_test(NAME <area>.<name> ...)`, explicit suite membership, acceptance labels via `voodka_label_acceptance`, and `RUN_SERIAL` + `LABELS performance` for benchmarks behind `VOODKA_REGISTER_PERFORMANCE_TESTS` ([`CMakeLists.txt`](../port/CMakeLists.txt#L1633-L1646), [`BUILDING.md`](BUILDING.md#L457-L534)).

| New test | Suite | Acceptance label | Gate |
|---|---|---|---|
| `water.field_step` | Unit | `math-kernel-equality` | Float solver vs independent model; CFL and energy bounds; 10k-step stability; no NaN |
| `water.gerstner` | Unit | `math-kernel-equality` | Analytic height/gradient/Jacobian vs finite differences; steepness invariant |
| `water.spectrum` | Unit | `math-kernel-equality` | Hermite symmetry, inverse round-trip, Parseval energy, fixed-seed reproducibility |
| `water.profile_bounds` | Unit | `math-kernel-equality` | Every P2/P5/P7 view's max address within allocation; halo and tail guards |
| `water.determinism` | Unit | `indexed-frame-equality` | Identical hashes across worker counts 1/2/4/8 and scalar/sse2/avx2 backends |
| `water.frame_parity` | Integration | `indexed-frame-equality`, `palette-timing-equality` | Exact profile frames and palettes byte-identical at existing baseline sample IDs |
| `water.enhanced_captures` | Integration | `enhanced-visual-quality` | Paired captures at P2/P5/P7 water moments; reviewed; no edge/guard artifacts |
| `water.performance` | Performance (opt-in) | `performance` | Paired QPC medians/p95, FNV-1a hashes, bytes touched, backend names; no automatic speedup threshold |

### 11.2 Acceptance criteria

- **Exact correctness:** all current in-range P2/P5/P7 indexed pixels and 768-byte palettes remain byte-identical at `p2_water_pre/start/final_gate`, `p5_live_water_start/mid`, and `p7_phase2..phase7` fixture keys ([`renderer_contract_baseline.py`](../port/tools/validate/renderer_contract_baseline.py#L31-L48)). No acceptance claim from a scene smoke alone.
- **Numerical:** `C2 <= 0.5`, damping in (0,1], `|n|-1 < 1e-3`, Fresnel in [0,1], Beer-Lambert factor in [0,1], `J > 0` for all authored profiles, no DC drift over 10k steps.
- **Temporal:** consecutive enhanced frames at fixed ModPos/VBL keys show no phase-boundary pop; reflection/caustic cadence changes are bounded and reviewed; exact ModPos phase gates unchanged.
- **Determinism:** byte-identical water scratch and output across worker counts and SIMD backends; zero per-frame heap allocations counted by the frame-storage instrumentation.
- **Performance:** report median and p95 per pass with CPU affinity and backend recorded; compare paired scalar/AVX2 and 1-vs-N worker runs; Tier gates are design targets to be confirmed on the validation host, not claims. Follow the repository rule that benchmark completion is not an automatic pass/fail speedup gate ([`BUILDING.md`](BUILDING.md#L531-L534)).
- **Memory:** no access outside declared views; canaries unchanged; peak water scratch within the tier sub-budget and total renderer cap.
- **Integration:** exact fallback produces a complete exact frame; P5 mirror/world/water ordering preserved; P7 phase and palette events preserved; full playback reaches ModPos `0x2803` with audio and frame monotonicity intact.

Commands follow existing conventions:

```powershell
.\port\build.ps1 -Config Release -Test -TestSuite Unit
.\port\build.ps1 -Config Release -Test -TestSuite Integration
ctest --test-dir port\build\Release -C Release --output-on-failure -L "^unit$"
ctest --test-dir port\build\Release -C Release --output-on-failure -L "^math-kernel-equality$"
# performance tests only when configured with -DVOODKA_REGISTER_PERFORMANCE_TESTS=ON
ctest --test-dir port\build\Release -C Release --output-on-failure -L "^performance$"
```

## 12. Prioritized implementation checklist

Dependencies are explicit. A row may start only after its dependencies are accepted. "Accept" means the named gate passes. Rows marked `[x]` have an implementation record in Section 13; all other rows remain planned.

### P0 — Evidence and safety (no visual change)

| ID | Action | Depends on | Acceptance |
|---|---|---|---|
| [x] P0.1 | Freeze exact P2/P5/P7 baselines including water sample IDs, full palettes, ModPos/VBL sidecars, and source binary hash | none | Repeated captures hash-match; fixture integrity test passes |
| [x] P0.2 | Add canary guards around P5 `waterWorld` and both ripple pages; demonstrate current OOB addresses | P0.1 | Test reports the 256 B spill and 254 B halo reads; no uncontrolled memory access remains |
| [x] P0.3 | Bound P5 output to the declared 256x256 texture and field reads to declared halos; keep in-bounds bytes identical | P0.1, P0.2 | Canaries unchanged; all in-range bytes match baseline; P5 exit cue reached |
| [x] P0.4 | Document explicit legacy edge policy for P2/P5 wrapped picture offsets; instrument frequency | P0.1 | No asset-exceeding read in enhanced profile; exact policy named and captured |
| [x] P0.5 | Capture multi-frame P5 mirror/water texture sequence to classify the OR accumulation | P0.1 | Sequence is reproducible and its exact operation is named in the profile |
| [x] P0.6 | Record baseline CPU time for existing P2/P5/P7 water passes without changing order | P0.1 | Repeatable median/p95 for copy, draw, mix, mirror, and recurrence; CPU/back-end recorded |

### P1 — Contract and profiles (no visual change)

| ID | Action | Depends on | Acceptance |
|---|---|---|---|
| [x] P1.1 | Add versioned water type records and NASM constant sidecars; size/offset assertions | P0.3 | `water.profile_bounds` passes; no existing ABI offsets change |
| [x] P1.2 | Define P2/P5/P7 profiles with extents, strides, drops, damping, tick policy, tier defaults | P0.4, P0.5, P1.1 | Profiles validate and reproduce current extents/drop sequences; exact dispatch unchanged |
| [x] P1.3 | Move page counters and drop cursors into profile-owned state; retain exact initialization parity | P1.2 | Isolated and full-sequence exact baselines still match |
| [x] P1.4 | Keep `water_ripple_step.inc` as the scalar oracle; add parity wrappers for P2/P5/P7 | P1.2 | `renderer.water_ripple_step` and new profile-bounds tests pass |
| [x] P1.5 | Add exact-frame and palette gates at all water sample IDs to CI-visible unit/integration suites | P0.1 | `water.frame_parity` passes with exact equality |

### P2 — Enhanced Core (first visible change)

| ID | Action | Depends on | Acceptance |
|---|---|---|---|
| [x] P2.1 | Implement float field state, ping-pong, halo, drop kernel, and fixed-step accumulator | P1.4 | `water.field_step` passes 10k-step stability and analytic impulse checks |
| [x] P2.2 | Implement Gerstner table, gradients, steepness/Jacobian guard | P1.4 | `water.gerstner` passes derivative and invariant checks |
| [x] P2.3 | Add palette-resolve-before-filter water sampler with explicit address modes | P1.1, P2.1 | No interpolated indices; corner/tail tests pass |
| [x] P2.4 | Add `WaterSurfaceCommand` submission and validation in the enhanced renderer; P5 world patch first | P1.2, P2.1, P2.3 | P5 enhanced frame contains a water command with nonzero pixels; exact opt-out unchanged |
| [x] P2.5 | Implement tile shading: Fresnel, refraction from scene color/depth, absorption LUT, crest foam | P2.2, P2.4 | Reviewed paired captures; `water.enhanced_captures` passes; no shader branch changes timing |
| [x] P2.6 | Route P2/P7 screen-space profiles through the same shading kernel at full-screen, full logical resolution | P2.5 | Enhanced P2/P7 commands cover the full 320x200 frame per pixel; exact path keeps authored strip/2x2 layout; paired captures deterministic |
| [x] P2.7 | Add enhanced-water presentation route so P7's compatibility mask is not globally cleared | P2.6 | Profile selftest and presentation routing test pass; exact P7 unchanged |
| [x] P2.8 | Implement full exact fallback on any water validation/budget failure | P2.4 | Fault injection test produces a complete exact frame and palette |

### P3 — Enhanced Quality tiers

| ID | Action | Depends on | Acceptance |
|---|---|---|---|
| [x] P3.1 | Add half-res planar reflection target and mirrored-camera pass for P5 | P2.5, budget plan | Reflection completes before water shading; mirrored 160x100 target respects its 16 KiB budget; paired capture deterministic |
| [x] P3.2 | Add footprint-driven mesh LOD with 2:1 balance, skirts, and deterministic tie-break | P2.4 | LOD hashes stable across worker counts; balanced edges with skirts; triangle cap enforced |
| [x] P3.3 | Add amortized caustic field and profile gain | P2.1, P2.5 | Coherent consecutive frames; clamped sampling; shading gain applied without timing changes |
| [x] P3.4 | Add underwater capability behind profile flag (no current scene enables it) | P2.5 | Synthetic camera-below-plane state and hysteresis pass; underwater shading branch tested |
| [x] P3.5 | Implement optional FFT spectrum provider and spectral derivatives | P2.2, P3.1 | `water.spectrum` passes round-trip/Parseval/finite-output and records a 64x64 cost gate; default enable deferred to P4.5 |

### P4 — Performance and hardening

| ID | Action | Depends on | Acceptance |
|---|---|---|---|
| [x] P4.1 | Add QPC benchmarks for enhanced water kernels with hashes and backend names | P2.5, P0.6 | `water.enhanced.performance` reports repeatable median/p95 and hashes; no threshold claim; report retained |
| [x] P4.2 | Add scalar/SSE2/AVX2 row kernels for ripple and shading tails | P4.1, P2.5 | `water.simd` proves bit-identical ripple and shade rows across scalar/SSE2/AVX2 |
| [x] P4.3 | Add deterministic row/tile worker partitioning | P4.2 | `water.determinism` passes for 1/2/4/8 workers |
| [x] P4.4 | Tune cache layout (SoA, aligned rows, halos) and measure bandwidth | P4.1, P4.3 | 64-byte row alignment, explicit footprint accounting, worker-stable hashes, and timing report |
| [x] P4.5 | Enable FFT/reflection/caustics defaults only if their measured gates pass | P3.5, P4.1, P4.4 | Per-tier budgets documented; no default regression without reviewed benefit |

## 13. Implementation record: P0.2 (2026-11-27)

### Selected item and prerequisite

P0.2 was selected because it is the highest-priority unimplemented row whose
dependency is satisfied. The P0.1 gate was verified before implementation:
`renderer_contract_baseline.integrity` passed 1/1 on the checked-in fixture.
No production NASM source was changed for P0.2.

### Implementation decisions

- Added [`water_p5_bounds_selftest.cpp`](../port/tools/validate/water_p5_bounds_selftest.cpp)
  and registered `water.p5_bounds` as a Unit test with the
  `math-kernel-equality` and `area-validation` labels and a 10 s timeout.
- `GuardedBuffer` places 64-byte canary bands around a 65536-byte texture and
  each 32768-byte ripple page. Every read and write goes through a checked
  accessor: an out-of-range offset is counted, never dereferenced. Canaries are
  verified after every pass.
- Two independent address oracles must agree: closed-form bounds derived from
  the loop extents and a complete enumeration of all 128x128 cell accesses.
  This prevents a transcription error from silently validating the wrong bound.
- The guarded traversal applies an explicit bounded policy (zero-fill for
  missing field neighbors, clipped texture writes) so the guarded model never
  even requests an illegal address. The legacy address model only computes
  addresses; it does not touch guarded memory.
- The 126x126 recurrence interior starting at word 129 is checked separately,
  so the draw-time defects are distinguished from a valid simulation walk.
- Output is hashed with FNV-1a across 32 repeated guarded passes to establish
  determinism independent of timing.

### Validation evidence

- Clean Release build with `port/build.ps1 -Config Release` succeeded on
  Visual Studio 18 2026; the new selftest compiled without warnings.
- `ctest --test-dir port/build/Release -C Release -V -R "^water.p5_bounds$"`
  passed and reported: texture 65536 B, legacy max write end 65792 B
  (256 B spill into page 1 bytes 0..255, 256 OOB writes); field 32768 B,
  legacy max read end 33024 B (256 B overrun, 129 OOB word reads); ripple
  interior in range; guarded pass 0 violations, canaries intact, hash
  `920fec9f`, median 0.399 ms.
- Full Unit suite: `ctest --test-dir port/build/Release -C Release -L "^unit$"`
  passed 80/80 with one expected skip (`cpu_renderer.crosscheck` without AVX2).
- Prerequisite `renderer_contract_baseline.integrity` passed before and after
  the change.

### Performance measurement

The guarded pass median of 0.399 ms includes three buffer allocations and the
test harness itself. It is a diagnostic figure for a correctness probe only;
no performance gate or speedup claim is attached to P0.2.

### Remaining limitations

- The production NASM routines still perform the reported OOB accesses; P0.2
  isolates and proves them, and P0.3 must bound the production code.
- The 254 B figure in the checklist is the maximum read *start* offset beyond
  the page; the measured maximum read *end* overrun is 256 B. The test reports
  both extents to avoid ambiguity.
- The address model uses constants mirrored from the source and cross-checked
  by closed-form expressions; it does not execute the production NASM kernel.
  P0.3 should extend canary coverage to the real kernel once bounds are fixed.

## 14. Implementation record: P0.3 (2026-11-27)

### Selected item

P0.3 is the next highest-priority row; its dependencies P0.1 (verified baseline)
and P0.2 (canary proof) are satisfied. This item changes the exact P5 water
kernel's memory safety without changing any defined output byte.

### Implementation decisions

- Both ripple pages are allocated with a declared 256-byte halo
  (`128*2*128+256`). The halo is initialized once at scene setup from the bytes
  the original effect read past each page: `bufor1` halo from `bufor2` row 0
  (never written by the recurrence), and `bufor2` halo from the immutable
  `do_water` asset's first row. No draw-time work was added for this copy.
- `drawWaterTorusUstepVillage` skips only the second output row of source row
  127, which maps entirely to texture row 256. Every store that previously
  landed inside the declared 256x256 texture is still performed.
- The recurrence and the drop table are untouched. Table offsets peak at
  22208, and the interior recurrence ends at byte 32766, so neither reaches
  the halo.
- Production ABI is unchanged: no new pushes, the `0x28` stack reservation is
  intact, and the row flag reuses already-saved `r12`/`r14`.
- The selftest now models the original contiguous arena, runs the legacy
  addressing for both page parities, and compares every declared texture byte
  against the guarded implementation with explicit halos and clipped writes.

### Validation evidence

- Release build via the configured CMake tree succeeded on Visual Studio 18
  2026; `VOODKA.exe` and the selftest linked without errors.
- `water.p5_bounds` passed: both parities byte-identical in range, 0 write or
  read violations, canaries intact, hash `aed30c0b`, median 0.285 ms.
- P5 scene checks passed 4/4: `render.assembly_p5_scene`,
  `render.enhanced_p5_scene`, `render.enhanced_p5_exit`, and
  `render.reference_assembly_p5_scene`. The exit check covers the scene cue.
- `renderer_contract_baseline.integrity` and `renderer.water_ripple_step`
  passed after the change.
- `filter_capture.ps1 -Repetitions 2` passed: P5 exact replay produced 222
  frames at ModPos `0x1600..0x1620`, matched the frozen `p5_live_water_start`
  and water-motion checkpoints, and reported 0 palette differences. The
  temporary capture directory was removed after review.
- Full Unit suite: 80/80 passed with one expected AVX2 skip.

### Performance measurement

The guarded-draw median of 0.285 ms includes per-run buffer allocation and halo
setup; it is a diagnostic for the probe, not a water-kernel benchmark. The
integrated P5 exact capture reported present intervals of 6943/7054 us and
6942/7041 us (p50/p95) on the validation host; those describe the complete
scene, not an isolated water pass.

### Remaining limitations

- The authored mirror OR accumulation and one-frame texture latency remain
  exact behaviors and are unchanged by this item.
- Halo correctness depends on `bufor2` row 0 staying unwritten and `do_water`
  staying immutable. A future writer to those bytes must refresh the halos.
- Enhanced water shading (P2.1 onward) is not started. P0.3 makes the exact
  base memory-safe; it does not introduce enhanced water appearance.

## 15. Implementation record: P0.4 (2026-11-27)

### Selected item

P0.4 is the next highest-priority unimplemented row and depends only on the
verified P0.1 baseline. It names the existing wrapped-picture address rules and
measures their frequency without altering exact pixels.

### Named policies

- P2 exact: `LEGACY_WRAP16_ROW60_CLAMP`. The displaced row is clamped to
  `[0,199]`, the picture pointer starts at row 60 of `absence.dat`, the column
  uses the shifted horizontal gradient plus a per-column counter, and the
  combined `row*320 + column` offset is wrapped modulo 65536 before the byte
  read. The final address can exceed the 64000-byte asset while staying inside
  the arena.
- P5 exact: `LEGACY_WRAP16_TOROIDAL`. The shifted vertical and horizontal
  gradients plus per-row/per-column counters form an index that is wrapped
  modulo 65536 before reading the 16384-byte `do_water` asset.
- Enhanced: `WRAP_MODULO_ASSET` for both profiles. The final address (P2) or
  index (P5) is reduced modulo the declared asset byte count. This is the
  bounded rule to be implemented by the P2.x enhanced sampler; P0.4 validates
  the rule in a probe and does not change the current renderer.

### Frequency instrumentation

Added [`water_edge_policy_selftest.cpp`](../port/tools/validate/water_edge_policy_selftest.cpp)
and CTest `water.edge_policy` (Unit, `math-kernel-equality`, 10 s timeout). The
probe runs 32 deterministic frames of each int16 recurrence with injected
impulses, then evaluates every draw cell's source address:

| Profile | Samples | Legacy asset-exceeding | Rate | Enhanced asset-exceeding |
|---|---:|---:|---:|---:|
| P2 | 819,200 | 86,657 | 10.578% | 0 |
| P5 | 524,288 | 92,105 | 17.568% | 0 |

These are corpus measurements, not a claim about every possible ModPos or a
substitute for scene captures.

### Validation evidence

- Release reconfigure and build through `port/build.ps1 -Config Release`
  succeeded; `water_edge_policy_selftest` compiled without warnings.
- `ctest --test-dir port/build/Release -C Release -V -R "^water.edge_policy$"`
  passed and printed both named policies and the table above.
- Full Unit suite: 81/81 passed with one expected AVX2 skip.
- `git diff --check` reported no whitespace errors.

### Performance measurement

The probe ran in 0.19 s for 1.34 million sampled cells including both
simulations. It is a correctness/frequency instrument, not a renderer
benchmark; no frame-time claim is made.

### Remaining limitations

- `WRAP_MODULO_ASSET` is validated as a policy, not yet wired into enhanced
  sampling (P3.3). The exact effect is unchanged.
- The corpus uses deterministic synthetic impulses rather than captured field
  pages, because the shipped frames store indexed pixels, not the int16 field
  state. The reported rates characterize the probe, not a full playthrough.
- P7 has picture mixing but no wrapped picture sample of this kind; it is out
  of scope for this item.

## 16. Implementation record: P0.5 (2026-11-27)

### Selected item and named operation

P0.5 is the next highest-priority unimplemented row; its P0.1 dependency is
satisfied. The exact P5 mirror rule is now named in the profile as
`VK_WATER_P5_MIRROR_OR_TRANSIENT_V1` and classified as
`OR_THEN_FULL_OVERWRITE_BEFORE_PRESENT`.

- `MIRROR_BAKE` ORs `screen[row*320+32+col] & 31` into
  `waterWorld[(25+row)*256+col]` for rows 0..199 and columns 0..255.
- The world draw samples the merged texture at this point in the frame.
- `WATER_DRAW` then writes every byte of texture rows 1..255, including all
  51,200 bytes of the mirror region, before presentation.
- The OR is therefore visible for one world draw and does not accumulate into
  the next frame's texture.

### Implementation

Added [`water_p5_mirror_sequence_selftest.cpp`](../port/tools/validate/water_p5_mirror_sequence_selftest.cpp)
and CTest `water.p5_mirror_sequence` (Unit, `math-kernel-equality`, 10 s
timeout). The probe runs eight deterministic frames of the exact pass order
(mirror bake, water draw, ripple update), snapshots the texture before mirror,
after mirror, and after draw, and verifies:

- repeated runs produce identical per-frame hashes;
- the mirror OR changes bytes in every frame;
- the water draw rewrites all 51,200 mirror-region bytes in every frame;
- frame N+1's starting texture hash equals frame N's after-draw hash.

### Validation evidence

- Release reconfigure and build through `port/build.ps1 -Config Release`
  succeeded; the selftest compiled without warnings.
- `ctest --test-dir port/build/Release -C Release -V -R "^water.p5_mirror_sequence$"`
  passed. Frame 0 hashes were `18979dc5` (before), `3352adc5` (after mirror),
  `93cce4c5` (after draw). Across eight frames the OR changed 39,378 to 49,600
  bytes, and the draw rewrote 51,200/51,200 mirror-region bytes each frame.
- Full Unit suite: 82/82 passed with one expected AVX2 skip.
- `git diff --check` reported no whitespace errors.

### Performance measurement

The eight-frame probe ran in 0.28 s including two complete sequences and all
snapshot hashing. It is a correctness/sequence instrument, not a frame-time
benchmark; no performance claim is made.

### Remaining limitations

- The texture, screen, and field contents are synthesized deterministically;
  the shipped recorder stores indexed screen frames, not the intermediate
  water texture. The operation classification follows from the source order
  and is independent of those contents.
- The enhanced planar reflection remains an opt-in future tier (P3.1). This
  item names and preserves the exact rule; it does not replace it.
- The earlier benchmark work started for P0.6 was reverted before this item;
  P0.6 remains unimplemented and is not claimed here.

## 17. Implementation record: P0.6 (2026-11-27)

### Selected item

P0.6 is the last P0 row; its P0.1 dependency is satisfied. The baseline is a
pass-level model of the existing workloads, not an instrumented production
kernel. No production source or pass order was changed.

### Implementation

Added [`water_pass_bench.cpp`](../port/tools/validate/water_pass_bench.cpp)
and registered the opt-in CTest `water.performance` under
`VOODKA_REGISTER_PERFORMANCE_TESTS` (`performance` label, `RUN_SERIAL`, 600 s
timeout). The tool:

- uses QPC with 2 warmups and 20 samples per pass, in source order
  (P2 copy/draw/recurrence, P5 mirror/draw/recurrence, P7 mix/draw/recurrence);
- resets deterministic field, source, and target state before each sample;
- models the exact loop bounds, int16 wrap, arithmetic shifts, clamps, and the
  post-P0.3 P5 write bound;
- hashes each scene's output and aborts if any sample differs;
- records host, CPU brand, logical processors, build, QPC frequency, backend
  (`scalar-cpp-model`), disabled audio, warmup/sample counts, and uncertainty;
- prints median/p95 per pass, with `--trace` adding all per-sample times.

### Measured baseline

Host `DESKTOP-EEC50T4`, AMD Ryzen 5 3600 (12 logical processors), Release,
QPC 10 MHz, scalar C++ model, 2 warmups, 20 samples. Values are median/p95
microseconds:

| Scene | Pass | Items | Median us | p95 us | ns/item |
|---|---|---:|---:|---:|---:|
| P2 | copy | 64,000 | 1.150 | 1.300 | 0.018 |
| P2 | draw | 25,600 | 173.050 | 218.700 | 6.760 |
| P2 | recurrence | 25,440 | 105.800 | 121.100 | 4.159 |
| P5 | mirror | 51,200 | 35.000 | 37.100 | 0.684 |
| P5 | draw | 16,384 | 107.600 | 121.100 | 6.567 |
| P5 | recurrence | 15,876 | 64.750 | 84.400 | 4.078 |
| P7 | mix | 16,000 | 17.550 | 21.100 | 1.097 |
| P7 | draw | 15,840 | 131.450 | 175.300 | 8.299 |
| P7 | recurrence | 15,484 | 102.950 | 127.200 | 6.649 |

Scene hashes were `13cc07c5` (P2), `93cce4c5` (P5), and `716a85c5` (P7),
identical across repeated processes.

### Validation evidence

- Release reconfigure and build through `port/build.ps1 -Config Release`
  succeeded; the benchmark compiled without warnings.
- Direct execution produced stable hashes and complete median/p95 rows;
  `--trace` printed 20 per-sample times per pass.
- A temporary configure with `-DVOODKA_REGISTER_PERFORMANCE_TESTS=ON` listed
  `water.performance` as test #179 with the `performance` label; the temporary
  build tree was removed.
- Full Unit suite: 82/82 passed with one expected AVX2 skip.
- `git diff --check` reported no whitespace errors.

### Performance interpretation

A second run produced different medians (for example P2 draw 122.250 us),
so these numbers are host-condition snapshots, not stable constants. There is
no automatic speedup threshold; the repository convention is to retain the
report and compare equivalent workloads, build types, and hosts.

### Remaining limitations

- The benchmark is a faithful scalar C++ model of the loop bounds and
  arithmetic, not a call into the production NASM kernels. P4.3 should repeat
  these measurements against instrumented production passes before claiming
  SIMD or threading speedups.
- P7's phase mixer runs once per phase in the scene, not once per displayed
  frame; it is timed here as one pass to provide a comparable baseline.
- No SIMD or multithreaded variant is measured; `backend=scalar-cpp-model`
  records that explicitly.

## 18. Implementation record: P1.1 (2026-11-27)

### Selected item

P1.1 is the next unimplemented row and depends only on P0.3, which is complete.
It adds the versioned type contract without modifying any existing ABI header.

### Implementation decisions

- Added [`water_types.h`](../port/engine/core/water/water_types.h) with five
  fixed-layout records: field view, source view, target view, effect profile,
  and surface command. Every record carries `version` and `struct_size`;
  explicit reserved fields keep 4/8-byte alignment predictable.
- Added [`water_types.inc`](../port/engine/core/water/water_types.inc) with the
  matching NASM sizes, enum values, and byte offsets, following the
  `render_state.h/.inc` pattern.
- The border enum includes both P0.4 outcomes: `LEGACY_WRAP16` and
  `WRAP_MODULO_ASSET`. The field view carries a halo count so P0.3's declared
  P5 halo has a typed representation.
- Added NASM manifest [`water_types_abi.asm`](../port/tools/validate/water_types_abi.asm)
  and C++ test [`water_profile_bounds_selftest.cpp`](../port/tools/validate/water_profile_bounds_selftest.cpp)
  with C `static_assert`s plus runtime size/offset comparison. The test also
  constructs P2/P5/P7 field, source, and target views and verifies that every
  declared byte address stays inside its allocation.

### Validation evidence

- Release reconfigure and build through `port/build.ps1 -Config Release`
  succeeded; the new C and NASM translation units compiled without warnings.
- `ctest --test-dir port/build/Release -C Release -V -R "^water.profile_bounds$"`
  passed: 107 C/NASM size and offset values matched, and all P2/P5/P7 view
  extents were in range.
- Full Unit suite: 82/82 passed with one expected AVX2 skip.
- No existing ABI header was edited; `git diff --check` reported no whitespace
  errors.

### Performance measurement

The layout/bounds test ran in 0.02 s. It is a static contract check, not a
rendering benchmark; no frame-time claim is made.

### Remaining limitations

- The records are not yet consumed by scene adapters or the enhanced renderer;
  wiring them in is P1.2 onward. Validation today proves layout correctness and
  declared extents, not runtime enforcement in the shipped product.
- The NASM/C agreement is checked by a test-only manifest at build time; there
  is no production-side assertion in the exact image, which remains exact-only.
- Profile fields such as displacement scale and drop map id are typed but not
  yet interpreted by any kernel.

## 19. Implementation record: P1.2 (2026-11-27)

### Selected item

P1.2 is the next unimplemented row; its dependencies P0.4, P0.5, and P1.1 are
complete. It defines the authored scene profiles without changing exact
dispatch or any production NASM source.

### Implementation decisions

- Added [`water_scene_profiles.h/.cpp`](../port/demo/voodka/reference/water_scene_profiles.h)
  under Demo/reference ownership. Each scene exposes one immutable
  `VoodkaWaterEffectProfileV1` and one `VoodkaWaterDropProfileV1`.
- Profiles encode the current extents and strides from P0.2-P0.4: P2
  320x200/640, P5 128x128/256 with a 256-byte halo, P7 160x100/320 with a
  640-byte halo, with damping shifts 6, 6, and 4 respectively.
- Drop rules are data: table id, 129 entries of 4 bytes, 127-entry cursor mask,
  source-derived maximum offsets, and the three advance/write patterns used by
  the current NASM (half-retrace+six bytes, one+four pokes, retrace+one byte).
- All profiles default to `TICK_FRAME` and `SHADING_EXACT_INDEX`, so enhanced
  tier selection remains a later, explicit decision (P2.1 onward).
- Only reference-side files and validation registration were added. The exact
  scene kernels and dispatch path are unchanged.

### Validation evidence

- Release reconfigure and build through `port/build.ps1 -Config Release`
  succeeded; the profile translation unit compiled without warnings.
- `ctest --test-dir port/build/Release -C Release -V -R "^water.scene_profiles$"`
  passed. It checked version/size, scene IDs, domain, damping, tick policy,
  tier default, extents/strides/allocations, drop metadata, immutability of
  accessors, unknown-scene rejection, and the cursor sequences for retrace
  deltas 0..5.

| Scene | Domain | Damping | Field | Stride | Drop map | Cursor after deltas 0..5 | Hash |
|---|---:|---:|---|---:|---:|---|---|
| swiatynia-city | SCREEN_RECT | 6 | 320x200 | 640 | 1 | 1,2,3,4,6,8 | `0547ac72` |
| torus-ustep-village | WORLD_PATCH | 6 | 128x128 | 256 | 2 | 1,2,3,4,5,6 | `d154300b` |
| gratki-woda | SCREEN_RECT | 4 | 160x100 | 320 | 3 | 0,1,3,6,10,15 | `a4e44bb8` |

- Full Unit suite: 83/83 passed with one expected AVX2 skip.
- No production source was edited; `git diff --check` reported no whitespace
  errors.

### Performance measurement

The profile validation ran in 0.02 s. It is a static data check, not a
rendering benchmark; no frame-time claim is made.

### Remaining limitations

- Profiles are not yet consumed by scene adapters or kernels; wiring them in
  is P1.3 onward. Validation proves the data is correct, not that runtime
  enforcement exists.
- Drop table *values* remain owned by the NASM tables and are covered by
  `tablica3.crosscheck`; the profile stores the map identity, count, stride,
  maximum offset, and cursor rule, not a duplicate value array.
- P1.3 has now moved page counters and cursors into per-scene state records and
  validated isolated baseline parity; full-sequence replay remains limited by
  retrace-delta history (see Section 20).

## 20. Implementation record: P1.3 (2026-11-27)

### Selected item

P1.3 depends on P1.2, which is complete. It removes the last shared water
control state by giving P2, P5, and P7 one 24-byte owned state record each.

### Implementation decisions

- Added `VoodkaWaterSceneStateV1` to [`water_types.h`](../port/engine/core/water/water_types.h)
  and matching NASM constants to [`water_types.inc`](../port/engine/core/water/water_types.inc):
  `version`, `struct_size`, `scene_id`, `flags`, `page` at byte 8,
  `drop_cursor` at byte 12, and `retrace_delta` at byte 16.
- P2, P5, and P7 now each declare one zero-initialized state record and reset
  `page` and `drop_cursor` at scene entry. The former shared `nPage` was removed
  from [`water_state.asm`](../port/demo/voodka/scenes/shared_water/water_state.asm);
  all references were rewritten to the owned records.
- The recurrence, drop poke patterns, render order, and palette events are
  unchanged; only the storage owner and explicit initialization changed.
- The ABI manifest and `water.profile_bounds` were extended to cover the new
  size and offsets.

### Validation evidence

- Release reconfigure and build through `port/build.ps1 -Config Release`
  succeeded; all three scene assemblies and the ABI probe compiled cleanly.
- `water.profile_bounds` passed with 116 C/NASM size and offset values matched.
- `renderer_contract_baseline.integrity` and the P2/P5/P7 scene smokes passed.
- Full Unit suite: 83/83 passed with one expected AVX2 skip.
- An isolated P7 exact replay driven by a captured ModPos timeline reproduced
  the frozen `p7_entry` indexed hash `4f7988030a00d082fe445e00a2ac5dab502300ff1b80e8592dd569867b60ef74`
  exactly, confirming the scene-owned counter starts with the original parity.
- A full-playback exact capture through ModPos `0x2040` produced 1,753 P7
  frames and exited normally; no crash or state corruption was observed.

### Performance measurement

The layout check ran in 0.02 s. Captures were real-time runs; no speedup claim
is made for a storage-ownership change.

### Remaining limitations

- The full-playback P7 frames do not byte-match the isolated replay: the
  retrace-delta history differs between a full run and a fast ModPos replay, so
  the drop cursor advances differently. A strict full-sequence pixel gate needs
  a timeline that also replays retrace deltas; this item does not claim that
  gate.
- The state records are NASM-owned and mirrored by the C ABI for validation.
  P2.x adapters should consume them through typed views rather than reaching
  into scene globals.
- No exact pixel arithmetic was changed, so the existing frozen scene baselines
  remain the parity evidence for isolated runs.

## 21. Implementation record: P1.4 (2026-11-27)

### Selected item

P1.4 depends on P1.2, which is complete. It keeps the production
`water_ripple_step.inc` macro untouched and adds one profile-keyed parity
wrapper for the P2/P5/P7 specializations.

### Implementation decisions

- Added `VoodkaWaterRippleOracleArgsV1` (32 bytes) to
  [`water_types.h`](../port/engine/core/water/water_types.h) and matching NASM
  constants to [`water_types.inc`](../port/engine/core/water/water_types.inc).
  The record carries version, size, profile id, damping shift, source stride,
  neighbor-center pointer, and destination pointer.
- Added [`water_ripple_oracle_probe.asm`](../port/tools/validate/water_ripple_oracle_probe.asm),
  which validates the record and dispatches to the unmodified macro with the
  profile's exact immediate stride and damping (640/6, 256/6, 320/4). Invalid
  profile, stride, damping, version, or null pointers return 0 without touching
  memory.
- Added [`water_ripple_oracle_selftest.cpp`](../port/tools/validate/water_ripple_oracle_selftest.cpp)
  and CTest `water.ripple_oracle` (Unit, `math-kernel-equality`). It derives
  stride and damping from the P1.2 profiles, runs 32,768 edge combinations plus
  16,384 randomized cases per scene, and compares byte-exactly against an
  independent signed-16 reference model.
- Extended the NASM ABI manifest and `water.profile_bounds` to cover the new
  record; 125 C/NASM size and offset values now match.

### Review corrections

- The first wrapper passed the stride in a register, but the macro's
  `[center - stride]` addressing cannot be encoded with a register displacement
  in x64 NASM. It was rewritten to dispatch with immediate constants per
  profile.
- The profile id was initially loaded as a dword, which included the adjacent
  damping field. It is now a zero-extended word load.

### Validation evidence

- Release reconfigure and build through `port/build.ps1 -Config Release`
  succeeded; the corrected NASM wrapper and C++ test compiled without warnings.
- `water.ripple_oracle` passed all three profiles and all invalid-argument
  rejection checks in 0.06 s.
- `renderer.water_ripple_step`, `water.profile_bounds`, and
  `water.scene_profiles` passed alongside the new test.
- Full Unit suite: 83/83 passed with one expected AVX2 skip.
- `water_ripple_step.inc` was not modified; `git diff --check` reported no
  whitespace errors.

### Performance measurement

The oracle test ran in 0.06 s for 147,456 calls plus rejection cases. It is a
correctness probe, not a renderer benchmark; no speedup claim is made.

### Remaining limitations

- The wrapper is validation-only and is not linked into the shipped exact
  image. Production scene code still includes the macro directly.
- The wrapper accepts only the stride/damping pairs defined by the P1.2
  profiles; a new specialization requires a new profile and wrapper branch.
- No SIMD oracle exists; P4.2 must keep this scalar wrapper as the bit-exact
  comparison basis.

## 22. Implementation record: P1.5 (2026-11-27)

### Selected item

P1.5 depends only on P0.1, which is satisfied. It makes the frozen water
checkpoints a CI-visible exact gate.

### Implementation decisions

- Added [`water_frame_parity.py`](../port/tools/validate/water_frame_parity.py)
  and CTest `water.frame_parity`. The gate covers all 14 water sample IDs:
  `p2_water_pre/start/final_gate`, `p5_live_water_start/mid`, and
  `p7_entry/phase2..phase7/fade_start/exit`.
- For each sample it verifies the raw frame hash, 64,000-byte indexed plane
  hash, 768-byte palette hash, 6-bit DAC range, PNG signature and 320x200
  dimensions, and the presence of the correct ModPos in the per-present timing
  sidecar.
- The test is Unit-labeled (no window, GPU, or audio), so it runs in the
  portable CI gate, and carries both `indexed-frame-equality` and
  `palette-timing-equality` acceptance labels. `renderer_contract_baseline.integrity`
  remains the whole-scene fixture check; this test is the water-scoped gate.

### Validation evidence

- Release reconfigure and build through `port/build.ps1 -Config Release`
  succeeded; the Python gate registered cleanly.
- `ctest --test-dir port/build/Release -C Release -V -R "^water.frame_parity$"`
  passed all 14 samples with exact index and palette hashes and timing
  consistency.
- `renderer_contract_baseline.integrity` passed alongside the new gate.
- Full Unit suite: 84/84 passed with one expected AVX2 skip.
- `git diff --check` reported no whitespace errors.

### Performance measurement

The gate ran in 0.15 s. It is a static fixture check; no rendering benchmark
is implied.

### Remaining limitations

- This gate validates the **frozen** exact frames and palettes; it does not
  rerender scenes with the current executable. Exploratory live replays during
  this task confirmed that timeline and real-time runs change presentation
  cadence around palette/phase gates, so they cannot byte-match the pinned
  fixture captured with a different executable revision. That live-rerender
  gate remains open and is not claimed here.
- The PNG check validates signature and dimensions; full PNG decode coverage
  remains in `renderer_contract_baseline.integrity`.
- Temporary capture directories and exploratory scripts used during analysis
  were removed; only the CI gate remains.

## 23. Implementation record: P2.1 (2026-11-27)

### Selected item

P2.1 depends on P1.4, which is complete. It is the first enhanced-core item:
a reusable float height field, not a new exact-path effect.

### Implementation decisions

- Added [`water_field.h/.cpp`](../port/engine/core/water/water_field.h) with a
  28-byte versioned config: width, height, halo, `c2 = (c*dt/dx)^2 <= 0.5`,
  velocity damping, and a step cap of at most 8 per call.
- State owns two float height planes and one velocity plane. Each step reads
  one height plane, writes the other, updates velocity in place, mirrors the
  halo from interior edges, and swaps the planes.
- Time is a fixed-step accumulator scaled by 16, driven only by the scene's
  retrace delta. A delta of 1 advances one step, 2 advances two; backlog above
  the cap is clamped deterministically instead of using wall-clock time.
- Drops use a separable Gaussian-derivative kernel with zero net volume and
  clamped interior centers. Sampling is bilinear in double accumulators with
  clamped coordinates and explicit halo indices.
- The module has no scene, audio, palette, or window dependency, and no
  production source was changed.

### Review corrections

- Initial definitions mixed reference and pointer member access in the
  pointer-taking entry points; the corrected code keeps `state.` inside the
  internal reference helper and `state->` in the C entry points.

### Validation evidence

- Release reconfigure and build through `port/build.ps1 -Config Release`
  succeeded; the C++ module and selftest compiled without warnings.
- `water.field_step` passed config-bound rejection, analytic impulse equality
  (all 32x32 cells within 2e-6), zero kernel volume, 10,000 frames of mixed
  retrace deltas with periodic drops, finite/bounded heights, fixed-step
  equivalence between ten delta-1 calls and five delta-2 calls, and halo
  clamped sampling.
- Full Unit suite: 85/85 passed with one expected AVX2 skip.
- `git diff --check` reported no whitespace errors.

### Performance measurement

`water.field_step` ran in 0.20 s including 10,000 update frames and all
per-frame bounds scans. This is a correctness probe, not a renderer benchmark;
SIMD and parallel path timing belong to P4.

### Remaining limitations

- No SIMD or worker partitioning yet; the implementation is the scalar
  reference for later bit/determinism comparisons.
- Scene descriptors do not yet create or advance a field; that integration is
  P2.4 onward.
- Stability is demonstrated by the bounded 10k-step test and the explicit CFL
  guard, not by a formal von Neumann analysis in this document.
- The accumulator deliberately drops backlog above the step cap; a scene that
  repeatedly stalls will simulate fewer steps, which is the intended
  deterministic degradation.

## 24. Implementation record: P2.2 (2026-11-27)

### Selected item

P2.2 depends on P1.4, which is complete. It adds the analytic wave component
provider without touching exact scene code.

### Implementation decisions

- Added [`water_gerstner.h/.cpp`](../port/engine/core/water/water_gerstner.h):
  versioned config, 32-byte wave component records, a 52-byte sample record,
  and up to eight components. All accumulation is `double`; results are stored
  as `float` at the sample boundary.
- `prepare` computes temporal cosine/sine from `phase - omega*t`. Angular
  frequency is regenerated from `sqrt(gravity * k)`, so the config gravity is
  authoritative and the component's stored frequency is informational.
- `evaluate` returns height, horizontal displacement, height gradients, the
  horizontal-displacement Jacobian terms, and the determinant `J`.
- Create-time steepness guard scales all `Q_i` uniformly when
  `sum(Q_i*k_i*A_i)` exceeds the configured limit (at most 1.0), preserving
  direction and phase while preventing folded crests.

### Review corrections

- A stale `phase_offsets` reference in `prepare` was replaced with the stored
  phase array.
- The horizontal-displacement derivatives initially multiplied by `k`
  twice; the corrected fields are `-Q*A*dx*k*dx*sin(phase)` and the
  analogous `dz` terms.
- The steepness-scaling assertion used an overly tight absolute tolerance for
  a `float` limit; it now compares against the promoted `float` value.

### Validation evidence

- Release reconfigure and build through `port/build.ps1 -Config Release`
  succeeded; the new C++ module and selftest compiled without warnings.
- `water.gerstner` passed config rejection, steepness scaling to 0.2,
  finite-difference derivatives for height and displacement at five points
  and three times, positive Jacobian across all samples, finite bounded
  values, and same-input hash determinism.
- Full Unit suite: 86/86 passed with one expected AVX2 skip.
- `git diff --check` reported no whitespace errors.

### Performance measurement

`water.gerstner` ran in 0.03 s for all derivative, grid, and determinism
checks. This is a correctness probe, not a rendering benchmark; SIMD timing
belongs to P4.

### Remaining limitations

- No scene descriptor creates or evaluates a Gerstner field yet; integration
  is P2.4 onward.
- No SIMD path exists; the scalar provider is the determinism reference.
- Stability is guarded by the steepness limit and positive-Jacobian test, not
  by a formal wave-breaking proof.
- FFT superposition and normals from the field are separate later work; this
  item covers only analytic Gerstner components.

## 25. Implementation record: P2.3 (2026-11-27)

### Selected item

P2.3 depends on P1.1 and P2.1, both complete. It adds the bounded INDEX8
sampling policy required before enhanced water shading can use authored
palette assets.

### Implementation decisions

- Added [`water_sampler.h/.cpp`](../port/engine/core/water/water_sampler.h)
  with a 28-byte versioned config, a 12-byte working-color record, and a
  `VoodkaWaterSourceViewV1` input from P1.1.
- Palette entries are converted from 6-bit DAC to display color
  `(v*255+31)/63 / 255`, optionally decoded to linear sRGB. Every tap is
  resolved to color **before** bilinear combination; palette indices are never
  interpolated.
- Address modes are explicit: clamp, wrap, mirror, zero/border, and
  `WRAP_MODULO_ASSET` (treated as 2D wrap for indexed source views). Nearest
  and bilinear filters are supported.
- Every tap validates `row*stride + column` against the declared allocation;
  invalid views, non-finite coordinates, and invalid configs return a
  deterministic status and leave the caller's color unchanged.

### Review corrections

- The sampler initially indexed the `void* pixels` field directly; it now
  casts to `const uint8_t*` after validation.
- The test fixture wrote row padding past its declared allocation, corrupting
  its own guard bytes; the fixture now leaves the final row's trailing bytes
  as untouched guards.

### Validation evidence

- Release reconfigure and build through `port/build.ps1 -Config Release`
  succeeded; the new module and selftest compiled without warnings.
- `water.sampler` passed resolve-before-filter comparison at a fractional
  coordinate (including a check that index interpolation would differ), all
  five address modes at a negative corner, display/linear color conversion,
  stride/allocation rejection, and guard/padding byte preservation.
- Full Unit suite: 87/87 passed with one expected AVX2 skip.
- `git diff --check` reported no whitespace errors.

### Performance measurement

`water.sampler` ran in 0.02 s for all analytic and guard checks. This is a
correctness probe, not a shading benchmark; SIMD sampling belongs to P4.

### Remaining limitations

- No bicubic, anisotropic, or mip sampling yet; bilinear is the enhanced
  baseline required by the architecture.
- No scene or enhanced-renderer integration until P2.4; the sampler is a
  reusable pure module today.
- Border color is assumed to already be expressed in the selected color
  space; callers must convert authored border colors accordingly.

## 26. Implementation record: P2.4 (2026-11-27)

### Selected item

P2.4 depends on P1.2, P2.1, and P2.3, all complete. It is the first water
command path inside the enhanced renderer; P5's world patch is the only
supported domain at this step.

### Implementation decisions

- Added public C API `vk_enhanced_submit_water_v1` and an internal
  `submitWater` validator. It accepts only an active tiled frame, scene P5,
  `WORLD_PATCH` domain, a matching palette epoch, non-null field/source/target
  pointers, and a clip rect inside the logical frame. Invalid commands return
  zero without touching the frame.
- Commands are cleared at frame begin, collected for the frame, and rendered
  after tile rasterization but before `resolveToLogicalFramebuffer`. A render
  failure triggers the same exact fallback used for other resource failures.
- Added [`water_renderer.h/.cpp`](../port/platform/water_renderer.h). For each
  pixel in the command's clip rect it samples the float field, derives
  clamped vertical/horizontal gradients, perturbs the lookup into the INDEX8
  source, uses the P2.3 palette-resolve-before-filter sampler, applies a
  bounded gradient tint, and writes both the indexed color and working color
  at the selected raster scale.
- Indexed output has no persistent `workingColor_` buffer; the renderer
  supplies a bounded temporary working buffer for water composition so the
  command path works in every output mode.

### Review corrections

- The first test run produced no pixels because indexed output leaves
  `workingColor_` empty and the water renderer rejected the null buffer. The
  renderer now allocates a temporary working buffer for that case.
- The standalone test needed local C stubs for NASM exact-fallback symbols
  (`vk_get_palette`, `vk_tm_face`, and the P1/P3/P4/P8 draw callbacks).
- The initial water render wrote only raster pixel (x,y) rather than the
  scale-block; it now fills each `rasterScale x rasterScale` block.

### Validation evidence

- Release reconfigure and build through `port/build.ps1 -Config Release`
  succeeded; enhanced renderer, water renderer, and reference library linked
  cleanly.
- `water.surface_command` passed: a valid tiled P5 command produced 1,600
  changed pixels in a 40x40 clip, frame guards stayed intact, and exact mode
  with no active tiled frame left the framebuffer unchanged and rejected the
  command.
- `enhanced_renderer.unit` and `enhanced_renderer.parallel` passed unchanged,
  including the existing exact-separation gate.
- Full Unit suite: 88/88 passed with one expected AVX2 skip.
- `git diff --check` reported no whitespace errors.

### Performance measurement

`water.surface_command` ran in 0.03 s for one 40x40 patched frame plus the
exact-mode check. This is a correctness probe, not a renderer benchmark; no
frame-time claim is made for the command path.

### Remaining limitations

- Only P5 `WORLD_PATCH` commands are accepted; P2/P7 screen-space routing is
  P2.6.
- No scene assembly calls the submit API yet; the CTest drives it directly.
  The NASM scene path remains unchanged, so exact opt-out is trivially
  preserved but no live enhanced P5 frame uses water yet.
- The field pointer is a raw float plane; Gerstner superposition, reflection,
  refraction, Fresnel, depth, and caustics are P2.5 onward.
- Invalid commands return zero but do not yet force a complete fallback frame;
  fault-injection coverage is P2.8.

## 27. Implementation record: P2.5 (2026-11-27)

### Selected item

P2.5 depends on P2.2 and P2.4, both complete. It replaces the P2.4 gradient
tint with bounded physical shading terms while preserving exact-mode output.

### Implementation decisions

- Added [`water_shading.h/.cpp`](../port/engine/core/water/water_shading.h):
  versioned 44-byte config and 64-byte input records; Schlick Fresnel with a
  water-to-air total-internal-reflection cutoff; a 256-entry Beer-Lambert
  absorption LUT; a bounded scattering term; Blinn specular; and thresholded
  crest foam.
- `vk_water_shade_pixel_lut` accepts a precomputed LUT. The convenience
  wrapper builds it for callers that shade one pixel; the renderer builds it
  once per command, avoiding 768 exponentials per pixel.
- The water command path derives normals from bounded field gradients, uses
  the current indexed framebuffer as the refraction source with normal-based
  UV perturbation, uses palette entry 255 as the analytic sky reflection, and
  derives approximate water depth from the field height.
- Shaded color is resolved in display space, modulated by the authored source
  palette index, and written into both the indexed and working color buffers
  at the selected raster scale. Palette indices are never interpolated.

### Review corrections

- The first absorption LUT used a division for `sinT2`, which made total
  internal reflection unreachable; it now uses the water-to-air ratio
  `1.777 * (1 - cos^2)`.
- The depth test initially assumed all channels darken with depth; scattering
  can brighten deep blue, so the test now isolates absorption with `scatter=0`.
- The LUT was initially rebuilt inside every pixel; it is now prepared once
  per command and passed explicitly.
- `foam_threshold` was previously unused; the foam drive is now normalized
  against it before smoothstep.

### Validation evidence

- Release reconfigure and build through `port/build.ps1 -Config Release`
  succeeded; the shading module, renderer path, and selftests compiled
  without warnings.
- `water.shading` passed config bounds, LUT endpoints/monotonicity, Fresnel
  endpoints/monotonicity, TIR cutoff, depth absorption, foam brightening,
  LUT/wrapper agreement, and determinism.
- `water.enhanced_captures` produced paired exact/enhanced frame hashes
  `7b25420d07df6583` and `cd10e6398e121543`; the enhanced frame differed from
  exact and repeated identically. Sample P2/P5/P7 exact-vs-enhanced images
  were also generated and inspected during this session.
- `water.surface_command` still passed with nonzero pixels and intact guards;
  exact opt-out remained unchanged.
- Full Unit suite: 90/90 passed with one expected AVX2 skip.
- `git diff --check` reported no whitespace errors.

### Performance measurement

`water.shading` ran in 0.03 s for all math checks; `water.enhanced_captures`
ran in 0.03 s for three full logical frames. These are correctness probes,
not frame-time benchmarks. The LUT reuse removes one 256-entry exponential
table build per shaded pixel; no speedup claim is made without P4 benchmarking.

### Remaining limitations

- No planar reflection target or true depth-buffer refraction yet; those are
  P3.1/P3-tier work. Current reflection and depth are authored/synthesized
  inputs.
- No Gerstner superposition in the command field yet; crest foam uses a
  bounded slope/Jacobian proxy rather than the analytic Gerstner Jacobian.
- No scene adapter calls the water command in live playback; P2.6 is required
  before enhanced water appears in the demo's own P2/P5/P7 frames.
- The paired capture gate is deterministic and sample images were inspected;
  it is not an automated perceptual-quality metric.
- Exact mode is unchanged, but full fallback fault injection for a failed
  shading command remains P2.8.

## 28. Implementation record: P2.6 (2026-11-27)

### Selected item

P2.6 depends on P2.5, which is complete. A follow-up directive required the
enhanced 2D water effects to be full-screen and full logical resolution.

### Implementation decisions

- `submitWater` and `vk_water_render_commands` now accept three domains: P5
  `WORLD_PATCH`, and P2/P7 `SCREEN_RECT`. Screen-space commands must cover the
  entire 320x200 logical frame.
- Field coordinates are derived from the authored source-to-target ratio in
  the P1.2 profile: P2 maps one source texel per logical pixel; P7 maps its
  160x100 field bilinearly across all 320x200 pixels. P7 no longer writes 2x2
  blocks, and P2 is no longer limited to screen rows 61..140.
- All pixels use the P2.5 shading kernel: Fresnel/TIR, refracted scene color,
  Beer-Lambert absorption, specular, and crest foam. The exact DOS path keeps
  its authored strip and 2x2 block layout unchanged.
- Palette events remain scene-owned; the command captures the palette epoch
  and rejects a mismatched epoch deterministically.

### Validation evidence

- Release reconfigure and build through `port/build.ps1 -Config Release`
  succeeded; renderer and command selftest compiled without warnings.
- `water.surface_command` passed full-frame P2 and P7 commands with nonzero
  pixels, intact guards, and unchanged exact opt-out.
- `water.enhanced_captures` produced deterministic paired hashes for all three
  domains: P5 exact `7b25420d07df6583` / enhanced `182ece744cfac383`, P2 exact
  `7b25420d07df6583` / enhanced `fb682ba1e19f0063`, P7 exact
  `7b25420d07df6583` / enhanced `c93de32ae870baf5`. Each enhanced hash repeated
  exactly.
- Full Unit suite: 90/90 passed with one expected AVX2 skip.
- `git diff --check` reported no whitespace errors.

### Performance measurement

The three paired captures ran in 0.27 s. This is a correctness gate, not a
rendering benchmark; no frame-time claim is made.

### Remaining limitations

- No scene adapter calls the submit API yet; live P2/P7 demo frames still use
  their exact effects until P2.7/P3 integration.
- "Full resolution" describes the 320x200 output grid. P7's simulated field
  remains 160x100 and is bilinearly expanded; increasing the simulation grid
  is a separate quality decision.
- Palette flash/fade events are not yet driven from the enhanced command; the
  command only captures and validates the palette epoch.
- Human review of the generated comparison images covered sample frames; the
  automated gate is hash-based, not a perceptual metric.

## 29. Implementation record: P2.7 (2026-11-27)

### Selected item

P2.7 depends on P2.6, which is complete. It adds a presentation route for
frames containing enhanced water commands without changing P7's source-owned
compatibility mask.

### Implementation decisions

- Added `VK_ENHANCED_PRESENTATION_ENHANCED_WATER = 4` and a per-frame
  `waterSubmitted_` flag set only when `vk_enhanced_submit_water_v1` collects a
  valid command and cleared at frame begin.
- `preparePresentFrame_v1` now has a dedicated enhanced-water branch before
  the geometry and compatibility paths. It validates the framebuffer and
  palette, applies pending legacy sprites, and returns `ENHANCED_WATER`.
  Non-water frames keep `GEOMETRY`/`COMPATIBILITY` behavior.
- P7's `VK_RENDER_INDEXED_EFFECT_WATER_SIMULATION` bit remains set. No profile
  table, validation mask, or exact scene code was changed.

### Review corrections

- The first implementation returned `COMPATIBILITY` for water frames in
  indexed output mode because `canPresentEnhancedFrame` relies on an expected
  indexed snapshot that is initialized only for RGBA output. The dedicated
  water branch removes that dependency while keeping palette and sprite checks.

### Validation evidence

- Release reconfigure and build through `port/build.ps1 -Config Release`
  succeeded; renderer, profile, and routing test compiled without warnings.
- `water.presentation_route` confirmed the P7 compatibility mask still
  contains the water bit, a tiled P7 water frame returns route 4, and a
  non-water frame does not.
- `renderer_contract.compatibility_profile`, `enhanced_renderer.unit`,
  `enhanced_renderer.parallel`, `water.surface_command`, and
  `water.enhanced_captures` all passed.
- Full Unit suite: 91/91 passed with one expected AVX2 skip.
- `git diff --check` reported no whitespace errors.

### Performance measurement

The routing test ran in 0.09 s. It is a contract check, not a presentation
benchmark; no frame-time claim is made.

### Remaining limitations

- No live scene adapter calls the water command yet, so the shipped P7 path
  remains exact and the new route is currently exercised only through the
  renderer API.
- The water route validates the captured palette epoch but does not drive
  mid-frame palette flashes; that remains scene-owned work.
- Sprite handling uses the existing pending-sprite application path; a
  water-specific sprite epoch fixture is not part of this item.

## 30. Implementation record: P2.8 (2026-11-27)

### Selected item

P2.8 depends on P2.4, which is complete. It guarantees that a failed water
command never leaves a partially shaded enhanced frame.

### Implementation decisions

- Added test-only `vk_enhanced_test_fail_next_water_v1` and a per-frame fault
  flag. A faulted submission calls `fallbackAll()` immediately and collects no
  water command.
- The end-of-frame water render now suppresses `resolveToLogicalFramebuffer`
  when composition fails, so partially written staging color cannot overwrite
  the exact replay written by `fallbackAll()`.
- P7's indexed compatibility handoff remains the exact presentation route for
  a fallback frame; no profile mask was changed.

### Validation evidence

- Release build succeeded; `water.exact_fallback` faulted a P7 full-screen
  water command, verified the indexed frame and palette were byte-identical to
  the pre-frame snapshot, and verified the present result was `COMPATIBILITY`.
- Related routing, surface-command, and paired-capture tests passed.
- Full Unit suite: 92/92 passed with one expected AVX2 skip.
- `git diff --check` reported no whitespace errors.

### Performance measurement

The fallback gate ran in 0.09 s. It is a correctness check, not a benchmark.

### Remaining limitations

- The fault hook is test-only and compiled only for `VOODKA_ENHANCED_RENDERER_TESTING`.
- Budget exhaustion inside the water renderer is covered by the same failure
  branch, but no real host-pressure injection is performed here.

## 31. Implementation record: P3.1 (2026-11-27)

### Selected item

P3.1 depends on P2.5 and the existing frame budget plan. It adds the first
opt-in reflection tier behind `VK_WATER_COMMAND_FLAG_REFLECTION`.

### Implementation decisions

- Added [`water_reflection.h/.cpp`](../port/engine/core/water/water_reflection.h)
  with a 24-byte versioned config, strict source/horizon validation, and a
  bounded 160x100 (16 KiB) mirrored planar target. The mapping is a
  half-resolution vertical mirror about the authored horizon row.
- The water renderer generates the reflection target before the pixel shading
  loop and samples it with the P2.3 palette-resolve sampler. Commands without
  the reflection flag keep the palette-255 analytic sky color.
- The target is stack-owned per command and cannot exceed its declared 16 KiB;
  a failed generation falls back to the sky color without changing the frame.

### Validation evidence

- Release build succeeded; `water.reflection` passed config rejection, exact
  mirrored mapping, guard-byte preservation, and determinism.
- `water.enhanced_captures` with the P5 reflection flag produced a distinct
  deterministic hash `61b006ab8e014583`; exact frame hash stayed
  `7b25420d07df6583`.
- Full Unit suite: 93/93 passed with one expected AVX2 skip.
- `git diff --check` reported no whitespace errors.

### Performance measurement

`water.reflection` ran in 0.03 s; the paired capture gate in 0.25 s. These are
correctness checks, not frame-time benchmarks.

### Remaining limitations

- This is a screen-space planar mirror of the already-rendered frame, not a
  second mirrored-camera geometry pass; full planar RTT remains future work.
- Reflection affects shading color only; no reflection depth or occlusion is
  sampled yet.
- Live scene assembly does not set the flag yet; the tier is API-level.

## 32. Implementation record: P3.2 (2026-11-27)

### Selected item

P3.2 depends on P2.4, which is complete. It provides deterministic adaptive
mesh data for the enhanced water surface without scene changes.

### Implementation decisions

- Added [`water_lod.h/.cpp`](../port/engine/core/water/water_lod.h) with a
  24-byte versioned config, a 16x16 base quadtree, depth up to 3 (128x128 fine
  grid), error-driven refinement, a hash tie-break near the threshold, and a
  bounded 2:1 balance pass.
- Coarse/fine boundaries emit skirt triangles; the leaf and skirt counts are
  capped by the config, with deterministic threshold escalation and a flat
  fallback if the cap cannot be met.
- Work is partitioned by base-cell bucket for 1/2/4/8 workers; the result hash
  deliberately excludes the worker count.

### Validation evidence

- Release build succeeded; `water.lod` produced hash `4645b2089107dd97`,
  11,016 triangles, and 688 skirt triangles across worker counts 1/2/4/8.
- The test verified 2:1 balance on every fine-grid edge, a smaller triangle cap
  of 512, determinism, and refinement activity.
- Full Unit suite: 94/94 passed with one expected AVX2 skip.
- `git diff --check` reported no whitespace errors.

### Performance measurement

`water.lod` ran in 0.04 s for four builds plus cap checks. This is a
correctness probe, not a rendering benchmark.

### Remaining limitations

- The LOD result is an API-level grid; no scene adapter submits it as triangles
  yet.
- Skirt generation is proven by counts and balanced edges, not by a rendered
  crack-detection capture; visual crack review remains a later gate.
- Error uses local field curvature only; projected camera footprint integration
  is a future refinement.

## 33. Implementation record: P3.3 (2026-11-27)

### Selected item

P3.3 depends on P2.1 and P2.5, both complete. It adds a bounded, amortized
caustic field to enhanced shading.

### Implementation decisions

- Added [`water_caustics.h/.cpp`](../port/engine/core/water/water_caustics.h):
  a 16-byte versioned config, a 64x40 float field, a configurable update
  period, gain, exponential temporal smoothing, clamped bilinear sampling, and
  a deterministic hash.
- Reused the pre-existing `reserved0` slot in the versioned shading input as a
  signed `caustic` gain, avoiding an ABI size change. Refracted color is
  modulated by `1 + caustic`, clamped to [0,2].
- The water command creates one caustic state per command, updates it from the
  field using the command phase, and samples it at field UVs. Without an
  update, the field remains constant, which is the disable behavior.

### Validation evidence

- Release build succeeded; `water.caustics` passed config rejection, period
  gating, deterministic update, clamped sampling, and temporal coherence with
  a smoothly changing height field.
- `water.shading` and `water.enhanced_captures` remained deterministic; P5/P2/P7
  hashes stayed unchanged from P3.2 because caustics are centered at zero for
  the synthetic flat-dominant fixtures.
- Full Unit suite: 95/95 passed with one expected AVX2 skip.
- `git diff --check` reported no whitespace errors.

### Performance measurement

`water.caustics` ran in 0.04 s for its math checks. This is a correctness
probe, not a benchmark.

### Remaining limitations

- The caustic field is per-command today, so temporal smoothing across live
  frames requires a scene-owned persistent state in a later integration step.
- Focus is derived from field curvature, not refracted-ray ray tracing through
  a depth surface.
- No scene adapter sets the caustic gain yet; the tier is API-level.

## 34. Implementation record: P3.4 (2026-11-27)

### Selected item

P3.4 depends on P2.5, which is complete. It adds an opt-in underwater state
and shading branch; no current scene enables it.

### Implementation decisions

- Added [`water_underwater.h/.cpp`](../port/engine/core/water/water_underwater.h)
  with a 16-byte versioned config and hysteretic above/below transition state.
- The shading input already carried a signed depth; negative depth now denotes
  underwater. The shader disables reflection, keeps full transmission, and
  applies channel-dependent underwater absorption/tint.
- Commands set negative depth only with `VK_WATER_COMMAND_FLAG_UNDERWATER`.

### Validation evidence

- Release build succeeded; `water.underwater` passed below/above transitions,
  hysteresis hold, near-surface state, and non-finite input behavior.
- `water.shading` and paired captures remained deterministic and unchanged for
  non-underwater commands.
- Full Unit suite: 96/96 passed with one expected AVX2 skip.
- `git diff --check` reported no whitespace errors.

### Performance measurement

The underwater gate ran in 0.02 s. It is a contract check, not a benchmark.

### Remaining limitations

- The transition state is API-level; no scene supplies a camera height yet.
- No real underwater scene geometry or depth surface is rendered; only the
  water surface shading changes.
- No current profile enables the flag, so live demo output is unchanged.

## 35. Implementation record: P3.5 (2026-11-27)

### Selected item

P3.5 depends on P2.2 and P3.1, both complete. It provides the optional FFT
ocean spectrum provider; it does not change any default tier.

### Implementation decisions

- Added [`water_spectrum.h/.cpp`](../port/engine/core/water/water_spectrum.h):
  a 16-byte versioned config, power-of-two resolutions 32..128, deterministic
  seeded spectrum initialization with Hermitian symmetry, radix-2 separable
  2D FFT, deep-water dispersion evolution, inverse height, and spectral
  derivatives for both slope axes.
- `vk_water_spectrum_roundtrip` exposes the transform pair for direct
  validation; evolved height/slope buffers are read-only outputs.

### Validation evidence

- Release build succeeded; `water.spectrum` passed config rejection,
  forward/inverse round-trip (max error 0.000000), Parseval ratio 1.005, and
  finite height/slope output.
- Measured 20 evolutions of a 64x64 spectrum: 432 us median per full update on
  the validation host. This is the recorded cost gate; the provider remains
  opt-in and is not enabled by any profile.
- Full Unit suite: 97/97 passed with one expected AVX2 skip.
- `git diff --check` reported no whitespace errors.

### Performance measurement

The 64x64 cost gate above is a correctness-harness timing, not a production
benchmark. P4.5 must compare it against an actual water pass before any tier
default changes.

### Remaining limitations

- No scene or water command consumes the spectrum yet; integration is a later
  decision.
- Spectrum initialization uses a generic exponential envelope, not a fitted
  Phillips/JONSWAP model for this demo's authored water.
- SIMD acceleration for the transform is deferred to P4.2-style work.

## 36. Implementation record: P4.1 (2026-11-27)

### Selected item

P4.1 depends on P2.5 and P0.6. It establishes measurable CPU baselines for the
enhanced water kernels before SIMD or threading work.

### Implementation decisions

- Added [`water_enhanced_bench.cpp`](../port/tools/validate/water_enhanced_bench.cpp)
  with QueryPerformanceCounter timing, two warmups, 20 samples, median/p95,
  per-workload hashes, CPU brand, logical processor count, backend name, and
  QPC frequency.
- Registered `water.enhanced.performance` only under
  `VOODKA_REGISTER_PERFORMANCE_TESTS` with `performance` and `RUN_SERIAL`
  properties; it is outside unit and integration suites.

### Validation evidence

- Release build succeeded; full Unit suite 97/97 passed with one expected AVX2
  skip.
- Benchmark report on the validation host (AMD Ryzen 5 3600, 12 logical
  processors, scalar C++): field 200 steps median 9,423 us / p95 9,909 us
  hash `06bf236f3d832a3c`; Gerstner 4,096 evaluations 818/827 us hash
  `f07bf5f000bec033`; sampler 4,096 samples 290/324 us hash
  `95f343366c02b245`; 64x64 spectrum 20 evolutions 9,065/9,324 us hash
  `6a9425b80bd5b776`.
- `git diff --check` reported no whitespace errors.

### Performance interpretation

These numbers are host-specific snapshots with no automatic threshold. They
identify the field step and spectrum as the dominant kernels, which guides P4.2
SIMD work.

### Remaining limitations

- No second backend exists yet, so this baseline is unpaired; P4.2 will add
  paired scalar/SIMD comparisons.
- Reflection, caustics, LOD, and shading kernels are not separately timed yet;
  the benchmark covers the core simulation/sampling kernels.

## 37. Implementation record: P4.2 (2026-11-27)

### Selected item

P4.2 depends on P4.1 and P2.5. It adds SIMD row kernels with bit-exact parity.

### Implementation decisions

- Added [`water_simd.h/.cpp`](../port/engine/core/water/water_simd.h) plus
  `water_simd_sse2.cpp` and `water_simd_avx2.cpp`. Dispatch validates runtime
  CPU/OSXSAVE support via CPUID and XGETBV.
- The int16 ripple row uses packed `add/sub/srai epi16` with scalar tails,
  preserving 16-bit wrap and arithmetic shifts. The float shading row uses
  packed multiply/add with scalar tails and no FMA contraction.
- Private SIMD entry points use C linkage so the dispatcher resolves them on
  MSVC.

### Review corrections

- Unsigned index subtraction underflowed before neighbor pointer arithmetic;
  row kernels now use signed indices for ±stride and ±1 neighbors.
- The scalar reference initially shifted an unsigned sum; it now sign-extends
  the 16-bit sum before arithmetic shift so SSE2/AVX2 `_mm_srai_epi16` matches
  bit-for-bit.

### Validation evidence

- Release build succeeded; `water.simd` passed bit-identical ripple and shade
  comparisons on scalar, SSE2, and AVX2 backends, including tails.
- Full Unit suite: 98/98 passed with one expected AVX2 skip in the unrelated
  CPU renderer test.
- `git diff --check` reported no whitespace errors.

### Performance measurement

No speedup claim is made here. The P4.1 benchmark records the scalar baseline;
a paired scalar/SIMD timing comparison is retained for P4.4.

### Remaining limitations

- The kernels are not yet selected by the field or shading module; dispatch is
  exposed and validated as a reusable API.
- SSE2/AVX2 files are compiled without forcing `/arch:AVX2`; intrinsics are
  guarded by runtime capability checks.
- Only row-level kernels are provided; full-field multithreading is P4.3.

## 38. Implementation record: P4.3 (2026-11-27)

### Selected item

P4.3 depends on P4.2, which is complete. It proves that worker partitioning
does not change simulation results.

### Implementation decisions

- Added `vk_water_field_advance_workers` with contiguous deterministic row
  ranges for 1..8 workers. Each worker updates disjoint interior rows; halo
  mirroring and plane swap happen once after all workers join.
- The accumulator, step cap, damping, and arithmetic are identical to the
  serial path; invalid worker counts return 0 without touching state.

### Review corrections

- Pointer member access in the pointer-taking worker entry was corrected to
  `state->plane1/plane0`.
- The selftest uses an explicit array of worker counts for portable C++ range
  iteration.

### Validation evidence

- Release build succeeded; `water.determinism` compared 50 frames of drops and
  advancing at worker counts 1, 2, 4, and 8. Hash `3285528a06e013fa` and step
  count matched for all.
- Full Unit suite: 99/99 passed with one expected AVX2 skip.
- `git diff --check` reported no whitespace errors.

### Performance measurement

No speedup claim is made; determinism is the gate. P4.4 will measure cache and
bandwidth effects.

### Remaining limitations

- Only the field step is worker-partitioned; shading and water command
  composition remain serial.
- Thread creation cost is not amortized across frames here; a persistent pool
  is a later optimization.

## 39. Implementation record: P4.4 (2026-11-27)

### Selected item

P4.4 depends on P4.1 and P4.3. It makes the field layout cache-friendly and
accounts for its memory footprint.

### Implementation decisions

- Field rows are padded from 132 to 144 floats so each row starts on a 64-byte
  boundary. The three planes remain separate SoA arrays; the pitch is exposed
  by `vk_water_field_row_stride` and the exact footprint by
  `vk_water_field_memory_bytes`.
- Halo mirroring and worker row ranges use the aligned pitch, so the layout
  change is internal to the field module.

### Review corrections

- The analytic impulse selftest had hardcoded the unaligned pitch; it now
  queries the field's real stride.

### Validation evidence

- Release build succeeded; `water.cache` confirmed stride 144 floats,
  footprint 228,096 bytes, worker-stable hash `ac7d55b3bf751981`, and reported
  100-step median 12,305 us / p95 12,485 us on the validation host.
- `water.field_step`, `water.determinism`, and the full Unit suite passed
  (100/100 with one expected AVX2 skip).
- `git diff --check` reported no whitespace errors.

### Performance interpretation

The timing is a correctness-harness measurement with a different workload
from the P4.1 benchmark, so no direct speedup claim is made. The alignment and
footprint are now explicit and deterministic.

### Remaining limitations

- SIMD row kernels are not yet selected inside the field step; P4.2 provides
  the validated dispatch API.
- No cross-host bandwidth comparison is performed here.

## 40. Implementation record: P4.5 (2026-11-27)

### Selected item

P4.5 is the final checklist item and depends on P3.5, P4.1, and P4.4, all
complete. It records the tier decisions from the measured gates.

### Implementation decisions

- Added [`water_tiers.h/.cpp`](../port/engine/core/water/water_tiers.h) with
  core/high/ultra policies and explicit extra-memory budgets of 4 KiB, 16 KiB,
  and 48 KiB.
- Reflection, caustics, and FFT remain off by default in every tier. The ultra
  tier caps a manually enabled spectrum at 64x64; lower tiers disallow FFT.
- The decision follows the recorded gates: FFT measured 432 us per 64x64
  evolution with no reviewed visual benefit, while reflection and caustics are
  correctness-gated but not scene-wired. No tier default is changed without a
  reviewed benefit.

### Validation evidence

- Release build succeeded; `water.tiers` verified core/high/ultra defaults,
  budgets, the 64x64 ultra FFT cap, and rejection of unknown tiers.
- Full Unit suite: 101/101 passed with one expected AVX2 skip.
- `git diff --check` reported no whitespace errors.

### Performance interpretation

Per-tier budgets are caps, not measured per-frame costs. The P4.1 and P3.5
reports remain the evidence; no default regression was introduced.

### Remaining limitations

- The policy function is API-level; no scene CLI flag consumes it yet.
- Manual overrides remain possible through command flags, but tier selection
  is not wired into live playback.

## 41. Final integration review (2026-11-27)

### Checklist state

All 29 actionable items P0.1 through P4.5 are marked complete, each with an
implementation record above and committed validation evidence.

### Full regression

`ctest --test-dir port/build/Release -C Release --output-on-failure` ran 203
tests: **203 passed**, with three expected skips:

- `cpu_renderer.crosscheck` — no AVX2 on the validation host.
- `pal.repro` — archival P3/P4/P8 OMF inputs absent.
- `cpu_renderer.performance` — AVX2-only benchmark skipped.

Suite label totals: unit 101, integration 95, performance 5,
math-kernel-equality 43, indexed-frame-equality 4, palette-timing-equality 10,
enhanced-visual-quality 3, runtime-stability 28.

### Final benchmark reconciliation

`water_enhanced_bench` on the validation host (AMD Ryzen 5 3600, 12 logical
processors, scalar C++, QPC 10 MHz):

| Workload | Median us | p95 us | Hash |
|---|---:|---:|---|
| field 200 steps | 9,479 | 10,291 | `0e692f93b549403c` |
| Gerstner 4,096 evaluations | 815 | 821 | `f07bf5f000bec033` |
| sampler 4,096 samples | 288 | 294 | `95f343366c02b245` |
| 64x64 spectrum, 20 evolutions | 8,911 | 9,236 | `6a9425b80bd5b776` |

`water_pass_bench` legacy baselines remained hash-stable (P2 `13cc07c5`,
P5 `93cce4c5`, P7 `716a85c5`). No automatic speedup threshold was applied.

### Integration status and limitations

- Exact P2/P5/P7 behavior and all frozen frame/palette fixtures are unchanged.
- Enhanced water is a reusable API tier set: versioned records, profiles,
  state, field, Gerstner, sampler, shading, fallback, reflection, LOD,
  caustics, underwater, spectrum, SIMD, worker partitioning, and cache layout.
- No live scene adapter calls the water command API yet, so the demo's own
  enhanced playback still uses the authored indexed effects. This is the main
  remaining integration boundary, not a hidden regression.
- FFT, reflection, caustics, and underwater remain off by default from the P4.5
  measured tier decision; no default tier was enabled without reviewed benefit.
- The paired-capture gates are deterministic hashes, not perceptual metrics;
  sample exact/enhanced images were generated and inspected for P2/P5/P7.
- Physical DOS/EOS behavior and endpoint-audible synchronization remain outside
  host-test claims (`KNOWN_DIFFERENCES.md`).

## 42. Scene integration and live enhanced run (2026-11-27)

### Implementation decisions

- Added `vk_water_submit_scene_v1` with a 72-byte versioned submit record
  ([`water_scene_submit.h/.inc`](../port/demo/voodka/reference/water_scene_submit.h)).
  It converts the scene's signed-16 ripple page into a reusable float field,
  builds a `VoodkaWaterSurfaceCommandV1`, and calls the enhanced renderer. It
  returns immediately when the renderer is not tiled, so exact mode pays no
  conversion cost.
- P5 submits after world-frame setup using its existing frame; P2 and P7 wrap
  their water loops with `vk_enhanced_begin_frame`/`vk_enhanced_end_frame`.
  Enhanced frames skip the legacy indexed water draw while keeping the exact
  simulation update and page cadence.
- The shipped exact image resolves `vk_water_submit_scene_v1` to a no-op stub,
  preserving exact output and link isolation.
- The converted float height field is now a scene-owned arena allocation passed
  as `WSS1_FIELD_FLOAT`; the reference-side per-scene cache was removed.
- A versioned `VoodkaWaterRuntimeConfigV1` with `vk_enhanced_configure_water_v1`
  exposes reflection, caustics, underwater, and FFT settings. Scene submissions
  translate those flags into command flags; caustics are gated by
  `VK_WATER_COMMAND_FLAG_CAUSTICS`.

### Validation evidence

- Release build clean; full Unit suite 101/101 passed with one expected AVX2
  skip, and the four water-scene smokes passed.
- Scene-selector captures after the arena-field change showed distinct enhanced
  water pixels: P5 `7382fc71.` -> `e8238bd3.`, P7 `8f3130ce.` -> `07e5ed89.`,
  P2 `e1810d07.` -> `75167f31.`; palettes were unchanged.
- Full `VOODKA_REFERENCE.exe --renderer=enhanced --no-startup-dialog` run
  completed all eight scenes with exit 0 and logged
  `geometry=0 compatibility=17594 fallback=0`.
- CLI validation logged
  `water-reflection=off water-caustics=off water-underwater=on water-fft=64`;
  P5 captures with reflection and caustics disabled differed from the default
  (`2829463c…` vs `99aeed74…` at matched ModPos).

### Remaining limitations

- `--water-fft` is validated, stored, and logged, but no scene submits FFT
  spectrum data yet; it does not change rendered pixels.

- Exact presentation routes remain unchanged; enhanced water appears only when
  the tiled renderer is active.

## 43. Refactoring record: perspective math extraction (2026-11-27)

`enhanced_renderer.cpp` was 9,259 lines and mixed pure numeric contracts with
renderer state, rasterization, and host boundaries. The stateless perspective
recovery, LOD, footprint, Bayer, and EWA weight math was moved verbatim to
[`enhanced_perspective_math.h/.cpp`](../port/platform/enhanced_perspective_math.h),
a 311-line module with no renderer state. The renderer imports the types and
functions through namespace aliases, so raster call sites and exact arithmetic
are unchanged. The renderer dropped to 8,471 lines.

Validation: full Release build succeeded, unit suite 101/101 (one expected AVX2
skip), and the five enhanced-renderer/water gates passed, including the
perspective verifier and geometry-quality oracle. No visual or numeric behavior
was changed by this pure extraction.

## 44. Refactoring record: tile executor extraction (2026-11-27)

The self-contained worker pool (`TileExecutor`) was moved from
`enhanced_renderer.cpp` into
[`enhanced_tile_executor.h/.cpp`](../port/platform/enhanced_tile_executor.h).
Thread creation, generation-based dispatch, atomic index claims, and the
test-only fail-injection hook are now owned by one 109-line module with no
renderer dependencies; the renderer keeps a thin alias and delegates to it.
`enhanced_renderer.cpp` dropped from 8,471 to 8,356 lines.

Validation: Release build clean, unit suite 101/101 (one expected AVX2 skip),
and enhanced renderer unit/parallel/geometry-quality gates passed, confirming
worker determinism and fail injection remain intact.

## 45. Refactoring record: contract validation extraction (2026-11-27)

The stateless versioned-record validators (texture/sampler/quality/projected
profile/camera projection) were moved from `enhanced_renderer.cpp` into
[`enhanced_contract_validation.h/.cpp`](../port/platform/enhanced_contract_validation.h).
They are now a 142-line module with no renderer state; the renderer imports the
same names through a namespace alias, so every validation call site is
unchanged. `enhanced_renderer.cpp` dropped from 8,356 to 8,234 lines.

Validation: Release build clean, unit suite 101/101 (one expected AVX2 skip),
and enhanced renderer, layout, and water command gates passed.

## 46. Refactoring record: frame budget extraction (2026-11-27)

Overflow-safe byte accounting moved into
[`enhanced_frame_budget.h/.cpp`](../port/platform/enhanced_frame_budget.h).
The renderer's budget check and `frameStorageBytes()` now share one
`appendFrameStorageBytes` helper instead of duplicating a 26-term sum; the two
free helpers are pure and independently testable. `enhanced_renderer.cpp`
dropped from 8,234 to 8,199 lines.

Validation: Release build clean, unit suite 101/101 (one expected AVX2 skip),
and enhanced renderer unit/parallel/geometry/water gates passed.

## 47. Refactoring record: sprite validation extraction (2026-11-27)

The stateless sprite ABI validators (asset, target, command, range/overlap, and
fixed-point format checks) moved from `software_sprite_compositor.cpp` into
[`sprite_validation.h/.cpp`](../port/engine/core/render/sprite_validation.h).
The compositor keeps the same unqualified call names through the shared
`voodka::render` namespace, so all composition paths are behaviorally
unchanged. `software_sprite_compositor.cpp` dropped from 2,185 to 1,876 lines.

Validation: Release build clean, unit suite 101/101 (one expected AVX2 skip),
and sprite/enhanced-renderer/layout gates passed.

## 48. Refactoring record: sprite color primitives extraction (2026-11-27)

Shared fixed-point and color-conversion primitives (`q32FromDouble`,
`floorQ32`, `q16Fraction`, `lerp16`, `clampRound16`, `expandByte`,
`expandDac6`, `decodeRgb8`, `paletteComponentSrgb8`, the sRGB/linear LUTs, and
`multiplyUnorm16`) moved into
[`sprite_color_q16.h/.cpp`](../port/engine/core/render/sprite_color_q16.h).
The compositor imports them through the shared `voodka::render` namespace;
external users in `enhanced_renderer.cpp` and `aa_post_filter.cpp` keep their
existing qualified calls. `software_sprite_compositor.cpp` dropped from 1,876
to 1,800 lines.

Validation: Release build clean, unit suite 101/101 (one expected AVX2 skip),
and sprite/enhanced-renderer/layout gates passed.

## 49. Final refactoring reconciliation (2026-11-27)

Completed incremental extractions:

| Original hotspot | Before | After | Extracted modules |
|---|---:|---:|---|
| `port/platform/enhanced_renderer.cpp` | 9,259 | 7,769 | perspective math, tile executor, contract validation, frame budget, filter dispatch, palette quantizer, generated-mip cache |
| `port/engine/core/render/software_sprite_compositor.cpp` | 2,185 | 1,800 | validation, shared color/fixed-point primitives |

Extracted production modules have cohesive ownership and compile in the same
build graph; call sites were preserved through namespace aliases or stable
qualified names. Generated data tables remain intact. The enhanced renderer
selftest was initially kept together, but the follow-up audit identified a
cohesive sprite integration group and reusable guarded-surface fixtures. Those
tests now live in a separate source module within the same test executable.

Full regression after all commits: `ctest --test-dir port/build/Release
-C Release --output-on-failure` passed 203/203 with three expected skips
(`cpu_renderer.crosscheck`, `pal.repro`, `cpu_renderer.performance`).

The palette quantizer and generated-mip cache have since been extracted with
their own interfaces and validation cycles. The sprite rasterizer already lives
in the shared compositor; the renderer contains submission and integration
glue, not another rasterizer to extract. Scene-input adapters and the C ABI
wrapper region remain coupled to renderer state and need dedicated interface
design before any further split.

## 50. Refactoring record: filter dispatch extraction (2026-11-27)

CPU capability detection, SSE2 helper kernels, backend kernel singletons,
filter wrappers, and backend request state moved into
[`enhanced_filter_dispatch.h/.cpp`](../port/platform/enhanced_filter_dispatch.h).
The renderer keeps the same unqualified call names through namespace aliases;
test/benchmark setters call the module's explicit request functions.
`enhanced_renderer.cpp` dropped from 8,199 to 7,970 lines.

Validation: Release build clean, unit suite 101/101 (one expected AVX2 skip),
and enhanced renderer, SIMD candidate, and water command gates passed.

## 51. Refactoring record: palette quantizer extraction (2026-11-29)

The palette snapshot and its derived state were split from
[`enhanced_renderer.cpp`](../port/platform/enhanced_renderer.cpp) into
[`enhanced_palette_quantizer.h/.cpp`](../port/platform/enhanced_palette_quantizer.h).
The new component owns raw DAC6, display RGB8 and linear Q16 palettes, the
nearest-color search tree, compatibility and high-resolution quantization
cubes, shade mapping, ordered-dither amplitude, and the palette epoch. The
renderer updates it at frame start before worker dispatch; render workers only
read the resulting fixed-size tables. Frequently used table and component
lookups remain inline to avoid introducing per-pixel calls across the module
boundary.

`enhanced_renderer.cpp` decreased from 8,446 to 7,905 lines. The extraction
kept the palette arithmetic and tie-breaking rules unchanged, replaced DAC
expansion and transfer-table accesses with the existing shared color
primitives, and added no dynamic storage or worker synchronization. CMake now
includes the module in the reference renderer, unit and geometry oracles,
benchmark, and water-command test.

Validation on Release: `voodka_demo_reference`, `enhanced_renderer_selftest`,
`aa_geometry_selftest`, `enhanced_renderer_bench`, and
`water_surface_command_selftest` built. `enhanced_renderer.unit`,
`enhanced_renderer.parallel`, `enhanced_renderer.geometry_quality`, and
`water.surface_command` passed 4/4. The existing palette rebuild benchmark
measured 1.885 ms p50 before and 1.791 ms after (nine samples; MAD 0.107 ms and
0.052 ms). That is consistent with no material regression; it is not a general
performance claim. Ordered-dither, color-space, epoch, exact-grid, and
cross-worker output checks remain in the renderer regression suite.

The scene-input adapters and C ABI wrapper region still require separate
interface and validation work. Both remain tied to renderer state and
rendering contracts, so they need scoped extraction cycles.

## 52. Refactoring record: generated mip cache extraction (2026-11-29)

Generated-mip cache keys, chain ownership, frame pinning, LRU eviction, storage
and payload accounting, and cache counters moved from
[`enhanced_renderer.cpp`](../port/platform/enhanced_renderer.cpp) into
[`enhanced_generated_mip_cache.h/.cpp`](../port/platform/enhanced_generated_mip_cache.h).
Mip layout and texel generation remain renderer-owned because they use the
renderer palette and color-space conversion paths. The cache receives a small
storage-budget predicate at reserve/insert boundaries, preserving whole-frame
budget enforcement without coupling cache policy to the renderer's buffer
layout. Cache lookup and use-stamp updates remain inline; cached levels are
immutable while pinned for worker sampling.

The renderer dropped from 7,905 to 7,769 lines. The 8 MiB payload cap, 128-entry
cap, per-frame pinning, palette-epoch keying, and cache statistics are
unchanged. Release targets for the reference renderer, unit/geometry tests,
benchmark, and water command oracle built. `enhanced_renderer.unit`,
`enhanced_renderer.parallel`, `enhanced_renderer.geometry_quality`, and
`water.surface_command` passed; the full Release unit suite passed 104/104 with
the existing `cpu_renderer.crosscheck` skip.

The cache benchmark retained its entry/build/hit/payload results. Pre-change
warm p50 was 2.945/3.333/2.815 ms in compatibility/display/linear modes from
one run; three post-change runs ranged 3.036–3.176/2.802–3.360/3.007–3.387 ms.
Cold and palette-fade measurements varied substantially, so no performance
gain or regression is attributed to this ownership change. The extracted cache
continues to use `std::list` nodes and per-level vectors; no custom allocator
was introduced.

## 53. Refactoring record: sprite integration test extraction (2026-11-29)

The four legacy, affine, depth-tested, and projective sprite integration tests
moved from the 8,486-line
[`enhanced_renderer_selftest.cpp`](../port/tools/validate/enhanced_renderer_selftest.cpp)
to [`enhanced_renderer_sprite_selftest.cpp`](../port/tools/validate/enhanced_renderer_sprite_selftest.cpp).
Their test bodies match the previous source byte-for-byte after newline
normalization. The existing ordered unit runner calls one sprite-test group
entry point, so test order and CTest behavior remain unchanged.

Shared guarded surfaces, palette fixtures, options, and triangle setup moved to
[`enhanced_renderer_test_support.h/.cpp`](../port/tools/validate/enhanced_renderer_test_support.h).
The main test source decreased to 7,418 lines; sprite cases occupy a focused
939-line source file. The new sources are compiled into the existing
`enhanced_renderer_selftest` target; no duplicate renderer or new test binary
was introduced.

The Release selftest target rebuilt. `enhanced_renderer.unit` and
`enhanced_renderer.parallel` passed 2/2, and the full Release unit label passed
104/104 with the existing `cpu_renderer.crosscheck` skip. This is a test
organization change only; it makes no renderer or performance claim.

## 54. References

- Existing water assessment: [`WATER_RENDERING_ARCHITECTURE_ASSESSMENT.md`](WATER_RENDERING_ARCHITECTURE_ASSESSMENT.md)
- Renderer contracts and scene policies: [`RENDERER_ARCHITECTURE.md`](RENDERER_ARCHITECTURE.md), [`ENHANCED_RENDERER.md`](ENHANCED_RENDERER.md), [`DEPTH_ORDERING_ARCHITECTURE.md`](DEPTH_ORDERING_ARCHITECTURE.md)
- Sampling, sprites, AA: [`TEXTURE_FILTERING_ARCHITECTURE.md`](TEXTURE_FILTERING_ARCHITECTURE.md), [`SPRITE_RENDERING_COMPOSITING_ARCHITECTURE.md`](SPRITE_RENDERING_COMPOSITING_ARCHITECTURE.md), [`SOFTWARE_ANTIALIASING_ARCHITECTURE.md`](SOFTWARE_ANTIALIASING_ARCHITECTURE.md)
- Asset and platform invariants: [`ASSET_FORMATS.md`](ASSET_FORMATS.md), [`WORLD_ARCHITECTURE.md`](WORLD_ARCHITECTURE.md), [`PORTING_NOTES.md`](PORTING_NOTES.md), [`KNOWN_DIFFERENCES.md`](KNOWN_DIFFERENCES.md)
- Build and validation: [`BUILDING.md`](BUILDING.md), [`renderer_contract_baseline` fixture](../reference/captures/renderer-contract-baseline/README.md)

## 55. Refactoring record: sprite mip cache extraction (2026-11-29)

Sprite mip-chain keying, shared cache ownership, synchronization, and LRU
eviction moved from
[`software_sprite_compositor.cpp`](../port/engine/core/render/software_sprite_compositor.cpp)
into [`software_sprite_mip_cache.h/.cpp`](../port/engine/core/render/software_sprite_mip_cache.h).
The compositor retains mip generation because it depends on the compositor's
source-format texel decoding; cache lookup occurs before each raster loop, and
sampling retains a local shared reference while rasterizing. The cache still
uses the same content and palette-epoch key fields and 8 MiB payload budget.

The Release compositor decreased from 1,900 to 1,785 lines. The internal module
keeps the existing static library and test executable boundaries; no public ABI,
test ordering, sampling arithmetic, or raster loops changed. The full Release
build succeeded and all 104 Release unit tests passed, with the existing
AVX2-only `cpu_renderer.crosscheck` skipped on this host.

The compositor benchmark was run immediately before and after the change on
the same host. Warm trilinear affine sampling measured 557.6 and 561.4 us/frame
respectively; output checksums were identical for all sampler and projective
fixtures. Other timings moved in both directions, so this extraction makes no
performance claim. It separates lifecycle and synchronization policy from
source decoding without adding allocations to the per-pixel sampling loop.

## 56. Refactoring record: enhanced sampling test extraction (2026-11-29)

The five contiguous mip and filter cases—palette-aware generation, trilinear,
anisotropic, EWA, and anisotropic quality budgets—moved unchanged from the
7,418-line `enhanced_renderer_selftest.cpp` into
[`enhanced_renderer_sampling_selftest.cpp`](../port/tools/validate/enhanced_renderer_sampling_selftest.cpp).
The existing runner calls one group entry point at the same position and keeps
the five case order unchanged. The main test source is now 5,740 lines; the
sampling module is 1,566 lines, including its group wrapper and includes.

Shared test-support ownership now also includes the render helpers and sampler
and texture-view builders used by multiple cases, the RAII statistics and scalar
oracle scopes, and render-stat comparison. No production source or test behavior
changed. Release renderer test group passed 5/5, including the serial performance
gate (157.9 seconds); the full Release Unit suite passed 104/104 with the
existing `cpu_renderer.crosscheck` skip. The extracted 1,535-line block was
compared against the prior committed file and matched exactly after newline
normalization.

## 57. Refactoring record: scene adapter test extraction (2026-11-29)

The resource, scene-frame contract, full-scene presentation, and projected-scene
adapter cases moved unchanged from the enhanced renderer selftest into
[`enhanced_renderer_scene_adapter_selftest.cpp`](../port/tools/validate/enhanced_renderer_scene_adapter_selftest.cpp).
The existing runner invokes the group at the same position and preserves the
four test order. Fallback counters and the target capture record moved into the
shared test-support module, which also owns the renderer harness.

The main test source decreased from 5,740 to 4,943 lines; the adapter module is
825 lines including its required renderer-contract headers. Release compilation
of the existing selftest target succeeded. These are test-organization changes
only; production renderer code and scene behavior are unchanged. The full Release
Unit suite passed 104/104, with the existing `cpu_renderer.crosscheck` skipped.
The 788-line extracted block matched the prior committed source after newline
normalization.

## 58. Refactoring record: scene transform and depth test extraction (2026-11-29)

The floating scene-transform/camera-input, depth projection numeric-limit, and
depth-reordered scene-material tests moved unchanged from the main enhanced
renderer test source into
[`enhanced_renderer_scene_depth_selftest.cpp`](../port/tools/validate/enhanced_renderer_scene_depth_selftest.cpp).
The original runner position and the three-case order are preserved. Their
shared renderer harness, fallback state, and guarded surfaces remain in the
existing test-support component.

The main test source decreased from 4,943 to 3,838 lines; the scene/depth module
is 1,133 lines including its wrapper and includes. Release compilation of the
existing selftest target succeeded. This is a test-organization change only;
the 1,103-line extracted body matched the prior committed source after newline
normalization. The full Release Unit suite passed 104/104; scalar/oracle checks
in `cpu_renderer.crosscheck` passed and its AVX2 checks were skipped because
AVX2 is unavailable on this host.

## 59. Refactoring record: scene frame contract adapter extraction (2026-11-29)

Per-frame descriptor, palette, target, scene-profile, material, and texture-view
assembly moved from `EnhancedRenderer` into
[`enhanced_scene_frame_contract.cpp`](../port/platform/enhanced_scene_frame_contract.cpp),
with its fixed-capacity `ContractStorage` defined in the matching header. The
renderer still owns the storage instance; this preserves all view pointers for
their existing frame lifetime. The adapter accepts the already validated
frame/world data, palette snapshot, output mode, and frame id, and has no
renderer singleton or rasterizer dependency.

The build call remains once per P2/P5 scene frame and performs no dynamic
allocation. Material fallback and enhanced-view eligibility bits retain their
prior rules. Existing scene-adapter integration tests exercise descriptor
metadata, target and palette lifetimes, texture slot mapping, and fallback
behavior. `enhanced_renderer.cpp` decreased from 7,769 to 7,656 lines. All four
focused renderer, parallel, geometry-quality, and water-command gates passed;
the documented Release build and Unit suite also passed, 104/104. Scalar/oracle
checks in `cpu_renderer.crosscheck` passed; its AVX2 checks were skipped because
AVX2 is unavailable on this host. The extraction does not change raster or
sampling loops, so no rendering performance claim is made.

## 60. Refactoring record: generated mip builder extraction (2026-11-29)

Mip-chain layout calculation and texel generation moved from
[`enhanced_renderer.cpp`](../port/platform/enhanced_renderer.cpp) into
[`enhanced_generated_mip_builder.cpp`](../port/platform/enhanced_generated_mip_builder.cpp).
The builder owns wrap-aware 2x2 reduction and the compatibility, display-RGB,
and linear-light component specializations. It receives the renderer's
`PaletteQuantizer` as an explicit read-only input. Cache identity, lookup,
pinning, eviction, whole-frame budget checks, and insertion remain in the
renderer and `GeneratedMipCache`.

The operation remains on cache misses only; no per-sample raster path or cache
lifetime changed. `enhanced_renderer.cpp` decreased from 7,656 to 7,527 lines.
The full Release Unit suite passed 104/104; scalar/oracle checks in
`cpu_renderer.crosscheck` passed and its AVX2 checks were skipped because AVX2
is unavailable on this host. The focused renderer, parallel, geometry-quality,
and water-command gates passed 4/4. The Release mip-cache benchmark completed
in all three color spaces with the expected 10 builds and 9 hits per mode:

| Color space | Payload | Cold frame | Warm p50 (MAD) | Palette-fade p50 (MAD) |
| --- | ---: | ---: | ---: | ---: |
| Compatibility | 655,350 B | 4.8245 ms | 2.9199 ms (0.0302 ms) | 4.5074 ms (0.1492 ms) |
| Display RGB | 655,350 B | 6.1154 ms | 3.7431 ms (0.1167 ms) | 5.5729 ms (0.3982 ms) |
| Linear light | 1,310,700 B | 4.7190 ms | 3.6496 ms (0.3771 ms) | 4.7980 ms (0.3733 ms) |

These are post-extraction measurements from this host, not a before/after
comparison, so they make no speedup claim.

