#!/usr/bin/env python3
"""Compare geometry timings on matching deterministic replay frames."""

from __future__ import annotations

import argparse
import csv
import math
import re
from collections import Counter
from pathlib import Path
from statistics import median


RUN_NAME = re.compile(r"^(p[1-8])-(exact|none|ssaa2|ssaa4)-r([1-9][0-9]*)$")
SCENE_STAGE_FIELDS = (
    "scene_transform_wall_ns",
    "scene_sort_wall_ns",
    "scene_projection_wall_ns",
    "scene_transform_project_wall_ns",
)


def percentile(values: list[int], fraction: float) -> int:
    ordered = sorted(values)
    if not ordered:
        return 0
    return ordered[max(0, math.ceil(fraction * len(ordered)) - 1)]


def read_run(directory: Path) -> tuple[tuple[str, str, int], dict[tuple[str, ...], int]]:
    match = RUN_NAME.fullmatch(directory.name)
    if not match:
        raise ValueError(f"unexpected run directory: {directory.name}")
    scene, mode, repeat = match.groups()
    path = directory / "profile" / "metrics.csv"
    with path.open("r", newline="", encoding="utf-8-sig") as source:
        rows = list(csv.DictReader(source))
    active = [row for row in rows if int(row["renderer_frame"]) > 0]
    warm = active[30:]
    occurrence: Counter[tuple[str, str]] = Counter()
    timings: dict[tuple[str, ...], int] = {}
    for row in warm:
        base = (row["vbl_frame"], row["modpos"])
        key = (*base, str(occurrence[base]))
        occurrence[base] += 1
        geometry = sum(int(row[field]) for field in SCENE_STAGE_FIELDS)
        geometry += sum(int(row[field]) for field in (
            "setup_wall_ns", "raster_wall_ns", "resolve_wall_ns"))
        timings[key] = geometry
    if len(warm) < 2:
        raise ValueError(f"{directory.name} has fewer than two warm geometry frames")
    return (scene, mode, int(repeat)), timings


def load_runs(root: Path, mode: str) -> dict[tuple[str, str, int], dict[tuple[str, ...], int]]:
    result = {}
    for directory in sorted(root.iterdir()):
        match = RUN_NAME.fullmatch(directory.name)
        if directory.is_dir() and match and match.group(2) == mode:
            key, timings = read_run(directory)
            result[key] = timings
    return result


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("--scenes", default="")
    parser.add_argument("--mode", default="none")
    args = parser.parse_args()
    baseline = load_runs(args.baseline.resolve(), args.mode)
    candidate = load_runs(args.candidate.resolve(), args.mode)
    missing_baseline = sorted(set(candidate) - set(baseline))
    missing_candidate = sorted(set(baseline) - set(candidate))
    if missing_baseline or missing_candidate:
        raise ValueError(
            f"profile run sets differ: missing_baseline={missing_baseline} "
            f"missing_candidate={missing_candidate}")
    scenes = {scene.strip() for scene in args.scenes.split(",") if scene.strip()}
    keys = sorted(set(baseline) & set(candidate))
    if scenes:
        keys = [key for key in keys if key[0] in scenes]
    keys = [key for key in keys if key[1] == args.mode]
    if not keys:
        raise ValueError("no matching scene/mode/repeat profiles")

    print("scene repeat base_p50_ms candidate_p50_ms paired_median_pct common_frames")
    total_common = 0
    worst_regression = 0.0
    failed = False
    for run_key in keys:
        base = baseline[run_key]
        test = candidate[run_key]
        common = sorted(base.keys() & test.keys())
        if not common:
            raise ValueError(f"no matching frame keys for {run_key}")
        base_values = [base[key] for key in common]
        test_values = [test[key] for key in common]
        paired = [100.0 * (test[key] / base[key] - 1.0)
                  for key in common if base[key] > 0]
        base_p50 = percentile(base_values, 0.5) / 1.0e6
        test_p50 = percentile(test_values, 0.5) / 1.0e6
        paired_median = median(paired)
        worst_regression = max(worst_regression, paired_median)
        total_common += len(common)
        failed |= set(base) != set(test)
        print(f"{run_key[0]} {run_key[2]} {base_p50:.4f} {test_p50:.4f} "
              f"{paired_median:+.2f}% {len(common)}")
    print(f"runs={len(keys)} common_frames={total_common} "
          f"worst_median_regression={worst_regression:+.2f}% "
          f"unmatched_frames={'yes' if failed else 'no'}")
    return 1 if failed else 0


if __name__ == "__main__":
    raise SystemExit(main())
