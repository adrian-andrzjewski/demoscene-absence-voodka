# 100% Native C++ Migration Architecture — Windows Port

**Document status:** architecture proposal, read-only audit. No source, build, or test files were changed by this review.
**Date:** 2026-11-27
**Scope:** `port/` only (the Windows x64 port). The original MS-DOS source under `demoscene-absence-voodka-master/` and the read-only `reference/` tree are explicitly out of scope and must not be modified.
**Audit basis:** current worktree, which already contains unrelated local edits to `AGENTS.md`, `port/demo/CMakeLists.txt`, `port/platform/CMakeLists.txt`, `port/platform/enhanced_renderer.{cpp,h}`, `enhanced_renderer_stub.asm`, three scene files, and an untracked `docs/AUDIO_ENGINE_ARCHITECTURE.md` plus `water_scene_submit.*`. Those edits were left untouched. Line references below are indicative of this worktree, not a stable contract.
**Audited size:** 131 source `.asm` files (~36,100 lines) + 69 source `.inc` files (~16,000 lines) under `port/`; 5 generated `.asm` files in `port/build/`; 322 C/C++ source and header files. One GCC-style inline-asm statement; no MSVC `__asm` blocks.

**Audio follow-up (2026-11-28):** The tracker dependency removal used the
existing project-owned NASM engine rather than the proposed C++ tracker. Both
products now share it, and libxmp plus its linked probes are removed. Audio
planning and compatibility status in this dated proposal are historical; see
[`AUDIO_ENGINE_IMPLEMENTATION.md`](AUDIO_ENGINE_IMPLEMENTATION.md) for current
behavior, test results, and remaining parity limits.

---

## 1. Executive summary

The shipped Windows executable is, today, deliberately the *opposite* of the requested target. After the completed v1.1/v1.2 "assembly-only" migration, `VOODKA.exe` is a PE32+ GUI image whose entry point, EOS dispatcher, all eight scenes, Q15 math kernels, exact rasterizers, MOD tracker, mixer, SPSC ring, WASAPI worker, D3D11/COM presenter, Win32 host, arena, logger, timer, profiler, and shutdown path are NASM x64. It links no CRT, no C++ runtime, and no libxmp; the only non-NASM code in the image is a small freestanding C XZ/VPK1 decoder and four already-freestanding C++ service TUs (window, input, settings, startup configuration) plus an embedded-audio shim. `port/CMakeLists.txt:9` globally enables `ASM_NASM`, `port/build.ps1` pins a vendored NASM 2.16.03, and `verify_production.ps1` *requires* zero `ClCompile` entries in the product. Every one of those policies must be inverted.

The migration is nevertheless feasible and less hostile than it looks, because the inverse migration preserved its C++ implementation as a behavioral oracle. `VOODKA_REFERENCE.exe`, the `*_reference.cpp` service twins, and roughly thirty `*_selftest.cpp`/`*_probe.cpp` tools already contain faithful C++ models of the arena, EOS services, camera/rotation/visibility/normal/radix math, P4 scan conversion, presentation, WASAPI host, and the entire tiled enhanced renderer (`port/platform/enhanced_renderer.cpp`, ~9,200 lines). The minimum-new-code path is therefore: promote the existing C++ host and service layers into the product, then replace the NASM scene core and the NASM audio DSP with C++ equivalents. The last two items are the real work; the host shell is largely a link-graph change.

**The single most important architectural finding is an oracle trap.** `VOODKA_REFERENCE.exe` links the *same* `voodka_demo_voodka` NASM scene archive as production (`port/platform/CMakeLists.txt:151,196`); it is an alternate C++ host/renderer/audio path, not an independent scene implementation. The only cross-product whole-frame differential gate today is P4 (`render.assembly_p4_fullframe`), and even P2/P5 paired captures show 0/474 and 3/222 indexed frames equal to exact output — the enhanced renderer is *not* a substitute for exact mode. Converting scenes to C++ therefore removes the comparison target exactly when it is most needed. Wave 0 must create a frozen gold master and independent C++ per-module/per-scene oracles before any production source is converted.

The recommended design keeps **two renderer backends in C++**: an `Exact` backend that reproduces the legacy fixed-point, 16-bit-wrap, Q15, x87-derived, 6-bit-DAC semantics bit-for-bit, and an `Enhanced` backend built on the existing tiled renderer, SSE2/AVX2 intrinsics, and double geometry. Both share typed scene descriptions; neither shares mutable fixed-offset records across a C ABI. Audio keeps a bit-exact C++ port of the tracker/mixer as the product path, with libxmp retained only as the frozen oracle. The target is 100% MSVC C++ sources (the three vendored C XZ/VPK1 files are a documented, separately decided exception), zero NASM inputs in any Windows target, strongly typed `std::span`/RAII/atomics-based interfaces, and no ABI sidecar headers or `extern "C"` bridge veneers.

**Effort estimate (not a commitment):** roughly 12–22 person-months for one senior engineer if the existing oracles are promoted and the CRT is allowed in the product; 18–30 person-months if strict bit-exact audio plus the no-CRT/no-STL closure are both retained. Audio is ~30–40% and the eight scene state machines ~40–50% of the work.

---

## 2. Scope, non-goals, and decisions requiring owner sign-off

### 2.1 In scope / out of scope

| In scope | Out of scope |
| --- | --- |
| All 131 source `.asm` + 69 `.inc` files under `port/` | `demoscene-absence-voodka-master/` original TASM source |
| All CMake/`.ps1` assembler configuration and generated assembler artifacts | `reference/source/` and `reference/release/` byte-identical mirrors |
| The 20 validation `.asm` probes/fixtures (CI must no longer need NASM) | DOSBox capture provenance and physical DOS/EOS behavior claims |
| The one GCC inline-asm block in `port/platform/enhanced_renderer.cpp:322` | Historical `docs/history/` phase records (provenance only) |
| Product **and** validation closures under `port/` | Third-party vendored NASM/libxmp trees as historical artifacts |

### 2.2 Decision gates (ADRs) — recommendation in bold

| ID | Decision | Options | Recommendation and rationale |
| --- | --- | --- | --- |
| ADR-1 | CRT/STL in the shipped product | (a) keep `/NODEFAULTLIB` freestanding C++ with `/GS- /Zl`, no exceptions, no `new`; (b) allow MSVC CRT/STL | **(b) Allow CRT/STL.** The no-CRT constraint existed to satisfy the assembly-only goal, not a product requirement. It forces hand-rolled formatters, containers, and synchronization, and blocks ASan/UBSan. Keep the single embedded executable; update the import audit to permit approved CRT imports. If the owner retains (a), the existing 5 freestanding C++ TUs prove it is achievable but adds substantial effort. |
| ADR-2 | Audio provider | (a) adopt `audio_libxmp.cpp` + `xmp_static` in product; (b) C++ port of the NASM tracker/mixer | **(b) C++ port** as product path; libxmp stays oracle. Hash evidence: libxmp stream FNV `1BE9D4F5B3744B32` (11,617,219 frames) vs direct-tick NASM FNV `18C7451650A7C772` (11,613,525 frames); these are two distinct contracts and must not be merged. (a) is an acceptable fallback only with explicit sign-off on a timing/PCM behavior change. |
| ADR-3 | Exact rendering mode | (a) ship enhanced-only; (b) port exact kernels and scene execution to C++ | **(b) Preserve both.** Enhanced output is not bit-equal to exact; the demo's preservation charter and the existing `renderer_contract_baseline`/`water_frame_parity` corpora require an exact C++ backend. |
| ADR-4 | Arena / offset model | (a) keep 32-bit `Code32_addr`-relative offsets; (b) typed arena + spans/RAII | **(b) Typed arena** as the product model; keep overlay offsets (backbuffer `0x10000`, framebuffer `0x20000`, prefix `0x40000`) as named constants until the last scene converts, then delete `Code32_addr` and the selector table. Allocation order and zeroing must remain observable-identical. |
| ADR-5 | Validation oracle independence | accept shared-NASM reference vs build independent C++ oracle | **Build the independent oracle in Wave 0.** Non-negotiable given the trap described in §1. |
| ADR-6 | Timeline clock | keep QPC 70 Hz + `wait_vbl` delta + `ModPos=(order<<8)|row` vs redesign | **Keep semantics exactly.** Scene transitions and all captures are keyed to these values. |
| ADR-7 | Vendored C XZ/VPK1 decoder | keep as C compiled by MSVC vs port to C++ | Keep as C (no assembler dependency, third-party provenance preserved); strictly "all sources are `.cpp`" requires a low-risk port of `vpk1_decode.c`, `xz_dec_lzma2.c`, `xz_dec_stream.c` in Wave 6. |

---

## 3. Current architecture assessment

### 3.1 As-built product graph

```text
build.ps1  ->  CMake (LANGUAGES C CXX ASM_NASM)  ->  vendored NASM 2.16.03
                 |                                        |
                 +--> generated .asm/.inc (asset IDs, embedded payload,
                 |    payload sizes, shader paths, sin tables)
                 |
                 +--> VOODKA.exe  = voodka_product_entry.asm
                 |                  + enhanced_renderer_stub.asm
                 |                  + voodka_demo_voodka  (~63 NASM scene/compat entries)
                 |                  + voodka_engine_win32 (13 NASM + 3 C++ no-CRT TUs)
                 |                  + voodka_engine_memory_win32_exact (NASM)
                 |                  + C XZ/VPK1 + startup_config/embedded-audio C++
                 |                  /ENTRY:asm_voodka_process_entry /NODEFAULTLIB
                 |
                 +--> VOODKA_REFERENCE.exe = app.cpp (C++ host)
                                      + voodka_demo_reference (32 C++ entries)
                                      + **the same** voodka_demo_voodka NASM archive
                                      + C++ presenter, audio stream, reference memory, libxmp
                                      (default renderer = enhanced; --renderer=exact opt-out)
```

Key source: `port/platform/CMakeLists.txt:138-207`, `port/demo/CMakeLists.txt:36-85`, `port/engine/CMakeLists.txt:3-55`, `port/CMakeLists.txt:9,14,55-61,124-220`.

### 3.2 What is already reusable C++

