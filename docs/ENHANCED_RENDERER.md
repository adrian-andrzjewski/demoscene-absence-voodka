# Enhanced CPU Renderer

`VOODKA_REFERENCE.exe` defaults to the tiled enhanced renderer for every 3D
scene. `--renderer=exact` selects the existing exact scene rasterizers as an
explicit fidelity and recovery option. The shipped `VOODKA.exe` remains an
assembly-only exact build and does not link the C++ enhanced backend.
The enhanced default uses scale-2 supersampling; optional coverage, adaptive,
scale-4, and stateless FXAA modes are available only in the reference
executable. Their measured quality/performance gates are recorded in
[`SOFTWARE_ANTIALIASING_ARCHITECTURE.md`](SOFTWARE_ANTIALIASING_ARCHITECTURE.md).
Worker scheduling, multithread scaling data, and current full-playback route
evidence are recorded in
[`MULTITHREADING_PERFORMANCE.md`](MULTITHREADING_PERFORMANCE.md).

Audio-route note: historical playback runs below that specify
`--libxmp-audio` predate the 2026-11-28 audio cutover. That selector no longer
exists; the current Reference host uses the project-owned tracker shared with
the exact product. See [`AUDIO_ENGINE_IMPLEMENTATION.md`](AUDIO_ENGINE_IMPLEMENTATION.md).

P1, P3, P4, and P8 use the camera-space clipping and projection path by
default. Scene-aware transforms use the original integer/fixed-point route for
P1/P8 and the shared double Euler transform for P3/P4; the NASM scene code
continues to own visibility, painter order, other scene decisions, and exact
recovery. `--enhanced-transform=floating` or `legacy` forces one transform
across these camera-input scenes. `--enhanced-input=projected` selects the
earlier projected-triangle adapter for compatibility;
`--renderer=exact` selects the scene's exact path. P2/P5 use their shared
VR-world geometry adapter and retain Q15 scene transforms. P6/P7 are indexed 2D effects
and keep their scene-owned bump-map and water kernels. Logos, tunnel copies,
water pages, mirror bakes, sun overlays, palette changes, and outros keep their
existing ordered passes.

Build `VOODKA_REFERENCE.exe` with `port/build.ps1 -Config Release`, then run
the default enhanced path:

```powershell
.\port\build\Release\bin\Release\VOODKA_REFERENCE.exe
```

Use `--renderer=exact` to opt out, or set `--renderer=enhanced` explicitly.

| Option | Values | Default | Effect |
|---|---|---|---|
| `--renderer` | `exact`, `enhanced` | `enhanced` | Select the renderer in the reference executable. |
| `--enhanced-input` | `camera`, `projected` | `camera` | Select the camera-space clip/project contract or the previous projected input for P1/P3/P4/P8. P2/P5 and indexed scenes are unaffected. |
| `--enhanced-transform` | `scene-aware`, `floating`, `legacy` | `scene-aware` | Select the scene-aware policy, shared double-precision transform, or previous integer/fixed-point transform for camera-input P1/P3/P4/P8. The default uses legacy transforms for P1/P8 and floating transforms for P3/P4. `floating` or `legacy` explicitly forces that transform across those scenes. The option has no effect with `--enhanced-input=projected`; P2/P5 use their own transform path. |
| `--enhanced-scale` | `1` to `4` | `2` | Internal supersampling scale before palette-aware resolve. |
| `--enhanced-quality` | `adaptive`, `fixed` | `adaptive` | Enable or disable the enhanced renderer's frame-time controller. Adaptive mode can lower the raster scale to 1; `fixed` keeps the configured scale and AA mode. Requires `--renderer=enhanced`. |
| `--enhanced-depth` | `on`, `off` | `on` | Enable inverse-depth testing for opaque camera-space and world-space triangles; legacy projected input retains painter ordering. |
| `--enhanced-filter` | `nearest`, `bilinear` | `bilinear` | Select the inherited indexed texture filter. P1's authored material fixes sampling to nearest for legacy texel parity; P3's palette-index sum is always nearest-sampled. |
| `--enhanced-workers` | `0` to `8` | `0` | Total worker count; `0` selects up to eight available CPUs and `1` runs serially. |
| `--enhanced-color-space` | `compatibility`, `display`, `linear` | `display` | Select palette math for filtering and resolve. |
| `--enhanced-output` | `indexed`, `ordered-dither`, `rgba` | `indexed` | Select palette output, deterministic palette dithering, or enhanced-only truecolor output. |
| `--lighting-profile` | `camera-source-legacy-look-preview`, `camera-source-preview`, `camera-source-legacy-p1-preview`, `p2-daylight-preview`, `p5-camera-light-preview`, `disabled` | `camera-source-legacy-look-preview` | The default preserves P1, P5, and P8 palette-authored color while camera-source lighting applies to P2/P3/P4. `camera-source-preview` explicitly opts every supported 3D scene into the lit preview. `camera-source-legacy-p1-preview` retains the previous P1-only legacy look policy. Requires `--renderer=enhanced`; camera-source profiles select linear-light shading and RGBA output. Conflicting explicit output or color-space values are rejected. |
| `--lighting-gtao` | `off`, `low`, `high` | `off` | Opt into half-resolution GTAO for the camera-source lighting profile (`low`: 16 samples, `high`: 32). Requires `--renderer=enhanced`, a lit profile, scale 1, fixed quality, depth on, and no AA. Exact/classic output is unchanged. Current full-scene P1 runs do not meet the 16.67 ms p99 target; keep it off for deadline-sensitive playback. |
| `--lighting-gtao-radius-meters` | `0.01` to `100` | `0.25` m | Override GTAO's view-space radius for scene-scale tuning; valid only with `--lighting-gtao=low|high`. The validated profile contract adjusts depth bias below the chosen radius. |
| `--lighting-pair-mode` | `paired`, `scalar` | `paired` | Reference benchmark control for the capability-gated paired GGX raster path. `scalar` disables only paired GGX batches for same-executable comparisons; it does not change lighting inputs or quality settings. Not present in the shipped renderer. |
| `--aa` | `none`, `coverage4`, `adaptive`, `ssaa2`, `ssaa4` | inherited scale (default `2`) | Select no AA, four-sample coverage, bounded adaptive refinement, or scale-2/scale-4 supersampling. If omitted, `--enhanced-scale` retains its `1` to `4` behavior. |
| `--aa-budget` | `262144` to `16777216` | `262144` for adaptive | Bound adaptive refinement work; valid only with `--aa=adaptive`. |
| `--post-aa` | `none`, `fxaa` | `none` | Apply the stateless FXAA-style truecolor post-filter. FXAA selects RGBA output; a conflicting explicit non-RGBA output is rejected. |

Trilinear, anisotropic, and EWA remain opt-in per-material sampler filters;
they have no global default or command-line preset. `display` and `linear`
select normalized VGA display RGB and linear-light filtering. C/C++ callers
that leave `color_space` at zero retain compatibility behavior. Exact mode
bypasses enhanced rendering options. When `--aa` is explicit, any supplied
`--enhanced-scale` must match the selected mode: scale 1 for `none`,
`coverage4`, and `adaptive`, or scale 2/4 for the corresponding SSAA mode.

