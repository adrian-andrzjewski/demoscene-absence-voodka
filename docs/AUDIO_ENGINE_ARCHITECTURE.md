# Audio Engine Architecture: Replacing the Vendored Tracker Dependency

**Status:** The original C99 implementation proposal is superseded by the
as-built decision and validation record in
[AUDIO_ENGINE_IMPLEMENTATION.md](AUDIO_ENGINE_IMPLEMENTATION.md). The project
owned NASM audio engine already served the shipped product and is now shared
with `VOODKA_REFERENCE`; this document's proposed `va_*` C implementation and
G0-G10 migration sequence are historical planning material, not current
acceptance status.
**Scope:** `port/` build graph, `music/amnezja2.mod`, validation toolchain, and the
audio-related documentation set.
**Audience:** maintainers consulting the superseded C99 proposal. For current
architecture, checklist status, and validation results, use
`AUDIO_ENGINE_IMPLEMENTATION.md`.

Everything below this notice records the pre-cutover audit and proposal. Paths,
build links, and acceptance statuses in those sections describe that historical
state and may refer to files that have since been removed.

---

## 0. Executive summary and premise corrections

The requested replacement target does not exist in this repository exactly as
described. Three corrections are load-bearing for every decision below; if they
are ignored, the resulting plan would solve the wrong problem.

| Assumption in the request | Verified fact | Consequence |
| --- | --- | --- |
| The project depends on `libxm` (`xm_create_context`, `xm_generate_samples`, `XMContext`) | The project vendors **libxmp 4.6.2** (`modules/libxmp/CMakeLists.txt:2`) with the `xmp_*` C API. The `xm.h` hit in the tree is libxmp's *internal* XM-format loader header (`modules/libxmp/src/loaders/xm_load.c:37`), not a public libxm API. libxm and its API surface are absent. | The API shim must implement `xmp_*`, not `xm_*`. |
| The music asset is an XM module requiring XM parsing, envelopes, volume column, and 16-bit samples | `music/amnezja2.mod` is a classic ProTracker-layout MOD with the multichannel signature `14CH` at offset 1080; libxmp identifies it as `Fast Tracker 14CH`. There is no `Extended Module:` header. It contains only 8-bit signed samples, no volume column, and one effect per 4-byte cell (`docs/ASSET_FORMATS.md:531-545`, `docs/history/ASSEMBLY_MIGRATION_PHASE2.md:49-63`). | XM support is **not mandatory**. It is an optional, separately gated future capability (Section 2.8). |
| libxmp is the shipped playback engine whose fidelity/sync must be preserved | The shipped `VOODKA.exe` already contains a complete, self-contained NASM tracker engine: parser → live tick state machine → 8-bit linear-interpolation mixer → SPSC PCM+marker ring → event-driven WASAPI worker (`docs/PORTING_NOTES.md:271-337`). libxmp is linked only into the non-shipped `VOODKA_REFERENCE.exe` and host validation tools, and is actively rejected in the production backend (`port/platform/audio_dispatch.asm:41-59`). | A C/C++ engine cannot simply be dropped into the shipped product: `VOODKA.exe` is compiled with no CRT / no C++ / no libxmp closure (`port/platform/CMakeLists.txt:179-189`, `port/verify_production.ps1:209-222`). The correct target is the **oracle/reference** dependency, with a separate opt-in decision for the production backend. |

**Recommendation:** eliminate the libxmp dependency in two independent moves:

1. **Track R (recommended, mandatory for dependency removal).** Replace the
   libxmp *oracle/reference* with a project-owned, dependency-free C engine,
   `voodka_audio_native`, that is bit-compatible with the existing `xmp_*`
   call sites and with the recorded libxmp golden corpus. The shipped NASM
   engine is untouched, so no production re-qualification is needed.
2. **Track P (optional, not recommended now).** Replacing the shipped NASM
   engine with C/C++ would break the no-CRT/no-C++ closure and invalidate the
   entire Phase 2 gate chain. Activate only if a new asset requires formats the
   NASM engine explicitly excludes (Section 1.6).

A third, easily missed item is part of "complete dependency removal": the
production XZ/LZMA2 asset decoder compiles two source files directly out of
`modules/libxmp/src/depackers/` (`port/engine/core/assets/xz/CMakeLists.txt:10-18`)
and includes libxmp headers. Those files must be internalized before the
vendored tree can be deleted, even though they are unrelated to music playback.

---

## 1. Current architecture assessment

### 1.1 Dependency inventory

| Consumer | Files | Nature |
| --- | --- | --- |
| Reference player | `port/demo/voodka/reference/audio_libxmp.cpp:16` (the only `#include <xmp.h>` in a shipped-or-reference product source) and `port/platform/CMakeLists.txt:89,120-126` | Non-shipped `VOODKA_REFERENCE.exe` path, selected by `--libxmp-audio` |
| Host oracle | `port/tools/validate/audio_oracle.cpp:9` | Offline module inventory, row trace and PCM baseline |
| Six differential probes | `audio_mod_parse_probe.cpp:4`, `audio_mod_trace_probe.cpp:5`, `audio_mod_event_probe.cpp:4`, `audio_mod_voice_probe.cpp:5`, `audio_mod_tick_probe.cpp:5`, `audio_mod_mixer_probe.cpp:5` | NASM-vs-libxmp gates |
| Build wiring | `port/CMakeLists.txt:989-1096`, `:2218-2278` | `add_subdirectory(modules/libxmp)`, `xmp_static`, libxmp CTests |
| Non-playback production reuse | `port/engine/core/assets/xz/CMakeLists.txt:10-18`, `xz_decoder_runtime.h:6`, `xz_crc32_minimal.c:6` | XZ/LZMA2 + CRC32 sources compiled into the shipped PE |
| Static audits / docs | `port/verify_production.ps1:209-222`, `port/package_release.ps1:89`, `README.md:47,242,291,482,549`, many `docs/*.md` | Forbidden-import assertions and documentation |

The vendored tree is full upstream libxmp 4.6.2 (MIT; `modules/libxmp/docs/COPYING`,
`docs/Changelog:25`), including loaders, depackers and test fixtures for dozens
of unrelated formats. Almost all of it is unused by this project.

### 1.2 libxmp APIs actually used

Twelve entry points are used by `audio_libxmp.cpp`:

| API | Call sites | Purpose |
| --- | --- | --- |
| `xmp_create_context` | `:382` | Context lifetime |
| `xmp_load_module_from_memory` | `:363` | Load embedded/file bytes |
| `xmp_start_player` | `:367` | `44100 Hz`, flags `0` |
| `xmp_play_buffer` | `:250`, `:291` | Render S16 stereo frames; also headless advance |
| `xmp_get_module_info` | `:66`, `:74`, `:89`, `:147` | `xmp_module_info` / `xmp_module`: name, type, channels, orders, instruments, patterns, order table |
| `xmp_get_frame_info` | `:214`, `:302` | `pos`, `row`, `time`, `total_time` |
| `xmp_set_position`, `xmp_set_row` | `:183-184` | Row/order seek |
| `xmp_seek_time` | `:213` | Millisecond seek |
| `xmp_end_player`, `xmp_release_module`, `xmp_free_context` | `:467-469` | Shutdown |

Only three `xmp_module` fields and two `xmp_frame_info` fields carry state into
the demo; the rest is diagnostic logging. `xmp_context` is opaque. The library
is not thread-safe and every access is serialized by a single `CRITICAL_SECTION`
(`audio_libxmp.cpp:37`).

The probes additionally use `xmp_play_frame` (`audio_oracle.cpp:294`) and the
same metadata calls. There is **no** use of `xm_set_max_loop_count`,
`xm_generate_samples`, or any per-channel mixing control: looping, monotonic
position and mixing policy are implemented locally.

### 1.3 Buffer flow and the demo clock

```
WASAPI render thread (audio_pcm_stream.cpp:129-334)
  -> borrowed S16 scratch buffer, 60 ms / 44.1 kHz / stereo
  -> fillReferencePcm()                  (audio_libxmp.cpp:238-258)
     -> xmp_play_buffer() under g_xmpCs
  -> S16 or F32 endpoint conversion      (audio_pcm_stream.cpp:108-115)

Main thread every frame:
  audioPump()                            (audio_libxmp.cpp:263-319)
     -> if no device: QPC-paced manual xmp_play_buffer() into a silent buffer
     -> xmp_get_frame_info() -> prevOrder wrap detection -> monotonic ModPos
  getModPos() = (order << 8) | row + loop base   (audio_libxmp.cpp:321-336)
  -> vk_get_modpos -> EOS Get_Info 0x07 -> scene comparisons
```