| Existing C++ provider | Replaces today | Fidelity evidence | Promotion effort |
| --- | --- | --- | --- |
| `engine/core/memory/arena_memory_win32_reference.cpp` | `arena_memory_win32.asm` | `engine.memory_exact` / `engine.memory_reference`, `abi.engine_memory_selection` | drop-in |
| `engine/platform/win32/engine_d3d11_presenter.cpp` | `d3d11_asm_present.asm` + `win32_d3d_dispatch.asm` | byte-identical indexed/palette/GPU readback captures in Phase 1 record | drop-in |
| `demo/voodka/reference/d3d11_presenter_coordinator.cpp` | presenter policy, recording, diagnostics | `win32.d3d_dispatch`, recording/meta format | low |
| `demo/voodka/scenes/p4/textured_triangle_raster_reference.h` | `textured_triangle_rasterizer.asm` | `processorek_nevosolek.raster` exhaustive fixtures | drop-in |
| `engine/platform/win32/engine_window_win32.cpp`, `engine_input_win32.cpp`, `engine_platform_settings_win32.cpp`, `platform/startup_config_win32.cpp` | Win32 host substrate | already linked into **both** products, no CRT | already in product closure |
| `engine/platform/win32/audio_pcm_stream.cpp` | WASAPI worker/COM/Ring worker host | `engine.audio_pcm_stream_contract`, live device test | low (host only, not tracker) |
| `platform/app.cpp`, `bridge.cpp`, `log.cpp` | process entry, adapters, formatter | full C++ reference host | low (delete `#else` ASM branches) |
| `demo/voodka/compatibility/demo_*_reference.cpp` (EOS, input, pause, automation, crash, logging) | 20 compatibility `.asm` wrappers | `win32.*_abi` probes, provider audits | low |
| `demo/voodka/timeline/{timer_reference,progress,timeline}.cpp` | timing policy, cue log, A/V witness | cue-by-cue exact/reference comparison | low |
| `platform/enhanced_renderer.cpp` (+ AVX2, AA, geometry pipeline) | exact rasterizers (enhanced only) | `enhanced_renderer.*`, per-scene smoke, many selftests | backend exists; scene feeding is missing |
| `engine/core/assets/v3d_view.cpp`, `archive_reference.cpp`, `vodka_archive_view.cpp` | `object_loader.asm`, embedded archive path | `v3d.crosscheck`, golden archive hash | medium |
| ~30 `tools/validate/*_selftest.cpp` C++ models | Q15 math, P2 path/world/draw/loop, perspective, palette, toonel | pairwise NASM-vs-C++ CTests | medium (promote from test to provider) |
| `demo/voodka/reference/{scene_pass_plan,scene_mesh_plan,projected_scene_profile,water_scene_profiles,scene_geometry_policy}.cpp` | scene metadata and enhanced policy | contract CTests | already C++; metadata only, not executors |

**No C++ replacement exists today for:** the eight scene state machines, shared VR world loop/object preparation/rasterizer, exact `vk_tm_face` and P3/P6/P7 indexed effects, P2/P5 water/mirror kernels, the MOD tracker/effects/mixer/SPSC ring, EOS dispatch itself, `software_sprite_blit.asm`, the exact sprite path, the engine timer service, file writer, log sink, crash filter, and window-title leaves.

### 3.3 Build and toolchain facts

- `port/CMakeLists.txt:9` enables `ASM_NASM` globally; `:14` adds a global NASM include path; `:55-61` pins `VOODKA_NASM_BIN` to `modules/nasm/nasm.exe`; `build.ps1:180-181,203` passes `-DCMAKE_ASM_NASM_COMPILER`. System NASM 3.x silently miscompiles `[rel X]` high-VA operands — the pin is load-bearing today and disappears with NASM.
- Generated assembler inputs: `embedded_runtime.asm.in` (VPK1 `INCBIN`), `voodka_payload_sizes.inc`, `d3d11_shader_paths.inc.in`, `sin_tables.asm` + baseline fixture, `vodka_asset_ids.inc` (SHA-256-gated generator at `tools/vodka_pack/vodka_asset_ids.cmake`). All must become C++ headers/data or CMake-generated C++ TUs.
- `port/platform/CMakeLists.txt:12-17` *fails configuration* if any `.c/.cpp` is added to the product source list; `:140` sets `LINKER_LANGUAGE ASM_NASM`; `:141-145` sets `/ENTRY:asm_voodka_process_entry /NODEFAULTLIB /SUBSYSTEM:WINDOWS /MAP`.
- `verify_production.ps1:190-222` requires zero `<ClCompile>` entries, at least one `<NASM>`, the NASM entry symbol, and `/NODEFAULTLIB`; the PE audit forbids CRT/libxmp imports. `abi.asm_symbols`, `build.addr32`, `abi.demo_compatibility_providers`, `abi.demo_reference_isolation`, `abi.engine_memory_selection`, `abi.engine_audio_worker_boundary`, and `vodka_asset_ids_selftest.cmake` are all NASM-centric and must be rewritten, not merely disabled.
- The freestanding C++ policy already exists (`/W4 /GS- /Zl`, `MSVC_RUNTIME_LIBRARY ""`, `/RTC1` stripping) in `engine/platform/win32/CMakeLists.txt:16-90`, `engine/core/assets/xz/CMakeLists.txt:20-42`, `demo/voodka/content/CMakeLists.txt:10-31`. It is a proven template if ADR-1 chooses no-CRT.
- The only inline asm is `port/platform/enhanced_renderer.cpp:322` (`__asm__ volatile("xgetbv" …)`) in a GCC/Clang branch; MSVC already calls `_xgetbv(0)` at `:318-319`. Delete the dead branch; no MSVC inline assembly exists.

### 3.4 Behavioral invariants that constrain every rewrite

| Area | Invariant | Source |
| --- | --- | --- |
| Memory | one 64 MiB arena; 16-byte-aligned zeroing bump; free is no-op; prefix `0x40000`; backbuffer `0x10000`; framebuffer `0x20000`; offsets are 32-bit relative to `Code32_addr` | `docs/PORTING_NOTES.md:45-86`, `demo_memory_contract.inc` |
| EOS | service IDs 0x01–0x11; `wait_vbl` returns a retrace **delta**, not µs; `Get_Info` returns ModPos in AL; selector handles map to base pointers | `eos_dispatch.asm`, `eos.inc` |
| Timeline | `ModPos=(order<<8)|row`; 70 Hz QPC pacing; scene catalog windows `0x0000`–`0x2708`; terminal ModPos `0x2803` | `scene_catalog.def`, `engine_timer_win32.asm`, full-run records |
| Palette | 6-bit DAC math stays 6-bit; 8-bit conversion only at upload, `(v*255+31)/63`; palette changes require explicit present | `d3d11_asm_present.asm`, `bridge_services.asm`, `ENHANCED_RENDERER.md` |
| Arithmetic | `shrd 15` vs `sar 15` are not interchangeable; Q4 normals; low-32 wrap; uint16 incidence wrap; `sqrt3_u32` is a 3-step Newton approximation; radix sort is stable; depth sort keys sign-extend low 16 bits | engine core selftests, `GEOMETRY_NUMERIC_CONTRACTS.md` |
| Audio | 14-channel FastTracker MOD; 36-entry period table; `2500/BPM` tick ms truncated; `110250/BPM` tick frames; 8-bit samples, downmix shift 11, clamp to i16; 44.1 kHz stereo S16; markers published after buffer copy | `AUDIO_ENGINE_ARCHITECTURE.md`, `engine/core/audio/*.asm` |
| Legacy artifacts | self-modifying immediates already replaced by explicit state (`bump_x/y`, `WaterX/Y`, `DESTINY`, `f_pstep/f_estep`); do not reintroduce | `PORTING_NOTES.md:143-153` |
| Known open issue | no-record D3D11 shutdown fault remains unresolved application behavior; do not attribute it to the migration | `ARCHITECTURE_ASSESSMENT.md:124-127` |

### 3.5 Validation state and the oracle gap

The repository contains an unusually strong test matrix (176 targets, 790 source entries, 170 CTests in the post-split Release graph) including per-kernel NASM↔C++ crosschecks, ABI/layout probes, audio FNV gates, per-scene smokes, and one true production↔model whole-frame gate (P4). Its limits are structural: `renderer_contract_baseline.integrity` and `water.frame_parity` validate frozen files, not a live binary; `render.assembly_pN_scene` tests are smokes; `VOODKA_REFERENCE` shares the NASM scene core; AVX2 tests skip on hosts without AVX2; `pal.repro` skips without archival OMF inputs; live audio gates compare a device PCM *prefix*, not a full endpoint dump; and endpoint-audible sync is explicitly unproven. The migration plan in §9 closes these gaps before converting code.

---

## 4. Complete Assembly inventory

### 4.1 Inventory by area

| Area | Files | Lines (approx.) | Role mix |
| --- | ---: | ---: | --- |
| `port/engine/core/` | 23 `.asm` + 11 `.inc` | ~5,400 `.asm` | 10 audio DSP, 10 fixed-point/math, 2 exact raster/sprite, 1 arena; ABI/constant sidecars |
| `port/engine/platform/win32/` | 16 `.asm` + 10 `.inc` | ~4,400 `.asm` | D3D11/COM presenter, WASAPI worker, audio runtime/producer/seek/sync, timer, log/file/crash/title |
| `port/platform/` | 9 `.asm` | ~2,300 | process entry, D3D dispatch/recording, audio adapters, application/log/shutdown bridges |
| `port/demo/voodka/` | 63 `.asm` + 48 `.inc` | ~24,000 `.asm` | 8 scenes, shared VR/water, EOS/compatibility, content loader, timeline, diagnostics (plus large data includes) |
| `port/tools/validate/` | 20 `.asm` | ~1,000 | ABI fixtures, probe shims, golden tables, Win32/D3D/WASAPI probe entries |
| **Total** | **131 `.asm` + 69 `.inc`** | **~36,100 `.asm` + ~16,000 `.inc`** | plus 5 generated `.asm` in `build/` |

### 4.2 Engine core inventory

