#!/usr/bin/env python3
"""Verify the frozen audio corpus against its SHA-256 manifest."""

from __future__ import annotations

import hashlib
from pathlib import Path
import sys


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

    if failures:
        for failure in failures:
            print(f"verify_audio_golden: FAIL {failure}", file=sys.stderr)
        return 1
    print(f"verify_audio_golden: PASS files={checked}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
