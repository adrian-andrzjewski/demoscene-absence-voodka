# Porting notes - architecture & hard-won invariants

How the 1996 TASM/DOS demo became a native Windows x64 program without
losing behavioral fidelity. Read this before touching `port/engine`,
`port/demo`, or the NASM platform modules.
For the asset formats themselves (container, palettes, bitmaps, V3D/V3M,
paths, water/bump data, MOD, presentation conversion) see
`docs/ASSET_FORMATS.md`.

## Big picture

```
+----------------------------------------------------------+
| VOODKA.exe: native x64 production image                  |
|   port/engine/      reusable assets, audio, math, render |
|   port/demo/        scenes, effects, data, timeline       |
|   port/platform/    exact/reference roots and host bridges|
+---------------------------+------------------------------+
                            | explicit MS x64 ABI
+---------------------------v------------------------------+
| Toolset and validation                                     |
|   port/tools/          packers, viewers, converters        |
|   port/tools/validate/ CTest probes, support and fixtures  |
|   VOODKA_REFERENCE.exe C++ enhanced renderer, shared audio |
+----------------------------------------------------------+
```

The root CMake project registers owner-local Engine and Demo modules plus
Toolset validation support. Named area targets select dependency closures from
that single configure graph; they are not separately configured projects.
The configured target/source inventory is in
[`ENGINE_DEMO_TOOLSET_INVENTORY.md`](ENGINE_DEMO_TOOLSET_INVENTORY.md).

- The scene and compatibility code stay in assembly where line-faithful
  arithmetic matters (fixed-point, 16/32-bit wraparound, FPU quirks). Generic
  Win32 window lifecycle and message dispatch live in Engine behind a versioned
  C ABI; the shipped executable links that freestanding C++ object without a
  CRT or C++ runtime.
- Performance-critical routines have **C++ reference implementations in
  cross-check tests** (`port/tools/validate/*`), compared byte-for-byte (or
  within documented FPU tolerance) by CTest. They are host-side validation
  oracles, not a portable runtime backend; Windows x64 is the only supported
  native platform.

## Memory model (the one arena rule)

- The whole demo universe is **one 64 MiB arena** (Engine providers
  `engine/core/memory/arena_memory_win32.asm` for exact and
  `engine/core/memory/arena_memory_win32_reference.cpp` for reference, both backed by
  `VirtualAlloc`). Exact embedded content and EOS offset adapters live in
  `demo/voodka/content/embedded_assets.asm`; reference archive discovery,
  validation, staging and legacy offset adapters live in
  `demo/voodka/content/archive_reference.cpp`. VIRTUAL owns its WORLD archive
  buffer and uses the bounded Toolset WORLD reader plus Engine.Assets; it does
  not initialize Engine.Memory or link the Demo materializer.
  `ENGINE_MEMORY_ARENA_SIZE_BYTES` in
  `engine/core/memory/engine_memory_abi.h` and
  `engine/core/memory/engine_memory_abi.inc` names the fixed capacity; `vk_arena_get()` and
  `vk_arena_size()` expose the live base/capacity, with size zero outside the
  arena lifetime. The host passes those values into the Demo entry callback.
  `port/demo/voodka/compatibility/arena_contract.asm` owns the `Code32_addr`
  qword; the demo stores 32-bit offsets in dwords and adds that base before
  dereferencing.
- The reference archive is validated from one staging vector, then copied into
  its arena offset on the first `loadInternalFile()`. That transition releases
  the vector and changes `archiveBytes()` to the arena-backed view; reacquire
  that pointer after loading and do not retain it past `platformShutdown()`.
  The archive length remains stable through the transition.
- The paired Demo contracts `demo_memory_contract.h` and
  `demo_memory_contract.inc` own the VGA overlays: backbuffer `0x10000`
  (parts draw here; the old `_screen`) and framebuffer `0x20000` (presented;
  the old `0xA0000`). The shared `platform_abi.h` exposes only the bounded
  arena/provider API.
- The arena provider accepts a reserved-prefix byte count from the product
  composition root instead of embedding VOODKA policy. Exact and reference
  VOODKA pass the Demo compatibility value `0x40000`; VIRTUAL passes zero.
  Prefixes must be 16-byte aligned and smaller than the 64 MiB arena. Repeating
  initialization with the active prefix is idempotent; a conflicting prefix
  fails without changing the active arena. Engine shutdown resets provider
  prefix state; the Demo reference content adapter separately resets its cached
  archive state during `platformShutdown()` before a later initialization.
