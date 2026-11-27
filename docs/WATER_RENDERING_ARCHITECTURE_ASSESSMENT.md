# Water Rendering Architecture Assessment

- **Review date:** 2026-11-27
- **Scope:** the original DOS water effects and their native x64 port in P2, P5, and P7.
- **Status:** source inspection and architecture proposal only. No implementation code was changed, and no tests or benchmarks were run for this review.

## Executive summary

The engine does not have one water renderer. It has three authored effects with different field sizes, source images, output targets, palette rules, and timing:

| Scene | Existing effect | Output |
| --- | --- | --- |
| P2, swiatynia city | Screen-space displacement of a 320×200 indexed picture, with intensity encoded by palette-index multiplication | An opaque 320×80 strip over a copied 320×200 backdrop |
| P5, torus ustep village | A 128×128 ripple field writes a 256×256 indexed texture; a separate mirror pass ORs a cropped screen image into that texture | A texture consumed by the P5 3D world water polygon |
| P7, gratki + woda | A 160×100 ripple field distorts a phase-specific indexed picture and expands each sample to 2×2 output pixels | An opaque full-screen indexed frame |

P2, P5, and P7 share the signed 16-bit ripple recurrence in one NASM macro. They do not share resource ownership, border handling, injection, texture sampling, shading, rasterization, or a water command API. P7 also has a separate scalar/AVX2 phase-image mixer; that kernel is not used for its per-frame ripple update or draw.

The most urgent source-confirmed defect is in the port's P5 texture expansion. Its last output row writes 256 bytes beyond the 64 KiB water texture. The port allocates the first ripple page directly after that texture, so this write changes the first 256 bytes of the page. P5 also reads beyond the 128×128 ripple pages while calculating gradients on the last row and column. Those reads happen to remain inside the large arena, but they consume unrelated adjacent data rather than a declared edge value.

Enhanced rendering improves the P2 and P5 3D geometry route, but it does not replace the water simulation or scene-owned indexed effects. P5's water texture is sampled as part of the generic world geometry path; P7 remains an indexed phase mixer and water kernel. The current division is appropriate for fidelity, but it leaves no reusable, bounds-described water subsystem for enhanced quality or systematic profiling.

The recommended direction is an explicit compatibility boundary:

1. Keep exact indexed behavior, frame order, palette changes, and music cues isolated in the classic path.
2. Make water fields, source assets, edge rules, output targets, and timing explicit resources and parameters.
3. Route enhanced water through reusable CPU simulation, sampling, shading, and composition modules. Preserve an indexed compatibility profile where authored palette arithmetic is part of the effect.
4. Optimize only after water-specific measurements and exact scalar-reference comparisons exist.

## Scope, evidence, and confidence

The review inspected the original files under CODE, the active port under port/demo and port/engine, the asset and enhanced-renderer documentation, and the existing validation source/CTest registrations. The read-only release and reference-source mirrors were not changed.

Findings below use three evidence classes:

- **Confirmed behavior:** directly visible in the source or documented asset format.
- **Confirmed bounds defect:** follows from the source pointer arithmetic and allocation order; the write/read extent is determinable without running the application.
- **Risk requiring a capture or runtime check:** ownership or undefined-edge behavior differs by source inspection, but the actual visible result is not established here.

Existing tests are described from their source and registration only. This review does not claim that they were run, nor that Windows captures qualify physical DOS/EOS behavior.

## Current implementation inventory

### Shared ripple arithmetic