| File | Role / exported surface | Behavior in architectural terms | Traps | Difficulty |
| --- | --- | --- | --- | --- |
| `core/audio/module_parser.asm` | `asm_audio_parse_mod` | Parses 14CH MOD header, orders, patterns, samples; emits 1,204-byte summary | Big-endian words doubled to bytes; magic `0x48433431` | M |
| `core/audio/module_validate.asm` | `engine_audio_module_validate` | Validates views/profile, calls parser, emits 24-byte info | fixed 0x4D8 stack frame | L |
| `core/audio/tracker_event_decoder.asm` | `asm_audio_decode_event` | 4-byte event → 8-byte decoded event; 36-period table; effect rewrites | 8xx dropped; 5→3/6→4; 0E A0/B0 zeroing | M |
| `core/audio/voice_state.asm` | `asm_audio_trace_voice_rows` | 14-channel row-start identity trace | 0xFF sentinels; instrument-without-note semantics | M |
| `core/audio/tracker_sequencer.asm` | `asm_audio_trace_rows` | 36-byte row/tick timeline; double `2500/BPM` clock | `cvttsd2si` truncation; last Fxx wins | M/H |
| `core/audio/tracker_effects.asm` | `asm_audio_trace_tick_states`, `asm_audio_live_init/next` | Full 41-byte per-channel tick state: arpeggio, bends, vibrato, retrig, fine volume | **x87 `fyl2x`/`f2xm1`**; ±0.5 rounding; sine table; live 3-mode context | **VH** |
| `core/audio/pcm_mixer.asm` | `asm_audio_mix_tick_states[_continuous]` | 8-bit sample mixer, interpolation, ramps, anti-click, stereo downmix | 16.16 phase wrap; `(mul>>8)²×tail>>32`; 32 KB stack; 7th arg at `[rsp+56]` | **VH** |
| `core/audio/pcm_timeline_ring.asm` | ring init/push/pop/marker/close | Power-of-two SPSC PCM + marker ring | `mfence` release/acquire; marker gating by `frame<=consumed` | M |
| `core/audio/engine_audio_lower_bound.asm` | `engine_audio_lower_bound_u32` | First value ≥ key; above-range returns `count-1`; empty returns `UINT32_MAX` | deliberate underflow | L |
| `core/audio/audio_runtime_storage.asm` | `engine_audio_storage_prepare` | Fills bounded BSS storage from module; per-tick ModPos/time | capacities 20,000/16,384/4,096; carry checks | M |
| `core/math/sqrt3_u32.asm` | `vk_engine_sqrt3_u32_v1` | 3-step Newton estimate from `bsr` | not exact integer sqrt | L |
| `core/math/camera_matrix_q15.asm` | `vk_engine_camera_matrix_build_q15_v1` | 16-dword camera matrix, 1024-step angles | `sar 15`, `mx13=-sin2` | M |
| `core/math/rotation_q15.asm` | build + rotate vertices/normals | 12-dword matrix (9 Q15 + 3 unshifted AB cross terms) | **`shrd 15` for build, `sar 15` for apply** | H |
| `core/math/fixed_rotation_q15.asm` | bounded i16 Euler build/apply | 9-word matrix, views with all-pairs overlap rejection | extensive view validation; word truncation | M/H |
| `core/math/xyz_transform_q15.asm` | transform + `rotate_object` | 12-byte XYZ records; AVX2 gather/mul/shift + scalar tail | gather index table; `vzeroupper` | H |
| `core/math/visibility_q15.asm` | `vk_engine_visibility_q15_v1` | depth via `shrd 15`; `visible=depth>=1`; AVX2 64-bit products | 64-bit vs 32-bit shift equivalence | H |
| `core/math/vertex_normals_q15.asm` | `vk_engine_vertex_normals_q15_v1` | Q4 cross products, normalize, incidence accumulation | low-32 wrap; uint16 incidence wrap; `idiv` truncation | H |
| `core/math/stable_radix_sort_u32.asm` | 4-pass stable byte sort | forward scatter, 256-dword histogram; alias in/out allowed | 0x438 stack frame; scratch disjoint | L/M |
| `core/math/stable_depth_sort_q15.asm` | stable insertion sort | key = `(uint16)((int16)low16(depth)>>shift)` | direction sign; stability | L |
| `core/math/cpu_dispatch.asm` | CPU/OS feature + backend choice | 4-dword feature record; scalar/AVX2 | XCR0 check; no global state | L |
| `core/render/texture_triangle_rasterizer.asm` | `vk_tm_face` | 16.16 slopes, UV via `shld 8`, indexed texture lookup, direct backbuffer writes | signed 16-bit scan state; `cdq/idiv`; flat-top handling | **VH** |
| `core/render/software_sprite_blit.asm` | `voodka_indexed_sprite_blit_v1[_backend]` | clipped INDEX8 color-key/add-offset blit; SSE2+AVX2 paths | mod-256 byte add; cached backend via `lock cmpxchg` | M |
| `core/memory/arena_memory_win32.asm` | `vk_arena_*`, `vk_engine_memory_*` | 64 MiB `VirtualAlloc`, bump/zero, idempotent init | offset 0 valid; release no-op | L (drop-in C++ twin) |

Key `.inc`: `engine_math_abi.inc`, `fixed_rotation_abi.inc`, `stable_radix_sort_u32_abi.inc`, `vertex_normals_abi.inc`, `engine_memory_abi.inc`, `render_state.inc` (488 lines — the largest ABI sidecar), `render_profile.inc`, `software_sprite_compositor.inc`, `water_ripple_step.inc`, `water_types.inc`, and five audio ABI sidecars (`engine_audio_abi.inc`, `_runtime_abi.inc`, `_service_abi.inc`, `_transport_abi.inc`, `_seek_abi.inc`).

### 4.3 Engine Win32 and platform inventory

| File | Role / exported surface | Behavior | C++ twin | Difficulty |
| --- | --- | --- | --- | --- |
| `platform/voodka_product_entry.asm` | `asm_voodka_winmain`, `asm_voodka_process_entry` | raw command line/instance, DPI policy, startup dialog, host dispatch, `ExitProcess` | `app.cpp` + startup config | M |
| `platform/win32_d3d_dispatch.asm` | 11 `vk_renderer_*`, `vk_recording_*`, `vk_diagnostics_*` | palette RGB6→RGBA, self-test pattern, VPMD recording, bounded GPU readback, per-frame input/quit pump | `d3d11_presenter_coordinator.cpp` | M |
| `engine/platform/win32/d3d11_asm_present.asm` | `asm_present_*`, `voodka_engine_present_indexed_v1` | full D3D11 device/swapchain, index+palette textures, `INCBIN` shaders, ~100 explicit vtable slots, uploads, readback, teardown | `engine_d3d11_presenter.cpp` (drop-in) | **VH to rewrite, L to replace** |
| `engine/platform/win32/audio_ring_worker.asm` | `engine_audio_wasapi_ring_worker` | owns COM MTA, device activation, 44.1 kHz S16 event loop, marker publication, ordered release | `audio_pcm_stream.cpp` | **VH to rewrite, L to replace** |
| `.../audio_runtime.asm` | init/shutdown/play/stop | validated ABI, op-lock, staged start/rollback, joins | contract probes only | H |
| `.../audio_runtime_seek.asm` | seek_rows/ms/order | lower_bound, transaction, bases, reached ModPos | contract probes only | H |
| `.../audio_seek_transaction.asm` | `engine_audio_seek_transaction` | pause → quiesce → flush → commit → prebuffer → resume | seek probe | H |
| `.../audio_producer.asm` | producer thread | tracker init, continuous mix, ring backpressure, fail codes | live tracker/ring probes | H (blocked by audio core) |
| `.../audio_workers.asm`, `audio_sync.asm`, `audio_runtime_control/query/state.asm` | thread/event/ack/query state | `CreateThread`, waits, ack polling, `mfence` snapshot | worker/sync/controller probes | M |
| `.../engine_timer_win32.asm` | 5 timer APIs | QPC epoch, 70 Hz deadline, spin/sleep, cancel | `timer_reference.cpp` (policy), timer probe (service) | M |
| `.../engine_log_sink_win32.asm`, `engine_file_writer.asm`, `engine_crash_filter_win32.asm`, `window_title.asm` | log/file/crash/title services | SRWLOCK crash-safe logger, byte writer, unhandled filter, `SetWindowText` wrappers | `log.cpp`, header contracts, reentrancy probe | L/M |
| `platform/audio_{dispatch,controller,lifecycle,seek_controller}.asm` | `vk_audio_*_impl`, `vk_audio_backend_*` | forwarding, mode gate, failure-string mapping, varargs self-check | `bridge.cpp`, `audio_libxmp.cpp`, four probes | L/M |
| `platform/bridge_application.asm` | 46 `vk_app_*` symbols | seek wrappers, scene name tables from `scene_catalog.def`, forwarding | `bridge.cpp` (near 1:1) | M |
| `platform/bridge_log.asm`, `bridge_shutdown.asm` | `vk_log_printf`, 10 `vk_shutdown_*` | varargs→`asm_log_vformat`; teardown tail-jumps | `log.cpp`, `app.cpp` | L |

### 4.4 Demo inventory (grouped)