Pausing feeds silence to the endpoint **without** advancing libxmp, so ModPos
freezes exactly (`audio_libxmp.cpp:241-247`). Headless mode keeps the timeline
moving at the nominal 44.1 kHz rate using QPC (`:271-298`).

The shipped path publishes ModPos from a different mechanism: the WASAPI worker
pops `(source PCM frame, ModPos)` markers from the SPSC ring and writes them to
the runtime state **after** copying PCM into the render buffer and **before**
`ReleaseBuffer` (`audio_ring_worker.asm:406-420`). There is no endpoint-padding
compensation; visual timing may lead audible sound by a device-dependent
amount. This is a documented, open qualification item
(`docs/ARCHITECTURE_ASSESSMENT.md:205,231,243`), not a defect a new decoder
would fix.

### 1.4 The shipped NASM engine (the de facto replacement)

Already present and qualified:

- Parser: `module_parser.asm:33-247` — `14CH` magic check, 31 sample headers,
  128-byte order table, 64 rows/pattern, 4-byte cells, effect histogram.
- Event decode: `tracker_event_decoder.asm:25-125` — 36-entry Amiga period table;
  mirrors loader quirks (`8xx` dropped, `5xx→3xx`, `6xx→4xx` on zero param,
  `1xx/2xx/Axx` cleared on zero param, `EAx/EBx` with zero param cleared).
- Sequencer/effects: `tracker_effects.asm:105-1069` — 14×80-byte channel state,
  row event phase, effect application, per-tick slides, FT2 sine vibrato,
  `linear_bend` via x87 `fyl2x`/`f2xm1`/`fscale`, `tickFrames = 110250/BPM`.
- Mixer: `pcm_mixer.asm:85-772` — 8-bit signed mono samples, forward loops,
  16.16 linear interpolation, libxmp-style integer downmix
  (`DOWNMIX_SHIFT = 12 - amplify(1) = 11`, `:309-330`, `:737-772`),
  anti-click and volume ramps over `tickFrames/8` with caller-owned
  `AudioMixerHistory` (`:166-204`, `:243-307`, `:424-461`, `:633-721`).
- Transport: `pcm_timeline_ring.asm` (lock-free SPSC with `mfence` publication),
  `audio_producer.asm` (chunked tick production, seek replay),
  `audio_ring_worker.asm` (event-driven WASAPI, strict 44.1 kHz/S16/stereo).
- Runtime: versioned C/NASM records with `static_assert` size checks
  (`engine_audio_contract.h`, `engine_audio_runtime.h`, `engine_audio_abi.inc`),
  process singleton with typed `BUSY` results, transactional seek and pause.

**Conclusion:** the functionality requested in Section 2 of the brief already
exists in production form. The value of a new engine lies in owning the
*oracle* and removing the vendored dependency, not in reimplementing playback.

### 1.5 Required feature set, derived from the asset

Measured from `music/amnezja2.mod` (SHA-256
`09b0198abf4dadcd864ea9a0bbe6e1dabe07a1e2f3e0c572c822ced2392474e5`,
`docs/ENGINE_DEMO_TOOLSET_ASSET_BASELINE.md:93`):

| Property | Value |
| --- | --- |
| Format | Classic MOD, `14CH` magic @1080, "Fast Tracker 14CH" |
| Size / title | 381,890 B / `<>Amnezja<>` |
| Channels / orders / patterns | 14 / 42 / 39 (indices 0–38, 64 rows) |
| Instruments | 31 headers, 25 non-empty; all sample data 241,030 B; **0 trailing bytes** |
| Samples | 8-bit signed, offset-binary bytes; 5 looped samples |
| Loop modes | **Forward only.** Both loaders write only `XMP_SAMPLE_LOOP` (value 2); no bidirectional, reverse, sustain or full-loop flags (`modules/libxmp/src/loaders/mod_load.c:616-623`, `include/xmp.h:251-257`, `port/engine/core/audio/module_parser.asm:154-159`) |
| Envelopes / sample pan | **None.** MOD has no envelope data; libxmp writes one subinstrument per sample with hard-coded center pan `0x80` and never touches `aei/pei/fei` (`mod_load.c:592,600-632`) |
| Initial tempo | `F7D` (125 BPM) + `F05` (speed 5) on two channels; libxmp reports initial speed 6, BPM 125 |
| Duration | ~263.45 s; 2,688 rows; 10,752 ModPos units per loop |
| Effect families used | `0` arpeggio (2 cells, stray params), `1` portamento-up (2), `3` tone-portamento (1), `4` vibrato (38), `6` vibrato+volume-slide (10), `A` volume-slide (2,293), `C` set-volume (4,713), `E` extended (3,735), `F` speed/BPM (43). `E` subcommands: `E9` retrig ×49 (all `E93`), `EA` fine volume up ×1,812, `EB` fine volume down ×1,874. No `Bxx`, `Dxx`, `9xx`, or second effect column. |
| Effect memory observable | Only `3xx` parameter memory, `4xx` vibrato memory and the shared `Axx`/`6xx` volume-slide state. Zero-parameter rewrites at decode time (`5x0→3x0`, `6x0→4x0`, `1x0/2x0/Ax0→no-op`, `EA0/EB0→no-op`) remove the other reuse paths (`modules/libxmp/src/loaders/common.c:399-418`; `src/effects.c:41-67,214-241,297-357`) |
| Playback rate | Original EOS requested 44,000 Hz; port is pitch-correct at 44,100 Hz |

**Mandatory (M):** classic `14CH` MOD parse/validate; 31 sample headers with
big-endian length/loop fields; 4-byte cell decode with the exact loader quirks
above; effect families `0,1,3,4,6,A,C,E(9/A/B),F` plus the small mandatory effect
memory subset (`3xx`, `4xx`, shared `Axx`/`6xx`); 36-entry Amiga period table;
speed/BPM clock; linear interpolation with forward-only loops; 14-channel stereo
downmix with pan, ramp and anti-click; ModPos `(order<<8)|row` and loop wrap;
deterministic seek by tick; headless advancement.

**Optional (O):** general ProTracker/Multichannel MOD signatures; 16-bit
samples; bidirectional/reverse/sustain loops; volume/pan envelopes; spline
interpolation; per-channel filters; endpoint-padding-compensated sync;
device-loss recovery; keyframe-based O(log n) seek; SIMD mixer; XM/IT/S3M
loading (which would bring envelopes and volume columns with it).

**Unnecessary today (U):** every libxmp format loader beyond MOD; depackers;
ADLIB/OPL emulation; volume-column and dual-effect semantics; ST3-style shared
effect-memory macros, S3M arpeggio memory and ULT tone-porta note memory;
reverse/sustain loop paths; arbitrary sample rates; dynamic allocation and
plug-in architectures. These are precisely the sources of libxmp's build cost
and attack surface.

> **Documentation correction required.** `docs/ASSET_FORMATS.md:542,545`,
> `docs/KNOWN_DIFFERENCES.md:416-417`, and `docs/RECONSTRUCTION_PLAN.md:157-158`
> claim 7,046 B of samples and 233,984 B of inert trailing data. Direct parsing
> and `docs/history/ASSEMBLY_MIGRATION_PHASE2.md:104-106` show 241,030 B of
> samples and **zero** trailing bytes. Any engine sizing work must use the
> measured values. `reference/dosbox/modtimeline.py:101-102` also contains stale
> part-start constants (`0x1200`, `0x2640`); the authoritative boundaries are
> in `port/demo/voodka/timeline/scene_catalog.def:1-8`.

### 1.6 Limitations of the current arrangements

- **libxmp:** large format-agnostic surface; global context serialized by a
  critical section; `xmp_play_buffer` couples decoding, mixing and rendering,
  making per-stage differential testing awkward; seek is via coarse
  position/row/time APIs rather than the tick-indexed timeline the demo uses;
  no project ownership of numerical behavior.
- **Shipped NASM engine:** fixed profile and capacities, O(n) seek replay,
  render-buffer (not audible) ModPos, no device-loss recovery, no XM/16-bit
  support. These are intentional, documented scope limits
  (`pcm_mixer.asm:1-7`, `docs/ENGINE_DEMO_TOOLSET_ARCHITECTURE.md:684-707`).
