# Enhanced Renderer Multithreading Performance

Updated 2026-11-28. This report covers the native C++ renderer in
`VOODKA_REFERENCE.exe`. It does not change the shipped exact-only
`VOODKA.exe`, the original DOS source, or the audio and input worker lifecycles.

Natural-playback measurements below that specify silent libxmp timing are
historical renderer runs from before the 2026-11-28 cutover. The current
Reference host shares the project-owned tracker with exact VOODKA; see
[`AUDIO_ENGINE_IMPLEMENTATION.md`](AUDIO_ENGINE_IMPLEMENTATION.md).

## Execution model and changes

The enhanced renderer already owns a persistent `TileExecutor`. It starts its
workers when renderer settings are configured, lets the calling thread work
alongside them, and reuses them across frames. Each parallel stage publishes
one task function and a generation under a mutex, wakes the workers, and joins
the stage at one completion barrier. Renderer setup, scene transforms,
clipping, triangle preparation, and bin construction remain on the calling
thread; the exact renderer and the original ordered scene passes are
unchanged.

The executor now claims ranges of four or eight jobs from its shared atomic
cursor. The normal policy uses four when the stage has fewer than 2,048 jobs
and eight at or above that size. This keeps short stages responsive while
reducing atomic claims for large raster stages. Claiming stays dynamic, so
workers take another range when they finish early. The last range is bounded
without overflowing the task count. Benchmark-only controls can force batch
sizes 1, 2, 4, or 8; they are not exposed in the product command line.

Logical framebuffer resolve now uses the same pool for indexed AA downsample
and non-indexed color resolve when the surface has at least 32,768 logical
pixels and at least 32 two-row jobs. Each job owns two complete output rows,
so workers write disjoint cache-line ranges. Small surfaces and the scale-1
indexed row copy stay serial. Raster, resolve, and presentation remain
ordered behind their existing stage boundaries.

The benchmark can collect per-worker task counts and Windows thread CPU time.
Those cache-line-aligned counters are disabled during timed samples and
collected in separate diagnostic renders. Normal production builds do not
contain this instrumentation. No new per-frame threads, per-task locks, or
work-stealing queues were added; the shared atomic cursor provided balanced
work at low enough scheduling cost in the tested scenes.

## Reproducible measurements

Host: AMD Ryzen 5 3600, 6 cores / 12 logical processors, Windows x64, Release
build. The synthetic mixed-triangle workload used 153 triangles, four warm-up
frames, and nine paired samples per setting. It checked output checksums
across workers and repeated runs. The automatic setting selected eight total
workers (the caller plus seven background workers).

| Internal surface | 1 worker p50 / p95 | 8 workers p50 / p95 | Auto p50 / p95 | Auto busy cores / logical CPU | 1-worker to auto p50 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 320 x 200 | 12.54 / 15.36 ms | 2.79 / 3.33 ms | 2.78 / 3.49 ms | 4.96 / 41.4% | 4.50x |
| 640 x 400 | 46.12 / 54.79 ms | 10.28 / 12.13 ms | 10.10 / 11.45 ms | 5.22 / 43.5% | 4.57x |
| 1280 x 800 | 175.82 / 193.78 ms | 38.43 / 45.20 ms | 36.27 / 38.52 ms | 7.04 / 58.6% | 4.85x |

All worker settings produced the same checksum at each surface size. The
automatic eight-worker task counts ranged from 1,164 to 1,300 per worker at
640 x 400 and from 4,508 to 4,700 at 1280 x 800. The 320 x 200 case has fewer
jobs and a wider count spread, but still improved by about 4.5x at the median.
Eight workers beat six in median time at all three sizes on this host. These
measurements support the existing eight-worker cap; they do not establish an
optimal policy for other CPU topologies.

The batch sweep selected the four/eight threshold. For example, at 1280 x 800
and eight workers, batch eight improved median and p95 time by about 11% and
17% over batch four in the repeated sweep. Smaller surfaces showed more
run-to-run variation, so the conservative threshold retains four for stages
below 2,048 jobs.