- Allocation is a 16-byte-aligned, zeroing bump allocator (`arenaAlloc`); free
  is a no-op, matching the original EOS usage pattern (parts allocate, nobody
  frees mid-part). Exhaustion keeps the existing fatal termination path because
  legacy EOS callers do not recover from an allocation failure.
- **There is NO module `.data`/`.bss` capacity limit.** Combined module data
  is ~40 KB and rip-relative `[rel X]` reaches any image offset. The early
  "arena migration" belief was a misdiagnosis - see the processorek Nevosolek (P4) case study below.
  (processorek Nevosolek (P4) itself was removed from the port on 2026-08-06 and restored the same
  day; the case studies are kept because the ABI/register lessons
  generalize.)

## ABI rule (critical, #1 crash source)

Every NASM -> Windows ABI call must have **`RSP % 16 == 0` at the `call`**.
Prologue accounting: at function entry `RSP % 16 == 8`; after `push rbp` it
is 0; each extra push moves it by 8. Examples:

- pushes rbp + 7 regs -> `sub rsp,0x28`
- pushes rbp + 4 regs -> `sub rsp,0x20`
- an *inlined* block that pushes rbp + subs must reach 0 relative to the
  enclosing body

Getting this wrong crashes inside Win32, COM, or the NVIDIA D3D stack with
stack faults. When in doubt, count pushes.

## EOS kernel replacement

The original links binary-only `KERNEL.OBJ`/`EOS.OBJ` (EOS 2.07, sources
never in the repo). The port reimplements the used services:

- `demo/voodka/compatibility/eos.inc` defines service ids 0x01-0x11 (the original
  `EOS.INC` is absent, so these ids are our own) plus
  `AllocateMemory`/`AllocateMemoryFree`/`LoadFile`/`WaitVbl` macros.
- `demo/voodka/compatibility/eos_dispatch.asm` adapts the EOS register convention to the
  MS x64 ABI and forwards to NASM-owned platform services:
  memory/selector alloc, `wait_vbl`, `Get_Info` (ModPos), file load.
- `demo/voodka/compatibility/demo_compatibility_abi.h` declares the scene-facing
  C exports for legacy allocation, selectors, wait/ModPos, file loading,
  palette/presentation, overlay views, audio controls, and the EOS key map.
  Engine.Memory declarations live in `engine/core/memory/engine_memory_abi.h`,
  indexed presentation in `engine/platform/win32/engine_indexed_presenter.h`,
  product startup/app callbacks in `demo/voodka/compatibility/demo_product_abi.h`,
  timer/progress callbacks in `demo/voodka/timeline/demo_timeline_abi.h`, and P4
  raster layout in `port/demo/voodka/scenes/p4/textured_triangle_raster_abi.h`. Each C/NASM consumer
  includes its owning contract directly; the former `voodka_abi` umbrella is
  removed.
- `demo/voodka/compatibility/voodka_legacy_sort_setup_adapter.asm` preserves
  the scene-visible `prep_sort` symbol and performs its legacy EOS scratch
  allocation. The P2/P5 bucket layout is Demo-owned in
  `voodka_legacy_sort_scratch.inc`; `voodka_legacy_sort_adapter.asm` translates
  the legacy `sort_addr`/`faces` state and arena offsets into the bounded
  `engine/core/math/stable_radix_sort_u32.asm` API. The generic Engine sorter
  does not consume EOS, `Code32_addr`, `addr_tab`, or Demo bucket constants.
  P2/P5's packed descending `pz_sort` remains Demo scene policy.
- `engine/platform/win32/engine_timer_win32.asm` owns the shared Win32 timing mechanism: QPC microseconds, the absolute ~70 Hz emulated retrace counter, and the sleep+spin deadline wait. Exact Demo policy lives in `demo/voodka/timeline/demo_timing_adapter.asm`; the reference adapter is `demo/voodka/timeline/timer_reference.cpp`. Demo wraps Engine waits with input/pause/shutdown and diagnostics; the EOS `wait_vbl` adapter subtracts successive absolute counters and returns a tick delta (first result from zero), never elapsed microseconds.

## Selectors (fs/gs are off-limits in user-mode x64)

