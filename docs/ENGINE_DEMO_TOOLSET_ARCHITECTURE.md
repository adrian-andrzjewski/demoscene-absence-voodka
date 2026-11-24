# VOODKA Engine, Demo, and Toolset Architecture

**Status:** Migration execution in progress; this document and its checklist are the implementation record

**Source review:** 2026-11-23
**Scope:** Recovered DOS sources and assets, native Windows x64 port, exact and reference products, VIRTUAL, build graph, tools, and validation.

## Executive decision

The repository contains the ingredients for three areas, and the build graph now assigns explicit Engine, Demo, reference, Toolset and validation targets. The source tree and several runtime/service boundaries still need extraction. The first verified split isolated OS-free audio primitives and two Win32 providers; product-specific compatibility bridges now belong to the Demo archive alongside app, EOS, scene and P2/P5 VR code. D08a moved the EOS service contract under Demo compatibility and removed its allocation-service dependency from the sorter implementation. D08b1 moved the arena base and indexed-surface offsets into Demo-owned compatibility contracts. The root CMake graph still configures production, reference, viewers, generators and tests together. The remaining work is ownership correction and source movement behind the contracts recorded here, not another broad abstraction layer.

The target is a small set of acyclic build modules with explicit ownership and one composition root per product:

- **Engine** owns reusable runtime contracts and implementations: bounded memory and asset services, the exact tracker/PCM transport, platform timing, Windows host/input, WASAPI, indexed-frame presentation, and only renderer/math kernels with proven scene-neutral contracts.
- **Demo** owns VOODKA scene entry points and effects, the shared P2/P5 VR scene system, scene and timeline policy, EOS compatibility, fixed DOS-compatible memory views, scene profiles/data, and asset identity.
- **Toolset** owns packers, generators, converters, viewers, diagnostics, benchmarks, validation harnesses, and release/build utilities. Tools can be build-time inputs; no Toolset binary or library is linked or loaded by a running product.
- **Product composition roots** wire Engine services to a Demo entry point. Engine never imports Demo symbols. Demo depends on Engine contracts. There is no runtime plugin system and no per-scene polymorphic rewrite.
- **Windows x64 remains the only supported native platform.** Engine boundaries isolate the existing Win32 implementation; they do not claim Linux, DOS, or another backend.
- Exact output and timing behavior remain migration contracts. Enhanced rendering and libxmp stay with the reference product. The XZ decoder remains the documented small C/no-CRT production exception.

Start with target ownership and build graph changes at current paths. Move files only after the target boundary and call graph are proven. The proposed directories are an eventual organization, not a mass-move requirement.

## Scope and compatibility rules

This is the migration plan and evidence ledger; the Engine/Demo/Toolset target split is not complete. Preserve these repository facts and product contracts:

1. The recovered TASM source and DANE assets under [demoscene-absence-voodka-master](../demoscene-absence-voodka-master/README.md) remain the canonical reconstruction source. [reference/source](../reference/source/README.md) and [reference/release](../reference/release/README.md) remain provenance copies, never migration destinations.
2. The original DOS build still requires external TASM/TLINK/EOS material. A native build, emulator capture, or static source audit does not qualify physical DOS compatibility.
3. Shipped VOODKA remains an exact NASM x64 product with no C++ runtime, CRT, libxmp playback library, enhanced renderer, viewer, or test object. The existing minimal freestanding XZ decoder and its vendored depacker sources are the one C production component.
4. The logic framebuffer remains 320x200 indexed pixels with a 256-entry palette. Preserve the current arena overlays at 0x10000 and 0x20000, palette conversion/rounding, explicit present points, point-sampled integer scaling, black bars, and frame-recording contract.
5. Preserve the 64 MiB arena and 32-bit base-relative offsets at the assembly compatibility boundary. Add observability behind this boundary; do not change the legacy representation during module extraction.
6. Preserve EOS dispatch behavior, including wait_vbl delta semantics, ModPos encoding as order in the high byte and row in the low byte, service call points, and scene exit/stack/register behavior.
7. The scene clock uses the audio-published ModPos contract. The WASAPI probe's marker walk occurs after PCM is copied into the current render buffer and before ReleaseBuffer. Describe this as a render-buffer-published marker, not endpoint-consumed or audible position. Do not change scene timing to a guessed hardware clock.
8. P1-P8 remain exact scene paths. P2/P5 share a VR renderer within Demo; two scene consumers do not make its profiles or policy Engine-neutral. P6/P7 remain indexed effects.
9. VOODKA_REFERENCE shares the NASM scene core with production. It is a useful alternate host/render/audio path, but not an independent whole-scene oracle.
10. Preserve deterministic archive/payload identities, positional asset indices, existing CLI behavior, current CTest suite labels, and the distinction between unit, integration, desktop, D3D11, WASAPI, performance, and release evidence.

## Verified starting state

On 2026-11-23, before the first target split, the Release build completed with Visual Studio 2026 and vendored NASM. The full existing CTest matrix reported 116 passed, 1 skipped, and 0 failed across 117 tests (48 unit, 68 integration, 1 unlabelled); the skip was pal.repro because archival OMF inputs are unavailable. The run exercised this host's desktop, D3D11, and WASAPI integrations. This is the pre-migration software baseline, not proof of full eight-scene visual parity, endpoint-audible synchronization, or DOS hardware compatibility.

## Current architecture assessment

### Products, targets, and actual ownership

| Current area | Source-backed responsibility | Assessment |
| --- | --- | --- |
| Recovered source and release evidence | TASM entry and P1-P8, include files, VODKA.TXT/DANE assets, VIRTUAL sources, reference mirror/release, captures. | Canonical provenance/content inputs, outside the native Engine source tree. |
| Root native build | [port/CMakeLists.txt](../port/CMakeLists.txt) configures Windows-only products, C/C++/NASM, optional Python payload generation, shaders, archive generation, VIRTUAL, selftests, probes, and CTest registration. | All target definitions and tests remain registered in one stable configure graph. Named area targets select build closures, and orthogonal `area-validation`/`area-viewers` labels let the supported test profiles select their owning area without hiding tests from All. Payload-consuming areas require Python; Engine, Viewers, and Toolset do not. |
| `voodka_engine_core` | Seven OS-independent NASM audio files: MOD parser/tracker, event/voice/effect state, PCM mixing and ring. | Narrow reusable slice. Its seven objects have zero unresolved external names in the configured COFF report; module semantics remain validated by audio probes. |
| `voodka_engine_win32` | WASAPI audio worker and D3D11 indexed presenter, linked to Engine.Core and Windows libraries. It has a build-time dependency on `voodka_shaders`, generated by the Toolset `d3d11_shader_compile` executable. | Two platform providers are isolated. Both still use legacy include paths; broader host/audio lifecycle ownership waits for C01c/B04b1 and the Engine.Audio contract. The shader edge supplies build artifacts only; no Toolset code is linked into Engine. |
| `voodka_demo_voodka` | 72 objects: the former 49 Demo core objects, eight shared audio orchestration objects, 14 exact EOS/Win32 compatibility adapters from `port/platform`, and the Demo-owned legacy sort-allocation adapter. | Scene and compatibility policy now have an explicit archive owner. The target is intentionally conservative: code under `core/engine` is Demo-owned until the generic API and caller-independent semantics are proven. |
| `voodka_runtime_test_support` | Test-only INTERFACE target linking the Demo archive and Engine.Win32 for legacy cross-subsystem probes. | Not linked by either product. Narrow probes link Engine.Core or Engine.Win32 directly where their actual dependency allows. |
| Production VOODKA | [port/platform/CMakeLists.txt](../port/platform/CMakeLists.txt) links Demo.VOodka, Engine.Win32, and the Engine.Core dependency closure. Its [product root](../port/platform/voodka_product_entry.asm) binds DemoStart32 as a callback; the executable has only that root and the exact renderer stub as direct sources. A configure-time check prohibits C/C++ in the shipped source list. | Exact no-C++ product rule remains. Exact bridge sources now belong to Demo.VOodka; the executable composition remains small. Minimal XZ decoder is a transitive Demo payload dependency. |
| VOODKA_REFERENCE | `app.cpp` is the sole executable source and composition root. The `voodka_demo_reference` static library owns the other 19 C++ host, audio, enhanced-renderer, and scene-policy sources; its private `xmp_static` dependency stays reference-only. The eight shared NASM audio services are compiled once in Demo.VOodka. | Reference policy still shares the Demo scenes and is not an independent whole-scene oracle. The product root composes Demo.Reference, Demo.VOodka, Engine, and Win32 dependencies. |
| VIRTUAL and asset viewer | VIRTUAL links loader_core_objects and consumes WORLD data. The V3D viewer has a separate parser for archive assets, DATAS meshes, and VIRTUAL world objects. | Toolset viewers. Keep the independent parser as a cross-check until format contracts prove safe consolidation. |
| Packers and generated data | vodka_pack, world_pack, sin_tables, table/shader generators, and compress_assets.py are wired from root CMake. | Real Toolset content, but generator dependencies are not isolated from product configuration. |
| Tests and validation | CTest probes are mostly declared in root CMake and live mainly under port/tools/validate; the viewer checks are declared with their viewer targets. | Keep unit/integration and capability/performance labels orthogonal to build-area ownership. Root probes belong to Validation; the world archive golden and two viewer checks belong to Viewers. All continues to include every registered test, including the intentionally unclassified `presentation.layout`. |
| Dependencies | Vendored NASM; libxmp is used by reference audio, while XZ depacker sources feed the minimal production decoder. | Preserve the production/reference dependency distinction. |

### Concrete coupling and architectural defects

1. **The first split is intentionally partial.** Engine.Core and Engine.Win32 own the nine audited provider objects, but Demo.VOodka still combines legacy host/app compatibility with scenes, and product-specific bridges remain direct product sources. Demo's broad include directories still expose EOS, legacy parts, engine, and generated files alongside the scene-specific include folders.
2. **Scene policy has left the shared render headers.** `render_state.h/.inc` contain generic view/frame/material records and the Engine sorter contract. Demo owns pass/depth, P4/P8 mesh, indexed-output metadata, P1-P8 identities, the P2/P5 VR profile, and the P2D worker scratch layout. D03a derives renderer scene tags from the D01 catalog; D03b moved the VR profile; D03c moved pass/depth, mesh, and indexed-compatibility records and lookups; D04a moved the P2 outcode capacity and scratch layout into the Demo contract. Configured CMake ownership shows the VR walker and its profile consumers compile into Demo.VOodka, while profile tables and the enhanced renderer compile into Demo.Reference; Engine provider targets do not consume these Demo records. `RWS_TXTR` remains a generic Engine scratch region; the Demo contract documents and validates its temporary alias with the P2 outcode buffer. D05a moved the exact P4 rasterizer and its C++ model into the P4 scene directory. D05b moved the cohesive reference policy translation units into `demo/voodka/reference/` and the NASM P4/P8 mesh records beside their scenes; the renderer implementation itself remains a Demo.Reference component.
3. **Scene entry files retain historical core paths.** Shared traversal/draw code and immutable world profiles live under `demo/voodka/scenes/shared_vr/`; P2 camera/world tables, camera selection, and water code live under `demo/voodka/scenes/p2/`; P5 world/camera tables, water code, and drop table live under `demo/voodka/scenes/p5/`. The legacy P2/P5 entry files remain under `port/core/parts` and include those Demo-owned sources. The shared 16-bit ripple arithmetic remains Engine-owned because P2, P5, and P7 use it and it has an independent parity check.
4. **Production/reference renderer selection is already compile-time.** Production supplies enhanced_renderer_stub.asm; the reference product supplies enhanced_renderer.cpp. Keep this small static hook pair and make its ABI explicit. Do not replace it with a runtime backend registry.
5. **Target direction is partly explicit and still under audit.** Demo.VOodka imports Engine.Core symbols; exact and reference product roots compose Engine, Demo, and product sources. The Engine.Core COFF group has no unresolved external names; Engine.Win32's internal non-system dependencies resolve to Engine.Core, with no Engine-to-Demo references. Exact EOS/Win32 adapters now live in Demo.VOodka, and reference C++ sources live in `voodka_demo_reference`; neither Demo archive target-links Engine.Platform implementations. The exact host no longer imports DemoStart32: `voodka_product_entry.asm` binds and forwards that callback. C01b gives cross-language service edges stable names; C01c audits declarations and call frames. B04b3 remains the final product graph/source-ownership audit.

The B04b source map follows the configured object graph. The eight `VOODKA_PLATFORM_COMMON_SOURCES` are not an Engine module as a group: `audio_controller.asm` imports app/quit/log services and `audio_lifecycle.asm` consumes `asm_audio_service_storage_init` from Demo.VOodka. They remain Demo-owned until the Engine.Audio contract and a host-neutral lifecycle are extracted under C05/E03. The remaining exact `bridge_*.asm`, `timer.asm`, `win32_platform_abi.asm`, `win32_d3d_dispatch.asm`, and `audio_dispatch.asm` are compatibility adapters and also belong with Demo. The P4 rasterizer is a scene-owned Demo source and now lives under `demo/voodka/scenes/p4/`. In particular, `timer.asm` still calls Demo progress/shutdown hooks and Demo diagnostic timing; its service contract can be Engine-owned, but moving the provider requires those reverse edges to be removed first (E07). The shipped root keeps its native entry and exact renderer stub; `app.cpp` is the reference root because it defines `WinMain`. The separate VIRTUAL viewer is assigned with Toolset sources in B04c rather than making it depend on the reference executable module.
6. **Configure-time target discovery remains global, while build selection and prerequisites are consumer-scoped.** CMake defines named Engine, exact, reference, viewer, Toolset CLI, and validation target groups. `build.ps1 -Area` builds one group with `cmake --build --target`; `All` invokes the unfiltered default build. Area selection does not rewrite `EXCLUDE_FROM_ALL` properties or omit configured targets. Python is optional for configuration and required by `build.ps1` only for areas whose product closure embeds the compressed runtime payload. Payload, archive, sine-table, and shader/world-generation targets are reached through their consumers. CTest keeps all registrations available while ownership labels scope the Validation and Viewers test profiles.
7. **Generated outputs and their inputs are isolated and explicit.** `vodka.dat` and `world` are generated under `${CMAKE_BINARY_DIR}/data`, sine tables under `${CMAKE_BINARY_DIR}/generated`, and shaders in that same binary-tree generated area. Runtime and tool executables are emitted under `${CMAKE_BINARY_DIR}/bin/$<CONFIG>`, and required archives are staged beside each consumer. The archive commands resolve each manifest entry into an explicit file dependency and track the manifest as a configure dependency, so listed asset edits rebuild only the affected archive while unrelated files do not.
8. **Checkout-root access is scoped to consumers.** `VOODKA_REPO_ROOT` is no longer a global definition: it is private to the reference product, VIRTUAL, asset viewer, and validation probes that read checkout data. The exact product and Engine have no checkout-root definition or Toolset include path.
9. **Asset identity is positional and locked to the shipped archive.** The original VODKA.TXT remains the only editable ordering. A Toolset CMake generator creates the Demo NASM ID include from those rows, derives stable names from filenames, and checks the normalized manifest identity before any pack command can run. Duplicate paths, missing files, symbol collisions, count changes, and reordered or respelled rows fail configure. Demo lookups use those generated IDs; the Toolset asset report resolves the names back to canonical positions. `vodka.golden_hash` independently protects the release archive bytes.
10. **Audio position is ambiguous.** Scene-facing ModPos is not an endpoint-audible timestamp. Preserve observed render-buffer-published behavior and report endpoint-consumed measurements separately.
11. **Platform abstraction could be overbuilt.** Only Win32 x64 exists. Define the smallest service contracts needed to isolate ownership and tests; do not add speculative backends or plugin machinery.
12. **Validation has different evidence strength.** CTest labels, renderer_contract_baseline.integrity, audio live tests, archive goldens, verify_production.ps1, package smoke, and supported-desktop full playback prove different properties. Preserve those distinctions.
13. **The C-compatible service contract is in place; memory capacity had remained implicit.** C01 added the shared C declarations/layouts and moved cross-language service edges to stable names. C02 now makes active arena capacity queryable instead of repeating a host-side 64 MiB literal. EOS-relative offsets and fixed overlay meanings remain compatibility behavior rather than part of the generic base/size ownership API.
14. **The object loader is an adapter, not a bounded format reader.** `vk_load_object(base, fileOff, textureSel)` receives no source length or destination capacity, trusts header counts while deriving file and bump-buffer offsets, registers through global `lo_objects`/`lo_number`/`lo_bump`, scales archived vertices in place, and calls the Demo geometry kernel for PHONG normals. `loader.crosscheck` and `v3d.crosscheck` cover valid inputs only; there is no malformed/truncated object fixture. Do not move this routine wholesale into Engine.Assets.
15. **Asset containers have different owners and semantics.** `vodka.dat` is the 76-row positional Demo archive described by VODKA.TXT; VPK1 is the fixed two-entry executable payload wrapper; `objects/world` is a separate WORLD.PAS archive used only by VIRTUAL. Treating them as one generic container API would hide incompatible layouts and introduce unused abstraction. The VIRTUAL reader also trusts its file count/offset table before calling the object loader.
16. **Demo scene metadata had been duplicated across C++ and NASM.** D01 places Demo part IDs, names, selector tokens, entry symbols, start/end ModPos, and progress cues in `port/demo/voodka/timeline/scene_catalog.def`. The application, seek, boot, progress, and renderer-tag definitions now derive from those rows; Engine does not include the Demo catalog. D01 also closes the exact progress table's missing P4 main cue and adds the source-confirmed 0x1200 P4 outro cue; exact and reference probes compare every cue. Archive indices remain owned by the canonical VODKA.TXT work in D07.
17. **The original D08 boundary combined several cross-language migrations.** `demo/voodka/compatibility/eos.inc` defines EOS service IDs/macros and `eos_dispatch.asm` translates register calls to provider functions. `arena_contract.asm` owns the single production `Code32_addr` definition, while `demo_memory_contract.h` and its NASM `.inc` partner own the fixed backbuffer/framebuffer offsets. `platform_abi.h`, `arena.cpp`, `bridge.cpp`, and `bridge_services.asm` no longer maintain independent overlay values; `d3d11_present.cpp` still resolves its borrowed frame from the arena at the Demo offset until D08b2. `voodka_abi.h` mixes generic arena/timer/indexed-present APIs with offset, selector, timing, palette, and audio compatibility services. D08a moves service dispatch and its sole non-scene EOS consumer; D08b1 establishes the Demo memory/surface contract; D08b2 passes the borrowed surface to reference presentation; D08b3 makes arena reservation a composition-root input; D08c moves the remaining public compatibility declarations/providers. D08b2 and D08b3 can proceed independently after D08b1 because they touch separate presentation and startup seams. Each slice preserves the existing symbol/register/present order until its own boundary is verified. D08a moves only `core/engine/engine.asm::prep_sort` allocation/setup to Demo compatibility while leaving radix-sort state and algorithm in the current Demo-owned engine assembly, preserving the `prep_sort` symbol and caller ABI. The shared bucket geometry lives in an Engine-owned include.

### Lifecycle ownership and failure evidence (C07)

The shipped product and reference product have separate composition roots. Preserve their logical service order while retaining independent providers as parity evidence.

| Lifecycle path | Current order and behavior |
| --- | --- |
| Exact shipped product | `WinMain` enters `asm_voodka_winmain`, which resolves CLI configuration and music, creates the window, and records the successful HWND/HINSTANCE with the shutdown coordinator. `asm_voodka_initialize_subsystems` then starts progress and the input watchdog; initializes the platform service (64 MiB arena plus VODKA archive and module decode); checks quit; initializes timer, timeline and recording; initializes the selected audio backend; checks quit; selects and initializes the presenter at the client size; initializes diagnostics; checks quit; and starts optional lifecycle automation. The host applies the entry seek, queries arena base/size, calls the supplied Demo callback, then runs common shutdown and returns the callback status. |
| Reference product | `app.cpp` owns `WinMain`, class/window setup and the C++ host sequence. It initializes progress/input, arena and content, timer, optional requested timeline replay, timeline/recording and reference-only profiling, selected audio, presenter, diagnostics, and optional automation; it applies entry seek and calls either the Demo callback or a reference self-test mode. It then uses the C++ `shutdownAll` path. A requested timeline replay failure is fatal before Demo entry. |
| Quit during startup or playback | ESC is observed by the input watchdog and requests quit/posts close; WM_CLOSE requests quit and destroys the window; WM_DESTROY also requests quit and posts WM_QUIT. The main-thread input/pacing/presentation checkpoints observe the request. Startup has explicit checks after platform, audio and diagnostics initialization. During Demo execution, frame-safe wait/present paths own the transition to shutdown. Worker and WndProc callbacks request or report state; they do not tear down Demo resources concurrently. |
| Normal completion vs. early quit | A normal Demo return preserves its integer result, performs teardown and returns through the host. Early quit performs the same teardown, then calls `ExitProcess(0)` because the exact Demo assembly frames have no unwind metadata and cannot safely return through them. The exact coordinator has a one-shot guard; the reference host has its own one-shot guard. |

Current resource owners and failure paths are:

| Resource | Current owner and partial-failure behavior | Target owner and migration constraint |
| --- | --- | --- |
| Window class and HWND | The exact window bootstrap registers/creates and unregisters the class if creation fails; only a successful HWND/HINSTANCE is transferred to the shutdown coordinator. The reference C++ root performs its own class/window setup and records the handles. | Engine.Platform.Win32 owns creation/destruction; the product root owns only ordering and the handle needed to invoke that owner. Preserve window geometry, focus, close messages, and exact/reference behavior. |
| Input and lifecycle automation | `win32_input.asm` and `win32_lifecycle.asm` own stop events and worker handles. Thread-creation failure closes an already-created event; shutdown signals, joins, closes and clears each worker. Automation only posts pause/close messages. | Engine.Platform.Win32 owns these OS workers. Stop automation and input before audio and window destruction; callbacks may request cancellation but never perform global teardown. |
| Arena, VPK1 and XZ | `win32_arena.asm` currently reserves the arena, allocates/decodes `vodka.dat`, and decodes `amnezja2.mod` into persistent module storage. A decode failure releases the arena and clears its published state; the outer host then runs common shutdown. `xz_decode.c` has a serialized process-global 128 KiB workspace and no separate handle lifetime. | Split Engine.Memory allocation from Engine.Assets decoding and Demo.Content VPK1 ID/routing. Do not move the combined provider as one Engine service or expose archive IDs to Engine. Preserve the one-copy arena placement and the decoded module lifetime. |
| Audio runtime and WASAPI/COM | The dedicated assembly audio path in `audio_lifecycle.asm` owns runtime/ring state and calls shutdown on worker-start failure. `audio_workers.asm` starts the producer, waits for the 8,192-frame prebuffer (up to five seconds), then starts the consumer; shutdown stops/joins the WASAPI consumer before the producer and closes the ring. The WASAPI worker initializes its own COM apartment and owns/releases its COM interfaces and callback event before its thread exits. The current `audio_thread_probe.asm` source still mixes production worker code with validation entrypoints/reports. The reference libxmp path is a separate C++ implementation. | Engine.Audio owns the VOODKA tracker, transport, ring and worker coordination; Engine.Platform.Win32 owns WASAPI/COM providers; Demo.Reference retains libxmp. E03b must split Toolset probes before E03c moves lifecycle. Keep consumer-before-producer teardown and do not imply runtime device-loss recovery until implemented and qualified. |
| D3D11 presentation | Exact `asm_present_init` releases partially created COM objects on its failure label; `asm_present_shutdown` releases the completed set. The C++ reference presenter calls its own cleanup on partial initialization failures and retains an independent implementation. | Engine.Platform.Win32 owns native COM resources; Engine.Render owns the versioned indexed-frame contract. Keep exact/reference resource sets independent until E04 parity gates pass. Startup cleanup must tolerate the outer coordinator calling shutdown after provider-local rollback. |
| Recording, timeline, diagnostics and logs | Their providers own file handles and close them through shutdown adapters. Exact progress/timer/timeline/recording/diagnostic init adapters are `void` or best-effort; reference timeline replay is the explicit status-bearing exception when requested. Logging is kept alive until all resource shutdown and flush completes. | Keep Demo policy/configuration in Demo and file/OS ownership in the responsible service. When extracting, make required vs. best-effort initialization explicit without silently changing current failure behavior. |