- **Shared weakness:** the tempo ±0.5 % and drift ±250 ms checks exist in
  `audio_libxmp.cpp:559-599` but are not documented as acceptance criteria in
  `docs/`; this plan proposes adopting them explicitly (Section 5.3).

### 1.7 Playback-semantics audit (what libxmp actually does here)

Understanding *why* libxmp produces the golden bytes matters more than copying
its code. The `14CH` signature selects `TRACKER_FASTTRACKER2` and 14 channels
(`mod_load.c:557-568`); event decoding therefore goes through
`libxmp_decode_protracker_event` (`mod_load.c:836-843`, `loaders/common.c:383-397`).
For channels > 4 the loader sets `QUIRKS_FT2 | QUIRK_FTMOD` and `PERIOD_AMIGA`
(`mod_load.c:1073-1077`). `QUIRK_ST3BUGS`, `QUIRK_ARPMEM`, `QUIRK_VOLPDN` and
`QUIRK_RTONCE` are **not** set, so all ST3/S3M-specific memory macros in
`effects.c:41-67` are inert.

Required memory semantics are limited to:

| Effect | Behavior | Source |
| --- | --- | --- |
| `3xx` tone portamento | Reuse last nonzero speed (`SETONLY`) plus a persistent slide toward the target note | `effects.c:214-234` |
| `4xx` vibrato | Reuse last nonzero depth/rate; zero fields must not clobber the LFO | `effects.c:236-241` |
| `6xx` / `Axx` | The `6xx` parameter is a *volume slide*, sharing `xc->vol.memory` with `Axx`; with `QUIRK_FINEFX` set, `x`/`y` fine forms apply | `effects.c:255-257,297-357` |
| `E9/EA/EB` | Immediate retrig / fine volume up / down; no reuse because `EA0`/`EB0` are cleared at decode | `effects.c:424-439`, `common.c:414-417` |

`0xx`, `Cxx`, `Fxx` and `8xx` require no memory. Bidirectional/ping-pong and
sustain loops, and all envelope machinery, are absent from this format and from
the golden output; implementing them would be untestable speculation (Section
2.8).

### 1.8 Output-device, timing-resolution and robustness baseline

**Two output paths with different policies:**

| Property | Reference C++ stream | Shipped NASM worker |
| --- | --- | --- |
| Format admission | 8,000–192,000 Hz but channels must be 2, buffer 10–500 ms; S16 tried first, then IEEE F32; only exact `S_OK` accepted, closest-match rejected (`audio_pcm_stream.cpp:363-371,174-207`) | Exact `WAVE_FORMAT_PCM`, 44.1 kHz, 2 ch, 16-bit; only `S_OK` accepted (`audio_ring_worker.asm:75-82,249-264`) |
| Buffer | 60 ms at `:209-215`; half-buffer chunks `:306-309` | 60 ms (`engine_audio_wasapi_abi.inc:39`); up to 4,096 frames per callback (`audio_ring_worker.asm:345-360`) |
| Conversion | S16 `memcpy` or F32 `sample * 1/32768` (`:108-116`) | None; S16 copied directly |
| Failure | `DEVICE_UNAVAILABLE`, 15 s startup timeout (`:236-246,422-448`) | Typed endpoint/format/client/render failures (`engine_audio_wasapi_abi.inc:20-30`) |

The decoder must remain independent of these policies: it renders a fixed
44.1 kHz stereo S16 stream; device negotiation, chunking and conversion stay in
the host. Nothing in the core should depend on buffer duration or device clock.

**Robustness today:** only two hand-written malformed-MOD cases exist — a
flipped `14CH` signature (`engine_audio_module_contract_probe.cpp:140-146`) and
a one-byte truncation (`engine_audio_storage_probe.cpp:96-112`). There is no
fuzz harness or corpus anywhere under `port/`. The vendored libxmp fuzzers
(`modules/libxmp/test-dev/libxmp_fuzz.c`) are not in the CTest inventory and
disappear with the dependency, so a project-owned replacement is required
(Section 2.10).

**Performance evidence today:** the only recorded audio timing is the 0.68 s
`audio.oracle` run (`docs/history/ASSEMBLY_MIGRATION_PHASE2.md:45`). No cycles
per tick, cycles per mixed frame, seek latency or working-set numbers exist;
they must be established by `va.bench` (Section 5.4).

---

## 2. Proposed target architecture

### 2.1 Goals and non-goals

**Goals**
1. Zero external audio dependency in the repository, including build-time.
2. Project-owned, documented numerical semantics for every stage.
3. Bit-identical output to the frozen libxmp golden corpus on the real asset.
4. Byte-identical ModPos sequence, so scene timing is unchanged.
5. Deterministic, allocation-free, single-threaded core usable from both a
   C++ host tool and (potentially) the no-CRT production build.
6. Low-risk, reversible migration with per-stage gates.

**Non-goals**
1. Replacing the shipped NASM engine in this migration.
2. General tracker format support.
3. Changing audible output, tempo, sample rate, or the sync contract.
4. Introducing any external library or runtime dependency.

### 2.2 Component map and data flow

```
                     ┌────────────────────────────────────────────┐
                     │ voodka_audio_native (freestanding C99)     │
  borrowed module ──▶│  va_module   parse/validate/inventory      │
  bytes + capacity   │  va_sequence tick clock, order/row, speed  │
                     │  va_effect   mandatory effect set          │
                     │  va_channel  14 channel states             │
                     │  va_mixer    fetch/interp/pan/downmix       │
                     │  va_timeline tick→frame, ModPos, seek index │
                     └───────┬──────────────────────┬──────────────┘
                             │ va_render_tick()     │ va_query()
                             │ state records        │ modpos/seconds
              ┌──────────────┴──────────┐    ┌──────┴─────────┐
              │ va_xmp_compat (shim)    │    │ host adapter   │
              │ subset of xmp_* API     │    │ (reference exe)│
              └──────────────┬──────────┘    └──────┬─────────┘
                             │                      │
        existing probes and audio_libxmp.cpp unchanged source
                             │                      │
                  existing Engine PCM stream / WASAPI sink
```

The core is a **pure function of (module view, initial state, tick index)**.
No file I/O, no OS calls, no globals, no heap. The host owns memory, threading,
and time. This removes the libxmp critical section by construction: each
player instance is private to the calling thread.

### 2.3 Source organization (proposed, new files only)

```
port/engine/core/audio/native/
    voodka_audio.h          public C ABI, versioned records, static_asserts
    va_internal.h           private layouts and constants
    va_fixed.h              integer/fixed-point helpers; no libm, no CRT
    va_module.c             parse + validate + inventory/histogram
    va_event.c              4-byte cell decode, period table, loader quirks
    va_sequence.c           order/row/tick clock, Fxx speed/BPM
    va_effect.c             mandatory effect dispatch
    va_channel.c            per-channel state machine
    va_mixer.c              interpolation, loops, ramps, pan, downmix
    va_timeline.c           per-tick frame/time/ModPos tables, seek lookup
    va_xmp_compat.c         xmp_* compatibility shim (legacy consumers only)
port/engine/core/audio/native/README.md   numerical contract and provenance
port/tools/validate/va_conformance_probe.c
port/tools/validate/va_bench_probe.c
```

`va_xmp_compat.c` is a migration aid, deliberately isolated: once all call
sites move to `voodka_audio.h`, it is deleted. It must not grow beyond the
twelve calls listed in Section 1.2.

### 2.4 Public interfaces (sketch)

```c
/* All records are caller-allocated, fixed-size, ABI-versioned. */
typedef struct va_module_view { uint32_t abi, size, bytes; const uint8_t *data; } va_module_view;
typedef struct va_limits      { uint32_t abi, max_patterns, max_ticks, max_frames; } va_limits;
typedef struct va_info        { uint32_t abi, channels, orders, patterns, samples,
                                rows_per_loop, modpos_per_loop, initial_speed,
                                initial_bpm, trailing_bytes; } va_info;

va_status va_parse(const va_module_view *, va_info *out, va_inventory *optional);
va_status va_player_init(va_player *, const va_module_view *, const va_config *);
va_status va_render_tick(va_player *, va_tick_state *out, va_frame_range *pcm);
va_status va_seek_tick(va_player *, uint32_t target_tick, uint32_t *reached);
va_status va_query(const va_player *, va_query_result *out);   /* modpos, seconds, tick */
```