The Reference host enables the quality controller by default when the initial
raster scale is above 1. It observes 16-rendered-frame P95 windows against a
60 Hz target, lowers quality after one window above 110% of that target, and
requires eight windows below a scale-adjusted recovery threshold before
restoring the configured raster scale. Its current runtime action is coarse:
it disables the AA mode and moves directly to raster scale 1. At scale 1 there
is no lower runtime tier. Pass `--enhanced-quality=fixed` to keep the selected
scale and AA mode throughout the run. `--renderer=exact` does not use this
controller. This frame-time setting is separate from `--aa=adaptive`, which
controls bounded sample refinement. Adaptive quality is a frame-time
guardrail, not a frame-rate guarantee; see the full P2 live measurements in
[`LIGHTING_AND_SHADOWS_ARCHITECTURE.md`](LIGHTING_AND_SHADOWS_ARCHITECTURE.md#1231-l15-camera-source-default-adaptive-quality-and-full-release-validation-2026-12-01).

### P2 daylight preview profile

The production P2 scene can opt in to a deliberately art-directed lighting
preview in `VOODKA_REFERENCE.exe`:

```powershell
.\port\build\Release\bin\Release\VOODKA_REFERENCE.exe `
  --renderer=enhanced --scene swiatynia-city `
  --lighting-profile=p2-daylight-preview
```

The profile selects the linear-light path and RGBA output. It assigns a
dielectric metallic-roughness material to P2 world texture slots 1–4
(roughness 0.76, IOR 1.5), cool ambient fill, and a warm dynamic point source
at the active frame camera position. The current world profile uses 2 W/m²
ambient irradiance, 1,048,576 W/sr point intensity, a 1 m attenuation radius,
and a smooth range equal to the camera far plane (16,384 m under the current P2
depth policy). A matched-trace calibration found 4 and 32 W/sr produced a
negligible endpoint response, while 8,388,608 W/sr over-brightened
the cave. The selected value lowered RGB MAE at both `0x0900` and `0x0B3F`;
see [the calibration record](LIGHTING_AND_SHADOWS_ARCHITECTURE.md#12201-p2-camera-light-intensity-calibration-and-live-playback-2026-12-04).
A current eight-worker live run reached `0x0B3F`, matched exact-control
presentation/audio endpoints, and had zero fallbacks or audio underruns; its
new-renderer p99 was 19.965 ms, above the 16.667 ms target. The earlier
three-repeat bounded benchmark at 4 W/sr measured median QPC p50/p95/p99
intervals of 10.994/12.233/15.306 ms and does not qualify the current value.
Visual sign-off and cross-CPU performance qualification remain open. The light follows camera
translation; the current camera contract has no orientation basis, so the
emitter is omnidirectional. Shadows are disabled for this light: an opaque
visible receiver's path to a camera-coincident point source is the same
unoccluded segment used by camera visibility, making a BVH shadow query
redundant. Slot 0 water and slot 5's historical
normal-derived environment lookup remain unlit, as do later slots. These are
preview inputs, not reconstructed 1996 scene-authored radiometry or an approved
final P2 look. The P2-specific profile selector is opt-in. Enhanced mode's
default `camera-source-legacy-look-preview` activates this P2 world adapter at
P2 scene entry while preserving P1, P5, and P8's palette looks. The assembly-only `VOODKA.exe`
and `--renderer=exact` do not activate camera-source lighting.

Reproduce the bounded P2 captures and worker-count determinism check with:

```powershell
.\port\tools\validate\p2_lighting_profile_capture.ps1
```

To exercise the unified camera-source profile explicitly across one, four, and
automatically selected workers, use:

```powershell
& .\port\tools\validate\p2_lighting_profile_capture.ps1 `
  -Scene P2 -LightingProfile camera-source-preview `
  -WorkerCounts @(1, 4, 0) `
  -OutputDirectory .\port\build\p2-camera-source-deterministic
```

The harness checks that all three runs select `camera-source-preview`, render
the same CPU RGBA and indexed frame streams, and report no renderer fallbacks
or audio underruns. `0` selects the host's default enhanced-renderer worker
policy. The fixed input and the latest measured hashes are recorded in [the
lighting and shadow architecture, §12.34](LIGHTING_AND_SHADOWS_ARCHITECTURE.md#1234-l15-deterministic-camera-source-capture-across-scenes).

Run the three-repeat per-worker frame-time sweep with:

```powershell
.\port\tools\validate\p2_lighting_profile_benchmark.ps1
```

Both scripts use the checked-in P2 timeline fixture and write results under
the ignored `port/build/` tree. The benchmark records QPC presentation
intervals, renderer stage sums, audio underruns, effective worker counts, and
CPU identity. Both scripts record executable and input-fixture SHA-256 values.
Aggregate material-worker CPU time is reported separately from frame wall time.

Validate the complete P2 scene with live pacing and audio using:

```powershell
.\port\tools\validate\p2_lighting_live_scene.ps1 `
  -OutputDirectory .\port\build\Release\p2-lighting-live-run-1 `
  -Workers 4
```

This live capture checks the camera-light profile, full P2 ModPos window,
renderer fallback counters, audio underruns, monotone timeline data, and
per-presentation timing. Its summary reports overall presentation intervals
and separate percentiles for intervals whose renderer-frame ID advanced and
intervals with no new renderer statistics. This helps locate tails in the
software render or compatibility-presentation path; it does not identify a
physical display or audio completion timestamp. Its frame stream is not a
deterministic replay or an endpoint-audible sync oracle. The repeated P2
timing, capture results, and open quality gates are recorded in [the lighting
and shadow architecture, §12.19](LIGHTING_AND_SHADOWS_ARCHITECTURE.md#1219-l15-full-p2-camera-light-playback-with-audio)
and [§12.35](LIGHTING_AND_SHADOWS_ARCHITECTURE.md#1235-l15-current-build-full-scene-playback-and-timing-attribution).

### P5 camera-light preview profile

The enhanced P5 scene can opt in to an independently tuned camera-point-light
preview:

```powershell
.\port\build\Release\bin\Release\VOODKA_REFERENCE.exe `
  --renderer=enhanced --scene torus-village `
  --lighting-profile=p5-camera-light-preview
```

The omnidirectional point source tracks the P5 camera position every frame.
The current scene-scaled preview uses 8,388,608 W/sr warm point intensity,
2 W/m² cool ambient irradiance, a smooth range equal to the camera far plane
(16,384 m under the current VR-world depth policy), and a 1 m attenuation
radius. The larger P5 intensity compensates for its world-space distances
under inverse-square attenuation; it is an art-directed preview value, not
recovered scene radiometry. Dielectric
metallic-roughness materials (roughness 0.76, IOR 1.5) apply to world texture
slots 1–3; the specialized slot-0 water and later slots remain unlit. P5 has
no camera orientation in the current camera contract, so this is a point light
at the camera position, not a camera-facing spotlight. Its shadow queries are
disabled because the light and eye are coincident. The torus, mirror bake,
water, ripple, and palette passes keep their existing scene order. The P5-
specific profile selector is opt-in; enhanced mode's unified camera-source
default uses the same P5 adapter. This does not change `VOODKA.exe` or
`--renderer=exact`. Current captures and measurements are recorded in [the
lighting and shadow architecture, §12.25](LIGHTING_AND_SHADOWS_ARCHITECTURE.md#1225-l15-camera-source-default-two-sided-shading-and-world-scale-tuning).

Capture and benchmark the bounded P5 lighting replay with:

```powershell
.\port\tools\validate\p2_lighting_profile_capture.ps1 -Scene P5
.\port\tools\validate\p2_lighting_profile_benchmark.ps1 -Scene P5 `
  -Workers 4 -Repetitions 2
```

To run the same cross-worker determinism check with the unified profile, pass
`-LightingProfile camera-source-preview -WorkerCounts @(1, 4, 0)` to the
capture script. The P2 and P5 visual samples and their frame hashes are listed
in [§12.34](LIGHTING_AND_SHADOWS_ARCHITECTURE.md#1234-l15-deterministic-camera-source-capture-across-scenes).

The shared scripts use the checked-in P5 timeline fixture and save outputs
under the ignored `port/build/` tree. They validate the lighting profile,
fallbacks, audio underruns, and worker-count output consistency. Diagnostic
RGBA images are captured from the CPU render target before D3D upload; the
host's D3D readback is not a valid CPU-render image oracle. The current
worker-matrix captures, bounded benchmarks, and full live exact-control check
are recorded in [the lighting and shadow architecture, §12.25](LIGHTING_AND_SHADOWS_ARCHITECTURE.md#1225-l15-camera-source-default-two-sided-shading-and-world-scale-tuning).
Repeated full-live P5 timings and exact-route attribution are recorded in
[§12.27](LIGHTING_AND_SHADOWS_ARCHITECTURE.md#1227-l15-repeated-p5-timing-and-exact-route-attribution-2026-12-01).

Validate the complete P5 scene with live pacing and WASAPI audio using:

```powershell
.\port\tools\validate\p2_lighting_live_scene.ps1 `
  -Scene P5 -OutputDirectory .\port\build\Release\p5-lighting-live `
  -Workers 4
```

The same harness accepts `-Scene P2` and `-Scene P5`; `-DisableLighting`
explicitly selects `--lighting-profile=disabled` and records a matched
unlit enhanced-renderer baseline, even though camera-source lighting is now
the default. It verifies the full ModPos
window, renderer route/fallback counters, nonzero shaded samples, audio
underruns, and monotone frame/QPC/audio timeline. Full P5 playback can exceed
120 seconds, so the harness allows up to 180 seconds by default. This is a
scene-run validation, not endpoint-audible synchronization certification.

### Unified camera-source preview profile

Use the same opt-in profile for every 3D mesh scene:

```powershell
.\port\build\Release\bin\Release\VOODKA_REFERENCE.exe `
  --renderer=enhanced --scene oko-szklo `
  --lighting-profile=camera-source-preview
```

The profile dispatches P1/P3/P4/P8 camera-space triangles through a linear-HDR
metallic-roughness resolve with a camera-coincident point source and ambient
fill. P3 submits transformed smooth per-vertex shading normals; P1/P4/P8 use
flat geometric face normals. Those legacy camera inputs have no calibrated
metric scale, so the preview uses the named conversion of 1,000 source units
per meter. Its current art-directed camera source uses 4 W/sr intensity, a
2 W/m² ambient fill, a smooth range equal to the camera far plane (262.144 m
with the current depth policy), and a 1 m source radius; surfaces use
dielectric metallic-roughness materials (roughness 0.76, IOR 1.5) and ACES
fitted tone mapping. These SI values are preview controls, not recovered
radiometry. P2/P5 dispatch through their existing world-space adapters with
scene-specific camera-following lights: P2 uses 1,048,576 W/sr and P5 uses
8,388,608 W/sr; both use 2 W/m² ambient, 1 m source radius, and a range equal
to the world camera far plane. Camera-space scenes use
the camera origin for both the view position and the point emitter; world-space
scenes take the emitter position from the current frame camera coordinates.
Ambient irradiance remains a fill term alongside the camera point source. All
six 3D scenes disable redundant opaque shadow queries for the camera-coincident
source. The point emitters are omnidirectional because the scene camera ABI has
no orientation basis. This is a visual preview, not recovered 1996 radiometry or
an approved final look. It is the default when the enhanced renderer is
selected; pass `--lighting-profile=disabled` to retain unlit enhanced output.
Exact mode, `VOODKA.exe`, and the ordered P6/P7 indexed effects are unchanged.
P6/P7 do not have mesh surfaces to shade with this profile.

Run the full live-paced profile check for any supported 3D scene with:

```powershell
.\port\tools\validate\camera_source_live_scene.ps1 `
  -Scene P5 `
  -OutputDirectory .\port\build\camera-source-live\P5 `
  -Workers 4
```

The harness accepts P1, P2, P3, P4, P5, and P8, records audio and per-present
renderer metadata, and writes four terminal CPU RGBA frames plus a JSON
summary. It counts only renderer frame-ID advances because compatibility
presentations can retain the previous enhanced statistics. P1-P5 reached
their pinned presentation endpoints in the 2026-12-01 live runs. The current
P8 profile and a same-host current exact Reference control both presented
through ModPos `0x2706`, with both audio timelines reaching `0x2709` and zero
audio underruns. This matches the current Reference exact playback, while
remaining short of the historical pinned P8 presentation endpoint `0x2708`.
The pinned capture used libxmp audio; current Reference exact uses the
project-owned MOD tracker, so the historical difference remains unresolved.
To run that paired check, add `-CompareExactControl` to the P8 invocation. It
does not establish endpoint-audible synchronization. Per-scene evidence,
hashes, and remaining gates are in
[`LIGHTING_AND_SHADOWS_ARCHITECTURE.md`](LIGHTING_AND_SHADOWS_ARCHITECTURE.md#122-l15-full-live-camera-source-playback-validation-2026-12-01).
Post-normal P1/P3/P4/P8 playback checks and the QPC timestamp-precision
validator correction are recorded in
[`LIGHTING_AND_SHADOWS_ARCHITECTURE.md`](LIGHTING_AND_SHADOWS_ARCHITECTURE.md#1226-l15-post-normal-p1p3p4p8-full-playback-validation-2026-12-01).

## Per-scene backend and fallback capabilities

| Scene | Geometry/effect path in the reference executable | Material behavior | Lighting/shadow profile | Failure behavior |
|---|---|---|---|
| [P1, oko + szklo](../port/demo/voodka/scenes/p1/eye_glass_scene.asm) | Camera triangles use shared clipping/projection and tiled rasterization. The scene-aware transform uses the classic integer projection for P1 during selected-scene and full-demo playback; `--enhanced-transform=floating` opts into the shared double transform. Face sort, culling, logo, and palette timing remain scene-owned. | Texture is 256x200; V2 UVs come from `attr0` (authored 8.8 promoted to double); the scene-authored sampler uses nearest filtering and palette-aware resolve. | The default `camera-source-legacy-look-preview` keeps P1's authored palette response and exact red/blue glass spans without a second HDR lighting/tone-map pass. Explicit `camera-source-preview` selects the prior flat-normal camera-point PBR preview. | If adapter setup fails, P1 uses `vk_tm_face`. Later collection or bounded-storage failure replays copied triangles through the scene's exact callback into the untouched indexed target. |
| [P2, swiatynia city](../port/demo/voodka/scenes/p2/temple_city_scene.asm) | Native enhanced VR-world geometry. Uses conservative exact tile rejection; scene water, picture, and palette passes retain their scheduled order. | World adapter uses configured filter, output, and depth policy. | The default profile activates camera-source lighting at P2 entry and submits PBR materials for world texture slots 1–4, cool ambient fill, and a dynamic camera-position point light. `p2-daylight-preview` remains selectable. Opaque on-axis shadow queries are disabled as redundant with camera visibility. Water and legacy environment slots remain unlit; `disabled` retains historical palette shading. | Setup failure keeps the exact route. Later preparation/bin failure replays exact-eligible faces once in painter order before committing any enhanced pixels. |
| [P3, tunel + wygibasy](../port/demo/voodka/scenes/p3/tunnel_wiggles_scene.asm) | Double camera triangles use common clipping/projection by default. Original transform, tunnel lookup, rolling-screen copy, sorting, and culling remain for scene decisions and recovery. `--enhanced-transform=legacy` keeps the old transform; `projected` selects the prior input route. | `attr1` feeds the 256x152 `map`; `attr0` feeds the 256x200 `lgmap`; V3 carries both double UV lanes and camera-space shading normals. The exact face swaps the packed 8.8 U/V words before building the row-major texel index `V * 256 + U`; enhanced sampling uses the original U/V lanes without transposition. Raw 8-bit indices are summed modulo 256. Both channels use nearest sampling so filtering cannot change index arithmetic. | The default profile activates camera-source lighting at P3 entry, adding a perspective-correct specular response over the completed indexed screen-roll frame using smooth vertex normals. The current P3 Reference profile is 32 W/sr ([§12.128](LIGHTING_AND_SHADOWS_ARCHITECTURE.md#12128-p3-camera-light-intensity-sweep-and-selected-profile-2026-12-03)). It preserves the exact frame's palette-resolved base and does not feed lighting back into the next indexed roll. `--lighting-profile=disabled` retains the original indexed palette path. | Setup failure keeps P3's exact dual-map face routine. Later failure replays immutable command copies through its worker-scratch exact callback. |
| [P4, processorek Nevosolek](../port/demo/voodka/scenes/p4/processor_showcase_scene.asm) | Double camera triangles use common clipping/projection by default. The shared transform uses the source `ENGINE.ASM`/P4 `prep_rot1/2` coefficient sign; original mesh preparation, depth sort, visibility, logo, and outro still run. `legacy` and `projected` preserve the earlier routes. | Four material selectors describe one 256x172 texture and three 256x200 textures. V2 UVs use `attr0`; normal-derived UVs can be double; each material applies its face palette-index offset. | The default profile activates camera-source lighting at P4 entry, using flat geometric normals on the resolved surface; historical normal-derived environment lookups remain scene effects. `disabled` restores unlit output. | Setup failure uses the active exact P4 rasterizer. Later failure reconstructs its bounded draw record and replays commands through the exact callback. |
| [P5, torus ustep village](../port/demo/voodka/scenes/p5/torus_village_scene.asm) | Native enhanced VR-world geometry. Uses conservative exact tile rejection. The torus, mirror bake, water polygon, ripple update, and palette passes retain scene order. | World adapter uses configured filter, output, and depth policy. | The default `camera-source-legacy-look-preview` preserves the authored palette response on P5's mesh, water, and mirror passes. `camera-source-preview` and `p5-camera-light-preview` explicitly opt into the camera-point PBR profile on world texture slots 1–3; the camera-coincident point shadow query stays disabled. | Setup failure keeps the exact route. Later preparation/bin failure replays exact-eligible faces once in painter order before committing any enhanced pixels. |
| [P6, gratki](../port/demo/voodka/scenes/p6/bump_mapped_face_scene.asm) | Indexed bump-map effect; it has no 3D geometry. | Scene-owned lookup, index banks, and palette timing remain unchanged. | Indexed effect; no BRDF, light, or shadow pass. | Indexed compatibility presentation keeps the completed indexed frame if conversion or RGBA output is unavailable. |
| [P7, gratki + woda](../port/demo/voodka/scenes/p7/water_ripple_scene.asm) | Indexed phase mixer and ripple renderer; it has no 3D geometry. | Scene-owned source sampling, page swap, palette phases, and frame order remain unchanged. | Indexed effect; water shading and ripple passes remain scene-owned. | Indexed compatibility presentation keeps the completed indexed frame if conversion or RGBA output is unavailable. |
| [P8, nad czerwonym lampa](../port/demo/voodka/scenes/p8/red_lamp_scene.asm) | Camera triangles use common clipping/projection. The scene-aware transform defaults to the legacy integer projection, which better preserves the classic ring alignment; explicit `floating` restores the shared double transform. Original transforms, painter sort, environment lookup, sun, flashes, and outro still run. | Two material selectors describe 256x172 and 256x200 textures. V2 UVs use `attr0`; authored 8.8 values promote to double and normal-derived UVs can be double; each material applies its face palette-index offset. | The default `camera-source-legacy-look-preview` preserves the authored gray-metal palette response; matched current-source trace samples at `0x240C` and `0x2600` reduced RGB MAE from 13.17/13.73 to 8.70/9.29 against exact. `camera-source-preview` explicitly enables neutral-fill camera-point lighting; legacy environment and sun overlays remain ordered scene effects. | Setup failure uses P8's exact face rasterizer. Later failure replays worker-scratch copies through the exact callback. |

P3's exact face mapper swaps each packed 8.8 U/V word and then builds the
row-major byte address `V * 256 + U`. The enhanced texture sampler receives the
original U/V lanes and must not transpose them; the material profile routes
`attr1` to `map` and `attr0` to `lgmap`, then adds the raw palette indices
modulo 256. Camera-source presentation uses the completed indexed frame as its
base for both geometry and background pixels. It adds only the current
per-pixel lighting response, resolves in linear light, and keeps that response
out of the index written back to the rolling target. The selected ModPos
`0x0C37` exact-aligned comparison and remaining review gates are recorded in
[`LIGHTING_AND_SHADOWS_ARCHITECTURE.md` §12.90](LIGHTING_AND_SHADOWS_ARCHITECTURE.md#1290-p3-authoritative-indexed-base-lighting-composition-2026-12-02).
The CLI's `--enhanced-input=projected` option selects the projected path
explicitly.

P3's Reference renderer integrates palette-recolorable lighting responses into
the 32-slot indexed screen-roll history. Each copied row retains its source
segment, logical ring slot, and destination span; zero remains transparent, and
the renderer resolves retained responses through the current palette. The
history is enabled for 320x200 RGBA8 single-sample scale-1 tiled output when
the frame storage budget permits it. Unsupported settings or memory pressure
disable history while keeping camera-source lighting active. The exact product
uses no-op providers. A full live capture reached ModPos `0x0D3E` with zero
fallbacks and audio underruns; selected tail frames show the moving tunnel-eye
geometry. Broader art and palette-phase approval remain open. Implementation
and current evidence are recorded in
[`LIGHTING_AND_SHADOWS_ARCHITECTURE.md` §12.80](LIGHTING_AND_SHADOWS_ARCHITECTURE.md#1280-p3-camera-source-screen-roll-lighting-history-integration-2026-12-02).

**Current P3 validation:** The late-phase black output at ModPos `0x0D2E` was
caused by loss of the indexed source frame when a uniform palette invalidated
the camera-source frame. The renderer now snapshots and restores the current
indexed image; a regression test changes from uniform back to nonuniform
palette without redrawing and verifies both indexed and RGBA output. A fresh
P3 replay with a forced nonuniform transition at `0x0D2E` preserved the exact
indexed-frame hash and produced a visible CPU RGBA image. The selected
1280×800 exact and camera-source D3D readbacks were byte-identical, and the
replay harness confirmed that result (SHA-256
`e1c6a226d697e90e923794a52380b524bb80cc36e9fdb59dd14309e2206a208c`). Full
replays at `0x0C02`, `0x0C1E`, `0x0C37`, and `0x0D20` show mean maximum RGB
errors below `0.16/255`, with no pixels above `16/255`; the natural white
palette at `0x0D3E` is solid white and matches exact output. Full-phase review,
scene-art approval, historical comparison, endpoint-audible synchronization,
and representative-CPU performance remain open. See
[`LIGHTING_AND_SHADOWS_ARCHITECTURE.md` §§12.97–12.99](LIGHTING_AND_SHADOWS_ARCHITECTURE.md#1297-p3-uniform-palette-transition-frame-preservation-2026-12-02).

The P3 mapping correction and current visual checkpoint through ModPos
`0x0D10`, plus the corrected-build live endpoint evidence, are recorded in
[`LIGHTING_AND_SHADOWS_ARCHITECTURE.md`, §12.43](LIGHTING_AND_SHADOWS_ARCHITECTURE.md#1243-l15-p3-sampler-correction-and-current-build-lit-review-2026-12-01).
The full camera-source playback reached `0x0D3E` with matching exact-control
metadata/audio endpoints and no fallback or audio underrun. Full event-trace
alignment first exposed a late-palette mismatch at the P3 fade. The current
camera-source path handles the reproduced uniform-white palette transition by
mapping the indexed surface to its sole RGB color; event-aligned P3/P4/P8
captures resolve to the same RGB image as exact control. Nonuniform late-palette
changes replay immutable commands through their scene-specific exact callbacks.
P1's direct indexed side bands are also submitted as ordered bounded spans; the
forced `0x0200` transition now matches the exact index hash on the clean Release
build. P3 forced-transition parity and broader nonuniform full-scene parity
remain open. The P1/P3/P4/P8 callback adapters use the Windows x64 register
calling convention and preserve nonvolatile registers used by their assembly
rasterizers. The selected P3/P4 natural white-flash D3D readbacks match their
exact-route controls; see
[`LIGHTING_AND_SHADOWS_ARCHITECTURE.md` section 12.84](LIGHTING_AND_SHADOWS_ARCHITECTURE.md#1284-p3p4-natural-white-palette-flash-readback-and-exact-parity-2026-12-02).
Full P8 live paired playback passed after this correction. Broader
nonuniform palette equivalence, scene-art approval, and repeated timing sweeps
remain open. Uniform-palette results are in §12.46; the implementation and
callback ABI validation are in
[`LIGHTING_AND_SHADOWS_ARCHITECTURE.md` §12.47](LIGHTING_AND_SHADOWS_ARCHITECTURE.md#1247-l15-scene-specific-palette-replay-callback-abi-correction-2026-12-02).
§12.45 retains the original defect investigation. The production P1/P3/P4/P8
callback adapters now each byte-match direct calls to their production raster
kernels on guarded fixtures; the isolated test and its remaining limits are in
[`LIGHTING_AND_SHADOWS_ARCHITECTURE.md` §12.57](LIGHTING_AND_SHADOWS_ARCHITECTURE.md#1257-l15-all-scene-exact-callback-raster-output-parity-2026-12-01).
This single-triangle parity evidence does not close broader forced-nonuniform
palette equivalence or scene-art review. The targeted P1 direct-band transition
result is documented in
[`LIGHTING_AND_SHADOWS_ARCHITECTURE.md` §12.67](LIGHTING_AND_SHADOWS_ARCHITECTURE.md#1267-p1-direct-indexed-band-replay-for-forced-palette-transition-2026-12-02).

P1/P4/P8 camera input uses the V2 triangle contract with double camera XYZ and
double UV lanes. P3 uses V3, which appends three camera-space normal components
per vertex. The versioned scene-transform V2 request computes those normals
with the same object-then-camera rotation as positions while preserving P3's
existing normal-derived UV convention. In the default `floating` mode, a shared
batch helper builds the current scene's 1024-unit Euler matrices with double
coefficients and transforms signed 16-bit model positions before applying the
scene translation. The scene still computes its original integer transformed
and projected records for culling, ordering, other scene logic, and exact
fallback, so the enhanced path currently adds floating work alongside legacy
work. Euler input remains integer 1/1024-turn units and source vertices remain
int16; authored UV lanes are promoted from 8.8 without adding source detail.
P4/P8 normal-derived UV paths can be computed from source normals in double.

The P3 V3 normal lane is perspective-correctly interpolated and normalized at
the lighting sample. Invalid/zero normals fall back to the geometric face
normal, and valid normals are kept in the geometric face hemisphere. This
changes only the enhanced P3 lighting input; exact texture addressing and
palette-index arithmetic remain unchanged. The V2 transform and V3 triangle
layouts are checked by renderer contract tests; see
[`LIGHTING_AND_SHADOWS_ARCHITECTURE.md` Â§12.44](LIGHTING_AND_SHADOWS_ARCHITECTURE.md#1244-l15-p3-smooth-normal-input-and-current-build-capture-2026-12-01).

Each per-frame camera profile maps the scene's depth convention into positive
view depth. The shared double-precision clipper applies near, far, left,
right, top, and bottom planes before projection to the 1/256-pixel raster grid.
Raster setup carries reciprocal depth and UV-over-depth planes so texture
coordinates are perspective-correct. The current scene profiles use near depth
1 and far depth 262144. `--enhanced-transform=legacy` retains the older
integer/fixed-point transforms but still submits camera triangles. The separate
`--enhanced-input=projected` mode retains integer screen XY and affine
interpolation.

The shared floating Euler helper now uses the source matrix convention for all
P1/P3/P4/P8 scenes. In particular, the coefficient from source Z to camera Y
is `cx*sy*sz - sx*cz` in both the shared DOS `ENGINE.ASM` and P4's
`prep_rot1/2`; the earlier floating helper used the opposite sign for P1/P3/P8
and selected the source sign only for P4. That reversed the source-Z
contribution to camera Y in active poses, visibly distorting P1's projected
head. The self-test now checks the source sign for all four scenes.
After the correction, enhanced P1 captures at ModPos `0x100` and `0x200` show
the broad head/eye silhouettes again rather than the collapsed/thin shape seen
before the fix. At `0x300`, the geometry orientation is broadly aligned, but
the logo differs (`SZUDI` exact versus `WARLOCK` enhanced); the compared
captures share ModPos and presentation index but are 10 VBL frames apart. The
recording route replays ModPos rather than VBL, so exact overlay-phase pairing
remains open and these images do not establish full scene or DOS visual parity.

The separate P4 floating/legacy checkpoint (ModPos `0x1000`, VBL 918) has 565
input triangles on both paths and clips 179; raster primitive counts are 420
and 427. At sampled active vertices at P4 entry, corrected double camera
positions were within 2.966 source units of the retained integer positions.
This validates those checkpoints, not full DOS visual parity or whole-timeline
approval.

These four camera-input scenes still disable per-pixel depth testing and keep
their painter submission order; reciprocal depth currently supports UV
recovery, not occlusion. `--enhanced-input=projected` retains the prior affine
screen-space path and integer XY input. The P2/P5 world adapter keeps its own
perspective correction, clipping, depth policy, and exact-eligibility bit.
Enhanced pixels remain in private staging until resource
and tile-bin preflight plus rasterization succeed; exact callbacks write into
the original target if those steps fail. The reference renderer caps owned
frame storage at 96 MiB, commands at 131,072, prepared primitives at 262,144,
tile references at 8,388,608, and generated mips at 8 MiB. Caller-owned
textures, targets, and worker stacks are outside that budget. If worker startup
fails, rendering remains enhanced and uses the serial tile path.

For P2/P5, the rasterizer classifies each triangle against the tile's candidate
sample rectangle using the same fixed-point edge equations and top-left rule as
per-sample coverage. It skips a tile reference only when an edge proves every
candidate sample lies outside. Intersecting, inside, and invalid classifications
retain the ordinary sample loop, so the shortcut never changes coverage,
interpolation, depth, or submission order. This exact rejection is enabled by
default only while the P2/P5 camera-space frame contract is active. P1/P3/P4/P8
do not use this shortcut in camera or projected input mode. Reference-only benchmark
controls `--geometry-coarse-tile-reject` and
`--geometry-no-coarse-tile-reject` force the policy on or off for measurement;
`--geometry-tile-profile` separately enables work counters. The measured P2/P5
gains and parity limits are recorded in
[`GEOMETRY_PROCESSING_BASELINE.md`](GEOMETRY_PROCESSING_BASELINE.md).

## Validation status

`enhanced_renderer.unit` exercises projected compatibility sampling, camera
projection and clipping (including custom near/far/side profiles), perspective
UV setup, the floating scene transform and fractional output, the source matrix
sign across P1/P3/P4/P8, double camera V2 submission, P3's dual-map index
addition, per-scene exact fallback callbacks, coverage, filtering, palette
output, bounded storage, and worker consistency.
Legacy, affine, depth-tested, and projective sprite integration cases are
implemented in `enhanced_renderer_sprite_selftest.cpp`; they share the same
test executable and `enhanced_renderer.unit` ordering. Common guarded surfaces,
palette fixtures, and triangle setup live in
`enhanced_renderer_test_support.h/.cpp`.
The mip-generation, trilinear, anisotropic, EWA, and quality-budget cases live in
`enhanced_renderer_sampling_selftest.cpp`; the ordered runner invokes them as
one group without changing their internal order. Shared rendering harnesses,
sampler/view constructors, fallback state, and scoped statistics/oracle controls
are owned by the test-support module.
Resource, frame-contract, presentation, and projected-scene adapter cases are
grouped in `enhanced_renderer_scene_adapter_selftest.cpp`, using the shared
fallback recorder from test support.
Floating camera transforms, numeric clipping limits, and reordered depth
materials are grouped in `enhanced_renderer_scene_depth_selftest.cpp`.
After the matrix-sign correction, Release rebuilt successfully and
`enhanced_renderer.unit` plus the default P1/P3/P4/P8 scene smokes passed 5/5.
An earlier 6/6 run also passed `render.exact_opt_out`; direct
P1/P3/P4/P8 launches with `--enhanced-transform=legacy` exited successfully
during floating-transform validation.
The eight `render.enhanced_pN_scene` CTests run without renderer or quality
overrides; `render.exact_opt_out` checks that explicit exact rendering still
starts. The P1-through-P8 launches all completed in the validated run, and a
direct default P1 launch confirmed the enhanced-default and six-scene geometry
startup messages in `voodka.log`. The eight scene smoke tests and direct
P1-through-P8 launches completed before the matrix-sign correction. Three
full enhanced-default timeline runs were completed
before the P1 matrix-sign fix on 2026-11-22 with
`VOODKA_REFERENCE.exe --renderer=enhanced --libxmp-audio`: one with raw frame
recording and two without it (one collected renderer timing). All three reached
ModPos `9992` (order 39, row 8) and exited normally. Startup reported
`input=camera transform=floating`; the active 3D scenes were P1/P2/P3/P4/P5/P8,
while P6/P7 remained their intended indexed 2D effects. The profiled run logged
10,322 geometry presentations, 7,290 compatibility presentations, and zero
enhanced-renderer fallbacks. P4's scene-submit counter was nonzero on 1,746
frames (VBL 6164–7912), confirming that P4 ran in the natural sequence.
Representative recorded frames from P1/P2/P3/P4/P5/P8 were inspected, but that
spot review missed the P1 distortion later found in paired checkpoints. It was
not sufficient evidence to approve every scene's projection.

That pre-fix profile CSV contains 17,612 presentation rows. Presentation
intervals were p50 14.28 ms, p95 15.09 ms, and p99 26.02 ms. Its 425.7 ms maximum is not a
renderer frame time: at the P3 handoff, `prepare_twist` deliberately performs
32 animation-history iterations, each with `WaitVbl`, before the next scene
frame is presented. The P4 outro also holds a still image between its
music-timed palette flashes. Those legacy scene waits remain visible as gaps in
a per-presentation CSV; changing them would alter the authored timing. The
profile did not establish hardware-independent frame-time claims. A later
post-fix full run is recorded below. Synchronized P2/P5 capture evidence and
its timing limits are recorded in
[`RENDERER_ARCHITECTURE.md`](RENDERER_ARCHITECTURE.md#p6-bounded-frame-storage-and-exact-fallback).

After the matrix-sign fix, a profiled full run started with
`input=camera transform=floating`, was paused by a Space event at ModPos `0x3`,
then resumed and completed all eight scenes through ModPos `9992` (order 39,
row 8). It exited normally with 8,605 enhanced geometry presentations, 8,735
compatibility presentations, and zero enhanced-renderer fallbacks.
P1/P2/P3/P4/P5/P8 used geometry; P6/P7 retained their intended indexed 2D
effects. P4's enhanced
scene-submit counter was nonzero during its natural sequence segment. The
profile CSV has 17,340 presentation rows. This verifies full-timeline routing
after the fix, not whole-timeline image parity. Its presentation intervals
include the manual pause and intentional scene waits, so they are not a clean
measure of renderer cost or hardware-independent performance.

A same-camera P4 pair shows the corrected floating transform and the legacy
integer transform at ModPos `0x1000` / VBL 918; the images are in
[`camera-input-captures/README.md`](camera-input-captures/README.md#p4-transform-regression-pair).

`render.enhanced_p5_exit` runs P5 through its `0x1b40` exit boundary. The old
epilogue restored 0x28 bytes after reserving 0x38 bytes, leaving the return
address 16 bytes out of place and crashing when the scene returned. The
epilogue now restores the full frame; the 50.8-second P5 exit test and complete
enhanced-default playback pass. An explicit exact-mode P5 exit run also
returned normally at the same boundary.

The Release `enhanced_renderer_bench --color-space display` run on an AMD
Ryzen 5 3600 (12 logical processors) measured the synthetic mixed-128 triangle
workload at three internal scales. Median indexed render times were 10.56 ms
serial / 2.24 ms automatic (4.69x) at 320x200, 42.84 / 10.06 ms (4.26x) at
640x400, and 168.62 / 37.62 ms (4.54x) at 1280x800. Checksums matched across
worker counts. This tests the shared raster core and worker scaling; it does
not include scene assembly or D3D presentation and does not predict P1/P3/P4/P8
frame time.

## Palette and truecolor output

Explicit output overrides apply only to the enhanced path in
`VOODKA_REFERENCE.exe`. An active lighting profile selects linear-light RGBA automatically; with
`--lighting-profile=disabled`, enhanced output defaults to indexed. The shipped
`VOODKA.exe` remains the exact assembly renderer. The C++ D3D11
presenter point-samples either indexed or RGBA output at the existing logical
320x200 extent. Non-indexed output requires that presenter, so combining it
with `--asm-present` is rejected.

```powershell
.\port\build\Release\bin\Release\VOODKA_REFERENCE.exe --renderer=enhanced `
  --enhanced-output=rgba --enhanced-color-space=linear --enhanced-scale=2
.\port\build\Release\bin\Release\VOODKA_REFERENCE.exe --renderer=enhanced `
  --enhanced-output=ordered-dither --enhanced-color-space=display
```

`indexed` retains the existing palette resolve. `ordered-dither` resolves the
working color to a palette index with a deterministic 8x8 Bayer pattern
anchored to logical screen coordinates. Its amplitude is derived from the
current palette's median positive color spacing; exact palette colors remain
unchanged. The pattern therefore keeps the same phase across internal scales
and worker counts. The framebuffer still contains 8-bit palette indices, so
existing recording tools can read it.

`rgba` averages the working RGB channels across the internal scale, converts
the selected working space to sRGB-encoded RGBA8, and sets alpha to 255. It
leaves the indexed framebuffer available for existing captures. The reference
presenter creates its small D3D11 RGBA texture as an optional resource; if that
texture or its shader is unavailable, it keeps indexed presentation active.
C++ callers select it with
`vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8)` and take the completed
frame once with `vk_enhanced_take_rgba_frame`; the returned
320x200 pointer and 1280-byte row stride remain valid until the next frame
begins or the output mode changes. Fallback frames are presented through the
indexed path.

Indexed mode allocates no additional working-color buffer. Dither and RGBA
need three 16-bit color channels per internal pixel:
`6 * 320 * scale * 200 * scale` bytes. RGBA also holds a 320x200x4-byte CPU
output buffer (256,000 bytes); the reference presenter reserves a matching
dynamic D3D11 texture. Working-color and CPU-output buffers are allocated only
for the selected enhanced output mode. The shipped assembly executable has no
RGBA presenter resources.

Run the deterministic quality fixture and create side-by-side indexed/dither
frames plus the truecolor reference image with:

```powershell
$report = ".\palette-output-report"
New-Item -ItemType Directory -Force $report | Out-Null
New-Item -ItemType Directory -Force "$report\images" | Out-Null
.\port\build\Release\bin\Release\enhanced_renderer_selftest.exe --serial `
  --quality-report $report
.\port\build\Release\bin\Release\frames2img.exe `
  "$report\palette_output_comparison.raw" "$report\images" 0 2
```

The fixture checks block-average error against RGBA, exact-color preservation,
worker determinism, screen-anchored phase across scale 1 and 4, RGBA sRGB
conversion in all three working spaces, and indexed framebuffer parity. On its
black/white sub-palette blend, ordered dither reduced the 32x32 ROI mean error
from 121 to 1 display level; 480 of 1,024 samples selected white. The directory
also contains `palette_output_truecolor.ppm` for direct inspection.

Measure the output cost separately from presentation with:

```powershell
.\port\build\Release\bin\Release\enhanced_renderer_bench.exe `
  --output-modes --color-space display
```

This manual benchmark compares indexed, dither, and RGBA modes at internal
scales 1/2/4, with five batches per mode and one worker. It checks stable output
checksums and reports p50/p95 render times, working-color/output-buffer sizes,
and raster counters. On an AMD Ryzen 5 3600 Release build using 128 mixed
textured triangles, measured p50/p95 milliseconds were:

| Resolution | Indexed | Ordered dither | RGBA8 | Working color / RGBA buffer |
|---|---:|---:|---:|---:|
| 320x200 | 12.43 / 13.74 | 20.16 / 22.10 | 16.94 / 18.22 | 384,000 / 256,000 bytes |
| 640x400 | 48.09 / 51.09 | 67.74 / 73.27 | 65.45 / 69.55 | 1,536,000 / 256,000 bytes |
| 1280x800 | 186.96 / 201.35 | 269.26 / 276.81 | 286.06 / 329.94 | 6,144,000 / 256,000 bytes |

Indexed output uses zero additional working-color/output-buffer bytes. These
times are synthetic single-thread stress results, include enhanced raster and
resolve work, and exclude D3D upload/presentation; they are not P2/P5 frame
predictions or a 70 Hz claim. Dithering and truecolor add measurable CPU cost,
so both remain explicit user choices.

## SIMD filter arithmetic

The reference renderer has bit-exact SSE2 and AVX2 kernels for four-tap color
interpolation, trilinear mip blending, and shade scaling. Indexed texture reads
and palette lookup remain scalar; EWA's bounded indexed/RGB texel gather is
also scalar, while its final mip blend and shade can use the existing kernels.
A separate opt-in perspective backend batches
two adjacent samples on steep-Q V1 mip-filtered spans: it steps Q/UQ/VQ,
recovers U/V and quotient-rule derivatives, then vectorizes paired derivative
products used by LOD and footprint analysis. It only runs when both samples
pass coverage and depth; block tails, partial coverage, depth rejects,
shallow-Q reuse, and non-mip filters retain the scalar path. Draw order and
coverage rules are unchanged. SSE2 runs in the baseline x64 translation unit;
AVX2 is isolated in `enhanced_renderer_avx2.cpp`, and dispatch checks CPUID
AVX2, OSXSAVE, and XCR0 XMM/YMM state before selecting it. The
`vk_enhanced_set_filter_backend` and `vk_enhanced_set_perspective_backend`
controls compile only into test and benchmark binaries, where they select color
and perspective arithmetic independently. AUTO remains scalar because the
perspective-only measurements did not show a repeatable gain; the shipped
`VOODKA.exe` remains assembly-only.

Run the exact-pixel parity test and the warm/cold backend benchmark with:

```powershell
.\port\build\Release\bin\Release\enhanced_renderer_selftest.exe --serial
.\port\build\Release\bin\Release\enhanced_renderer_bench.exe --simd --color-space display
.\port\build\Release\bin\Release\enhanced_renderer_bench.exe --perspective --color-space display
```

The parity fixture compares all 320x200 indices for nearest, bilinear,
trilinear, anisotropic, and EWA sampling in compatibility, display-RGB, and
linear-light spaces. With `--quality-report <existing-dir>`, it also writes
`simd_filter_parity.raw` (scalar, SSE2, and AVX2 display-RGB trilinear frames)
for conversion with `frames2img.exe`; the three images were visually inspected
and pixel-identical. The `--simd` and `--perspective` manual benchmarks report
per-filter p50/p95 timings, checksums, mip-build time, and warm versus 64-MiB
cache-flushed samples. These are not CTest timing gates.

On the AMD Ryzen 5 3600 Release host, the display-RGB warm p50 times in
milliseconds (scalar / SSE2 / AVX2) were:

| Filter | Warm p50 ms | Cold-cache p50 ms |
|---|---:|---:|
| Nearest | 2.943 / 3.354 / 2.939 | 2.954 / 3.050 / 2.999 |
| Bilinear | 6.023 / 6.522 / 6.610 | 5.967 / 6.670 / 6.728 |
| Trilinear | 14.965 / 15.445 / 16.298 | 14.656 / 15.873 / 16.605 |
| Anisotropic | 19.192 / 20.159 / 20.207 | 18.974 / 19.725 / 20.622 |

All backends produced matching checksums. The arithmetic kernels did not reduce
frame time on this CPU; AUTO therefore remains scalar. This result does not
prove SIMD is slower on every processor, and it does not predict full P2/P5
performance because those production paths have not migrated to V1 texture
descriptors.

### Paired perspective batch

The `--perspective` benchmark uses the same 24 overlapping triangle workload
with a steep-Q triangle and forces scalar color arithmetic, isolating the
perspective backend. Each backend/filter sample includes 40 warm frames and 30
frames after a 64-MiB cache flush. One display-RGB Release run on the Ryzen 5
3600 measured:

| Filter | Backend | Warm p50 / p95 ms | Cold p50 / p95 ms |
|---|---|---:|---:|
| Trilinear | Scalar | 15.79 / 17.10 | 15.84 / 16.99 |
| Trilinear | SSE2 | 15.75 / 17.26 | 15.89 / 18.12 |
| Trilinear | AVX2 | 15.87 / 18.18 | 15.91 / 16.75 |
| Anisotropic | Scalar | 20.38 / 22.01 | 20.38 / 22.48 |
| Anisotropic | SSE2 | 20.64 / 22.31 | 20.37 / 22.57 |
| Anisotropic | AVX2 | 20.40 / 22.58 | 20.47 / 21.65 |

All three color spaces produced matching scalar/SSE2/AVX2 checksums. A repeated
display run changed the p50 rankings, and compatibility/linear-light runs also
showed mixed results. These measurements do not establish a stable speedup, so
AUTO remains scalar. The workload is synthetic and does not predict production
P2/P5 performance before those scenes submit V1 mip descriptors.

## Worker scaling benchmark

Build and run the manual Release benchmark from the configured build directory:

```powershell
cmake --build <build-dir> --config Release --target enhanced_renderer_bench
.\port\build\Release\bin\Release\enhanced_renderer_bench.exe > enhanced-renderer.csv
```

It uses a fixed seeded batch of mixed-size textured triangles and reports CSV
for internal scales 1, 2, and 4 (320x200, 640x400, and 1280x800). Each scale
compares total worker counts 1, 2, 4, 8, and automatic selection. The timed
region includes frame setup, primitive preparation, tile binning, rasterization,
and resolve; thread-pool configuration and presentation are reported/excluded.
Nine alternating QPC batches report median frame time, MAD, and paired speedup
against the serial path. Output checksums must match across worker counts at a
given scale. Timing is host-dependent, so this executable is not a CTest gate.
The benchmark accepts `--color-space compatibility|display|linear` and writes
the mode in its CSV. It also measures palette rebuild separately at the end.
Use `--palette-only` to time nine palette changes without raster workload:

```powershell
.\port\build\Release\bin\Release\enhanced_renderer_bench.exe --color-space linear --palette-only
```

### Tile size and cache placement

Run the tile-size comparison with `--tile-sweep`:

```powershell
.\port\build\Release\bin\Release\enhanced_renderer_bench.exe --tile-sweep --color-space display `
  > tile-sweep.csv
```

The sweep measures 8x8, 16x16, and 32x32 tiles at scales 1/2/4 with 1/2/4/6/8
workers. Five alternating QPC pairs per configuration report measured frame
count, per-frame p50/p95/p99, paired speedup, configuration time, and median
setup/raster/material-worker/resolve/post-filter timings. Stage medians use one
instrumented diagnostic frame per pair; material-worker time sums worker CPU
time and is not wall time. The sweep also reports checksums, tile counts,
coverage, shading, and texel reads. It requires byte-identical indexed
framebuffers and equal raster-work counters across tile sizes and worker
counts. The tile override API is compiled only into test and benchmark builds.
The 2026-11-29 CPU lighting baseline and its sample-count limitations are
recorded in [LIGHTING_AND_SHADOWS_ARCHITECTURE.md](LIGHTING_AND_SHADOWS_ARCHITECTURE.md#0-current-implementation-status).

Three Release runs on an AMD Ryzen 5 3600 (12 logical processors) showed the
strongest and most repeatable gain at 1280x800 with eight workers:

| Run | 16x16 p50 / p95 (ms) | 32x32 p50 / p95 (ms) | p50 / p95 change |
|---|---:|---:|---:|
| 1 | 49.15 / 76.51 | 41.66 / 67.97 | -15.3% / -11.2% |
| 2 | 42.39 / 57.64 | 37.89 / 50.59 | -10.6% / -12.2% |
| 3 | 43.00 / 50.19 | 39.41 / 46.99 | -8.4% / -6.4% |

At scale 4, two-worker p50 improved 1.7–6.0% and p95 improved 1.8–12.6%
across the runs. Four-worker p50 improved 2.9–7.7%; p95 varied. Single-worker
results changed ranking between runs. Scale 1/2 results were smaller or less
consistent. Production therefore uses 32x32 only at scale 4 when the worker
pool has more than one active worker and the frame has at least 48 prepared
primitives; other cases retain 16x16. This policy is selected after primitive
preparation and before binning, and does not change the tile worker loop.

Tile lists are populated by walking prepared primitives in command submission
order. That order preserves painter behavior, so material sorting was not
introduced. Palette tables are updated in frame setup, and generated mip chains
are built during single-thread primitive preparation before binning and worker
dispatch. Mip chains used by the frame remain pinned and read-only until the
workers finish; sampling does not allocate or lock. The cache placement already
matches the proposed ownership, so this item changes only tile selection and
adds profiling coverage.

The benchmark is synthetic and host-dependent. It establishes byte-level parity
and a repeatable 4x parallel win on this CPU, not a general P2/P5 frame-time
prediction. The P2 scale-4 smoke recorded 32 frames with four workers, 1,000
tiles, and no fallback; an end-of-run frame was converted and visually inspected.

The synthetic contract test is part of the unit suite. The parallel worker test
and P2/P5 scene smokes are integration tests because they create threads or
require a desktop, D3D11, and WASAPI:

```powershell
ctest --test-dir port\build\Release -C Release --output-on-failure `
  -R "^enhanced_renderer\.unit$"
ctest --test-dir port\build\Release -C Release --output-on-failure `
  -R "^(enhanced_renderer\.parallel|win32\.production_entry|render\.enhanced_p[25]_scene)$"
```

The unit suite includes a texture-repeat seam check: nearest sampling at
U=255.5 selects texel 255, while bilinear sampling blends the 255/0 texels
across the U=256 boundary. On 2026-11-20, both renderer unit tests and both P2
and P5 scene smokes passed in the Release build.

## CPU lighting contract (L2-L3 status)

The enhanced-only V1 frame, material, light, surface, and metric-depth records
are defined in port/platform/enhanced_lighting_contract.h. Their validator
rejects malformed layouts, non-finite and out-of-range fields, invalid tangent
frames, incomplete arrays, and unstable frame-array IDs.

L3 adds the allocation-free double scalar reference kernels in
port/engine/core/render/lighting_math.h and .cpp. The deterministic
renderer_lighting.math test covers Lambert and GGX BRDFs, attenuation and spot
response, SH9 irradiance, metric shadow comparison, and palette/sRGB transfer.
The Release math, contract, baseline-integrity, and sprite-compositor focused
set passed 5/5 on 2026-11-29. Re-run it with:
    ctest --test-dir port\build\Release -C Release --output-on-failure -R "^(renderer_lighting\.math|renderer_contract\.lighting|renderer_contract\.layout|renderer_contract_baseline\.integrity|software_sprite_compositor\.unit)$"

Three repeated standalone kernel benchmark runs are recorded in
LIGHTING_AND_SHADOWS_ARCHITECTURE.md. The benchmark's reported p95 is the
maximum of nine samples and should not be treated as a stable percentile.

Neither the V1 contract nor scalar math is connected to rasterization yet; the
current material/legacy shade behavior remains active. No new render output or
frame-time improvement is claimed. The exact renderer does not link these
lighting components. See
[LIGHTING_AND_SHADOWS_ARCHITECTURE.md](LIGHTING_AND_SHADOWS_ARCHITECTURE.md)
for equations, measured kernel costs, and the remaining implementation gates.

## Versioned texture views and samplers

`port/platform/enhanced_renderer.h` defines `VoodkaEnhancedTextureViewV1`,
`VoodkaEnhancedMipLevelV1`, and `VoodkaEnhancedSamplerStateV1`, submitted through
`vk_enhanced_submit_triangle_v1`. The records are enhanced-path extensions; the
48-byte exact material ABI and the existing assembly submit symbol are
unchanged. The legacy submit wrapper constructs a 256x256 INDEX8, 256-byte
stride, repeat-on-both-axes view to preserve existing behavior.

V1 validates struct size/version, the INDEX8 base format, nonzero dimensions,
row stride, overflow-safe required storage bytes, optional mip count and
successive half-size dimensions, and sampler filter/wrap values before
queueing the triangle. The sampler supports inherited/nearest/bilinear and
opt-in trilinear, anisotropic, and EWA filtering with independent repeat/clamp
addressing. The EWA enum extends the filter values without changing sampler
record sizes. An optional index offset is applied modulo 256 before palette
lookup. Null sampler state inherits the renderer-wide nearest/bilinear filter
and repeats both axes. Texture and mip pointers and their storage must remain
immutable and alive through `vk_enhanced_end_frame`; invalid descriptors trigger
the existing exact fallback.

`VoodkaEnhancedSamplerStateV2` adds a material scheduling hint without changing
filter, wrap, palette, or color-space semantics. Submit it with
`vk_enhanced_submit_triangle_v2`. V2 hints are `ORDINARY_COLOR`, `PIXEL_ART`,
and `LOOKUP_LIGHTMAP`; V1 submissions default to ordinary-color priority.
`vk_enhanced_begin_frame_v1` accepts an optional `VoodkaEnhancedFrameQualityV1`
budget. The older `vk_enhanced_begin_frame` and a null policy remain unlimited,
so existing callers retain their previous output.

Nearest and bilinear continue to sample only the base INDEX8 level. V1
trilinear, anisotropic, and EWA sample caller-provided INDEX8/RGB8 levels, or
generated palette-aware levels when no authored chain is supplied. INDEX8 mips
use the base palette and index-offset transform. RGB8 mips are display-encoded,
converted to 6-bit VGA components in compatibility mode, used directly in
display-RGB mode, and sRGB-decoded in linear-light mode. If no usable mip chain
exists, all three mip filters fall back to base bilinear during primitive
preparation.

For V1 views without authored mip levels, a nonzero `palette_identity` opts
into generated mip preparation. It must uniquely identify the current texture
contents while cached and change whenever those bytes are replaced; zero
disables generation and caching. `palette_epoch` remains producer metadata,
while `vk_enhanced_get_palette_epoch()` reports the renderer's captured
palette epoch. Both epochs participate in the generated-chain key. The P2/P5
assembly callers still use the legacy entry point, so production scene
submissions do not yet provide asset dimensions or opt into this cache. The
V1 path is exercised by unit tests.

On 2026-11-20, `enhanced_renderer.unit` covered padded rows, 256x128, 256x152,
256x172, 256x200, 128x152, and odd-sized generated mip levels; U/V repeat and
clamp edges; bilinear override; index wrapping; optional caller mip metadata;
palette and color-space cache invalidation; cache hits and LRU eviction; the
8 MiB payload and 128-entry caps; over-budget base-level rendering; truncated
storage; and invalid versions, formats, flags, dimensions, and sampler values.
Trilinear coverage adds a 16-phase checker, an LOD sweep across rho 1.80–2.20,
comparison with a per-sample LOD oracle, generated and caller INDEX8/RGB8
levels, base-bilinear fallback, all three working spaces, and worker-count
determinism. Palette-index variance across the phase sweep was 1.806414 for
bilinear and 0.000000 for trilinear; adjacent palette output changed by at most
2 indices in the scale sweep, and block LOD matched the per-sample oracle with
zero differing pixels. Four workers were active in the worker-count check. The
full unit suite passed 36/36, and the focused parallel/production/P2/P5 CTests
passed 4/4. The capture harness recorded identical repeats across 481 P2 and
222 P5 frames in exact and enhanced modes; the sample PNGs were inspected.

## Generated mip cache

Generated levels use the palette snapshot and current color-space semantics:
compatibility stores raw VGA components in RGB8 storage, display mode stores
expanded RGB8, and linear mode stores three Q16 values. The original indexed
base remains authoritative. Each level uses a rounded 2x2 box and ceil-halved
dimensions, retaining odd edge texels. The final tap repeats across an odd
repeat seam or duplicates the edge for clamp. The material index offset is
applied modulo 256 before palette lookup; shading and nearest-palette output
conversion happen after mip reconstruction in the trilinear, anisotropic, or
EWA sampler.

The cache key includes texture identity, descriptor shape/stride, producer and
renderer palette epochs, index transform, U/V wrap modes, and color space.
Payload is limited to 8 MiB and 128 entries with least-recently-used eviction;
entries used by the current frame are pinned until tile execution finishes. A chain too large
to fit is skipped without selecting exact-renderer fallback. Palette changes
use epoch-keyed lazy rebuilds and retain old entries until LRU pressure. This
keeps palette-fade work bounded by active texture use, though a texture sampled
on every changed-palette frame still rebuilds each frame. Caller-provided mip
metadata suppresses automatic generation and is sampled directly by trilinear,
anisotropic, or EWA V1 filters.

`enhanced_generated_mip_cache.h/.cpp` owns cached chain storage, key matching,
frame pinning, LRU eviction, byte accounting, and cache counters. The renderer
calls `beginFrame()` before preparing frame primitives. Preparation either pins
an existing chain or inserts a completed chain; worker sampling then reads the
frame-pinned levels without cache locks. Reservation and insertion receive a
small storage-budget predicate so eviction still observes the renderer's full
frame memory cap. Mip layout and texel generation remain in the renderer,
where they share palette and color-space conversion code; the cache has no
per-texel callback or sampling-path dispatch.

Run the manual cache benchmark in each working space with:

```powershell
port\build\Release\bin\Release\enhanced_renderer_bench.exe --mip-cache --color-space display
```

It reports cold first-use, warm cache-hit, and palette-fade frame p50/MAD for a
single 256x256 triangle, plus cache bytes/builds/hits. On the AMD Ryzen 5 3600
Release host, cold/warm/fade p50 was 4.86/3.05/4.74 ms in compatibility,
5.49/3.10/4.62 ms in display RGB, and 4.58/2.87/4.66 ms in linear light. Warm
samples reused one build; each palette change forced a new epoch-keyed build.
These are whole one-triangle frame timings rather than isolated generator
costs, and multiple active textures add work. One cached 256x256 chain occupied
65,535 bytes in compatibility/display or 131,070 bytes in linear light. The build/test target includes
`enhanced_renderer_bench`; use `--color-space compatibility|display|linear`
with `--mip-cache` to compare modes.

During the 2026-11-29 cache ownership extraction, the pre-change single-run
compatibility/display/linear warm p50 values were 2.945/3.333/2.815 ms. Three
post-change runs per mode ranged from 3.036–3.176/2.802–3.360/3.007–3.387 ms,
respectively; cold and palette-fade timings varied more. Cache entries, build
counts, hits, and payload bytes remained unchanged. The host variance and
single pre-change sample do not support attributing a performance change to
the extraction.

## Trilinear sampling

`VK_ENHANCED_SAMPLER_FILTER_TRILINEAR` is a V1 material override. The global
renderer options remain nearest/bilinear, and the legacy assembly wrapper does
not opt in. The renderer derives the 2x2 UV Jacobian from perspective-correct
quotient-rule gradients and uses its largest singular value `rho` for isotropic
LOD: `lod = clamp(log2(max(rho, 1)), 0, maxLevel)`. The fractional LOD is
rounded to a fixed Q12 weight. The selected levels are bilinearly filtered in
the active color space, blended with that fixed weight, shaded once, then
quantized once to the current palette.

LOD selection is reused at a two-pixel block anchor when the relative Q change
across a pixel is at most 1/256; higher curvature uses per-sample LOD. Texel
coordinates are center-aligned when mapped to each mip extent, then use the
descriptor's repeat/clamp rules. Authored INDEX8 levels apply the index offset
before palette lookup; RGB8 levels are assumed display-encoded. Generated
levels retain the palette-aware working format described above. LOD bias is
not exposed in V1; the sampler keeps zero bias, and any future control needs a
versioned descriptor extension.

The stats ABI stays unchanged. Trilinear increments `bilinear_samples` once per
shaded output pixel. `indexed_texel_reads` counts only actual INDEX8 reads from
the base or authored INDEX8 levels; generated RGB/Q16 mip fetches are not
included.

Run the warm-filter comparison in each color space with:

```powershell
port\build\Release\bin\Release\enhanced_renderer_bench.exe --trilinear --color-space display
```

On the AMD Ryzen 5 3600 Release host, the scalar 48-triangle, 64x64-pixel
minification workload measured these p50 values (9 samples, 8 frames each,
single worker):

| Color space | Bilinear p50 | Trilinear p50 | Trilinear overhead | MAD (bilinear / trilinear) |
|---|---:|---:|---:|---:|
| Compatibility | 13.62 ms | 32.48 ms | 138.5% | 0.17 / 0.49 ms |
| Display RGB | 13.65 ms | 30.89 ms | 126.4% | 0.25 / 0.54 ms |
| Linear light | 15.98 ms | 40.85 ms | 155.6% | 1.39 / 4.05 ms |

The cold first-use frame took 33.13–40.46 ms across the three runs; it includes
preparing and drawing all 48 triangles as well as building the shared chain.
This is a dense synthetic workload, not a P2/P5 frame prediction. Its 2.26–2.56x
warm trilinear cost keeps the mode opt-in pending representative V1 material
profiling with the new perspective batch. The selftest also wrote
bilinear/trilinear checker frames and `frames2img` output was inspected: the
bilinear frame retained phase-dependent checker detail, while trilinear resolved
it to a stable average.

## Anisotropic sampling

`VK_ENHANCED_SAMPLER_FILTER_ANISOTROPIC` is an opt-in V1 sampler mode. It
analyzes the perspective-correct UV Jacobian in texel space, uses the major
singular vector as the probe direction, and chooses mip detail from the minor
singular value. The effective ratio is `max(major, 1) / max(minor, 1)`. Ratios
through 1.5 use one trilinear probe at the major LOD; the mode transitions to
two probes from ratio 1.5 to 2.5, then to four probes from 2.5 to 4.5. Probe
positions and LOD move smoothly between these classes. Four probes are the
hard cap; above 4.5 the LOD also accounts for `major / 4` to keep the
unrepresented footprint bounded. Every probe samples adjacent mip levels in
the active working space, and the renderer averages probe colors before one
shade and one palette quantization. If the mip chain is absent or unavailable,
primitive preparation selects the unchanged base bilinear path.

The default sampler and legacy assembly wrapper do not opt in. `bilinear_samples`
still counts one filtered output pixel, while `indexed_texel_reads` includes
the actual INDEX8 fetches across all probes; generated RGB/Q16 mip fetches are
not counted.

The selftest compares an oblique 5.0:0.4 footprint against a 32-probe line
reference. Mean absolute error fell from 6.395 to 3.799 palette indices versus
trilinear, while horizontal detail energy rose from 0 to 18,158 index steps in
the tested region. Across eight subpixel phases along the major axis, temporal
variance was 55.1799 for base bilinear, 0.0000 for trilinear, and 11.4303 for
anisotropic (79.3% lower than bilinear). A tap-class scale sweep had a maximum
adjacent output delta of 8 indices. The two-pixel footprint path differed from
the per-sample oracle at 20 pixels; serial and four-worker output matched, and
the generated RGB8 mip path matched caller-provided equivalent data. Converted
trilinear, anisotropic, and 32-probe reference PNGs were inspected: anisotropic
retained diagonal detail and visually tracked the dense reference, while
trilinear reduced the region to an average tone.

Run the warmed stress comparison with:

```powershell
port\build\Release\bin\Release\enhanced_renderer_bench.exe --anisotropic --color-space display
```

Across four AMD Ryzen 5 3600 Release runs, 48 overlapping 64x64 oblique-checker
triangles (9 batches of 8 timed frames per mode, one worker) had median run-level
trilinear p50/p95 of 30.55/34.22 ms and unlimited anisotropic p50/p95 of
70.57/79.68 ms. Median cold first-use was 73.65 ms, including chain generation
and rendering. This dense synthetic workload is a stress bound, not a
scene-frame prediction. A deterministic per-frame work budget is now available
below. Anisotropic submission remains opt-in: P2/P5 still use the legacy
assembly submit entry, and the scalar stress case does not meet 70 Hz.

## Elliptical weighted average sampling

`VK_ENHANCED_SAMPLER_FILTER_EWA` is an opt-in V1/V2 material sampler mode. It
uses the perspective-correct UV Jacobian to construct the texture-space ellipse,
selects mip LOD from the minor singular value, and blends adjacent mip results
with the existing Q12 weight. At each selected level, the renderer center-aligns
U/V to that level's normalized extent and rescales the derivatives before
building the ellipse. It directly gathers INDEX8 or RGB8 texel colors in the
active working space; per-sample bilinear reconstruction is not performed.
The 256-entry constexpr radial table uses `weight(q) = (1-q)^2` for `q < 1`,
and a row-wise incremental quadratic evaluates the ellipse without repeated
matrix products. Shading and nearest-palette quantization happen once after
the weighted result is reconstructed.

The hard cap is 64 source texels per output sample across both mip levels. A
separate 256-candidate bound limits ellipse traversal before gathering. Invalid,
magnified, oversized, or over-cap ellipses use the existing trilinear sampler;
no usable mip chain retains the base bilinear fallback. Repeat and clamp apply
to each mip texel coordinate. This mode is available through explicit V1/V2
sampler descriptors; it does not change the global nearest/bilinear options,
sampler record sizes, legacy submit path, or shipped exact renderer.

EWA increments the existing `bilinear_samples` count once per filtered output
pixel. The production statistics ABI is unchanged. Test and benchmark builds
also expose `VoodkaEnhancedEwaStatsV1` for successful EWA samples, source taps,
fallback samples, and maximum taps per sample.

The `enhanced_renderer.unit` fixture compares a 5.0:0.4 oblique checker with
four-probe Feline anisotropy and a 128-sample line reference. In display RGB,
mean absolute palette error was 3.001 for EWA, 3.799 for Feline, and 6.395 for
trilinear. Across eight major-axis UV phases, palette-index variance was 1.0900
for EWA, 11.4303 for Feline, and 55.1799 for bilinear. The measured footprint
averaged 7.69 source taps and reached 10; a stress footprint exercised the cap
fallback and matched trilinear output. Generated and authored INDEX8/RGB8 mip
paths, repeat/clamp edges, all three color spaces, absent-mip behavior,
serial/four-worker determinism, and scalar/SSE2/AVX2 parity are covered. The
trilinear, Feline, EWA, and dense-reference PNGs were converted and inspected.

Run the EWA comparison in each working color space with:

```powershell
port\build\Release\bin\Release\enhanced_renderer_bench.exe --ewa --color-space display
```

On the AMD Ryzen 5 3600 Release host, five batches of eight measured frames per
mode used 24 overlapping 64x64 oblique-checker triangles, one worker, and scalar
arithmetic. Median p50/p95 milliseconds were:

| Color space | Trilinear p50/p95 ms | Feline p50/p95 ms | EWA p50/p95 ms | EWA mean/max taps |
|---|---:|---:|---:|---:|
| Compatibility | 24.31 / 26.29 | 57.15 / 68.42 | 35.77 / 43.28 | 7.69 / 10 |
| Display RGB | 25.11 / 28.62 | 56.20 / 60.25 | 36.41 / 39.44 | 7.69 / 10 |
| Linear light | 25.11 / 27.87 | 58.59 / 62.93 | 37.22 / 38.85 | 7.69 / 10 |

EWA took 45-48% more time than trilinear and 35-37% less than Feline in this
dense synthetic workload. Its p50 remains above a 70 Hz frame budget; these
numbers are not a P2/P5 prediction. The cap and fallback bound worst-case
sampling work, but they do not impose a wall-clock deadline. Keep EWA opt-in
until representative material and whole-scene captures are profiled.

## Deterministic anisotropic quality budget

The frame policy's `additional_probe_pixel_budget` counts extra anisotropic
probes beyond the first. The renderer estimates cost conservatively as the sum
of each prepared anisotropic primitive's clipped screen-space bounding-box
pixels; this is a deterministic work estimate, not a wall-clock deadline.
`UINT64_MAX` or a null policy is unlimited; zero reduces anisotropic materials
with usable mips to trilinear. If no mip chain is available, the existing base
bilinear fallback still applies.

Finite budgets allocate whole hint classes in priority order: ordinary color,
pixel-art, then lookup/light-map. Each class first receives two-probe filtering
at one extra probe per estimated pixel, then four-probe filtering at two more
per estimated pixel. If a tier does not fit, that class retains its current
tier and the remaining budget can serve a lower-priority class. Material hints
affect only this allocation; callers still choose the sampler filter. Decisions
are made after primitive preparation and before tile dispatch, so workers do
not compete for budget and output is worker-count deterministic. The renderer's
current maximum is four probes, so budgeting degrades 4x to 2x to trilinear.

The unit test uses three identical oblique primitives with indexed authored
mips. For 354 shaded samples, indexed reads were 1,416 at zero budget, 11,328
unlimited, 4,720 at budget 720, 5,192 at 960, and 5,664 at 1,200. These counts
verify the class priority and one/two/four-probe tiers. Zero budget matched the
V1 trilinear image; unlimited V2 matched V1 anisotropic exactly; serial and
four-worker budgeted output and sample counts matched. The test also rejects an
unsupported frame-policy version and an invalid V2 hint. One/two/four-probe raw
captures were converted with `frames2img` and inspected; whole-frame
one/two, one/four, and two/four comparisons differed at 764, 679, and 385
pixels respectively, with mean palette-index differences below 0.05. The
changes stayed within the test triangle and showed no new edge artifacts.

Run the warmed stress comparison with:

```powershell
port\build\Release\bin\Release\enhanced_renderer_bench.exe --anisotropic --color-space display
```

Across four Ryzen 5 3600 Release runs, the 48-overlapping-triangle 64x64
checker workload (9 batches of 8 frames per mode, one worker) had median
run-level p50/p95 of 30.55/34.22 ms for trilinear, 70.57/79.68 ms for unlimited
anisotropy, and 50.44/55.47 ms with a 300,000 extra-probe-pixel budget. The
budget reduced p50 by 28.5% versus unlimited anisotropy, while remaining 65.1%
above trilinear. The synthetic budgeted checksum matched trilinear for this
checker; the authored-index unit fixture independently confirms the two-probe
tier. Even trilinear exceeded the 14.29 ms 70 Hz target in this dense stress
case, so the budget bounds incremental anisotropic work but does not meet a
frame-time guarantee. Calibrate against real V1 materials after scalar
throughput work; do not apply a blanket budget to the legacy scenes.

## Palette domains and color space

The presenter supplies a raw 768-byte palette with 6-bit VGA DAC components.
At enhanced frame start, the renderer snapshots those bytes. Components above
63 are clamped, then expanded with rounded `code * 255 / 63` conversion into
display-encoded RGB8. A 256-entry lookup decodes those values through the sRGB
transfer curve to Q16 linear-light components. The exact renderer and its
presenter are untouched.

Three enhanced modes are available:

| Mode | Bilinear working space | Palette quantizer | Use |
|---|---|---|---|
| `compatibility` | Prior raw palette-component arithmetic | Existing 16x16x16 cube | Compare with previous enhanced output |
| `display` | Normalized, display-encoded RGB8 | 32x32x32 cube | Default command-line mode |
| `linear` | sRGB-decoded Q16 linear light | 32x32x32 cube | Reduce nonlinear-light interpolation error |

The high-resolution cube occupies 32 KiB and is reused by the selected new
mode. Every grid entry is checked against a brute-force nearest-palette oracle
in that mode's working space; between grid points, the lookup remains a bounded approximation. Palette-derived tables rebuild
before tile execution whenever the raw palette changes. The exposed 64-bit
palette epoch starts at zero and increments once per distinct captured raw
palette; switching color space rebuilds tables but does not advance the epoch.
The V1 texture view's `palette_epoch` remains producer-owned metadata and is
not automatically validated against the renderer epoch.

`PaletteQuantizer` in
[`enhanced_palette_quantizer.h/.cpp`](../port/platform/enhanced_palette_quantizer.h)
owns the captured DAC palette, normalized display and linear palettes, search
tree, quantization cubes, shade map, ordered-dither state, and palette epoch.
The renderer updates it at frame start, before dispatching tile jobs. Its tables
stay read-only until the next frame boundary. Frequently used component and
cube lookups remain inline accessors, and the palette state uses fixed-size
storage; this extraction adds no per-frame allocation or worker-side
synchronization.

The extraction was validated against the existing exhaustive grid oracle,
indexed/truecolor and ordered-dither checks, worker determinism, geometry
quality, and the water command path. On the Ryzen 5 3600 Release host, the
9-sample palette-rebuild microbenchmark measured 1.885 ms p50 before and
1.791 ms after the extraction (MAD 0.107 ms and 0.052 ms, respectively). The
small difference is within the observed run spread and is evidence of no
material rebuild regression, not a general speedup claim.

The latest direct palette-only run on an AMD Ryzen 5 3600 Release build measured
p50 begin-frame times of 1.845 ms (compatibility), 2.217 ms (display), and
1.969 ms (linear) over nine palette changes. A later full benchmark run logged
1.895, 2.833, and 1.930 ms respectively in its palette-rebuild pass. This
includes frame-begin work and palette-table construction, but no tile
rasterization; the display-mode spread shows sensitivity to other host
activity. These are host snapshots, not cross-machine performance guarantees.

`enhanced_renderer.unit` checks all 256 indices and channels, 6-bit expansion,
out-of-domain clamping, sRGB values, epoch transitions, invalid mode rejection,
and all 16^3 compatibility plus 32^3 display/linear quantizer cells. It also
renders a red/blue bilinear pattern to show that the three spaces produce the
expected distinct palette choices. The Release unit test, parallel worker test,
production-entry smoke, and enhanced P2/P5 scene smokes passed 5/5. Repeated
captures were deterministic within each mode: display produced identical
P2/P5 sequences of 472/222 frames; linear produced 474/223. Inspected P2
palette-transition and P5 water-motion PNGs were coherent. Capture counts can
differ between separate runs because VBL pacing determines the captured prefix;
each paired repeat has matching frame, palette, VBL, and ModPos hashes.

The mixed-triangle benchmark used 153 mixed-size triangles and nine alternating
timing batches. On the same Release host, p50 milliseconds per frame were:

| Color space | 320x200 serial / 8 workers | 640x400 serial / 8 workers | 1280x800 serial / 8 workers |
|---|---:|---:|---:|
| Compatibility | 8.85 / 1.80 | 36.67 / 7.94 | 156.42 / 34.97 |
| Display RGB | 9.79 / 2.17 | 36.67 / 8.60 | 150.33 / 34.60 |
| Linear light | 8.07 / 1.76 | 33.06 / 8.30 | 133.67 / 32.05 |

Checksums matched across worker counts within each mode. At the 14.3 ms 70 Hz
median target, all 320x200 results and the 8-worker 640x400 results are below
budget; serial 640x400 and every 1280x800 result exceed it. These one-run
workload figures are a baseline, not evidence that palette normalization
caused the timing differences. See the benchmark CSV for MAD, automatic worker
selection, coverage, and per-mode checksums.

To compare captures, pass `-EnhancedColorSpace display` or `linear` to the
capture harness. Compatibility remains its default so previous baseline
comparisons stay stable:

```powershell
powershell -ExecutionPolicy Bypass -File port\tools\validate\filter_capture.ps1 `
  -OutputDirectory port\build\filter-linear -EnhancedColorSpace linear
```

## Incremental perspective planes

Triangle setup derives screen-space planes for Q=1/depth, UQ, and VQ. The
scanline rasterizer advances these values with X/Y increments instead of
recombining barycentric weights for all three attributes at each sample. It
processes aligned two-pixel blocks. At the first visible, depth-passing sample
it computes U/V and quotient-rule X/Y gradients with one shared reciprocal.
The adjacent sample uses a second-order quotient correction only when a
conservative bound predicts at most 1/4096 texel of UV error. High-curvature
samples and nearest-filter samples close to integer texel boundaries use the
unapproximated per-sample reciprocal path. The test build retains a direct
UQ/Q and VQ/Q oracle.

`enhanced_renderer.unit` checks the derivative formula against finite
differences for 50,000 deterministic perspective planes. It also compares the
block path to the original barycentric UQ/Q and VQ/Q division oracle over 144
cases: three color spaces, both filters, and 24 triangles with varied vertex
depths and UVs, including near-plane clipping. The current run changed 73
palette indices among 9,216,000 compared pixels (0.0008%); all were bilinear
results at palette-quantization boundaries. Nearest output matched
pixel-for-pixel. The test limits total changed indices to 128. Repeated
display-mode captures matched all 153 P2 and 218 P5 frames in each run pair.
P2 palette-transition and P5 water-motion samples were inspected; no span
seams were visible.

One Release benchmark run on the AMD Ryzen 5 3600 compared the prior committed
display-mode path with this implementation. It uses 153 mixed-size triangles
and nine alternating timing batches; p50 times are milliseconds per frame:

| Output | Serial before -> after | 8 workers before -> after |
|---|---:|---:|
| 320x200 | 9.79 -> 9.42 (-3.8%) | 2.17 -> 1.95 (-10.3%) |
| 640x400 | 36.67 -> 36.75 (+0.2%) | 8.60 -> 8.57 (-0.3%) |
| 1280x800 | 150.33 -> 150.22 (-0.1%) | 34.60 -> 34.16 (-1.3%) |

Checksums matched across worker counts in each run. The 320x200 parallel case
improved; larger-scale changes are within measurement variance. The change
reduces repeated attribute arithmetic and division count, but this workload
does not show a consistent large-frame-time gain. The next optimization should
be profile-driven.

## Synthetic filter quality oracle

The `enhanced_renderer.unit` test also renders deterministic 256x256
checkerboard, chirp, diagonal-bar, and colored-grid textures at internal scales
1, 2, and 4 with nearest and bilinear sampling. Rotated texture coordinates,
constant/tilted perspective planes, and eight subpixel-equivalent camera phases
exercise spatial aliasing and temporal shimmer. The test reconstructs the
packed test triangles independently and builds an 8x8-per-logical-pixel
supersampled reference using perspective-correct UVs and point texture samples.
It checks framebuffer guards and exact repeated-output equality.

Run the regular test with CTest. To also emit quality metrics, raw visual frames,
and a render-time report, provide a new or empty directory:

```powershell
$report = "port\build\synthetic-filter-run"
New-Item -ItemType Directory -Path $report | Out-Null
.\port\build\Release\bin\Release\enhanced_renderer_selftest.exe --serial --quality-report $report
New-Item -ItemType Directory -Path "$report\checker-png" | Out-Null
.\port\build\Release\bin\Release\frames2img.exe `
  "$report\checkerboard_scale1.raw" "$report\checker-png" 0 3
```

`synthetic_quality.csv` contains one row per texture, scale, and filter, plus
the averaged motion-phase rows. PSNR and local 8x8 SSIM use encoded RGB and
luminance respectively; mean Delta E is CIE76; edge contrast is the ratio of
mean luminance-gradient magnitude to the reference; high-pass residual MSE is
the squared difference of a four-neighbor Laplacian and serves as an aliasing
proxy (it is not an FFT measurement). Temporal variance is the mean per-pixel
luminance variance across eight frames. Each render-time case has one warm-up
and seven timed frames; p50/p95 exclude configuration and quality-metric work.

Each `<pattern>_scaleN.raw` contains three index-plus-palette frames in order:
supersampled reference, nearest, bilinear. `subpixel_motion.raw` contains 24
frames in three groups: eight reference phases, eight nearest phases, and eight
bilinear phases. `frames2img` converts these files to PNGs for visual review.

**Release snapshot, 2026-11-20:** AMD Ryzen 5 3600, 12 logical processors. The
checkerboard at scale 1 measured PSNR/SSIM/mean Delta E of 13.39/0.747/15.82
for nearest and 15.49/0.436/11.69 for bilinear. At scale 4, nearest measured
30.68/0.984/1.82 while bilinear measured 16.71/0.444/9.61. The colored grid at
scale 1 measured 13.02/0.890/29.46 for nearest and 11.18/0.581/49.87 for
bilinear. The metrics rank filters differently by content, so no single score
is used as a quality gate. PNG inspection showed strong checker moire in nearest
and visibly lower moire with bilinear; bilinear also softened the grid lines.

| Internal output | Nearest p50 | Bilinear p50 | Nearest p95 range | Bilinear p95 range |
|---|---:|---:|---:|---:|
| 320x200 | 1.18 ms | 4.03 ms | 1.30-1.74 ms | 4.32-4.82 ms |
| 640x400 | 5.58 ms | 16.90 ms | 6.23-7.88 ms | 17.34-21.04 ms |
| 1280x800 | 20.92 ms | 64.95 ms | 23.49-24.77 ms | 65.48-76.98 ms |

The p50 columns are the medians of the four pattern-specific p50 values; p95
columns show the low-to-high range across those patterns.
Times are for the single synthetic quad, serial execution, and are host-specific;
they are not full-scene frame-time predictions. The eight-phase checker motion
variance was 585.32 for the reference, 3324.54 for nearest, and 317.04 for
bilinear. Bilinear cut nearest's shimmer proxy by 90.5% but also suppressed
variation below the reference. Internal supersampling made nearest converge
much more closely to this reference, while applying bilinear at each internal
sample over-softened these high-frequency scenes. The raw captures and CSV
were temporary ignored build outputs and have been removed during repository
cleanup. The measured quality values remain in this report; rerun the focused
validation harness to regenerate raw outputs.

The focused Release validation passed 5/5 tests: the unit suite, parallel
determinism, production entry, and enhanced P2/P5 scene smokes.

## Deterministic P2/P5 capture oracle

Build `VOODKA_REFERENCE` and `frames2img`, then run the desktop capture harness
with a new or empty output directory:

```powershell
powershell -ExecutionPolicy Bypass -File port\tools\validate\filter_capture.ps1 `
  -OutputDirectory port\build\filter-capture-run
```

The harness replays the complete checked-in VBL traces
[`p2.timeline.txt`](../reference/captures/renderer-contract-baseline/metadata/p2.timeline.txt)
and
[`p5.timeline.txt`](../reference/captures/renderer-contract-baseline/metadata/p5.timeline.txt)
for two exact, enhanced, and coverage4 runs per scene by default. These inputs
retain every VBL wait, even when the scene did not present a frame. The per-present `p2.frames.csv`
and `p5.frames.csv` sidecars are not complete replay inputs: rebuilding a trace
from them skips waits and can shift animated water state. The harness does not
need an audio device. It captures P2 at `0x0400..0x0502` (the module skips from
`0x043f` to `0x0502`) and P5 water at `0x1600..0x1620`, with a sample at
`0x1610`.

Exact runs are checked against the retained P2 `0x0400` and P5 live-water
`0x1600` baseline samples by indexed pixels, palette, and complete raw-record
hash. In addition, every exact run must match its complete `frames.raw` stream
hash, byte count, and frame count in
[`exact-timeline-hashes.csv`](../reference/captures/renderer-contract-baseline/metadata/exact-timeline-hashes.csv);
the harness also verifies the input timeline hash. Exact and enhanced runs must
have aligned presentation indices, VBL, and ModPos; every enhanced frame must
retain the exact scene palette. Repeat runs
must match in indexed pixels, palette, and timeline. `adapter-comparisons.csv`
reports enhanced indexed equality, palette equality, baseline-match flags, and
p50/p95 present intervals. `repeat-checks.csv`, `runs.csv`, `samples.csv`, and
the per-run PNGs retain supporting data. The PNG samples are separated by
target so a later sample cannot overwrite an earlier one.

Only enhanced-mode runs pass explicit `--enhanced-scale=1`,
`--enhanced-depth=on`, `--enhanced-filter=bilinear`,
`--enhanced-workers=1`, `--enhanced-color-space`, and
`--enhanced-output=indexed` options. Exact capture commands explicitly select
`--renderer=exact`; `VOODKA_REFERENCE.exe` now defaults to enhanced, while the
shipped `VOODKA.exe` remains exact-only. These captures compare explicit
renderer modes and do not change the runtime defaults.

`frames.raw` retains the existing 320x200 indexed image plus 768-byte palette
record. Reference capture adds `frames.csv`, one row per saved presentation,
with `present_index`, VBL frame, QPC microseconds, ModPos, and enhanced renderer
statistics. The exact path reports zero enhanced statistics by design. Counters
are enabled only while the sidecar is open; the disabled path still checks a
null statistics pointer at covered pixels.

The counter meanings are: `primitive_count` is prepared primitives;
`tile_count` is the full screen tile grid; `covered_samples` passes edge
coverage before depth rejection; `shaded_samples` passes depth; nearest and
bilinear counts are successful texture samples (trilinear and anisotropic each
contribute one bilinear sample per output pixel); `indexed_texel_reads` counts
actual INDEX8 loads (four for a base bilinear sample, and all indexed levels
across trilinear/anisotropic probes); generated RGB/Q16 mip reads are not
counted; `fallback` indicates an exact-renderer fallback. Tile-local counters
are summed after workers finish.

### P6 exact-baseline and adapter comparison snapshot

The Release capture used 474 P2 and 222 P5 presentations per renderer. Both
exact runs matched their complete retained baseline records; both enhanced
runs preserved the exact palette on every captured frame. The enhanced path
submitted without exact fallback. Indexed differences are expected for these
opt-in geometry/filtering settings and are reported instead of being treated as
exact parity:

| Scene | Indexed frames equal / total | Palette frames equal / total | Exact p50 / p95 (us) | Enhanced p50 / p95 (us) | Baseline |
|---|---:|---:|---:|---:|---|
| P2 | 0 / 474 | 474 / 474 | 6,943 / 7,155 | 13,659 / 17,985 | matched |
| P5 | 3 / 222 | 222 / 222 | 6,948 / 7,840 | 7,327 / 13,098 | matched |

Repeated exact and enhanced sequences were byte-identical across their full
common lengths. The enhanced P2 p50 present interval was 1.97x the exact
interval in this capture; P5 was 1.06x. These QPC intervals include the
unpaced replay, D3D presentation, recording/file I/O, and host scheduling. They
are whole capture-path observations, not isolated rasterizer benchmarks or a
general performance guarantee. P2's measured cost remains a performance risk
for the enhanced default; users can select exact mode, and the scene adapter
still needs workload-specific optimization evidence.

The exact P2 palette-transition and P5 water-motion sample pairs were converted
to PNG and visually inspected. They show the configured enhanced output next
to the exact baseline; the raw index/palette hashes remain the authoritative
checks for exact-mode compatibility.

## Historical measurement snapshot before V1 texture views

On the AMD Ryzen 5 3600 host (12 logical processors), the Release benchmark
reported the following medians. Timing covers renderer setup, preparation,
binning, rasterization, and resolve; the counter pass is outside the timed
region.

| Output | Serial | 8 workers | Paired speedup |
|---|---:|---:|---:|
| 320x200 | 8.1595 ms | 2.0599 ms | 4.2383x |
| 640x400 | 31.7163 ms | 7.5148 ms | 4.1685x |
| 1280x800 | 132.3075 ms | 29.7085 ms | 4.4663x |

All worker-count checksums remained identical. This earlier snapshot predates
the V1 descriptor work; the same-run comparison below is the relevant timing
check for this change.

### V1 descriptor change comparison

On the same AMD Ryzen 5 3600 host, a one-run Release benchmark before and after
the descriptor change produced these p50 frame times. The benchmark workload
uses the existing legacy 256x256 submit path, so it checks compatibility-path
overhead and does not measure generic V1 sampling performance.

| Output | Serial before → after | Change | 8 workers before → after | Change |
|---|---:|---:|---:|---:|
| 320x200 | 8.3556 → 8.6163 ms | +3.1% | 1.7903 → 1.9506 ms | +8.9% |
| 640x400 | 32.8680 → 35.7881 ms | +8.9% | 7.8076 → 8.9405 ms | +14.5% |
| 1280x800 | 126.0107 → 128.2732 ms | +1.8% | 27.8416 → 28.6212 ms | +2.8% |

Checksums matched before/after at each scale and across worker counts. This
single-run comparison showed +1.8% to +14.5% changes, with noticeable variance
at 640x400. Because this workload exercises the legacy view and the sample count
is limited, the timing does not establish whether the descriptor change caused
the differences. Benchmark the V1 generic path with representative scene
descriptors after wiring asset loaders before making a filtering-cost claim.

The renderer is implemented in `port/platform/enhanced_renderer.cpp` and is
linked only into `VOODKA_REFERENCE`. `object_rasterizer.asm` submits camera-space triangle
records through the C ABI. The Demo compatibility source
`port/demo/voodka/compatibility/enhanced_renderer_stub.asm` keeps the production
and exact assembly validation link graphs self-contained.

Per-scene render-contract descriptor and resource-view assembly is implemented
in `port/platform/enhanced_scene_frame_contract.cpp`. The renderer retains one
fixed-size `ContractStorage` instance so descriptor pointers remain valid for
the frame; building it performs no heap allocation and occurs once at scene
frame start.

Generated mip layout and chain construction are implemented in
`port/platform/enhanced_generated_mip_builder.cpp`. The builder reads the
renderer-owned palette snapshot through an explicit `PaletteQuantizer` input;
the renderer retains cache-key policy, frame-budget reservation, and cache
insertion.
