# Project Owned Tracker Audio: Implementation Record

**Status (2026-11-29):** Both native products use the same project-owned
tracker, mixer, transport ring, and WASAPI service. The vendored libxmp source,
playback path, and CMake links have been removed. The clean Release build,
complete 197-test matrix, and beginning-to-end production playback passed on
the validation host. Raw PCM comparison confirmed the native active stream is
byte-identical to the matching prefix of the historical `xmp_play_buffer`
capture; the capture adds 3,694 trailing zero frames at its duration ceiling.

This report is the as-built authority for the migration. The earlier proposal
in [AUDIO_ENGINE_ARCHITECTURE.md](AUDIO_ENGINE_ARCHITECTURE.md) recommended a
new freestanding C99 tracker. Source review found that the port already has a
project owned NASM tracker and mixer used by the shipped product, with granular
libxmp differential probes. Reusing that production implementation avoids a
second tracker, preserves the exact product's audio behavior, and removes the
dependency with less maintenance risk. This is an intentional architecture
change: no `va_*` C tracker or `xmp_*` compatibility shim was added.

## As Built

`VOODKA.exe` and `VOODKA_REFERENCE.exe` both call the same backend:

```text
embedded VPK1 module
  -> bounded Engine.Audio MOD validation and fixed storage
  -> project owned NASM tracker/effect sequencer
  -> project owned NASM PCM mixer with persistent ramp history
  -> bounded SPSC PCM + ModPos ring
  -> event driven Win32/WASAPI worker
```

The C++ reference host has a small adapter in
`port/demo/voodka/reference/audio_native.cpp`. It forwards lifecycle, seek,
position, pump, and self check calls to the existing audio backend. Timeline
replay remains a reference host policy layered over the backend ModPos. The
reference host no longer has a separate decoder, PCM callback, critical
section, or C++ PCM stream for tracker playback. The obsolete `--libxmp-audio`
and `--asm-audio` selectors have been removed from the product startup policy.

The audio profile remains intentionally narrow: the embedded 14-channel
FastTracker MOD, 8-bit signed samples, forward loops, 44.1 kHz S16 stereo,
integer tick indexing, and the established ModPos encoding. XM, IT, S3M,
arbitrary output rates, device-loss recovery, and keyframe seek are outside
this migration.

## Dependency Removal

The active runtime and build graph no longer links a tracker library. The
reference executable uses the same `vk_audio_backend_*` ABI as the exact
product. libxmp was kept through the live differential run, then its tracked
source tree and seven linked oracle/probe programs were removed. Captured PCM
and module reports remain as plain historical evidence in
`port/tools/validate/golden/libxmp_mod_baseline.txt`; they are not compiled or
loaded at runtime.

The embedded VPK1 payload also previously reused XZ Embedded files by source
path from the libxmp tree. Those decoder files and their CRC-32 support are now
owned under `port/engine/core/assets/xz/`. The copied decoder retains its
upstream public-domain attribution in `NOTICE.md`; no libxmp code or headers
are required to build it.

## Differential Evidence and Frozen Baselines

Before removing the oracle, the following live libxmp differential checks
passed against `music/amnezja2.mod`:

- Module summary, sample inventory, order/pattern/event decode and effect
  compatibility.
- All 2,688 row transitions, row voices, and 13,440 tracker ticks.
- The complete project mixer output for the direct tick stream.
- Live tracker state, persistent mixer continuity, and PCM/ModPos ring
  transport.

The checked in `audio_native_golden.txt` pins the project engine output. Its
SHA-256 is recorded in `golden/SHA256SUMS` and `audio.golden_manifest`
verifies the corpus. The independent historical libxmp report is also pinned
there. These two PCM reports describe different playback APIs and must not be
presented as the same stream:

| Output contract | Frames | FNV-1a 64 | Meaning |
| --- | ---: | --- | --- |
| libxmp `xmp_play_buffer` capture | 11,617,219 | `1BE9D4F5B3744B32` | Frozen 44.1 kHz capture to `ceil(total_time_ms * rate / 1000)` |
| Native tracker and mixer | 11,613,525 | `18C7451650A7C772` | Active direct-tick PCM; every byte matches the same-length prefix of the libxmp capture |
| Native PCM duration-aligned to capture | 11,617,219 | `1BE9D4F5B3744B32` | Native PCM followed by 3,694 zero frames; full capture is byte-identical |