Per-scene timings use matched saved ModPos timelines, `--aa=none`, scale 1,
two repetitions, and the median of the two repetition summaries. The table
reports warm render-plus-resolve p50/p95; exact-mode runs were also present in
the captures. The full 9,952-row frame tables matched between one and eight
workers with zero index or palette hash differences.

| Scene | 1 worker p50 / p95 | 8 workers p50 / p95 | p50 speedup |
| --- | ---: | ---: | ---: |
| P1 | 4.63 / 6.19 ms | 1.31 / 1.65 ms | 3.54x |
| P2 | 12.82 / 17.60 ms | 3.11 / 4.09 ms | 4.12x |
| P3 | 2.04 / 3.10 ms | 0.65 / 0.85 ms | 3.12x |
| P4 | 11.27 / 14.54 ms | 2.49 / 3.08 ms | 4.52x |
| P5 | 5.43 / 11.73 ms | 4.32 / 6.13 ms | 1.25x |
| P8 | 10.37 / 12.94 ms | 2.23 / 3.32 ms | 4.64x |

P5 remains the least scalable measured scene. Its ordered water, palette, and
scene work leaves less of the frame in the parallel tile stage. Scene
submission and preparation are also serial and are the next likely sources
of scaling limits; they were left ordered because their inputs and fallback
behavior are shared with the exact path.

Natural full playback used libxmp audio, SSAA2 at scale 2, indexed output, and
profiled the same 245.479-second module timeline:

| Total workers | Wall time | Process CPU time | Profile rows | Presentation route counts | Final ModPos | Fallbacks |
| ---: | ---: | ---: | --- | --- | ---: | ---: |
| 1 | 248.3 s | 205.1 s | 12,872 | geometry 0, compatibility 12,858 | 9992 | 0 |
| 8 | 251.3 s | 614.0 s | 17,611 | geometry 0, compatibility 17,595 | 9992 | 0 |

Both runs exited normally at order 39 row 8 with the same final audio elapsed
time. The eight-worker run used about three times the process CPU time while
the audio timeline kept wall time near the track duration. Its profile and
presentation counters also recorded substantially more frames. These natural
runs were not frame-aligned: the timeline files contain 16,095 and 17,586
sampled frames, so their per-frame hashes are not a determinism comparison.

There is an output-route limitation in this full-playback evidence. Both runs
reported zero accepted geometry-route presents and used the indexed
compatibility route. A separate short P1 coverage4 RGBA run also reported
geometry 0, compatibility 331, fallback 0. The renderer produced profile
work, but these application runs do not qualify enhanced geometry as visible
output. Treat the full run as timeline, workload, and shutdown evidence, not
as enhanced visual acceptance. The per-scene saved-timeline hash comparison
establishes worker-count determinism for the captured frames, but not whole
demo visual parity.

## Validation and remaining limits

- `port/build.ps1 -Config Release` completed successfully with the vendored
  NASM and Visual Studio 2026.
- The Release Unit label ran 101 tests: 100 passed and
  `cpu_renderer.crosscheck` passed scalar/oracle checks but skipped its SIMD
  checks because AVX2 was unavailable to the test process. The sprite
  compositor, enhanced renderer, geometry quality, and post-filter tests all
  passed.
- Full playback at one and eight workers exited cleanly, reached the same
  terminal ModPos, and reported no enhanced-renderer fallback.
- Windows Performance Recorder could not start a CPU profile (`0xc5585011`,
  policy denied). `xperf -pmcsources` exposed only the Timer source. The report
  therefore has process/thread CPU time and task counts, but no hardware cache
  miss, bandwidth, or per-core frequency counters.
- No race detector or physical-DOS qualification was run. The exact renderer
  remains outside this change; host playback does not establish DOS/EOS
  parity or endpoint-audible synchronization.
- Automatic worker selection uses `hardware_concurrency()` and the existing
  eight-worker cap. It does not inspect hybrid-core or NUMA topology and does
  not pin threads. Test other CPU families before changing that policy.

Generated CSVs, timelines, and runtime logs are kept in the ignored
`port/build/Release/` benchmark directories on the measurement host. The
figures above are the committed, portable summary.