The focused Release lifecycle selection passed 15/15 on 2026-11-23: `win32.app_startup`, `win32.app_host`, `win32.arena_service`, `win32.d3d_dispatch`, `d3d11.asm_present_probe`, `audio.lifecycle`, `audio.workers`, `audio.thread_asm_probe`, `audio.live_wasapi_probe`, `audio.live_wasapi_control`, `audio.live_wasapi_seek`, `audio.assembly_demo_close`, `win32.production_entry`, `audio.assembly_audio_fail_device`, and `audio.reference_demo_close`. These tests verify selected startup/rollback, worker, live-device, and close paths; they are not process-wide leak detection and do not inject every D3D resource-creation failure or runtime device removal. No stronger lifecycle claim is made.

### Verified product call boundaries

The [configured COFF symbol report](ENGINE_DEMO_TOOLSET_SYMBOL_BOUNDARIES.md) lists each unresolved external matched to provider and consumer objects separately for the exact and reference product closures. Its current post-C03 snapshot records 184 product-specific cross-group symbol references: 77 in the exact closure and 107 in the reference closure. These are symbol names, not call-site counts; repeated use is grouped by object. Providers in the other product are alternative implementations, never a link dependency. B04b3 audited the target/source graph against the earlier object-level evidence; the refreshed report retains that separation.

| Boundary | Verified consumer and provider | ABI/source evidence and migration implication |
| --- | --- | --- |
| Demo entry | Exact `platform/voodka_product_entry.asm` binds `DemoStart32`; `win32_app_host.asm` forwards the callback to `win32_app_modes.asm`, which calls it indirectly. Reference `app.cpp` binds the same `VoodkaDemoEntryFn` type and remains the reference composition root. | The declaration and NASM entry specify Microsoft x64 ABI: arena base in RCX, 64-bit size in RDX, integer status in EAX. The exact host has no DemoStart32 import. Scene implementation and exact compatibility services are in `voodka_demo_voodka`; reference C++ host/services are in `voodka_demo_reference`. The reference entry source intentionally stays at its product root. |
| Engine arena base/capacity contract | Exact `bridge_services.asm` forwards `vk_arena_get` and `vk_arena_size` to `win32_arena.asm`; the reference `bridge.cpp` forwards them to its C++ provider. | `vk_arena_get` returns a borrowed base and `vk_arena_size` returns 64 MiB while active, zero outside the arena lifetime. Both exact and reference hosts pass the provider's queried base and size to the Demo callback. `VOODKA_ARENA_SIZE_BYTES` is checked against the exact provider by `win32.arena_service`. The contract is established, while the current concrete providers remain in Demo-owned targets until E01 moves the implementation into Engine.Memory. Legacy offset allocation and overlay semantics remain Demo compatibility. |
| EOS and scene services | `boot.asm`, `demo/voodka/compatibility/eos_dispatch.asm`, the compatibility `prep_sort` adapter, and P1-P8 import `vk_*` services supplied by exact bridge NASM objects or `bridge.cpp` in the reference product. | `demo/voodka/compatibility/eos.inc`, `platform_abi.h`, and bridge sources define the service IDs, widths, register arguments, arena-offset rules, and timing semantics. Preserve the compatibility adapter while separating Demo calls from Engine implementations. |
| Host lifecycle services | `win32_app_startup.asm`, `win32_app_modes.asm`, and shutdown/window objects import `vk_app_*` and related symbols. | Exact providers are assembly bridge objects; reference providers are C++ bridge code. Each object/symbol pair and ABI class is in the generated report. Startup order and failure ownership are documented in the source; the shared host API must not expose scene policy. |
| Audio/input/timing service calls | `audio_controller.asm`, `timer.asm`, and the platform bridges now import/export fixed C names declared in `voodka_abi.h`; exact-only shims use explicit `_impl` names while the reference product retains its C++ owners. | Microsoft x64 remains the call ABI. C01b1/C01b2 removed compiler-mangled cross-language service names; C01b3 reconciles product closures and C01c adds declaration and call-frame audits. |

### C/ASM boundary contract (C01c)

The canonical declarations are grouped by responsibility rather than copied into assembly or tool headers:

| Boundary | Declaration and implementation owner | Arguments, errors, and lifetime |
|---|---|---|
| Host, app lifecycle, input, progress, logging, timeline, and exact-only platform shims | [`voodka_abi.h`](../port/core/inc/voodka_abi.h); `port/core/eos_replace/*.asm` and `port/platform/bridge_*.asm` adapt the original service calls to the Windows or reference C++ owner. `_impl` names are exact-product shims. | Use the declared C prototype and its return type; there is no shared “nonzero means success” rule. `void` adapters do not transfer ownership. String, window, and output pointers are borrowed for the call unless the declaration’s owning API stores them; the owning service controls storage and shutdown. |
| Engine render records, world loader, and exact raster fallback | [`render_state.h`](../port/core/engine/render_state.h) defines shared layouts and declares `vk_load_object`; [`enhanced_renderer.h`](../port/platform/enhanced_renderer.h) declares renderer entry points and `vk_tm_face`. | Arguments use declaration order. `vk_load_object(base, file_offset, selector)` borrows the base pointer, interprets the offset relative to that base, and stores parsed data in the engine loader’s owned tables. `vk_tm_face(worker, triangle, material)` is a synchronous exact-raster call; its pointers are borrowed through the call and it returns no status. |
| Demo P2/P5 world-walk profile | [`demo_render_contract.h`](../port/demo/voodka/render/demo_render_contract.h) and `demo_render_contract.inc` define the 80-byte profile and NASM offsets; [`world_profile.asm`](../port/demo/voodka/scenes/shared_vr/world_profile.asm) owns immutable P2/P5 descriptors alongside the shared walker and draw adapter. | Profile layouts, sort direction, slot capacity, and walker declarations belong to Demo. The profile borrows Engine-owned frame and worker contexts for the call; P2/P5 profile instances are immutable. The legacy ten-argument entry remains available for compatibility. |
| Embedded VPK1 asset decode | [`xz_decoder_runtime.h`](../port/core/eos_replace/xz_decoder_runtime.h), implemented by `xz_decode.c` and called from `win32_arena.asm`. | `asset_id`, payload pointer/size, output pointer/size are passed in that order. Return `1` means the bounded entry decoded to the requested size; `0` is failure and the caller must discard the output. Arena startup owns the payload and destination storage and unwinds initialization on failure. |
| Enhanced renderer frame submission | [`enhanced_renderer.h`](../port/platform/enhanced_renderer.h), with shared frame/worker layouts from `render_state.h`. | Begin/configure functions return their declared status; submit/end functions are `void`. Scene pointers are borrowed and must remain valid through `vk_enhanced_end_frame`; ownership of renderer buffers and worker state stays with the renderer. Exact rendering remains the fallback when enhanced submission is unavailable. |
| Arena capacity and legacy allocator | [`voodka_abi.h`](../port/core/inc/voodka_abi.h) declares `vk_arena_get`, `vk_arena_size`, and the compatibility allocator; the fixed size is also named in `voodka_abi.inc`. The exact provider is `win32_arena.asm`; the reference provider is `arena.cpp`. | Base and size are valid only after successful platform initialization and before shutdown. Capacity is 64 MiB while active, otherwise size is zero. Existing offset allocations remain 16-byte aligned and zeroed; `free` is a no-op. Initialization failure rolls back and prevents Demo entry. Allocator exhaustion retains the existing fatal termination path because legacy EOS callers do not handle a recoverable allocation error. The VGA overlay offsets are Demo compatibility values, not Engine memory policy. |

All C/ASM edges follow the Microsoft x64 contract captured in [`win64_abi.inc`](../port/core/inc/win64_abi.inc): integer/pointer arguments 1–4 use `RCX`, `RDX`, `R8`, `R9`; integer/pointer results use `RAX`; the caller reserves 32 bytes of shadow space and has `RSP % 16 == 0` at each `call`. A fifth argument is at caller `[rsp+0x20]` and callee `[rsp+0x28]`. Callees preserve `RBX`, `RBP`, `RSI`, `RDI`, `R12`–`R15`, and any used `XMM6`–`XMM15`; volatile registers are not live across a boundary unless saved. Tail jumps preserve the incoming return slot and are used only for ABI-compatible forwarding. The platform, EOS adapter, audio, renderer, and scene call frames were reviewed at their import sites; existing focused probes exercise representative startup, service, shutdown, timing/audio, D3D, and render boundaries.

[`check_asm_abi.py`](../port/tools/validate/check_asm_abi.py) now runs as the `abi.asm_symbols` CTest. It scans `.asm`, `.inc`, and generated NASM templates under core, platform, and validation sources; rejects decorated NASM imports/exports; and requires each imported `vk_*`/`voodka_*` edge that crosses into C/C++ to have a C-linkage declaration in a project header. Assembly-only edges are those with an assembly provider and no production C/C++ use. The current source audit reports 191 distinct prefixed imports: 81 assembly-only and 110 C/C++ boundaries, with zero decorated declarations and zero undeclared cross-language imports. The checker audits declarations and name hygiene; Release product links plus `verify_production.ps1 -SkipHardwareRuns` remain the authority for provider uniqueness and executable closure.
| Enhanced renderer hook | P1-P8 and P2/P5 drawing objects import `vk_enhanced_*`; exact links `enhanced_renderer_stub.asm`, reference links `enhanced_renderer.cpp`. | This is a compile-time product selection. Keep the hook ABI fixed-width and versioned; the exact closure must retain only the stub, and reference profile policy remains outside Engine. |
| Embedded decoder | `win32_arena.asm` imports `voodka_decode_embedded_asset` from the minimal XZ decoder archive. | This is the sole C source in production and remains a freestanding C ABI exception. Preserve its no-CRT closure and payload identities. |

The shared renderer ABI check compares C++ `sizeof`/`offsetof` assertions against Toolset's `render_contract_abi.asm` values using `render_contract_layout_selftest.cpp`. It covers Engine-owned frame/material/effect/triangle/worker records, generic versioned sidecars, and Demo scene IDs, the P2/P5 VR profile, pass/depth plans, P4/P8 mesh plans, and indexed-effect profiles. Generic layouts remain in Engine `render_state.h/.inc`; scene IDs and policies live in Demo `demo_scene_ids.h/.inc` and `demo_render_contract.h/.inc`. Extend this manifest before removing any other assembly-consumed definition; do not replace it with a generated schema. Two separate records cross current call boundaries: `AppStartupConfig` passes from `app.cpp` to `asm_voodka_initialize_subsystems`, while `ProcessorekNevosolekDrawArgs` passes from P4 assembly to the exact rasterizer or reference C++ oracle. Their offsets are currently maintained separately in C++ and NASM.

The complete object/symbol evidence is generated by [export_symbol_boundaries.py](../port/tools/validate/export_symbol_boundaries.py). It classifies symbol encoding, records all providers/consumers in each current product closure, and explicitly does not infer semantic ownership or a typed prototype from a decorated name.

### Reusable candidates and explicit non-candidates

| Component | Target owner | Reuse decision |
| --- | --- | --- |
| Bounded arena allocator, byte spans, archive access, V3D/V3M loader, math primitives | Engine, after callers/contracts are verified | Extract only scene-independent behavior. Keep offset encoding, overlays, asset IDs, and lifetime policy in Demo compatibility/content. |
| Exact MOD tracker, mixer, PCM ring and published snapshot | Engine.Audio | Reuse the implementation first. Preserve tracker quirks, row/tick mapping, pause/seek, and published-marker semantics. libxmp remains reference-only. |
| QPC/frame pacing and Win32 host/input/lifecycle | Engine.Platform.Win32 | Expose a narrow interface; preserve wait_vbl delta behavior and startup/rollback/shutdown order. Win32 is the only implemented backend. |
| Indexed surface, palette, present and D3D11 upload/scale | Engine.Render / Engine.Platform.Win32 | Preserve exact surface/palette math and explicit presentation. Toolset owns recording conversion and image analysis. |
| Generic geometry/math routines | Engine.Core only after audit | Existing names such as engine.asm, p2loop, p2draw, or scanline_setup are not proof. Establish semantics and independent parity before moving each routine. |
| P2/P5 world loop, profiles, camera paths, water/palette policy | Demo.SharedVR and Demo scene data | Shared by P2/P5 but remains Demo-owned. Extract a generic subset only after profiles no longer encode P2/P5 decisions. |
| P4 rasterizer, P1/P3/P8 scene plans, P6/P7 effects | Demo scene/compatibility modules | Preserve separate algorithms and exact output; do not unify by source similarity. |
| C++ enhanced renderer, scene profile tables, libxmp host path | Demo.Reference | Keep outside production closure. It may call Engine contracts and shared Demo scenes. |
| vodka_pack, world_pack, compression, shader/table generators, converters, viewers, probes | Toolset | Deterministic CLI/build inputs. Runtime targets consume outputs and never link tool implementations. |
| C++ V3D parser and parity/reference models | Toolset viewer/validation | Keep independent parsers where they act as oracles until validated otherwise. |

## Target architecture

### Dependency and composition rules

- **Engine.Contracts** defines stable service and cross-language data contracts only. No P1-P8 IDs, scene thresholds, asset names, Demo profile tables, or Win32 handles in generic layouts.
- **Engine.Core** is OS-free and Demo-free. It contains bounded generic memory/asset/audio/render/math code that passes ownership review. Fixed-width POD/C ABI applies only where NASM/C/C++ cross a boundary; internal C++ can use normal C++ types.
- **Engine.Platform.Win32** implements current Windows x64 host, timing, input, lifecycle, WASAPI and D3D11. It does not import Demo symbols.
- **Demo.VOodka** owns scene entry/dispatch, timeline policy, exact compatibility facades, content, shared P2/P5 code and per-scene profiles. It calls Engine services and contains no raw OS/COM calls.
- **Demo.Reference** owns enhanced profiles/render policy and libxmp C++ audio. It is separately composed and not an exact-equivalent Engine backend.
- **Toolset** has no runtime dependency from Engine or Demo. A product may depend on a Toolset executable to produce an artifact; this is build-time generation, not runtime linking. Keep packers distinct from runtime readers.
- **VOODKA and VOODKA_REFERENCE are composition roots.** Each supplies a Demo entry callback to Engine host startup and links explicit Engine, Demo, and product sources. Engine calls the callback contract, never a Demo symbol. This one seam removes the host/application cycle without dynamic plugins.
- **No module depends on a consumer.** If a split reveals a cycle, move composition to the product root or keep that source group together until its contract is separated. Do not duplicate providers to disguise a cycle.

### Build target map

Create these logical CMake targets first; current file paths may remain.

| Target | Contains | Depends on |
| --- | --- | --- |
| voodka_engine_contracts | Stable service headers and genuinely shared ABI layouts. | None. |
| voodka_engine_core | OS-free reusable sources: audited math, asset reader, generic memory/audio/render primitives. | voodka_engine_contracts. |
| voodka_engine_win32 | Win32 host, timing/input/lifecycle, WASAPI, D3D11 implementations and assembly bridges. | voodka_engine_core and Windows SDK/system libraries; the Toolset shader generator produces required `.cso` build inputs. |
| voodka_demo_voodka | P1-P8, Demo.SharedVR, scene catalog/timeline, EOS compatibility, scene data/profiles and exact adapters. | Engine contracts/core; calls only declared Engine services at final composition. |
| voodka_demo_reference | Reference C++ host services, audio path, enhanced renderer/policy, and libxmp adapter. | Shared ABI headers and private `xmp_static`; unresolved Engine/Demo service references are resolved by the `VOODKA_REFERENCE` composition root. |
| voodka_xz_decoder | Existing minimal freestanding decoder required by embedded exact payload. | Vendored XZ depacker source; no CRT. |
| vodka_pack, world_pack, sin_tables, tabl2nasm, frames2img, d3d11_shader_compile, other tool executables | Individual Toolset programs with only needed dependencies. | Their sources and declared libraries. |
| VOODKA | Exact product composition and entry callback. | Engine Win32/core, Demo VOODKA, decoder, required payload/shaders, Win32 libraries. |
| VOODKA_REFERENCE | Reference composition. | Engine Win32/core, Demo VOODKA, Demo Reference, libxmp and Win32 libraries. |
| VIRTUAL and asset_viewer | Toolset viewers. | Engine loader or documented standalone parser, viewer code, declared data. |

Use STATIC targets when module dependencies are expressed through acyclic contracts. Demo may retain unresolved Engine service references inside its archive; the product root links Demo and Engine.Platform implementations together. Demo must not target-link the Engine.Platform implementation. Use OBJECT targets only for source groups that cannot be archived for a demonstrated toolchain/link reason, not to conceal implementation dependencies. Do not ship DLLs or runtime loading. Acceptance requires an acyclic target/link graph.

### Proposed directory structure

This is the eventual layout. Early targets can point at current paths.

~~~text
port/
  CMakeLists.txt
  engine/
    contracts/                 # service APIs and true shared ABI layouts
    core/
      assets/                  # bounded providers and reusable readers
      audio/                   # exact tracker, PCM transport and snapshot
      memory/                  # generic allocation primitives
      render/                  # generic surface and proven kernels
      timing/                  # clock contract and OS-free timing state
      math/                    # proven scene-neutral routines
    platform/
      win32/
        host/                  # process/window/input/lifecycle
        audio/                 # WASAPI worker/device ownership
        render/                # D3D11 presentation
        timing/                # QPC/frame pacing
        memory/                # Windows arena reservation
  demo/
    voodka/
      app/                     # product options and composition callback
      timeline/                # scene boundaries, progress, effect cues
      compatibility/           # EOS map, legacy offsets/overlays, exact adapters
      scenes/
        shared_vr/             # P2/P5 loop and shared scene algorithms
        p1/ ... p8/            # scene code and data
      content/                 # generated IDs and scene-owned profiles
    reference/
      render/                  # enhanced policy and Demo profiles
      audio/                   # libxmp/reference-only path
  toolset/
    packaging/                 # archive/payload/world generation
    converters/                # tables, palettes, frames
    viewers/                   # V3D and VIRTUAL viewers
    diagnostics/               # inspection and probes
    validation/                # current test harnesses
    benchmarks/
    scripts/                   # verification and release packaging

demoscene-absence-voodka-master/  # canonical TASM source and asset manifests
reference/source/                 # protected source mirror
reference/release/                # protected shipped release
reference/captures/               # baseline/output evidence
modules/                          # vendored NASM and libxmp inputs
docs/                             # design, formats, build, evidence
~~~

Do not create Engine/Demo/Toolset copies of the recovered TASM tree. Do not move a source until its target owner is unambiguous. Current port/core/engine is split by behavior: proven generic code can move to Engine; P2/P5 VR code and scene profiles move to Demo.

### Module responsibilities and interfaces

| Module | Owns and exposes | Explicit exclusion |
| --- | --- | --- |
| Engine.Contracts | Fixed-width service/API definitions; shared structs only for actual language boundaries; version/size checks. | Scene IDs, Demo profiles, asset naming, OS handles in generic ABI. |
| Engine.Memory | Arena implementation, bounds, alignment, lifetime diagnostics; base/size at product boundary. | DOS-relative dword interpretation and fixed-overlay meanings. |
| Engine.Assets | Borrowed bounded byte spans; non-mutating V3D/V3M format views; the bounded XZ byte decoder. | File/path lookup, VODKA/VPK1/WORLD container policy, asset names/indices, P2/P5 scene selection, and runtime-object allocation. |
| Engine.Audio | Exact tracker/mixer, module state, PCM ring, pause/seek, precisely defined snapshot. | Scene thresholds and a claim that published ModPos is audible. |
| Engine.Timing | Clock/frame-pacing contract, measured delta and frame count. | Scene selection and ModPos-to-scene conversion. |
| Engine.Render | Indexed frame/palette views, present/readback contract and validated generic kernels. | Per-scene raster decisions and enhanced Demo profiles. |
| Engine.Platform.Win32 | Owner of HWND/message pump, input, QPC, WASAPI/COM/thread, D3D11/COM and OS allocations. | Demo state, manifest rules, hidden cross-module cleanup. |
| Product composition root | Static startup order, required-stage gating, one-shot common rollback/shutdown, Engine service binding and one fixed C ABI Demo-entry callback. | Resource internals, scene transitions or a generic lifecycle framework. |
| Demo.VOodka.App/Timeline | Options, scene table, progress labels, ModPos boundaries, seek/entry behavior, effect cues. | Timer/audio-device implementation. |
| Demo.VOodka.Compatibility | EOS IDs/mapping, current call semantics, 32-bit arena offsets, fixed overlays and exact adapters. | Generic allocator/device implementation. |
| Demo.VOodka.Scenes | P1-P8 state/data, P2/P5 shared VR, P4 rasterizer, palettes, camera paths, scene policy. | Raw Win32 APIs or shared worker ownership. |
| Demo.VOodka.Content | Named IDs generated from canonical manifest, checked numeric map, bounded `vodka.dat` entry resolution, embedded VPK1 IDs, and scene data. | Competing editable manifest, archive writer, or Engine asset-format policy. |
| Demo.Reference | C++ enhanced policies/profiles, libxmp path and reference wiring. | Production exact behavior/dependencies. |
| Toolset | Generators, viewers, probes, converters, release utilities and evidence. | Runtime callbacks, public product-private globals, canonical source mutation. |

Keep interfaces deliberately few:

1. **Application-entry callback:** fixed C ABI receives host arena base/size and returns current status. Engine receives callback from final product; Demo exports entry. This is the only lifecycle seam needed to remove the Engine-to-Demo link.
2. **Service bridge:** retain NASM-callable service symbols during migration. Define arguments, units, ownership, error behavior, stack alignment and registers. Replace global coupling service-by-service only when callers can be migrated and measured.
3. **Frame/present view:** `VoodkaRenderTargetViewV1` plus `VoodkaRenderPaletteViewV1` carry versioned dimensions, stride, formats, lengths and borrowed pixel/palette spans. `voodka_engine_present_indexed_v1` validates and synchronously consumes those views; Demo retains frame numbering, recording and readback order. Exact compatibility preserves 320x200, palette, overlays, scaling and explicit present points.
4. **Timing service:** expose host monotonic microseconds, absolute emulated-frame count, and the blocking frame-wait provider with explicit units. Keep the legacy `wait_vbl` delta conversion and its EOS call point in Demo compatibility. Timing has no scene IDs or ModPos thresholds.
5. **Audio snapshot:** transport state, order/row encoding, PCM/tick/frame marker and publication rule. Scene-facing value remains render-buffer-published; endpoint diagnostics are separate. Audio position and elapsed time are not host-clock fields and are sampled independently.
6. **Memory view:** arena owner, size, allocation lifetime and bounds; Demo compatibility translates current 32-bit offsets and fixed overlay offsets without changing them.
7. **Asset view:** a borrowed `(const byte*, uint64 byte_count)` pair whose source outlives the parse and whose range is never retained. Engine format readers return a status and metadata plus borrowed subspans; they do not open files or choose names. V3D views validate the 36-byte header, type, positive counts, overflow-safe vertex/face/UV extents, and every face index; type 1 requires its UV span. V3M views are headerless and require explicit expected topology from the caller. Parsing does not mutate vertices, allocate render objects, assign selectors, or compute Demo normals. A versioned record is introduced only if the actual C/ASM boundary requires one, and its layout is checked with the shared ABI suite.
8. **Renderer hook ABI:** small fixed compile-time seam with exact stub/reference implementation selected by product. No runtime registry or per-scene virtual interface.
9. **Lifecycle/error contract:** the product root owns service order and one-shot teardown; each provider owns partial-init rollback and its handles/state. Callback threads request cancellation/status only; the main root performs teardown. Preserve current shutdown order and exact early-exit behavior until focused parity tests justify a change. See the C07 contract below.

Only layouts crossing assembly/C/C++ belong in the authoritative shared ABI. Keep test report layouts and internal C++ profiles private. Do not invent code generation for every header/include pair; add offset/size checks for actual shared structures.

### Indexed frame and presentation contract

The current production seam is `voodka_engine_present_indexed_v1(target,
palette)`, declared in `port/core/inc/voodka_abi.h`. Its records use the existing
`VoodkaRenderTargetViewV1` and `VoodkaRenderPaletteViewV1` definitions in
`render_state.h` / `render_state.inc`; the ABI manifest checks their offsets and
the shared DAC palette constants. The call is synchronous: the caller retains
the records and referenced bytes until it returns. It carries no scene ID,
timeline decision, VBL, ModPos, or frame number.

| Field | V1 production requirement |
| --- | --- |
| Target | 320x200 `INDEX8`; `row_stride_bytes >= width`; `byte_length >= (height - 1) * row_stride_bytes + width`; zero flags/reserved. The D3D11 texture is 320x200 and the uploader copies 320 active bytes from each source row, honoring source stride and D3D row pitch. |
| Palette | 256 entries, interleaved RGB, 768 bytes minimum, `DAC_RGB6`; each channel is 0..63; zero flags/reserved. `content_identity == 0` means the consumer must not cache by identity. |
| Demo compatibility | `vk_renderer_present_frame_impl` resolves the fixed 0x20000 framebuffer overlay to a process pointer and fills the view. The 0x10000 backbuffer, 0x20000 framebuffer, 64,000-byte extent and arena-relative offsets remain Demo compatibility details; Engine receives no arena offset. |
| Color and scale | Palette upload uses rounded `(v * 255 + 31) / 63`; indexed lookup is point sampled. The presenter clears black and centers the largest integer-scaled 320x200 rectangle, preserving the established fullscreen bars. |
| Error and lifetime | Null, wrong-size/version/format, undersized, unsupported-flag, or non-six-bit views return nonzero before presentation; mapped palette resources are unmapped on invalid channel data. The view bytes are not retained after return. |

The Demo owns sequencing. In the shipped path it records the source frame,
palette and VPMD `(VBL, ModPos)` before calling Engine; Engine uploads index
pixels, uploads the palette, clears and draws; Demo captures optional GPU/source
diagnostics; then it requests `Present(0)`. The host QPC paces the independent
70 Hz frame counter; the Demo `wait_vbl` adapter returns its per-call tick
delta. The D3D11 assembly device, resources, uploads, draw, readback,
Present and COM release implementation is in `Engine.Platform.Win32`. The
reference product also has a C++ D3D11 comparison path in
`Demo.Reference`; it remains an independent oracle until E04 consolidates the
presenter implementation. The reference assembly-presenter selector already
uses the same V1 Engine call.

Validation covers descriptor layout, invalid-view rejection, padded source
stride, GPU readback at 640x400 and 1920x1080, black bars and point-sampled
palette output. `win32.d3d_dispatch` checks byte-identical recorded frame and
palette data plus VPMD ordering; `render.assembly_p4_fullframe` pairs the exact
production capture with the independent reference replay at common VBL/ModPos
checkpoints. `render.assembly_p4_scene` remains an intermittent no-record
window-shutdown gate, matching the pre-existing D3D shutdown limitation noted
in the A03 baseline; its failures do not replace the recorded parity gate.

### Timing and audio publication contract

The public seam deliberately consists of separate scalar services rather than
an aggregate clock snapshot. These values have different owners and sampling
points, and combining them would imply they describe one instant when they do
not.

| Service/value | Owner and units | Contract |
| --- | --- | --- |
| `vk_timer_get_qpc_us()` | Host timer; monotonic microseconds since timer initialization. | Used for elapsed host timing, timeline records, and audio scheduling. It does not select scenes. |
| `vk_timer_get_frame_counter()` | Host timer; absolute completed 70 Hz emulated retrace ticks. | Advances at completed pacing boundaries; it is the VPMD frame domain. |
| `vk_timer_wait_vbl()` | Host pacing provider; no return value. | Blocks through the current pause/input policy until a pacing boundary; advances the absolute counter. The reference timeline-fast replay mode intentionally bypasses QPC pacing while preserving one logical counter advance per wait. It receives no scene ID or ModPos threshold. |
| `vk_wait_vbl()` | Demo/EOS compatibility adapter; unsigned tick delta, not microseconds. | Calls the wait provider at existing `EOS_WAIT_VBL` sites, then returns `current_frame_counter - previous_frame_counter`. The first call subtracts zero. If the provider advances multiple ticks between adapter samples, the delta reflects all of them. Existing scene `ramki`/`frames` accumulators depend on receiving ticks rather than microseconds or an absolute counter. |
| `vk_get_modpos()` | Audio transport adapter; `(order << 8) | row`. | Pumps/publishes the audio state before reading its current ModPos. Demo timeline policy interprets scene boundaries. |
| `vk_audio_elapsed_us()` | Audio transport; elapsed microseconds. | Derived from the audio transport clock, not QPC and not the emulated frame counter. |
| `vk_get_modpos_snapshot()` | Demo recording adapter; last ModPos requested through `vk_get_modpos()`. | Recording reads this value without polling audio again after raster work. VPMD labels it the last scene-requested ModPos, not the terminal or endpoint-audible position. |

The EOS dispatcher remains the only scene-side wait entry: each original wait
site calls `vk_wait_vbl` and receives a tick delta. No scene threshold belongs
in either timer implementation. The exact provider is `platform/timer.asm`;
the reference oracle is `platform/timer.cpp`; their current pacing, pause,
input, and progress behavior is covered by `timer.asm_probe`. The delta adapter
is the exact NASM `platform/bridge_timing_audio.asm` and the reference C++
`platform/bridge.cpp`. The host timer source is still in the Demo target because
it currently imports Demo shutdown/progress and diagnostic hooks. E07 moves
the provider only after lifecycle and audio ownership can remove those edges;
the compatibility adapter and scene call points remain Demo-owned.

### Audio transport, lifecycle, and snapshot contract

The current audio implementation has three distinct ownership layers. The
seven OS-independent tracker/parser/mixer/ring objects are in
`voodka_engine_core`; the production WASAPI worker is in
`voodka_engine_win32`; and runtime initialization, worker coordination,
pause/seek transactions, EOS adapters, and timeline queries remain in the
Demo archive. `audio_service.asm` currently reads the generated embedded MOD
symbol directly, so the core archive is algorithmically OS-independent but
not yet a reusable module service. `audio_thread_probe.asm` also combines the
production ring worker with validation entrypoints and report layouts; that
source boundary must be split before Engine ships without Toolset seams.

The target ownership is:

| Owner | Responsibility |
| --- | --- |
| Engine.Audio | Validate a bounded immutable module view and supported playback configuration; own tracker/mixer state, PCM and marker ring, producer lifecycle, pause/seek transaction, and scalar transport queries. Audio storage has an explicit size/lifetime contract and remains separate from the Demo's 64 MiB arena unless a later measured design changes that decision. |
| Engine.Platform.Win32 | Own WASAPI COM setup, render worker, event/buffer protocol, worker acknowledgement, device failure reporting, and thread teardown. It consumes PCM/markers through the Engine.Audio transport contract and imports no Demo policy or Toolset reports. |
| Demo | Own the embedded `amnezja2.mod` asset, CLI/file resolution, the currently supported 14-channel FastTracker profile and fixed 44.1 kHz stereo signed-16 output selection, EOS service translation, and scene/timeline thresholds. The current legacy init signature is an adapter: the exact assembly backend uses its embedded module and fixed profile rather than the supplied path/rate. |
| Demo.Reference | Keep the libxmp backend as a separately composed reference path and oracle. It is not a dependency of Engine or the shipped exact product. |
| Toolset | Own oracle inputs, synthetic module fixtures, probe workers, diagnostic report structures, converters, and test-only entrypoints. Private report layouts stay out of public Engine headers and shipped link closure. |

The Engine-facing module API accepts a byte pointer plus byte length and an
explicit supported configuration, returns a typed success/unsupported/
invalid/resource failure, and never opens a Demo path or refers to the
embedded payload symbol. The current parser rejects data outside its bounded
module profile; this extraction does not promise arbitrary MOD compatibility.
The checked-in 14-channel module and current 44,100 Hz, stereo, signed-16 PCM
format remain the compatibility profile until a separate parity-qualified
change is accepted.

Playback, stop, pause, resume, shutdown, and initialization are distinct
operations. Play/stop change playback progression; full shutdown stops and
joins workers and releases the runtime. Pause/resume are acknowledged at a
render boundary, with the worker continuing to service WASAPI using silence
while scene and audio progression are parked. Current startup creates the
producer, waits for at least 8,192 of the 16,384 PCM ring frames to prebuffer,
then creates the WASAPI worker; the current bounded waits are 5 seconds.
Startup failure rolls back created workers/resources. Shutdown signals and
joins/closes the WASAPI consumer before the producer, then clears runtime
state. Ring overrun/underrun counters are observable; a short consumer read
zero-fills the missing tail and increments underrun state. These capacities
and policies are current compatibility facts, not hard-coded requirements
for a future backend.

Seek is a transaction across the consumer, producer, PCM ring, marker ring,
and tracker/mixer state: pause and acknowledge the consumer, quiesce the
producer, capture the consumed PCM boundary, flush both rings, commit the
target, rebuild/refill, and resume. The new Engine result carries a status
separate from reached ModPos, with at least `not_committed`,
`committed_paused`, and `committed_running`. `reached_modpos` is an output
value, so `0x0000` remains a valid position. A failed resume/refill after
commit reports committed-but-paused and leaves cleanup/retry policy to the
caller; it must not masquerade as an untouched failure. The current legacy
`vk_audio_backend_seek_*` / `vk_audio_seek_*` adapters collapse failure to
zero and therefore remain ambiguous at ModPos zero. Keep them unchanged for
EOS compatibility until every production caller uses the new status-bearing
service; test both the Engine outcome and legacy mapping.

Audio position and elapsed time remain separate scalar observations. The
producer publishes ordered `(source PCM frame, ModPos)` markers. The WASAPI
worker advances the published marker after the matching PCM prefix has been
copied into the current render buffer and before `ReleaseBuffer`; this is a
render-buffer-published position, not endpoint-consumed or audible time. The
elapsed query derives from published PCM-frame count at 44,100 frames/second
plus the seek base. They are not currently one atomic sample, so do not add an
aggregate snapshot struct without a consumer that requires and can provide a
coherent publication point. Scene `vk_get_modpos()` pumps then reads the
transport; `vk_get_modpos_snapshot()` independently caches the last value
requested by a scene for VPMD recording. That recording field is not a fresh
audio query and not the terminal audio marker.

The implementation has fixed module `.bss` storage for module/tick tables,
ring samples, and markers; it is outside the 64 MiB Demo arena. Extraction
makes those capacities and lifetime Engine.Audio-owned and preserves current
bounds until parity tests cover a replacement. Probe FNV hashes and report
structures stay in Toolset.

### Startup, rollback, and shutdown contract (C07)

The product composition root is the lifecycle coordinator. It owns the static initialization order, records whether each required stage succeeded, invokes the Demo callback once after required services are ready, and runs one guarded teardown. Each Engine or Demo provider owns its own handles/state and releases any partial acquisition before reporting initialization failure. Do not introduce a generic lifecycle framework or move cleanup responsibility into callbacks.

The target transaction retains the observed exact order until an item has parity evidence to justify a change:

1. Resolve product options and create the Engine.Platform.Win32 window. Publish its handles to the root only after successful creation; the window provider unwinds a registered class if window creation fails.
2. Start input/cancel observation, then initialize Engine.Memory and the required Demo.Content/Engine.Assets decode path. The current exact provider combines these stages; E01/E02 split them while preserving the 64 MiB arena, archive placement, module lifetime, VPK1 IDs and serialized XZ workspace.
3. Initialize host timing and Demo timeline/recording policy. Preserve the reference-only requested timeline replay failure behavior. Classify currently `void` services as required or best-effort before adding status handling; a new status must not silently change current behavior.
4. Initialize Engine.Audio with a bounded immutable module view and an explicit supported profile. The current profile and published ModPos contract are defined above. Audio initialization does not make Demo entry eligible until required producer/consumer startup has succeeded.
5. Select and initialize Engine.Render/Engine.Platform.Win32 presentation, then diagnostics and optional lifecycle automation. The exact product uses the client area; the reference product keeps its current output-size and enhanced-output policy.
6. Apply Demo entry seek, acquire the live arena base/size view, and invoke the fixed Demo-entry callback. No Engine code imports a Demo entry symbol; the product root supplies the callback.

For every required-stage failure, the failing provider first closes its partial state. The root then invokes the same one-shot shutdown used by normal completion, and it must not invoke Demo. Shutdown routines must accept an uninitialized or already-cleaned provider state because the root can call common teardown after failure at any earlier stage. That requirement is verified per provider; it is not a claim that a process-wide leak detector has run.

Keep the current shutdown order while extracting providers: stop lifecycle automation; stop/join input; stop/join WASAPI consumer before audio producer and close the ring; close recording; close diagnostics; close timeline/replay; release the selected presenter; clear selectors; release Engine.Memory/platform allocation; destroy/unregister the window; then flush and close logging. The order protects worker, arena, and logging lifetimes. Do not replace it with a mechanically reversed list without dependency and parity evidence. The root is one-shot per process; restart/reinitialize in the same process is not a current compatibility promise.

ESC and WM_CLOSE cross into the root as cancellation observations; startup workers return initialization status. Window callbacks and workers never call global teardown concurrently. The main host consumes cancellation at the current startup checks and frame-safe wait/present boundaries, so worker joins and COM/D3D release happen on the owning teardown path. Post-start WASAPI/D3D device-error propagation and recovery are not currently defined or qualified and must be specified before any recovery behavior is claimed. The exact early-exit path must retain `ExitProcess` while non-unwindable Demo assembly frames remain active; changing that termination rule requires a separate stack/unwind proof.

Toolset owns the injected failure probes, worker reports, and lifecycle test harness. Production closures must not acquire those test entrypoints or report structures. E03b is a prerequisite because the current production WASAPI worker and its Toolset-facing probe modes share `audio_thread_probe.asm`.

### Asset views and format ownership contract

The current formats do not share one container contract:

| Current source | Verified bytes and behavior | Target owner |
| --- | --- | --- |
| `vodka.dat` | 8,000-byte table of 1,000 little-endian `{offset:u32,size:u32}` pairs, followed by 76 concatenated payloads in canonical VODKA.TXT order. Offsets are archive-relative; only entries 0-75 are defined. `vodka.inc` resolves an index to an arena offset but currently discards the size and performs no range validation. | Toolset owns `vodka_pack`; Demo.Content owns the 76-entry index/name map and resolves an entry to a bounded byte view. Preserve order, duplicate/placeholder entries, aliases and the `vodka.dat`/`voodka.dat` EOS spelling behavior. Engine never accepts a VODKA index. |
| Executable payload (`VPK1`) | `compress_assets.py` packs exactly two IDs. The 16-byte header and two 16-byte entry records give a 48-byte table; `xz_decode.c` validates IDs, exact decoded size, compressed offset/length, and complete XZ input/output consumption. ID 1 is `vodka.dat`; ID 2 is `amnezja2.mod`. | Toolset owns compression and VPK1 generation. Demo.Content owns fixed IDs/routing. Engine.Assets owns only the bounded XZ byte transform; its current 128 KiB workspace is process-global, so decoding remains serialized during startup. Do not export VPK1 IDs or names from Engine. |
| `.V3D` | 36-byte little-endian header: type, vertex count, face count, three spin adders and reserved dwords; then `nov*12` vertex bytes, `nof*12` triangle-index bytes, and `nov*8` UV bytes. Types are PIX=0, TEX=1, PHONG=2. Type 1 consumes UVs; PHONG normal generation and `×16` in-place scaling belong to the legacy object builder, not parsing. | Engine.Assets exposes a bounded, non-mutating typed view; Demo converts that view into the legacy object record, selector, normal buffers and scaled coordinates. |
| `.V3M` | Headerless morph target whose topology comes from its companion `.V3D`. Shipped `2torus.v3m` is 5,632 bytes for 128 vertices/256 faces; it is the `.V3D` payload without the 36-byte header, with different vertex positions and an identical remaining face/UV tail. P5 currently scales only its first 128 xyz records before building its morph table. | Engine.Assets validates byte extents against caller-supplied topology and exposes the vertex span. Demo.P5 owns companion selection, morph timing/table and target use. |
| `objects/world` | Separate WORLD.PAS archive: `count:u32`, `count` u32 offsets, then raw V3D blobs. `world_pack` builds it from WORLD.TXT for the VIRTUAL viewer only. `virtual_main.cpp` currently trusts the file read, count and offset table and uses the loader's fixed 10-object array. | Toolset owns WORLD.TXT, `world_pack`, the archive reader, and VIRTUAL. Validate count/table/blob ranges and the 10-object loader limit before dereference; this is not an Engine runtime archive. |

`vk_load_object` is not the V3D reader boundary: besides trusting offsets and
counts, it owns `lo_objects`, `lo_number`, and `lo_bump`, mutates the archive
vertex bytes by scaling them, builds legacy scratch blocks, and calls
`vk_calc_normals`. Preserve that compatibility adapter until a bounded view
parser and an explicit Demo conversion stage have parity. The Toolset C++
`v3d_parser.cpp` allocates independent vector models and validates types,
positive counts, face indices and payload bounds; it supports viewer path and
memory input for all 27 models. Keep it independent as a cross-check rather
than making runtime tests call the same parser twice. `loader.crosscheck` and
`v3d.crosscheck` cover current valid loader behavior; malformed/truncated
runtime-loader cases do not exist yet and must be added before E02 moves any
reader.

The bounded Engine surface is intentionally small:

1. `ByteView = (const uint8_t* data, uint64_t size_bytes)` is immutable,
   borrowed, and valid for the duration of a parse and any immediate use of
   returned subspans. Engine retains no pointer and performs no file I/O.
2. V3D/V3M parse calls return a status plus counts/type/spin metadata and
   offsets or borrowed spans for vertex, face, and optional UV data. Validate
   null/empty arguments, header/payload truncation, checked multiply/add,
   supported type, positive counts, every face index, and required TEX UV
   bytes before returning success. V3M requires explicit positive topology
   from its caller and validates all declared spans. Input bytes remain
   unchanged; the view owns no memory.
3. The XZ byte transform accepts input span, output pointer/capacity, and
   expected decoded size; it reports failure unless the stream ends exactly
   at the input boundary and produces exactly the requested output size. Calls
   are serialized while the current fixed workspace remains; an explicit
   workspace context is required before concurrent decode is introduced.
4. The target Demo.Content VODKA adapter validates that the archive contains the full
   8,000-byte table, rejects an index outside the generated 76-entry map, and
   verifies `offset >= table_size`, `size <= archive_size - offset`, and any
   destination/arena capacity before returning the borrowed asset view. This
   check is Demo-specific because table order and defined indices come from
   VODKA.TXT. The VPK1 adapter similarly validates its fixed package and
   expected destination sizes before calling the Engine codec.

No virtual provider hierarchy or generic archive plugin is warranted: current
Demo bytes are embedded, viewer files are Toolset-owned, and the two archive
layouts are unrelated. Keep the single borrowed byte-view seam and add a new
container reader only when a second runtime consumer shares its actual format.

### Dependency diagrams

Current high-level coupling:

~~~mermaid
flowchart LR
  Source[Recovered TASM and DANE] --> Packer[vodka_pack and compression]
  Packer --> Payload[archive and embedded payload]
  Payload --> Demo[voodka_demo_voodka: 49 objects]
  Audio[voodka_engine_core: 7 OS-free audio objects] --> Win32[voodka_engine_win32: WASAPI + D3D11]
  ShaderTool[d3d11_shader_compile] -. compiles .-> ShaderCSO[generated D3D11 shaders]
  ShaderCSO -. build input .-> Win32
  Demo --> Exact[VOODKA product root]
  Win32 --> Exact
  Demo --> Ref[VOODKA_REFERENCE product root]
  Win32 --> Ref
  Bridge[Exact/reference platform bridge sources] --> Exact
  Bridge --> Ref
  RefCode[C++ host, enhanced renderer, libxmp] --> Ref
  Loader[loader_core_objects] --> Virtual[VIRTUAL]
  Tools[packers, viewers, tests, generators] --> Root[one root CMake configuration]
  Root --> Exact
  Root --> Ref
  Root --> Virtual
~~~

Target direction:

~~~mermaid
flowchart LR
  Contracts[Engine.Contracts] --> Core[Engine.Core]
  Core --> Win32[Engine.Platform.Win32]
  Contracts --> Demo[Demo.VOodka]
  Core --> Demo
  Core --> RefPolicy[Demo.Reference]
  Demo --> RefPolicy
  Win32 --> ExactRoot[VOODKA composition]
  Demo --> ExactRoot
  XZ[Minimal XZ decoder] --> ExactRoot
  Win32 --> RefRoot[VOODKA_REFERENCE composition]
  RefPolicy --> RefRoot
  Demo --> RefRoot
  Pack[Toolset build tools] -. generates .-> Payload[Demo payload]
  ShaderTool[d3d11_shader_compile] -. generates .-> Shaders[Engine D3D11 shader artifacts]
  Shaders -. build input .-> Win32
  Source[canonical TASM manifest and assets] -. inputs .-> Pack
  Payload -. build input .-> ExactRoot
  Core --> Viewer[Toolset viewers and tests]
  Demo -. read-only content .-> Viewer
~~~

Solid arrows are API/source or link dependencies. Dotted arrows are build-time input or read-only data. There is no Engine-to-Demo or runtime-to-Toolset edge. If the source graph cannot meet this without a cycle, keep the cyclic group together and introduce the product callback before splitting.

## Incremental migration strategy

### Phase 0 - inventory and baseline

Record every target, source, link input, cross-language symbol, generated output, asset index and validation class. Capture approved per-scene exact output/timeline evidence and pin the observed audio/timing contract. Do not infer ownership from directory names.

### Phase 1 - invert the entry dependency, then partition targets

The source audit exposed an ordering loop in the initial checklist: Engine-only selection requires owned targets, but the target task depended on build-area options; meanwhile the generic mode dispatcher still called DemoStart32 directly. First define the fixed callback contract and remove that host-to-Demo symbol edge. Then create the named source-owner targets at current paths, and only then add selective build-area options. Keep files in place and preserve production closure.

### Phase 2 - establish service contracts and acyclic ownership

Complete the true shared ABI layouts, lifecycle owners, indexed frame, memory, timing, audio snapshot and bounded asset views. Keep old service symbols as adapters while callers migrate. Split generic Engine providers from Demo consumers without changing NASM algorithms. Move scene policy out of render_state.h/.inc and C++ scene-plan files.

### Phase 3 - assign Demo ownership and exact compatibility

Create the Demo scene catalog/timeline from boot, dispatch, progress, seek and test sources. Move P2/P5 VR policy, P4 raster code and other profiles to Demo. Generate named IDs from VODKA.TXT without changing its order. Exact and reference products select policies at composition time.

### Phase 4 - isolate Toolset

Make packers/generators explicit build tools with declared arguments and deterministic outputs. Put world/viewer work behind Toolset targets. Retain separate parsers where they provide independent evidence. Preserve CTest registration/labels while preventing production include/link leakage.

### Phase 5 - selective moves and qualification

Move one owned source group at a time. Keep path-only moves separate from behavior changes. After each group run focused regressions, deterministic unit/integration gates, production-link checks, supported-desktop playback and clean package qualification.

## Granular dependency-ordered implementation checklist

Each row is one reviewable task. Rows may be delivered separately after dependencies complete. Acceptance requires observable evidence attached to the change.

### A. Baseline and dependency inventory

| ID | Action | Depends | Acceptance and validation |
| --- | --- | --- | --- |
| [x] A01 | Export every CMake target, source list, direct dependency, generated input/output, compile definition/include path and registered test. | None | The [configured inventory](ENGINE_DEMO_TOOLSET_INVENTORY.md) records the current Release graph: 142 targets, 742 target-source entries, and 121 registered tests, including six named area targets and generated artifact edges. It retains earlier 133/731/117, post-ABI 134/732/119, and B04b2 135/724/119 snapshots. `build.ps1` exits immediately when `cmake --build` fails; Release Area All and its current 52-test Unit suite pass. |
| [x] A02 | Trace unresolved symbols and NASM/C/C++ calls across the former core archive, production platform, reference sources and product entry. Record stack/register/layout and reverse references. | A01 | [Configured COFF report](ENGINE_DEMO_TOOLSET_SYMBOL_BOUNDARIES.md) records the current 184 product-specific cross-group references (77 exact, 107 reference) with object providers/consumers and ABI class; source-backed entry, arena, EOS/service, host, audio, renderer and decoder boundaries are listed above. It confirms the Engine archive split has no Engine-to-Demo edge and shows the exact/reference closures separately. |
| [x] A03 | Capture/identify baseline exact output for eight scenes and transitions: frame/palette checkpoints, VPMD frame/ModPos, audio lifecycle, frame rate and final ModPos. Preserve commands, revision, hashes and machine/device class. | None | [Supervised runtime baseline](ENGINE_DEMO_TOOLSET_RUNTIME_BASELINE.md) records a full exact run with process exit 0, 17,608 frame+palette records, 17,584 monotone timeline rows and terminal audio ModPos `0x2803`; eight visual checkpoints, P8 byte fixtures, fullscreen scaling, artifact hashes and host are recorded. The no-record/window-shutdown D3D11 fault remains an explicit open qualification. |
| [x] A04 | Map every VODKA.TXT row/index to call sites/packaged bytes; map WORLD.TXT and music; record protected tree hashes. | None | [Asset baseline report](ENGINE_DEMO_TOOLSET_ASSET_BASELINE.md) maps all 76 canonical rows, original TASM positional calls, port NASM named-ID calls (including P2's dynamic object range), music, WORLD.TXT inputs/archive and three protected tree hashes. `vodka.golden_hash` confirms the generated archive against the release; no editable second manifest was introduced. |
| [x] A05 | Record timing semantics from bridge/timer/audio: wait_vbl units/delta, ModPos order/row, marker publication point, frame-record fields, pause/seek; ensure the probe's measured interval covers the frame waits its assertion counts. | None | The timing contract below distinguishes QPC, retrace delta, render-buffer-published ModPos, PCM copy and endpoint consumption. The QPC frequency conversion defect found during capture was fixed in `8cc0d86`. A test defect discovered during B04a was corrected: `timer.asm_probe` now samples after both waits before asserting two 70 Hz boundaries; five consecutive runs pass. |
| [x] A06 | Classify tests/scripts as unit, integration, parity, desktop, D3D11, WASAPI, performance, production static and release package. | A01 | The evidence-class table below maps current CTest labels, orthogonal capability labels, parity probes and release scripts; the current inventory has 51 unit, 68 integration, and one unlabelled test. It records that shared-scene reference runs are not independent and that hosted checks do not qualify physical hardware or unattended desktop playback. |

### B. CMake and build-area separation

| ID | Action | Depends | Acceptance and validation |
| --- | --- | --- | --- |
| [x] B00 | Define the fixed C ABI Demo-entry callback (arena base, 64-bit size, integer status); make the generic mode dispatcher call the supplied pointer, and bind DemoStart32 only in each product composition root. | A02 | `win32.app_modes` validates callback invocation, arena arguments, status and null rejection; `win32.app_host` validates callback forwarding and startup/rollback/shutdown order. Release builds of VOODKA and VOODKA_REFERENCE pass; production static verification passes. Current COFF report shows DemoStart32 consumed by the exact composition-root object and reference `app.obj`, not by the generic mode/host objects. |
| [x] B01 | Define named CMake target groups for Engine, exact product, reference, viewers, Toolset CLI, and validation while retaining the full developer build and current source paths. Keep all targets configured and avoid profile-specific target graph mutation. | A01, A02, B04b3 | `voodka_area_engine`, `voodka_area_exact`, `voodka_area_reference`, `voodka_area_viewers`, `voodka_area_toolset`, and `voodka_area_validation` express build closures. `All` remains CMake's default build. Engine includes Engine.Core/Win32 plus only the required `d3d11_shader_compile` generator. The inventory records 141 targets/738 source entries/120 tests. Profile build and test evidence is recorded under B07. |
| [x] B02 | Make Python conditional on payload compression; make each generator/shader tool conditional on consumers; remove unconditional ALL dependencies for unrelated world/viewer tools. | B01 | Python discovery is QUIET and payload generation is attached only to payload consumers; `build.ps1` permits Engine, Viewer, and Toolset without Python and preflights payload-consuming areas. `voodka_data`, `voodka_world`, and `voodka_sin` are no longer unconditional ALL targets; product, VIRTUAL, and table-using targets retain explicit edges. With `CMAKE_DISABLE_FIND_PACKAGE_Python3=TRUE`, Engine, Viewers, and Toolset build and the three viewer tests pass; an exact target fails at the payload target with a clear Python prerequisite message. The Python-enabled exact build generates the payload and shaders. The complete Release matrix passes 118 tests with one expected OMF skip, and production verification passes. One earlier matrix had a transient `win32.production_entry` segfault; five focused repetitions and the subsequent complete matrix passed. |
| [x] B03 | Scope VOODKA_REPO_ROOT and tools/validate include paths to reference/tests that consume them. | B01 | The global compile definition is removed; the refreshed 141-target inventory shows no checkout path on `VOODKA` or Engine targets and keeps it only on `VOODKA_REFERENCE`, VIRTUAL, the asset viewer, and validation probes that resolve working-tree inputs. The broad `tools/validate` include paths are removed from platform/reference targets; remaining include paths are private to test consumers. Full Release build and CTest pass (118 passed, `pal.repro` skipped for absent archival OMF), `v3d.viewer_parse` passes after a forced active-tree rebuild, P4 scene smoke passes five isolated repeats and the full suite, and production static verification passes. |
| [x] B04a | Split the existing core archive at verified source boundaries: Engine.Core (the seven OS-free tracker/mixer/event/voice/PCM/ring assembly files), Engine.Platform.Win32 (the WASAPI worker and D3D11 indexed presenter), and Demo.VOodka (the remaining 49 core objects, including EOS/scene policy). Add a test-only `voodka_runtime_test_support` INTERFACE target for legacy cross-subsystem probes, remove `voodka_core`, and retarget products/tests. Keep the exact source paths. | A02, B00 | Release builds produce `voodka_engine_core`, `voodka_engine_win32`, and `voodka_demo_voodka`; the configured inventory assigns the former 58 core objects once each (7 + 2 + 49); no product links `voodka_core`; target dependencies are acyclic. The full Release build exits 0; all 48 Unit tests pass; Integration reports 67 passed, one `pal.repro` skip, and 0 failed. `timer.asm_probe` passes five repeats after its sample moved across both waits; MOD/audio, WASAPI, D3D11, exact/reference scene smokes, `build.addr32`, production entry and `verify_production.ps1 -SkipHardwareRuns` pass. No application algorithm or output contract changed. Full eight-scene capture remains the G05 qualification gate. |
| [x] B04b1 | Assign the eight current common NASM audio service files and the exact EOS/Win32 bridge files by dependency ownership. Put scene/audio orchestration and compatibility adapters in Demo.VOodka; keep Engine.Platform.Win32 limited to providers with no Demo imports. Keep only `voodka_product_entry.asm` and the exact enhanced-renderer stub in the shipped executable source list. | B04a, C01c | CMake assigns the eight common audio files and 14 exact adapters to Demo.VOodka, once each; `VOODKA` directly assembles only its entry and renderer stub. The refreshed inventory has 134 targets and 724 source entries; the COFF report has 135 cross-group references and both product closures link. All 50 Unit tests, production entry, P4 exact scene, nine enhanced scene tests, three exact audio scene/pause/close smokes, and `verify_production.ps1 -SkipHardwareRuns` pass. |
| [x] B04b2 | Create `voodka_demo_reference` for reference-only C++ host services, enhanced rendering, scene policy, and libxmp integration. Keep `app.cpp` as the reference executable's WinMain/composition root; link the reference library, Demo.VOodka, and Engine targets from that root. | B04b1 | The configured inventory assigns 19 reference C++ sources once to `voodka_demo_reference`; `VOODKA_REFERENCE` has only `app.cpp` directly and composes the Demo/Engine targets at its root. The reference archive's only direct target dependency is `xmp_static`; `verify_production.ps1 -SkipHardwareRuns` confirms exact contains no C++/libxmp imports. The full Release build and 119-test matrix pass with 118 passed, 0 failed, and only `pal.repro` skipped; all nine enhanced scene tests, both reference closure checks, exact P4 scene, three exact audio/pause/close smokes, and static production verification pass. |
| [x] B04b3 | Refresh the source/COFF inventory and validate the final product dependency graph after B04b1/B04b2. Keep VIRTUAL's standalone viewer composition explicitly with Toolset target work in B04c. | B04b1, B04b2 | The B04b3 Release inventory recorded 135 targets, 724 source entries, and 119 tests; its CMake Graphviz output confirmed Engine.Win32 -> Engine.Core, Demo.VOodka -> Engine.Core/XZ, Demo.Reference -> xmp_static, and both products as composition roots. The COFF report then recorded 80 exact and 110 reference cross-group names; C02's current refresh adds the arena-size edge in the reference closure (80 exact, 111 reference). No Engine-to-Demo edge or undifferentiated cross-area runtime archive remains; the 71-object Demo.VOodka module is explicitly the 49 scene/core sources plus 22 compatibility services. VIRTUAL is a separate executable linked only to loader_core_objects and user32. The full Release matrix completes with 118 passed, 0 failed, and one expected OMF-input skip; static production verification passes. |
| [ ] B04c | Reconcile every Toolset program with its role (build generator, CLI/converter, viewer, validation, benchmark, or diagnostic) and declare only the artifact edges each consumer needs. Keep these programs out of Engine/Demo runtime link interfaces and preserve independent viewer/probe selection. | B04b3, B01, B02, F01-F04 | Inventory assigns every utility to one Toolset role and records generated inputs/outputs; runtime product links contain no Toolset code; only declared build-time generators enter product dependency closures; VIRTUAL validates its file read, count/table/offset ranges, and 10-object loader limit before dereferencing; viewer and probe area checks pass. |
| [x] B06 | Keep renderer selection as static exact stub/reference implementation with one checked hook ABI. | A02, B04b3, C01c | `VOODKA_PLATFORM_SOURCES` contains only the product entry and `enhanced_renderer_stub.asm`; `VOODKA_REFERENCE_SOURCES` assigns `enhanced_renderer.cpp` to the reference library. `verify_production.ps1 -SkipHardwareRuns` confirms the exact source/import contract, `abi.asm_symbols` checks NASM imports against the shared declarations with no decorated or missing boundary names, and `win32.platform_abi`, `abi.header_c`, `win32.application_abi`, and `win32.production_entry` pass. Backend selection is fixed by each product's link graph; no runtime registry is introduced. |
| [x] B07 | Expose the CMake target groups through `build.ps1 -Area`, preserve existing `Config`, `Clean`, `All`, and test-suite behavior, and reject test-suite/area combinations that would run stale binaries. | B01 | `build.ps1` maps each non-All area directly to its named target group; All omits `--target` and retains the full build. Engine, exact, reference, viewers, Toolset CLI, and validation profiles build successfully; viewer checks pass 3/3 and Validation Unit passes 50/50. Unsupported `-Test` combinations fail before configuring/building. The full matrix builds and runs 119 tests (118 pass, one expected OMF skip); the production verifier passes. CMake build errors propagate before CTest. |
| [x] B08 | Redirect vodka.dat, world, shader and sine-table outputs to isolated binary-tree/configuration directories. Compare tracked sine table before changing NASM input. Include the binary-tree identity in shared runtime/tool outputs so separate CMake build trees cannot overwrite one another. | A03, A04, B02 | Release All build and full 119-test matrix pass (118 passed; `pal.repro` skipped for absent archival OMF); generated sine table is 32,201 bytes and SHA-256 matches the tracked baseline (`be26a61ba2b25745d663f42dcdc3d62d7257a2aa52d19509a66b8a0e7b1b3134`); focused archive/payload/viewer tests and `verify_production.ps1 -SkipHardwareRuns` pass. A Python-disabled alternate binary tree builds Viewers and passes 3/3 checks, and Debug Viewers also build and pass 3/3; outputs are observed in distinct `build/<tree>/bin/<config>` and `build/<tree>/data` directories. Full Debug All is now verified under B11. |
| [x] B09 | Partition CTest registration by configured target; preserve unit/integration and orthogonal environment labels. | A06, B01 | Every root probe receives the `area-validation` CTest label except the world archive golden, which is owned by Viewers; VIRTUAL and asset viewer tests add `area-viewers` beside their existing Integration label. Validation Unit filters by both `unit` and `area-validation`; the Viewers profile filters by `area-viewers`. Inventory selection is 50 Unit, 68 Integration, 3 Viewers, and 119 All; `presentation.layout` remains outside Unit/Integration but is included in All. Validation Unit passes 50/50, Viewers passes 3/3, and the unfiltered All run passes 118/119 with only `pal.repro` skipped for missing archival OMF. Existing environment, parity, and performance labels are appended unchanged. |
| [x] B10 | Declare every manifest-listed DANE and WORLD binary as a build input to its pack command, while retaining the manifest itself as a configure/build dependency. | A04, B02, B08 | Configure-time manifest validation resolves all 76 VODKA.TXT entries under DANE and both WORLD.TXT V3D inputs, rejects missing/count-mismatched paths, and tracks both manifests for reconfiguration. Timestamp-only probes show a listed DANE asset runs only `vodka_pack`, a listed WORLD V3D runs only `world_pack`, and unlisted `LAMER.TXT` triggers neither; source hashes and mtimes are restored. Archive golden, payload, and viewer checks pass 5/5, including byte-identical vodka/world goldens. |
| [x] B11 | Make the documented Debug configuration compile the freestanding XZ decoder without MSVC's incompatible `/O1` and `/RTC1` option pair, preserving the no-CRT object and production link contract. Keep the option change local to this target and retain runtime checks for the rest of Debug. | B08 | Target-local `core/xz_decoder/CMakeLists.txt` disables only this freestanding target's runtime checks, CRT selection directive and default-library directives; other Debug targets retain normal `/RTC1`. Debug and Release `Area All` builds complete; Debug Unit passes 50/50; Debug and Release `verify_production.ps1 -SkipHardwareRuns` pass with only the declared Win32/D3D11/COM imports. `dumpbin` on all five Debug decoder objects finds no CRT `/DEFAULTLIB` directive and no `_RTC*` references. Refreshed Release inventory remains 141 targets, 736 source entries, 119 tests. |

### C. Engine contracts and platform ownership

| ID | Action | Depends | Acceptance and validation |
| --- | --- | --- | --- |
| [x] C01a | Add the C-compatible ABI declaration header and NASM layout include for current shared contracts. Move `AppStartupConfig` out of the C++ namespace while retaining its field order and 64-byte x64 layout; promote `ProcessorekNevosolekDrawArgs` to the same header and retain its 64-byte layout. Declare existing C bridge functions with ownership/failure comments. Extend the renderer manifest to cover every base and versioned record NASM reads, including `VoodkaVrWorldProfileV1`. | A02, B04a | `voodka_abi.h` compiles as C and C++; compile-time size/offset assertions, `win32.app_startup`, `win32.app_host`, and `processorek_nevosolek.raster` verify the unchanged records; `render_contract.layout` compares every base and versioned C++ record size/offset with the NASM manifest. Full Release build passed, all 49 Unit tests passed, and `verify_production.ps1 -SkipHardwareRuns` passed. No implementation behavior changes. |
| [x] C01b1 | Convert the shared audio assembly boundary: give NASM audio backend entries stable C names, declare them in `voodka_abi.h`, update `audio.cpp`, and replace audio-controller imports with stable pause/QPC/input/quit/shutdown/log callbacks. Update focused probes to call the C ABI. | C01a | No compiler-decorated imports/exports remain in the shared audio controller/lifecycle/seek assembly; exact and reference Release products build; audio dispatch/controller/lifecycle/seek and timer probes pass; exact audio scene, pause, and close smokes pass. |
| [x] C01b2 | Convert the remaining exact host/platform services and their focused probe shims to fixed C ABI names: application, arena, input, timer, pause, progress, palette/presentation, recording/diagnostics, shutdown, logging, and timeline. Keep exact-only NASM providers product-local; preserve the reference product's existing C++ owners behind its application adapters. | C01b1 | Full Release exact and reference products build; all 49 Unit tests pass; application, arena, input, timer, pause, progress, presentation, log/timeline, and shutdown probes pass; exact production entry, P4 render, and audio/scene/pause/close smokes pass. Source search finds no `@vk@@` symbols in the active port. |
| [x] C01b3 | Reconcile the shared declarations with both product closures, remove any now-unused decorated aliases, and refresh the configured symbol/source inventory. Distinguish truly shared C ABI services from exact-only NASM shims so the reference product does not gain duplicate adapters. | C01b2 | Source search finds no decorated `@vk@@` symbol; the refreshed COFF report has no decorated cross-group edges. The closure audit found 275 exact and 240 reference distinct `vk_*`/`asm_*`/`voodka_*` imports, no unresolved active imports, and no duplicate providers; the sole object-group candidate `vk_app_log_cpu_renderer_impl` is marked exact-only and is not in the reference product link closure. Exact/reference Release links and `verify_production.ps1 -SkipHardwareRuns` pass; production PE dependency audit reports no CRT/C++/libxmp imports. Refreshed CMake inventory: 134 targets, 732 target source entries, 118 tests. |
| [x] C01c | Add a Toolset boundary check that compares all NASM-imported `vk_*`/`voodka_*` symbols against the shared ABI declarations, rejects decorated imports/exports and reports undeclared cross-language symbols. Review every assembly call frame and document per-boundary ownership/error/argument semantics; retain runtime probes for representative call sites. | C01b3 | `abi.asm_symbols` passes over core, platform, validation, and generated NASM sources: the current source audit reports 191 distinct imports, 110 C/C++ boundaries declared, 81 assembly-only edges, zero decorated imports/exports, and zero missing declarations. C01 added the shared declarations for `vk_load_object`, `vk_tm_face`, and `voodka_decode_embedded_asset` and removed private duplicate declarations. `voodka_abi.h`, `render_state.h`, `enhanced_renderer.h`, `xz_decoder_runtime.h`, and `win64_abi.inc` define the boundary and call-frame contracts in this document. Release build, 50/50 unit tests, ABI/startup/D3D probes, three exact audio runtime smokes, exact/reference links, and `verify_production.ps1 -SkipHardwareRuns` passed for C01; C02 additionally verifies the new arena-size declaration. Refreshed inventory: 134 targets, 732 target source entries, 119 CTest tests. |
| [x] C02 | Define Engine memory ownership/API while retaining 64 MiB arena and exposing base/size to Demo callback. Keep EOS-relative offsets and fixed overlay meanings in Demo compatibility. | A02, A03, C01c | `VOODKA_ARENA_SIZE_BYTES` names the fixed capacity in the shared C/NASM contracts; `vk_arena_get` and `vk_arena_size` expose the live provider values, and exact/reference hosts pass them to the callback. `win32.arena_service` checks inactive/active/shutdown size, actual 64 MiB capacity, 16-byte alignment, zeroing, archive placement and unchanged 0x10000/0x20000 overlays; `bridge.services` checks shared base/size forwarding; `win32.app_host`, `win32.app_modes`, and `win32.app_startup` check callback arguments and startup-failure behavior. Release and Debug All builds pass; all ten focused ABI/arena/host/exact-and-reference P4/production-entry tests pass in both configurations; and `verify_production.ps1 -SkipHardwareRuns` passes in both configurations. Legacy EOS offset values and scene behavior are unchanged. The concrete providers remain in Demo targets until E01. |
| [x] C03 | Define the indexed frame/palette contract and production Engine.Win32 presentation service; keep overlay interpretation, VBL/ModPos recording and present sequencing in Demo compatibility. | A03, C01c | `voodka_engine_present_indexed_v1` consumes the versioned V1 views; the production service validates dimensions, stride/length, formats, palette count/range, flags and lifetime. Exact and reference assembly-presenter adapters preserve fixed overlays and ordering. Release/Debug `Area All` builds, `render_contract.layout`, `d3d11.asm_present_probe`, `win32.d3d_dispatch`, `renderer_contract_baseline.integrity`, `presentation.layout`, `abi.asm_symbols`, both production-entry tests, both static production verifiers, and Release P4 recorded parity pass. The C++ reference D3D implementation remains an independent oracle pending E04. The no-record P4 auto-close gate is still intermittent as recorded in A03. |
| [x] C04 | Define host clock/wait_vbl separately from audio snapshot; retain current delta and call points in compatibility adapter. | A05, C01c | `voodka_abi.h` gives QPC microseconds, absolute frame ticks, EOS wait delta, audio-published ModPos, audio elapsed time, and last-requested recording ModPos separate contracts. `bridge.timing_audio` verifies first/multi-tick/zero deltas and that waits do not poll or advance audio state; `timer.asm_probe` verifies paced frame progression and pause/input/progress behavior. The existing EOS call sites and A03 VPMD/timeline baseline are unchanged; no scene threshold enters the timer. Provider movement is sequenced as E07 after lifecycle/audio ownership because current timer hooks are Demo-owned. |
| [x] C05 | Define Engine.Audio module lifecycle, pause/seek, PCM transport and snapshot around current tracker/ring/WASAPI worker. | A05, C01c | The contract above separates Engine.Audio, Engine.Platform.Win32, Demo, Demo.Reference, and Toolset ownership; defines bounded module/config input, PCM/marker capacities, pause acknowledgement, seek transaction outcomes and valid zero ModPos, underrun zero-fill, shutdown order, render-buffer publication, scalar timing values, and legacy adapters. Source-backed ABI comments and `PORTING_NOTES.md` record current implementation limits. Release CTest selection `^(audio\..*|abi\.header_c|abi\.asm_symbols)$` passed 34/34, including MOD/oracle/live, controller/lifecycle/seek/sync/worker, WASAPI probe/control/seek/stress/long-run, exact audio pause/close/device-failure, reference close, ABI header/symbol, and production-reference rejection tests. No runtime behavior changed. |
| [x] C06 | Define bounded asset-provider/format-reader interfaces; classify runtime loaders as generic or Demo-specific before moving. | A02, A04, C01c | The asset contract specifies borrowed byte-view lifetime, V3D/V3M sections and validation, exact VODKA/VPK1/WORLD container owners, the legacy object adapter boundary, and Toolset's independent viewer parser. Engine accepts no manifest index/path and has no archive plugin hierarchy. Release selection `loader.crosscheck`, `v3d.crosscheck`, `v3d.viewer_parse`, `virtual.load`, `virtual.world_golden`, `vodka.golden_hash`, and `embedded.payload` passed 7/7. Existing tests cover valid format/identity paths only; malformed runtime-loader fixtures remain required in E02/B04c. |
| [x] C07 | Document exact/reference startup order, per-resource ownership, partial rollback, quit/normal exit, worker/COM lifetime and target lifecycle boundaries. | A02, C02-C06 | The source-backed contract separates root sequencing from provider resource ownership; records required vs. best-effort initialization and the arena/content split; and specifies main-thread cancellation, common one-shot teardown and exact early-exit rules. Release selection of `win32.app_startup`, `win32.app_host`, `win32.arena_service`, `win32.d3d_dispatch`, `d3d11.asm_present_probe`, `audio.lifecycle`, `audio.workers`, `audio.thread_asm_probe`, `audio.live_wasapi_probe`, `audio.live_wasapi_control`, `audio.live_wasapi_seek`, `audio.assembly_demo_close`, `win32.production_entry`, `audio.assembly_audio_fail_device`, and `audio.reference_demo_close` passed 15/15 on 2026-11-23. This does not claim process-wide leak detection, exhaustive D3D init fault injection, or runtime device-loss recovery. |

### D. Demo ownership and compatibility

#### D01 implementation decision

The Demo P1-P8 identity and timing source is a data-only X-macro catalog at
`port/demo/voodka/timeline/scene_catalog.def`. C++ and NASM include the same
rows directly; no generated intermediate file or new generator is needed for
eight fixed scene entries. Scene rows own the stable Demo part ID, canonical token,
display name, entry symbol, seek start, and exclusive handoff/terminal
ModPos. Progress-cue rows own the effect label at each ModPos boundary.
P4's source-confirmed `0x1200` tull-picture outro is a cue within P4; P5 still starts
at `0x1400`, matching the P4 exit and existing `--part 5` contract.

The catalog binds each scene identity to its code entry. Existing part source
files remain owners of their scene-local tables and embedded data until the
later source-ownership slices; D01 does not move those files. It will not
duplicate VODKA archive indices or invent an asset grouping: those indices are
positional and remain under the manifest/constants work in D07. This keeps
scene policy centralized without creating a second asset manifest.

The remaining scene files stay at their reviewed paths while the catalog and
timeline implementation live at their target Demo path. CMake include paths
and explicit NASM dependencies make that ownership usable before G02 moves
the remaining files.

#### D02 implementation decision

The exact assembly progress state machine, reference C++ progress state
machine, C++ scene-catalog view, and reference timeline recorder/replay now
live under `port/demo/voodka/timeline/`. `timeline_api.h` owns the C++ Demo
interface; `demo_timeline_abi.h` owns the exact progress/timeline C symbols.
Those declarations were removed from the broad `platform_abi.h` and
`voodka_abi.h` contracts. `currentFrameModPos()` is a Demo timeline value and
is declared only in the Demo API. Exact and reference progress remain separate
implementations over the same catalog; no new generic timeline runtime was
introduced.

The Engine clock/audio service signatures and sample order are unchanged:
progress samples frame, QPC, ModPos, and elapsed audio through their existing
services, then emits the same timeline record and transition log. The exact
Win32 timeline file sink and progress-title calls remain OS adapters in the
current Demo source closure and are not presented as Engine-owned by this
slice. E08a/E08b track their bounded move behind Engine.Platform.Win32
services, separately from Demo scene policy.

#### D03 boundary decision (source and target audit)

The configured target graph resolves the ownership ambiguity in the old D03
row. `voodka_engine_core` and `voodka_engine_win32` do not compile consumers of
P1-P8 IDs, `VoodkaVrWorldProfileV1`, scene pass/mesh plans, or indexed-effect
profiles. The P2/P5 walker and `world_profile.asm` are compiled into
`voodka_demo_voodka`; enhanced renderer/profile consumers are compiled into
`voodka_demo_reference`; the render-layout manifest is a validation source.
Historical `core/engine` and `platform` paths do not establish Engine
ownership.

Keep `VoodkaRenderSceneProfileV1` and the frame/view/material records in the
generic renderer contract. Their policy fields are caller-provided data and
the numeric `scene_id` is opaque to Engine; Engine must not enumerate VOODKA
scenes or contain their profiles. D03a now generates P1-P8 renderer IDs from
the existing D01 `scene_catalog.def`, without maintaining a second numeric
list or adding an Engine dependency. D03b moved the P2/P5 VR profile schema and
instances, and D03c moved descriptive pass/depth, mesh, and indexed-effect
compatibility contracts and their lookups into Demo-owned render contracts.
D03c also moved both test-only NASM manifest sources under
`port/tools/validate/`; the manifests validate contracts and are not runtime
providers. CMake already compiles `scene_pass_plan.cpp`,
`scene_mesh_plan.cpp`, `projected_scene_profile.cpp`, and
`scene_indexed_compatibility_profile.cpp` into Demo.Reference and validation
targets, not Engine. Their `platform/` paths are misleading ownership labels.
Keep each translation unit cohesive under `demo/voodka/reference/`: the pass
and indexed-output tables describe all scenes, while projected materials cover
P1/P3/P4/P8. Move the P4/P8 NASM mesh records beside their owning scenes. The
P4 scan converter is likewise Demo code: its NASM implementation is linked
through the exact Demo archive, while `bridge.cpp` uses the C++ model for the
reference exact callback and Toolset compares both implementations. These are
source-ownership moves; retain all existing ABI and raster arithmetic.

The D04 audit found `VK_ENHANCED_P2_OUTCODE_CAPACITY`, `RWS_P2_OUTCODES`,
`RWS_P2DRAW`, and the complete `P2D_*` worker-scratch layout in the Engine
include, plus a duplicate capacity definition in
`platform/enhanced_renderer.h`. D04a moved these Demo-owned declarations into
`demo_render_contract.h/.inc` and moved `p2draw.asm`, `p2loop.asm`, and
`world_profile.asm` under `demo/voodka/scenes/shared_vr/`. It also moved the
test-only draw shim into `port/tools/validate/`. The mixed C/NASM manifest now
checks every P2D offset, the 424-byte state size, the 1024-entry capacity, and
the outcode/TXTR alias. The alias is valid only while enhanced command
collection copies per-vertex masks; exact replay can then reuse TXTR. The P2D
state and outcode array are worker-local, with static bounds checks proving
they fit within the 128 KiB scratch region.

The water files are not part of SharedVR: `water.p2.inc` is P2's 320x200
stadium reflection and `water.p5.inc` is P5's 128x128 ripple feeding a
256x256 world texture; each now lives beside its scene's world/camera data.
They have different scene state, buffers, and data tables. Keep
`water_ripple_step.inc` in Engine because it contains the shared arithmetic
used by P2, P5, and P7 and remains covered by `renderer.water_ripple_step`.

The D06 source audit found three ownership leaks that the original checklist
missed. D06b moved the four shared arena offsets (`_obrazek`, `_bufor1`,
`_bufor2`, and `nPage`) from P7 into the Demo-owned
`scenes/shared_water/water_state.asm` provider: P2 imports the page offsets
and counter, while P5 imports the picture and page offsets. P2/P5/P7 now
depend on that explicit shared storage, not on one another's scene object.
This is not a water framework: allocation sizes, offset writes, resets, and
frame order remain with each scene. D06c moves P7's entry, mixer, table, and
water implementation into its Demo scene directory. Its mixer declarations
are in `p7_mix.h`; its dispatcher reads Engine's generic selected-backend
value, and Engine no longer exports a P7-only flag or mixer API. The P6/P7
worker-local scratch-tail offsets also move from `render_state.inc` into the
Demo render contract, with the existing C/NASM layout manifest guarding their
values. This retains
Auto's measured policy (AVX2 for the contiguous byte mix, scalar for slower
AoS transform/visibility) without giving Engine knowledge of a Demo scene.
Keep P2/P5/P7 ripple-step arithmetic in Engine because its single arithmetic
macro has three independently checked real consumers. Retain
palette/frame/present adapters and their call order as-is.
The checked-in P7 baseline is a standalone 1,809-presentation `--part 7`
capture (`capture_runs.csv` records VBL 1..1803 and ModPos `0x1D00..0x203E`).
It is a valid standalone entry/phase reference, but it does not carry the
shared `nPage` value produced by P2 in the full demo. Therefore its later
phase images cannot be used as direct full-sequence production checkpoints.
For the full sequence, capture the production per-frame `--timeline` trace,
replay that trace unpaced in `VOODKA_REFERENCE --renderer=exact`, and compare
the ordered P7 frame+palette records by VBL. The reference record window can
include one preceding P6 handoff frame and trailing `0x203F` records, so use
the P7 scene window and verify the handoff boundary separately. The production
VPMD sidecar stores the last scene-requested ModPos, while the reference CSV
stores the progress snapshot; they are not interchangeable join keys for every
present. Keep the standalone `p7_entry` fixture as a separate local anchor.

