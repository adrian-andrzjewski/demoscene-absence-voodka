#!/usr/bin/env python3
"""Compare production P4 output with the C++ model on the same VBL/ModPos trace."""

from __future__ import annotations

import csv
import struct
import subprocess
import sys
import tempfile
from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
BASELINE = ROOT / "reference" / "captures" / "renderer-contract-baseline"
RECORD_BYTES = 320 * 200 + 768
MODPOS_HEADER = b"VPMD" + struct.pack("<I", 2)
P4_SAMPLES = {
    "p4_entry",
    "p4_camera_0f00",
    "p4_camera_1100",
    "p4_camera_1200",
    "p4_palette_flash",
    "p4_exit",
}


def require(condition: bool, message: str) -> None:
    if not condition:
        raise ValueError(message)


def run_capture(command: list[str], cwd: Path, timeout: int, label: str) -> None:
    result = subprocess.run(command, cwd=cwd, timeout=timeout, check=False,
                            capture_output=True, text=True)
    require(result.returncode == 0,
            f"{label} exited with {result.returncode}\n"
            f"stdout:\n{result.stdout}\nstderr:\n{result.stderr}")


def read_recording(recording: Path, metadata_name: str,
                   header: bytes | None = None) -> tuple[Path, tuple[tuple[int, int], ...]]:
    raw_path = recording / "frames.raw"
    metadata_path = recording / metadata_name
    require(raw_path.is_file(), f"recording did not create {raw_path.name}")
    require(metadata_path.is_file(),
            f"recording did not create {metadata_path.name}")
    if header is not None:
        metadata = metadata_path.read_bytes()
        require(metadata.startswith(header),
                f"{metadata_path.name} has an unsupported header/version")
        data = metadata[len(header):]
        record_bytes = 12
        require(len(data) % record_bytes == 0,
                f"{metadata_path.name} contains a partial record")
        records = tuple(struct.unpack_from("<QI", data, offset)
                        for offset in range(0, len(data), record_bytes))
        require(raw_path.stat().st_size == len(records) * RECORD_BYTES,
                "production raw frame and ModPos record counts differ")
        return raw_path, records

    with metadata_path.open("r", encoding="utf-8", newline="") as stream:
        rows = list(csv.DictReader(stream))
    require([int(row["present_index"]) for row in rows] == list(range(len(rows))),
            "reference present_index values are not contiguous")
    records = tuple((int(row["vbl_frame"]), int(row["modpos"])) for row in rows)
    require(raw_path.stat().st_size == len(records) * RECORD_BYTES,
            "reference raw frame and metadata record counts differ")
    return raw_path, records


def run(executable: Path) -> int:
    require(executable.is_file(), f"production executable not found: {executable}")
    reference_executable = executable.with_name("VOODKA_REFERENCE.exe")
    require(reference_executable.is_file(),
            f"paired C++ reference executable not found: {reference_executable}")
    manifest_path = BASELINE / "manifest.csv"
    with manifest_path.open("r", encoding="utf-8", newline="") as stream:
        samples = [row for row in csv.DictReader(stream)
                   if row["sample_id"] in P4_SAMPLES]
    require({row["sample_id"] for row in samples} == P4_SAMPLES,
            "P4 fixture manifest is incomplete")

    with tempfile.TemporaryDirectory(prefix="p4-fullframe-") as temp:
        temp_path = Path(temp)
        production_dir = temp_path / "production"
        reference_dir = temp_path / "reference"
        production_dir.mkdir()
        reference_dir.mkdir()
        timeline_path = temp_path / "production.timeline"
        run_capture(
            [str(executable), "--part", "4", "--record", str(production_dir),
             "--timeline", str(timeline_path), "--auto-close-ms", "45000"],
            executable.parent, 65, "production P4 capture")

        production_raw, production_records = read_recording(
            production_dir, "frames.meta", MODPOS_HEADER)
        require(production_records, "production recording contains no frames")
        require(timeline_path.is_file(), "production capture did not write its ModPos trace")

        run_capture(
            [str(reference_executable), "--renderer=exact", "--libxmp-audio",
             "--part", "4",
             "--timeline-replay", str(timeline_path), "--timeline-replay-fast",
             "--record", str(reference_dir), "--record-from-modpos", "0x0D40",
             "--record-through-modpos", "0x133E", "--record-exit-through-modpos"],
            executable.parent, 30, "C++ parity replay")
        reference_raw, reference_records = read_recording(reference_dir, "frames.csv")

        with production_raw.open("rb") as production_stream, \
                reference_raw.open("rb") as reference_stream:
            matched = 0
            for sample in samples:
                if sample["selection"] == "first":
                    entry_frames = [
                        (vbl, modpos) for vbl, modpos in production_records
                        if 0x0E00 <= modpos < 0x0F00 and
                        (vbl, modpos) in reference_records]
                    require(entry_frames,
                            "paired captures have no common VBL/ModPos in the P4 entry order")
                    target_vbl, target = min(entry_frames)
                else:
                    target = int(sample["actual_modpos"], 0)
                    common_frames = sorted({
                        (vbl, modpos) for vbl, modpos in production_records
                        if modpos == target and (vbl, modpos) in reference_records
                    })
                    require(common_frames,
                            f"{sample['sample_id']}: paired captures have no "
                            f"common VBL at ModPos 0x{target:04X}")
                    target_vbl = (common_frames[-1] if sample["selection"] == "last"
                                  else common_frames[0])[0]

                production_candidates = [index for index, record in
                                         enumerate(production_records)
                                         if record == (target_vbl, target)]
                reference_candidates = [index for index, record in
                                        enumerate(reference_records)
                                        if record == (target_vbl, target)]

                require(production_candidates and reference_candidates,
                        f"{sample['sample_id']}: paired capture missed ModPos "
                        f"0x{target:04X} at VBL {target_vbl} "
                        f"(production={len(production_candidates)}, "
                        f"reference={len(reference_candidates)})")
                production_index = production_candidates[0]
                reference_index = reference_candidates[0]
                production_stream.seek(production_index * RECORD_BYTES)
                reference_stream.seek(reference_index * RECORD_BYTES)
                production_frame = production_stream.read(RECORD_BYTES)
                reference_frame = reference_stream.read(RECORD_BYTES)
                require(len(production_frame) == RECORD_BYTES and
                        len(reference_frame) == RECORD_BYTES,
                        f"{sample['sample_id']}: paired frame is truncated")
                if production_frame != reference_frame:
                    indexed_diff = sum(a != b for a, b in zip(
                        production_frame[:320 * 200],
                        reference_frame[:320 * 200]))
                    palette_diff = sum(a != b for a, b in zip(
                        production_frame[320 * 200:],
                        reference_frame[320 * 200:]))
                    raise ValueError(
                        f"{sample['sample_id']} at ModPos 0x{target:04X}: "
                        f"VBL {target_vbl}, "
                        f"production present {production_index} and C++ present "
                        f"{reference_index} differ in {indexed_diff} indexed "
                        f"bytes and {palette_diff} palette bytes")
                matched += 1

        print(f"production P4: {matched} complete frame+palette checkpoints "
              f"match the C++ parity model under the captured ModPos trace "
              f"({len(production_records)} production presents)")
    return 0


if __name__ == "__main__":
    try:
        if len(sys.argv) != 2:
            raise ValueError("usage: p4_production_frame_parity.py <VOODKA.exe>")
        raise SystemExit(run(Path(sys.argv[1]).resolve()))
    except (OSError, ValueError, subprocess.SubprocessError, KeyError) as error:
        print(f"P4 production full-frame parity failed: {error}", file=sys.stderr)
        raise SystemExit(1)