| Group | Files | Role / key symbols | Difficulty |
| --- | --- | --- | --- |
| Application | `demo_command_line.asm` (589), `demo_host_coordinator.asm`, `demo_host_startup.asm`, `demo_scene_orchestrator.asm`, `demo_run_modes.asm`, `demo_music_path_policy.asm`, `demo_shutdown.asm` | CLI flags/getters; host composition; subsystem order/rollback; `DemoStart32` 0x20400-byte frame + worker stack and scene table; seek precedence/self-test/audiocheck; idempotent teardown | M/H |
| EOS/compatibility | `eos_dispatch.asm`, `eos.inc`, `bridge_services.asm`, `bridge_timing_audio.asm`, `bridge_file_input.asm`, `arena_services.asm`, `arena_contract.asm`, `demo_arena_services.asm`, `demo_runtime_state.asm`, `demo_input_state.asm`, `demo_pause_policy.asm`, `demo_automation_policy.asm`, `demo_window_events.asm`, `demo_logging_win32.asm`, `demo_crash_report.asm`, `enhanced_renderer_stub.asm`, 4 `voodka_legacy_*` adapters, `voodka_mesh_normals_adapter.asm` | service IDs, selector table (512 qwords), palette split/range, fixed overlays, wait_vbl delta, ModPos, key map 128 B, Q15 adapters, 20 no-op enhanced stubs | L–H |
| Content | `embedded_assets.asm`, `object_loader.asm` (210), `object_normals.asm` (277) | VPK1 decode into arena, V3D→21-dword runtime object, Phong normals with `*250/len` | M/H |
| Timeline/diagnostics | `demo_timing_adapter.asm`, `bridge_progress.asm`, `timeline_trace_win32.asm`, `demo_log_format.asm` (680), `demo_stage_profiler.asm` (974) | 70 Hz pacing policy, cue log, A/V witness, printf subset, RDTSC/QPC histograms | H |
| P1 | `eye_glass_scene.asm` (1,315) + 3 data `.inc` | 602 verts/1156 faces, wipes, logo blit with defined overrun, flash at 0x300, three enhanced routes | VH |
| P2 | `temple_city_scene.asm` (828), `camera_path.asm`, world state/tables, `reflective_floor_water.inc` | stadium fly-through, camera path/views, shared VR render, 320×200 ripple + picture, fade | VH |
| P3 | `tunnel_wiggles_scene.asm` (1,854), `tunnel_table_generator.asm` | 341/646 landscape + 32-screen tunnel ring, x87 atan2/sqrt table, dual-texture face | VH |
| P4 | `processor_showcase_scene.asm` (2,378), `textured_triangle_rasterizer.asm` (333), mesh/projection `.inc` | 5 mesh groups, con2 index encoding, `/6` via `imul 0xAAAB`, exact scan converter | VH (raster has C++ twin) |
| P5 | `torus_village_scene.asm` (974), camera 93 KB data, world/water tables, `water_texture_ripple.inc` | 4 intro overlays, 64-frame morph chain, 3,876-node camera, 256² mirror water | VH |
| P6 | `bump_mapped_face_scene.asm` (265), `bump_map_table.asm` | 318×197 bump map, explicit `bump_x/y`, word ModPos compare | H |
| P7 | `water_ripple_scene.asm` (264), phases/drop tables, `water_ripple.inc`, `palette_blend.asm` | 7 phases, 160×100 ripple, 2×2 blocks, `vk_p7_mix` AVX2/scalar | H |
| P8 | `red_lamp_scene.asm` (872), `rotation.asm` (715), `scene_helpers.asm` (1,201) + mesh `.inc` | interactive/auto camera, 7 mesh groups, TR2 movement records, phong, long outro with per-step presents | VH |
| Shared VR | `vr_world_render_loop.asm` (599), `object_rasterizer.asm` (655), `vr_object_prepare.asm`, `vr_project_vertices.asm`, `vr_visibility_compat.asm`, `engine_math_compat.asm`, `vr_compatibility_state.asm`, `world_profile.asm` | 80-byte profile, visibility/sort/painter walk, texture selection, type 0/1/2 raster, enhanced submit | VH |
| Shared water | `water_state.asm` | three arena offsets | T |

Large data-only `.inc` files (P1 head vertices/triangles, P2 camera track 2,965 lines, P5 camera track 3,881 lines, P4/P8 mesh arrays, sine tables) should be converted mechanically to `constexpr` arrays, not re-derived.

### 4.5 Validation-only assembly

`port/tools/validate/` contains 20 `.asm` files: ABI layout probes (`shared_abi_layout_constants.asm`, `render_contract_abi.asm`, `water_types_abi.asm`, `demo_memory_contract_abi.asm`, `engine_audio_runtime_abi_probe.asm`), probe shims/fixtures (`p4_math_probe.asm`, `p2draw_selftest.asm`, `scanline_setup_probe.asm`, `texture_triangle_rasterizer_test_shim.asm`, `voodka_legacy_geometry_test_shim.asm`, `water_ripple_step_probe/oracle_probe.asm`, `scene_mesh_plan_manifest.asm`, `torus_village_world_test.asm`), and full Win32/D3D/WASAPI probe entries (`fixtures/win32_runtime_probe.asm`, `fixtures/d3d11_asm_probe.asm`, `fixtures/audio_wasapi_probe.asm`, `fixtures/legacy_2d_primitives.asm`, `fixtures/sin_tables_baseline.asm`, `fixtures/p2_tablica3_reference.asm`). These are not shipped, but they keep NASM in the build graph; §11 retires them.

### 4.6 Categorization and migration implication

| Category | Examples | Best C++ strategy |
| --- | --- | --- |
| Pure data tables | P1/P4/P8 mesh `.inc`, camera tracks, sine/drop/bump tables, shader blobs | generated `constexpr` arrays; keep SHA-256 identity gates |
| Thin ABI wrappers | `bridge_*`, `eos_dispatch`, audio adapters, title leaves | delete; replace with typed interfaces and direct calls |
| Numeric kernels | Q15 math, radix/depth sort, sqrt, lower_bound, P4 `/6` | `constexpr`/inline C++ with explicit narrowing; SIMD intrinsics where measured; promote existing selftest oracles |
| Exact raster/effects | `vk_tm_face`, P3/P6/P7 face/water/bump, sprite blit | bit-exact C++ kernel with explicit wrap/truncation; scalar reference + SIMD fast path; golden-frame gate |
| Scene state machines | P1–P8, shared VR loop, object loader | new typed scene classes driven by an `IScene` interface and the existing ModPos clock; reuse C++ metadata |
| Audio DSP | tracker, effects, mixer, ring, storage | C++ classes over `std::array`/`std::span`; `std::atomic` ring; `std::log2/exp2` with validated rounding; frozen PCM gate |
| Platform/COM | D3D11 presenter, WASAPI worker, window/timer/log | RAII `ComPtr`-style wrappers, `std::jthread`/events, standard formatting; reuse existing C++ providers |

---

## 5. Proposed target architecture

### 5.1 Layering

```text
+-------------------------------------------------------------------------+
| Product: VOODKA.exe (C++17/20, MSVC, CRT/STL per ADR-1, /SUBSYSTEM:WINDOWS)|
|   VoodkaApplication  ->  SceneRegistry  ->  IScene (P1..P8)                |
+-------------------------------------------------------------------------+
| Demo: scenes, exact/effects kernels, timeline, asset ids, scene catalog   |
|   demo::ExactBackend        (bit-exact legacy semantics, C++)              |
|   demo::EnhancedBackend     (existing tiled renderer, double + SIMD)      |
|   demo::AudioEngine         (C++ tracker/mixer, no libxmp in product)      |
+-------------------------------------------------------------------------+
| Engine: core math/render/audio/memory + platform Win32 providers          |
|   Arena, View/Span types, Q15 kernels, D3D11Presenter, AudioPcmStream,     |
|   Timer, LogSink, FileWriter, CrashFilter, Input, Window, Settings         |
+-------------------------------------------------------------------------+
| Platform: Win32/COM/D3D11/WASAPI via RAII wrappers and narrow interfaces   |
+-------------------------------------------------------------------------+
| Toolset (host-only): libxmp oracle, packers, viewers, CTest probes,        |
|   capture comparators, benchmark harnesses (no product dependency)         |
+-------------------------------------------------------------------------+
```

Boundaries become **types, not byte offsets**: `Arena`, `Framebuffer` (`std::span<uint8_t>` with pitch), `Palette` (`std::array<uint8_t,768>`), `TextureView`, `AudioClock`, `ITimer`, `IInput`, `IPresenter`, `IScene`, `IAudioRenderer`. Scenes receive dependencies by reference; no global `Code32_addr`, no selector table, no `eos_dispatch` switch, no decorated `vk_*` bridge.

### 5.2 C++ design rules

1. `C++17` minimum, `C++20` preferred (`std::span`, `std::bit_cast`, concepts for backends). One compiler: MSVC; intrinsics via `<immintrin.h>` (`__cpuid`, `_xgetbv`, `_mm*`, `_mm256*`).
2. Strong types over dwords: `struct Q15 { int32_t v; }`, `struct Fix16_16`, `struct ModPos { uint8_t order,row; uint16_t value(); }`, scoped enums for scene IDs, statuses, backends.
3. Explicit narrowing: every legacy truncation is `static_cast<int16_t>(...)`, `std::bit_cast<uint32_t>(...)`, or a named helper (`low16`, `sar15`, `shrd15`, `umod256`) — never implicit conversion. Mark exact kernels `noexcept`, keep them in dedicated TUs with no exceptions/STL allocation if needed for determinism.
4. RAII for `HWND`, `HANDLE`, COM interfaces, `VirtualAlloc`, file handles, and audio events; move-only types; no manual release paths except explicit shutdown ordering where required by D3D11/WASAPI.
5. Synchronization: `std::atomic<uint32_t>` with named memory orders for the PCM/marker ring (replacing `mfence` publish), `std::mutex`/`SRWLOCK` for logger, `std::jthread` or existing worker abstraction for producer/consumer. Document thread affinity per interface.
6. Memory safety: `std::span` + `at()`/assert in debug for all asset/framebuffer accesses; bounds checked at scene boundaries; no raw pointer arithmetic in scene logic; no self-modifying code (legacy patch sites are already state variables).
7. Determinism: no floating-point contraction or fast-math in exact kernels (`/fp:precise`); AVX2 paths are selected by explicit runtime dispatch and always have a validated scalar twin. Avoid `std::sort` where stability matters; use `std::stable_sort` or the existing radix algorithm.
8. Data: generated `constexpr` headers with the same SHA-256 gates as today's `.inc` generators; one canonical `scene_catalog` and one canonical asset-ID enum.

### 5.3 Assembly → C++ component map