The original allocates *selectors* for texture data and reads them via
`fs:[...]`. User-mode x64 forbids arbitrary fs/gs bases, so Demo compatibility
providers map `Allocate_Selector` handles to base pointers; the texture mappers
read the base up front (`engine/core/render/texture_triangle_rasterizer.asm`, nad czerwonym lampa (P8)'s dual
mapper). The exact selector table is in
`demo/voodka/compatibility/bridge_services.asm`; reference state is in
  `demo/voodka/compatibility/demo_compatibility_reference.cpp`.

## Self-modifying code -> explicit state

The original patches instruction immediates, which is read-only under DEP.
These are ported as memory variables with identical arithmetic:

- gratki (P6) bump map: `BUMPXXX`/`BUMPYYY` -> `bump_x`/`bump_y` (`port/demo/voodka/scenes/p6/bump_mapped_face_scene.asm`)
- gratki + woda (P7) water: `WaterX`/`WaterY`, `innerWater` patch sites (`port/demo/voodka/scenes/p7/water_ripple.inc`);
  same treatment for the swiatynia city (P2) water (`port/demo/voodka/scenes/p2/reflective_floor_water.inc`, DESTINY=6) and the
  torus ustep village (P5) water (`port/demo/voodka/scenes/p5/water_texture_ripple.inc`, DESTINY=6, 16-bit index wrap)
- nad czerwonym lampa (P8): `DESTINY` immediate
- `cammat.asm`: VIRTUAL.INC SMC sites -> bss vars

## Register-collision case studies (why fidelity beats cleverness)

Two of the nastiest port bugs were *introduced* by "optimizing" the ported
code. Both are fixed; keep the pattern in mind.

1. **processorek Nevosolek (P4) `calc_pts` runaway loop.** The original used a memory-operand
   `shape[ebp*2+ebp]` + `loop`, never touching `ecx`. The port rewrote it as
   `lea rcx,[rbp*2+rbp]`, clobbering the `ecx` loop counter; a garbage face
   count (~millions) walked `rsi` past the 64 MB arena. Fix: use a spare
   register (`r8`) for scratch so `ecx` stays the counter.
2. **processorek Nevosolek (P4) `show()` texture selector.** The con3 face index was computed in
   `eax`, then `P4AR con3_a, rbx` - and the `P4AR` macro internally does
   `mov eax,[rel con3_a]`, clobbering the live index; the texture handle
   read garbage (mapQ -> 0, crash in `face()`). Fix: keep live values in a
   register the macro never touches (`r8`).
3. **nad czerwonym lampa (P8) frame-1 sort crash.** nad czerwonym lampa (P8)'s `prepare`/`co_prepare` double con vertex
   indices into byte-space, so `rotate`'s `rcalc[idx*2]` writes overran
   module .bss into the engine's `addr_tab`. Fixed by moving rcalc/check to
   the arena, using the reference's byte*2 rcalc stride (the port had *4),
   and reading show()'s face vertex index from con (not rcalc).

4. **torus ustep village (P5) morph-frame chain (golden-torus flicker).** The original's `CalcRest`
   restores `esi/edi`/`ebx` to the start of the just-read/written frame with a
   `push`/`pop` before its single `add 1536`; the port dropped the save/restore
   and instead added 1536 to `rsi`/`rdi` on top of the inner 128-vertex walk
   (which already advances them one full 1536-byte frame). Every outer
   iteration then read the still-zero *next-next* frame, so each built morph
   frame collapsed to ~0: a collapsed (all-vertices-identical) frame projects
   to a single screen point, the 16-bit back-face test culled all 256 faces
   (`skBF=256`), and the rotating torus vanished except on the occasional
   ktoryMorph pass through frame 0 - the intermittent appear/disappear.
   Fix (`torus_village_scene.asm MakeMorphTable`): rewind only the delta pointer (`rbx`) each
   iteration; `rsi`/`rdi` are already parked at `frame[i]`/`frame[i+1]`.
   Verified: frames lerp exactly like a Python replication of the reference
   chain, and the torus emits ~100-125 faces every rotation frame.

Rule of thumb: **port arithmetic exactly; reach for spare registers (r8+)
for scratch; never reuse a register the original left live; preserve the
original's save/restore (push/pop) discipline instead of 'simplifying'
pointer advancement.**

## FPU & fixed point

- Heavy x87 use is preserved (`fpatan`, `fsqrt`, `fimul` in the toonel table
  builder, engine `sqrt`). x64 still has x87; semantics are identical.
- 15-bit fixed-point rotation (MROTATE.PM) and the 1024-entry `vkSin` /
  2048-entry `sinus` tables are regenerated at build time
  (`port/tools/vodka_pack/sin_tables.cpp`) and cross-checked byte-exact.
