#!/usr/bin/env python3
"""Compare indexed output hashes from two aa_benchmark output directories.

Present indices may begin at different points when scene startup takes a
different number of ticks. The benchmark's FrameKey includes VBL, MOD
position, and duplicate-position occurrence, so it aligns the same simulation
frame without assuming the processes started on the same present index.
"""

from __future__ import annotations

import argparse
import csv
from collections import defaultdict
from pathlib import Path


KEY_FIELDS = ("Scene", "Mode", "Repeat", "FrameKey")


def read_frames(directory: Path) -> list[dict[str, str]]:
    path = directory / "frames.csv"
    with path.open("r", newline="", encoding="utf-8-sig") as source:
        rows = list(csv.DictReader(source))
    required = set(KEY_FIELDS) | {"VblFrame", "IndexHash", "PaletteHash"}
    if not rows or not required.issubset(rows[0]):
        raise ValueError(f"{path} is empty or lacks required frame columns")
    return rows


def key(row: dict[str, str]) -> tuple[str, ...]:
    return tuple(row[field] for field in KEY_FIELDS)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path,
                        help="P0/previous aa_benchmark output directory")
    parser.add_argument("candidate", type=Path,
                        help="candidate aa_benchmark output directory")
    parser.add_argument("--scenes", default="",
                        help="optional comma-separated scene subset")
    parser.add_argument("--modes", default="",
                        help="optional comma-separated mode subset")
    args = parser.parse_args()
    baseline_rows = read_frames(args.baseline.resolve())
    candidate_rows = read_frames(args.candidate.resolve())
    scenes = {scene.strip() for scene in args.scenes.split(",") if scene.strip()}
    modes = {mode.strip() for mode in args.modes.split(",") if mode.strip()}
    if scenes:
        baseline_rows = [row for row in baseline_rows if row["Scene"] in scenes]
        candidate_rows = [row for row in candidate_rows if row["Scene"] in scenes]
        if not baseline_rows or not candidate_rows:
            raise ValueError("scene filter selected no frame rows")
    if modes:
        baseline_rows = [row for row in baseline_rows if row["Mode"] in modes]
        candidate_rows = [row for row in candidate_rows if row["Mode"] in modes]
        if not baseline_rows or not candidate_rows:
            raise ValueError("mode filter selected no frame rows")
    baseline = {key(row): row for row in baseline_rows}
    candidate = {key(row): row for row in candidate_rows}
    if len(baseline) != len(baseline_rows) or len(candidate) != len(candidate_rows):
        raise ValueError("frame alignment keys are not unique")

    baseline_groups: dict[tuple[str, str, str], int] = defaultdict(int)
    candidate_groups: dict[tuple[str, str, str], int] = defaultdict(int)
    for row in baseline_rows:
        baseline_groups[(row["Scene"], row["Mode"], row["Repeat"])] += 1
    for row in candidate_rows:
        candidate_groups[(row["Scene"], row["Mode"], row["Repeat"])] += 1

    common = sorted(baseline.keys() & candidate.keys())
    print("scene mode repeat baseline candidate common index_diff palette_diff")
    for group in sorted(baseline_groups.keys() | candidate_groups.keys()):
        left = baseline_groups[group]
        right = candidate_groups[group]
        intersection = [item for item in common if item[:3] == group]
        index_diff = sum(
            baseline[item]["IndexHash"] != candidate[item]["IndexHash"]
            for item in intersection)
        palette_diff = sum(
            baseline[item]["PaletteHash"] != candidate[item]["PaletteHash"]
            for item in intersection)
        print(f"{group[0]} {group[1]} {group[2]} {left} {right} "
              f"{len(intersection)} {index_diff} {palette_diff}")

    unmatched_baseline = len(baseline.keys() - candidate.keys())
    unmatched_candidate = len(candidate.keys() - baseline.keys())
    index_mismatches = [item for item in common
                        if baseline[item]["IndexHash"] != candidate[item]["IndexHash"]]
    palette_mismatches = [item for item in common
                          if baseline[item]["PaletteHash"] != candidate[item]["PaletteHash"]]
    print(f"common={len(common)} unmatched_baseline={unmatched_baseline} "
          f"unmatched_candidate={unmatched_candidate} "
          f"index_mismatches={len(index_mismatches)} "
          f"palette_mismatches={len(palette_mismatches)}")
    for item in (index_mismatches + palette_mismatches)[:20]:
        left = baseline[item]
        right = candidate[item]
        print(f"mismatch key={item} vbl={left['VblFrame']}/{right['VblFrame']} "
              f"index={left['IndexHash']}/{right['IndexHash']} "
              f"palette={left['PaletteHash']}/{right['PaletteHash']}")
    return 1 if (unmatched_baseline or unmatched_candidate or
                 index_mismatches or palette_mismatches) else 0


if __name__ == "__main__":
    raise SystemExit(main())