| Assembly component | Target C++ owner | Implementation strategy |
| --- | --- | --- |
| `voodka_product_entry.asm`, `app.cpp` branches | `platform::VoodkaApplication` | standard `WinMain`/CRT start or `extern "C"` entry if no-CRT retained; reuse settings dialog |
| `demo_command_line.asm` | `platform::CommandLine` | parse with `std::string_view`; preserve every historical flag/getter and precedence, including wrap behavior |
| `demo_host_*`, `demo_run_modes`, `demo_shutdown` | `platform::VoodkaApplication` | typed init/rollback/shutdown phases; keep order and quit checkpoints |
| `DemoStart32`, `demo_scene_orchestrator.asm` | `demo::SceneRegistry`/`SceneRunner` | scenes implement `IScene { void init(...); void frame(const FrameContext&); void shutdown(); }`; arena offsets become spans |
| `eos_dispatch`, `eos.inc`, `bridge_*`, `demo_*_reference.cpp` | `demo::Services` interface + Engine providers | direct typed calls; `wait_vbl()` returns `int` tick delta; `modpos()` returns `ModPos` |
| `bridge_services.asm` selector table/palette | `demo::Palette`, `RenderState` | delete selectors; texture views passed explicitly; 6-bit palette math preserved |
| `engine/core/math/*.asm` | `engine::math` free functions/templates | promote selftest models; SIMD via intrinsics with scalar fallback |
| `engine/core/render/texture_triangle_rasterizer.asm`, P4/P3/P8 faces | `engine::render::ExactRasterizer` (C++) | port scan conversion with explicit 16.16/i16 wrap; SIMD where equivalent; golden-frame gate |
| `software_sprite_blit.asm`, `palette_blend.asm` | `engine::render::IndexedBlit` / `Blend` | SSE2/AVX2 intrinsics + scalar fallback; mod-256 semantics explicit |
| P1–P8 `.asm` scenes + shared VR/water | `demo::scenes::P1..P8`, `demo::vr::WorldRenderer`, `demo::water::*` | port state machines into scene classes; feed both exact and enhanced backends; use C++ metadata |
| `object_loader.asm`, `object_normals.asm` | `demo::content::ObjectLoader` over `v3d_view` | typed V3D view → immutable mesh; remove 21-dword record in favor of structs |
| `engine/core/audio/*.asm`, `engine/platform/win32/audio_*.asm`, `platform/audio_*.asm` | `engine::audio::{Module,Tracker,Effects,Mixer,Ring,Runtime}` + `demo::AudioAdapter` | C++ port gated on FNV/trace corpus; libxmp only as oracle |
| `d3d11_asm_present.asm`, `win32_d3d_dispatch.asm` | existing `engine_d3d11_presenter.cpp` + C++ coordinator | drop-in; retain 6-bit→8-bit rounding and explicit present |
| `audio_ring_worker.asm` | existing `audio_pcm_stream.cpp` + new C++ runtime | drop-in host; new C++ producer/seek/runtime |
| `engine_timer_win32.asm`, `demo_timing_adapter.asm` | `engine::Timer` + `demo::TimingPolicy` | QPC 70 Hz; preserve delta semantics |
| `demo_log_format.asm`, `demo_stage_profiler.asm`, `timeline_trace_win32.asm` | `engine::Log`, `demo::Profiler`, `demo::Timeline` | `std::format`/`fmt` or `snprintf`; keep record formats byte-identical |
| Generated `.asm`/`.inc` | generated `.h`/`.cpp` | same generators, C++ output; same identity hashes |

### 5.4 Dual renderer backends

- **Exact C++ backend (`--renderer=exact`, and the default for the shipped product):** per-kernel C++ ports of `vk_tm_face`, P3/P4/P8 scan paths, P6 bump, P7/P2/P5 water, sprite blit, and Q15 transforms. Output is the 320×200 indexed framebuffer + 768-byte 6-bit palette; presentation uses the existing C++ presenter unchanged. Acceptance is byte-equal frames at every gold-master anchor.
- **Enhanced C++ backend (`--renderer=enhanced`, default only in the reference tool today):** the existing tiled renderer, double camera geometry, `geometry_pipeline`, AA/SSAA, sprite compositing, and float water. It stays reference/optional in the product unless the owner deliberately changes the default (ADR-3).
- Both backends share scene *description* (mesh/material/pass metadata from `scene_mesh_plan`, `scene_pass_plan`, projected profiles) but not execution state. This is the main opportunity to simplify: one typed scene graph, two rasterization policies.

### 5.5 Audio architecture

```text
ModuleView (bounded span) -> Parser -> Tracker (rows/ticks) -> Effects (per-channel state)
                          -> Mixer (continuous chunks + history) -> SPSC Ring<PCM, markers>
                          -> Producer thread -> AudioPcmStream (WASAPI) -> device
                                             ^                         |
                                             +-- published ModPos ------+
```

Use `std::array` for the 14-channel state and fixed capacities, `std::atomic` + `fetch_add` for sequence/ack, and `std::span` for borrowed module bytes. The two frozen corpora (`1BE9D4F5B3744B32` libxmp stream, `18C7451650A7C772` direct-tick) remain separate; the product C++ mixer must hit the direct-tick hash tick-for-tick and the row trace (`E827FA024D5B7867`, 2,688 transitions). `audio_libxmp.cpp` remains the oracle and an opt-in validation path only.

### 5.6 Platform layer

Replace raw vtable indexing with a small `ComPtr<T>` wrapper around `QueryInterface`/`Release`; keep explicit HRESULT checking and ordered teardown. Retain the existing C++ window/input/settings/startup-config providers unchanged. Replace `engine_log_sink_win32.asm` with a C++ sink that preserves the crash-safe `TryAcquireSRWLockExclusive` path (a plain `std::mutex` deadlocks in the exception filter — do not "simplify" it away). Keep the D3D11 6-bit palette conversion `(v*255+31)/63` and nearest-neighbour 4×/5× scaling exactly.

### 5.7 Asset and generated-data pipeline

```text
vodka_pack -> vodka.dat -> compress_assets.py -> VPK1 payload
                                              -> generated cpp/constexpr header (replaces embedded_runtime.asm.in)
vodka_asset_ids.cmake (SHA-256 gate) -> generated C++ enum/constexpr (replaces vodka_asset_ids.inc)
sin_tables tool -> constexpr table (replaces sin_tables.asm)
d3d11_shader_compile -> .cso -> C++ byte array or runtime compile (replaces d3d11_shader_paths.inc.in)
scene_catalog.def -> one generated C++ catalog (replaces NASM macro expansion)
```

Python and the Pascal-derived asset manifest stay; only the *output language* changes. Keep every existing golden hash check.

### 5.8 Timeline and synchronization

Keep the 70 Hz QPC deadline, `wait_vbl` delta, and `ModPos` semantics exactly. In C++, model the audio clock as an interface with a published `ModPos` snapshot; keep the existing caveat that markers are published at render-buffer copy, before `ReleaseBuffer`, with no endpoint-padding compensation. Do not claim audible sync from host tests. Portable frame capture (`--record`, `--timeline`, `--diag`) must remain byte-format-compatible so pre- and post-migration captures can be compared directly.

### 5.9 Performance strategy

- Replace AVX2 assembly in `xyz_transform`, `visibility`, `pcm_mixer`-adjacent blend paths, and sprite blit with MSVC intrinsics; keep scalar fallbacks and the existing `cpu_renderer.crosscheck` shape (8 golden frame hashes) as admission tests.
- Use the existing tiled C++ renderer's cache-friendly command/binning design as the enhanced path; for exact mode, keep tight scalar kernels but add SIMD only where a paired benchmark shows a repeatable win.
- Prefer contiguous `std::array`/`std::vector` of structs for hot data; avoid per-frame allocation; reuse the 64 MiB arena as a monotonic buffer for scene scratch.
- Add presenter timings to the profiler before using stage breakdowns; today PRESENT is folded into COMPOSE and the observer changes the measured path.
- Measure with paired alternating runs (≥7 pairs), median + 95% CI, checksum-admission, on a named host; never infer DOS/386 performance or a hard real-time bound.

---

## 6. Dependency map

### 6.1 Runtime dependency layers (arrows = "calls/uses")

```text
Product root (app/CLI/shutdown)
   -> Services (arena, clock, palette, present, audio, input, log)
        -> Engine providers (memory, timer, window, input, settings, presenter, audio stream, log/file/crash)
             -> Win32 / COM / D3D11 / WASAPI
   -> SceneRegistry -> P1..P8 -> {ExactCxx | EnhancedCxx} -> Framebuffer/Palette -> Presenter
                     -> shared VR/water/object loader -> Engine math/render kernels
   -> AudioEngine -> tracker/effects/mixer/ring -> AudioPcmStream
```

### 6.2 Migration dependency constraints

| Predecessor | Successors it unblocks | Why |
| --- | --- | --- |
| Wave 0 gold master + dual-kernel harness | every wave | without it, no conversion is reviewable |
| C++ arena + memory provider (drop-in) | all scenes, object loader, audio storage | removes `Code32_addr` and offset arithmetic |
| C++ timer/clock (drop-in policy) | scenes, audio timeline | `ModPos`/VBL key all captures |
| C++ audio core (parser→tracker→effects→mixer→ring) | audio runtime/producer, full-scene timing | scene boundaries follow the audio clock |
| C++ exact raster kernels | P1/P3/P4/P8, shared VR, water effects | scenes call these per face |
| shared VR C++ port | P2, P5 | both use `vk_vr_world_render_frame` |
| water C++ port | P2, P5, P7 | shared ripple includes + scene-specific drivers |
| P4 C++ port (has drop-in raster model) | other 3D scenes (pattern) | best-covered scene, low-risk first 3D conversion |
| C++ presenter + audio host | product root flip | removes the last platform ABI blockers |
| Audit inversion | final deletion of NASM | audits currently fail if NASM disappears |

### 6.3 Generated-file DAG (must be rewired in the same change as its consumer)

```text
scene_catalog.def ----> NASM macro tables (today)  / C++ catalog (target)
VODKA.TXT + data ----> vodka_pack -> vodka.dat -> compress_assets.py
                    -> voodka_payload_sizes.inc / embedded runtime .asm  (target: .h/.cpp)
                    -> vodka_asset_ids.inc (target: C++ enum)
sin_tables tool ----> sin_tables.asm (target: constexpr .h)
shader tool --------> .cso + d3d11_shader_paths.inc.in (target: C++ bytes/runtime compile)
engine .inc sidecars -> C ABI static_assert mirrors (delete once no NASM consumer)
```

---

## 7. Prioritized migration roadmap

### 7.1 Per-component migration pattern (repeat for every item)

```text
current NASM implementation
        |
        +--> freeze gold-master evidence (frames/palette/PCM/status)
        |
        +--> C++ candidate under a distinct symbol/type (e.g. math::rotate_q15_cxx)
        |
        +--> dual harness: NASM and C++ consume the SAME fixture, compare every byte
        |
        +--> production selector flag routes one scene/kernel to C++ (default = NASM)
        |
        +--> full-scene/full-demo gates green with C++ selected
        |
        +--> delete the NASM implementation and the flag; commit
```

Every step is independently implementable, testable, reviewable, and committable. Never remove the old implementation in the same commit that introduces the candidate. Keep the shipped `VOODKA.exe` runnable at every intermediate commit.

### 7.2 Waves

