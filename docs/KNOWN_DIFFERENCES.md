# Known differences - port vs original

Validation is scene-level: the original 1996 release running in DOSBox 0.74-3
(SB16) vs the Windows x64 port, compared by timed screenshots against the
module's deterministic ModPos timeline. Evidence: `reference/captures/`.

For the complete source-level reconstruction of the processorek Nevosolek (P4) and nad czerwonym lampa (P8) scene
composition, geometry buffers, camera paths, palette/material assignments,
animation, rasterization, and outros, see docs/P4_P8_SCENES.md.

## Timing & synchronization

- **Scene sync: matches.** All eight part transitions in the port occur at
  the same module positions as the original (least-squares residual <= ~1.7 s
  ~ 18 rows over 4 minutes; `reference/captures/README.md` has the table).
  The Demo-owned `scene_catalog.def` provides each scene start and handoff;
  its selector mappings are validated against the original scene behavior.
  ModPos = (order<<8)|row, confirmed from the original's scene behavior.
- **Playback rate: the original plays ~5% slower.** Under DOSBox/SB16 the
  original's wall-clock scene times fit `W = B + M/0.950` (r = 0.950 vs
  the modern player's nominal ProTracker timeline). The demo stays internally in sync in
  both versions (scenes are ModPos-driven), so this shows only as absolute
  pacing/pitch. Leading hypothesis: DIAMOND programs the SB16 DSP time
  constant for the requested 44000 Hz and the SB16's nearest rate below is
  41667 Hz (TC=232) -> playback ~5.3% slow with a ~0.9 semitone pitch drop.
  Unverified without disassembling DIAMOND.OBJ (binary-only; EOS 2.07 source
  is not in the repo). The port plays the module as written at 44.1 kHz via
  its project-owned NASM tracker/mixer. The shipped and C++ reference products
  share this audio service; historical libxmp output is retained only as a
  frozen comparison record (see `AUDIO_ENGINE_IMPLEMENTATION.md`).
- **Frame rate: ~70 fps, like the original.** waitVbl is QPC-paced 70 Hz
  retrace emulation; the presenter uses immediate Present(0) (a former
  Present(1) vsync lock summed two clocks to ~31 fps). Per-frame deltas come
  from EOS-faithful wait_vbl semantics (ticks since the last call), so
  animation speed is frame-rate independent and matches the original.
- **Boot/precalc:** the original spends a few seconds in DOSBox on the FPU
  toonel precalc before the music starts; the port is effectively instant.

## Fixed divergences found by this validation (2026-08-04)

These were port bugs exposed by the first full playthroughs; all fixed and
covered by the test suite:

1. swiatynia city (P2) entry crash in full runs: 64-bit load of the dword `_file_addr`
   scooped oko + szklo (P1)'s `len`=81 into the high half (`mov rsi` -> `mov esi`).
2. torus ustep village (P5) mirror pass: 32-bit adds zeroed the upper halves of 64-bit pointers.
3. torus ustep village (P5) water: the sample index is 16-bit in the original (wraps mod 65536);
   the port's 32-bit math zero-extended negatives to +4 GB. Now `& 0xffff`,
   exactly the original's wrap.
4. torus ustep village (P5) `vk_vr_world_render_frame` call site: MS-ABI stack args were shifted +8, so
   the callee saw `trace=textury` and traced into the texture table instead
   of drawing.
5. torus ustep village (P5) `vodkasel`: selector base was the file pointer missing `_file_addr`
   and truncated to 32 bits -> garbage texture base.
6. `_scrSel` was never initialized; standalone parts (P5/P8) inherited a null
   screen selector. boot.asm now allocates it at Start32 like DEMO.AS^.
7. VR face painter sort was missing entirely: `DrawZielonyLudek` calls
   BITSORT's Sort per object per frame (sumZ pack, 4x4-bit radix descending,
   NaGut); now `pz_sort` in `object_rasterizer.asm`, with `prep_sort` (SortMem) called by
   swiatynia city/torus ustep village (P2/P5) init. Cross-checked by vr_object_draw.crosscheck.
