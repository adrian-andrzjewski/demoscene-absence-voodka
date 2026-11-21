#!/usr/bin/env python3
"""Summarize deterministic VOODKA geometry profile replays.

Input is an aa_benchmark.ps1 output directory. The script verifies repeated
frame/palette hashes, then reports warm-frame geometry-only stage distributions
and scene-work counters. Profile timings are instrumented diagnostics, not
un-instrumented performance qualification data.
"""

from __future__ import annotations

import argparse
import csv
import math
import re
from collections import defaultdict
from pathlib import Path
from statistics import median


RUN_NAME = re.compile(r"^(p[1-8])-(exact|none|ssaa2|ssaa4)-r([1-9][0-9]*)$")
SCENE_STAGE_FIELDS = (
    "scene_transform_wall_ns",
    "scene_sort_wall_ns",
    "scene_projection_wall_ns",
    "scene_transform_project_wall_ns",
)
TIMING_FIELDS = (
    *SCENE_STAGE_FIELDS,
    "clip_projection_wall_ns",
    "triangle_setup_wall_ns",
    "binning_wall_ns",
    "raster_non_sampling_worker_ns",
    "sampling_worker_ns",
    "setup_wall_ns",
    "raster_wall_ns",
    "resolve_wall_ns",
    "presentation_wall_ns",
)
COUNTER_FIELDS = (
    "input_triangles",
    "input_vertex_references",
    "input_points",
    "clipped_triangles",
    "rejected_triangles",
    "prepared_triangles",
    "tile_references",
    "covered_samples",
    "shaded_samples",
)


def percentile(values: list[int], fraction: float) -> int:
    ordered = sorted(values)
    if not ordered:
        return 0
    return ordered[max(0, math.ceil(fraction * len(ordered)) - 1)]


def load_rows(path: Path) -> list[dict[str, str]]:
    with path.open("r", newline="", encoding="utf-8-sig") as source:
        rows = list(csv.DictReader(source))
    # Accept pre-rename profile logs from the first P0 baseline pass. The field
    # originally called coverage_worker_ns already represented the full
    # non-sampling raster worker residual; only its name was corrected.
    for row in rows:
        if ("raster_non_sampling_worker_ns" not in row and
                "coverage_worker_ns" in row):
            row["raster_non_sampling_worker_ns"] = row[
                "coverage_worker_ns"]
    return rows


def key_for_frame(row: dict[str, str]) -> tuple[str, ...]:
    return tuple(row[name] for name in (
        "present_index", "vbl_frame", "modpos", "index_hash_fnv1a64",
        "palette_hash_fnv1a64"))


def summarize_run(run_name: str, metrics_path: Path) -> dict[str, object]:
    match = RUN_NAME.fullmatch(run_name)
    if not match:
        raise ValueError(f"unexpected run directory name: {run_name}")
    scene, mode, repeat = match.groups()
    rows = load_rows(metrics_path)
    active = [row for row in rows if int(row["renderer_frame"]) > 0]
    warm = active[30:]
    if mode == "exact":
        return {
            "scene": scene, "mode": mode, "repeat": int(repeat),
            "rows": rows, "active": active, "warm": [],
        }
    if len(warm) < 2:
        raise ValueError(f"{run_name} has fewer than two warm enhanced frames")
    for row in warm:
        for field in (*TIMING_FIELDS, *COUNTER_FIELDS):
            if field not in row or row[field] == "":
                raise ValueError(f"{metrics_path} lacks {field}")
        if int(row["fallback"]) != 0 or int(row["aa_fallback"]) != 0:
            raise ValueError(f"{run_name} reports fallback in a warm frame")

    def value(row: dict[str, str], name: str) -> int:
        return int(row[name])

    geometry_wall = [
        sum(value(row, field) for field in SCENE_STAGE_FIELDS)
        + value(row, "setup_wall_ns")
        + value(row, "raster_wall_ns")
        + value(row, "resolve_wall_ns")
        for row in warm
    ]
    result: dict[str, object] = {
        "scene": scene,
        "mode": mode,
        "repeat": int(repeat),
        "rows": rows,
        "active": active,
        "warm": warm,
        "frame_count": len(warm),
        "geometry_wall_p50_ns": percentile(geometry_wall, 0.50),
        "geometry_wall_p95_ns": percentile(geometry_wall, 0.95),
        "presentation_p50_ns": percentile(
            [value(row, "presentation_wall_ns") for row in warm], 0.50),
        "presentation_p95_ns": percentile(
            [value(row, "presentation_wall_ns") for row in warm], 0.95),
    }
    for field in TIMING_FIELDS:
        values = [value(row, field) for row in warm]
        result[f"{field}_p50_ns"] = percentile(values, 0.50)
        result[f"{field}_p95_ns"] = percentile(values, 0.95)
    for field in COUNTER_FIELDS:
        values = [value(row, field) for row in warm]
        result[f"{field}_p50"] = int(median(values))
        result[f"{field}_p95"] = percentile(values, 0.95)
    return result


