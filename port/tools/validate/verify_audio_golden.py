#!/usr/bin/env python3
"""Verify the frozen audio corpus against its SHA-256 manifest."""

from __future__ import annotations

import hashlib
from pathlib import Path
import sys


def read_numeric_fields(path: Path) -> dict[str, int]:
    values: dict[str, int] = {}
    for raw_line in path.read_text(encoding="ascii").splitlines():
        for token in raw_line.split():
            key, separator, raw_value = token.partition("=")
            if not separator:
                continue
            try:
                if key.endswith("FNV1A64"):
                    values[key] = int(raw_value.removeprefix("0x"), 16)
                else:
                    values[key] = int(raw_value, 0)
            except ValueError:
                continue
    return values


def main() -> int:
    script = Path(__file__).resolve()
    repo = script.parents[3]
    manifest = script.parent / "golden" / "SHA256SUMS"
    failures: list[str] = []
    checked = 0
    for line_number, raw_line in enumerate(manifest.read_text(encoding="ascii").splitlines(), 1):
        line = raw_line.strip()
        if not line or line.startswith("#"):
            continue
        fields = line.split(maxsplit=1)
        if len(fields) != 2 or len(fields[0]) != 64:
            failures.append(f"{manifest}:{line_number}: malformed manifest row")
            continue
        expected, relative = fields
        target = (repo / relative.strip()).resolve()
        if repo not in target.parents:
            failures.append(f"{manifest}:{line_number}: path escapes repository")
            continue
        try:
            digest = hashlib.sha256(target.read_bytes()).hexdigest().upper()
        except OSError as error:
            failures.append(f"{relative}: {error}")
            continue
        if digest != expected.upper():
            failures.append(f"{relative}: expected {expected}, got {digest}")
        else:
            checked += 1

    native_path = script.parent / "golden" / "audio_native_golden.txt"
    reference_path = script.parent / "golden" / "libxmp_mod_baseline.txt"
    native = read_numeric_fields(native_path)
    reference = read_numeric_fields(reference_path)
    parity_checks = {
        "PCM_CAPTURE_TIME_MS": "PCM_TOTAL_TIME_MS",
        "PCM_CAPTURE_FRAMES": "PCM_FRAMES",
        "PCM_CAPTURE_FNV1A64": "PCM_FNV1A64",
    }
    for native_key, reference_key in parity_checks.items():
        if native.get(native_key) != reference.get(reference_key):
            failures.append(
                f"duration-aligned PCM mismatch: {native_key} does not match "
                f"{reference_path.name}:{reference_key}"
            )
    capture_time_ms = reference.get("PCM_TOTAL_TIME_MS", 0)
    expected_capture_frames = (capture_time_ms * 44100 + 999) // 1000
    if native.get("PCM_CAPTURE_FRAMES") != expected_capture_frames:
        failures.append("duration-aligned PCM frame count does not match the capture duration")
    expected_silence = native.get("PCM_CAPTURE_FRAMES", 0) - native.get(
        "PCM_DIRECT_FRAMES", 0
    )
    if expected_silence < 0 or native.get("PCM_TAIL_SILENCE_FRAMES") != expected_silence:
        failures.append("duration-aligned PCM silence tail is inconsistent")

    if failures:
        for failure in failures:
            print(f"verify_audio_golden: FAIL {failure}", file=sys.stderr)
        return 1
    print(
        "verify_audio_golden: PASS "
        f"files={checked} native_frames={native['PCM_DIRECT_FRAMES']} "
        f"reference_capture_frames={native['PCM_CAPTURE_FRAMES']} "
        f"trailing_silence_frames={native['PCM_TAIL_SILENCE_FRAMES']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