Design rules:

- Every function takes an explicit context; no hidden state.
- Every record carries `abi_version` and `struct_size`; every entry validates
  both, matching the existing engine's discipline
  (`module_validate.asm:49-69`, `engine_audio_runtime.h:96-139`).
- The parser never allocates and never mutates the module bytes; the player
  only mutates its own context.
- `va_render_tick` emits exactly the existing 41-byte `AudioTickState` layout
  (`audio_tick_abi.h:9-38`) so existing probes can diff it unchanged.

### 2.5 Technical decisions and trade-offs

| Area | Options evaluated | Decision | Rationale |
| --- | --- | --- | --- |
| Language/runtime | C++17 with STL; C99 with CRT; freestanding C99 | **Freestanding C99**, no CRT, no libm, no exceptions | C++ cannot enter `VOODKA.exe`; freestanding C keeps Track P open without committing to it and simplifies host probes |
| Module ownership | Copy into heap; memory-map; borrowed view | **Borrowed immutable view**, ≤512 KiB, fixed descriptors | Matches `EngineAudioModuleView` (`engine_audio_contract.h:28-34`); zero allocation; trivially deterministic |
| Parser | Generic format registry; single-format strict parser | **Single-format strict parser** (`14CH` MOD) with explicit failure codes | The asset is the only one; strictness surfaces corruption instead of guessing; XM loader is a separate optional module |
| State representation | One struct per format; flat per-channel arrays | **Flat 14×fixed-size channel records** in the player context | Mirrors proven NASM layout; cache-friendly; no indirection; same sizes as `AudioLiveTrackerContext` (1,184 B) |
| Clock | Float seconds; QPC-derived; integer tick index | **Integer tick index** as the only authoritative cursor; frames derived by `110250/BPM` | Avoids cumulative drift; matches per-tick tables and `ModPos` publication |
| Timing math | x87 double (current NASM); integer fixed point (libxmp); float SIMD | **Integer fixed point in the new core**, with golden-vector reconciliation against both | Deterministic across compilers; float SIMD banned in exact path; x87 retained in shipped engine and not replaced here |
| Resampling | Nearest; linear; 4-tap spline | **16.16 linear interpolation**, guard byte = last sample; forward loops only | Mandatory fidelity target; spline is optional and not eligible for exact mode |
| Seek | Snapshot every tick; keyframes; replay from zero | **Replay from zero on the precomputed tick table** (O(n), ≤20,000 ticks) | Deterministic and already proven; keyframes are an optional later optimization, not a prerequisite |
| Threading | Global lock (libxmp); per-instance single-thread; lock-free shared player | **Per-instance single-thread**, host-owned atomics for published snapshots | Removes the libxmp critical section; no new concurrency bugs; aligns with existing producer/consumer split |
| SIMD | Scalar; SSE2; AVX2; GPU | **Scalar first**, measure, then optional integer SSE2/AVX2 behind a bit-exact gate; GPU rejected | 14 channels at 44.1 kHz is modest; float SIMD or GPU changes rounding and determinism; defer until profiling justifies it |
| Loop modes | Forward only; ping-pong; reverse; sustain | **Forward only**, 16.16 position with last-sample guard | All five loops in the asset are forward; other modes have no golden evidence (Section 1.7) |
| Envelopes | Full ADSR/pan/frequency envelope engine; none | **None in the core**; optional XM-only module behind `VA_ENABLE_XM` | MOD contains no envelope fields; libxmp writes fixed center pan (`mod_load.c:626`) |
| Effect memory | Generic ST3-style shared memory for every effect; minimal subset | **Minimal subset**: `3xx`, `4xx`, shared `Axx`/`6xx`; decode-time zero-param filtering | Matches the verified quirk set; avoids emulating inert ST3/S3M paths |
| Device/rate policy | Resample to device rate; expose device clock to core; fixed-rate core | **Fixed 44.1 kHz S16 stereo core**; host owns endpoint, format and buffer policy | Matches both current paths; makes output independent of device and buffer size; no drift feedback |
| Parser robustness | Permissive guessing; strict bounded validation + fuzzing | **Strict bounded validation plus a project-owned mutation corpus** | Two hand-written negative cases are insufficient; libxmp fuzzers vanish with the tree |
| Oracle strategy | Compare to libxmp live forever; freeze golden corpus then remove | **Freeze golden corpus first, then replace** | Once libxmp is deleted there is no independent oracle; frozen evidence must be checked in |
| Production backend | Swap now; keep NASM; add C backend alongside | **Keep NASM**; Track P is a separate decision | Preserves release audits and Phase 2 evidence; lowest risk |

### 2.6 Parsing, validation, and inventory

`va_parse` performs a single bounded pass over the borrowed bytes:

1. Reject null/short views (`<1084` B) and views above the 512 KiB cap.
2. Verify `data[1080..1084] == "14CH"`; derive 14 channels.
3. Validate song length 1..128; copy the 128-byte order table; derive pattern
   count from the highest referenced pattern; require 1..64.
4. Set all `patternRows[]` to 64 and `patternDataOffset = 1084`.
5. Parse 31 sample headers; big-endian length/loopStart/loopLength, each
   doubled; set loop flag only when `loopLength > 2`; compute sample data
   offset and total sample bytes; verify the view contains them; report
   `trailing_bytes` as informational, not an error.
6. Walk all cells; build the primary effect histogram with min/max parameters,
   exactly as `module_parser.asm:188-247` does.
7. Compute `rowsPerLoop = orders*64` and `modposPerLoop = rowsPerLoop*4`.

Failure codes must be stable and documented (single source of truth in
`voodka_audio.h`), mirroring the six codes in `module_validate.asm:96-124`.

### 2.7 Sequencer, effects, mixing, and timing

**Sequencer.** Speed 6 / BPM 125 defaults; read all 14 events on a row;
`Fxx` with `param < 0x20` sets speed, `>= 0x20` sets BPM, last writer on the
row wins (`tracker_sequencer.asm:127-172`). Row advance and tick count follow
the existing five-tick-per-row behavior for this asset.

**Effects.** Implement exactly the mandatory set of Section 1.5 with the
loader quirks of `tracker_event_decoder.asm:82-123`, the FT2 sine vibrato table
(`:1057-1063`), and the per-tick retrig behavior (`:679-707`). `E9x/EAx/EBx`
use the libxmp/FT2 extended meanings (retrig, fine volume up/down), which
match the NASM implementation; do not substitute generic ProTracker semantics.
Extended effects with zero parameter are cleared as libxmp does
(`modules/libxmp/src/loaders/common.c:399-418`).

**Effect memory.** Keep only one `porta_speed` and one `vibrato` memory field
per channel, plus one shared volume-slide memory value reused by `6xx`/`Axx`
(`effects.c:214-241,297-357`). Apply the zero-parameter rewrites during decode,
not during playback, so the player never sees a legacy `continue` nibble. Do
not implement ST3 shared-memory macros, S3M arpeggio memory, or ULT note memory:
their quirks are inactive for this module (Section 1.7). Each field lives in
the flat channel record, so player state stays ≤2 KiB and seek replay remains
deterministic.

**Loops and samples.** All looped samples are forward-only. Maintain a 16.16
position; on crossing `loopEnd`, subtract `loopEnd-loopStart` and rebuild the
fraction from the high-precision position, exactly as the proven NASM mixer
does (`pcm_mixer.asm:484-527`). One-shot voices deactivate at the end and are
discharged over `tickFrames/8` (`:633-721`). Bidirectional and sustain loops
are deliberately absent; adding them requires a new asset and a new golden
corpus.

**Envelopes and panning.** No envelope evaluation belongs in the core.
Per-channel stereo pan is mixer policy with the FT2 default `[0,255,255,0]`
(`tracker_effects.asm:1041-1043`), not instrument metadata. If XM support is
later enabled, envelopes arrive with that module behind `VA_ENABLE_XM` and are
validated against a new corpus; they must never become a conditional cost in
the exact path.

**Mixing.** For each active channel: derive step from the Amiga period and
fixed-point bend; fetch two adjacent 8-bit samples with a last-sample guard;
linear-interpolate with the 16.16 fraction; apply per-channel L/R levels
(`L = vol*16*(256-pan)`, `R = vol*16*pan`, FT2 default pan `[0,255,255,0]`);
apply ramp/anti-click levels; accumulate into 32-bit stereo; downmix with
`>> 11` and clamp to `[-32768,32767]`. All intermediate results are integers;
the exact constants are frozen in `va_fixed.h` by golden-vector reconciliation
(G5/G6 below).