The same provider audit found that E07's stated prerequisite, Engine-owned
input/cancel/pause services, had no implementation item. Exact window,
WndProc, keyboard/message-pump, and logging implementations are still in
Demo-owned targets (`win32_app_window.asm`, `win32_app_wndproc.asm`,
`win32_input.asm`, `app.cpp`, `input.cpp`, and `win32_log.asm`). Add E09a-E09c
for those providers and make the timer extraction depend on their accepted
service contracts. Product roots retain scene selection, CLI policy, and
composition.

| ID | Action | Depends | Acceptance and validation |
| --- | --- | --- | --- |
| [x] D01 | Create one Demo scene catalog for P1-P8: IDs, names, code entry symbols, seek starts, handoff/terminal boundaries, and progress cues; retain scene-local data in its existing part sources for the later ownership slices. | A03, A05, A06 | C++ and NASM consume the same catalog; all eight CLI selectors and start ModPos values match; single-scene dispatch and full sequence derive from its entries; exact/reference progress agree at every cue including P4's `0x1200` outro; progress denominators derive from the catalog count; no VODKA index/order changes. Validate with `win32.app_modes`, `win32.application_abi`, `win32.progress_abi`, exact P1/P4 single-scene smokes, all eight reference scene smokes, `vodka.golden_hash`, and `embedded.payload`. Full exact-sequence playback remains G05. Renderer tags are now generated from the catalog by D03a. |
| [x] D02 | Move exact/reference progress state machines, ModPos-to-effect selection, and the scene-facing timeline adapter into Demo.Timeline; retain D01 as the sole Demo metadata source and consume the unchanged Engine snapshot. | A05, C04, C05, D01 | Demo timeline sources and C/C++ APIs are owned under `port/demo/voodka/timeline/`; generic `platform_abi.h` and `voodka_abi.h` expose no Demo progress/replay policy; clock/audio signatures and sample order are unchanged. `win32.progress_abi` checks exact/reference logs and per-frame frame/QPC/ModPos at all 13 cues, immediately before each later cue, at the `0x2708` terminal marker, and on quiet frames; `abi.asm_symbols` scans Demo sources/headers and passes; `win32.timeline_sink`, `win32.platform_abi`, `timer.asm_probe`, `bridge.timing_audio`, selector/entry checks, and exact/reference scene smokes pass. Release `Area All` build passes. The title and file-sink providers remain separate E08a/E08b work. |
| [x] D03a | Generate fixed-width renderer scene IDs from D01 `scene_catalog.def`; remove the duplicate P1-P8 numeric list from Engine `render_state.h/.inc` and update NASM/C++ consumers to Demo IDs. | C01c, D01 | `demo_scene_ids.h/.inc` derive unchanged values 1-8 from the catalog; no P1-P8 scene-ID list remains in generic `render_state.h/.inc`, and Engine targets do not include the Demo contract. `renderer_contract.layout` compares NASM and C++ manifests and statically ties all eight tags to `vk::SceneId`; Release `Area All`, `abi.asm_symbols`, `win32.app_modes`, `win32.application_abi`, `win32.progress_abi`, `win32.production_entry`, `render.assembly_p4_scene`, and all eight `render.enhanced_p*_scene` checks pass. `verify_production.ps1 -SkipHardwareRuns` passes; configured inventory remains 141 targets, 737 target-source entries, and 119 tests. Full exact-sequence playback remains G05. |
| [x] D03b | Move `VoodkaVrWorldProfileV1`, its size/offset/sort/texture-capacity constants, P2/P5 instances, and scene-walker declarations into a Demo render contract; relocate `world_profile.asm` under Demo ownership (D04a later co-locates it with the shared walker). | A02, C01c, D03a | No VR profile type, P2/P5 instance, or VR-specific constant/declaration remains in generic `render_state.h/.inc`; only Demo/Toolset consumers include `demo_render_contract.h/.inc`. C++ size/offset assertions and the NASM manifest cover the full 80-byte profile and all offsets; the profile constants, P2/P5 descriptors, world-walker trace, and P2/P5 rendering checks pass. `filter_capture.ps1 -Repetitions 2` verifies both exact captures against checked-in full-frame baseline anchors and confirms repeated frames/palettes/timing metadata match (P2: 474 recorded frames; P5: 222). Release `Area All` builds and the full 119-test CTest matrix pass (118 passed; `pal.repro` skipped because archival OMF inputs are absent). `verify_production.ps1 -SkipHardwareRuns` confirms the shipped PE/link/import contract; real D3D11/WASAPI/window playback remains intentionally excluded by that flag. `vvis.asm` now uses Engine's generic far-to-near sort constant, removing its latent VR-policy dependency. Exact full-sequence playback remains G05. |
| [x] D03c | Move Demo pass/depth-plan, P4/P8 mesh-plan, and indexed-compatibility layouts/constants/lookups out of Engine render-state headers; keep the reference tables in Demo.Reference and move renderer ABI manifests into Toolset validation. | C01c, D03b | Engine `render_state.h/.inc` contain no pass/depth-plan, P4/P8 mesh/material, or indexed-effect declarations; Demo production and validation consumers include `demo_render_contract.h/.inc`; the C/NASM manifest now checks every moved record's size, every field offset, and policy value, including the previously unmanifested depth-policy layout. Both test-only NASM manifests are under `port/tools/validate/`. Release `Area All` builds; `renderer_contract.layout`, `.pass_plan`, `.mesh_plan`, `.compatibility_profile`, `abi.header_c`, `abi.asm_symbols`, and all eight enhanced-scene smokes pass. Exact P4 full-frame parity passes. The full 119-test run had one transient `render.assembly_p4_scene` segmentation fault (118 passed and `pal.repro` skipped for missing archival OMF inputs); the scene test then passed once plus three consecutive repeats. A clean full-matrix rerun remains part of final project acceptance. `verify_production.ps1 -SkipHardwareRuns` passes. |
| [x] D04a | Move shared P2/P5 traversal/draw code and the complete P2D worker-scratch contract into `demo/voodka/scenes/shared_vr/`; relocate `world_profile.asm` there and move its test-only draw shim into Toolset validation. Keep neutral visibility/sort/math/raster kernels in their current owners pending E05 evidence. | C01c, D03b, D03c | `p2loop.asm`, `p2draw.asm`, profile instances, scratch offsets, and outcode capacity are no longer under Engine paths or declarations; Engine `render_state.h/.inc` retain generic layouts only. CMake tracks all moved sources and contract includes. The C/NASM manifest checks the 424-byte P2D layout, every scratch offset, 1024-entry capacity, and P2D/TXTR alias values. Release `Area All` builds with vendored NASM; all 119 CTests pass except `pal.repro`, skipped because archival OMF inputs are absent. This includes `vr_world_loop.crosscheck`, `vr_object_draw.crosscheck`, `renderer_contract.layout`, enhanced P2/P5 scene tests, and ABI symbol audit. `filter_capture.ps1 -Repetitions 2` passes the exact P2 (474 frames) and P5 (222 frames) checked-in baseline anchors; repeated exact/enhanced/coverage4 captures have deterministic frame, palette, VBL, and ModPos metadata. `verify_production.ps1 -SkipHardwareRuns` passes the PE/link/import closure check; the regenerated inventory reports 141 targets, 737 target-source entries, and 119 tests. |
| [x] D04b | Move `p2path.asm`, `p2world.asm`, `p2world.inc`, `p2trasa.inc`, `p2widoki.inc`, `water.p2.inc`, `p2_watertab.asm`, and `p2_tablica3.asm` into `demo/voodka/scenes/p2/`. Retarget the P2 entry includes and Toolset source/table checks; keep `parts/p2.asm` as the legacy entry glue for this slice. `p2_tablica3.asm` remains a checked-in provenance table and is not included by the runtime. | D01, D04a | No P2 camera/world/water payload listed above remains under `port/core/data` or `port/core/parts`; `parts/p2.asm` resolves the moved water includes from the P2 directory. CMake declares `OBJECT_DEPENDS` for `p2path.asm` → `p2trasa.inc`/`p2widoki.inc`, `p2world.asm` → `p2world.inc`, and `parts/p2.asm` → `water.p2.inc`/`p2_watertab.asm`; the Demo and validation targets no longer need `core/data`. `swiatynia_city.path.crosscheck`, `swiatynia_city.world.crosscheck`, `tablica3.crosscheck`, the 50-test Release Unit suite, and the 474-frame exact P2 capture/baseline repeat check pass. `verify_production.ps1 -SkipHardwareRuns` passes the PE/link/import closure; inventory remains 141 targets, 737 target-source entries, and 119 tests. |
| [x] D04c | Move `p5_world.inc`, `p5_trasa.inc`, `water.p5.inc`, and `p5_tablica3.asm` into `demo/voodka/scenes/p5/`; move the test-only `p5world_test.asm` from `core/engine` into `tools/validate/`. Retarget `parts/p5.asm` and the P5 world/table checks; keep it as the legacy scene entry glue for this slice. | D01, D04a | No P5 world/camera/water/drop-table input listed above remains under `port/core/parts` or `port/core/engine`. CMake declares nested dependencies from `parts/p5.asm` to all four P5 inputs and from `tools/validate/p5world_test.asm` to `p5_world.inc`; the validation world target consumes Demo P2/P5 include roots and no longer consumes `core/parts`. `vr_world_loop.crosscheck`, `tablica3.crosscheck`, `render.enhanced_p5_scene`, `render.enhanced_p5_exit`, the 50-test Release Unit suite, and repeated 222-frame exact P5 capture/baseline checks pass. `water_ripple_step.inc` remains shared Engine code, and P7 water tests remain unchanged. |
| [x] D05a | Move `platform/p4_raster.asm` and its C++ parity model into `demo/voodka/scenes/p4/`; keep NASM in the exact Demo archive, the C++ model behind the reference exact callback, and the dual-implementation probe in Toolset validation. Retarget CMake inputs/includes/dependencies without changing exported symbols or the 64-byte draw ABI. | A02, A03, C01c, D03c | No P4 raster implementation/model remains under `platform/`; the exact export and argument offsets are unchanged. The Release `Area All` build and all 50 Unit tests pass, including `processorek_nevosolek.raster`; `render.assembly_p4_scene` passes; `p4_production_frame_parity.py` matched all six indexed-frame-plus-palette checkpoints against the reference across a 2,587-present production trace; and `verify_production.ps1 -SkipHardwareRuns` passes. |
| [x] D05b | Move `scene_pass_plan.h/.cpp`, `scene_mesh_plan.cpp`, `projected_scene_profile.cpp`, and `scene_indexed_compatibility_profile.cpp` into `demo/voodka/reference/`; move `p4_mesh_plan.inc` and `p8_mesh_plan.inc` beside their scenes under `demo/voodka/scenes/p4/` and `p8/`. Retarget Demo.Reference and Toolset sources, include roots, and nested-source dependencies. Keep complete translation units together because their immutable tables span all relevant scene IDs; do not split profile records by scene. | D03a, D03c | Demo.Reference remains the sole product owner of the moved C++ policy tables; Engine targets do not compile/link them; exact NASM P4/P8 mesh records remain in Demo and byte-identical; no listed source remains under `platform/` or `core/parts`. Release `Area All` builds and all 50 Unit tests pass; `renderer_contract.pass_plan`, `.mesh_plan`, `.compatibility_profile`, all eight enhanced-scene smokes, `abi.asm_symbols`, and `render.assembly_p4_scene` pass. `p4_production_frame_parity.py` matches all six indexed-frame-plus-palette checkpoints against the reference across a 2,587-present production trace; `verify_production.ps1 -SkipHardwareRuns` passes; inventory reports 141 targets, 737 target-source entries, and 119 tests. |
| [x] D06a | Move `p6.asm` and `p6_tablica3.asm` into `demo/voodka/scenes/p6/`; retarget the Demo source list, include roots, nested dependency, and table/provenance checks. Keep the P6 arithmetic, palette gates, frame order, and generic compatibility adapters unchanged. | A03, C03, D01 | Neither P6 implementation nor table remains under `core/parts`; exact Demo links the relocated scene once; `tablica3.crosscheck`, `render.enhanced_p6_scene`, and `renderer_contract_baseline.integrity` pass. A production `--part 6 --record` run completed with 482 VPMD v2 presents; full 64,768-byte indexed-frame-plus-palette records matched the checked-in `p6_entry`, `p6_fade_mid`, and `p6_exit` anchors. Release `Area All` and all 50 Unit tests pass; `verify_production.ps1 -SkipHardwareRuns` passes; inventory remains 141 targets, 737 target-source entries, and 119 tests. |
| [x] D06b | Move definitions of `_obrazek`, `_bufor1`, `_bufor2`, and `nPage` from P7 into `demo/voodka/scenes/shared_water/water_state.asm`; make P2/P5/P7 explicit importers and include the new provider in the Demo target. Keep per-scene allocation and initialization in each scene. | D04b, D04c, D06a | Exactly one Demo provider defines the four shared offsets, no P2/P5 source relies on P7 as their provider, and P7-only state remains local. Release Unit (50/50), `abi.asm_symbols`, `renderer.water_ripple_step`, `tablica3.crosscheck`, and P2/P5/P7 enhanced scene smokes pass. `filter_capture.ps1 -Repetitions 2` verifies P2's 474-frame and P5's 222-frame exact captures against checked-in frame/palette/timeline baselines with deterministic repeated VBL/ModPos metadata. Standalone P7 completed 1,800 presents through ModPos `0x203E`, with monotone VBL/ModPos and an exact `p7_entry` frame+palette match; later P7 phase anchors remain a full-sequence G05 check because P2 advances the shared `nPage` before P7. `verify_production.ps1 -SkipHardwareRuns` passes; inventory is 141 targets, 738 target-source entries, and 119 CTests. |
| [x] D06c | Move `p7.asm`, `p7_mix.asm`, `p7_tablica3.asm`, and the P7-only `water.inc` into `demo/voodka/scenes/p7/`; move P6/P7 worker scratch-tail offsets from Engine's `render_state.inc` into the Demo render contract; move the mixer declarations to `p7_mix.h`, remove P7 state/branches and mixer APIs from Engine, and dispatch through generic selected-backend state. Keep shared `water_ripple_step.inc` in Engine and retain all palette/frame/present call order. | D06b, D03a-D03c | No P6/P7 implementation/state/API or scene-local scratch offsets remain under Engine or legacy `core/parts`/`core/inc`; generic Engine SIMD code and `cpu_renderer.h` have no P7 references; the C/NASM layout manifest verifies unchanged effect and P6/P7 scratch offsets; `cpu_renderer.crosscheck`, `renderer.water_ripple_step`, `tablica3.crosscheck`, `renderer_contract_baseline.integrity`, `abi.asm_symbols`, and enhanced P2/P5/P6/P7 scene smokes pass. Exact P6 entry/fade/exit frame+palette anchors match; the exact full sequence exits at P8, and all 1,747 production P7 frame+palette records match byte-for-byte in order against the captured-timeline reference replay after excluding its verified preceding P6 handoff frame. VBL matches on all 1,747 pairs; ModPos matches on 1,561, with the remaining sidecar values reflecting the documented last-requested-versus-progress sampling boundary. Release Area All builds, all 50 Unit tests pass, the relevant Integration suite and `verify_production.ps1 -SkipHardwareRuns` pass; regenerated inventory has no stale source owner. |
| [x] D07 | Generate named Demo asset constants from canonical VODKA.TXT while preserving numeric indices, original manifest spelling, and packer behavior. Emit the NASM include under the build tree and make every Demo assembly consumer depend on it. | A04, B02, C06 | Configure-time generation verifies the locked normalized manifest identity, 76 ordered rows, unique case-insensitive paths/symbols, and all source files before `vodka_pack` can run; it emits 76 IDs from the sole canonical manifest. `vodka.asset_ids` checks every generated name/index and rejects reordered, duplicate, missing-row, and missing-file fixtures without leaving outputs; it also rejects numeric Demo lookup call sites. All direct Demo archive lookups use the generated IDs, including the P2 wall-object range. The 58 direct lookup call tokens in the eight changed scene sources were cross-checked against their pre-D07 numeric arguments; every generated symbol resolves to the same zero-based index. The archive SHA-256 and `vodka.golden_hash` remain unchanged; Release Area All, all 51 Unit tests, all eight enhanced scene smokes, exact P4/production-entry checks, and production closure verification pass. A complete exact run exited 0 after 17,607 presentation records, crossed all eight scene thresholds, and reached terminal audio ModPos `0x2803` at 251.2 seconds; raw/VPMD counts agree, 21 of 44 checked-in full-frame+palette anchors match, and the P8 `0x2705`, `0x2708`, and exit fixtures match byte-for-byte. |
| [x] D08a | Move EOS service-ID definitions, convenience macros, and register-to-provider dispatch from `core/eos_replace` into `demo/voodka/compatibility`. Move the EOS-dependent `prep_sort` allocation/setup wrapper out of `engine.asm`, keeping radix-sort state/algorithm in the existing implementation and sharing bucket geometry through an Engine contract include. Retain all legacy symbols, service numbers, and register/result behavior. | A05, C01c-C05 | EOS definitions/dispatcher and selector capacity live under `demo/voodka/compatibility`; the sorter source/test shim no longer imports EOS definitions or `eos_dispatch`. `prep_sort` remains one exported Demo compatibility symbol with unchanged scene callers and 16 × 1,200-dword allocation geometry from `sort_contract.inc`. Release Area All built with vendored NASM; all 51 Unit tests passed. The seven focused ABI symbol, timer, bridge service/timing, P1 audio-scene, exact P4-scene, and production-entry checks passed; `render.assembly_p4_fullframe` passed indexed-frame/palette parity. `verify_production.ps1 -SkipHardwareRuns` passed with only the expected Win32/D3D11/COM import surface. Inventory is 141 targets, 739 source entries, and 120 CTests. `Code32_addr` remains for D08b1. |
| [x] D08b1 | Establish the Demo legacy-memory contract for `Code32_addr`, the `0x10000` backbuffer and `0x20000` framebuffer overlays, and their borrowed pointer/offset adapters. Move the `Code32_addr` definition out of `eos_dispatch.asm` into a dedicated Demo compatibility owner; move offset values out of `platform_abi.h` and duplicated bridge/provider literals into paired Demo-owned C/NASM contract files. Preserve all current offset-based scene call sites and ABI symbols in this slice. | D08a, C02, C03 | `arena_contract.asm` is the only production object defining `Code32_addr` in `voodka_demo_voodka.lib`; isolated engine and renderer test shims retain test-local definitions. `demo.memory_contract` checks the paired C++/NASM values and their locked `0x10000`/`0x20000` values. `platform_abi.h` and shared Engine headers contain no Demo overlay offsets; exact and reference adapters return the same offsets and pointers. Release Area All built with vendored NASM; all 52 Unit tests passed. The five focused D3D dispatch, exact P1, P4 scene, P4 indexed-frame/palette, and production-entry checks passed; `verify_production.ps1 -SkipHardwareRuns` passed with the expected Win32/D3D11/COM import surface. `dumpbin /symbols` confirmed one production definition. The regenerated inventory records 142 targets, 742 target-source entries, and 121 CTests. |
| [ ] D08b2 | Make the C++ reference presentation coordinator consume the frame pointer/view supplied by the Demo compatibility bridge. Remove `arena() + framebufferOffset` lookups from `d3d11_present.cpp` and pass the borrowed indexed view through the existing versioned Engine presenter; supply the same Demo pointer to self-test and readback paths. Preserve palette conversion, capture bytes, enhanced-route selection, and present ordering. | D08b1, C03 | Presenter and diagnostics sources contain no Demo overlay constants or arena-offset lookup; the C++ and NASM Engine presenters consume only the supplied view; `vk_present_frame` and readback order remain unchanged. D3D11 probe/readback tests, `renderer_contract_baseline.integrity`, `render.assembly_p4_fullframe`, exact P1/P4 checks, and production closure pass. |
| [ ] D08b3 | Replace the hard-coded `0x40000` arena cursor start with an explicit reserved-prefix parameter supplied by each composition root. Exact and reference VOODKA roots pass the Demo compatibility prefix; VIRTUAL passes zero. Update C++, NASM, and C ABI init signatures and keep the exact archive allocation after the reserved range. | D08b1, C02 | No arena provider hard-codes the Demo prefix; exact/reference first allocations remain at or beyond `0x40000`, VIRTUAL can allocate from offset zero, invalid/out-of-range prefixes fail before startup, and repeated initialization retains its documented behavior. `win32.arena_service`, `win32.app_host`, startup ABI, `virtual.load`, `virtual.world_golden`, exact scene, and production-closure checks pass. |
| [ ] D08c | Move legacy offset allocation, selector, file, palette/present, timing/ModPos, and audio C declarations/adapters from the shared ABI/bridge into a Demo.Compatibility header and provider. Keep the Engine C ABI limited to host, arena, timer, and versioned indexed-render contracts; leave audio-provider contracts for E03. Retain exported legacy symbols for existing Demo callers. | D08a, D08b1, D08b2, D08b3, C01c-C05 | Engine headers declare no EOS service IDs, Demo offsets, or legacy EOS adapters; only Demo compatibility consumers include the legacy header. C and NASM ABI probes, `bridge.services`, `bridge.file`, `bridge.timing_audio`, audio lifecycle/sync/seek checks, exact P1-P8 smokes, and production closure pass with unchanged service symbols and present order. |
| [ ] D09 | Keep enhanced profiles/render policy and libxmp under Demo.Reference; share only scene code/contracts already shared. | A03, B04b3, C03, C05, D03a-D03c, D05 | Reference CLI/scene baselines remain; VOODKA link map excludes enhanced objects and libxmp playback library. |