The initial comparison reported different frame counts because the oracle
captures through libxmp's rounded `total_time_ms`, while the native direct-tick
mixer returns exactly the frames described by its final tick states. To
separate audio content from that capture horizon, I rebuilt the pre-cutover
oracle in an isolated worktree and dumped both streams. The 46,454,100 bytes of
native PCM match the first 46,454,100 bytes of the 46,468,876-byte libxmp
capture exactly. The remaining 14,776 bytes (3,694 stereo frames) are all
zero. The libxmp capture was also byte-identical with request chunks of 480,
1,323, 2,646, and 4,096 frames, covering small packets and the old WASAPI
buffer's half-buffer pattern.

`audio.native_golden` now checks the direct native frame count and hash, then
computes the duration-aligned hash by appending the measured silence count.
`audio.golden_manifest` verifies that the aligned frame count and hash agree
with the frozen libxmp report, and that the tail count equals the difference
between the capture and active frame counts. The libxmp implementation is not
needed to build or run these regression gates.

The asset is 381,890 bytes, has 241,030 sample bytes, five forward looped
samples, and no trailing data. The old 7,046-byte sample and 233,984-byte
trailing-data figures were stale and have been corrected in the relevant
active documentation.

## Robustness and Resource Review

Review of `module_parser.asm` found and fixed two malformed-input issues:

- Failed parses could leave a partially populated summary. Failure now clears
  the complete output record before publishing the error status.
- Sample loops could extend beyond their sample. Loop bounds now clamp to the
  sample length, and a loop flag is retained only for a valid length greater
  than two bytes.

`audio.native_conformance` uses immutable guarded input ending immediately
before `PAGE_NOACCESS`, checks deterministic repeated parsing and cleared
failure output, and covers 2,195 cases: 1,084 truncations, 1,084 header-byte
mutations, pattern edge cases, oversized sample rejection, and three loop
clamp cases. It passed after the fixes. `engine_audio_storage_prepare` also
rejects a null output descriptor before writing to it; its unit probe checks
null storage/config handling and verifies rejected inputs leave the descriptor
cleared.

Playback storage is fixed-capacity and preallocated in the Engine audio
service. Tracker and mixer hot paths allocate no memory. The live tracker
context is 1,184 bytes. The current benchmark process peak working set includes
the validation probe's full PCM capture buffer and is not a runtime-only
footprint measurement.

## Benchmark Baseline

Release measurements on a Ryzen 5 3600 host (12 logical processors), 20
samples after two warmups:

| Workload | Median | p95 | Notes |
| --- | ---: | ---: | --- |
| MOD parse, 500 iterations | 154.715 us | 170.265 us | Parser only |
| Full row/tick trace | 15.116 ms | 15.802 ms | Complete 2,688-row / 13,440-tick trace |
| Full direct PCM mix | 753.930 ms | 869.438 ms | 11.61 million stereo frames; about 350x real time at 44.1 kHz |
| Live tracker replay to terminal tick | 16.042 ms | 20.392 ms | Sequential seek/replay measurement |

The full replay p95 is above the nominal 14.3 ms 70 Hz frame budget. This is a
known O(n) seek limitation; keyframe seek remains optional and is not claimed
as complete. The benchmark's 59.06 MB private bytes / 61.68 MB peak working set
includes the probe's roughly 46 MB output vector and does not indicate that the
runtime service allocates that much memory.

## Validation Record