- `normals.crosscheck` compares within documented FPU tolerance; everything
  else compares byte-exact.

## Video path

- Parts render 320x200x256 into the backbuffer; `Ekran`/`ShowPicture`
  (`port/demo/voodka/compatibility/indexed_video.inc`) copies backbuffer -> framebuffer and calls
  `vk_present_frame`.
- The Demo adapter in `win32_d3d_dispatch.asm` resolves the fixed framebuffer
  overlay into a `VoodkaRenderTargetViewV1` and submits it with a
  `VoodkaRenderPaletteViewV1` through `voodka_engine_present_indexed_v1`.
  Engine validates the version, 320x200 INDEX8 shape, row stride and byte span,
  256-entry DAC_RGB6 palette, channel range and reserved fields. Source rows
  may be padded; the upload copies 320 active pixels per row. Both views and
  their bytes are borrowed only until the synchronous upload/draw returns.
- `d3d11_asm_present.asm` uploads the indexed surface to an R8 texture and the
  768-byte palette to a 256x1 texture; a point-sampled quad maps indices through
  the palette - pixel-identical to VGA DAC behavior. Palette conversion uses
  rounded `(v*255+31)/63`. It draws into the largest centered integer-scaled
  320x200 rectangle inside the output and clears the remainder to black. The
  default is a 4x upscale into a 1280x800 window;
  `--fullscreen-1920x1080` selects the borderless monitor path. The caller owns
  VBL/ModPos recording, optional diagnostics, and the explicit `Present(0)`
  point; Engine owns the D3D11 device/resources, upload/draw, readback service,
  Present call and COM release on the shipped path. The C++ presenter remains
  an independent `VOODKA_REFERENCE.exe` oracle pending E04.
- The enhanced renderer is reference-only. `VOODKA_REFERENCE.exe` defaults
  all 3D scene geometry to its C++ tiled path: P2/P5 submit VR-world geometry,
  while P1/P3/P4/P8 submit camera-space triangles through common clipping and
  projection. `--enhanced-input=projected` preserves their prior projected
  adapter. P6/P7 remain indexed 2D effects and use the compatibility output
  handoff. The explicit `--renderer=exact` option preserves the exact route, and the
  shipped `VOODKA.exe` remains exact-only. Enhanced staging and owned frame
  storage are bounded at 96 MiB; failed preparation/bin planning replays
  eligible work through the exact path, while presenter failure keeps the
  completed indexed frame. See [`ENHANCED_RENDERER.md`](ENHANCED_RENDERER.md)
  for the route matrix and limits.
- P4 `show` calls the bounded Demo rasterizer in
  `port/demo/voodka/scenes/p4/textured_triangle_rasterizer.asm`.
  Its unused duplicate in-file rasterizer and private scratch have been
  removed from `port/demo/voodka/scenes/p4/processor_showcase_scene.asm`; the canonical TASM source and C++ parity
  model remain available for reference and the production-kernel/full-frame
  tests.
- **Sampler pitfall (audit 2026-08-05):** the point sampler must be created
  with every `D3D11_SAMPLER_DESC` field set. The original code only set
  `Filter`/`AddressU/V`, leaving `AddressW=0` (not a valid address mode) in
  the zero-init'd desc, so `CreateSamplerState` failed and the NULL state
  bound via `PSSetSamplers` silently became D3D11's default
  `MIN_MAG_MIP_LINEAR` - the "nearest-neighbour" upscale was actually
  bilinear-smoothed. Verified by GPU-readback: with the fix, every presented
  pixel is an exact palette texel (0 interpolated colours in a full frame).
- 6-bit DAC -> 8-bit conversion happens only at palette-texture upload:
  **`round(v*255/63)` = `(v*255+31)/63`** (the linear mapping the DAC's
  analog output implements; identical formula in `frames2img`, so recordings
  match the screen pixel-for-pixel). All demo palette math stays in 6-bit
  space (`setPalette` masks `& 63`).
- **Present rule (audit 2026-08-05):** anything that was directly visible in
  DOS - framebuffer writes *or* palette/DAC changes - needs an explicit
  `vk_present_frame` to reach the window. The nad czerwonym lampa (P8) outros (and processorek Nevosolek (P4)'s, before
  its removal) are VGA-memory writes + pal_set fades with no `Ekran` and
  were invisible until presents were added; when porting a new sequence,
  find every `rep movsd`/`pal_set` aimed at the visible screen and ensure a
  present follows.