| Wave | Theme | Scope | Exit criterion |
| --- | --- | --- | --- |
| **W0** | Freeze and build oracles | gold-master captures for all 8 scenes; frozen PCM/trace corpora; promote selftest C++ models to provider TUs; build `harness.gen_dual_kernel`; add `render.migration_fullframe`; add independent C++ scene oracle skeleton | Every frozen hash reproducible from the pinned pre-migration exe; per-kernel dual harnesses green; no production source changed |
| **W1** | Build/product skeleton | introduce `VOODKA_CXX` product with C++ root + existing C++ window/input/settings/presenter/memory providers; still links NASM scene/audio archives; `/ENTRY` and audits adapted in parallel | `VOODKA_CXX --renderer=exact` reproduces gold master at all anchors; Unit/Integration green under the new audit |
| **W2** | Host/platform services | C++ timer, file writer, log sink, crash filter, title, D3D dispatch/recording, WASAPI host, audio runtime/controller/seek/workers, arena/archive | All `win32.*`, `d3d11.*`, `audio.*` ABI probes pass against C++ providers; no NASM host objects in `VOODKA_CXX` |
| **W3** | Engine math/render kernels | `sqrt3`, lower_bound, radix/depth sort, camera/rotation/fixed rotation, transform/visibility/normals, CPU dispatch, texture mapper, sprite blit, P4 math | Per-kernel bit equality on ≥1,000 deterministic cases; `processorek_nevosolek.{raster,math}`, `renderer.*crosscheck`, `cpu_renderer.crosscheck` green |
| **W4** | Audio core and runtime | parser, validator, event decoder, voice state, sequencer, effects, mixer, ring, storage; C++ producer/consumer/seek | Full PCM byte/frame equality, FNV hashes, 2,688-row trace, zero underruns, terminal ModPos `0x2803` |
| **W5** | Scenes and effects, one at a time | order: P6 → P7 → P4 → P1 → P3 → P8 → shared VR → P5 → P2 (each flags itself) | Converted scene matches every gold-master anchor byte-for-byte (indexed + palette) before the next scene starts |
| **W6** | EOS/bridge/data cleanup | delete `eos_dispatch`, selector table, `Code32_addr`, generated `.asm`/`.inc`, `extern "C"` vk_* veneers, ABI sidecars; port the 3 C decoder files if ADR-7 requires | No `.asm`/`.inc` inputs in any product or validation target; C++ generated headers hash-identical to old `.inc` |
| **W7** | Retire validation ASM and finalize | port/delete 20 validation `.asm` files; invert static audits; full Unit/Integration/All, long-run A/B, packaging | Definition of Done (§12) met; release tag produced by unmodified `release.yml` |

### 7.3 Wave-by-component matrix

| Component | Wave | Predecessor | Oracle used |
| --- | --- | --- | --- |
| Arena/memory, window/input/settings | W1 | W0 | `engine.memory_*`, `win32.*_abi` |
| Timer, log, file, crash, title | W2 | W1 | `win32.*`, reentrancy probe |
| D3D11 presenter + dispatch | W2 | W1 | GPU readback + `d3d11.*` |
| WASAPI host + audio runtime | W2/W4 | W1 | `audio.live_wasapi_*` |
| Math kernels | W3 | W0 | per-kernel dual harness |
| Exact raster/sprite | W3 | W3 math | `processorek_nevosolek.raster`, frame hashes |
| Audio DSP | W4 | W2 host | FNV/trace corpora |
| P6/P7 effects | W5 | W3/W4 | water/bump frame parity |
| P4 | W5 | W3 raster | `render.assembly_p4_fullframe` |
| P1/P3/P8 | W5 | W3/W4 | gold-master frames |
| Shared VR, P5, P2 | W5 | P4 pattern + W3/W4 | `vr_world_loop.crosscheck`, gold-master frames |
| Generated data/build/audits | W6/W7 | all | hash gates, PE/source audits |

---

## 8. Granular implementation checklist with acceptance criteria

### W0 — Freeze and oracles

| ID | Action | Acceptance criteria / evidence |
| --- | --- | --- |
| M0.1 | Tag/pin the pre-migration revision and executable SHA-256; record the exact build command and host. | A signed manifest with git rev, exe SHA-256, toolchain versions, and `build.ps1` invocation. |
| M0.2 | Capture `VOODKA.exe --part N --record <dir> --timeline <file>` for all eight scenes; freeze `frames.raw`, `frames.meta`, `timeline.txt`, GPU diag samples. | 44+ anchors with raw/index/palette SHA-256; `renderer_contract_baseline.py` format; committed `SHA256SUMS`. |
| M0.3 | Freeze full-run evidence (263 s, ≥17,000 timeline rows, terminal ModPos `0x2803`, zero underruns) using `export_runtime_baseline.py`. | Report with per-scene checkpoints, P8 outro fixtures, audio shutdown counters. |
| M0.4 | Freeze both PCM corpora and row/tick traces into source-controlled artifacts. | FNV `1BE9D4F5B3744B32` / `18C7451650A7C772`, row trace `E827FA024D5B7867`, 2,688 transitions; reproducible by `audio.oracle`/`audio.mod_*`. |
| M0.5 | Add `harness.gen_dual_kernel` generating NASM-vs-C++ probe pairs for each core kernel. | ≥1,000 deterministic cases/kernel, zero byte/status differences, zero guard-byte writes; `module-equiv.csv` committed. |
| M0.6 | Generalize `p4_production_frame_parity.py` to `render.migration_fullframe` for P1–P8. | `--timeline-replay --timeline-replay-fast` parity at all anchors; labels include `indexed-frame-equality;palette-timing-equality`. |
| M0.7 | Promote tool-only C++ models (`mrotate`, `cammat`, `vvis`, normals, `p2path/world/draw/loop`, `persp`, raster reference, lower_bound) to production TUs while keeping crosschecks. | CTest crosschecks unchanged; models compile into `voodka_engine_core_cxx` and are consumed by W3/W5 code. |
| M0.8 | Create independent C++ scene-oracle skeleton (`scene.cxx_oracle`) with no NASM scene objects. | Builds, links, runs at least P4 with zero NASM scene symbols in its map. |

### W1 — Build/product skeleton

| ID | Action | Acceptance criteria / evidence |
| --- | --- | --- |
| M1.1 | Add a C++ composition root `VOODKA_CXX` using `platform/app.cpp` with exact renderer forced; keep old `VOODKA` untouched. | Both executables build from one CMake graph; `VOODKA_CXX --selftest` exit 0. |
| M1.2 | Switch `VOODKA_CXX` to C++ entry (retain `/ENTRY` symbol name via `extern "C"` or update verifier) and `LINKER_LANGUAGE CXX`. | PE32+ GUI, x64, ASLR/NX; map shows C++ entry; `win32.production_entry` equivalent passes. |
| M1.3 | Adopt drop-in C++ arena, window, input, settings, presenter, and audio host providers in `VOODKA_CXX`. | `engine.memory_*`, `win32.*`, `d3d11.*`, `engine.audio_pcm_stream_*` gates green; gold-master anchors byte-equal. |
| M1.4 | Add parallel `verify_cpp_production.ps1` (do not delete old verifier yet). | Asserts C++ closure, no NASM inputs in `VOODKA_CXX`, PE/import policy per ADR-1. |
| M1.5 | Resolve ADR-1 explicitly and record the import allow-list. | Owner-approved decision in `docs/`; import audit list updated accordingly. |

### W2 — Host/platform services

| ID | Action | Acceptance criteria / evidence |
| --- | --- | --- |
| M2.1 | C++ timer service + demo timing policy. | 70 Hz deadline, delta semantics, pause/resume, QPC values within documented tolerance; `win32.*timer*` probes green. |
| M2.2 | C++ log sink, file writer, crash filter, title, formatter. | Byte-identical `voodka.log`, timeline and crash lines; reentrancy probe green; no lost crash context. |
| M2.3 | C++ D3D dispatch: palette split/range, recording VPMD, GPU readback, present policy. | `win32.d3d_dispatch`, `presentation.layout`, readback bytes identical to baseline. |
| M2.4 | C++ WASAPI host and audio runtime/controller/seek/worker adapters. | `audio.live_wasapi_control/_seek/_stress/_longrun` green, zero underruns, ordered COM release. |
| M2.5 | C++ archive/content provider (VPK1 decode path, embedded payload, named asset IDs). | `embedded.payload`, `vodka.golden_hash`, `vodka.asset_ids` green; no filesystem probing in product. |
| M2.6 | C++ progress/timeline/profiler recording. | Cue-by-cue equality and A/V trace format equality; profiler report format unchanged. |

### W3 — Engine math/render kernels

| ID | Action | Acceptance criteria / evidence |
| --- | --- | --- |
| M3.1 | Port `sqrt3_u32`, `lower_bound`, radix/depth sort, camera matrix. | hash/diff harness ≥1,000 cases; existing crosschecks green. |
| M3.2 | Port `rotation_q15`, `fixed_rotation_q15`, `xyz_transform`, `visibility`, `vertex_normals`, `cpu_dispatch`. | `shrd15` vs `sar15` verified; AVX2/scalar equal; guard bytes untouched; `vrot/vvis/normals/fixed_rotation` crosschecks green. |
| M3.3 | Port `vk_tm_face` and `software_sprite_blit`/`palette_blend`. | `renderer.texture_triangle.crosscheck`, `processorek_nevosolek.raster`, sprite selftest; SIMD/scalar bit-equal. |
| M3.4 | Port P4 `/6` math and scanline setup helpers. | Exhaustive 65,536-case `processorek_nevosolek.math` green. |
| M3.5 | Remove NASM math/render objects from the C++ candidate library. | Map audit shows no ASM objects; all crosschecks still green. |

### W4 — Audio core

| ID | Action | Acceptance criteria / evidence |
| --- | --- | --- |
| M4.1 | C++ module parser + validator. | `audio.mod_parse`, `engine.audio_module_contract` against libxmp inventory. |
| M4.2 | C++ event decoder + voice trace + sequencer. | `audio.mod_events/_voices/_trace` exact; row trace FNV `E827FA024D5B7867`. |
| M4.3 | C++ effects/tick state machine (x87-equivalent rounding). | `audio.mod_ticks` all 188,160 snapshots; no drift over 13,440 ticks. |
| M4.4 | C++ continuous mixer + 16-bit phase + anti-click/ramp history. | `audio.mod_pcm`, `audio.mod_stream`; full FNV `18C7451650A7C772`, zero sample mismatches. |
| M4.5 | C++ SPSC ring, storage, producer, seek transaction, runtime query/pause. | `audio.live_tracker/_ring`, `audio.lookup/sync/seek/controller/lifecycle/workers`, zero marker/underrun events. |
| M4.6 | Full-demo A/V run with C++ audio. | Terminal ModPos `0x2803`, scene boundaries align with gold master, audio ≥200 s, zero underruns. |