| Gate | Result | Evidence |
| --- | --- | --- |
| Release configure/build after cutover | **Passed** | `port/build.ps1 -Config Release -Test -TestSuite All` configured and rebuilt the source tree |
| Fresh isolated Release build | **Passed** | VS2026 / vendored NASM; `D:/Temp/voodka2_audio_clean_20261128_2233`; 197 targets, 563 configured source entries |
| Focused audio/ABI/payload/XZ tests | **Passed: 18/18** | CTest selection: native golden, manifest, parser conformance, audio module/storage contracts, XZ/VPK1/payload, ABI symbols/layout, reference isolation/startup/host, and audio dispatch/seek/lookup |
| Focused parity, golden, and malformed-input checks | **Passed: 3/3** | `audio.native_golden`, `audio.golden_manifest`, and `audio.native_conformance` passed after adding capture-time, frame-count, aligned-hash, and tail-length checks. |
| Full Unit + Integration + performance suite | **Passed: 194/197, 3 skipped** | Release build and full run on 2026-11-29; 472.03 s. Skips: CPU-renderer AVX2 checks (hardware AVX2/YMM state unavailable, 2) and `pal.repro` without archival P3/P4/P8 OMF inputs (1). No failures. |
| Full finite-buffer PCM content parity | **Passed** | Raw libxmp `xmp_play_buffer` capture and native direct-tick PCM compared byte-for-byte in an isolated pre-cutover worktree; native prefix matched exactly and all 3,694 extra capture frames were zero. Repeated libxmp captures at four chunk sizes matched byte-for-byte. The native golden and manifest tests now pin the active and duration-aligned streams. |
| Complete production playback | **Passed** | Fresh isolated `VOODKA.exe`; 17,585 timeline records, monotone frame/audio clocks, terminal ModPos `0x2803`, audio elapsed `251,220,952 us`, exit 0. Log: 11,079,684 WASAPI device frames, 0 underruns, 12,820 markers. Timeline SHA-256 `2A1B0FEA4B7E7C313DC243B4994812C0502C56C9AED1FD6DCF2CA63ADAD61F10`. |
| Executable-only package verification | **Passed** | `verify_production.ps1 -Config Release -PackageRun -FullRun -PackageRepeats 3`; three P4 package smokes and full natural playback passed. Verifier reported 17,650 records and terminal ModPos `0x2803`. |
| Fresh COFF and PE dependency boundary | **Passed** | Regenerated object report shows Reference `audio_native.obj` calling Demo-owned audio backend symbols; both fresh executables have no libxmp/xmp imports. `abi.demo_reference_isolation` passes in both clean and primary build trees. |
| Source/build dependency scan | **Passed** | `modules/libxmp` is absent on disk and from the Git index; no active `xmp_static`, `xmp.h`, old adapter, or removed CLI selector is present in the `port/` build/source graph. |

Do not treat the focused suite as full playback or endpoint qualification. The
full run must report wall duration, terminal ModPos, audio self-check metrics,
underruns/fill errors, and whether the machine's WASAPI endpoint was available.

## Actionable Checklist

| Item | Status | Evidence / remaining work |
| --- | --- | --- |
| Freeze libxmp oracle and native engine baselines | **Done** | `golden/libxmp_mod_baseline.txt`, `golden/audio_native_golden.txt`, SHA-256 manifest |
| Validate parser and MOD semantics against libxmp | **Done** | Live differential gates passed before removal; native golden now provides regression coverage |
| Harden malformed module parsing and storage initialization | **Done** | 2,195-case guarded conformance test and `engine.audio_storage` |
| Internalize the XZ decoder | **Done** | `port/engine/core/assets/xz`; XZ decode, embedded payload, and VPK1 tests passed |
| Switch reference playback to shared project engine | **Done** | `audio_native.cpp`; selector and duplicate libxmp runtime removed |
| Remove libxmp source, probes, and residual current build links | **Done** | Vendored source tree and seven obsolete C++ programs deleted; fresh CMake inventory, Reference COFF report, isolation test, and clean Release build show no linked dependency |
| Preserve full `xmp_play_buffer` PCM content | **Done** | Exact native active-stream prefix plus verified zero tail reproduces the full frozen capture; native golden and manifest tests pin both contracts |
| Verify audio endpoint, pause/seek, all scenes, and complete playback | **Passed on this host** | Full matrix includes live WASAPI control/seek/stress/long-run, eight-scene rendering, Reference audio self-checks, and clean full production run with zero underruns |
| Record final clean build and dependency scan | **Done** | Clean Release build, regenerated target/CTest and COFF reports, PE import scan, and active build/source scan are recorded above |

## Remaining Limitations

- The existing engine uses O(n) sequential replay for deep seeks; measured
  terminal replay p95 is 20.392 ms, above a 70 Hz frame budget.
- The direct native stream ends at the track's final tick, while the frozen
  `xmp_play_buffer` capture includes 3,694 trailing zero frames from its
  `total_time_ms` capture window. Tests compare both the active stream and the
  duration-aligned finite capture explicitly.
- Endpoint evidence applies to the validation host and current Windows device;
  it does not qualify other hardware or operating-system configurations.
- XM and other tracker formats, device-loss recovery, and keyframe seek are
  outside the current asset and migration scope.