**Timing and sync.** The authoritative cursor is `tick_index`. `ModPos` is
looked up from the tick table (`(order<<8)|row`, `audio_runtime_storage.asm:
127-157`) and made monotonic by adding `modposPerLoop` on wrap
(`audio_libxmp.cpp:305-318`). Elapsed seconds are derived from PCM frames, not
wall clock (`audio_runtime_query.asm:72-81`). The engine never invents timing
compensation: changing the queued-vs-audible contract is a separate,
hardware-measurement task (`docs/ARCHITECTURE_ASSESSMENT.md:231`).

### 2.8 Optional XM capability — explicitly not in this migration

If a future asset requires true XM, add `va_xm_load.c` behind
`VA_ENABLE_XM=1`, with its own parse gate and new golden corpus: 17-byte
header + 20-byte module header, pattern headers with packed 5-byte events and
volume column, 31/128 instrument headers with volume/panning envelopes and
sample points, 8/16-bit samples, and XM effects/filters. Acceptance requires a
real XM asset and a new recorded baseline. Implementing this now would add
unvalidatable complexity and is classified **unnecessary** for the current
soundtrack.

### 2.9 Device-, rate- and buffer-independent output

The core renders a fixed 44.1 kHz, stereo, interleaved S16 stream and knows
nothing about WASAPI, endpoint IDs, buffer duration or format negotiation.
Consequences:

- **Sample-rate independence:** the tick duration is
  `tickFrames = rate * 2500 / BPM`. With `rate = 44100` this is
  `110250/BPM` (`tracker_effects.asm:850-853`). If a future profile needs a
  different rate, it is a new `va_config` value with its own golden corpus, not
  a change to device handling. No resampler is needed because the endpoint is
  never asked to play at a rate the core did not generate.
- **Buffer-size independence:** `va_render_tick` produces whole ticks into a
  caller-provided frame range. The host chunks them into either the C++ stream's
  half-buffer slices (`audio_pcm_stream.cpp:306-309`) or the NASM worker's
  4,096-frame cap (`audio_ring_worker.asm:345-360`) without changing decoder
  state. Ramp/anti-click history is carried in caller-owned state so no chunk
  boundary creates a discontinuity.
- **Device independence:** the audio device clock never feeds the sequencer.
  Elapsed seconds are derived from PCM frames (`audio_runtime_query.asm:72-81`);
  pause freezes the tick index and feeds silence; headless mode synthesizes
  frame counts from QPC with the same tick math. Rendering speed cannot alter
  musical position.
- **Clipping prevention:** accumulation is 32-bit stereo, downmixed with
  `>> 11` and clamped to `[-32768,32767]` (`pcm_mixer.asm:737-772`). End-to-end
  peak and absolute sample sum are golden-corpus checks; no dynamic gain is
  applied.

### 2.10 Parser robustness and malformed-input strategy

`va_parse` must never read outside the borrowed view or trust a header-derived
length. Required properties:

1. Every length, offset and count is validated before use; `patternCount`,
   `sampleDataOffset` and `totalSampleBytes` are computed in 32-bit with
   overflow guarded by the 512 KiB cap.
2. All 128 order entries are range-checked; the pattern count is derived from
   the highest reference and bounded to 1..64.
3. Sample loop start/end are clamped to sample length; a loop is set only when
   `loopLength > 2` and `loopEnd > loopStart`.
4. Every failure returns one stable, documented status code and leaves the
   output record cleared; no partially initialized player is observable.
5. A project-owned mutation harness (`va.conformance`, Section 5.2) generates
   deterministic truncations, single-byte flips at header/order/sample/pattern
   boundaries, absurd lengths and zero-length loops, asserting either a
   documented error or a successful bounded parse with no out-of-bounds read.
   This replaces the libxmp fuzzers that disappear at G9.

---

## 3. Compatibility and synchronization requirements

1. **Audible characteristics:** PCM output is compared byte-for-byte against
   the frozen libxmp corpus, not by ear. Recorded baselines:
   `audio.oracle` 11,617,219 frames, FNV-1a `1BE9D4F5B3744B32`;
   `audio.mod_pcm` 11,613,525 frames, FNV-1a `18C7451650A7C772`
   (`docs/BUILDING.md:560-575`). The two frame counts differ because one uses
   `xmp_play_buffer` and the other drives direct ticks; keep both and do not
   merge them without an explicit reconciliation gate
   (`docs/history/ASSEMBLY_MIGRATION_PHASE2.md:261-266`).
2. **Timeline semantics:** identical `ModPos` sequence for every render chunk;
   terminal audio ModPos `0x2803`, final scene-requested ModPos `0x2708`
   (`docs/ENGINE_DEMO_TOOLSET_RUNTIME_BASELINE.md:26-32`).
3. **No cumulative drift:** integer tick indexing; no elapsed-time feedback
   into the sequencer. `audio_elapsed_us` stays informational.
4. **Determinism:** same module bytes + same tick index ⇒ same state and PCM
   on every run and every host, with no dependence on QPC, locale, or compiler
   floating-point mode.
5. **Headless validation:** with no WASAPI endpoint, advance by synthesized
   frame counts and keep ModPos moving, as today (`audio_libxmp.cpp:271-298`).
6. **Glitch avoidance:** preserve ramp/anti-click history across chunk
   boundaries (`AudioMixerHistory`), zero-fill on short reads, and never let
   the decoder block the render thread.
7. **Clipping:** keep the existing `>>11` downmix and clamp; no automatic
   gain normalization.
8. **Underruns:** zero is the pass condition for every audio gate
   (`docs/PORTING_NOTES.md:314-317`).
9. **Sample-accurate timing:** ticks are counted by integer index and rendered
   into whole frames; the same tick produces the same frame range regardless of
   host buffer size or device latency.
10. **Device and rate consistency:** identical PCM and ModPos with S16 or F32
    endpoints, 10 ms or 500 ms buffers, and with no device at all; all endpoint
    differences remain in the host layer (Section 2.9).
11. **Playback semantics:** forward loops, mandatory effect memory subset and
    decode-time quirk filtering must reproduce the golden tick states; no
    envelope or bidirectional-loop paths are introduced.
12. **Robustness:** all malformed inputs terminate with a documented status, no
    hangs, no reads outside the view, and no state leakage into a subsequent
    parse on the same context.

---

## 4. Migration strategy

### 4.1 Component boundaries

| Boundary | Contract | Rule |
| --- | --- | --- |
| `voodka_audio.h` ↔ host | Versioned C records, borrowed module view | No OS types in the core; host translates |
| `va_xmp_compat.c` ↔ legacy call sites | Subset of `xmp_*` | Temporary; delete after G8 |
| Native engine ↔ probes | Emits existing ABI records | Probes continue to compare against frozen golden, not a live library |
| Native engine ↔ shipped product | **None in this migration** | Production NASM closure unchanged |
| XZ sources ↔ libxmp tree | Source copy with MIT notice | Internalize, then remove include paths |

### 4.2 Coexistence mechanism

Add a CMake option `VOODKA_AUDIO_ORACLE_BACKEND` with values `libxmp` (default
until G7) and `native`. Probe targets select either `xmp_static` or
`voodka_audio_native` plus `va_xmp_compat`. Both configurations build from the
same sources and run the same CTests. This allows A/B comparison on the same
commit and instant rollback by flipping the option. Keep both backends for at
least one full validation cycle; remove `libxmp` only at G9.

### 4.3 Implementation stages and gates