def verify_repeats(runs: list[dict[str, object]]) -> dict[tuple[str, str], int]:
    by_key: dict[tuple[str, str], list[dict[str, object]]] = defaultdict(list)
    for run in runs:
        by_key[(str(run["scene"]), str(run["mode"]))].append(run)
    spreads: dict[tuple[str, str], int] = {}
    for key, pair in by_key.items():
        pair.sort(key=lambda run: int(run["repeat"]))
        if len(pair) < 2:
            raise ValueError(f"{key[0]}/{key[1]} has fewer than two repetitions")
        baseline = pair[0]["rows"]
        for other in pair[1:]:
            rows = other["rows"]
            if len(rows) != len(baseline):
                raise ValueError(f"{key[0]}/{key[1]} repeat row counts differ")
            if [key_for_frame(row) for row in baseline] != [
                    key_for_frame(row) for row in rows]:
                raise ValueError(
                    f"{key[0]}/{key[1]} repeated timeline/image/palette hashes differ")
        medians = [int(run["geometry_wall_p50_ns"]) for run in pair]
        spreads[key] = max(medians) - min(medians)
    return spreads


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("benchmark_directory", type=Path)
    parser.add_argument("--output", type=Path,
                        help="summary CSV (default: geometry-stage-summary.csv in input)")
    arguments = parser.parse_args()
    root = arguments.benchmark_directory.resolve()
    if not root.is_dir():
        parser.error(f"benchmark directory does not exist: {root}")

    runs = []
    for run_dir in sorted(root.iterdir()):
        metrics = run_dir / "profile" / "metrics.csv"
        if run_dir.is_dir() and RUN_NAME.fullmatch(run_dir.name) and metrics.is_file():
            result = summarize_run(run_dir.name, metrics)
            if result["mode"] != "exact":
                runs.append(result)
    if not runs:
        parser.error(f"no enhanced profile runs found under {root}")
    spreads = verify_repeats(runs)

    output = arguments.output or root / "geometry-stage-summary.csv"
    output.parent.mkdir(parents=True, exist_ok=True)
    fixed_fields = [
        "scene", "mode", "repeat", "frame_count",
        "geometry_wall_p50_ns", "geometry_wall_p95_ns",
        "geometry_run_median_spread_ns",
    ]
    fields = fixed_fields + [
        f"{field}_p50_ns" for field in TIMING_FIELDS
    ] + [
        f"{field}_p95_ns" for field in TIMING_FIELDS
    ] + [
        f"{field}_p50" for field in COUNTER_FIELDS
    ] + [
        f"{field}_p95" for field in COUNTER_FIELDS
    ]
    with output.open("w", newline="", encoding="utf-8") as destination:
        writer = csv.DictWriter(destination, fieldnames=fields)
        writer.writeheader()
        for run in sorted(runs, key=lambda item: (
                str(item["scene"]), str(item["mode"]), int(item["repeat"]))):
            key = (str(run["scene"]), str(run["mode"]))
            record = {field: run[field] for field in fields if field in run}
            record["geometry_run_median_spread_ns"] = spreads[key]
            writer.writerow(record)

    print("scene mode repeat frames geometry_p50_ms geometry_p95_ms run_spread_ms input_triangles_p50 tile_refs_p50")
    for run in sorted(runs, key=lambda item: (
            str(item["scene"]), str(item["mode"]), int(item["repeat"]))):
        key = (str(run["scene"]), str(run["mode"]))
        print(
            f"{run['scene']} {run['mode']} {run['repeat']} {run['frame_count']} "
            f"{int(run['geometry_wall_p50_ns']) / 1e6:.4f} "
            f"{int(run['geometry_wall_p95_ns']) / 1e6:.4f} "
            f"{spreads[key] / 1e6:.4f} "
            f"{run['input_triangles_p50']} {run['tile_references_p50']}"
        )
    print(f"wrote {output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
