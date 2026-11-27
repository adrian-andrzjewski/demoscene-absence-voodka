#!/usr/bin/env python3
"""CI gate for the frozen exact indexed frames and palettes of water scenes."""

from __future__ import annotations

import csv
import hashlib
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
BASELINE = ROOT / "reference" / "captures" / "renderer-contract-baseline"
FRAME_BYTES = 320 * 200 + 768
INDEX_BYTES = 320 * 200
PALETTE_BYTES = 768

WATER_SAMPLE_IDS = {
    "p2_water_pre", "p2_water_start", "p2_water_final_gate",
    "p5_live_water_start", "p5_live_water_mid",
    "p7_entry", "p7_phase2", "p7_phase3", "p7_phase4", "p7_phase5",
    "p7_phase6", "p7_phase7", "p7_fade_start", "p7_exit",
}


def digest(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise RuntimeError(message)


def load_manifest() -> dict[str, dict[str, str]]:
    with (BASELINE / "manifest.csv").open(newline="") as handle:
        rows = {row["sample_id"]: row for row in csv.DictReader(handle)}
    missing = sorted(WATER_SAMPLE_IDS - rows.keys())
    require(not missing, f"missing water baseline samples: {missing}")
    return rows


def validate_png(path: Path) -> None:
    data = path.read_bytes()
    require(data[:8] == b"\x89PNG\r\n\x1a\n", f"{path.name}: bad PNG signature")
    width, height = struct.unpack(">II", data[16:24])
    require((width, height) == (320, 200), f"{path.name}: wrong PNG dimensions")


def validate_timing(row: dict[str, str]) -> None:
    run_id = row["run_id"]
    path = BASELINE / "metadata" / f"{run_id}.frames.csv"
    require(path.is_file(), f"{run_id}: missing per-present timing sidecar")
    with path.open(newline="") as handle:
        for record in csv.DictReader(handle):
            if int(record["present_index"]) == int(row["present_index"]):
                actual = int(row["actual_modpos"], 0)
                require(int(record["modpos"], 0) == actual,
                        f"{row['sample_id']}: ModPos sidecar mismatch")
                return
    raise RuntimeError(f"{row['sample_id']}: present_index absent from sidecar")


def main() -> int:
    manifest = load_manifest()
    for sample_id in sorted(WATER_SAMPLE_IDS):
        row = manifest[sample_id]
        raw_path = BASELINE / row["raw_file"]
        frame = raw_path.read_bytes()
        require(len(frame) == FRAME_BYTES, f"{sample_id}: bad raw frame size")
        require(digest(frame) == row["raw_sha256"], f"{sample_id}: raw hash mismatch")
        require(digest(frame[:INDEX_BYTES]) == row["indexed_sha256"],
                f"{sample_id}: indexed hash mismatch")
        require(digest(frame[INDEX_BYTES:]) == row["palette_sha256"],
                f"{sample_id}: palette hash mismatch")
        require(max(frame[INDEX_BYTES:]) <= 63, f"{sample_id}: invalid 6-bit DAC value")
        validate_png(BASELINE / row["preview_file"])
        validate_timing(row)
        print(f"water.frame_parity: {sample_id} modpos={row['actual_modpos']} "
              f"present={row['present_index']} "
              f"index={row['indexed_sha256'][:12]} "
              f"palette={row['palette_sha256'][:12]} exact")
    print(f"water.frame_parity: {len(WATER_SAMPLE_IDS)} water samples "
          "byte-identical and timing-consistent")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Exception as error:
        print(f"water.frame_parity: {error}", file=sys.stderr)
        sys.exit(1)