| Gate | Scope | Depends on | Acceptance criteria | Validation |
| --- | --- | --- | --- | --- |
| **G0 — Freeze evidence** | Check in the current `audio_oracle_report.txt`, PCM hashes, row-trace hash, effect histogram, tick-state dump, per-scene ModPos boundaries and the `--audiocheck` thresholds. Add a checksum manifest. | — | Every artifact reproducible from the current tree with libxmp backend. | `ctest -R 'audio.oracle\|audio.mod_'` with default backend; hash manifest verified. |
| **G1 — Internalize XZ** | Copy `xz_dec_lzma2.c`, `xz_dec_stream.c`, `xz.h` and the MIT notice into `port/engine/core/assets/xz/`; update include paths and `xz_crc32_minimal.c`. | G0 | `voodka_engine_xz` no longer references `modules/libxmp`; VPK1 decode bytes unchanged; PE imports unchanged. | Full build; `engine.audio_storage`, asset/payload probes; `port/package_release.ps1` import audit. |
| **G2 — Core skeleton** | Add `voodka_audio.h`, `va_fixed.h`, empty `va_*` implementations and the compat shim; wire CMake option. | G0 | All targets compile; native backend links without CRT/libxmp; ABI `static_assert`s pass. | Build with `VOODKA_AUDIO_ORACLE_BACKEND=native`; `abi.*` CTests. |
| **G3 — Parser parity** | `va_module.c`, `va_event.c`, mutation corpus. | G2 | Inventory, sample table and 16×2 effect histogram equal the G0 baseline; every malformed case returns a documented code with a cleared record; no out-of-bounds read under the mutation corpus. | `audio.mod_parse`, `engine.audio_module_contract`, `va.conformance`; golden diff. |
| **G4 — Row/timing parity** | `va_sequence.c`, `va_timeline.c`. | G3 | Row trace FNV `E827FA024D5B7867`; 2,688 transitions; initial speed/BPM 6/125; per-tick ModPos table equal; forward-only loop boundaries equal. | `audio.mod_trace`, `audio.mod_events`, `audio.mod_voices`. |
| **G5 — Tick-state parity** | `va_channel.c`, `va_effect.c` incl. `3xx`/`4xx`/`Axx`-`6xx` memory. | G4 | 41-byte tick states identical to G0 dump for all 13,440+ ticks; effect edge cases and zero-parameter quirk rewrites match; no envelope/reverse-loop paths present. | `audio.mod_ticks`, `audio.live_tracker`. |
| **G6 — PCM parity** | `va_mixer.c`. | G5 | Both PCM streams byte-exact to the G0 FNV hashes; first-1 s and first-10 s hashes equal; peak/sum equal. | `audio.mod_pcm`, `audio.mod_stream`, `audio.live_ring`. |
| **G7 — Reference path switch** | Point `audio_libxmp.cpp` consumers at the native backend; rename tests/messages without changing behavior; add device/format mismatch and buffer-size tests. | G6 | `VOODKA_REFERENCE.exe --libxmp-audio --audiocheck 3` unchanged; scene seeks reach identical ModPos; headless mode works; PCM/ModPos identical across S16/F32 and 10/60/500 ms configurations. | `audio.reference_libxmp_selfcheck`, `audio.reference_libxmp_headless_selfcheck`, `engine.audio_pcm_stream_contract`, scene CTests. |
| **G8 — Full differential run** | Native backend as the only oracle; remove compat shim from probe call sites. | G7 | Entire Unit + Integration audio set green; terminal ModPos/counters match G0; no underruns; benchmark within budget. | `.\port\build.ps1 -Config Release -Test -TestSuite All`; G05 full run. |
| **G9 — Dependency removal** | Remove `add_subdirectory(modules/libxmp)` and the vendored tree; update audits, docs and static strings. | G8 | No `xmp_*` imports/symbols in any target; forbidden-dependency audit clean; release ZIP unchanged in content. | `port/verify_production.ps1`, `port/package_release.ps1`, clean build from scratch. |
| **G10 — Optional Track P** | Decide on a native C backend for `VOODKA.exe`. | G9 + new requirement | Explicit architecture review; full Phase 2 gate chain re-run; no-CRT closure preserved. | Separate plan; **not authorized by this document**. |

### 4.4 Final cleanup

- Delete `modules/libxmp/`, update `AGENTS.md`, root `README.md`, `docs/BUILDING.md`
  and the ENGINE_DEMO_TOOLSET inventory/symbol docs (full list in Section 8).
- Remove the `--libxmp-audio` CLI spelling or keep it as a deprecated alias with
  a truthful log message; do not leave a flag that claims a removed backend.
- Replace the diagnostic string `"libxmp reference path is unavailable in
  VOODKA.exe"` (`port/platform/audio_dispatch.asm:42`) with backend-neutral
  wording.
- Fix the documentation errors listed in Section 1.5.

---

## 5. Testing and benchmarking strategy

### 5.1 Golden corpus (create at G0)

Store under `port/tools/validate/golden/`: module inventory report, sample and
effect tables, row trace, per-tick state dump, both PCM streams with FNV
hashes, per-scene ModPos boundary list, and the measured timing report. Include
a `SHA256SUMS` manifest. The corpus, not a live third-party library, becomes
the regression oracle after G9.

### 5.2 Test tiers

| Tier | Scope | Deterministic? | Examples |
| --- | --- | --- | --- |
| 1 — Unit/core | Parser bounds, fixed-point helpers, event quirks, effect memory, seek lookup, repeat-run determinism | Yes, no device | `engine.audio_module_contract`, new `va.conformance` |
| 1b — Robustness/fuzz | Deterministic mutation corpus: truncation at every structural boundary, flipped magic/order/sample/pattern bytes, absurd lengths, zero-length loops | Yes, no device | `va.conformance --fuzz`, `engine.audio_storage` |
| 2 — Offline differential | Module inventory, row/tick/voice state, PCM/stream hashes, per-effect parameter vectors | Yes | `audio.oracle`, `audio.mod_parse`, `audio.mod_trace`, `audio.mod_events`, `audio.mod_voices`, `audio.mod_ticks`, `audio.mod_pcm`, `audio.mod_stream` |
| 3 — Live integration | Reference playback, WASAPI, pause/seek, full timeline, headless and timeline replay | Requires desktop/WASAPI | `audio.live_*`, `audio.reference_libxmp_*`, G05 full run, `--audiocheck`, `VOODKA_NOAUDIO`, `--timeline-replay-fast` |
| 3b — Output abstraction | S16 vs F32 endpoint, 10/60/500 ms buffers, injected format mismatch and device absence, padding/chunk contracts | Partly injectable | `engine.audio_pcm_stream_contract`, `audio.wasapi_asm_probe`, `audio.assembly_audio_fail_device`, new format-injection tests |
| 4 — Benchmark | Parse time, cycles/tick, cycles/output frame, seek time, footprint | Host-dependent | `va.bench` |

Perceptual regression is a Tier-2 adjunct, not a replacement for hashes: compare
peak amplitude, absolute sample sum, and short-window FNV before any subjective
listening, and record any tolerated deviation with its numerical bounds.

### 5.3 Measurable acceptance criteria

| Metric | Target | Source / status |
| --- | --- | --- |
| Module inventory | Exact match to G0 (14 ch, 42 orders, 39 patterns, 31 instruments, 25 non-empty, 5 loops, 0 trailing) | Measured asset facts |
| Row trace | FNV-1a `E827FA024D5B7867`, 2,688 transitions | `docs/history/ASSEMBLY_MIGRATION_PHASE2.md:75` |
| PCM stream A | 11,617,219 frames, FNV-1a `1BE9D4F5B3744B32` | `docs/BUILDING.md:560-565` |
| PCM stream B | 11,613,525 frames, FNV-1a `18C7451650A7C772` | `docs/BUILDING.md:570-575` |
| Terminal ModPos | audio `0x2803`; final scene-requested `0x2708` | `docs/ENGINE_DEMO_TOOLSET_RUNTIME_BASELINE.md:26-32` |
| Underruns / fill failures | 0 | `docs/PORTING_NOTES.md:314-317` |
| Tempo ratio | 1.000 ±0.5 % | Implemented in `audio_libxmp.cpp:559-599`; **propose documenting** |
| Drift | ±250 ms over a 20 s `--audiocheck` | Same source; **propose documenting** |
| Monotonic ModPos | No decreases except after a verified seek | `audio_libxmp.cpp:559-599` |
| Frame pacing | ~70 Hz, no interval >100 ms; ~70.17 fps in G05 | `RUNTIME_BASELINE.md:26-32` |
| Parse time | ≤2× the recorded libxmp oracle time (0.68 s) | `docs/history/ASSEMBLY_MIGRATION_PHASE2.md:45` |
| Memory | Core owns 0 bytes; player context ≤2 KiB; no per-tick allocation | Architecture requirement |
| Scene boundary agreement | ≤0.3 s vs G05 boundaries | `docs/history/ASSEMBLY_MIGRATION_PHASE2.md:782-785` |
| Parse CPU | Median ≤1.36 s, p95 ≤2.0 s on the benchmark host; no allocation in `va_parse` | Derived from the 0.68 s baseline; `va.bench` |
| Mix CPU | ≥44,100 output frames/s with ≥10× real-time headroom on the benchmark host; cycles/frame recorded, not asserted, until baseline exists | `va.bench`; architecture requirement |
| Seek latency | Full replay to terminal tick ≤ one frame budget at 70 Hz (≈14 ms) or documented as an explicit exception | Current O(n) replay design |
| Working set | Core + player ≤2 KiB; no growth over a full 263 s playback | `va.bench` repeated-run check |
| Effect memory vectors | All `3xx`/`4xx`/`6xx`/`Axx` reuse cases equal G0 tick dump | `audio.mod_ticks`, `va.conformance` |
| Malformed input | 100 % of mutation cases return documented status; zero out-of-bounds accesses | `va.conformance --fuzz` |
| Endpoint consistency | Identical PCM hashes and ModPos sequence for S16/F32 and 10/60/500 ms buffer configurations | Tier 3b tests |
| Loop semantics | Five looped samples, forward only; zero bidirectional/sustain flags in inventory | G0 golden inventory |