### W5 — Scenes (repeat per scene)

| ID | Action | Acceptance criteria / evidence |
| --- | --- | --- |
| M5.1 | Port P6 bump scene (state, table, word ModPos compare). | All P6 gold-master frames + palette byte-equal; `render.assembly_p6_scene` green. |
| M5.2 | Port P7 water phases, page buffers, `vk_p7_mix`. | `water.frame_parity` anchors + live `render.migration_fullframe` P7 pass. |
| M5.3 | Port P4 (scene + exact raster via promoted C++ model). | `render.assembly_p4_fullframe` and all P4 anchors byte-equal. |
| M5.4 | Port P1 (wipes, cut table, logo, flash, exact/enhanced routes). | All P1 anchors byte-equal; exact route selected. |
| M5.5 | Port P3 (tunnel table, 32-screen ring, dual-texture face, flashes). | `toonel.crosscheck` + all P3 anchors byte-equal. |
| M5.6 | Port P8 (TR2 records, phong, rotation, long outro presents). | All P8 anchors incl. `0x2705`/`0x2708` outro fixtures byte-equal. |
| M5.7 | Port shared VR world loop, object prepare, projection, visibility adapters, object rasterizer. | `persp/vprep/vr_object_draw/vr_world_loop` crosschecks + P2/P5 smoke green. |
| M5.8 | Port P5 (morph chain, camera path, mirror water, intro overlays). | All P5 anchors incl. morph/water byte-equal; P5 epilogue state correct. |
| M5.9 | Port P2 (camera path/views, world walk, stadium water, fade). | All P2 anchors byte-equal; `swiatynia_city.path/world.crosscheck` green. |
| M5.10 | Delete per-scene NASM + flag once that scene passes. | One scene per commit; map audit shows one fewer ASM object; full suite green after each commit. |

### W6 — Cleanup

| ID | Action | Acceptance criteria / evidence |
| --- | --- | --- |
| M6.1 | Delete `eos_dispatch.asm`, `eos.inc`, selector table, `Code32_addr`, legacy adapters. | No EOS symbols in any product map; `wait_vbl` delta and ModPos behavior unchanged in full run. |
| M6.2 | Replace generated assembler artifacts with C++ headers/TUs; keep SHA-256 gates. | `vodka.asset_ids`, `toolset.sin_tables_baseline`, `embedded.payload`, `pal.*` green; no generated `.asm` files. |
| M6.3 | Delete `extern "C"`/decorated bridge declarations and ABI sidecars; keep C++ contract tests as `static_assert`. | `abi.shared_layout`, `abi.header_c`, `demo.memory_contract` green with C++ golden constants; no `vk_*` veneers. |
| M6.4 | Resolve ADR-7 (port or keep vendored C decoders). | Documented decision; if ported, payload hashes unchanged and PE still self-contained. |
| M6.5 | Apply C++20/RAII/span cleanup to promoted code; remove dead `#else` ASM branches in `app.cpp`/`bridge.cpp`/`log.cpp`. | `/W4` clean (or documented warnings), sanitizer corpus clean, no behavioral change. |

### W7 — Validation retirement and finalization

| ID | Action | Acceptance criteria / evidence |
| --- | --- | --- |
| M7.1 | Port or delete the 20 validation `.asm` files. | CMake configure succeeds with `ASM_NASM` removed; all replaced CTest gates green. |
| M7.2 | Invert `verify_production.ps1` and all `abi.*`/`check_*.py` audits. | New verifier requires ≥1 C++ source, zero NASM, approved imports; full `-TestSuite All` green. |
| M7.3 | Run paired long-run performance A/B (`perf.migration_ab`). | ≥7 pairs, median + 95% CI, no p95 regression beyond agreed tolerance, equal frame keys/hashes, no new missed retraces/underruns. |
| M7.4 | Full clean Release + Debug builds, `-TestSuite All`, `-FullRun -PackageRun`. | 170+ tests pass or explicitly justified skips; full run exit 0, terminal ModPos `0x2803`, audio ≥200 s, one-file package hash matches. |
| M7.5 | Commit the final documentation update (this plan → as-built record). | Docs index, `BUILDING.md`, `PORTING_NOTES.md`, and history updated to reflect pure C++; no source changes in the same commit as docs-only cleanup unless required. |

---

## 9. Testing and benchmarking strategy

### 9.1 Golden baseline

Freeze before Wave 1: per-scene `frames.raw` (N × 64,768 B = 64,000 indexed pixels + 768-byte 6-bit palette), `frames.meta` (`VPMD`+`<I 2>` header, 12 B/record: `Q vbl`, `I last_scene_requested_modpos`), reference `frames.csv`, `timeline.txt` (`# frame qpc_us modpos audio_elapsed_us`), GPU diag (`frame_src.raw` 256,000 B, `frame_pal.raw` 3,072 B, `frame_gpu.raw` 16,384,000 B), full-run A/V report, and both audio corpora. Store under `reference/captures/cpp-migration-baseline/` with `manifest.csv`, `SHA256SUMS`, pinned exe SHA and git rev, following `renderer-contract-baseline/README.md`.

### 9.2 Tiered gates

| Tier | Gate | Command / filter | Purpose in migration |
| --- | --- | --- | --- |
| 0 | `vodka.golden_hash`, `embedded.payload`, `renderer_contract_baseline.integrity`, `water.frame_parity`, `audio.oracle` | `ctest -R '^(vodka.golden_hash|embedded.payload|renderer_contract_baseline.integrity|water.frame_parity|audio.oracle)$'` | prove frozen inputs/captures intact |
| 1 | `engine.*crosscheck`, `renderer.texture_triangle.crosscheck`, `processorek_nevosolek.{raster,math}`, `mrotate/cammat/vrot/vvis/normals/loader/v2d/toonel/palette.crosscheck`, new dual-kernel harness | Unit label | per-kernel bit equality |
| 2 | `persp/vprep/vr_object_draw/vr_world_loop.crosscheck`, `geometry.*`, `enhanced_renderer.*`, `filter_capture.ps1` | Unit + paired capture scripts | geometry/world/raster composition |
| 3 | new `render.migration_fullframe`, `render.assembly_p4_fullframe`, `render.assembly_pN_scene` | Integration, desktop, D3D11 | whole-frame indexed+palette equality per scene |
| 4 | `audio.mod_*`, `audio.live_*`, `engine.audio_*`, `audio.live_wasapi_*` | Integration, WASAPI | PCM, trace, timeline, device stability |
| 5 | `win32.*`, `d3d11.*`, `bridge.*`, `timer.*`, `abi.*`, new `abi.cpp_closure_audit`, `sanitize.corpus` | Unit + Integration | host ABI, layout, memory safety |
| 6 | `verify_production.ps1` (inverted), `package_release.ps1`, `perf.migration_ab` | Full run | product closure, packaging, performance |

Supported commands (from `AGENTS.md`/`BUILDING.md`):

```powershell
.\port\build.ps1 -Config Release -Test
.\port\build.ps1 -Config Release -Test -TestSuite Integration
.\port\build.ps1 -Config Release -Test -TestSuite All
ctest --test-dir port\build\Release -C Release --output-on-failure -R <name>
ctest --test-dir port\build\Release -C Release -L '^unit$'
.\port\verify_production.ps1 -Config Release -RunTests -TestSuite Integration -PackageRun -FullRun
```

### 9.3 New tools to add (with acceptance criteria)

| Tool | Shape | Acceptance |
| --- | --- | --- |
| `harness.gen_dual_kernel` | paired NASM/C++ probes, shared fixture, guard bytes | ≥1,000 cases/kernel, zero diffs/guard writes, per-kernel hash report |
| `render.migration_fullframe` | parameterized P4 parity harness for P1–P8 | zero indexed/palette byte diffs at all 44+ anchors |
| `renderer_migration_baseline.py` | gold-master generator/verifier | reproduces every declared hash from pinned exe and git rev |
| `scene.cxx_oracle` | C++-only scene-core executable | all 8 scenes at every anchor; zero NASM scene symbols |
| `audio.full_pcm_compare` + `audio.conformance` | full device PCM dump + malformed-module fuzz | byte-exact full streams, both FNV values, 100% documented statuses under ASan |
| `perf.migration_ab` | paired long-run A/B with `-ControlExe`/`-CandidateExe` | ≥7 pairs, median + CI, equal frame keys, agreed p95 tolerance |
| `abi.cpp_closure_audit` | inverted COFF/source audit | zero NASM inputs, one C++ provider per service, no duplicate exports |
| `sanitize.corpus` | ASan/UBSan/MSan replay of captures and audio seeds | zero findings, deterministic across worker counts 1/4/8 |

### 9.4 Benchmark methodology and caveats

Use the existing paired harnesses (`aa_benchmark.ps1`, `geometry_scene_pairs.ps1`, `cpu_renderer.performance`, `vr_world_loop.performance`, `enhanced_renderer.performance`, `water.*performance`, registration `-DVOODKA_REGISTER_PERFORMANCE_TESTS=ON`). Preserve their rules: checksum/key equality as admission, ≥7 alternating pairs, median + 95% CI, named host/CPU/build, RUN_SERIAL for device tests. Known caveats to carry forward:

- PRESENT is not stamped inside the presenter; cost is folded into COMPOSE and the observer perturbs the path. Add presenter stamps before using stage breakdowns.
- Do not add overlapping timing components (`raster_non_sampling_worker_ns` is summed worker time; `setup_wall_ns` overlaps clip/setup/binning; post-filter overlaps presentation).
- AVX2 checks skip on hosts without AVX2; `pal.repro` skips without archival OMF inputs. Report skips explicitly.
- ~70 fps is an observation, not a hard real-time bound; endpoint-audible sync and physical DOS behavior remain unproven.

### 9.5 Memory safety and numerical precision

- Compile promoted C++ with `/W4`, `/fp:precise` for exact kernels, and a dedicated sanitizer configuration; run `sanitize.corpus` over all frozen captures, malformed MODs, malformed archives, and randomized tile/worker counts.
- Add `static_assert(sizeof/offsetof)` for every legacy record that still crosses a boundary, but treat these as *temporary* migration guards; the target has one C++ definition per structure.
- For x87-derived audio math, compare `std::log2`/`std::exp2` results bit-for-bit against the frozen 188,160 per-channel snapshots; if MSVC double math differs, isolate a rounding-compat helper rather than changing the golden corpus.
- Verify no out-of-bounds writes with guard bytes around framebuffer/palette/ring buffers for every kernel and scene.

