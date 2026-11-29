# Sprite Rendering, Blending, and Compositing Architecture

## Purpose and evidence

This report records the source-grounded baseline review of the original DOS
renderer and the active Windows x64 port's 2D image, sprite, palette, and
composition paths. That review was read-only and predates the implementation
described below. The inventory and limitations after the as-built update are
historical baseline findings; consult the target architecture document and
current source for the implemented design.

The two rendering contracts must stay distinct:

- The exact path is an 8-bit indexed renderer whose visible result depends on
  the framebuffer indices, the active 6-bit DAC palette, and the exact order
  of scene operations. It is the compatibility target for the DOS production.
- The reference renderer can replace 3D geometry with enhanced software
  rasterization and optionally produce RGBA output. Its scene-owned 2D effects
  still mostly mutate the legacy indexed framebuffer directly.

At the time of that baseline review, the project had a useful set of
specialized indexed operations, but no shared sprite command or compositor.
Keyed sprites, masks, palette-bank effects, phase overlays, and palette fades
are separate scene-owned operations. That specialization preserves historical
behavior, but it also leaves clipping, coverage semantics, ordering metadata,
and enhanced-output integration inconsistent.

## As-built implementation update (2026-11-26)

The active port now has a shared software sprite module and a compatibility
adapter for the legacy indexed sprites. The original assessment below describes
the pre-integration state; this section describes the current implementation.

| Responsibility | Current implementation | Source |
| --- | --- | --- |
| Versioned assets and commands | Immutable non-owning V1 views describe INDEX8, MASK8, RGBA8, and premultiplied linear RGBA16 sources; palette identity/epoch, encoding, alpha/key mode, affine transform, clip, sampling, blend, tint, layer ordinal, and optional depth are explicit. Static size and offset checks protect the C/NASM ABI. | [software_sprite_compositor.h](../port/engine/core/render/software_sprite_compositor.h) |
| Scalar compositor | Validates byte ranges and strides, inverse-maps affine transforms with double precision, steps coordinates in Q32.32, clips to half-open rectangles, samples nearest/bilinear/Mitchell bicubic/trilinear, and composites in premultiplied linear UNORM16. It includes color-key and coverage-mask semantics, source-over, named blend modes, configurable factors, tint, and optional depth test/write. | [software_sprite_compositor.cpp](../port/engine/core/render/software_sprite_compositor.cpp) |
| Sprite mip cache | Owns content and palette-epoch-aware keys, thread-safe shared chain retention, an 8 MiB payload cap, and LRU eviction. Mip texel decoding/building remains with the compositor. | [software_sprite_mip_cache.h/.cpp](../port/engine/core/render/software_sprite_mip_cache.h) |
| Indexed compatibility kernel | Bounded INDEX8 copy, color-key, and modulo index-offset operations have a scalar oracle and a NASM implementation with runtime SSE2/AVX2 dispatch and scalar tails. The scene include defines the shared record and submit macro. | [software_sprite_blit.asm](../port/engine/core/render/software_sprite_blit.asm), [software_sprite_compositor.inc](../port/engine/core/render/software_sprite_compositor.inc) |
| Scene adapters | P1/P2/P3/P4/P5/P8 submit their existing keyed or index-offset sprite operations through the shared bounded kernel. P3 retains key 0x60; the other migrated keyed sprites retain key 0. P6 bump mapping and P7 phase/water mixing remain their authored indexed effects. | [P1](../port/demo/voodka/scenes/p1/eye_glass_scene.asm), [P2](../port/demo/voodka/scenes/p2/temple_city_scene.asm), [P3](../port/demo/voodka/scenes/p3/tunnel_wiggles_scene.asm), [P4](../port/demo/voodka/scenes/p4/processor_showcase_scene.asm), [P5](../port/demo/voodka/scenes/p5/torus_village_scene.asm), [P8](../port/demo/voodka/scenes/p8/scene_helpers.asm) |
| Enhanced composition | The reference renderer records the migrated legacy sprite operations with palette snapshots. At frame composition it checks that the recorded operations reproduce the final indexed image and that their palettes still match; only then does it resolve the binary-alpha sprites into the completed sRGB scene image after geometry and before post-filtering. Failure, overflow, an unrecorded indexed write, or palette mismatch selects the indexed compatibility result. | [enhanced_renderer.cpp](../port/platform/enhanced_renderer.cpp), [aa_post_filter.cpp](../port/platform/aa_post_filter.cpp) |
| Batching | Small batches use direct ordered composition. Larger batches use stable submission-order 32x32 tile bins with disjoint tile ownership and worker execution. The current enhanced adapter bounds pending legacy commands to 64. | [enhanced_renderer.cpp](../port/platform/enhanced_renderer.cpp) |

