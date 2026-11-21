#!/usr/bin/env python3
"""Verify the checked-in exact renderer frame/palette contract baseline."""

from __future__ import annotations

import csv
import hashlib
import struct
import sys
import zlib
from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
BASELINE = ROOT / "reference" / "captures" / "renderer-contract-baseline"
FRAME_BYTES = 320 * 200 + 768
INDEX_BYTES = 320 * 200
PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"
REFERENCE_EXE_SHA256 = "d36041e3382559360ae7d6cebf4c8af98a2776a1b36f5a32b7540efb0ad7b35e"

EXPECTED_RUNS = {
    "p1": "oko + szklo",
    "p2": "swiatynia city",
    "p3": "tunel + wygibasy",
    "p4": "processorek Nevosolek",
    "p5": "torus ustep village",
    "p6": "gratki",
    "p7": "gratki + woda",
    "p8": "nad czerwonym lampa",
}
REQUIRED_SAMPLE_IDS = {
    "p1_entry", "p1_brighten_start", "p1_exit",
    "p2_entry", "p2_lampa_flash", "p2_still_camera",
    "p2_water_pre", "p2_water_start", "p2_water_final_gate", "p2_exit",
    "p3_entry", "p3_palette_flash", "p3_exit",
    "p4_entry", "p4_camera_0f00", "p4_camera_1100", "p4_camera_1200",
    "p4_palette_flash", "p4_exit",
    "p5_entry", "p5_intro_end", "p5_live_water_start", "p5_live_water_mid", "p5_exit",
    "p6_entry", "p6_fade_mid", "p6_exit",
    "p7_entry", "p7_phase2", "p7_phase3", "p7_phase4", "p7_phase5",
    "p7_phase6", "p7_phase7", "p7_fade_start", "p7_exit",
    "p8_entry", "p8_camera_2400", "p8_camera_2600", "p8_first_flash",
    "p8_outro_2700", "p8_outro_2705", "p8_outro_2708", "p8_exit",
}
REPLAY_TIMELINES = {
    "p2": {"frames": 720, "first_modpos": 0x0400, "through_modpos": 0x0502},
    "p5": {"frames": 2120, "first_modpos": 0x1400, "through_modpos": 0x1620},
}


def require(condition: bool, message: str) -> None:
    if not condition:
        raise ValueError(message)