8. EOS `wait_vbl` returned the absolute counter instead of the EOS delta;
   broke nad czerwonym lampa (P8)'s sun sprite (ran past the 19-frame table) and sped up every
   delta-driven animation. Dispatcher now returns the delta; nad czerwonym lampa (P8)'s sun_step
   clamp wraps robustly (the original's one-shot +-18 relied on ~1 deltas).
9. swiatynia city (P2) texture slots shifted: t[1]/t[2] were obrazek/t001; the original
   CODE/PART2 maps t[1]=t001, t[2..4]=t002, t[5]=env.
10. Presentation vs 60 Hz vsync (see above).

## Fixed divergences - asset-format audit (2026-08-05)

A full asset-format reverse-engineering pass (docs/ASSET_FORMATS.md) compared
every loader/decoder against the original sources and found these port bugs,
all fixed and verified by frame recording (`--record` + palette/pixel diff):

11. **tunel + wygibasy (P3) `make_pal` clamp semantics.** The port used a 32-bit `add eax,ebx`,
    so the `jns` negative-clamp tested bit 31 instead of bit 7: wrapped bytes
    128..255 passed through and `&63` mapped them to bright values where the
    original clamps to black (dark ramp levels 6..14). Fixed to the original
    8-bit `add al,bl`; recorded ramp now matches the original semantics for
    all 720 bytes (tn.pal region exact too).
12. **swiatynia city (P2) water stage was a different effect.** The port reused the gratki + woda (P7)-style
    water engine (160x100 field, 2x2 upscale) sampling `obrazek.dat`, cleared
    the screen to black, and never installed `absence.pal` - ~1.5 s of
    all-white frames. Now a faithful port of `P2/WATER/WATER.PM`
    (`port/demo/voodka/scenes/p2/reflective_floor_water.inc`): 320x200 int16 field, 318x80 sim, 320x80 1:1 strip
    at screen rows 61..140 sampling `absence.dat` over the `water.abc`
    backdrop, `absence.pal` installed via SetPal, drops from the correct
    `P2/WATER/TAB` table (`p2_watertab.asm`; the shared `P2/TABLICA3` copy is
    unreferenced by the original swiatynia city (P2) build). Verified: palette == absence.pal
    (768/768), live strip, correct backdrop.
13. **processorek Nevosolek (P4) tull-picture outro was never presented (moot).** The picture blit
    and the 64-step `pic_lo` fade + `brum` flashes ran, but no
    `vk_present_frame` occurred between the last 3D frame (~0x1200) and torus ustep village (P5)'s
    first frame (~0x1400). Presents were added (v_sync-paced fade steps,
    flash loop, wait loop) and verified (processorek Nevosolek (P4) was briefly removed and restored
    2026-08-06 with these presents intact) - the same fix lives on in nad czerwonym lampa (P8)'s
    outro.
14. **nad czerwonym lampa (P8) end screen was never presented.** Same class: the 3-slice last.dat
    reveal + `lopa`/`hopla` fades only touched the DAC/VGA memory in the
    original. Presents added (fades v_sync-paced, matching the original's
    pal_set retrace pacing); verified: slices -> fade-in -> 274-VBL hold ->
    fade to all-black -> exit 0.
15. **torus ustep village (P5) sun sprite was never loaded.** `vodka 72,sun` (P5.AS^:156) had no
    port equivalent; the sprite sampled the archive header. Added
    (`p5_sun`); verified animating 19-frame 2world.inc sprite on screen.
16. **torus ustep village (P5) water had no drops.** The original's `RIP` include injects a drop
    into `_bufor1` every `calculateWater` call (crawling `P5/TABLICA3`);
    the port had none, so the water surface was static. Added to
    `water_texture_ripple.inc`, including the original's duplicated `[esi+256]` poke bug
    and odd byte offsets; table converted as `port/demo/voodka/scenes/p5/torus_village_water_drop_table.asm` (covered by
    tablica3.crosscheck).
17. **P7/P2-shared water drew 100 rows instead of 99** (`port/demo/voodka/scenes/p7/water_ripple.inc`),
    writing 2 bytes past the 64,000-byte frame each frame. Fixed to the
    original's 99.
18. **Palette 6->8-bit conversion truncated** (`(v*255)/63`), losing <=1 LSB
    on ~half the values and disagreeing with frames2img's rounding. Now
    `round(v*255/63)` exactly (`(v*255+31)/63`) in both - the linear mapping
    the VGA DAC's analog output implements.
19. **`--scene torus-ustep-village` once seeked 2 orders early** (the historical
    `--part 5` selector used the wrong 0x1200 P4 outro boundary; processorek
    Nevosolek (P4) exits at >= 0x1400). Fixed to 0x1400. The Demo scene
    catalog now records the P4 outro cue at 0x1200 and P5's seek/handoff at
    0x1400; exact NASM and reference C++ progress probes compare all cue logs.
20. **gratki (P6) exit compared a dword at the word var `ModPos`** (worked only
    because the adjacent `framebuffer_off` low word is 0). Now a word
    compare.

Also corrected in docs/comments: the .V3D UV block is per-vertex (nov*8),
not per-face (object_loader.asm/v3d_crosscheck.cpp comments); `EOS_GET_INFO`
comment said `bl` but the dispatcher returns `eax`.

## Fixed divergences - full-pipeline audit (2026-08-05, second pass)

A stage-by-stage audit (assets -> decode -> palette -> present) against the
DOSBox reference captures and the recording of the current build found four
port bugs and confirmed two already-faithful static pictures:

21. **swiatynia city (P2) world palette was torus ustep village (P5)'s 2WORLD.PAL.** The original `P2.AS^` installs
    the inline `jjdj` palette (`CODE/P2/WORLD.P!`); the port loaded vodka-37
    (= `2WORLD.PAL`, which is torus ustep village (P5)'s palette). Under 2WORLD.PAL the swiatynia city (P2) stadium
    textures rendered olive/gold/tan instead of the shipped red/maroon/blue
    world (t001 -> olive, env -> gold; the "gold centerpiece" note below).
    Fixed: `port/demo/voodka/content/palettes/temple_city_world.rgb6` copied into the arena at part start
    (original `_pal dd jjdj` semantics). Frame-recorded: the swiatynia city (P2) phase now
    contains the original capture's exact 6-bit colors (e.g. t001's
    (158,8,8),(190,48,32),(206,130,89),(231,166,130)). Guarded by
    `jjdj.repro`.
22. **tunel + wygibasy (P3) face shaded with swapped textures.** P3.ASM fo_1/fo_2 sample
    `al=lgmap[es:bx(edx)]` + `ah=map[fs:bx(ecx)]`; the port sampled
    `map[edx]` + `lgmap[ecx]`, so every shaded tunnel face used the wrong
    texture in each coordinate channel. Fixed `tunnel_wiggles_scene.asm` `.fo_1` to the original
    order. The tunnel's palette (make_pal ramp) was already byte-exact; the
    wrong colors came from this sample swap.
23. **tunel + wygibasy (P3) tunnel scroll offset did not accumulate.** Original tooneling ends
    `add licznik,ax`; the port used `mov`, freezing the scrolling _yayo
    window. Fixed to `add`.
24. **oko + szklo (P1) flash was presented instead of being a sub-frame transient.**
    P1.ASM I_nie_znika copies the frame to the VGA first, then does a
    `pal_fadein10` toward white and immediately restores rm_eye, so the wash
    is a DAC-time transient no presented frame samples. The port faded
    BEFORE `Ekran`, presenting every frame of ModPos 0x300..0x400 whitened
    (up to full white at ModPos&63==63) - washing the red/blue edge bands
    (indices 132/212) and the 240..255 logo pixels bright. Restored the
    original order (present, then fade, then restore); frame-recorded: the
    flash-window palette is now byte-identical to rm_eye.pal.

Also verified faithful (no change needed): the nad czerwonym lampa (P8) last.dat
end screen is byte-exact (framebuffer AND palette) in the current build; the
stale `reference/captures/port_outro.png` (pre-"presents added" fix) is what
showed the old broken bright output. The logos blit byte-exactly to the source
`_logoN.inc` data for every displayed frame.

## Fixed divergences - tunel + wygibasy (P3) hero-object geometry/rotation audit (2026-08-05)

A deep pass on the tunel + wygibasy (P3) tunnel's hero 3D object ("missing vertices/faces, mesh
full of holes, doesn't resemble the original cog"). Runtime instrumentation
(arena table dumps + per-face/per-row traces) verified the ENTIRE pipeline is
faithful: shape/con tables byte-identical after the prepare double, plane
projection, per-face backface cull (646/646 match the re-derived original
arithmetic) and the zet sort. The "holes" were a frame-rate/phase mismatch,
two texture-interpolation bugs, and - found later - the missing draw_2
rasterizer path (item 28):

25. **tunel + wygibasy (P3) main loop waited for TWO VBL ticks per frame (~35 fps, not 70).**
    The ORIGINAL P3.ASM main loop calls EOS `wait_vbl` then `v_sync`; the
    port forwarded BOTH to `EOS_WAIT_VBL` (a full QPC-paced 70 Hz wait). Two
    waits per frame halved the frame rate, so the hero object's rotation
    (advanced by `ramki` once per frame) ran at half the original's rate:
    over the fixed music timeline tunel + wygibasy (P3) produced 433 frames (rotation r 32..465)
    and never reached the solid-cog pose (r~528 at frame ~496), so the mesh
    only ever showed its thin/fragmented/lobed phases while the original
    cycles through the solid cog mid-scene. Since `wait_vbl` at the top of
    the loop already lands on the frame boundary, the port now drops the
    redundant `v_sync` (original `v_sync` is a VGA retrace poll that returns
    at that same boundary). tunel + wygibasy (P3) now runs 860 frames (~65-70 fps); the object's
    fill cycle peaks at the same ~53-67% of tunel + wygibasy (P3) as the original's, reaching
    hollow cog-ring + central emblem pose.
26. **tunel + wygibasy (P3) `p3_slope` dropped the first slope and ORed garbage into the span
    step.** The original packs `(first_slope<<16)|second_slope`; the port's
    `p3_slope` had an extra `shl esi/ebp,16` + `or ...edi` that shifted away
    the first slope and ORed a stale face offset into the sub-pixel texture
    step for every shaded tunnel face. Removed the extra `shl`/`or` (matches
    the original packing).
27. **tunel + wygibasy (P3) `n_rot` arena block under-allocated (`p_num*2` = 682 B, needs
    `p_num*4` = 1364 B).** `rotate_normals` writes 4 bytes/vertex; the 682-byte
    shortfall overflowed into `n_vert` every frame, corrupting the normals
    (and thus the p/n_rot texture coordinates) of the first ~114 vertices.
    Fixed the allocation size - no more cross-frame n_vert corruption.

## Fixed divergences - tunel + wygibasy (P3) dual-texture rasterizer `draw_2` (2026-08-07)

28. **tunel + wygibasy (P3) `face` only implemented `draw_1`; the positive-span case never
    rendered.** P3.ASM has TWO raster paths: `draw_1` (middle vertex LEFT of
    the long edge, `x_2 < pom`; span right->left via `dec edi`) and `draw_2`
    (middle vertex RIGHT, `x_2 > pom`; span left->right via `inc edi`, with
    the v1->v3 interpolant `x_s` as the left edge and `x_1` as the right ---
    note the swap versus draw_1's `x_1`+`x_s` edge roles, kept in the port
    with `movsx edi,[x_s+2] / movsx ebp,[x_1+2]`). The port routed `.norm`
    (positive span, roughly half of all 646 faces) into `draw_1`, where
    `sub ebp,edi` came out negative every row and the row was skipped, so
    every norm face was invisible; the hero "A" object looked full of holes
    (the earlier 2026-08-05 audit misattributed the holes to the frame-rate
    phase mismatch). Fixed by porting the full `draw_2` block
    (P3.ASM:1106-1167: `.add_1` virtual scan of an off-LEFT edge, `.no_c1`
    clamp right <= 319, `.fo_2` fill with the original es/lgmap + fs/map
    sample order, `.go_2` advance, `dec dy_3 / jne draw_2`) and routing
    `.norm: call p3_slope; jmp .draw_2`.
    - The added `.draw_2` block MUST NOT sit in the fall-through of
      `draw_1`'s loop exit: `dec dy_3 / jne .draw_1` was originally followed
      by `ret`, and dropping it (or placing `.draw_2` right after `jne
      .draw_1`) re-rasterizes every face a second time with `dy_3` already at
      0 -> it decrements below zero forever and walks off row 199, an
      out-of-bounds AV in `make_anim` pre-roll (0xC0000005). The loop exits
      via explicit `jmp .sk`.
    - Edge integer reads are SIGNED 16-bit (`movsx`), matching the original
      `mov di/bp, w ..+2`: a negative integer part means the edge is
      off-screen-LEFT and is virtually scanned inward (`add_1`/`add_2`)
      instead of `movzx`-wrapping to ~65000 (which both dropped off-left rows
      in draw_1 and would spin the `.add_2` clamp ~65k times per row).
    Verified: tunel + wygibasy (P3) standalone 855 frames, clean exit; hero object solid
    (frame-recorded; port still `reference/captures/port_p3_tunnel_fixed.png`);
    full playthrough 1->5 clean; all 27
    CTests pass.

## Fixed divergences - processorek Nevosolek (P4) plate audit (2026-08-09)

The processorek Nevosolek (P4) scene after the tunel + wygibasy (P3) tunnel was compared against the original processorek Nevosolek (P4) source,
the recovered texture data, and the DOSBox still. Port-only fidelity bugs
were fixed:

- **Rotated morph targets were bypassed:** the original `shape` pointer is
  followed by the per-frame `s1/s2/s3` outputs written by `make_chip`. The
  port was instead reading the raw, unrotated source targets for `calc_pts`
  and projected vertices. It now rebuilds the same contiguous render view
  after each `make_chip` call; the raw arena block remains available to
  `n_calc` and the morph step.
- **processorek Nevosolek (P4) source copy tail:** the combined 567-vertex block is 3,402 bytes, so
  the previous dword-only copy dropped the final two bytes of `src3`. The
  remainder is now copied explicitly.
- **processorek Nevosolek (P4) string direction state:** the DOS `PART4` entry begins with `cld`;
  the port now does the same before its asset and framebuffer copies, so processorek Nevosolek (P4)
  cannot inherit a reversed `rep` direction from a preceding scene.

- **Signed rasterizer edge coordinates:** the processorek Nevosolek (P4) face rasterizer used zero-
  extended 16-bit edge coordinates. Negative off-screen-left coordinates then
  became ~65K and were rejected instead of being virtually scanned into the
  320-pixel viewport. The four edge loads now sign-extend like the original's
  `mov di`/`mov bp` path (`port/demo/voodka/scenes/p4/processor_showcase_scene.asm`).
- **processorek Nevosolek (P4) triangle coverage:** even after the edge fix, the x64 translation of
  the legacy fixed-point scan converter dropped broad edge spans, leaving the
  tunnel and plate as disconnected triangles. processorek Nevosolek (P4) now marshals the same
  projected vertices, packed 8.8 UVs, 16-bit texture addressing, and shade
  offset to a bounded scan converter in `platform/bridge.cpp`; projection,
  culling, and depth order remain in the NASM scene code. A frame-recorded
  processorek Nevosolek (P4) run now restores the continuous concentric environment and solid plate.
- **processorek Nevosolek (P4) `sw` palette placement:** texture index 0 is the black clear/unused
  value in the captured scene. The meaningful warm `sw` colors begin at
  palette entry 1, while entry 64 remains the generated shaded ramp used by
  processorek Nevosolek (P4)'s plane faces. The port now installs that layout without changing the
  recovered `sw.pal` source asset.
- **processorek Nevosolek (P4) CPU texture palette:** `vws3`/`vwc3` use `proc.inc` with the 33-entry
  palette recovered from `P4.OBJ`. The port copy had the final white entry
  rotated to the front, shifting every CPU texel by one palette slot. The
  recovered byte order is restored, so the CPU markings and brown surface
  colors match the original palette contract.

**processorek Nevosolek (P4) painter-key field order (2026-11-25):** the
scene stored `p_z + 12000` in the low word and the face byte offset in the
high word, but Engine's stable sorter processes the full unsigned dword.
That made face-group offset primary, so the first 440 background-sphere
faces were drawn after the later torus/ball groups. The Demo scene now packs
depth into the high word and face offset into the low word; the stable
Engine sort and backwards P4 walk are unchanged. A production exact capture
at VBL 485 / ModPos `0x0F00` visibly places the foreground model over the
sphere backdrop, and `render.assembly_p4_fullframe` matched all six complete
frame+palette checkpoints under the shared timeline. The older curated
`port_p4_plate.png` predates this correction; G07 owns its refresh with the
capture provenance.

The processorek Nevosolek (P4) asset assignments remain unchanged: `sw.inc`, `v_txr1.inc`,
`proc.inc`, `metal.inc`, and camera path `trasa.dat` are the original indices.

## Fixed divergences - nad czerwonym lampa (P8) palette audit (2026-08-06)

Verified the full nad czerwonym lampa (P8) color pipeline end-to-end against the original assembly
and shipped OBJs; all color data/math is byte-faithful except the two `white`
vs `bialy` substitutions below, now fixed:

- processorek Nevosolek (P4) and nad czerwonym lampa (P8) use distinct `sw` palette includes. processorek Nevosolek (P4)'s `sw.pal` is the 64-entry
  `spal1` payload beginning at P4.OBJ 0x4a7; nad czerwonym lampa (P8)'s `p8_sw.pal` is the 768-byte
  `pal` payload beginning three bytes before P8.OBJ 0x524, with explicit black
  entry 0 and the warm colors shifted to entries 1..54. The earlier extractor
  incorrectly reused processorek Nevosolek (P4)'s payload for nad czerwonym lampa (P8), making every nad czerwonym lampa (P8) `sw.inc` texel use
  the next color. `metal.pal` remains the 192-byte ramp at P8.OBJ 0x821 and
  P4.OBJ 0xdb2. `pal.repro` now guards all three copies. The working palette
  is built exactly as the original (`make_pal` 8-bit signed clamps, regions
  0/64/128/192 = sw / sw+(-2,+4,+6) / sw+(1,-1,+3) / metal).
- `con3` per-face col offsets (0/64/128/192), the `face`/`show` texel fetch
  (`add al,cl`), the projection/minus-`cdq` `imul`+`idiv` divides, the 6->8-bit
  DAC conversion (round(v*255/63)) and the fade-in (`pal+1` end state) all
  match the original; `sw.inc` (vodka 24) and `metal.inc` (vodka 27) loads are
  byte-identical. Aligned frame captures (port vs DOSBox) match at region level
  (ground C 74-86% overlap, same-texel fraction consistent with camera desync).
- FIXED: the original uses the dedicated `bialy` (768 x 0x3f) table for the
  part-start white screen, the three outro picture reveals and the `brum`
  flash (`pal_set(bialy)` then `pal_set(white)`); the port reused the shared
  `white` buffer there, which by then holds the stale fade output (approx the
  working palette) instead of pure white. Added a local `bialy` table and
  switched those call sites to it (`brum` now flashes bialy then white; the
  outro reveals and part-start use bialy). Sub-frame transients, but now
  faithful.

## Fixed divergences - P1 depth ordering and perspective contract (2026-11-25)

The native P1 face painter previously reversed the camera-depth key, and its
animation used fixed 1/2/3 angle increments instead of the original retrace
delta. With P1's `z - 3600` denominator, forward view depth is `3600 - z`:
smaller camera Z is farther away. The corrected native key puts the biased
three-vertex Z sum in the high word and the face byte offset in the low word,
so the ascending full-width radix sort draws far-to-near and keeps source-face
order for equal keys. The original source and release remain untouched. The
P1 angle update now uses the `wait_vbl` delta with the original 2/2/4 units.

The enhanced camera profile uses depth `3600 - z` and focal lengths
`-zoomx/-zoomy`; its screen coordinates are algebraically identical to the
legacy divide. The source mesh radius is 1424.9, so its Z-sum bias of 16000
does not wrap the P1 16-bit depth key. Exact and enhanced recordings replayed
the same 1,906-frame VBL/ModPos trace; representative frames 953, 1226, and
1680 were inspected in both modes. The five focused P1/radix tests and the
full 170-test Release suite passed (168 passed, 2 skipped), with the existing
AVX2 and missing archival OMF skips. This validates the native port paths; it is not a DOS
hardware qualification.

## Fixed divergence - P3/P8 native painter sort keys (2026-11-25)

The original DOS engine performs four stable nibble passes and sorts only the
low 16 bits of each draw record. P3 and P8 therefore stored biased depth in
that low word and the face byte offset in the high word. The native Engine
radix sorter performs four byte passes across the full 32-bit record, which
made the face offset the primary key and allowed incorrectly ordered faces to
overwrite nearer geometry. The native P3 and P8 records now store biased depth
in the high word and the face byte offset in the low word. Their existing
forward table walks then draw far-to-near, with source-face order as the
equal-depth tie-break. The original DOS sources and release remain unchanged.

Validation: the Release build passed, the focused radix and exact/enhanced
scene checks passed 11/11, and the full Release CTest matrix passed 168/170;
`cpu_renderer.crosscheck` was skipped by its host capability gate and
`pal.repro` was skipped because the archival OMF inputs are absent. An exact
P8 production recording exited cleanly after 3,143 frames and reached ModPos
`0x2709`. Comparing it with the earlier exact P8 capture found 2,901 matching
VBL/ModPos pairs. Indexed pixels changed in 8 paired frames (235,102 pixel
indices total); 138 paired frames also had palette-byte differences, which are
reported separately and are not attributed to the sort-key correction. The
P8 comparison is port-to-port evidence, not DOS hardware qualification.
The supervised full exact playback after these changes and the per-scene
reference-sample comparison are recorded in
[`ENGINE_DEMO_TOOLSET_RUNTIME_BASELINE.md`](ENGINE_DEMO_TOOLSET_RUNTIME_BASELINE.md).
The sample comparison intentionally does not claim whole-scene parity between
the NASM production presenter and the C++ reference presenter.

## Remaining known differences

- **nad czerwonym lampa (P8) tone**: fixed 2026-08-06. The port's P8/P4 `metal.pal` had been a
  white placeholder (extract_pals pinned P8.OBJ 0x8fb = the all-0x3f `bialy`
  table), which rendered the nad czerwonym lampa (P8) hero torus as a flat pure-white blob. The real
  chrome/silver-blue ramp (64 entries, (5,6,7)->(63,63,63)) is now recovered
  byte-identical from P8.OBJ 0x821 and P4.OBJ 0xdb2; the port copy (nad czerwonym lampa (P8)'s) was
  updated and the extracter offset/assert fixed, so `pal.repro` regenerates
  the same data; the torus now shows the original's metallic gradient
  shading. (processorek Nevosolek (P4)'s copy of metal.pal is back with P4.)
- **Sine table variant**: `INC/SIN` is `round(32766*sin(2pi*i/1023))` (a
  1023-interval table, hex-verified); the port generates a true 1024-step
  `round(32767*sin(2pi*i/1024))`. Max deviation 201 Q15 units (~0.6%); the
  word-format `sinus.inc` is missing from the repo entirely, so a
  reconstruction was required regardless (the port's 2048-word two-period
  table also safely covers the engine's cos over-reads up to word 1279).
- **Out-of-grid water samples**: the swiatynia city/gratki + woda (P2/P7) water draw clamps the sample
  row/col where the original's 16-bit index wrapped into adjacent DOS memory
  (undefined bytes). Only extreme-gradient edge cells differ; the torus ustep village (P5) final
  offset keeps the exact 16-bit wrap (arena-safe).
- **Transient first-frame deltas:** after a part stall the EOS delta is
  large for one frame; the original shows a momentary animation jump (and in
  nad czerwonym lampa (P8)'s case read harmless garbage in DOS). The port wraps the sprite index
  instead — visually cleaner, same steady state.
- **Windowed 1280x800 or opt-in borderless 1920x1080-profile D3D11 vs
  fullscreen mode 13h**; both use centered integer scaling, point sampling,
  black bars, and 6-bit palette DAC behavior reproduced
  (round(v*255/63), no gamma encode - sRGB displays approximate the CRT's
  native gamma; ASSET_FORMATS.md section 7). Square pixels vs the CRT's 1.2:1
  tall-pixel stretch (same choice as DOSBox's default). Possible one-line
  tearing under Present(0), as on real VGA.
- **Audio:** dedicated NASM tracker/mixer vs the custom DIAMOND player
  (14-channel FastTracker module). Playback-rate difference noted above;
  mixing/filter nuances are those of the port's 44.1 kHz WASAPI path vs
  DIAMOND's SB16 output. The module body contains 241,030 sample bytes and no
  trailing data (ASSET_FORMATS.md section 6.1).
- **Palette flashes**: fixed 2026-08-09.  The original's full-screen flashes
  are retrace-paced VGA-DAC palette replacements over the already displayed
  indexed frame, not alpha overlays.  The port now presents the flash palette,
  waits the source-equivalent retrace interval, restores the previous/target
  palette, and presents again.  This covers oko + szklo/swiatynia city/tunel + wygibasy/processorek Nevosolek/torus ustep village/gratki + woda/nad czerwonym lampa (P1/P2/P3/P4/P5/P7/P8), including
  swiatynia city (P2)'s `WIDOKI` flash flags and tunel + wygibasy (P3)'s exact `flesze` mask; see
  `docs/FLASH_EFFECTS.md` for the trigger table and durations.
- **Input:** Esc skips parts in the original; the port maps PC scancodes
  identically. Space = pause (port addition).

## Not differences (verified identical)

- `vodka.dat` is byte-identical to the archive embedded in the release EXE
  (SHA-256 golden test).
- Engine math (sqrt, rotate, n_calc, radix sort), the tm_face rasterizer,
  MROTATE matrices, camera matrix, projection, normals, object loader, VR
  visibility/sort/prepare, the swiatynia city (P2) camera path and world data, and the toonel
  table: byte-exact vs C++ references re-deriving the original arithmetic.
  The current cross-check and integration coverage is listed in
  [`BUILDING.md`](BUILDING.md).
- Asset-level runtime checks (2026-08-05, frame-recorded): tunel + wygibasy (P3) palette ramp
  matches the original's 8-bit make_pal semantics for all 720 bytes; the swiatynia city (P2)
  water installs absence.pal exactly (768/768); the nad czerwonym lampa (P8) end screen equals
  last.dat/last.pal and fades to all-black. The earlier P4 `tull.pal` convergence
  capture predates the current P4 port implementation; current P4 raster and
  scene checks are listed in [`P4_P8_SCENES.md`](P4_P8_SCENES.md).