### 5.4 Benchmark procedure

Run `va.bench` on the same host for both backends, report median/p95 over ≥20
runs: parse+validate time, ticks/s, output frames/s, cycles per mixed frame,
seek-to-tick latency, allocation count and peak working set. Measure a full
263 s playback with deterministic tick generation (no device) so results are
comparable across runs. Repeat the Tier 3b matrix (S16/F32, 10/60/500 ms
buffers, device absent) and assert identical PCM hashes and ModPos sequences in
each case. Record results in `docs/ENGINE_DEMO_TOOLSET_INVENTORY.md`. SIMD is
justified only if the scalar mixer exceeds the frame budget, dominates ≥20 % of
measured mix time, and the integer SIMD path passes the same golden diff.

---

## 6. Risks and mitigations

| Risk | Impact | Mitigation |
| --- | --- | --- |
| Request premise (libxm/XM) is wrong | Wasted implementation of unused APIs | Section 0; get explicit sign-off on Track R vs Track P before G2 |
| libxmp quirks are implicit in golden output | Parity failures late in the migration | G0 freezes granular per-stage dumps; G3–G6 gate each stage separately |
| Integer vs x87 rounding differences | PCM hash mismatch | Reconcile constants in `va_fixed.h` at G5 with golden vectors; ban float in the native core |
| E-effect semantics misread | Audible difference | Use libxmp's extended mapping (`effects.c:383-455`), not generic ProTracker; verify E93/EAx/EBx vectors |
| Golden corpus becomes stale | False regressions | Checksum manifest; regenerate only with a reviewed, recorded reason |
| No independent oracle after G9 | Undetectable drift | Keep frozen corpus plus the untouched NASM engine as a second implementation to diff against |
| XZ source removal breaks production decode | Shipped exe cannot unpack assets | G1 is first and independently validated; keep MIT notice and provenance |
| CLI/test names still say `libxmp` | Confusing, misleading diagnostics | G7/G9 rename; audit `grep -r libxmp` before release |
| Production closure violated by accidental C++ link | Release audit failure | Keep native core in a separate static lib; `verify_production.ps1` and PE import audit at every gate |
| Scope creep into XM/general formats | Unvalidatable complexity, schedule risk | `VA_ENABLE_XM=1` gated behind a real asset; classify as optional (Section 2.8) |
| Wrong loop/envelope assumptions | Silent fidelity loss with no golden evidence | Forward-only and no envelopes are established from loader source (Section 1.7); assert both in G3/G5 |
| Effect-memory emulation too broad | Inert ST3/S3M quirks change output | Implement only `3xx`, `4xx`, shared `Axx`/`6xx`; keep zero-param filtering in decode |
| Device/buffer differences leak into decoder | Perceptible timing change on some endpoints | Fixed-rate core; host owns negotiation and chunking; Tier 3b matrix at G7 |
| Parser accepts malformed input differently | Crash or divergent error behavior after libxmp removal | Strict bounded validation plus `va.conformance --fuzz`; stable status codes |
| No CPU/memory baseline | Performance regressions undetectable | Establish `va.bench` baseline before G9; record in inventory doc |
| Documented asset facts are wrong | Incorrect capacities and test expectations | Use measured values; fix the three docs at G9 |

---

## 7. Granular implementation checklist

Priorities: **P0** required for dependency removal; **P1** required for long-term
maintainability; **P2** optional enhancement. Column meanings: **Scope** is the
bounded work, **Depends** lists prerequisite item IDs, **Acceptance criteria**
is both the expected outcome and its measurable definition, and **Validation**
is the command or procedure that proves the outcome.

| # | Pri | Item | Scope | Depends | Acceptance criteria | Validation |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | P0 | Sign off migration scope | Confirm Track R only; explicitly defer Track P and XM | — | Written decision recorded in this doc's status section | Review |
| 2 | P0 | Freeze golden corpus (G0) | Capture all artifacts and SHA manifest | 1 | All listed hashes reproducible | `ctest -R 'audio.oracle\|audio.mod_'` |
| 3 | P0 | Document tempo/drift thresholds (G0) | Add ±0.5 % / ±250 ms to `docs/` | 2 | Thresholds documented as acceptance criteria | Doc review |
| 4 | P0 | Internalize XZ sources (G1) | Copy 3 files + MIT notice, update includes/CMake | 2 | No `modules/libxmp` path in `voodka_engine_xz`; decode bytes unchanged | Build + asset probes + PE import audit |
| 5 | P0 | Define `voodka_audio.h` | Versioned records, status codes, `static_assert`s | 1 | Header compiles standalone as C99 with no CRT | Compiler smoke test |
| 6 | P0 | Implement `va_fixed.h` | Integer helpers, constants, overflow guards | 5 | All operations provably bounded for 8-bit samples | Unit vectors |
| 7 | P0 | Implement `va_module.c`/`va_event.c` | Strict `14CH` parse, inventory, quirks | 5,6 | G3 criteria | `audio.mod_parse`, golden diff |
| 8 | P0 | Implement `va_sequence.c` | Tick clock, Fxx, row/order advance | 7 | G4 timing criteria | `audio.mod_trace` |
| 9 | P0 | Implement `va_channel.c`/`va_effect.c` | Mandatory effects, vibrato, retrig, ramps | 8 | G5 criteria | `audio.mod_ticks` |
| 10 | P0 | Implement `va_mixer.c` | Linear interp, loops, pan, downmix, history | 9 | G6 criteria | `audio.mod_pcm`, `audio.mod_stream` |
| 11 | P0 | Implement `va_timeline.c` | Tick→frame/time/ModPos, seek lookup | 8 | ModPos table identical to G0 | `audio.mod_trace`, seek probe |
| 12 | P0 | Implement `va_xmp_compat.c` | Twelve `xmp_*` entry points | 7-11 | Existing sources compile unchanged | Build with native backend |
| 13 | P0 | Add CMake backend option | `libxmp`/`native` selection per target | 12 | Both configurations build from one tree | `build.ps1` both ways |
| 14 | P0 | Switch reference path (G7) | `audio_libxmp.cpp` via shim | 13 | Self-checks and scene seeks unchanged | `audio.reference_libxmp_*` |
| 15 | P0 | Remove shim from probes (G8) | Probes use `voodka_audio.h` directly | 14 | Full suite green | `-TestSuite All` |
| 16 | P0 | Delete vendored libxmp (G9) | Remove tree and build wiring | 15 | No `xmp_*` symbols/imports anywhere | `verify_production.ps1`, clean build |
| 17 | P0 | Fix asset documentation errors | Three docs + `modtimeline.py` constants | 15 | Measured values consistent everywhere | Doc review, script output |
| 18 | P1 | Backend-neutral diagnostics | Remove libxmp wording from logs/flags | 16 | No stale references | `grep -r libxmp` |
| 19 | P1 | Update doc index and ownership docs | `docs/README.md`, BUILDING, PORTING_NOTES, ARCHITECTURE_ASSESSMENT, ENGINE_DEMO_TOOLSET_* | 16 | Docs describe native oracle and NASM production accurately | Doc review |
| 20 | P1 | Add `va.conformance` unit + fuzz test | Mutation corpus, overflow, effect-memory vectors, determinism repeat | 7,9 | All cases deterministic; documented status for every malformed input; no OOB access | CTest, label `unit` |
| 21 | P1 | Add `va.bench` | Parse/tick/mix/seek timings and allocation count | 10 | Baseline and budget table populated in inventory doc | Benchmark report |
| 22 | P2 | Keyframe seek | O(log n) seek via periodic snapshots | 15 | Same reached ModPos, lower p95 seek latency | Benchmark + seek probe |
| 23 | P2 | Integer SIMD mixer | Optional SSE2/AVX2 path | 21,15 | Bit-exact vs scalar; ≥20 % faster | Benchmark + golden diff |
| 24 | P2 | XM loader behind `VA_ENABLE_XM` | New format module + new corpus | 15 + new asset | Separate gate; not in current scope | New test suite |
| 25 | P2 | Track P evaluation | Consider native backend in `VOODKA.exe` | 16 + new requirement | Separate approved plan | Architecture review |
| 26 | P0 | Freeze loop/envelope semantics | Assert forward-only loops and zero envelopes in the golden inventory and core | 2 | Golden inventory records `XMP_SAMPLE_LOOP` only on 5 samples; no `aei/pei/fei` paths in `va_*` | `audio.mod_parse`, golden diff |
| 27 | P0 | Implement effect-memory subset | `3xx` speed, `4xx` vibrato, shared `Axx`/`6xx` slide; decode-time zero-param filtering | 9 | Every reuse vector equals G0 tick dump; no ST3/S3M memory fields | `audio.mod_ticks`, `va.conformance` |
| 28 | P1 | Verify device/buffer independence | Test S16/F32 endpoints and 10/60/500 ms buffers with identical decoder config | 14 | Identical PCM hashes and ModPos sequence in all configurations | Tier 3b tests |
| 29 | P1 | Inject device failure/format mismatch | C++ stream absence/mismatch injection mirroring `VOODKA_ASM_AUDIO_FAIL_DEVICE` | 14 | Typed `DEVICE_UNAVAILABLE`/`FORMAT_UNSUPPORTED`; zero device frames; no hang through 15 s timeout | New CTest, label `requires-wasapi` |
| 30 | P1 | Establish CPU/memory baseline | Run `va.bench` for libxmp and native on the same host before G9 | 21 | Median/p95 parse and mix figures recorded with no allocation during playback | Benchmark report |
| 31 | P1 | Headless/replay parity | Verify `VOODKA_NOAUDIO` and `--timeline-replay-fast` with native backend | 14 | ModPos sequence matches recorded timeline; self-check passes headless | `audio.reference_libxmp_headless_selfcheck`, timeline probes |
| 32 | P2 | Bidirectional/sustain loop support | Optional loop-direction handling in `va_mixer.c` | 15 + new asset | New golden corpus; zero effect on current asset | New test suite |
| 33 | P2 | Envelope engine | Optional `VA_ENABLE_XM` envelope/pan modules | 15 + new XM asset | New golden corpus; exact path unaffected | New test suite |
| 34 | P2 | Format-mismatch fuzz for endpoint paths | Extend Tier 3b with randomized padding sequences | 29 | No underruns beyond declared threshold; ModPos monotonic | CTest, label `requires-wasapi` |