### E. Engine extraction and reuse

| ID | Action | Depends | Acceptance and validation |
| --- | --- | --- | --- |
| [ ] E01 | Move verified arena allocator/provider into Engine.Memory without changing Demo offset adapter. | C02, D08b1, D08b3 | Memory selftests cover bounds/alignment/failure; reserved-prefix input remains a composition-root concern; existing users/frame checkpoints unchanged. |
| [ ] E02 | Extract non-mutating V3D/V3M views and the bounded XZ codec into Engine.Assets; keep VODKA/VPK1 routing and runtime-object materialization in Demo.Content/Compatibility; keep WORLD archive handling in Toolset/VIRTUAL. | C06, D07 | Engine calls use borrowed pointer/length spans, validate arithmetic/ranges/topology, and have no manifest, path, selector, scene, or runtime-global dependency. Add malformed/truncated V3D/V3M and compressed-range fixtures before moving; valid exact `vk_load_object` output, asset/payload identities, `loader.crosscheck`, `v3d.crosscheck`, `v3d.viewer_parse`, `virtual.load`, and `virtual.world_golden` remain unchanged. |
| [ ] E03a | Give Engine.Audio a bounded immutable module view and explicit supported configuration; remove direct embedded-payload references from Engine code while Demo supplies the module bytes. | C05, C06, A04 | Engine init validates null/length/capacity/profile and returns typed failure; no Engine object imports Demo embedded symbols or paths; canonical module bytes/hash and existing MOD parser/trace/PCM tests remain unchanged. |
| [ ] E03b | Split the production WASAPI ring worker from `audio_thread_probe.asm` validation entrypoints, report layouts, and diagnostic-only state. | C05, C07, A06 | Engine.Platform.Win32 contains only production worker services; all worker probe modes and reports link from Toolset validation sources; production PE/object closure contains no probe entrypoint or Toolset report symbol; current WASAPI PCM-prefix/publication tests pass. |
| [ ] E03c | Move audio runtime lifecycle, pause/seek orchestration, transport queries, and worker coordination from Demo into Engine.Audio, retaining EOS/legacy adapters in Demo. | C05, C07, D08c, E03a, E03b | Engine owns init/rollback/play/stop/pause/resume/seek/shutdown state; seek returns an explicit transaction status plus reached ModPos and treats zero as valid; adapters preserve existing scene-call behavior. Controller, lifecycle, sync, seek, live-ring and teardown tests pass. |
| [ ] E03d | Compose exact and reference audio backends against the Engine contract; keep libxmp and its oracle/reference behavior in Demo.Reference/Toolset. | D09, E03a, E03b, E03c | Shipped VOODKA links no libxmp/reference/probe objects; VOODKA_REFERENCE retains its selected backend and CLI behavior; oracle/MOD/live/WASAPI tests and full-scene audio/timeline traces match A03. |
| [ ] E04 | Move indexed surface/D3D11 presenter into Engine.Render/Engine.Platform.Win32; scene policy remains Demo-owned. | C03, D03a-D03c, D04-D06, D08b1, D08b2 | Presenter consumes a borrowed Engine render-target view; scene policy and surface allocation remain Demo-owned. P1-P8 frames/palettes and renderer_contract_baseline.integrity pass; scaling/bars remain exact. |
| [ ] E05 | Move math/geometry kernels into Engine.Core only with scene-neutral contracts and independent parity models. | A02, A03, D04, D05 | Each kernel has two real consumers or an Engine contract and independent test; outputs match; rejected candidates stay Demo-owned. |
| [ ] E06 | Reconcile shared ABI include/header locations after groups stabilize; remove duplicate definitions only when automated offset checks cover all consumers. | C01c, B04b3, D03a-D03c, E01-E05, E07-E09c | No boundary has competing definitions; ABI probes/link checks pass; private test reports stay private. |
| [ ] E07 | Move the QPC epoch, 70 Hz pacing, and absolute frame counter into Engine.Platform.Win32 after the Engine window/input/cancel/pause services exist. Return cancellation status instead of calling Demo shutdown; keep EOS delta conversion, progress, diagnostics, and reference timeline-fast policy in Demo at the existing pacing boundary. | C04, C07, D08c, D09, E03a-E03d, E09a-E09b | Engine.Win32 imports no Demo symbols; `vk_timer_*` units and absolute progression remain unchanged; the Demo adapter handles cancellation and preserves progress/diagnostic call order; reference timeline-fast replay stays unpaced; first/stall/pause deltas and all EOS wait sites match baseline; `timer.asm_probe`, `bridge.timing_audio`, exact/reference timing parity, and recorded scene/timeline parity pass. |
| [ ] E08a | Move exact/reference progress-title presentation behind a generic Engine.Platform.Win32 window-title service; keep scene/effect formatting and title contents in Demo.Timeline. | C01c, C07, D02 | Demo timeline sources contain no direct `SetWindowText*` imports; debug and production title modes preserve their current text and startup/update order; title ABI uses an opaque borrowed window handle and no Demo scene types; exact/reference title probes and production closure checks pass. |
| [ ] E08b | Move the exact timeline byte-file sink to Engine.Platform.Win32 behind an explicit open/write/flush/close contract; keep trace formatting, path policy, and replay interpretation in Demo.Timeline. | C01c, C07, D02 | Demo code contains no direct `CreateFileA`/`WriteFile`/flush/close imports; Engine owns file handles and partial-failure cleanup; header/row bytes, write order, flush/close order, and `--timeline` behavior match the baseline; `win32.timeline_sink`, exact trace parity, ABI audit, and production closure checks pass. |
| [ ] E09a | Move reusable Win32 window creation/destruction and message dispatch from exact adapters and reference host code into Engine.Platform.Win32; pass an opaque window handle and close/failure events to product roots. | C01c, C07, D08c | Engine owns the HWND lifecycle and WndProc/message-pump ABI without importing Demo; exact and reference roots retain their CLI/title/mode policy; startup failure, close, Escape, and shutdown order match `win32.app_host`, `win32.app_modes`, `win32.input_abi`, and production-entry checks. |
| [ ] E09b | Move keyboard sampling, input-worker lifecycle, pause/resume and quit/cancel state transitions behind Engine.Platform.Win32 services; leave EOS mapping and Demo response policy in Demo adapters. | C01c, C04, C07, D08c, E09a | No Demo provider imports `GetAsyncKeyState` or owns a Win32 input thread; key edge/held/focus/close/pause/cancel behavior matches existing probes; Engine returns state/status and never calls Demo shutdown; timer and audio pause/sync probes pass. |
| [ ] E09c | Move generic Win32 log-file and crash-report sinks into Engine.Platform.Win32 while keeping Demo log formatting, scene context, and error policy in Demo. | C01c, C07, D08c | Engine owns handles, partial-write/error cleanup, flush/close lifetime and crash sink; formatted log bytes/order and crash behavior match current baselines; Demo has no direct Win32 log-file imports; log/shutdown/production-closure checks pass. |

### F. Toolset isolation

| ID | Action | Depends | Acceptance and validation |
| --- | --- | --- | --- |
| [ ] F01 | Make vodka_pack consume canonical manifest and explicit source/output arguments; archive output is build-tree only. | A04, B02, B08, B10, D07 | vodka.golden_hash and embedded.payload identities match; no source output; packer does not link runtime modules. |
| [ ] F02 | Isolate compression, world_pack, sine/table/palette/V3D/shader generators and converters as executables with declared artifact contracts. | B02, B08, B10, C06 | Each consumer requests only its generator; outputs deterministic or documented; world golden and tracked sine baseline match. |
| [ ] F03 | Put VIRTUAL and asset_viewer under Toolset targets; preserve VIRTUAL's Engine loader dependency and the independent viewer parser. | C06, E02 | Inventory remains 27 models; virtual.load/world golden/v3d.viewer_parse pass; neither viewer is a VOODKA dependency. |
| [ ] F04 | Partition validation target includes/links so only named probes consume private seams; fixtures stay read-only. | A06, B03, B09, C01c, E03b | VOODKA/Engine do not include tools/validate; each probe has declared links; audio worker report/test APIs are absent from production; tests do not modify protected source/captures/release data. |
| [ ] F05 | Retarget build verification/release scripts; keep package self-contained. | B07, B08, F01, F02 | CI still performs Release Unit, verify_production.ps1 -SkipHardwareRuns and package_release.ps1; file/hash set and packaged P4 smoke unchanged. |
| [ ] F06 | Keep benchmarks/diagnostics optional; reports include host/config, warmup, paired samples, uncertainty, renderer/audio mode and output parity. | A06, B09, F04 | Not part of default production/Unit/Integration; synthetic results do not qualify defaults without correctness/host evidence. |

### G. Integration, movement, and qualification

| ID | Action | Depends | Acceptance and validation |
| --- | --- | --- | --- |
| [ ] G01 | Move Engine sources only after B04b/E ownership is accepted; move one group per change and separate behavior edits. | B04b3, E01-E09c | Old/new path, owner, includes and symbol impact recorded; path-only diff; clean build resolves generated includes. |
| [ ] G02 | Move Demo/data and Toolset/fixtures by accepted owner maps; leave original/release/mirror trees untouched. | D01-D09, F01-F04, G01 | Protected tree hashes unchanged; target membership and asset/data identities match baseline. |
| [ ] G03 | Update build/developer/release docs and docs index to actual names, prerequisites, build areas and Windows x64 support. | B01-B09, F01-F06, G01-G02 | Fresh-checkout instructions work from declared inputs; no stale paths/targets or portability claims. |
| [ ] G04 | Run deterministic unit and data/ABI/parser/render/audio regressions after relevant extraction. | C01a-C07, D01-D09, E01-E09c, F01-F04 | Release Unit and applicable Integration commands pass; skips name missing interpreter/device/input; hashes/traces attached. |
| [ ] G05 | Run exact eight-scene playback with audio on supported Windows x64 D3D11/WASAPI; record frames, palette, VBL and ModPos. | A03, G04 | All scenes/transitions finish with expected exit/final ModPos; checkpoints, presentation order, timing and underrun/teardown meet baseline. |
| [ ] G06 | Run static production verification and release package validation from a clean checkout/build tree. | B00, B04a-B04c, B06-B09, F05, G03-G05 | verify_production.ps1 -SkipHardwareRuns passes closure checks; package runs without checkout paths and excludes Toolset/reference/test objects. |
| [ ] G07 | Reconcile known differences and close architecture gates with evidence references. | G04-G06 | Exact/reference differences and unsupported DOS/hardware claims explicit; each gate has evidence or is labeled open qualification. |

## Parallel execution plan and critical path

### Work that can proceed in parallel

After A01-A06 establish the shared baseline, these lanes can proceed concurrently:

- **Build/configuration:** B00, B04a, B02/B03/B07/B08/B09/B10/B11, with one CMake integration owner resolving target/option conflicts. B04b1 waits for C01c's service contracts; B01 waits for B04b3; B10 and B11 wait for output isolation in B08.
- **Audio/timing:** A05 and C04-C05 define the contract; C07 and E03a-E03d then execute in dependency order, with probe partitioning coordinated with F04.
- **Renderer/scene ownership:** A03, D01-D06, and E04-E05; one owner controls render_state.h/.inc and renderer ABI.
- **Assets/tooling:** A04, B08, C06, D07, F01-F03; source manifest order cannot change.
- **Validation/release:** A06 and F04-F06; retarget after target names settle.

After B04a, disjoint service groups may be assigned in parallel if each has one owner and no shared-header edit. C01a, C01b1-C01b3, and C01c are serialized because they establish, migrate, and audit one shared symbol contract; B04b1 waits for C01c because current platform files mix Engine services with Demo adapters. B04b1-B04b3 are ordered: shared NASM ownership first, reference-library composition second, final graph/inventory audit third. VIRTUAL source ownership stays in B04c because it is a separate viewer product. D03a-D03c serialize changes to the mixed render-state contract; D03b and D03c may not be merged until their separate ABI/layout checks pass. D08a precedes D08b1; D08b2 and D08b3 may run in parallel after D08b1 because reference presentation and arena startup use separate files and interfaces. D08c waits for all D08b slices before moving the remaining public compatibility declarations/providers. E09a precedes E09b; E09c may proceed independently after C07/D08c. Root CMake, entry ABI, render_state layouts, EOS dispatch and audio snapshot changes remain serialized through the responsible integrator.