The only shared water simulation primitive is [water_ripple_step.inc](../port/engine/core/render/water_ripple_step.inc#L1-L23). It is an inline NASM macro used by the P2, P5, and P7 update loops. Each call site still owns the page selection, dimensions, traversal, bounds, and damping parameter.

The macro evaluates the four signed 16-bit neighbors with word arithmetic, arithmetic-shifts the resulting word right by one, subtracts the old value in the destination page, subtracts an arithmetic-shifted damping term, and writes the resulting word. The word operations wrap modulo 65536. Scene specializations are:

| Scene | Field and active update region | Vertical byte stride | Damping shift |
| --- | --- | ---: | ---: |
| P2 | 320×200 words; 318×80 interior beginning at word 321 | 640 | 6 |
| P5 | 128×128 words; 126×126 interior beginning at word 129 | 256 | 6 |
| P7 | 160×100 words; 158×98 interior beginning at word 161 | 320 | 4 |

This is a compatibility recurrence, not a shared water feature abstraction. For exact output, preserve the operation order, word wrap, arithmetic shifts, and update cadence. A wider accumulator or floating-point reformulation would change output values.

### P2: reflective-floor picture

The original control loop is [CODE/P2/WATER/WATER](../demoscene-absence-voodka-master/CODE/P2/WATER/WATER#L21-L84), with the recurrence and raster code in [WATER.PM](../demoscene-absence-voodka-master/CODE/P2/WATER/WATER.PM#L1-L106) and the drop path in [TAB](../demoscene-absence-voodka-master/CODE/P2/WATER/TAB). The port's scene orchestration is [temple_city_scene.asm](../port/demo/voodka/scenes/p2/temple_city_scene.asm#L723-L825), and its raster/update routines are [reflective_floor_water.inc](../port/demo/voodka/scenes/p2/reflective_floor_water.inc#L53-L211).

At entry, P2 loads water.abc as a 320×200 backdrop, absence.dat as the displaced picture, and absence.pal. It copies the backdrop to the indexed frame every iteration. The water routine writes 320×80 pixels at screen rows 61 through 140. For each pixel it derives vertical and horizontal gradients from neighboring field values, offsets the picture lookup, computes an 8-bit intensity from the vertical gradient, multiplies the indexed source byte by that intensity, and stores the high product byte. This is a palette-index effect; it is not alpha compositing or a physical reflection.

Each frame injects a 3×2 group of 0xFF bytes into the first field page at offsets from the P2 water table. The cursor advances by at least one step and otherwise by half the most recent retrace delta. The screen backdrop and strip are drawn, the other page is updated, the page counter advances, and the loop waits/presents before checking ModPos. P2's water interval exits after ModPos 0x073F.

The port intentionally clamps the displaced row to 0..199 where the DOS code used a wrapped table index and read adjacent memory. The final picture offset is still reduced to 16 bits. The source comments in the port explicitly describe this compatibility boundary and its arena-safe but asset-unbounded read.

There is adjacent P2 water-related allocation residue. The original main-scene entry allocates two 128×128 pages and a 256×256 waterWorld before rendering ([P2.AS^](../demoscene-absence-voodka-master/CODE/P2/P2.AS%5E#L96-L104)). The page slots are later allocated again at 320×200 by the P2 water wrapper; source search finds no intervening reads or writes to those initial pages. The port omits those first 128×128 allocations. P2 still allocates a waterWorld selector for texture slot zero, and the port labels that slot unused ([temple_city_scene.asm](../port/demo/voodka/scenes/p2/temple_city_scene.asm#L164-L176)). Treat the first pair as dead allocation based on current references, and validate the texture-slot claim against all loaded object material indices before removing the retained waterWorld resource.

The P2 drop path consumes P2/WATER/TAB. The similarly named P2/TABLICA3 is not the table included by the original water module; the port's dedicated table conversion records this distinction in [temple_city_water_drop_table.asm](../port/demo/voodka/scenes/p2/temple_city_water_drop_table.asm#L1-L5).

### P5: mirror bake and water texture

The original P5 page setup and frame order are in [P5.AS^](../demoscene-absence-voodka-master/CODE/P5/P5.AS%5E#L145-L195); the water update and texture expansion are in [WATER.PM](../demoscene-absence-voodka-master/CODE/P5/WATER.PM#L1-L102), with drops in [RIP](../demoscene-absence-voodka-master/CODE/P5/RIP#L1-L14) and [TABLICA3](../demoscene-absence-voodka-master/CODE/P5/TABLICA3). The port is in [torus_village_scene.asm](../port/demo/voodka/scenes/p5/torus_village_scene.asm#L165-L190) and [water_texture_ripple.inc](../port/demo/voodka/scenes/p5/water_texture_ripple.inc#L1-L230).

P5 loads do_water, a 128×128 indexed picture, and uses a 128×128 signed-word ripple field. Per frame it draws the torus scene, copies a 256×200 crop of the just-rendered screen into waterWorld rows 25 through 224, masks the copied pixel to five bits, and ORs it with the existing waterWorld byte. It then renders the world; the water polygon samples that indexed texture through the world material path. After the world draw, drawWaterTorusUstepVillage writes a displaced 2×2 expansion into waterWorld, and calculateWaterTorusUstepVillage injects a drop and advances the ripple field. The resulting texture is therefore consumed by the world before the next texture update.

P5's mirror operation is not a general reflection renderer. It is a fixed crop plus a five-bit OR merge into an indexed texture. There is no per-pixel alpha. The existing water texture and the new crop participate in the same byte-level merge; the code does not clear the destination before each crop. The repeated texture and frame order may be intentional art direction, so the exact path should retain it unless reference captures establish a different intended rule.

The drop include writes byte values at offset +0, +1, and +256; it writes +256 a second time rather than +257. The cursor wraps through 128 table entries and advances once per update. This duplicated poke is present in the original and retained by the port.

The source image is 16 KiB, while the port intentionally wraps the calculated picture offset to 16 bits. A wrapped index can therefore address bytes past do_water in the arena. This reproduces the original flat-memory read model for those extreme-gradient cells, but it is not a bounded asset lookup.

### P7: phase mixer and full-screen water

The original phase control and page state are in [P7.AS^](../demoscene-absence-voodka-master/CODE/P7/P7.AS%5E#L20-L90), with the phase mixer later in the same file and the raster/update in [WATER.PM](../demoscene-absence-voodka-master/CODE/P7/WATER.PM#L1-L102). The one-byte drop path is [WODA](../demoscene-absence-voodka-master/CODE/P7/WODA#L1-L9). The port splits this across [water_ripple_scene.asm](../port/demo/voodka/scenes/p7/water_ripple_scene.asm#L61-L138), [water_ripple.inc](../port/demo/voodka/scenes/p7/water_ripple.inc#L27-L207), [water_phase_table.asm](../port/demo/voodka/scenes/p7/water_phase_table.asm), and [palette_blend.asm](../port/demo/voodka/scenes/p7/palette_blend.asm#L1-L78).

P7 has a 160×100 signed-word field and draws 160×99 cells into a 320×200 indexed screen, producing a 2×2 block per sample. The scene uses one water palette and seven phase pairs. At each phase transition it loads a phase picture and an initial field, copies the field seed to page one, and builds a 160×100 indexed picture. The picture mixer is keyed replacement: a nonzero overlay byte wins; zero selects the base image. The mixer has scalar and AVX2 implementations and runtime selection. It is palette-index selection, not alpha blending.

The water draw derives displacement and intensity from field gradients, clamps picture row and column to the source dimensions, multiplies the sampled index by intensity, and stores the high product byte to four screen pixels. Phase palette flashes and ModPos thresholds preserve the authored color/timing sequence. Each frame injects a one-byte drop using the retrace delta, draws, updates the other page, increments the page counter, waits/presents, and then checks the phase cue.

P7's 99-row output bounds are deliberate. A 100th row would write two bytes beyond the 64,000-byte frame; the port fixed and documented an earlier port overrun. The port allocates 640 extra bytes per ripple page, but the current 99×160 draw's final +320-byte neighbor access remains within the declared 160×100 field. That padding appears unnecessary by pointer arithmetic; confirm with boundary instrumentation before removing it.

### Asset and palette formats

The shipped indexed assets and sizes are listed in [ASSETS.md](ASSETS.md#L50-L110) and [ASSET_FORMATS.md](ASSET_FORMATS.md#L432-L502). P2 uses 64,000-byte 320×200 images and a 768-byte VGA palette. P5 uses a 16,384-byte 128×128 picture plus a 256×256 water texture in the arena. P7 uses 16,000-byte 160×100 phase pictures, 32,000-byte 160×100 signed-word phase seeds, and a VGA palette. These assets carry authored palette indices, not RGBA pixels or alpha channels.

The active runtime water implementations found in source are P2, P5, and P7. Other files under CODE/WATER are older partial asset scraps; the complete runtime data is in the archive inputs, as noted in [ASSETS.md](ASSETS.md#L258-L264). They should not be mistaken for additional runtime water paths.

## End-to-end pipelines and composition order

The port keeps water inside the scene's ordered frame work. These diagrams show the observed source ordering, not an independent scheduler.

### P2

~~~mermaid
flowchart LR
  A[Load water.abc, absence.dat, absence.pal] --> B[Set indexed palette and allocate two fields]
  B --> C[Inject drop into page 1]
  C --> D[Copy water.abc to 320x200 frame]
  D --> E[Displace absence.dat and shade 320x80 strip]
  E --> F[Update opposite ripple page]
  F --> G[Advance page and wait / present]
  G --> H{ModPos through 0x073F?}
  H -->|yes| C
  H -->|no| I[Exit water phase]
~~~

There is no per-pixel depth test in this screen-space phase. The copied backdrop is the underlay and the water strip overwrites it.

### P5

~~~mermaid
flowchart LR
  A[Render torus image] --> B[Crop screen and OR five-bit indices into waterWorld]
  B --> C[Render 3D world using current waterWorld texture]
  C --> D[Displace do_water into 2x2 indexed texture]
  D --> E[Inject drop and update opposite ripple page]
  E --> F[Advance camera by retrace delta; wait / present]
  F --> G{ModPos through 0x1B3F?}
  G -->|yes| A
  G -->|no| H[Exit P5]
~~~

The current world draw reads waterWorld before D updates it, so the polygon observes the texture from the preceding water-update iteration. The 3D polygon gets the world renderer's normal material/depth behavior; the water simulation itself has no depth buffer.

### P7

~~~mermaid
flowchart LR
  A[Load phase picture, field seed, and palette phase] --> B[Keyed overlay/base image mix]
  B --> C[Inject one-byte drop]
  C --> D[Displace and shade 160x99 cells]
  D --> E[Write 2x2 blocks to indexed frame]
  E --> F[Update opposite ripple page and advance page]
  F --> G[Wait / present and query ModPos]
  G --> H{Phase cue or 0x203F exit?}
  H -->|next cue| A
  H -->|same phase| C
  H -->|exit| I[Return]
~~~

P7's phase image mix happens once per phase, while water draw/update occurs each displayed frame. Palette flash behavior is ordered around those phase transitions.

## Exact arithmetic and color model

The recurrence is an integer, two-page damped ripple update. For each destination cell, let the four neighbors come from the source page and let the destination page contain the older center value. The implementation is equivalent to:

~~~text
s = wrap16(wrap16(wrap16(up + down) + left) + right)
v = wrap16(arithmetic_shift_right(s, 1) - old_center)
next = wrap16(v - arithmetic_shift_right(v, damping_shift))
~~~

The exact NASM operation order is authoritative. Arithmetic right shift rounds negative odd values toward negative infinity, and the 16-bit adds/subtracts wrap. P2/P5 use damping shift 6; P7 uses shift 4. The loop updates once per rendered frame, not according to elapsed physical time.

For P2 and P7, the two principal draw terms are:

~~~text
du = arithmetic_shift_right(horizontal_gradient, 3)
dv = arithmetic_shift_right(vertical_gradient, 3)
intensity = (128 - vertical_gradient) modulo 256
output_index = high_byte(source_index * intensity)
~~~

P5 uses the same basic displacement/shading pattern but reduces the output to a five-bit index with an additional mask. The scene-specific coordinate origin and byte/word arithmetic remain part of the legacy profile.

Color behavior is intentionally not conventional alpha blending:

- P2 and P7 multiply palette indices by an intensity byte and store the high product byte. This is the original artistic palette lookup behavior; index values are not linear-light luminance.
- P5's mirror bake masks screen indices to five bits and ORs them into waterWorld. Its displaced texture output is also masked to five bits.
- P7's phase mixer chooses one of two indexed bytes based on whether the overlay byte is zero.
- None of the three water assets contains alpha. The water draw writes opaque pixels/indices.
- VGA palette flashes change the mapping from indices to colors. They are ordered display state, not pixel overlays.

For these reasons, applying sRGB conversion, linear interpolation of index bytes, or generic source-over blending to the exact path would be incorrect. Enhanced output may resolve palette entries to colors and perform filtering/shading in linear light, but only after the source palette's DAC conversion has been defined and only under an explicit enhanced profile.

## Classic and enhanced renderer boundary

The classic renderer must preserve the current indexed path and scene timing. P2, P5, and P7 have distinct behavior by design; sharing a recurrence is safe, but folding their rendering formulas, drop writes, palette updates, or border rules into one unconfigured routine is not.

The enhanced renderer currently improves P2 and P5 world geometry. The current contract in [ENHANCED_RENDERER.md](ENHANCED_RENDERER.md#L19-L23) states that the scenes retain ordered water, picture, palette, mirror, and ripple passes. Its scene table says P5's torus, mirror bake, water polygon, ripple update, and palette passes keep scene order, while P7 remains an indexed phase mixer/ripple effect with source sampling and page timing intact ([P2](ENHANCED_RENDERER.md#L62), [P5](ENHANCED_RENDERER.md#L65), [P7](ENHANCED_RENDERER.md#L67)).

The render contract names WATER_DRAW, MIRROR_BAKE, and RIPPLE_UPDATE operations. The P5 pass plan orders object draw, mirror bake, world draw, water draw, ripple update, and state update. These pass records describe the intended sequence, while the scene assembly still performs the work and owns its arena offsets. In P5, WATER_DRAW is texture generation after the world draw; it is not the same operation as rendering the water polygon. The pass metadata does not describe typed water resources, byte extents, source/destination hazards, or an executable water graph.

The improved geometry path is useful to P5, but its filtering policy must respect indexed texture semantics. Interpolating index bytes directly can invent palette entries. A higher-quality enhanced sampler should resolve the four source indices through the active palette, convert colors to the selected working space, filter colors, then shade/composite. The exact profile should retain the current integer-index formulas.

## Findings: defects, limits, and technical debt

### P0: P5 water texture writes into the next field page

This is confirmed by output bounds and allocation order:

1. P5 allocates 65,536 bytes for waterWorld, followed immediately by 32,768-byte page one and page two in [torus_village_scene.asm](../port/demo/voodka/scenes/p5/torus_village_scene.asm#L173-L183).
2. drawWaterTorusUstepVillage starts its output pointer at waterWorld. It traverses 128 rows, advances the destination by 512 bytes per row, and writes at offsets +256 and +512 within each source cell in [water_texture_ripple.inc](../port/demo/voodka/scenes/p5/water_texture_ripple.inc#L124-L147) and [the output loop](../port/demo/voodka/scenes/p5/water_texture_ripple.inc#L201-L215).
3. On source row 127, the second output row spans offsets 65,536 through 65,791. Those 256 bytes alias the first 256 bytes of page one because page one immediately follows waterWorld.

The original uses the same 2×2 output stores, but allocates both pages before waterWorld. The port therefore makes the overflow hit a live ripple page directly. The overwritten region is read as part of the next full 128×128 water draw. Its visible effect has not been isolated here, but the write is deterministic and should be treated as a memory corruption defect.

**Required resolution:** define a 256×256 destination extent, make every output store in-range, and guard the destination with canary bytes in a test. Capture exact P5 before changing the edge result. The undefined row beyond the texture is not a valid texture pixel and should not be emulated by corrupting a field page.

**Status (2026-11-27):** resolved by checklist item P0.3. The invalid second output row of source row 127 is skipped, and `water.p5_bounds` proves the declared texture bytes are unchanged; see [`WATER_RENDERING_SYSTEM_ARCHITECTURE.md`](WATER_RENDERING_SYSTEM_ARCHITECTURE.md#14-implementation-record-p03-2026-11-27).

### P1: P5 ripple draw reads missing right/bottom halo samples

P5 allocates each field as exactly 128×128 signed words ([torus_village_scene.asm](../port/demo/voodka/scenes/p5/torus_village_scene.asm#L182-L183)). The draw traverses all 128×128 cells and reads [rsi+256] and [rsi+2] for gradients ([water_texture_ripple.inc](../port/demo/voodka/scenes/p5/water_texture_ripple.inc#L149-L163)). For the last row/column these addresses are beyond the page. The next arena allocation can supply the observed values, so the result depends on adjacent state rather than a declared edge condition.

**Required resolution:** give the field a declared halo or use an explicit border rule. Keep the exact interior recurrence and in-bounds output unchanged; compare edge pixels against captured P5 frames and test with guard pages/canaries.

**Status (2026-11-27):** resolved by checklist item P0.3. Both pages now carry declared 256-byte halos initialized from the previously adjacent bytes, so the draw stays in range while the in-range texture output is byte-identical.

### P1: P5 picture reads are bounded by 16 bits, not by the asset

The P5 draw masks the calculated picture offset with 0xFFFF before reading do_water ([water_texture_ripple.inc](../port/demo/voodka/scenes/p5/water_texture_ripple.inc#L184-L193)). The asset is only 16,384 bytes. Large displacements can read beyond it, although the 16-bit wrap prevents a large x64 pointer from being formed. This matches the source's flat-memory behavior for extreme cells, but it is not a defined texture addressing mode.

**Required resolution:** declare the asset extent and select an explicit legacy edge policy versus enhanced clamp/wrap/mirror sampling. Instrument how often the current P5 field produces indices >=16,384 before changing exact output.

**Status (2026-11-27):** addressed by checklist item P0.4. The exact rule is named `LEGACY_WRAP16_TOROIDAL`; a deterministic probe corpus produced 92,105 asset-exceeding indices out of 524,288 samples (17.568%). The enhanced rule is `WRAP_MODULO_ASSET` and stayed in range for every sample.

### P2: shared P2/P7 page counter differs from original state ownership

The original P2 wrapper declares its own page counter in [CODE/P2/WATER/WATER](../demoscene-absence-voodka-master/CODE/P2/WATER/WATER#L5-L12); original P7 declares its own counter in [P7.AS^](../demoscene-absence-voodka-master/CODE/P7/P7.AS%5E#L20-L30). The port instead places one global nPage in [shared_water/water_state.asm](../port/demo/voodka/scenes/shared_water/water_state.asm#L1-L16), and both P2 and P7 consume it. P7 re-seeds page one for each phase but does not visibly reset the shared page counter at scene entry.

The shared-state comment says the counter is shared to preserve parity/allocation behavior. The code alone does not establish whether a complete sequence happens to enter P7 with parity that matches its independent original counter. This is a confirmed ownership difference and a visual-parity risk, not a proven capture mismatch.

**Required resolution:** compare P7 entered after full P2 playback with P7 entered alone at identical ModPos, VBL, and phase seed. Give every scene/effect an explicit page state, initialized as its original owner was, unless parity captures prove a deliberate shared contract.

**Status (2026-11-27):** ownership resolved by P1.3. P2, P5, and P7 each own a 24-byte state record with page and drop cursor, reset at scene entry; the shared `nPage` is gone. An isolated P7 replay reproduces the frozen `p7_entry` hash exactly. Full-playback and isolated captures still differ in retrace-driven drop timing, so a strict identical-VBL comparison remains open (see the system architecture record).

### P2: legacy picture lookup can leave the asset

The P2 port clamps the displaced row, but wraps the combined row/column picture offset to 16 bits and starts the source pointer at row 60 ([reflective_floor_water.inc](../port/demo/voodka/scenes/p2/reflective_floor_water.inc#L16-L21), [sample path](../port/demo/voodka/scenes/p2/reflective_floor_water.inc#L164-L187)). The address remains inside the 64 MiB arena but can exceed the 64,000-byte absence.dat asset. This is a preserved legacy-style adjacent-memory read for extreme gradients, not a bounded image sample. The port's documented clamp already changes behavior where the original read undefined adjacent DOS memory ([KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md#L397-L400)).

For exact compatibility, keep the current behavior as an explicitly named boundary policy and retain capture evidence. For enhanced water, use a bounded sampler and a selected clamp, wrap, mirror, or border color mode.

**Status (2026-11-27):** addressed by checklist item P0.4. The exact rule is named `LEGACY_WRAP16_ROW60_CLAMP`; the probe measured 86,657 asset-exceeding addresses out of 819,200 samples (10.578%). The enhanced rule `WRAP_MODULO_ASSET` produced zero out-of-asset addresses.

### P5: duplicate gradient calculations in the draw hot loop

Lines 149–155 of water_texture_ripple.inc calculate differences, then lines 158–163 reload the same samples and calculate the same differences again. The first values are overwritten before use. This adds redundant loads and arithmetic to all 16,384 output cells per frame. The code comments indicate the second block was added to preserve scratch registers; register allocation can retain the original sample once without recomputing it.

**Required resolution:** remove the duplicate work only with byte-for-byte scalar output checks across boundary and randomized field data. Benchmark this kernel independently and then in P5 playback.

### P5: mirror accumulation semantics are implicit

The mirror pass masks to five bits and ORs into waterWorld without clearing the destination ([torus_village_scene.asm](../port/demo/voodka/scenes/p5/torus_village_scene.asm#L417-L439)). Since the same texture is also rewritten by water shading later in the frame, the next mirror bake sees persistent texture contents. This is a confirmed dataflow, but it is not possible to infer from code alone whether the resulting bit accumulation is a defect or part of the authored look.

**Required resolution:** capture several consecutive P5 frames with the water pass isolated, record old and new texture bytes, and preserve OR as an explicit exact operation. An enhanced profile may offer replace, masked merge, or blend only as a separately selected behavior.

**Status (2026-11-27):** classified by checklist item P0.5 as `VK_WATER_P5_MIRROR_OR_TRANSIENT_V1`: the OR feeds the world draw in the same frame and all 51,200 mirrored bytes are rewritten before presentation, so it does not accumulate across frames. The exact rule is preserved.

### P7: extra page padding appears unused

P7 allocates 32,000 + 640 bytes per page ([water_ripple_scene.asm](../port/demo/voodka/scenes/p7/water_ripple_scene.asm#L164-L171)). Its draw iterates 99 rows and 160 columns, and the maximum vertical neighbor access is row 99 of the 160×100 field; the maximum horizontal access also remains in that field ([water_ripple.inc](../port/demo/voodka/scenes/p7/water_ripple.inc#L117-L196)). The extra 1,280 total bytes therefore appear unnecessary. This is a small memory cost, and removal should follow a guard-page test rather than precede one.

### Broader architecture and visual limits

- There is no reusable water-field object, bounded texture view, or scene-neutral surface command. Shared offsets in water_state.asm are global storage slots, not ownership or dependency contracts.
- Simulation, drop injection, phase selection, rasterization, and presentation are interleaved in three assembly scene modules. A scene change can alter the page state, asset pointer, palette, or timing contract without a type/API boundary.
- P2 is an opaque screen-space effect, P5 is a world texture/mirror effect, and P7 is a full-screen indexed effect. They have no common alpha, transparency, reflection, or refraction model.
- None implements physically based water, Fresnel response, environment/refraction depth, normal-map lighting, or temporal filtering. These are missing capabilities, not defects in the authored DOS effects.
- P2 and P7 run outside the 3D depth buffer. P5's polygon gets world depth behavior, but its reflection bake and height-field draw are independent of the 3D depth buffer.
- Source assets are indexed and palette changes can alter displayed colors without changing frame pixels. Any regression system must hash both pixel indices and palette state.
- ModPos chooses phases; VBL waits and retrace deltas drive frame pacing and some drop cursors. The wave recurrence itself advances once per rendered frame. Moving enhanced simulation to elapsed-time ticks would change animation speed unless the legacy profile keeps the old cadence.
- The source pass plan names water operations but does not declare resource extents or read/write dependencies. P5's operation name also obscures that its post-world WATER_DRAW step writes the next water texture, not the polygon.

## Performance assessment

The hot work is small in absolute resolution but fully scalar in the water draw and recurrence loops:

| Scene | Per-frame scalar work visible in source | Other per-frame traffic |
| --- | --- | --- |
| P2 | 25,600 water samples; 25,440 ripple updates | 64,000-byte backdrop copy |
| P5 | 16,384 water samples and 15,876 ripple updates | 51,200-byte mirror crop read/OR/write |
| P7 | 15,840 water samples and 15,484 ripple updates | Four output stores per sample |

These counts come from loop bounds, not measured timings. They do not establish that water is a whole-frame bottleneck; P2/P5 also render 3D worlds, and no water-specific timing profile was run.

The likely optimization targets are:

1. P5's duplicate gradient loads/subtractions, which are objectively redundant.
2. P2's full-frame backdrop copy if measurement shows it matters; it is simple and contiguous, so the copy may already be efficient.
3. Scalar recurrence and per-pixel draw kernels, which have regular field scans and are candidates for row-based SIMD.
4. P5's displaced source lookup, which is data-dependent and can have poorer locality than the field walk.
5. P7's 2×2 output stores and per-pixel coordinate clamps.
6. Repeated setup and state resolution in scene assembly. This is less important than reducing memory traffic and should be optimized only after profile data.

P7's phase-image mixer already has scalar and AVX2 paths. The CPU renderer self-test checks their equality/guard writes, and the Release benchmark includes the mixer. These results do not cover the per-frame P7 water draw, the shared ripple recurrence, or P2/P5. The existing [water_ripple_step_selftest.cpp](../port/tools/validate/water_ripple_step_selftest.cpp) cross-checks the arithmetic macro for P2/P5/P7 specializations, but not full buffer boundaries or rendered water pixels.

Do not introduce worker threads for these 320×200-era kernels without measurement. At these sizes, dispatch and synchronization can cost more than the field update. Enhanced high-resolution output may justify row-tile jobs, but they must preserve deterministic page updates and scene ordering.

## Proposed target architecture

The target is a CPU-only water subsystem with a strict legacy adapter and a reusable enhanced path. It should remain small enough for the three current effects; it does not need a general fluid framework.

~~~mermaid
flowchart TD
  P[Scene water profile and timing cue] --> C[Water pass command]
  C --> R[Resource views: field, source, palette, target, depth]
  R --> S[Water simulation kernel]
  R --> T[Displacement and texture sampler]
  T --> L[Shading and indexed/RGBA composition]
  S --> X[Explicit ping-pong state and border policy]
  L --> O[Screen or indexed texture target]
  O --> V[Scene pass graph and presenter]
  P -. exact profile .-> E[Legacy arithmetic and palette adapter]
  E --> O
  P -. enhanced profile .-> N[Enhanced CPU sampler and material shading]
  N --> O
~~~

### Module responsibilities

| Module | Owns | Does not own |
| --- | --- | --- |
| WaterEffectProfile | Dimensions, source/output formats, damping, displacement scale, border and palette rules, frame/tick policy, exact/enhanced selection | Scene sequencing or asset lifetime |
| WaterResourceView | Pointer, byte length, row stride, sample format, field extent, optional halo, palette identity | Allocation or implicit arena-neighbor access |
| WaterFieldStepper | Scalar reference recurrence and specialized row kernels; source/destination pages and explicit border behavior | Picture sampling or presentation |
| WaterDropEmitter | Drop table, cursor, write pattern, amplitude/byte-lane semantics, and cursor clock | Field stepping |
| WaterSurfaceRasterizer | Screen/texture target, clipping, displacement, filter, intensity or normal shading, and output conversion | Simulation state |
| IndexedPaletteSampler | Index lookup, exact byte-domain effects, palette resolution for enhanced color filters | Wave-field ownership |
| WaterPassGraph | Ordered resource reads/writes and dependencies such as P5 mirror bake → world read → water texture update | Scene-specific cue data |
| WaterDiagnostics | Bounds assertions in validation, per-pass time, pixels/cells touched, fallback and profile labels | Production frame policy |
| CpuWaterDispatch | Scalar reference and optional SSE2/AVX2 implementations selected after capability detection | Behavior changes based on CPU features |

An interface should express byte extents and formats instead of accepting bare arena offsets:

~~~text
WaterFieldView:
    int16 samples
    width, height, rowStrideSamples
    allocationBytes, haloLeft/Right/Top/Bottom
    borderMode

WaterSourceView:
    INDEX8 or RGBA8 pixels
    width, height, rowStrideBytes, allocationBytes
    palette reference when INDEX8
    sampleAddressMode

WaterSurfaceCommand:
    source, field, target
    output rectangle and clip
    displacement scale and coordinate origin
    filter and shading profile
    palette/index operation or RGBA blend operation
    optional depth-test/write policy
~~~

The scene passes these records; the engine validates extents before calling the row kernel. Scene-specific data remains in scene profiles, not hard-coded conditionals inside a general renderer.

### Exact compatibility profile

The exact profile should keep:

- The current int16 operation order and wrap behavior.
- Each scene's field dimensions, update region, damping shift, and frame cadence.
- Byte-level drop writes, including P5's duplicated byte poke until reference comparison authorizes a change.
- P2's palette, backdrop, strip placement, and currently documented undefined-edge policy.
- P5's index masking, mirror OR operation, crop rectangle, page order, and world texture latency.
- P7's zero-keyed phase composition, 99-row output, phase seeds, palette flashes, and ModPos boundaries.

Bounds fixes may change only writes or reads outside defined resource extents. Before changing such edges, capture the current port, record that the original DOS behavior depended on adjacent memory there, and make any chosen deterministic edge policy explicit. Keep exact in-bounds pixel and palette output byte-identical.

### Enhanced water profile

Enhanced rendering can add quality without reinterpreting the exact path:

- Keep simulation in a signed fixed-point height field; use float only for sampler/shading setup if profiling justifies it. The 320×200 era field does not need a GPU-style floating simulation.
- Compute normals from a documented gradient scale and use optional diffuse/specular/Fresnel terms only where the scene profile opts in.
- Use bilinear sampling by default for transformed enhanced water. Resolve indexed source texels through the current palette before interpolation; never interpolate palette indices as if they were colors.
- Perform enhanced color interpolation and alpha composition in linear light, then encode for the active output transfer. Keep a display-space legacy palette mode where matching the VGA-indexed look is more important than physically linear output.
- Use nearest sampling and the exact index formula for a pixel-faithful compatibility mode.
- Make border mode explicit: clamp, wrap, mirror, or authored border. Do not inherit adjacent arena bytes.
- Allow optional depth test for world-space water surfaces. Transparent enhanced water should normally test depth and avoid depth writes; opaque legacy indexed output keeps its existing overwrite behavior.
- Keep P5 mirror replacement/OR and current-frame versus previous-frame texture cadence as named options. Any modern reflection capture must be a separate enhanced feature.
- Add higher-order filtering only after bilinear quality and cost are measured. Bicubic filtering, anisotropic taps, temporal accumulation, and order-independent transparency are not needed for the current opaque indexed effects.

### Numerical and memory rules

- Use byte lengths and row strides in every resource view. Reject dimensions whose last possible access exceeds the view.
- Store the exact compatibility recurrence as a scalar oracle. SIMD must reproduce signed-word wrap and arithmetic shifts exactly.
- Use explicit halos or edge loads that do not over-read. A padded row pitch is acceptable if the visible field dimensions remain explicit.
- Use fixed-point UV coordinates for deterministic software sampling where practical. Enhanced sampling may use wider fixed point or double-precision setup, but must define rounding and be deterministic across worker counts.
- Keep page state per effect instance. Do not reuse one global page counter for unrelated scene lifetimes.
- Allocate scratch once for the scene/effect lifetime. Avoid per-frame allocation and copies of unchanged data.

## Prioritized implementation checklist

Each item is a future engineering action, not work performed by this assessment. Dependencies are explicit so bounds and reference behavior are settled before shared abstractions or SIMD kernels are added.

| Priority | Action | Dependencies | Acceptance criteria |
| --- | --- | --- | --- |
| P0.1 | Record P2, P5, and all P7 phase baselines with raw indexed frames, palette bytes, ModPos, retrace/VBL index, and frame number. Include isolated scene starts and full-sequence runs. | None | Repeated runs produce matching records for a fixed capture prefix; each baseline labels exact or enhanced mode and source binary revision. |
| P0.2 | Add P5 canary coverage around waterWorld and both ripple pages; test the current 128×128 maximum output/read addresses. | P0.1 | The test demonstrates the current texture spill and page-edge reads, and proves the guarded implementation performs no access beyond declared allocations. |
| P0.3 | Bound P5 texture writes to the allocated 256×256 extent and prevent the final row from corrupting page one. Preserve all in-range stores. | P0.1, P0.2 | Canary bytes remain unchanged; all in-range waterWorld bytes match the selected compatibility baseline; full P5 scene reaches its existing exit cue. |
| P0.4 | Give P5 the required source-page halo or explicit edge loads; bound do_water sampling to a declared 16 KiB view under an explicit legacy/enhanced address mode. | P0.1, P0.2 | Guard-page tests pass for all edge cells. Any legacy-versus-bounded edge differences are enumerated in a pixel diff and never read adjacent resources. |
| P0.5 | Measure baseline CPU time for each existing water pass using a high-resolution timer, without changing pass order or workload. | P0.1 | P2 copy/draw/update, P5 mirror/draw/update, and P7 mix/draw/update have repeatable median and p95 measurements with timing traces and CPU path recorded. |
| P1.1 | Verify P2/P7 page-counter ownership by comparing P7 standalone and after full P2 playback at matched phase seed and timing. | P0.1 | The comparison identifies whether page parity affects first-phase pixels. Scene state then starts with the same initial parity as its original owner; full-sequence P2/P7 pixel and palette baselines pass. |
| P1.2 | Add border and resource-extent validation for P2/P5/P7 field, source picture, target frame, and drop table. | P0.2 | Every loop's max/min byte address is asserted by a reference checker; intentional compatibility reads have a bounded deterministic backing view. |
| P1.3 | Capture and document P5 OR accumulation over multiple frames; record whether it is part of the intended style and preserve it in the exact profile. | P0.1 | Source and destination texture bytes for a short sequence are reproducible; exact operation is named and covered by a regression fixture. |
| P2.1 | Define WaterFieldView, WaterSourceView, WaterSurfaceCommand, and WaterEffectProfile with lengths, strides, formats, page ownership, border policy, and tick policy. | P0.3–P1.3 | P2/P5/P7 scene descriptors validate before rendering; invalid extents fail deterministically in validation builds. |
| P2.2 | Move page counters and drop cursors into scene/effect-owned state while keeping legacy frame ordering and initialization. | P1.1, P2.1 | P2/P5/P7 state is independent; isolated and full-sequence captures agree with their exact baselines and animation traces. |
| P2.3 | Keep a scalar reference stepper and route the three current recurrences through it or through compile-time-specialized wrappers. | P2.1 | P2/P5/P7 update pages are byte-identical to the old scalar macro for boundary and randomized int16 fixtures. |
| P2.4 | Remove the duplicate P5 gradient loads/subtractions and fold row/column address setup into a measured scalar water row kernel. | P0.1, P2.3 | P5 waterWorld output matches the scalar reference byte-for-byte, boundary canaries pass, and isolated water draw time improves beyond benchmark noise. |
| P3.1 | Make P2 backdrop/strip, P5 mirror bake/texture update, and P7 full-screen draw explicit pass commands with read/write resource declarations. | P2.1, P2.2 | Pass order matches current exact traces. Validation reports any read-after-write or out-of-view dependency, especially P5 mirror → world sample → texture update. |
| P3.2 | Replace global shared water offsets with owned resource handles while retaining arena-backed storage where useful. | P2.1, P2.2 | P2/P5/P7 resource lifetimes and sizes are visible at the scene boundary; no scene depends on another scene's offset slots. |
| P3.3 | Introduce bounded indexed sampling and explicit palette policies for exact and enhanced paths. | P2.1, P3.1 | Exact integer output stays byte-identical for in-range pixels. Enhanced bilinear samples resolve palette colors before interpolation and are deterministic. |
| P3.4 | Add an enhanced water shading profile for P5 and optional P2/P7 presentation, including linear-light filtering and explicit depth policy. | P3.1, P3.3 | Enhanced profiles improve selected visual quality under reviewed captures; exact output and timing remain unchanged; no direct index interpolation occurs. |
| P4.1 | Add SSE2/AVX2 row kernels for recurrence and water output only where a workload benchmark shows a benefit. Retain scalar fallback and runtime feature dispatch. | P0.5, P2.3, P3.3 | SIMD output is bit-identical for exact int16/index kernels, passes guard tests, and improves the targeted scene's measured water-pass time with confidence intervals that exclude noise. |
| P4.2 | Evaluate row tiles and worker jobs for high-resolution enhanced water; leave legacy 320×200 paths single-threaded unless measurement supports dispatch. | P4.1 | Single and multiworker output hashes match; synchronization cost is included; p95 pass time improves on the declared target workloads. |
| P4.3 | Add water-specific profiling counters and paired benchmarks for simulation, draw, mirror bake, palette mix, and complete P2/P5/P7 frame workloads. | P0.1, P0.5, P2.1 | Reports include CPU, SIMD path, dimensions, bytes touched, median/p95 time, frame pacing, and exact/enhanced mode. No performance claim relies on whole-demo FPS alone. |

## Validation and acceptance requirements

### Correctness tests

- Compare the shared scalar recurrence against an independent mathematical/reference implementation for all three strides and damping shifts, including negative values, word overflow, impulses, flat fields, and boundary cells.
- Test P5's complete water texture row layout with guard pages/canaries on both the output texture and page buffers.
- Test P2/P5/P7 source sampling at all four corners and with extreme gradients. An asset view must not read outside its declared byte count.
- Test each drop emitter against its original table and byte-write sequence, including P5's duplicated +256 write.
- Test P7 phase mixing for zero-keyed overlay behavior, scalar/AVX2 equality, unaligned starts, and tail lengths.
- Compare exact indexed frame bytes and full 768-byte palette state at defined ModPos/VBL checkpoints.
- Verify page state, cursor state, and scene transition state for isolated runs and full playback.

### Visual regression

For each water scene, retain representative frames at phase start, stable motion, palette transition, and exit. Compare both indexed pixels and palette bytes; a rendered PNG alone cannot distinguish palette changes from pixel changes. P5 additionally needs multiple consecutive frames so OR accumulation and texture latency can be observed.

Exact-path acceptance is byte-for-byte equality at all defined in-range output pixels and palette/timing state. Any current undefined edge reads or writes must be called out separately and become deterministic under the new bounded policy. Enhanced-path acceptance uses reviewed captures, stable palette-resolved differences, no clipping/guard artifacts, and deterministic repeated output for fixed timing input.

Playback checks must preserve ModPos phase boundaries, VBL/retrace sequence, presentation order, and audio/music alignment. A scene smoke or successful Windows run is not proof of physical DOS/EOS equivalence; DOS-specific qualification remains a separate gate.

### Performance benchmarks

Establish a baseline before optimization for:

- P2 copy, draw, and recurrence passes.
- P5 mirror crop, water texture draw, and recurrence passes.
- P7 phase mixer, draw, and recurrence passes.
- Full scene frame time at 320×200 and any enhanced output resolutions actually supported.

Use paired runs with identical assets, field seeds, timing traces, CPU affinity policy, and renderer mode. Report median and p95 CPU time, frame-time variance, throughput, bytes read/written, and selected kernel. A SIMD or threading change is accepted only if its output satisfies the relevant exactness rule and its targeted pass improvement exceeds measured noise. Compare CPU water-pass time separately from whole-demo frame rate.

## Trade-offs and migration risks

- **Exact compatibility versus bounds safety:** the DOS program can read and write flat memory beyond an asset or nominal texture. A Windows arena can make those addresses safe at process level while still reading or corrupting another resource. Keep exact arithmetic where values are defined; replace undefined adjacent-memory behavior with an explicit, captured edge policy.
- **Shared code versus authored variation:** reuse storage, sampling, and arithmetic modules, but keep P2/P5/P7 profiles independent. Making one generic shader with hidden scene branches would recreate the current coupling in a different layer.
- **Enhanced image quality versus palette intent:** palette-index multiplication and OR operations do not equal linear-light color operations. Enhanced profiles can resolve colors and shade physically, but must remain opt-in and be approved against scene captures.
- **Filtering versus source behavior:** bilinear filtering across raw indices is invalid. Palette resolve before filtering costs more but preserves meaningful color interpolation.
- **Fixed timestep versus music sync:** decoupling simulation from presentation can improve stability under load but changes the number of ripple steps at a given ModPos. Introduce a fixed-step accumulator only for an enhanced profile with recorded cue and audio alignment.
- **SIMD versus maintainability:** the int16 stencil is vectorizable, but lane wrap, signed shifts, row tails, and explicit borders must match the scalar oracle. Add an ISA-specific kernel only after the reference and benchmark exist.
- **Threading versus latency:** fields are small. Job scheduling may increase frame time at legacy dimensions. Prefer single-thread optimized rows until high-resolution measurements support tiles.
- **Modern effects versus art direction:** real reflections, Fresnel, and transparency are possible enhancements, not corrections to the existing pixel art. They should be separate profile options, not silent replacements.

## Source and validation references

- Shared ripple recurrence: [water_ripple_step.inc](../port/engine/core/render/water_ripple_step.inc#L1-L23)
- P2 source and port: [original wrapper](../demoscene-absence-voodka-master/CODE/P2/WATER/WATER#L21-L84), [original water arithmetic](../demoscene-absence-voodka-master/CODE/P2/WATER/WATER.PM#L1-L106), [port scene](../port/demo/voodka/scenes/p2/temple_city_scene.asm#L723-L825), [port renderer](../port/demo/voodka/scenes/p2/reflective_floor_water.inc#L53-L211)
- P5 source and port: [original allocation/frame order](../demoscene-absence-voodka-master/CODE/P5/P5.AS%5E#L145-L195), [original water routines](../demoscene-absence-voodka-master/CODE/P5/WATER.PM#L1-L102), [original drop include](../demoscene-absence-voodka-master/CODE/P5/RIP#L1-L14), [port allocation/frame order](../port/demo/voodka/scenes/p5/torus_village_scene.asm#L165-L190), [port water kernel](../port/demo/voodka/scenes/p5/water_texture_ripple.inc#L110-L215)
- P7 source and port: [original phase state](../demoscene-absence-voodka-master/CODE/P7/P7.AS%5E#L20-L90), [original field/draw routine](../demoscene-absence-voodka-master/CODE/P7/WATER.PM#L1-L102), [port phase and frame loop](../port/demo/voodka/scenes/p7/water_ripple_scene.asm#L61-L138), [port water raster](../port/demo/voodka/scenes/p7/water_ripple.inc#L27-L207), [port keyed mixer](../port/demo/voodka/scenes/p7/palette_blend.asm#L1-L78)
- Existing recurrence validation: [water_ripple_step_selftest.cpp](../port/tools/validate/water_ripple_step_selftest.cpp); CTest registration in [port/CMakeLists.txt](../port/CMakeLists.txt#L1635-L1646)
- Existing renderer path contract and scene policies: [ENHANCED_RENDERER.md](ENHANCED_RENDERER.md#L19-L23), [P2/P5/P7 rows](ENHANCED_RENDERER.md#L62-L67), [scene pass plan](../port/demo/voodka/reference/scene_pass_plan.cpp#L283-L380), [render operation enum](../port/demo/voodka/render/demo_render_contract.h#L55-L69)
- Existing asset dimensions and effect summary: [ASSETS.md](ASSETS.md#L50-L110), [ASSET_FORMATS.md](ASSET_FORMATS.md#L432-L502), [documented edge differences](KNOWN_DIFFERENCES.md#L397-L400)