def digest(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def lower_median(values: list[int]) -> int:
    ordered = sorted(values)
    return ordered[(len(ordered) - 1) // 2]


def read_csv(path: Path) -> list[dict[str, str]]:
    with path.open("r", encoding="utf-8", newline="") as stream:
        return list(csv.DictReader(stream))


def validate_replay_timeline(scene: str, expectations: dict[str, int]) -> None:
    path = BASELINE / "metadata" / f"{scene}.timeline.txt"
    require(path.is_file(), f"{scene}: missing complete VBL replay timeline {path}")
    lines = path.read_text(encoding="ascii").splitlines()
    require(lines and lines[0] == "# frame qpc_us modpos audio_elapsed_us",
            f"{scene}: replay timeline header mismatch")
    rows = lines[1:]
    require(len(rows) == expectations["frames"],
            f"{scene}: replay timeline frame count mismatch")

    previous_qpc = -1
    previous_audio_elapsed = -1
    modpos_values: list[int] = []
    for expected_frame, line in enumerate(rows, start=1):
        fields = line.split()
        require(len(fields) == 4, f"{scene}: timeline row {expected_frame} must have four fields")
        try:
            frame, qpc_us, modpos, audio_elapsed_us = map(int, fields)
        except ValueError as error:
            raise ValueError(f"{scene}: timeline row {expected_frame} is not decimal") from error
        require(frame == expected_frame,
                f"{scene}: timeline frame numbering is not contiguous at {expected_frame}")
        require(qpc_us > previous_qpc,
                f"{scene}: timeline QPC does not increase at frame {expected_frame}")
        require(audio_elapsed_us >= previous_audio_elapsed,
                f"{scene}: timeline audio elapsed time moves backwards at frame {expected_frame}")
        require(modpos >= (modpos_values[-1] if modpos_values else expectations["first_modpos"]),
                f"{scene}: timeline ModPos moves backwards at frame {expected_frame}")
        modpos_values.append(modpos)
        previous_qpc = qpc_us
        previous_audio_elapsed = audio_elapsed_us

    require(modpos_values[0] == expectations["first_modpos"],
            f"{scene}: replay timeline starts at unexpected ModPos 0x{modpos_values[0]:04X}")
    require(max(modpos_values) >= expectations["through_modpos"],
            f"{scene}: replay timeline ends before required ModPos 0x{expectations['through_modpos']:04X}")


def validate_png(path: Path, indexed: bytes, palette: bytes) -> None:
    """Check PNG structure, checksums, dimensions, and exact palette decode."""
    png = path.read_bytes()
    require(png.startswith(PNG_SIGNATURE), f"{path}: invalid PNG signature")
    offset = len(PNG_SIGNATURE)
    idat = bytearray()
    saw_ihdr = False
    saw_iend = False
    while offset < len(png):
        require(offset + 12 <= len(png), f"{path}: truncated PNG chunk")
        length = struct.unpack_from(">I", png, offset)[0]
        kind = png[offset + 4:offset + 8]
        end = offset + 12 + length
        require(end <= len(png), f"{path}: chunk extends past file")
        payload = png[offset + 8:offset + 8 + length]
        stored_crc = struct.unpack_from(">I", png, offset + 8 + length)[0]
        require(zlib.crc32(kind + payload) & 0xFFFFFFFF == stored_crc,
                f"{path}: bad {kind.decode('ascii', 'replace')} CRC")
        if kind == b"IHDR":
            require(not saw_ihdr and length == 13, f"{path}: invalid IHDR")
            width, height, depth, color_type, compression, filtering, interlace = struct.unpack(
                ">IIBBBBB", payload)
            require((width, height, depth, color_type, compression, filtering, interlace)
                    == (320, 200, 8, 2, 0, 0, 0),
                    f"{path}: expected 320x200 non-interlaced RGB8")
            saw_ihdr = True
        elif kind == b"IDAT":
            require(saw_ihdr, f"{path}: IDAT precedes IHDR")
            idat.extend(payload)
        elif kind == b"IEND":
            require(length == 0, f"{path}: invalid IEND")
            saw_iend = True
            require(end == len(png), f"{path}: trailing bytes after IEND")
        offset = end
    require(saw_ihdr and saw_iend, f"{path}: missing PNG boundary chunk")

    decoded = zlib.decompress(idat)
    row_bytes = 320 * 3
    require(len(decoded) == 200 * (row_bytes + 1), f"{path}: unexpected decoded size")
    lut = [bytes((palette[index * 3 + channel] * 255 + 31) // 63 & 0xFF
                 for channel in range(3)) for index in range(256)]
    for y in range(200):
        start = y * (row_bytes + 1)
        require(decoded[start] == 0, f"{path}: unsupported PNG filter on row {y}")
        source_start = y * 320
        expected = b"".join(lut[index] for index in indexed[source_start:source_start + 320])
        require(decoded[start + 1:start + 1 + row_bytes] == expected,
                f"{path}: RGB pixels do not match indexed frame and palette on row {y}")


def validate() -> int:
    for scene, expectations in REPLAY_TIMELINES.items():
        validate_replay_timeline(scene, expectations)

    runs_path = BASELINE / "capture_runs.csv"
    manifest_path = BASELINE / "manifest.csv"
    require(runs_path.is_file(), f"missing {runs_path}")
    require(manifest_path.is_file(), f"missing {manifest_path}")

    run_records = read_csv(runs_path)
    require({record["run_id"] for record in run_records} == set(EXPECTED_RUNS),
            "capture run set does not cover exactly P1 through P8")
    run_by_id = {record["run_id"]: record for record in run_records}
    metadata_by_run: dict[str, list[dict[str, str]]] = {}
    for run_id, scene in EXPECTED_RUNS.items():
        record = run_by_id[run_id]
        require(record["scene"] == scene, f"{run_id}: scene label mismatch")
        require(record["renderer"] == "exact", f"{run_id}: renderer is not exact")
        require(record["source_executable"] == "VOODKA_REFERENCE.exe",
                f"{run_id}: unexpected source executable")
        require(record["presenter"] == "C++ reference presenter",
                f"{run_id}: unexpected presenter")
        require(record["audio"] == "libxmp reference path", f"{run_id}: unexpected audio source")
        raw_bytes = int(record["source_raw_bytes"])
        frame_count = int(record["source_frame_count"])
        require(raw_bytes == frame_count * FRAME_BYTES,
                f"{run_id}: source raw byte count is not frame aligned")
        require(len(record["source_raw_sha256"]) == 64
                and all(ch in "0123456789abcdef" for ch in record["source_raw_sha256"]),
                f"{run_id}: invalid source raw SHA-256")
        metadata_path = BASELINE / record["metadata_file"]
        require(metadata_path.is_file(), f"{run_id}: missing metadata sidecar")
        rows = read_csv(metadata_path)
        require(len(rows) == frame_count, f"{run_id}: metadata row count mismatch")
        require([int(row["present_index"]) for row in rows] == list(range(frame_count)),
                f"{run_id}: present_index is not contiguous")
        qpc = [int(row["qpc_us"]) for row in rows]
        vbl = [int(row["vbl_frame"]) for row in rows]
        require(all(current > previous for previous, current in zip(qpc, qpc[1:])),
                f"{run_id}: QPC timestamps are not increasing")
        require(all(current >= previous for previous, current in zip(vbl, vbl[1:])),
                f"{run_id}: VBL counter moved backwards")
        qpc_intervals = [current - previous for previous, current in zip(qpc, qpc[1:])]
        vbl_advances = [current - previous for previous, current in zip(vbl, vbl[1:])]
        ordered_intervals = sorted(qpc_intervals)
        expected_p95 = ordered_intervals[(95 * len(ordered_intervals) + 99) // 100 - 1]
        require(int(record["median_present_interval_us"]) == lower_median(qpc_intervals),
                f"{run_id}: median present interval summary mismatch")
        require(int(record["p95_present_interval_us"]) == expected_p95,
                f"{run_id}: p95 present interval summary mismatch")
        require(int(record["median_vbl_advance"]) == lower_median(vbl_advances),
                f"{run_id}: median VBL advance summary mismatch")
        require(record["first_modpos"] == f"0x{int(rows[0]['modpos']):04X}",
                f"{run_id}: first ModPos summary mismatch")
        require(record["last_modpos"] == f"0x{int(rows[-1]['modpos']):04X}",
                f"{run_id}: last ModPos summary mismatch")
        require(int(record["first_vbl_frame"]) == vbl[0]
                and int(record["last_vbl_frame"]) == vbl[-1],
                f"{run_id}: VBL summary mismatch")
        metadata_by_run[run_id] = rows

    samples = read_csv(manifest_path)
    ids = [sample["sample_id"] for sample in samples]
    require(len(ids) == len(set(ids)), "duplicate sample_id in manifest")
    missing = REQUIRED_SAMPLE_IDS - set(ids)
    require(not missing, "missing required samples: " + ", ".join(sorted(missing)))
    require({sample["scene"] for sample in samples} == set(EXPECTED_RUNS.values()),
            "manifest does not cover all eight scenes")

    for sample in samples:
        sample_id = sample["sample_id"]
        run_id = sample["run_id"]
        require(run_id in run_by_id, f"{sample_id}: unknown run_id")
        require(sample["renderer_executable_sha256"] == REFERENCE_EXE_SHA256,
                f"{sample_id}: reference executable provenance mismatch")
        rows = metadata_by_run[run_id]
        index = int(sample["present_index"])
        require(0 <= index < len(rows), f"{sample_id}: present_index outside sidecar")
        source = rows[index]
        require(int(source["vbl_frame"]) == int(sample["vbl_frame"]),
                f"{sample_id}: VBL frame differs from sidecar")
        require(int(source["qpc_us"]) == int(sample["qpc_us"]),
                f"{sample_id}: QPC differs from sidecar")
        actual_modpos = int(sample["actual_modpos"], 0)
        require(int(source["modpos"]) == actual_modpos,
                f"{sample_id}: ModPos differs from sidecar")
        selection = sample["selection"]
        requested = int(sample["requested_modpos"], 0) if sample["requested_modpos"] else None
        if selection == "first":
            require(index == 0, f"{sample_id}: first selection is not first")
        elif selection == "last":
            require(index == len(rows) - 1, f"{sample_id}: last selection is not last")
        elif selection == "exact":
            require(requested is not None and actual_modpos == requested,
                    f"{sample_id}: exact selection does not match requested ModPos")
        elif selection == "first_ge":
            require(requested is not None and actual_modpos >= requested,
                    f"{sample_id}: selected ModPos precedes lower bound")
            require(all(int(row["modpos"]) < requested for row in rows[:index]),
                    f"{sample_id}: selection is not the first record at/after lower bound")
        else:
            raise ValueError(f"{sample_id}: unknown selection method {selection!r}")

        raw_path = BASELINE / sample["raw_file"]
        preview_path = BASELINE / sample["preview_file"]
        require(raw_path.is_file(), f"{sample_id}: missing frame+palette record")
        require(preview_path.is_file(), f"{sample_id}: missing PNG preview")
        raw = raw_path.read_bytes()
        require(len(raw) == FRAME_BYTES, f"{sample_id}: expected one 320x200 indexed frame + palette")
        indexed, palette = raw[:INDEX_BYTES], raw[INDEX_BYTES:]
        require(max(palette, default=0) <= 63, f"{sample_id}: palette exceeds 6-bit DAC range")
        require(digest(raw) == sample["raw_sha256"], f"{sample_id}: raw SHA-256 mismatch")
        require(digest(indexed) == sample["indexed_sha256"], f"{sample_id}: indexed SHA-256 mismatch")
        require(digest(palette) == sample["palette_sha256"], f"{sample_id}: palette SHA-256 mismatch")
        require(digest(preview_path.read_bytes()) == sample["preview_sha256"],
                f"{sample_id}: preview SHA-256 mismatch")
        validate_png(preview_path, indexed, palette)

    print(f"renderer contract baseline: {len(samples)} samples, {len(run_records)} runs, "
          f"{len(REPLAY_TIMELINES)} complete VBL replay timelines verified")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(validate())
    except (OSError, ValueError, KeyError, zlib.error) as error:
        print(f"renderer contract baseline validation failed: {error}", file=sys.stderr)
        raise SystemExit(1)
