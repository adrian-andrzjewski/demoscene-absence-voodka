# Exact renderer contract baseline

This directory contains a compact, inspectable exact-mode baseline for all
eight scenes. It was captured from the reference executable in its exact
indexed renderer mode, then reduced to named frame-and-palette samples while
retaining the complete per-present timing sidecar for each source run.

## Capture provenance

- Source executable: `port/bin/Release/VOODKA_REFERENCE.exe`
- SHA-256: `d36041e3382559360ae7d6cebf4c8af98a2776a1b36f5a32b7540efb0ad7b35e`
- Renderer: `--renderer=exact`; the enhanced tiled path was not selected.
- Presenter: C++ reference presenter.
- Audio clock: `--libxmp-audio` using the vendored libxmp reference path.
- Scene selection: one `--part N` process per scene with a bounded ModPos
  capture window and `--record-exit-through-modpos`.
- Record format: each `.raw` file is one 64,768-byte record: 64,000 indexed
  pixels in row-major 320x200 order, followed by the 768-byte VGA palette
  snapshot (256 RGB entries, 6-bit DAC components).
- Preview: each PNG is generated from the paired raw record by the repository's
  `frames2img` converter, preserving its DAC-to-RGB rounding.

The exact run hashes, record counts, observed ModPos/VBL ranges, and captured
present-interval statistics are in [`capture_runs.csv`](capture_runs.csv).
The full reference `frames.csv` sidecars are in `metadata/`. Their
`present_index` values join directly to `manifest.csv`, which records the
actual ModPos, process-local retrace counter, QPC timestamp, selected record
hashes, and preview hash for each sample. VBL and QPC counters are local to
each process; compare their ordering within a run, not their absolute values
between runs.

`metadata/p2.timeline.txt` and `metadata/p5.timeline.txt` are complete input
traces for the P2/P5 deterministic capture harness. Unlike the per-present
sidecars, each trace retains every VBL wait and audio-elapsed value, including
waits with no presentation. Replaying these traces keeps animated exact-mode
baseline samples aligned; the sidecars alone are too sparse to reproduce the
same scene state.

[`metadata/exact-timeline-hashes.csv`](metadata/exact-timeline-hashes.csv)
pins the complete exact `frames.raw` stream for each checked-in P2/P5 replay
window, including the input trace hash, frame count, byte count, and output
SHA-256. `filter_capture.ps1` checks every exact repeat against these values.
These window hashes do not replace the full-scene stream hashes in
`capture_runs.csv`.

## Samples

`manifest.csv` has one row per retained image and declares why and how it was
selected. It includes every scene's first and last recorded presentation and
the renderer-sensitive points below:

- P1 palette-brighten interval.
- P2 camera flash, still-camera transition, and all three water-transition
  checkpoints.
- P3 first flagged palette-ramp flash.
- P4 camera checkpoints, first flagged flash, and last frame before the
  `0x1400` boundary.
- P5 final intro frame, first presented live-water frame, mid-water frame, and
  last frame before the `0x1C00` scene boundary.
- P6 fade checkpoint.
- P7 all six phase transitions and the final fade window.
- P8 camera checkpoints, first flagged flash, and all three outro stages.

Selections use the actual first or last present, an exact ModPos match, or the
first present at or after a documented threshold. The P5 intro ends at
`0x153F`; the next valid tracker position is `0x1600`, so the manifest records
the requested lower bound (`0x1540`) and that actual first live-water sample.
P4's final presented frame is at `0x133E`; the next order boundary (`0x1400`)
is the scene exit and does not produce another P4 frame. Direct seeks that
round a non-existent row are represented by the actual reached ModPos in the
manifest and run sidecar.

## Scope and known limits

These are per-present software records from the Windows reference executable,
not DOSBox screenshots or production-executable pixel captures. P4's reference
build uses the paired C++ raster parity model; the production P4 kernel remains
NASM and is covered separately by `processorek_nevosolek.raster`. The exact
mode keeps the scene's indexed renderer and palette behavior; it does not
enable enhanced geometry or filtering.

The recorder captures the indexed image and current palette at each explicit
presentation. A palette change that occurs only between presentations, such as
a retrace-scale VGA flash, is represented by its ModPos/timing checkpoint but
does not become an additional frame unless the runtime presents it. The
captures therefore preserve the digital frame contract and event ordering,
without claiming to reproduce analog monitor behavior between retraces.

The full multi-gigabyte source raw streams are not checked in. `capture_runs.csv`
retains each stream's SHA-256 and byte/frame counts; the selected records,
complete timing sidecars, and the `renderer_contract_baseline.integrity` CTest
provide the bounded, reproducible review fixture.
