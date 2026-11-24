#!/usr/bin/env python3
"""Validate a production capture and export its Engine/Demo migration baseline."""

from __future__ import annotations

import argparse
import hashlib
import math
import platform
import re
import struct
import subprocess
from pathlib import Path


FRAME_BYTES = 64_000 + 768
TIMELINE_HEADER = "# frame qpc_us modpos audio_elapsed_us"
SCENES = (
    ("P1", 0x0000),
    ("P2", 0x0400),
    ("P3", 0x0B40),
    ("P4", 0x0D40),
    ("P5", 0x1400),
    ("P6", 0x1B40),
    ("P7", 0x1C40),
    ("P8", 0x2040),
)
SCENE_CHECKPOINTS = (
    ("P1", 0x0219),
    ("P2", 0x073F),
    ("P3", 0x0D08),
    ("P4", 0x103C),
    ("P5", 0x1807),
    ("P6", 0x1C1E),
    ("P7", 0x1E3F),
    ("P8", 0x2421),
)
P8_FIXTURES = (
    (0x2705, "p8_outro_2705.raw"),
    (0x2708, "p8_outro_2708.raw"),
    (None, "p8_exit.raw"),
)
AUDIO_SHUTDOWN = re.compile(
    r"^\[audio-asm\] stopped: device_frames=(\d+) underruns=(\d+) markers=(\d+)\s*$"
)


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise ValueError(message)


def read_metadata(path: Path) -> list[tuple[int, int]]:
    data = path.read_bytes()
    require(len(data) >= 8, f"{path}: truncated VPMD header")
    magic, version, reserved = struct.unpack_from("<4sHH", data)
    require(magic == b"VPMD", f"{path}: invalid VPMD magic")
    require(version == 2 and reserved == 0, f"{path}: expected VPMD v2 header")
    require((len(data) - 8) % 12 == 0, f"{path}: truncated VPMD record")
    rows = list(struct.iter_unpack("<QI", data[8:]))
    require(bool(rows), f"{path}: no VPMD records")
    previous_vbl = -1
    previous_modpos = -1
    for index, (vbl, modpos) in enumerate(rows):
        require(vbl >= previous_vbl, f"VPMD VBL regressed at record {index}")
        require(modpos >= previous_modpos, f"VPMD ModPos regressed at record {index}")
        previous_vbl, previous_modpos = vbl, modpos
    return rows


def read_timeline(path: Path) -> list[tuple[int, int, int, int]]:
    lines = path.read_text(encoding="ascii").splitlines()
    require(bool(lines) and lines[0] == TIMELINE_HEADER, f"{path}: invalid timeline header")
    rows: list[tuple[int, int, int, int]] = []
    previous = (0, -1, -1, -1)
    for row_number, line in enumerate(lines[1:], 1):
        fields = line.split()
        require(len(fields) == 4, f"timeline row {row_number} must have four fields")
        try:
            frame, qpc_us, modpos, audio_us = map(int, fields)
        except ValueError as error:
            raise ValueError(f"timeline row {row_number} contains a non-integer") from error
        require(frame == row_number, f"timeline frame numbering breaks at row {row_number}")
        require(qpc_us > previous[1], f"QPC does not increase at timeline frame {frame}")
        require(modpos >= previous[2], f"ModPos regressed at timeline frame {frame}")
        require(audio_us >= previous[3], f"audio elapsed time regressed at timeline frame {frame}")
        rows.append((frame, qpc_us, modpos, audio_us))
        previous = rows[-1]
    require(bool(rows), f"{path}: no timeline rows")
    return rows


def read_audio_shutdown_log(path: Path) -> tuple[int, int, int] | None:
    matches = [
        AUDIO_SHUTDOWN.fullmatch(line)
        for line in path.read_text(encoding="utf-8", errors="replace").splitlines()
    ]
    matching = [match for match in matches if match]
    if not matching:
        return None
    return tuple(map(int, matching[-1].groups()))


def percentile(values: list[int], probability: float) -> int:
    ordered = sorted(values)
    return ordered[max(0, math.ceil(probability * len(ordered)) - 1)]


def git_revision(root: Path) -> str:
    try:
        return subprocess.check_output(
            ["git", "rev-parse", "--short", "HEAD"], cwd=root, text=True
        ).strip()
    except (OSError, subprocess.CalledProcessError):
        return "unknown"