- Palette writes (`set_pal` macro / `pal_set`) go through
  `applyPaletteRange` (`pal_range.h`), shared with `palette.crosscheck`.
- Aspect/gamma rationale (square pixels, no gamma encode): see
  `docs/ASSET_FORMATS.md` section 7.

## Audio path

- Original: DIAMOND.OBJ player (binary-only) driven by EOS, 44,000 Hz,
  "SB & GUZ ONLY".
- Port: project-owned NASM parser, tracker, effect engine, mixer, PCM ring, and
  event-driven WASAPI render worker at 44,100 Hz / 2 ch. The module is a
  14-channel FastTracker file ("<>Amnezja<>", 42 orders). Both native products
  share this audio service; historical libxmp comparison data and the migration
  validation record are in `AUDIO_ENGINE_IMPLEMENTATION.md`.
- Current ownership is split: the MOD parser, typed module validator,
  tracker/mixer/ring objects, fixed storage/timeline initializer, and seek-index
  primitive are in `voodka_engine_core`; the runtime state/coordinator,
  producer thread, worker/wait/seek transactions, and production WASAPI worker
  are in `voodka_engine_win32`. Timed thread creation, silence/PCM/ring modes,
  report state, counters, and PCM hashing are in the Toolset
  `audio_thread_probe_host.cpp` harness. Demo lifecycle/controller/seek sources
  are now compatibility adapters: they supply the borrowed view from the
  decoded embedded module, retain the failure hook and diagnostics, translate
  legacy `vk_*`/EOS calls, and keep app pause/self-check policy. Engine
  `engine_audio_runtime_init` passes the view to
  `engine/audio/audio_runtime_storage.asm`; the storage service consumes only
  the borrowed view and imports no embedded payload symbols. The legacy init
  path/rate arguments still do not select a new module or output format for the
  exact assembly backend, so the adapter retains its original fixed-content
  behavior.
- `engine_audio_wasapi_ring_worker` consumes the Engine-owned ring/control
  layouts and receives a versioned argument record plus a versioned compact
  runtime-state record. The worker keeps one process-global WASAPI/COM state:
  a concurrent second worker returns `ENGINE_AUDIO_WASAPI_BUSY`; sequential
  reuse is supported. Its optional PCM observer runs synchronously while the
  render buffer is borrowed and must be bounded, nonblocking, and non-retaining.
  The exact Demo passes null; the Toolset uses it only to validate/hash PCM
  copied to the actual device buffer. Toolset reports carry Engine status and
  native HRESULT separately; legacy per-stage fields describe successful
  calls and do not identify a failing stage.
- The Engine.Audio API accepts a versioned borrowed byte view and a versioned
  supported-profile config. It returns typed argument, view, config, profile,
  capacity, and module errors; the one supported profile is the checked-in
  14-channel FastTracker module at 44,100 Hz stereo signed-16 PCM. Input is
  bounded to 524,288 bytes; the canonical 381,890-byte module remains within
  that limit. Runtime receives only a compact module-info record; parser
  inventories and effect histograms remain in Toolset validation headers.
  Module bytes remain owned by Demo and outlive audio shutdown.
  Fixed module/tick/ring tables occupy module `.bss`, separately from the 64 MiB
  demo arena. The SPSC sample and
  marker rings each have 16,384 entries; startup waits for 8,192 PCM frames
  before creating the WASAPI consumer. A short consumer read zero-fills the
  tail and increments the underrun counter.
- `ModPos = (order << 8) | row` is the demo's timeline currency; the parts
  poll it via EOS `Get_Info`. The NASM audio controller tracks it with loop handling and
  supports canonical scene seeks (`--scene`) plus historical numeric
  `--part`, `--modpos`, `--ms`, and `--order`. Scene-start constants
  (`win32_app_modes.asm`) are calibration-tuned - see
  `docs/KNOWN_DIFFERENCES.md`.
- The worker publishes ModPos after the corresponding PCM prefix has been
  copied into its current WASAPI render buffer and before `ReleaseBuffer`. This
  is a render-buffer publication point, not endpoint-consumed or audible time.
  Elapsed audio and ModPos are separate observations rather than one atomic
  snapshot. The VPMD recording value is the last ModPos requested by a scene
  and is not polled from audio again after rendering.