### Critical path

A01/A02/A03/A05 -> B00 -> B04a -> C01a -> C01b1 -> C01b2 -> C01b3 -> C01c -> B04b1 -> B04b2 -> B04b3 -> B01 -> B02/B03/B07/B09; B04b3 -> B04c. C01c -> C02 -> C03 -> C04 -> C05 -> C06 -> C07 -> D01/D02 -> D03a -> D03b -> D03c -> D04a -> D04b/D04c; D03a/D03c -> D05; D03a-D03c/D04a-D04c/D05-D06 -> E04/E05. D07/D09 follow their listed prerequisites; D08a -> D08b1 -> (D08b2 || D08b3) -> D08c. E01 depends on D08b1/D08b3; E04 depends on D08b1/D08b2. E03a/E03b -> E03c -> E03d; D02 -> E08a/E08b; D08c -> E09a -> E09b; D08c -> E09c; E03a-E03d/E09a-E09b -> E07. E01-E05/E07-E09c -> E06 -> G01; all remaining E tasks -> G01; D01-D09/F01-F04/G01 -> G02-G07.

The independent build-artifact lane is A04/B02 -> B08 -> B10 -> F01/F02, with B08 -> B11 for Debug compiler-option compatibility.

Asset packaging (A04/B08/D07/F01/F02) can run alongside Engine contract/render work after manifest baseline. B08 isolates outputs across independent build trees, and B10 makes manifest inputs explicit. B11 closes the default Debug compiler-options gap without changing other targets' diagnostics. Viewers/parser work can run alongside runtime work after C06. Release qualification cannot close before exact playback and production closure checks.

### Milestones

| Milestone | Exit evidence |
| --- | --- |
| M0 - Baseline pinned | A01-A06 complete; protected hashes, per-scene evidence and timing contract recorded. |
| M1 - Build graph separated | Engine, Demo, Toolset and reference targets independently selectable; no source moves/output changes required. |
| M2 - Acyclic service boundary | Product callback and true ABI contracts exist; no Engine-to-Demo/runtime-to-Toolset dependency. |
| M3 - Ownership corrected | Profiles/content are Demo-owned; Engine contracts are scene-neutral; asset identities preserved. |
| M4 - Toolset isolated | Generators conditional, outputs in build trees, viewers/tests explicit. |
| M5 - Qualified migration | Deterministic suites, exact playback, production verification and package checks pass. |

## Acceptance gates

A gate closes only with linked evidence, not successful compilation alone.

| Gate | Required evidence |
| --- | --- |
| GATE-1 Build-area independence | Engine-only configure/build needs no Demo files, Python, packers or Toolset executables. Toolset CLI builds without a running product. Exact Demo requests only declared generators. Current support boundary is Windows x64. |
| GATE-2 Acyclic ownership | Target/source graph is a DAG; Engine imports no Demo symbol; Demo policy is absent from generic Engine contracts; product roots bind the callback. |
| GATE-3 Production closure | VOODKA is exact NASM plus minimal no-CRT XZ decoder; no C++ runtime, CRT, libxmp, enhanced renderer, viewer, benchmark or test object. |
| GATE-4 ABI/lifecycle | Each cross-language call has checked args/layout/stack/registers/failure path/owner/rollback/shutdown. |
| GATE-5 Source/assets | Canonical TASM, mirror and release copies unchanged. VODKA.TXT order, numeric indices, archive/payload hashes, music identity and WORLD golden accounted for. |
| GATE-6 Exact visual behavior | All scenes/boundaries preserve pixels, palette, overlays, conversion, present order, scaling, bars and P8 outro at approved checkpoints. |
| GATE-7 Timing/audio | wait_vbl delta, frame progression, pause/seek, ModPos, scene boundaries and frame recording match. Published marker is not mislabeled audible; endpoint measurement separate. |
| GATE-8 Tool/test integrity | Existing labels/test intent preserved; generated artifacts deterministic; skips explicit; Toolset absent from runtime closure. |
| GATE-9 Release | Clean supported build produces self-contained package with toolchain/hashes, works without checkout paths and passes current package smoke. |

## Risks and rollback

| Risk | Effect | Mitigation and rollback |
| --- | --- | --- |
| Move platform bridge objects before their ABI and ownership are explicit | Static archive cycles, missing providers, hidden Engine-to-Demo references, or duplicated product services. | B04a split only the nine audited provider objects. Complete C01 and B04b1-B04b3 with the object report before moving bridge sources; keep composition at the product root and split only after the service contract is explicit. |
| Assign render records by historical path instead of actual consumers | Scene IDs/thresholds become generic or Engine gains a Demo include dependency, risking exact parity and independent Engine builds. | D03a-D03c use configured target ownership and the D01 catalog; keep generic frame/view schemas in Engine with an opaque scene label. Roll back each contract move if the Engine target graph acquires a Demo dependency or layout evidence differs. |
| Add a new lifecycle framework for all scenes | Assembly gains state machines, duplicate wrappers and timing risk. | Keep P1-P8 entries; use one app callback and declarative catalog; no per-scene virtual classes. |
| Reorder teardown while extracting lifecycle providers | A worker can outlive its PCM/module storage, a callback can race global teardown, or a second shutdown can release stale resources. | C07 records root/provider ownership and the tested stop/join order. Preserve the one-shot root, main-thread teardown and exact/reference close probes; change one provider/order at a time and roll back the full slice on failure. |
| Change ModPos to endpoint time | Scene transitions shift relative to original render scheduling. | Preserve published marker; collect endpoint data separately; reject trace changes without explicit fidelity decision. |
| Move audio while Engine reads the embedded asset or includes probe report APIs | Engine remains Demo-coupled or shipped products retain test-only seams. | E03a removes direct payload imports; E03b splits production worker from probes and checks PE/object closure before moving lifecycle code. |
| Preserve the legacy seek result as the Engine contract | A failed seek can look like valid ModPos zero, and a post-commit failure can look uncommitted. | E03c returns transaction status separately from reached ModPos; keep legacy mapping only in Demo adapters and test committed-paused outcomes explicitly. |
| Keep source-tree generator writes | Builds dirty tracked sine table or share ignored outputs/configurations. | B08 moves outputs to configuration-specific binary dirs. Keep ignored artifacts until hashes compare; do not delete user outputs. |
| Rebuild asset IDs from a second manifest | Numeric indices point at wrong assets. | VODKA.TXT remains sole editable ordering; named generator and byte golden block reorder. |
| Treat VOODKA_REFERENCE as independent | Shared scene defect appears to pass both products. | Label shared-core tests; use captures/models/independent parser for independent evidence. |
| Combine logic cleanup and path moves | Regressions are difficult to isolate/rollback. | One owner/source group per change: target regroup, then path-only move, then optional behavior change. Revert only failing slice. |
| Mistake hosted CI for desktop/media qualification | D3D/WASAPI or visuals remain unverified. | Separate static/package checks from supported-desktop full playback; record machine, driver, mode and audio result. |
| Expand abstraction without a second backend | More interfaces than portability benefit. | Limit to actual ABI/service ownership. Add another platform only under a separate support objective. |

Preserve the last passing release artifact and baseline evidence for every slice. Roll back a failing target/path change by reverting that bounded slice; do not add runtime old/new switches. Keep old compatibility symbols until callers/tests use the declared boundary, then remove them in a separate change. Never overwrite/delete existing ignored generated files without comparison and an explicit migration step.

## Validation commands and evidence interpretation

These are the validation commands used during migration. On 2026-11-23, the full Release build and 119-test CTest matrix completed with 118 passed, 0 failed, and one expected skip (`pal.repro`, because archival OMF inputs are absent). Desktop/D3D11/WASAPI results are host-specific and do not establish physical-hardware qualification.

- Unit suite: <code>port/build.ps1 -Config Release -Test -TestSuite Unit</code>.
- Integration suite: <code>port/build.ps1 -Config Release -Test -TestSuite Integration</code>.
- Full local matrix, including unlabelled tests: <code>port/build.ps1 -Config Release -Test -TestSuite All</code>.
- Production static verification: <code>port/verify_production.ps1 -Config Release -SkipHardwareRuns</code>. This does not prove full desktop playback/audio.
- Release packaging: <code>port/package_release.ps1</code> through the existing workflow with its current configuration/package arguments.
- Full exact playback: run VOODKA with frame recording on supported Windows x64 D3D11/WASAPI desktop; inspect all scene/frame/palette and VPMD metadata against A03.
- Asset checks to retain include vodka.golden_hash, embedded.payload, virtual.world_golden, v3d.crosscheck, v3d.viewer_parse, jjdj.repro and protected tree hash report.
- Renderer checks include renderer_contract_baseline.integrity, existing per-scene integrations, water/raster tests and packaged P4 smoke.
- Audio checks include oracle, MOD, live tracker/ring, WASAPI, controller, lifecycle, sync and seek tests. A test proves only its covered behavior, not audible endpoint equivalence.
- Preserve labels from port/CMakeLists.txt: unit, integration, requires-desktop, requires-d3d11, requires-wasapi and performance. All must include unlabelled tests.

### Evidence classes and current gates

| Evidence class | Current gate and representative evidence | What it establishes / limit |
| --- | --- | --- |
| Unit | `port/build.ps1 -Config Release -Test -TestSuite Unit`; CTest `unit` label (48 registered in the baseline). | Deterministic component contracts with fakes or fixtures. It does not establish desktop, driver, audible output, or whole-demo behavior. |
| Integration | `port/build.ps1 -Config Release -Test -TestSuite Integration`; CTest `integration` label (68 registered in the baseline). | Cross-component and real-host paths. Capability labels identify tests requiring a desktop, D3D11, or WASAPI endpoint. |
| Unlabelled/all | `-TestSuite All` also runs the unlabelled `presentation.layout` check. | Keep unlabelled tests visible in All; do not silently drop or relabel them as unit/integration. |
| Parity/data identity | `engine.crosscheck`, `txtr.crosscheck`, `v3d.crosscheck`, `vodka.golden_hash`, `virtual.world_golden`, `pal.integrity`, `jjdj.repro`, and the renderer contract fixtures. | Byte/model comparisons and provenance checks. Tests using the shared NASM scene core are not independent whole-scene oracles; the checked-in P8 fixtures are checkpoint evidence only. |
| Desktop | `requires-desktop` integration tests, including `render.assembly_p4_scene` and full playback. | Exercises a real HWND/message pump. A hidden-window launch is not equivalent; the production verifier now launches the GUI visibly after the hidden P4 smoke reproduced an access violation. |
| D3D11 | `requires-d3d11` integration tests and production scene captures. | Exercises the active Windows D3D11 path, presentation and readback. It does not establish output parity for every frame without a comparison fixture. |
| WASAPI | `requires-wasapi` probes and `audio.live_wasapi_*` tests. | Exercises the current render endpoint and buffer publication. Published ModPos is before `ReleaseBuffer`; it is not endpoint-consumed or audible time. |
| Performance | Opt-in `VOODKA_REGISTER_PERFORMANCE_TESTS` / CTest `performance`, plus the dedicated benchmark scripts. | Host/configuration-specific measurement only. It is not part of default Unit/Integration acceptance and does not justify a default change without parity and repeatability evidence. |
| Production static | `port/verify_production.ps1 -Config Release -SkipHardwareRuns`. | Checks PE, imports, embedded payload and production source/link closure without claiming live graphics/audio playback. |
| Release package | `port/package_release.ps1` and the package verification workflow. | Checks executable-only package contents, archive identity and configured smoke. Hosted `-SkipHardwareSmoke` does not qualify a live packaged session. |
| Full playback | `port/verify_production.ps1 -Config Release -RunTests -TestSuite Integration -FullRun`. | Supervised process exit, monotone timeline and terminal ModPos on this supported desktop. It does not prove original physical DOS hardware compatibility or endpoint-audible synchronization. |
| DOS hardware | External TASM/TLINK/EOS inputs and a compatible emulator/physical target. | Not available in the ordinary native build. No Windows build, unit test, or DOSBox capture is physical-hardware qualification. |

## Source map and related references

- [Whole-repository assessment](ARCHITECTURE_ASSESSMENT.md)
- [Original DOS entry and parts](../demoscene-absence-voodka-master/CODE/)
- [Root build, generated outputs and test registration](../port/CMakeLists.txt)
- [NASM source membership](../port/core/CMakeLists.txt)
- [Production, reference and VIRTUAL targets](../port/platform/CMakeLists.txt)
- [Current Demo entry callback](../port/platform/demo_entry.h)
- [Assembly boot and P1-P8 dispatch](../port/core/eos_replace/boot.asm)
- [Generic Engine render contract](../port/core/engine/render_state.h) and [NASM layout](../port/core/engine/render_state.inc)
- [Demo scene render contract](../port/demo/voodka/render/demo_render_contract.h) and [NASM layout](../port/demo/voodka/render/demo_render_contract.inc)
- [Platform bridge](../port/platform/bridge.cpp), [QPC/retrace timer](../port/platform/timer.cpp), [Demo timeline recording](../port/demo/voodka/timeline/timeline.cpp)
- [WASAPI worker/published marker](../port/core/eos_replace/audio_thread_probe.asm)
- [P2/P5 shared loop](../port/demo/voodka/scenes/shared_vr/p2loop.asm) and [draw path](../port/demo/voodka/scenes/shared_vr/p2draw.asm)
- [Scene plan/profile sources](../port/demo/voodka/reference/scene_pass_plan.cpp), [projected profiles](../port/demo/voodka/reference/projected_scene_profile.cpp), and [P4 raster](../port/demo/voodka/scenes/p4/p4_raster.asm)
- [Asset formats](ASSET_FORMATS.md), [asset manifest/index](ASSETS.md), [build validation](BUILDING.md), [porting invariants](PORTING_NOTES.md), [known differences](KNOWN_DIFFERENCES.md)
- [Asset baseline](ENGINE_DEMO_TOOLSET_ASSET_BASELINE.md) and [exact runtime baseline](ENGINE_DEMO_TOOLSET_RUNTIME_BASELINE.md)

## Execution status