The current enhanced scene adapter uses the exact binary-coverage palette
resolve fast path for the migrated legacy sprites. It avoids the former
full-frame linear sprite scratch image. The general scalar API is available for
smooth transforms, fractional alpha, masks, depth, and additional blend modes,
but current P1-P8 scene adapters do not submit those new artistic operations.
The exact renderer stays indexed and preserves the existing sprite key,
index arithmetic, operation order, frame cadence, and DAC palette behavior.

The current pipeline is:

```mermaid
flowchart LR
    A[Indexed or RGBA asset view] --> B[Scene submits bounded legacy record or V1 command]
    B --> C[Validate, clip, choose scalar or specialized kernel]
    C --> D[Exact path: ordered INDEX8 writes plus original palette]
    C --> E[Enhanced path: record legacy operation and palette snapshot]
    E --> F[Geometry frame plus final indexed frame]
    F --> G{Indexed replay and palette match?}
    G -->|yes| H[Resolve binary-alpha sprites into completed sRGB image]
    G -->|no| I[Use indexed compatibility result]
    H --> J[Post-filter and present]
    I --> J
```

Validation completed for this update: exact captures for P1-P8 match all eight
checked-in scene-entry index-plus-palette fixtures byte-for-byte. The Release
scene/parity suite also passed. These facts establish host exact-route parity
at the recorded checkpoints, not DOS hardware output parity. The enhanced
scene benchmark and remaining integration limits are recorded in
[the target architecture's as-built status](SOFTWARE_SPRITE_COMPOSITING_TARGET_ARCHITECTURE.md#as-built-implementation-status).

## Pre-integration end-to-end pipeline (baseline)

1. The positional manifest at
   [VODKA.TXT](../demoscene-absence-voodka-master/CODE/LINKER/VODKA.TXT)
   identifies headerless payloads in the packed archive. The archive stores
   offsets and lengths, not image dimensions, alpha, or a palette binding.
   The consuming scene supplies those interpretations. See
   [ASSET_FORMATS.md](ASSET_FORMATS.md#L26) and its notes on transparent-key
   conventions at [line 172](ASSET_FORMATS.md#L172).
2. A scene loads archive views into the shared arena and interprets selected
   bytes as 8-bit palette indices. Animation state, frame cadence, destination
   origin, transparency key, and active palette are scene state.
3. Scene assembly mutates the 320x200 indexed target in call order. Depending
   on the scene, that target is the logical backbuffer, a scene screen such as
   P3's skrin, or an intermediate indexed image. A skipped key leaves the
   previous destination value intact; every copied index replaces it.
4. Scene code performs explicit framebuffer copies, page changes, palette
   updates, retrace waits, and presentation calls. These events are interleaved
   with rendering and affect the visible result. The frame and palette are
   therefore a coupled output pair, not independent assets.
5. In exact indexed presentation, the D3D11 presenter uploads the index plane
   and palette, expands each DAC RGB6 component to 8-bit with
   (component * 255 + 31) / 63, then samples the palette using the index plane.
   The index and palette upload path is in
   [engine_d3d11_presenter.cpp](../port/engine/platform/win32/engine_d3d11_presenter.cpp#L340)
   and [its palette conversion](../port/engine/platform/win32/engine_d3d11_presenter.cpp#L710).
6. The enhanced renderer can retain indexed output or write an RGBA scene
   output. RGBA post-filters operate after color resolution. The current
   scene-owned sprite blitters are not uniformly part of that RGBA composition
   stage; see the confirmed gap below.

Conceptually, the current path is:

**manifest and raw indexed assets → scene-owned decode/view and animation →
ordered indexed geometry/effects/sprite writes → indexed image plus DAC
palette → exact indexed presentation or enhanced output conversion/filtering →
integer-scaled window presentation**

There is no general-purpose runtime sprite queue between scene logic and the
framebuffer. The reference scene pass plan is descriptive metadata; its header
states that scene routines retain execution ownership
([scene_pass_plan.h](../port/demo/voodka/reference/scene_pass_plan.h#L11)).

## Pixel, asset, and color contracts

### Indexed source data

- The logical display is 320x200, one byte per pixel: 64,000 index bytes.
- The common animated sprites are tightly packed 64x64 frames (4,096 bytes
  each); other source images include 64x50 logo frames, full-screen indexed
  plates, and 160x100 water images.
- Image payloads generally have no file header. Width, height, stride,
  frame count, palette, and transparent key are inferred from the scene and
  archive index. Those properties are not intrinsic to the byte plane.
- Palette data is separate and scene-owned. A key value is a draw convention,
  not an alpha field in the asset. Index zero can be visible when the operation
  does not test it.

The existing [2D asset catalog](2D_ASSET_CATALOG.md#L74) records zero as the
key for P1, P2, P4, P5, P8, and P7 overlays, and 0x60 for the P3 sun.
[ASSET_FORMATS.md](ASSET_FORMATS.md#L234) lists the P3 sprite stack and
coordinates. That distinction is material: a universal zero-key blitter
would render the P3 background color as opaque, while a universal 0x60 key
would erase valid pixels from the other sprites.

### Color and blending meaning

The renderer primarily composites palette indices, not RGB colors:

| Operation | Actual meaning | Continuous alpha? |
| --- | --- | --- |
| Keyed sprite copy | If the source index is not the operation's key, copy that byte to the destination. | No; coverage is binary. |
| P7 phase mix | Select the nonzero overlay index, otherwise retain the base index. | No; this is a key-select operation, not alpha blending. |
| P1 logo color adjustment | Skip zero, then add 240 to the source index in an 8-bit register before writing. | No; this changes a palette address. |
| P3 dual-texture material | Add texture/light indices modulo 256, then use the resulting palette index. | No; this is index arithmetic. |
| P6 mask bank selection | A nonzero mask adds 128 to the selected bump-map index. | No; it selects a palette bank. |
| Fade and flash | Change the active RGB6 DAC palette while leaving framebuffer indices in place; some flash routines present and wait between palette states. | No per-pixel alpha. |
| Opaque textured triangles | Write one palette index per covered pixel; scene-specific texture/index operations apply before the store. | No texture alpha in the described source formats. |

There is no general sprite source-over, additive RGB, subtractive RGB, or
premultiplied-alpha path in the legacy indexed compositor. Historical
brightness, color mixing, and transparency effects are implemented by index
arithmetic, masks, palette changes, or direct byte selection. A future
true-color blend must be a separate, explicit enhanced-renderer operation;
relabeling these byte operations as alpha blending would change their meaning.

## Pre-integration implementation inventory

The table separates sprite-like overlays from full-screen indexed effects.
Coordinates and order below describe the active port code; the original scene
assembly remains the behavioral reference.

| Scene | Implementation and source data | Coverage, transform, and order |
| --- | --- | --- |
| P1, oko + szklo | Four archive logos are selected using scene timing and drawn by [eye_glass_scene.asm](../port/demo/voodka/scenes/p1/eye_glass_scene.asm#L669). The scene also applies three full-screen dissolve masks. | Logo index 0 is skipped; other indices are offset by 240 and written directly. The logos overlay the indexed scene output. The dissolve masks gate existing pixels and synthesize palette indices; they are not sprite alpha. The logo selection table intentionally reproduces a late-phase read into adjacent defaults, so changing its bounds or state mapping needs exact-output evidence ([selection logic](../port/demo/voodka/scenes/p1/eye_glass_scene.asm#L345)). |
| P2, swiatynia city | 36 64x64 frames from klatki.dat, drawn by [temple_city_scene.asm](../port/demo/voodka/scenes/p2/temple_city_scene.asm#L648). | Key 0; fixed origin (254,141), so the 64-row linear extent reaches row 204 and five source rows lie below the visible target. It is drawn after the VR world pass and before the frame is presented. |
| P3, tunel + wygibasy | 36 64x64 frames from s2.dat, drawn by [tunnel_wiggles_scene.asm](../port/demo/voodka/scenes/p3/tunnel_wiggles_scene.asm#L1721). | Key 0x60; fixed origin (254,142), so the 64-row linear extent reaches row 205 and six source rows lie below the visible target. The tunnel, rolling screen, and sun are composed into the scene's indexed screen before copy/presentation. The scene also uses a custom dual-texture/index-add path rather than the common sprite operation. |
| P4, processorek Nevosolek | 15 64x50 logo frames from logo_a.dat, drawn by [processor_showcase_scene.asm](../port/demo/voodka/scenes/p4/processor_showcase_scene.asm#L2333). | Key 0; fixed origin (255,4), after the mesh draw. Non-key pixels replace the indexed target. Its tull image outro is a full-screen indexed image and palette transition, not a sprite layer. |
| P5, torus ustep village | 19 64x64 frames from 2world.inc, drawn by [torus_village_scene.asm](../port/demo/voodka/scenes/p5/torus_village_scene.asm#L798). Intro plates w1..w4 are full-screen indexed copies. | Sun key 0 at (254,141), after world/water composition. Intro plate bytes replace the target while scene palette fades run. Water/reflection operations have separate scene-specific buffers and sampling rules. |
| P6, gratki | [bump_mapped_face_scene.asm](../port/demo/voodka/scenes/p6/bump_mapped_face_scene.asm#L82) executes a full-screen indexed bump-map effect using a source image and jaszczur mask. | Not a sprite blit. A nonzero mask adds 128 to the selected index, switching palette bank. The inner traversal uses neighbor samples and scene-defined bounds. |
| P7, gratki + woda | Seven 160x100 image/palette phases are mixed by [palette_blend.asm](../port/demo/voodka/scenes/p7/palette_blend.asm#L14) from [water_ripple_scene.asm](../port/demo/voodka/scenes/p7/water_ripple_scene.asm#L102), then fed to the water ripple and upscale path. | Nonzero overlay indices replace the base; zero keeps the base. This is binary index selection, implemented with scalar and AVX2 paths, not alpha blending. Water uses two ripple pages and a 2x output expansion with draw/update/present cadence. |
| P8, nad czerwonym lampa | 19 64x64 frames from log.inc, drawn by [scene_helpers.asm](../port/demo/voodka/scenes/p8/scene_helpers.asm#L1136). | Key 0; fixed origin (254,-2). The sun overlays mesh faces before later scene control/fade and presentation. The loop has no clip rectangle. The last.dat outro is a 320x199 indexed image revealed in slices with palette transitions. |

The keyed main 3D textures are also indexed, but they are not sprites: shared
TXTR, P2/P5 VR-world, P3 dual-texture, and P4/P8 face rasterizers write opaque
indices in their own traversal order. The existing
[renderer architecture inventory](RENDERER_ARCHITECTURE.md#L1175) provides
additional asset and frame-lifecycle detail.

## Pre-integration composition order and synchronization

The effective layer order is currently the order of assembly calls and
explicit frame/palette operations. There is no general layer sorting or sprite
depth test:

- P2/P4/P5/P8 draw their sun or logo after 3D geometry. These are screen-space
  overlays and always win where their source index is not transparent.
- P1's logo and dissolve operations are phase-driven. A palette update can
  change the appearance of already-written indices without changing the image.
- P3 composes the tunnel, rolling screen, and sun in a scene-owned screen,
  then copies/presents that screen. Moving the sun across the copy boundary
  changes the output.
- P7 selects the current image phase and palette, draws the current water
  page, calculates the next page, and then advances the page/presentation
  sequence. Drawing after the page update would change the frame.
- Palette fades and flashes are time-visible operations. In particular,
  [palette_operations.inc](../port/demo/voodka/compatibility/palette_operations.inc#L56)
  changes per-channel palette values, while [pal_flash](../port/demo/voodka/compatibility/palette_operations.inc#L112)
  explicitly presents selected states around retrace waits.

ModPos selects scene phases and sprite frames; VBL/retrace state advances
animation and gates presentation. A compositing refactor must preserve both
the operation order and which palette snapshot is paired with each presented
frame.

## Source-confirmed baseline limitations and defects

### Duplicated scene-local blitters

P2, P3, P4, P5, and P8 each contain their own 64-byte-wide keyed copy loop,
frame selection, destination address arithmetic, and scene-specific animation
state. P1 uses a different variable-sized logo loop with index remapping. P7
has its own full-image nonzero-select operation. Similar-looking code thus
does not share a common contract for key value, stride, clipping, color
operation, or target surface. Fixes and optimizations can drift between
scenes.

### Clipping is implicit in asset contents

The sprite loops use fixed linear origins and do not clip a source rectangle
against the 320x200 target. Static inspection of every current frame in the
four edge-crossing sets found the off-screen source strips to be transparent:

- [KLATKI.DAT](../demoscene-absence-voodka-master/CODE/LINKER/DANE/KLATKI.DAT)
  rows 59..63 are all key 0 for every P2 frame at y=141.
- [S2.DAT](../demoscene-absence-voodka-master/CODE/LINKER/DANE/S2.DAT)
  rows 58..63 are all key 0x60 for every P3 frame at y=142.
- [2WORLD.INC](../demoscene-absence-voodka-master/CODE/LINKER/DANE/2WORLD.INC)
  rows 59..63 are all key 0 for every P5 frame at y=141.
- [LOG.INC](../demoscene-absence-voodka-master/CODE/LINKER/DANE/LOG.INC)
  rows 0..1 are all key 0 for every P8 frame at y=-2.

Thus the current raw payloads supply a safety condition for those specific
edge pixels. The safety is not enforced by the rasterizer or asset metadata.
Changing an image, key, origin, or frame count could turn a formerly skipped
out-of-range write into memory corruption or a neighboring-framebuffer write.
The current scan is a static byte inspection, not a runtime memory-safety test.

### Transparency and blend terminology are underspecified

An indexed zero is opaque unless the particular operation tests it. P3 uses a
different key. P7's “mix” is a conditional byte select. P1/P3/P6 palette
index arithmetic is not RGB blending. These are valid historical techniques,
but there is no type or shared declaration that prevents a caller from pairing
the wrong key, palette, or operation with an asset.

The reference [scene_pass_plan.cpp](../port/demo/voodka/reference/scene_pass_plan.cpp#L39)
uses a zero-index coverage policy for keyed draws, and its operation mapping
returns that policy for logo, sun, and phase-mix steps
([lines 115-121](../port/demo/voodka/reference/scene_pass_plan.cpp#L115)).
That metadata cannot express P3's 0x60 sun key. The plan is descriptive rather
than the execution scheduler, so this is a contract/diagnostics mismatch; the
active P3 assembly blitter still tests 0x60.

### Enhanced RGBA output can omit late indexed sprites

The enhanced renderer's geometry end-frame path creates the RGBA geometry
output before the scene's later direct indexed sprite writes. In
[preparePresentFrame](../port/platform/enhanced_renderer.cpp#L1522), when an
enhanced frame is ready and no scene compatibility profile is supplied, it
returns the geometry presentation result at
[line 1570](../port/platform/enhanced_renderer.cpp#L1570) before rebuilding
RGBA from the final indexed framebuffer. The presenter coordinator then
chooses an available RGBA frame
([d3d11_presenter_coordinator.cpp](../port/demo/voodka/reference/d3d11_presenter_coordinator.cpp#L592)).

The compatibility profiles are not registered for P2, P4, P5, or P8, while
those scenes draw sprites after geometry. Therefore explicit RGBA enhanced
output can present a pre-overlay geometry image for those scenes. The default
indexed route is not affected. P1/P3 profile routes can resolve the final
indexed target, but that conversion necessarily maps their enhanced geometry
through the palette and discards higher-precision color already produced.

This is a pipeline integration defect, not evidence that every enhanced mode
is wrong. It should be fixed by making 2D operations part of enhanced frame
composition, not by special-casing individual scenes in the presenter.

### Depth and pixel precision are intentionally limited

Legacy sprites have no depth value or z-buffer interaction; they are drawn
after geometry as screen overlays. That is correct for the existing authored
assets. Adding a depth test without scene-provided world anchors and a declared
depth policy would make behavior less faithful.

The exact path retains one byte of index precision and RGB6 palette entries.
Palette-index arithmetic wraps or selects banks in index space; it is not
equivalent to RGB arithmetic. Interpolating indices or applying color filters
before palette lookup can combine unrelated colors. Any filtered or
true-color blend must first resolve the palette and must declare its color
space and alpha convention.

### Performance is mostly unmeasured for sprite kernels

The keyed loops are small, contiguous source scans with short destination
rows; no source-grounded profile shows them to be a frame bottleneck. Their
branch-per-pixel key check is a reasonable low-cost baseline at this
resolution. The P7 16,000-byte phase mix already has scalar and AVX2 kernels;
the existing renderer modernization report records a 25.70x median speedup
for that specific operation and host
([CPU_RENDERER_MODERNIZATION.md](CPU_RENDERER_MODERNIZATION.md#L65)).
That result does not predict a sprite-blit speedup or a whole-demo frame-time
gain.

Likely costs of a generalized implementation would be command recording,
palette resolution, conversion, and extra full-frame memory traffic, rather
than the 4 KiB copy itself. Performance work should preserve specialized
contiguous kernels and use representative scene measurements before adding
SIMD, run lists, or extra intermediate buffers.

## Proposed target architecture

Use one explicit 2D operation model with separate exact-indexed and enhanced
color backends. Share metadata, ordering, clipping, diagnostics, and operation
definitions; do not force every scene into one generic pixel shader.

### 1. Immutable indexed asset descriptors

Add descriptors in Engine/Demo asset boundaries that state:

- width, height, row stride, frame count, frame byte size, and arena view;
- index format and palette identity or palette bank;
- transparency as an explicit mode: opaque, keyed index with a key value, or
  mask plane;
- intended sampling policy and optional pivot/origin convention.

The descriptor must refer to existing raw bytes without rewriting the archive.
Scene-owned state continues to choose animation frame and timing. Validate
that the frame extent fits the asset, that stride covers width, and that
key/palette declarations match the source inventory.

### 2. Ordered sprite and image commands

At the scene composition boundary, represent each 2D operation as an
immutable command with source descriptor/frame, destination surface, signed
destination rectangle, clip rectangle, operation, palette snapshot or
identity, and stable submission ordinal. Use explicit operation kinds:

- opaque indexed copy;
- keyed indexed copy;
- indexed offset or bank selection;
- nonzero-select indexed mix;
- mask-gated indexed transform;
- palette event;
- enhanced RGBA source-over or other explicitly requested RGB operation.

The command order follows the original scene call order. The command list
records the scene phase and VBL/ModPos that produced it for replay and
diagnostics. Do not sort screen overlays by depth.

### 3. Shared clipping and specialized indexed kernels

Implement clipping once at command setup: intersect the destination rectangle
with the target clip, then derive source start and row span. Keep the inner
loops specialized and contiguous. Retain scalar reference kernels for exact
byte oracles, and add architecture-dispatched vector kernels only when
benchmarks show a win. The existing P7 scalar/AVX2 separation is a useful
pattern.

The exact backend must preserve the original arithmetic, key comparisons,
palette timing, call order, and visible 320x200 result. Clipping is a safe
equivalent for pixels outside the target only after tests show those pixels
never affect another scene buffer or the original's observable state. Keep
legacy oddities such as P1's late logo selection as explicit compatibility
policy until captures prove a safe simplification.

### 4. Enhanced scene-color composition

For enhanced RGBA output, establish a scene-color target after enhanced
geometry, then apply ordered 2D commands before post-AA and presentation.
Palette-index sprites resolve their index through the palette snapshot and
use binary key coverage. True alpha is accepted only when supplied as data or
explicitly authored by an effect. Use premultiplied alpha for RGBA
source-over and a documented linear-light blend calculation; retain point
sampling as the pixel-art default. Optional filtering must resolve indices to
colors before filtering and must not interpolate palette indices.

Keep the indexed target as the exact/fallback output and compatibility
evidence. For effects that mutate an indexed scene after geometry, either
provide a paired deterministic operation for the enhanced scene-color target
or mark the scene as indexed-compatibility output. Do not silently present an
RGBA buffer from before the effect. Palette events must update the color
resolution at the same ordered point at which the indexed path changes DAC
state.

This composition point belongs before FXAA or other post-process filters. It
also provides one place to ensure overlays are included in frame recording,
diagnostics, and presentation.

### 5. Execution ownership and module boundaries

- Engine owns reusable descriptor validation, rectangle clipping, scalar and
  SIMD indexed kernels, RGBA blend math, palette resolution helpers, and
  low-overhead operation timing.
- Demo owns P1-P8 asset meaning, key values, scene animation, palette events,
  and source-authored order. It submits explicit operations without giving up
  each scene's scheduling behavior.
- Platform owns final scene-color target allocation, enhanced post-processing,
  format conversion, and presenter synchronization.

Replace the current descriptive pass plan only when the new operation stream
can also describe actual execution. Until then, label metadata as expected
behavior and validate it against submitted commands. Avoid a second scheduler
that can drift from the assembly call sites.

## Prioritized migration checklist and acceptance criteria

The work below is proposed only; nothing in this checklist was implemented
for this report.

| Priority | Action | Acceptance criteria |
| --- | --- | --- |
| P0 - contract baseline | Capture deterministic exact indexed frames and 768-byte palettes at representative sprite frames, transition boundaries, and palette events for P1-P8. Record source asset key, size, origin, order, target, and output hash. | The baseline can replay the same VBL/ModPos sequence and compare both index plane and palette. Include P1's late logo phase and the P3 0x60 key case. |
| P1 - data descriptors | Add immutable descriptors for current sprite sets and full-screen indexed images. Validate dimensions, stride, frame count, asset extent, palette binding, and coverage mode. | Every current sprite and image has a source-backed descriptor. The P3 key remains 0x60; key zero is not inferred as transparent for opaque images. Invalid extents and missing palette identities fail during preparation, before rendering. |
| P2 - shared indexed kernels | Add scalar clipped copy, key copy, index transform, mask-bank, and nonzero-select kernels; route scene operations through them while preserving scene timing and order. | Synthetic fixtures cover all four screen edges, negative origins, one-pixel clips, fully clipped images, padded stride, each key, and wraparound index arithmetic. Exact output compares byte-for-byte against P0 for all frames and palette events. No out-of-target write is possible for any signed origin. |
| P3 - actual operation stream | Make the reference pass/diagnostic model consume the operations that execute, including arbitrary key values, palette events, target surface, and submission order. | Plan metadata and executed commands agree for every scene. The P3 key mismatch is representable and rejected if a descriptor/command key differs from the asset contract. Instrumentation proves overlays occur after the intended geometry/effect pass and before present. |
| P4 - enhanced RGBA composition | Composite indexed sprites and image operations into enhanced scene color before post-AA; implement explicit RGBA blend kinds and palette snapshots. | Captures from all eight scenes show every expected overlay. In particular, P2/P4/P5/P8 RGBA frames include their sun/logo, and P1/P3 overlays are present without accidentally quantizing the enhanced geometry unless the scene explicitly selects compatibility output. FXAA sees the composited frame. Pixel fixtures verify transparent, opaque, half-alpha, and blend-space results within one 8-bit output step of the declared formula. |
| P5 - visual compatibility | Review paired exact and enhanced captures at key VBL/ModPos points, including logo changes, sun animation, dissolves, phase mixes, water transitions, flashes, and outros. | Exact indexed output has zero differing pixels and zero palette-component differences from P0 at every sampled point. Enhanced changes are reviewed as intentional visual changes; nearest-neighbor indexed assets remain crisp and alpha edges have no key-color halos. |
| P6 - performance qualification | Benchmark representative 64x64 keyed sprites, P1 variable-size logos, full-screen copies, P7 phase mixes, and complete scene frames on a named host. Compare scalar and dispatched kernels. | Report median and p95 time by operation and by scene. No more than 5% p95 CPU-frame regression versus the same-build baseline for exact scenes; enhanced composition stays within its declared 70 Hz budget on qualified hardware. SIMD or run-list paths are kept only when end-to-end measurements improve. |
| P7 - lifecycle and fallback | Verify allocation, palette changes, scene transitions, enhanced failure fallback, frame recording, resize, and shutdown with the new surfaces/commands. | No stale palette or frame data crosses scene boundaries; fallback presents a complete indexed frame; RGBA and indexed frame captures correspond to the same VBL/ModPos; no extra full-frame copy is introduced without a measured reason. |

### Visual regression matrix

At minimum, regression captures should include:

- P1: each logo, both sides of each dissolve threshold, and the late logo-table
  compatibility phase.
- P2/P3/P5/P8: first, middle, and last animated sprite frames; all four
  screen-edge regions; overlay before and after palette changes.
- P4/P8: logo/sun overlay over representative geometry and each indexed
  picture-outro boundary.
- P6/P7: mask bank boundaries, all seven P7 phase images/palettes, water page
  alternation, and flash/fade boundaries.
- Every exact capture stores both 64,000 index bytes and 768 palette bytes.
  Compare each separately; a matching screenshot alone can conceal index or
  palette drift.
- Every enhanced capture checks layer order, key coverage, palette snapshot,
  post-AA ordering, and final presentation. Use the deterministic source
  frame plus scene/VBL/ModPos identity rather than timing-only screenshots.

## Trade-offs and migration risks

- **Byte fidelity versus abstraction:** a shared exact kernel can reduce
  duplication, but changing index arithmetic, call order, palette timing, or
  scene-specific state can break the DOS-compatible image. Keep the original
  output as the oracle and migrate one operation class at a time.
- **Indexed versus RGBA semantics:** indexed keying is exact and compact.
  RGBA allows true alpha and better filtering but requires a palette snapshot,
  a defined blend space, and an extra color target. Conversion should happen
  once at the composition boundary, not repeatedly per sprite.
- **Clipping versus historical memory behavior:** clipping protects the
  framebuffer, but any source operation that intentionally targets an
  intermediate or adjacent region must declare that target explicitly.
  Verify the destination object and bytes before replacing linear legacy
  placement with a screen clip.
- **Layer metadata versus execution:** descriptive pass plans are not enough.
  If metadata claims a key or order different from the executed assembly,
  diagnostics may certify the wrong contract. The operation stream must be
  authoritative or be cross-checked against actual calls.
- **Performance versus generality:** a command abstraction that allocates,
  converts, or copies the whole 64 KB frame for every small sprite could cost
  more than the specialized loop. Use fixed-capacity or arena-backed commands,
  row clipping, and measured kernels; avoid heap allocation in the frame loop.
- **Depth semantics:** current sprite assets are screen-space overlays. A
  future world-space billboard feature should be a separate explicit policy
  with scene-provided depth and occlusion data, not a hidden change to existing
  overlays.
- **Reference-only quality changes:** true alpha, linear-light blend, and
  filtered sprites are enhanced-renderer features. They must not alter the
  exact indexed path or be inferred as part of original DOS fidelity.

## Related references

- [Renderer architecture and per-scene effect inventory](RENDERER_ARCHITECTURE.md)
- [Target architecture for the shared software compositor](SOFTWARE_SPRITE_COMPOSITING_TARGET_ARCHITECTURE.md)
- [Asset formats and palette/key conventions](ASSET_FORMATS.md)
- [2D asset catalog and indexed previews](2D_ASSET_CATALOG.md)
- [CPU renderer kernel and benchmark boundaries](CPU_RENDERER_MODERNIZATION.md)
- [Enhanced renderer command-line and output modes](ENHANCED_RENDERER.md)
- [Palette flash timing](FLASH_EFFECTS.md)
