# Memory performance and ownership

Status date: 2026-11-28. This record covers the native x64 port. The archival
DOS source, shipped exact `VOODKA.exe` path, and read-only source/release mirrors
were not changed.

Some Reference-host playback measurements below predate the 2026-11-28 audio
cutover and record the removed libxmp path as historical provenance. The current
audio path and its allocation/runtime measurements are documented in
[`AUDIO_ENGINE_IMPLEMENTATION.md`](AUDIO_ENGINE_IMPLEMENTATION.md).

## Ownership and lifetime audit

| Resource | Owner and lifetime | Allocation behavior |
| --- | --- | --- |
| Legacy demo state and offsets | One 64 MiB Engine.Memory arena, released at platform shutdown | 16-byte-aligned, zeroing bump allocation; no per-object free |
| Reference VODKA archive | Demo content adapter | Validated in one staging vector, copied once into the arena on the first `loadInternalFile()`, then the staging capacity is released. `archiveBytes()` returns the arena view after that transition. |
| Enhanced renderer frame buffers | Renderer singleton | Vector capacities are resized at frame/configuration boundaries and retained across frames. Storage-budget checks cover persistent renderer buffers; temporary water scratch is an exception listed below. |
| Generated texture mips | Enhanced renderer cache | Allocated on cache miss and retained for reuse; cache lookup is guarded by a mutex. |
| WASAPI PCM conversion scratch | Audio stream thread | Sized once from the device buffer before playback and reused by every callback; no vector resize occurs in the callback loop. |
| Water field planes | Water-field state | Three vectors allocated at state creation. The worker validation API creates and joins threads per call; it has no production caller in the current port. |
| Spectral water state | Water-spectrum state | Frequency arrays and output arrays allocated at creation. Transform scratch is now retained in the state; FFT line scratch is a fixed stack array. The current application does not call this API. |

## Changes and measured results

### Release the reference archive staging copy

`archive_reference.cpp` previously retained the archive vector after copying the
same bytes into the arena. The adapter now preserves the byte length, switches
`archiveBytes()` to the arena-backed copy, and frees the staging vector after
the first successful arena load. Callers must reacquire `archiveBytes()` after
`loadInternalFile()` and stop using it after `platformShutdown()`.

The arena-prefix probe sampled `PROCESS_MEMORY_COUNTERS_EX::PrivateUsage`
immediately before and after `loadInternalFile()` in the same process. On this
Release build the archive size and vector capacity were 2,731,687 bytes:

| Source | Private bytes before copy | After copy | Change |
| --- | ---: | ---: | ---: |
| Baseline adapter | 70,823,936 | 70,823,936 | 0 |
| Staging released | 70,819,840 | 68,083,712 | -2,736,128 |

The process commit delta is 4,441 bytes above the vector capacity due to heap
and commit granularity. These are committed private bytes, not resident
working-set measurements. The probe also verifies that the post-load archive
view points at `arena + offset`, that its length survives the transition, and
that repeated loads return the same offset.

### Reuse spectral FFT scratch

`water_spectrum.cpp` used to allocate a copy of the frequency plane for every
evolve, then allocate a vector for each row and column in each of three 2D
inverse FFTs. At resolution 64 that is 385 heap allocations and 458,752
requested bytes per `vk_water_spectrum_evolve()`. The state now owns one
65,536-byte transform plane and uses a 128-element stack line buffer. After
state creation, `evolve()` performs no dynamic allocation. The one-off
roundtrip API also reuses stack line scratch instead of allocating a line for
each FFT row and column.

The Release `water_enhanced_bench --spectrum-only` benchmark uses two warmups
and 20 QPC samples per run. Two baseline/optimized runs on an AMD Ryzen 5 3600
(12 logical processors), with the same VS2026 Release configuration, produced:

| Variant | Run 1 median / p95 | Run 2 median / p95 | Output hash |
| --- | ---: | ---: | --- |
| Baseline | 10.450 / 12.660 ms | 9.601 / 10.524 ms | `6a9425b80bd5b776` |
| Reused scratch | 9.775 / 10.625 ms | 9.205 / 10.118 ms | `6a9425b80bd5b776` |