- Pause/resume acknowledgements occur at the render boundary while the worker
  continues feeding silence. A seek pauses the consumer, quiesces the producer,
  flushes PCM and marker rings, commits/rebuilds/refills tracker state, then
  resumes. Engine seek results carry API status, transaction status, and
  reached ModPos separately; the Demo adapter preserves the legacy ModPos-or-
  zero return, including its historical ambiguity at zero. On shutdown the
  WASAPI consumer is joined before the producer, and Engine returns the final
  transport/provider snapshot before clearing its fixed runtime state.

## Lifecycle / global quit (the quit path)

- `DemoStart32` (**and every part loop inside it**) runs on the main thread
  and the original demo only ever exited when the timeline ran out. ESC is
  therefore handled by the platform layer, not by scene-specific `Key_Map`
  consumers. A titlebar-X close likewise must not just destroy the window
  (`WM_DESTROY -> PostQuitMessage`); something still on the main thread has to
  notice and run the teardown.
- The Demo input adapter starts Engine's Win32 Escape worker before
  archive/module/scene loading. Engine samples `VK_ESCAPE` with
  `GetAsyncKeyState` and sets the shared atomic cancel state, so ESC is not
  dependent on the per-frame message pump. `waitVbl` checks the request during
  its pacing spin and `presentFrame` checks it before touching D3D11 state.
- Engine's WndProc turns `WM_CLOSE` into `DestroyWindow`, reports `WM_DESTROY`,
  and posts `WM_QUIT`. Engine's dispatcher returns that quit result to
  `updateInput()` (called from `waitVbl` and `presentFrame` every frame).
  `updateInput` records it (`vk::requestQuit`/`quitRequested`) instead of
  dispatching - `WM_QUIT` has no window. The Demo event adapter maps key,
  pause, and close/destroy events into existing Demo policy. Engine owns the
  automation worker and message injection; Demo owns the requested Space or
  close action and its CLI threshold.
- The per-frame reference choke points (`waitVbl` in `timer_reference.cpp`, including its pause-park loop, and `presentFrame`) call `vk::shutdownAndExit()` when a quit is pending. The idempotent sequence stops/join the input and WASAPI
  workers, closes recording/readback files, releases D3D11 resources, clears
  selector state, frees the arena/archive, asks Engine to destroy the window,
  flushes and closes the log, then calls `ExitProcess(0)`. Worker stop status
  is propagated through Demo adapters; roots retry once and terminate before
  audio/window teardown if a worker still cannot stop. `ExitProcess` is deliberate:
  the demo core is still on the stack (assembly frames have no unwind info),
  so a normal return cannot reach `WinMain`'s tail. The normal tail uses the
  same `vk::shutdownAll()` sequence without the process exit.

The exact NASM host and reference C++ host have separate composition roots and
providers. Their current startup order, partial-failure owners, WASAPI/COM
thread lifetime, shutdown sequence, target ownership split, and test evidence
are recorded in the C07 section of
[`ENGINE_DEMO_TOOLSET_ARCHITECTURE.md`](ENGINE_DEMO_TOOLSET_ARCHITECTURE.md).
The focused Release lifecycle selection passed 15/15 on 2026-11-23. This does
not claim process-wide leak detection or runtime D3D device-loss recovery; the
intermittent no-record shutdown issue remains open in the runtime baseline.

## Build hygiene

- **Always use the vendored NASM 2.16.03** (`modules/nasm/nasm.exe`). A
  system NASM 3.x miscompiles `[rel X]` references into high-VA `.bss`
  (silent heap/stack corruption; sort/n_calc fail). `build.ps1` passes
  `-DCMAKE_ASM_NASM_COMPILER=...` explicitly; if you reconfigure by hand,
  verify `CMakeCache.txt`.
- `port/tools/validate/audit_addr32.py` audits COFF relocations for unwanted
  ADDR32. It is registered as the `build.addr32` CTest and is skipped
  automatically when no Python interpreter is found.
- Frame capture: `VOODKA.exe --record <dir>` dumps per-frame
  320x200-index + 768-palette to `frames.raw`; `frames2img` converts to PNG.
  `--diag <dir>` does a GPU readback comparison.

## DOS/DOSBox reference

The original release (`reference/release/abc_voda/VOODKA.EXE`) runs under
DOSBox 0.74-3 with SB16 emulation. Validation methodology and observed
differences are in `docs/KNOWN_DIFFERENCES.md`; captures live in
`reference/captures/`.