- **D08a complete:** EOS IDs, macros, selector capacity, and the register dispatcher now belong to `port/demo/voodka/compatibility`. The sorter implementation and isolated engine test no longer consume EOS definitions or `eos_dispatch`; the Demo adapter preserves `prep_sort` and uses the shared 16 × 1,200-dword Engine sort contract. Release Area All and all 51 Unit tests passed. The seven focused ABI symbol, timer, bridge service/timing, P1 audio-scene, exact P4-scene, and production-entry checks passed (7/7); `render.assembly_p4_fullframe` passed indexed-frame/palette parity. `verify_production.ps1 -SkipHardwareRuns` passed. The refreshed inventory records 141 targets, 739 source entries, and 120 tests. These are targeted compatibility checks; final full-scene qualification remains open.
- **D08b1 complete:** The production arena base now lives in `port/demo/voodka/compatibility/arena_contract.asm`; paired Demo C++/NASM contracts own the preserved overlay offsets, and shared `platform_abi.h` no longer exposes them. The C/NASM layout probe, all 52 Release Unit tests, five focused D3D/P1/P4/entry integration checks, and `verify_production.ps1 -SkipHardwareRuns` passed. `dumpbin /symbols` found one defined `Code32_addr` in the production Demo archive; isolated test shims retain their own local storage. The regenerated graph has 142 targets, 742 target-source entries, and 121 CTests. Reference presenter arena lookup remains for D08b2; arena-prefix ownership remains for D08b3.
- **A01 complete:** [Configured CMake/CTest inventory](ENGINE_DEMO_TOOLSET_INVENTORY.md) records the initial Release graph (133 targets, 731 target-source entries, 117 tests), post-ABI graph (134/732/119), B04b1 (134/724/119), B04b2 (135/724/119), D06c (141/738/119), D07 (141/738/120), and the current graph (142/742/121), plus source-defined generated-artifact edges. The exact executable has two direct source entries; moved platform compatibility sources and D08a/D08b1 arena adapters belong to Demo.VOodka. `build.ps1` propagates CMake build failures and uses named targets for area builds without reconfiguring target inclusion. The inventory exporter is [export_cmake_inventory.py](../port/tools/validate/export_cmake_inventory.py).
- **A02 complete:** [Configured COFF symbol boundary inventory](ENGINE_DEMO_TOOLSET_SYMBOL_BOUNDARIES.md) was first generated from Release objects after B04b2 using MSVC dumpbin; that snapshot recorded 190 cross-group references (80 exact, 110 reference). The post-C02 refresh recorded 191 (80 exact, 111 reference); the post-C03 report now records 184 (77 exact, 107 reference) after replacing the separate palette-copy/draw imports with one versioned Engine presentation service. Engine.Core has no unresolved external names; Engine.Win32's internal references resolve through Engine.Core; the reference archive's Engine/Demo imports resolve only when composed at its product root. The CMake Graphviz report confirms the target graph is acyclic. C01 and B04b1-B04b3 are complete.
- **A03 complete:** [Supervised exact runtime baseline](ENGINE_DEMO_TOOLSET_RUNTIME_BASELINE.md) was captured on 2026-11-23 from the exact NASM product built through `8cc0d86`. The recorded eight-scene process exited 0, reached audio ModPos `0x2803`, and preserved frame/palette, VPMD, timeline and selected fullscreen artifacts. All eight representative scene images were reviewed; three P8 checkpoints matched byte-for-byte. The no-record D3D11/window-shutdown fault is recorded as open and is not masked by the successful recorded run.
- **A04 complete:** [Asset and protected-tree baseline](ENGINE_DEMO_TOOLSET_ASSET_BASELINE.md) is generated from the canonical manifest, original positional calls, port named-ID call sites, music/world inputs and protected trees. `vodka.golden_hash` passes with the generated Demo IDs.
- **A05 complete:** Timing units and publication points are source-backed above. The `8cc0d86` fix converts integer QPC frequency correctly. B04a corrected the timer probe to measure both boundaries in its 20 ms assertion; five repeated probe runs and the full Integration suite pass.
- **A06 complete:** Evidence classes and limits are tabulated above. The last full pre-D07 Integration run completed with 67 passed, one skipped (`pal.repro`, absent archival OMF inputs), and no failures. The current registration has 51 unit, 68 integration and one unlabelled test; the new D07 Unit test and selected 13-test asset/scene integration gate pass.
- **Baseline build/test complete:** The original full CTest baseline reported 116 passed and one skipped (`pal.repro`, missing archival OMF inputs). After the QPC fix, the complete Integration label ran 68 tests: 67 passed, 1 skipped, 0 failed; `timer.asm_probe` and `render.assembly_p4_scene` passed.
- **B00 complete:** The exact product entry now binds DemoStart32 and passes the callback through generic host/mode code; the reference host uses the same typed callback contract. `win32.app_modes`, `win32.app_host`, and the desktop `win32.production_entry` smoke passed; both product builds and `verify_production.ps1 -SkipHardwareRuns` passed.
- **B04a complete:** The former 58-object `voodka_core` archive is removed. Seven OS-free audio objects build as Engine.Core, the two WASAPI/D3D11 providers build as Engine.Platform.Win32, and the remaining 49 objects build as Demo.VOodka. Products link the new owners explicitly; cross-subsystem probes use a test-only interface target. A direct full Release build exits 0; all 48 Unit tests pass; Integration passes 67 tests with only `pal.repro` skipped for absent archival OMF input. The timer probe now measures both asserted frame waits and passes five repeats. The post-split WASAPI probe, production entry, address-relocation audit and static production verification pass. Full eight-scene recapture remains scheduled under G05.
- **C01 refined before implementation:** Source review found that the C++ service declarations are not C linkage, C adapters lack shared declarations, startup and P4 raster records are duplicated across C++/NASM, and the render manifest covers versioned sidecars but omits base records consumed by assembly. The work was split into C01a (contract/layout declarations and complete current shared-layout checks), C01b1-C01b3 (service-by-service decorated-name removal and closure reconciliation), and C01c (automated symbol and call-frame audit). The checker keeps the ABI in the existing responsibility headers instead of creating a second umbrella API.
- **C01a complete:** Added the shared C declaration header and NASM layout include, centralized the startup and P4 draw records, and extended the renderer ABI manifest to all base records and the VR world profile. The Release build passed; all 49 Unit tests passed, including the C header, startup, host, P4 raster, and renderer layout probes; `verify_production.ps1 -SkipHardwareRuns` passed. This establishes layout/declaration ownership only; decorated names remain for C01b.
- **C01b1 audio slice implemented:** Shared NASM audio backend exports and C++ reference calls now use declarations from `voodka_abi.h`; the common audio controller calls stable C pause, QPC, input, quit, shutdown, and logging services. The full Release build and all 49 Unit tests passed; `audio.controller`, `audio.lifecycle`, and `timer.asm_probe` passed; all three exact audio scene/pause/close desktop, D3D11, and WASAPI smokes passed; static production verification passed.
- **C01b2 exact host/platform services implemented:** Application, arena, input, timer, pause, progress, palette/presentation, recording/diagnostics, shutdown, logging, and timeline assembly boundaries now use fixed C names; exact NASM implementation shims are distinguished from shared product C services in `voodka_abi.h`. ABI probes were migrated to call those names directly. The full Release build and all 49 Unit tests passed; the 11 focused ABI/service probes passed; `timer.asm_probe`, both D3D11 assembly probes, `win32.production_entry`, `render.assembly_p4_scene`, and all three audio/scene/pause/close smokes passed. Source search found no `@vk@@` symbols in the active port, and `verify_production.ps1 -SkipHardwareRuns` passed after the final header/probe corrections.
- **C01b3 closure reconciliation complete:** The exact-only CPU-renderer app-mode logger is now explicitly named `vk_app_log_cpu_renderer_impl` and separated from shared product services in `voodka_abi.h`; the reference product does not receive a duplicate hook it never uses. The refreshed COFF report records 146 exact and 120 reference cross-group symbol references with no decorated cross-group symbol edges. The configured symbol audit found 275 exact and 240 reference distinct C ABI imports with no unresolved active imports or duplicate providers; one potential object-group reference to the exact-only app-mode hook is outside the reference link closure. Both Release products link, and the production PE audit passes with no CRT/C++/libxmp imports. The refreshed CMake inventory reports 134 targets, 732 target source entries, and 118 registered tests.
- **B01/B07 complete:** Six stable CMake target groups provide Engine, exact product, reference, viewers, Toolset CLI, and validation build selection. `build.ps1 -Area` maps to these groups; `All` remains the unfiltered full build. After removing profile-specific CMake graph mutation, Engine, exact, reference, viewers, Toolset CLI, and validation closures all build; Viewer checks pass 3/3, Validation Unit passes 50/50, and the full Release matrix passes 118/119 with only `pal.repro` skipped because archival OMF inputs are absent. The `Exact -Test` guard rejects stale-binary test runs before configuration. `verify_production.ps1 -SkipHardwareRuns` passes; this is static production verification, not live desktop qualification.
- **B02 complete:** Python is optional during configure and no longer blocks Engine, Viewers, or Toolset build areas. Exact, Reference, All, and Validation preflight Python because their closures embed the compressed payload. Data archive, world archive, and sine-table generation are no longer unconditional ALL targets; exact/reference products, VIRTUAL, and consumers of the generated sine table declare the necessary edges. A Python-disabled configure builds Engine, Viewers, and Toolset, and all three viewer checks pass; exact fails at the payload consumer with an explicit prerequisite message. The Python-enabled full Release matrix passes 118 tests with one expected OMF skip, and production static verification passes. A single `win32.production_entry` failure from the preceding matrix did not reproduce across five repetitions or the final full matrix.
- **B03 complete:** `VOODKA_REPO_ROOT` is no longer globally defined, and checkout-root fallback is limited to the reference executable/library, VIRTUAL, asset viewer, and probes that read checkout data. The exact `VOODKA` inventory entry has neither the checkout-root definition nor a Toolset include path. Platform/reference targets no longer import the broad `tools/validate` include directory. The full Release matrix passes 118/119 with only the archival-OMF `pal.repro` skip, `verify_production.ps1 -SkipHardwareRuns` passes, and P4 scene smoke passes five focused repetitions. During validation, shared `port/bin/Release` outputs exposed cross-tree collisions; B08 moves runtime and tool outputs into each CMake binary tree. The default Debug build exposed `/O1` plus `/RTC1` on the freestanding XZ decoder; B11 now resolves this target-local compiler-options conflict.
- **B08 complete:** vodka/world archives, shader outputs and generated sine tables are written into the selected CMake binary tree; executables use binary-tree/configuration output directories and consumer-local asset staging. The original tracked sine table remains the byte baseline (generated output SHA-256 `be26a61ba2b25745d663f42dcdc3d62d7257a2aa52d19509a66b8a0e7b1b3134`). Standard Release, a Python-disabled alternate CMake tree, and Debug Viewers build in distinct locations; focused archive/payload/viewer tests, production static verification and the full Release matrix pass. B10 tracks exact manifest-listed files. B11 verifies full Debug All and its Unit suite.
- **B09 complete:** Test ownership is explicit without changing CMake's globally configured graph: root tests carry `area-validation`, while the generated world archive golden, VIRTUAL load check, and V3D viewer parser carry `area-viewers`. `build.ps1` uses the area labels for Validation Unit and Viewers profiles; Unit and Integration classification and environment/performance labels remain orthogonal. CTest discovery reports 50 Unit, 68 Integration, 3 Viewers, and 119 All tests; `presentation.layout` remains included only in unfiltered All. Validation Unit passes 50/50, Viewers passes 3/3, and the unfiltered Release matrix passes 118 tests with only the expected missing-OMF `pal.repro` skip.
- **B10 complete:** CMake resolves all 76 DANE files in the canonical VODKA.TXT and both WORLD.TXT V3D inputs as individual source dependencies and tracks each manifest for automatic reconfiguration. The input parser validates declared counts and file presence. Temporary timestamp probes prove that listed assets rebuild their own packer while an unlisted DANE file rebuilds neither archive; original asset hashes and timestamps remain intact. `vodka.golden_hash`, `virtual.world_golden`, payload, and viewer tests pass 5/5 after regeneration.
- **B11 complete:** The freestanding XZ decoder now has target-local CMake options in `core/xz_decoder/`. MSVC Debug omits `/RTC1` only for that decoder; non-Debug configurations retain `/O1`, and `/Zl` plus an empty `MSVC_RUNTIME_LIBRARY` suppress CRT selection/default-library directives for every configuration. CMake 4+ uses target `MSVC_RUNTIME_CHECKS`; CMake 3.24-3.31 shadows `CMAKE_C_FLAGS_DEBUG` in this subdirectory only. Release and Debug `Area All` builds pass, Debug Unit passes 50/50, both production verifiers pass, and `dumpbin` confirms all five Debug decoder objects have no default-library CRT directives or `_RTC*` references. The refreshed Release inventory remains 141 targets, 736 source entries, 119 tests.
- **C02 complete:** The fixed arena capacity is named in the shared C/NASM contracts, and `vk_arena_size()` reports the live provider capacity (64 MiB active, zero outside its lifetime). Exact and reference hosts pass the queried base/size to the Demo callback. Arena and bridge probes verify live size, init/shutdown, 16-byte alignment, zeroing, archive placement, base/size forwarding, startup failure behavior, and unchanged overlay offsets. Release and Debug All builds plus ten focused tests per configuration pass; both production verifiers pass with the exact PE/import contract intact. The concrete providers remain in Demo targets pending E01. The legacy allocator's fatal exhaustion behavior is explicitly retained because the EOS callers have no recoverable error path.
- **C03 complete:** The exact and reference assembly-presenter adapters build `VoodkaRenderTargetViewV1` / `VoodkaRenderPaletteViewV1` from their current frame and palette, then call `voodka_engine_present_indexed_v1`. Engine validates V1 sizes/versions, fixed 320x200 INDEX8 geometry, stride/last-row bounds, RGB6 count/length/channel range, flags and reserved fields. The uploader honors padded source rows; compatibility overlays remain Demo-owned. The recorder and diagnostic order are documented in the contract section. Release and Debug All builds, seven focused contract/ABI/presenter/production-entry tests in each configuration, Release `render.assembly_p4_fullframe`, both `verify_production.ps1 -SkipHardwareRuns` checks, and regenerated 141-target/736-source/119-test and COFF inventories pass. The Release parity test matched exact production and reference indexed frames/palettes at the P4 VBL/ModPos checkpoints. The no-record P4 auto-close smoke failed intermittently in repeated runs and passed in a separate run; this matches the open D3D shutdown limitation in A03 and is not represented as qualified. C++ reference D3D resources remain an independent oracle until E04.
- **C04 complete:** `voodka_abi.h` now defines QPC microseconds, absolute retrace ticks, `vk_wait_vbl` tick deltas, audio ModPos/elapsed time, and the last scene-requested recording snapshot as separate values. The timing probe covers initial, multi-tick, no-progress, and subsequent deltas while asserting that waits do not pump audio; the timer probe covers pacing, pause, input, and progress hooks. Release and Debug `Area All` builds, five focused contract/timing/presentation tests per configuration, and the ABI symbol/header checks in both configurations pass. Release `render.assembly_p4_fullframe` passed in 57.4 seconds with exact/reference indexed-frame and palette parity at the paired P4 VBL/ModPos checkpoints. No EOS wait call site or runtime timing logic changed. The provider remains Demo-linked until E07 removes its progress/shutdown/diagnostic reverse edges.
- **C05 complete:** Source inspection confirmed separate Engine.Core tracker/ring, Engine.Win32 WASAPI worker, and Demo lifecycle/seek ownership; direct embedded-module coupling; mixed production/probe worker exports; fixed `.bss` audio storage; and render-buffer marker publication before `ReleaseBuffer`. The contract now specifies bounded module/config input, the current 14-channel/44.1 kHz/stereo/signed-16 profile, pause/seek/lifecycle semantics, committed-paused seek outcomes, valid ModPos zero, scalar non-atomic position/elapsed observations, and Toolset-only reports. Legacy ABI comments and `PORTING_NOTES.md` match those facts. Release audio and ABI selection passed 34/34 tests, including all registered WASAPI endpoint cases and exact/reference close/seek/audio gates; no runtime behavior changed.
- **B06 complete:** Renderer selection remains a compile-time product composition: shipped `VOODKA` links the exact NASM stub and `VOODKA_REFERENCE` receives the C++ enhanced renderer. The exact PE/source closure and import contract pass static verification. The shared header/symbol audit and focused ABI/runtime entry checks pass; no renderer registry or new runtime selection layer is required.
- **C07 complete:** The lifecycle contract distinguishes exact NASM and reference C++ roots, records the ordered startup/rollback/shutdown path, and assigns per-resource ownership for window/input, arena plus current payload decode, audio and WASAPI/COM, D3D11, capture files, and logs. It preserves main-thread teardown, provider-local partial cleanup, one-shot root shutdown and exact `ExitProcess` behavior. Release lifecycle selection passed 15/15. The current arena/content and production/probe worker couplings remain scheduled for E01/E02 and E03b/E03c; the process-wide leak and runtime D3D device-loss gates remain unqualified, and the A03 no-record shutdown fault stays open.
- **D01 complete:** `port/demo/voodka/timeline/scene_catalog.def` is the single C++/NASM source for Demo P1-P8 IDs, tokens, display names, entry symbols, seek starts, handoffs/terminal marker, and progress cues. The exact boot path derives single-scene dispatch and full sequence from catalog entries; seek parsing and exact/reference progress tables consume the same rows. P4's 0x1200 outro cue is explicit while P5 starts at 0x1400. D03a now derives the renderer tags from this catalog without an Engine dependency. Release `Area All` builds pass; 15 focused tests pass, including all eight selector/start/name/catalog checks, exact/reference comparison at all 13 progress cues, exact P1/P4 launch smokes, all eight reference scene smokes, `vodka.golden_hash`, and `embedded.payload`. The CTest probes validate metadata and individual entry routes; full exact eight-scene playback remains the G05 gate.
- **D02 complete:** Demo timeline catalog view, exact/reference progress implementations and frame-trace/replay implementation now live under `port/demo/voodka/timeline/`; `timeline_api.h` and `demo_timeline_abi.h` keep their APIs out of broad platform/Engine ABI headers. Existing QPC/frame/audio-ModPos service calls and ordering remain unchanged. The refreshed Release inventory records 141 targets, 737 target-source entries, and 119 tests. Release `Area All` builds pass; 21 focused tests pass, including exact/reference parity at all 13 cues and immediately before later cues, the P8 terminal marker, the Demo-inclusive `abi.asm_symbols` audit, `win32.timeline_sink`, platform ABI, timer and timing probes, selector/production entry, and all eight reference scene smokes. Direct title and timeline file-sink provider calls remain explicit E08a/E08b work; this slice does not claim all Windows calls have left Demo paths.
- **D03a complete:** `demo_scene_ids.h` and `demo_scene_ids.inc` derive the existing P1-P8 renderer tags from the canonical D01 catalog. The duplicate numeric definitions are removed from Engine `render_state.h/.inc`; Demo assembly and C++ consumers keep the same numeric values and ABI fields. The mixed C/NASM manifest plus eight compile-time catalog checks pass. Release `Area All`, 15 focused renderer/ABI/selector/progress/production-entry/scene checks, and `verify_production.ps1 -SkipHardwareRuns` pass. Inventory remains 141 targets, 737 target-source entries, and 119 tests. Exact full-sequence playback remains G05.
- **D03b complete:** `demo_render_contract.h/.inc` owns the P2/P5 80-byte VR profile, every NASM offset, sort directions, scene texture capacity, walker declarations, and immutable profile instances. D04a subsequently moved the shared walker/profile sources and P2D scratch contract to `demo/voodka/scenes/shared_vr/`. Generic Engine render records remain in `render_state.h/.inc`, and the Engine sorter uses the generic sort direction. Exact P2/P5 captures match the checked-in 474-frame and 222-frame anchors, with deterministic repeated frame/palette/timing metadata. Full exact-sequence playback remains G05.
- **D03c complete:** pass/depth-plan, P4/P8 mesh-plan, and indexed-compatibility declarations now live in `demo_render_contract.h/.inc`; reference query sources include that Demo contract explicitly. `render_contract_abi.asm` and `scene_mesh_plan_manifest.asm` are Toolset validation sources. The C/NASM manifest covers all moved structure offsets and includes the depth-policy record and values. The latest clean Release `Area All` matrix passes all 119 tests except `pal.repro`, skipped for missing archival OMF inputs; this rerun also passes the previously transient `render.assembly_p4_scene`. Exact P4 full-frame parity and production static verification pass.
- **D04a complete:** Shared P2/P5 traversal, draw adapter, profile instances, and P2D worker scratch now reside under `port/demo/voodka/scenes/shared_vr/`; the test shim is under `port/tools/validate/`. Engine `render_state.inc` retains generic `RWS_TXTR` storage but no P2 capacity, offset, or layout definitions. The C/NASM manifest verifies every offset, capacity, state size, and alias. Release `Area All` built with vendored NASM; 118 of 119 tests passed and `pal.repro` was skipped because archival inputs are absent. The two-run exact P2/P5 capture validation passed the checked-in anchors and deterministic timing/frame metadata. `verify_production.ps1 -SkipHardwareRuns` confirmed the PE/link/import closure, and the regenerated inventory records 141 targets, 737 target-source entries, and 119 tests. D04b and D04c later completed the P2/P5 scene-data slices; exact full-sequence playback remains G05.
- **D04b complete:** P2 camera selection/world code, camera/world data includes, P2 water implementation, and both P2 table inputs now live under `port/demo/voodka/scenes/p2/`. The P2 entry assembly remains an existing Demo scene source under `core/parts`, with its water includes resolved from the P2 scene directory. `core/data` was removed from Demo and world-test include paths; CMake explicitly tracks each nested NASM include. Release `Area All` built with vendored NASM and all 50 Unit tests passed; the P2 camera-path, world-table, and table-provenance integration checks passed. The repeated capture run matched both P2 exact anchors across all 474 frames and retained deterministic frame, palette, VBL, and ModPos metadata. `verify_production.ps1 -SkipHardwareRuns` passed.
- **D04c complete:** P5 world/camera tables, water effect, and RIP drop table now live under `port/demo/voodka/scenes/p5/`; the P5 world-only NASM shim now lives under `port/tools/validate/`. The P5 entry remains the legacy scene glue under `core/parts`; explicit CMake dependencies cover its nested includes and the validation shim's table. Release `Area All` built with vendored NASM and all 50 Unit tests passed. `vr_world_loop.crosscheck`, `tablica3.crosscheck`, both enhanced P5 scene/exit tests, and two-run exact captures passed; P5 exact output matched its 222-frame baseline and deterministic frame/palette/VBL/ModPos checks. P2 capture and `renderer.water_ripple_step` also passed; the P7 implementation was subsequently moved to its Demo scene directory in D06c. The regenerated CMake inventory remains 141 targets, 737 target-source entries, and 119 tests.
- **D05a complete:** The P4 NASM rasterizer and its C++ exact-compatible model now live under `port/demo/voodka/scenes/p4/`. The exact Demo archive owns the NASM entry, Demo.Reference's bridge calls the model, and Toolset retains the dual-implementation probe. Release `Area All` built with vendored NASM; all 50 Unit tests passed, including the P4 raster test; `render.assembly_p4_scene` passed. Full production P4 capture parity matched indexed pixels and palette at all six checkpoints over 2,587 presents. `verify_production.ps1 -SkipHardwareRuns` confirmed the shipped PE/link/import closure.
- **D05b complete:** The cohesive pass-plan, mesh-plan query, projected material profile, and indexed-output compatibility translation units now live under `port/demo/voodka/reference/`. Their existing P1-P8 metadata remains in one file per policy concern; reference product and validation targets compile them from the new owner. P4/P8 NASM mesh records now live beside their scenes and remain in the Demo archive. Release `Area All` built with vendored NASM; all 50 Unit tests passed, including all three profile-query tests. The selected 13 integration tests passed: all three renderer policy checks, all eight enhanced-scene smokes, the P5 exit check, and the exact P4 scene check. P4 full-frame production/reference parity matched all six checkpoints over 2,587 presents; production closure verification passed; inventory reports 141 targets, 737 target-source entries, and 119 tests.
- **D06a complete:** P6's scene implementation and `TABLICA3` table now live under `port/demo/voodka/scenes/p6/`; CMake compiles the scene once and tracks its table include, while the provenance check reads the new owner. The Release `Area All` build and all 50 Unit tests passed. `tablica3.crosscheck`, `renderer_contract_baseline.integrity`, and `render.enhanced_p6_scene` passed. An exact `VOODKA.exe --part 6 --record` run exited successfully with 482 VPMD v2 records; complete indexed-frame-plus-palette bytes matched the checked-in P6 entry, fade-mid, and exit anchors. `verify_production.ps1 -SkipHardwareRuns` passed; inventory remains 141 targets, 737 target-source entries, and 119 tests. Full-sequence playback remains G05.
- **D06b complete:** The shared `_obrazek`, `_bufor1`, `_bufor2`, and `nPage` arena-offset slots now have one Demo-owned provider at `port/demo/voodka/scenes/shared_water/water_state.asm`; P2, P5, and P7 import those slots explicitly, while allocation and page updates remain in their scene code. Release `Area All` and all 50 Unit tests passed. `abi.asm_symbols`, `renderer.water_ripple_step`, `tablica3.crosscheck`, and enhanced P2/P5/P7 scene smokes passed. The two-run P2/P5 exact capture harness matched the checked-in 474-frame/222-frame baselines and repeated timing metadata. The standalone P7 run completed 1,800 presents through ModPos `0x203E` with monotone VBL/ModPos; its first frame and palette match `p7_entry`. Later P7 anchors require G05 full-sequence context because the shared page counter is advanced by P2. Production static verification passed; inventory reports 141 targets, 738 target-source entries, and 119 tests.
- **D06c complete:** P7 entry, mixer, table, and water source files now live under `port/demo/voodka/scenes/p7/`; its mixer contract and P6/P7 worker scratch-tail offsets are Demo-owned, and generic Engine SIMD dispatch has no P7 state or APIs. Release Area All built with vendored NASM and all 50 Unit tests passed. The C/NASM layout manifest and 11 focused integration tests passed, including CPU renderer, water-step, table cross-check, baseline integrity, ABI symbols, and enhanced P2/P5/P5-exit/P6/P7 smokes. Exact P6 entry/fade/exit frame+palette bytes matched all three anchors in a 480-record production capture. A full exact run reached the P8 outro and exited cleanly (17,608 presentations; 17,585 contiguous timeline rows). Captured-timeline reference replay matched all 1,747 production P7 frame+palette records byte-for-byte and in order after excluding the separately verified preceding P6 handoff frame; all 1,747 VBL values match. ModPos matches for 1,561 pairs; the other 186 reflect production's last-scene-requested versus reference's progress-snapshot sampling boundary. `verify_production.ps1 -SkipHardwareRuns` passes. Regenerated inventory reports 141 targets, 738 target-source entries, and 119 CTests. Checked-in P7 phase captures are standalone and are not full-sequence production oracles because P2 advances shared `nPage` first.
- **D06c complete:** P7 entry, mixer, table, and water source files now live under `port/demo/voodka/scenes/p7/`; its mixer contract and P6/P7 worker scratch-tail offsets are Demo-owned, and generic Engine SIMD dispatch has no P7 state or APIs. Release Area All built with vendored NASM and all 50 Unit tests passed. The C/NASM layout manifest and 11 focused integration tests passed, including CPU renderer, water-step, table cross-check, baseline integrity, ABI symbols, and enhanced P2/P5/P5-exit/P6/P7 smokes. Exact P6 entry/fade/exit frame+palette bytes matched all three anchors in a 480-record production capture. A full exact run reached the P8 outro and exited cleanly (17,608 presentations; 17,585 contiguous timeline rows). Captured-timeline reference replay matched all 1,747 production P7 frame+palette records byte-for-byte and in order after excluding the separately verified preceding P6 handoff frame; all 1,747 VBL values match. ModPos matches on 1,561 pairs; the other 186 reflect production's last-scene-requested versus reference's progress-snapshot sampling boundary. `verify_production.ps1 -SkipHardwareRuns` passes. The inventory at D06c was 141 targets, 738 target-source entries, and 119 CTests. Checked-in P7 phase captures are standalone and are not full-sequence production oracles because P2 advances shared `nPage` first.
- **D07 complete:** The Toolset generator creates `vodka_asset_ids.inc` in the build tree from the 76 canonical VODKA.TXT rows and verifies a pinned normalized manifest digest, path uniqueness, symbol uniqueness and asset existence during configure, before archive packaging. Every direct Demo lookup now names its generated asset ID, including the P2 dynamic V3D range; all 76 generated IDs are verified against their manifest positions. A source audit compared all 58 direct lookup tokens in the changed P1-P8 files against their pre-D07 numeric arguments; each resolves to the same zero-based index. The regenerated asset report maps original positional calls and port named-ID calls. `vodka.asset_ids` passes the complete map, no-numeric-call audit, and reordered/duplicate/missing-row/missing-file negative fixtures. Release Area All built with vendored NASM and all 51 Unit tests passed. `vodka.golden_hash`, embedded payload identity, exact P4 and production entry, all eight enhanced-scene smokes, and `verify_production.ps1 -SkipHardwareRuns` passed. The exact capture at `port/build/Release/d07-named-assets-capture/` exited 0 with 17,607 presentation records and 17,585 timeline rows, crossed P1-P8 thresholds and reached terminal audio ModPos `0x2803` at 251,201,428 us. Raw/VPMD record counts agree, 21 of 44 checked-in full-frame+palette anchors match, and P8 frame+palette fixtures at `0x2705`, `0x2708`, and exit match exactly. Independent free-running captures are not treated as whole-stream byte-parity oracles: this run had one fewer presentation than D06c's run and some sampled frames differed at the same requested ModPos; targeted scene and fixture parity gates remain the acceptance evidence. The archive remains 2,731,687 bytes with SHA-256 `8d5c31d5281d79640fbc1665ac1949a20016ccc83ff2c58cf98793ad6d2c18e4`. The current CMake graph is 141 targets, 738 source entries and 120 CTests.
- **Migration status:** Runtime timer, production verification tooling, entry dependency inversion, B04a source ownership, B04b1 exact compatibility ownership, B04b2 reference-library composition, B04b3 graph/inventory audit, B06 renderer selection, C01a shared layouts, C01b1-C01b3 ABI migration slices, C01c declaration/call-frame audit, C02 memory and C03 indexed presentation, C04 timing, C05 audio, C06 asset contracts, C07 lifecycle, D01 scene catalog, D02 timeline ownership, D03a renderer ID ownership, D03b VR profile ownership, D03c scene-policy contracts, D04a SharedVR ownership, D04b P2 scene ownership, D04c P5 scene ownership, D05a P4 raster ownership, D05b Demo.Reference policy and P4/P8 scene-metadata ownership, D06a P6 scene ownership, D06b shared water-state ownership, D06c P7 implementation/state ownership, D07 manifest-derived Demo asset IDs, D08a EOS service and sort-allocation ownership, D08b1 Demo legacy-memory and surface-offset contracts, and B01/B02/B03/B07/B08/B09/B10/B11 target, prerequisite, path-scoping, generated-output, test-ownership, explicit manifest-input, Debug compiler-compatibility, and Engine boundary work are implemented. Further source ownership extraction remains open; the complete Engine/Demo/Toolset migration is not yet claimed.