Across the two runs, the median of run medians changed from 10.026 ms to
9.490 ms (-5.3%); the median p95 changed from 11.592 ms to 10.371 ms (-10.5%).
The hash stayed identical. The API is not on current demo playback paths, so
these figures validate the water-spectrum utility rather than whole-demo FPS.
The 65,536-byte scratch is retained for the lifetime of a 64x64 state (262,144
bytes at the maximum supported 128x128 resolution); allocation churn falls to
zero during repeated updates.

## Existing frame-memory costs

The enhanced output-mode benchmark reports working-color capacity of 384,000,
1,536,000, and 6,144,000 bytes at render scales 1, 2, and 4. RGBA8 output adds
256,000 bytes at each scale. These are renderer buffer capacities, not measured
process peaks or DRAM bandwidth.

Two frame-path allocations remain candidates for a separate measured change:

- Indexed water rendering creates and zero-fills a temporary working-color
  vector in `endFrame()` whenever a frame has water commands. It is 384,000
  bytes at scale 1, 1,536,000 at scale 2, and 6,144,000 at scale 4. This
  temporary is currently outside the renderer's frame-storage budget.
- Water caustics creates a state and its fixed 64x40 float field (10,240
  bytes) for each enabled water command. The reference executable's current
  default enables caustics, so P2/P5/P7 water commands churn this memory during
  playback.

An attempted indexed-output bypass of the working-color vector was reverted:
the enhanced water capture check became nondeterministic and repeated P7 runs
could crash. Keep the scratch buffer until the indexed and true-color command
paths can share it without changing their ownership assumptions.

Adaptive AA reuses its candidate vectors but clears/assigns full logical-frame
arrays on each frame. Depth-tested frames clear their depth plane. These are
bandwidth costs rather than allocator churn. The sprite mip cache allocates on
miss and retains generated levels; renderer frame vectors retain capacity after
warmup. No custom allocator or extra abstraction was introduced.

### Natural reference playback sample

`VOODKA_REFERENCE.exe --renderer=enhanced --libxmp-audio --timeline <path>`
played the whole module and exited normally. The timeline contained 17,586
frames, ended at ModPos 9992 with audio time 245,479,000 us, and had no audio
clock or ModPos regression. The log recorded 17,602 compatibility presents,
zero enhanced-geometry presents, and zero renderer fallbacks; this run checks
timeline completion, memory behavior, and shutdown, not visible enhanced
geometry acceptance.

One-second `Get-Process` samples covered the full run (249 samples). Private
commit averaged 157,230,783 bytes (149.95 MiB) and peaked at 159,064,064 bytes
(151.70 MiB). Working set averaged 51,319,195 bytes (48.94 MiB) and peaked at
54,489,088 bytes (51.96 MiB). Process CPU time at exit was 630,156 ms. Sampling
can miss shorter peaks; these are whole-process values, including the committed
64 MiB arena, D3D resources, audio, and renderer storage.

## Validation and limits

- Release build used the repository's Visual Studio 2026 configuration and
  vendored NASM.
- The complete Release CTest registry ran 203 tests: all passed; AVX2-dependent
  CPU renderer checks and palette reproduction without its OMF inputs were
  skipped (three tests total, including the CPU performance check).
- Water spectrum, archive-prefix lifecycle, enhanced water capture/routing,
  all eight exact/reference scene captures, and renderer performance checks
  passed. The spectrum output hash is unchanged.
- The natural reference playback exited normally with a complete 245.479 s
  audio timeline and stable one-second process-memory samples.
- This pass measured process private commit, working set, and QPC utility time.
  It did not measure heap fragmentation, allocator lock contention, cache
  misses, DRAM bandwidth, or sub-second memory peaks. Windows hardware-counter
  access was unavailable in the earlier renderer profiling session; use a
  permitted ETW or hardware-counter setup for those metrics.
- The full playback used the reference executable. Exact DOS/EOS memory
  behavior, physical DOS hardware, audible endpoint sync, and visible enhanced
  geometry acceptance remain separate qualification gates.