Every item must be implemented as its own commit with the validation command
recorded in the commit message; no gate may be skipped or merged with the next.

---

## 8. Documentation impact list

Replacing the oracle (Track R) requires updates to:
`docs/README.md`, `docs/BUILDING.md` (`:20,83,85,130,140,358-363,560-575,660-677`),
`docs/PORTING_NOTES.md` (`:24,277-286`),
`docs/ARCHITECTURE_ASSESSMENT.md` (`:9,151,163-164,238`),
`docs/ENGINE_DEMO_TOOLSET_ARCHITECTURE.md` (`:345,681-682`),
`docs/ENGINE_DEMO_TOOLSET_SYMBOL_BOUNDARIES.md` (`:145-151,241-245`),
`docs/ENGINE_DEMO_TOOLSET_INVENTORY.md`,
`docs/ENGINE_DEMO_TOOLSET_RUNTIME_BASELINE.md` (`:74-118`),
`docs/KNOWN_DIFFERENCES.md` (`:28-29,412-417`),
`docs/ASSET_FORMATS.md` (`:542,545,554`),
`docs/ASSETS.md` (`:245-248`),
`docs/ENGINE_DEMO_TOOLSET_ASSET_BASELINE.md` (`:93`),
plus `AGENTS.md` and the root `README.md`. The `docs/history/` phase records are
provenance and should be left unchanged, with a supersession note added to the
index.

Track P would additionally touch `PORTING_NOTES.md:271-337`,
`KNOWN_DIFFERENCES.md:11-37`, `ARCHITECTURE_ASSESSMENT.md:201-207`,
`ENGINE_DEMO_TOOLSET_ARCHITECTURE.md:640-714`,
`ENGINE_DEMO_TOOLSET_SYMBOL_BOUNDARIES.md` native-audio symbols, and
`RECONSTRUCTION_PLAN.md:55,58`.

---

## 9. Open decisions requiring owner input

1. **Track R only, or also Track P?** This document recommends Track R only.
2. Keep `--libxmp-audio` as a deprecated alias or remove the flag outright?
3. Is byte-exact parity mandatory for both PCM streams, or is one sufficient?
   This document assumes both, because the two streams are deliberately kept
   as independent baselines.
4. Should the frozen golden corpus live in Git (larger diff, stronger
   evidence) or in the existing report infrastructure? This document assumes
   Git with a checksum manifest.
5. Accept the proposed ±0.5 % tempo / ±250 ms drift thresholds as documented
   criteria, or keep them implementation-private?
6. Confirm that forward-only loops and no envelopes are acceptable permanent
   scope limits (recommended: yes, unless a new asset arrives).
7. Designate the benchmark host and decide whether `va.bench` baselines are
   checked in as numbers or regenerated per release.

---

## 10. Evidence index (primary sources)

- Dependency and APIs: `port/CMakeLists.txt:989-1096,2218-2278`,
  `port/demo/voodka/reference/audio_libxmp.cpp:1-602`,
  `port/platform/CMakeLists.txt:65-126,179-189`, `modules/libxmp/CMakeLists.txt:2`.
- Shipped engine: `port/engine/core/audio/*`, `port/engine/platform/win32/audio_*.asm`,
  `port/platform/audio_dispatch.asm:41-59`, `docs/PORTING_NOTES.md:271-337`.
- Asset facts: `docs/ASSET_FORMATS.md:531-576`,
  `docs/history/ASSEMBLY_MIGRATION_PHASE2.md:43-119`,
  `docs/ENGINE_DEMO_TOOLSET_ASSET_BASELINE.md:93`, `music/amnezja2.mod`.
- Parity baselines and gates: `docs/BUILDING.md:560-590,660-677`,
  `docs/ENGINE_DEMO_TOOLSET_RUNTIME_BASELINE.md:26-32`,
  `docs/ARCHITECTURE_ASSESSMENT.md:201-207,231,243`.
- XZ reuse: `port/engine/core/assets/xz/CMakeLists.txt:10-18`,
  `xz_decoder_runtime.h:6`, `xz_crc32_minimal.c:6`.
- Loop/envelope/effect-memory semantics: `modules/libxmp/src/loaders/mod_load.c:557-568,592,600-632,836-843,1073-1077`,
  `modules/libxmp/include/xmp.h:180-260`,
  `modules/libxmp/src/loaders/common.c:383-419`,
  `modules/libxmp/src/effects.c:41-67,214-241,255-257,297-357,383-455`,
  `port/engine/core/audio/module_parser.asm:154-159`.
- Device/rate/buffer behavior: `port/engine/platform/win32/audio_pcm_stream.cpp:67-77,79-127,155-207,209-215,256-316,363-371`,
  `port/engine/platform/win32/audio_ring_worker.asm:75-82,249-264,345-360`,
  `engine_audio_wasapi_abi.inc:20-41`.
- Robustness/headless: `port/tools/validate/engine_audio_module_contract_probe.cpp:78-146`,
  `engine_audio_storage_probe.cpp:96-112`,
  `port/demo/voodka/reference/audio_libxmp.cpp:271-298`,
  `port/demo/voodka/timeline/timeline.cpp:124-182`, `timer_reference.cpp:70-77`.
