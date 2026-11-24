#!/usr/bin/env python3
"""Reject Toolset audio probe symbols from Engine and shipped VOODKA."""

from __future__ import annotations

import argparse
import subprocess
import sys
from pathlib import Path


FORBIDDEN = (
    "asm_audio_thread_probe",
    "asm_audio_pcm_thread_probe",
    "asm_audio_ring_thread_probe",
    "AudioThreadAsmProbeReport",
    "AudioPcmThreadReport",
    "AudioRingThreadReport",
)
REQUIRED = "engine_audio_wasapi_ring_worker"


def dump_symbols(dumpbin: Path, archive: Path) -> str:
    result = subprocess.run(
        [str(dumpbin), "/symbols", str(archive)],
        check=False,
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
    )
    if result.returncode != 0:
        raise RuntimeError(
            f"dumpbin /symbols failed ({result.returncode}): {result.stderr.strip()}"
        )
    return result.stdout


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--dumpbin", required=True, type=Path)
    parser.add_argument("--engine-archive", required=True, type=Path)
    parser.add_argument("--exact-map", required=True, type=Path)
    args = parser.parse_args()

    try:
        symbols = dump_symbols(args.dumpbin, args.engine_archive)
        exact_map = args.exact_map.read_text(encoding="utf-8", errors="replace")
    except (OSError, RuntimeError) as exc:
        print(f"engine audio worker boundary: {exc}", file=sys.stderr)
        return 2

    combined = symbols + "\n" + exact_map
    folded = combined.casefold()
    missing = REQUIRED.casefold() not in symbols.casefold()
    forbidden = [name for name in FORBIDDEN if name.casefold() in folded]
    if missing or forbidden:
        if missing:
            print(f"Engine archive is missing {REQUIRED}", file=sys.stderr)
        for name in forbidden:
            print(f"Toolset-only symbol leaked into Engine/VOODKA: {name}",
                  file=sys.stderr)
        return 1

    print("engine audio worker boundary: PASS (production worker only)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