---

## 10. Risk assessment and mitigation

| Risk | Likelihood | Impact | Mitigation / gate |
| --- | --- | --- | --- |
| Oracle disappears when scenes convert (reference shares NASM scenes) | High | Critical | W0 gold master + independent C++ oracle (M0.2, M0.8); never convert without live full-frame gate |
| Exact mode lost by switching to enhanced renderer | High | Critical | ADR-3; dual backends; per-anchor indexed+palette equality required for exact path |
| x87/double rounding changes PCM | High | High | frozen FNV/tick snapshots; isolated rounding helpers; `audio.mod_ticks`/`audio.mod_pcm` gates |
| Audio clock drift shifts scene boundaries | Medium | Critical | C++ audio converted before scenes (W4 before W5); ModPos trace gate; full-run terminal `0x2803` |
| Fixed-point wrap/narrowing mistakes | High | High | named helpers (`sar15`, `shrd15`, `low16`, `umod256`), guard-byte dual harness, exhaustive P4 `/6` test |
| Palette/DAC or present-coupling regression | Medium | High | 6-bit math retained until upload; `(v*255+31)/63` unchanged; explicit present on palette change; frame+palette hash gates |
| Performance regression from C++ | Medium | High | paired A/B with CI, SIMD intrinsics, no fast-math in exact kernels, agreed p95 tolerance |
| No-CRT constraint reintroduces hand-rolled UB-prone code | Medium | Medium | ADR-1 allows CRT/STL; if retained, reuse proven `/GS- /Zl` policy and sanitizer corpus |
| Static audits fail spuriously during hybrid state | High | Medium | parallel `verify_cpp_production.ps1`; invert old audits only in W7; keep both green until then |
| Generated asset-ID/order drift | Low | Critical | keep SHA-256-gated generators; C++ enum generated from same manifest; `vodka.asset_ids` gate |
| D3D11/WASAPI lifetime/teardown regression | Medium | High | RAII + ordered release; retain crash-safe logger; existing live probes; note unresolved no-record shutdown fault is pre-existing |
| Scope creep into DOS source | Low | High | explicit out-of-scope boundary; `reference/` trees remain read-only |
| Validation ASM keeps NASM in CI | High | Medium | W7 retires all 20 probe `.asm` files; configure must succeed without `ASM_NASM` |
| Schedule/effort underestimated | Medium | Medium | wave exit criteria are commit boundaries; stop/go after W0 and W4 |

---

## 11. Removal plan for obsolete code, dependencies, and build configuration

| Obsolete item | Removal wave | Replacement |
| --- | --- | --- |
| `project(... ASM_NASM)` and NASM include path | W7 | `LANGUAGES C CXX` (+RC) |
| vendored `modules/nasm/nasm.exe`, `VOODKA_NASM_BIN`, `-DCMAKE_ASM_NASM_COMPILER`, `NASM` env line | W7 | none |
| generated `embedded_runtime.asm.in`, `voodka_payload_sizes.inc`, `d3d11_shader_paths.inc.in`, `sin_tables.asm`, `vodka_asset_ids.inc` | W6 | C++ constexpr headers/TUs, same SHA gates |
| `VOODKA_PLATFORM_SOURCES` C/C++ ban, `LINKER_LANGUAGE ASM_NASM`, `/ENTRY:asm_voodka_process_entry` (or C++ symbol), `VOODKA_ASSEMBLY_PLATFORM=1` | W1/W6 | C++ root, `LINKER_LANGUAGE CXX`, updated verifier |
| `verify_production.ps1` "zero ClCompile / ≥1 NASM" assertions, `build.addr32`, `check_asm_abi.py`, provider-isolation audits | W7 | inverted C++ closure audits |
| 131 `.asm` + 69 `.inc` source files | W1–W7 | typed C++ modules and constexpr data |
| 20 validation `.asm` probes/fixtures | W7 | C++ probes or equivalent CTest coverage |
| `eos.inc`, `eos_dispatch.asm`, selector table, `Code32_addr`, fixed-offset ABI sidecars | W6 | typed service interfaces, spans, RAII |
| `demo_log_format.asm`, `asm_log_vformat`, `extern "C"` vk_* declarations, `#pragma comment(linker,"/include:...")` | W2/W6 | standard C++ formatting, direct calls |
| GCC inline-asm branch in `enhanced_renderer.cpp:322` | W1 | `_xgetbv(0)` (already present at `:318-319`) |
| libxmp in product (currently absent; keep out) | never | oracle-only; any adoption requires ADR-2 sign-off |

Packaging (`package_release.ps1`) and the release workflow (`.github/workflows/release.yml`) remain structurally unchanged; update the assembly-specific comment at `package_release.ps1:67-68` and rely on the inverted verifier.

---

## 12. Definition of Done for the entire migration

1. **Zero assembler in Windows targets:** no `.asm`/`.inc` source or generated ASM in any CMake target under `port/`; configure succeeds with `ASM_NASM` removed and without `modules/nasm`; no NASM symbols or COFF objects in any product or probe map.
2. **One compiler:** all product and validation code compiles with MSVC; no inline assembly; CPU feature detection uses `__cpuid`/`_xgetbv` and SIMD uses intrinsics with scalar fallbacks.
3. **Pure C++ structure:** typed `Arena`/`Palette`/`Framebuffer`/`ModPos`/scene interfaces; RAII Win32/COM/D3D11/WASAPI; atomics for the audio ring; no `Code32_addr`, selector table, EOS dispatch, `extern "C"` vk_* veneers, or `.inc` ABI mirrors required by the product.
4. **Behavioral fidelity:** all 8 scenes match every frozen gold-master anchor byte-for-byte in indexed pixels and 6-bit palette; `--renderer=exact` remains available and default for the shipped product; enhanced mode still available as before; `--scene`, `--part`, `--modpos`, `--ms`, `--order`, `--timeline-replay` and all diagnostics flags behave identically.
5. **Audio fidelity:** full PCM byte equality for the direct-tick corpus (FNV `18C7451650A7C772`), libxmp oracle corpus unchanged (`1BE9D4F5B3744B32`), row trace `E827FA024D5B7867`, terminal ModPos `0x2803`, zero underruns, pause/seek/repeated-seek/shutdown stress green; endpoint-audible sync remains explicitly unproven rather than claimed.
6. **Timing:** 70 Hz QPC pacing and `wait_vbl` delta semantics preserved; full run ≥17,000 timeline rows, audio ≥200 s, scene boundaries within the already-documented tolerance.
7. **Quality:** Unit + Integration + All matrices green with explicit skips only for documented host limitations; sanitizer corpus clean; no new compiler warnings of concern; static audits inverted and green.
8. **Performance:** paired A/B shows no unjustified p95 regression beyond the agreed tolerance on the named host, with equal frame keys and hashes; report includes median and 95% CI.
9. **Packaging/release:** `verify_production.ps1` (or successor) passes, `package_release.ps1` produces the executable-only ZIP with matching SHA-256, and the unmodified release tag workflow succeeds.
10. **Preservation:** original DOS source and `reference/` trees untouched; historical migration docs retained; this plan updated to as-built status; all decisions in §2.2 recorded with owner approval.

---

## Appendix A — quick numeric contract reference

| Contract | Value / rule |
| --- | --- |
| Arena | 64 MiB, prefix `0x40000`, backbuffer `0x10000`, framebuffer `0x20000`, 16-byte bump, zero fill |
| Frame record | 64,000 indexed bytes + 768 palette bytes = 64,768 B; 320×200, pitch 320 |
| Palette | 6-bit DAC; upload `(v*255+31)/63` |
| ModPos | `(order << 8) | row`; terminal `0x2803` |
| Clock | QPC 70 Hz; `wait_vbl` = retrace counter delta (first result from zero) |
| MOD | 14CH, 44.1 kHz S16 stereo, 31 samples, 128 orders, 64 rows/pattern, 36 period entries |
| Tick | `2500/BPM` ms truncated; `110250/BPM` frames; Fxx `<0x20` speed else BPM |
| Mixer | downmix `>>11`, clamp i16, 16.16 phase, anti-click `(mul>>8)²×tail>>32` |
| Fixed point | Q15 `sar 15` vs `shrd 15` are distinct; Q4 normals; uint16 incidence wrap; low-32 products |
| Sorts | 4-pass stable radix (LSB first); depth key `(uint16)((int16)low16(depth)>>shift)` |
| Scene windows | P1 `0x0000–0x0400`, P2 `0x0400–0x0B40`, P3 `0x0B40–0x0D40`, P4 `0x0D40–0x1400`, P5 `0x1400–0x1B40`, P6 `0x1B40–0x1C40`, P7 `0x1C40–0x2040`, P8 `0x2040–0x2708` |

## Appendix B — primary source references

- Product graph: `port/platform/CMakeLists.txt:138-207`, `port/demo/CMakeLists.txt:36-85`, `port/engine/CMakeLists.txt:3-55`, `port/CMakeLists.txt:9,14,55-61,124-220`.
- Invariants: `docs/PORTING_NOTES.md:45-202`, `docs/ARCHITECTURE_ASSESSMENT.md:137-224`.
- Inverse migration history (what was converted to ASM and therefore what C++ oracle exists): `docs/history/ASSEMBLY_MIGRATION_PLAN.md`, `docs/history/RELEASE_COMPLETION.md`.
- Audio: `docs/AUDIO_ENGINE_ARCHITECTURE.md`, `port/engine/core/audio/`, `port/tools/validate/audio_*`.
- Renderer: `docs/ENHANCED_RENDERER.md`, `docs/RENDERER_ARCHITECTURE.md`, `docs/CPU_RENDERER_MODERNIZATION.md`, `docs/GEOMETRY_NUMERIC_CONTRACTS.md`, `docs/WATER_RENDERING_SYSTEM_ARCHITECTURE.md`.
- Validation: `docs/BUILDING.md`, `port/CMakeLists.txt:900-1130,1200-2240,2350-2675`, `port/tools/validate/`, `reference/captures/`.
- Build/run commands and diagnostics: `AGENTS.md`.