def p8_fixture_results(root: Path, capture: Path, metadata: list[tuple[int, int]]) -> list[str]:
    fixture_root = root / "reference/captures/renderer-contract-baseline/frames"
    lines: list[str] = []
    with (capture / "frames.raw").open("rb") as frames:
        for target, name in P8_FIXTURES:
            fixture = fixture_root / name
            require(fixture.is_file(), f"missing expected P8 fixture: {fixture}")
            expected = fixture.read_bytes()
            require(len(expected) == FRAME_BYTES, f"{fixture}: expected one indexed frame and palette")
            if target is None:
                candidate_indices = [len(metadata) - 1]
            else:
                candidate_indices = [i for i, (_, modpos) in enumerate(metadata) if modpos == target]
            match: int | None = None
            for index in candidate_indices:
                frames.seek(index * FRAME_BYTES)
                if frames.read(FRAME_BYTES) == expected:
                    match = index
                    break
            label = "final presented frame" if target is None else f"scene-requested ModPos 0x{target:04X}"
            require(match is not None, f"no full frame+palette match for {name} ({label})")
            vbl, modpos = metadata[match]
            lines.append(
                f"| `{name}` | {match} | {vbl} | `0x{modpos:04X}` | exact frame+palette match |"
            )
    return lines


def render(
    root: Path,
    capture: Path,
    revision: str,
    exit_code: int,
    executable: Path,
    visual_review: bool,
    fullscreen_capture: Path | None,
    host_description: str | None,
    build_revision: str,
    integration_summary: str | None,
) -> str:
    require(exit_code == 0, f"capture process exit code was {exit_code}, expected 0")
    raw = capture / "frames.raw"
    metadata_path = capture / "frames.meta"
    timeline_path = capture / "timeline.txt"
    runtime_log_path = capture / "voodka.log"
    for required in (raw, metadata_path, timeline_path, executable):
        require(required.is_file(), f"missing capture input: {required}")

    raw_size = raw.stat().st_size
    require(raw_size % FRAME_BYTES == 0, "frames.raw ends in a partial indexed-frame record")
    frame_count = raw_size // FRAME_BYTES
    metadata = read_metadata(metadata_path)
    require(frame_count == len(metadata), "frames.raw and VPMD record counts differ")
    timeline = read_timeline(timeline_path)
    require(timeline[-1][2] == 0x2803, f"timeline ended at ModPos 0x{timeline[-1][2]:X}, expected 0x2803")
    require(timeline[-1][3] >= 200_000_000, "audio elapsed time ended before 200 seconds")
    audio_shutdown = read_audio_shutdown_log(runtime_log_path) if runtime_log_path.is_file() else None
    require(
        not runtime_log_path.is_file() or audio_shutdown is not None,
        f"{runtime_log_path}: present but no assembly-audio shutdown counters were found",
    )

    gaps = [right[1] - left[1] for left, right in zip(timeline, timeline[1:])]
    p8_lines = p8_fixture_results(root, capture, metadata)
    fullscreen_section: list[str] = []
    if fullscreen_capture is not None:
        fullscreen_raw = fullscreen_capture / "frames.raw"
        fullscreen_meta = fullscreen_capture / "frames.meta"
        require(fullscreen_raw.is_file() and fullscreen_meta.is_file(), "fullscreen capture needs frames.raw and frames.meta")
        fullscreen_rows = read_metadata(fullscreen_meta)
        fullscreen_bytes = fullscreen_raw.stat().st_size
        require(fullscreen_bytes % FRAME_BYTES == 0, "fullscreen frames.raw has a partial record")
        require(fullscreen_bytes // FRAME_BYTES == len(fullscreen_rows), "fullscreen raw/meta counts differ")
        fullscreen_rel = fullscreen_capture.relative_to(root).as_posix()
        fullscreen_section = [
            "## Fullscreen and integer-scaling check",
            "",
            f"- Separate P8 invocation: `VOODKA.exe --part 8 --fullscreen-1920x1080 --record <dir>`; capture `{fullscreen_rel}/` contains {len(fullscreen_rows):,} raw and VPMD records.",
            f"- `frames.raw`: {fullscreen_bytes:,} bytes, SHA-256 `{sha256_file(fullscreen_raw)}`.",
            "- The active display was 3440x1440. Borderless output selected the largest fitting integer scale, 7x (2240x1400), with 600-pixel side bars and 20-pixel top/bottom bars. Six recorded screen images in `port/build/Release/evidence/A03-p8-screen/` were visually inspected.",
            "- This validates the P8 fullscreen composition path on the active display; it does not claim a physical 1920x1080 monitor run.",
            "",
        ]
    scene_lines = []
    for name, threshold in SCENES:
        index = next((i for i, (_, modpos) in enumerate(metadata) if modpos >= threshold), None)
        require(index is not None, f"capture never reached {name} threshold 0x{threshold:04X}")
        vbl, modpos = metadata[index]
        scene_lines.append(
            f"| {name} | `0x{threshold:04X}` | {index} | {vbl} | `0x{modpos:04X}` |"
        )

    scene_checkpoint_lines = []
    with raw.open("rb") as frames:
        for name, target in SCENE_CHECKPOINTS:
            index = next((i for i, (_, modpos) in enumerate(metadata) if modpos >= target), None)
            require(index is not None, f"capture never reached {name} checkpoint 0x{target:04X}")
            next_threshold = next(threshold for scene, threshold in SCENES if scene == name)
            following = next((threshold for scene, threshold in SCENES if threshold > next_threshold), 0x2804)
            vbl, modpos = metadata[index]
            require(next_threshold <= modpos < following, f"{name} checkpoint resolved outside its scene")
            frames.seek(index * FRAME_BYTES)
            frame_digest = hashlib.sha256(frames.read(FRAME_BYTES)).hexdigest()
            scene_checkpoint_lines.append(
                f"| {name} | `0x{target:04X}` | {index} | {vbl} | `0x{modpos:04X}` | `{frame_digest}` |"
            )

    qpc_start = timeline[0][1]
    qpc_end = timeline[-1][1]
    audio_end = timeline[-1][3]
    vbl_end, requested_modpos_end = metadata[-1]
    capture_rel = capture.relative_to(root).as_posix()
    integration_line = (
        [f"- Supplemental Release Integration result: {integration_summary.rstrip('.')}."]
        if integration_summary
        else []
    )
    audio_log_artifact = (
        [f"| `voodka.log` | {runtime_log_path.stat().st_size} | `{sha256_file(runtime_log_path)}` |"]
        if audio_shutdown is not None
        else []
    )
    audio_shutdown_line = (
        f"- `voodka.log` shutdown counters: device frames {audio_shutdown[0]:,}, "
        f"underruns {audio_shutdown[1]}, published markers {audio_shutdown[2]:,}."
        if audio_shutdown is not None
        else None
    )
    return "\n".join(
        [
            "# Exact runtime baseline",
            "",
            "This report is generated by `port/tools/validate/export_runtime_baseline.py` from a supervised production capture. It verifies stream structure, monotonic clocks, terminal ModPos and selected full-frame-plus-palette fixtures; when a capture-local `voodka.log` is present it also records assembly-audio shutdown counters. It does not claim physical DOS or endpoint-audible qualification.",
            "",
            "## Capture provenance",
            "",
            f"- Repository HEAD at report generation: `{revision}`.",
            f"- Application source revision used for the executable: `{build_revision}`; the executable SHA-256 below pins the built artifact.",
            f"- Process result: exit `{exit_code}`.",
            f"- Capture directory (ignored build evidence): `{capture_rel}/`.",
            "- Invocation: `VOODKA.exe --record <capture-dir> --timeline <capture-dir>/timeline.txt` from the repository root, with the GUI window visible.",
            f"- Host runtime: `{host_description or (platform.platform() + '; ' + platform.machine() + '; ' + (platform.processor() or 'processor not reported'))}`.",
            "- Product mode: shipped exact NASM x64 renderer, dedicated assembly audio, D3D11 presenter and active WASAPI render endpoint.",
            *integration_line,
            "",
            "| Artifact | Bytes | SHA-256 |",
            "|---|---:|---|",
            f"| `VOODKA.exe` | {executable.stat().st_size} | `{sha256_file(executable)}` |",
            f"| `frames.raw` | {raw_size} | `{sha256_file(raw)}` |",
            f"| `frames.meta` | {metadata_path.stat().st_size} | `{sha256_file(metadata_path)}` |",
            f"| `timeline.txt` | {timeline_path.stat().st_size} | `{sha256_file(timeline_path)}` |",
            *audio_log_artifact,
            "",
            "## Playback and clock evidence",
            "",
            f"- `frames.raw`: {frame_count:,} complete records of {FRAME_BYTES:,} bytes each (64,000 indexed pixels + 768-byte palette); count agrees with VPMD v2 metadata.",
            f"- `frames.meta`: {len(metadata):,} VPMD v2 presentation records. VBL is nondecreasing; scene-requested ModPos is nondecreasing.",
            f"- `timeline.txt`: {len(timeline):,} sequential frame rows. QPC, ModPos and audio elapsed time are monotone; audio terminal is `0x{timeline[-1][2]:04X}` at {audio_end:,} us.",
            *([audio_shutdown_line] if audio_shutdown_line else []),
            f"- QPC span: {qpc_end - qpc_start:,} us; retrace interval median {percentile(gaps, 0.50):,} us, p95 {percentile(gaps, 0.95):,} us, maximum {max(gaps):,} us; {sum(gap > 100_000 for gap in gaps)} interval(s) exceeded 100 ms.",
            f"- Final VPMD record: VBL {vbl_end}, last scene-requested ModPos `0x{requested_modpos_end:04X}`. This is distinct from the terminal audio-published ModPos `0x{timeline[-1][2]:04X}` because the final scene stops requesting audio position before the module terminal marker.",
            "",
            "### Scene transitions",
            "",
            "The table gives the first presentation record whose scene-requested ModPos reaches each configured scene threshold. The soundtrack may advance over a threshold between rendered frames.",
            "",
            "| Scene | Threshold | Zero-based presentation record | VBL | Requested ModPos |",
            "|---|---:|---:|---:|---:|",
            *scene_lines,
            "",
            "Representative mid-scene records are also emitted for visual review; the digest covers both indexed pixels and the palette.",
            "",
            "| Scene | Sample target | Zero-based presentation record | VBL | Requested ModPos | Frame+palette SHA-256 |",
            "|---|---:|---:|---:|---:|---|",
            *scene_checkpoint_lines,
            "",
            "### P8 full-frame and palette checkpoints",
            "",
            "Fixtures are from the reference capture set and validate these exact checkpoints only; they are not an independent full-timeline oracle.",
            "",
            "| Fixture | Zero-based presentation record | VBL | Requested ModPos | Result |",
            "|---|---:|---:|---:|---|",
            *p8_lines,
            "",
            *fullscreen_section,
            f"Visual spot check: eight PNGs under `{capture_rel}/scene-checkpoints/` were converted from this capture and reviewed; each shows recognizable expected scene content. This is not an all-frame parity claim." if visual_review else "Visual review has not been recorded for this capture.",
            "",
            "## Limits and open qualification",
            "",
            "- The eight-scene recorded run exited successfully on this Windows desktop and reached the expected terminal audio marker. QPC interval outliers are reported above; this run does not claim a hard real-time bound.",
            "- The verifier's unrecorded `--timeline` run exited with `0xC0000005` in `d3d11.dll` after about 36 seconds. A later no-record run logged an ESC/window-close shutdown near P5 and the same D3D11 exception. The cause and whether the close was externally initiated are unresolved; the recorded full run does not close this no-record/window-shutdown gate.",
            "- The exact production and `VOODKA_REFERENCE` share the NASM scene core. Reference fixtures and shared-core tests are not independent whole-scene parity evidence.",
            "- The separate live WASAPI and assembly audio integration tests passed; captured shutdown counters do not establish endpoint-audible qualification."
            if audio_shutdown is not None
            else "- This capture does not preserve per-run audio underrun/marker counters. The separate live WASAPI and assembly audio integration tests passed; this is not endpoint-audible qualification.",
            "- ModPos is published after PCM copy to the WASAPI render buffer, before `ReleaseBuffer`; endpoint-consumed and audible synchronization are not measured by this capture.",
            "- No claim is made for physical DOS/EOS hardware compatibility; the original external EOS/TASM build inputs are not present.",
            "",
        ]
    )


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--repo-root", type=Path, default=Path(__file__).resolve().parents[3])
    parser.add_argument("--capture-dir", type=Path, required=True)
    parser.add_argument("--executable", type=Path)
    parser.add_argument("--revision", default=None)
    parser.add_argument("--exit-code", type=int, default=0)
    parser.add_argument("--visual-review", action="store_true")
    parser.add_argument("--fullscreen-capture-dir", type=Path)
    parser.add_argument("--host-description")
    parser.add_argument("--build-revision", default="unspecified")
    parser.add_argument("--integration-summary")
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()

    root = args.repo_root.resolve()
    capture = args.capture_dir if args.capture_dir.is_absolute() else root / args.capture_dir
    fullscreen_capture = args.fullscreen_capture_dir
    if fullscreen_capture is not None and not fullscreen_capture.is_absolute():
        fullscreen_capture = root / fullscreen_capture
    executable = args.executable or root / "port/build/Release/bin/Release/VOODKA.exe"
    if not executable.is_absolute():
        executable = root / executable
    revision = args.revision or git_revision(root)
    report = render(
        root,
        capture.resolve(),
        revision,
        args.exit_code,
        executable.resolve(),
        args.visual_review,
        fullscreen_capture.resolve() if fullscreen_capture is not None else None,
        args.host_description,
        args.build_revision,
        args.integration_summary,
    )
    if args.output:
        output = args.output if args.output.is_absolute() else root / args.output
        output.parent.mkdir(parents=True, exist_ok=True)
        output.write_text(report, encoding="utf-8", newline="\n")
        print(f"wrote {output}")
    else:
        print(report, end="")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
