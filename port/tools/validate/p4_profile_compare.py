#!/usr/bin/env python3
"""Compare deterministic exact P4 face-submission timing campaigns."""

from __future__ import annotations

import csv
import math
import statistics
import sys
from pathlib import Path


PAIRS = 7
WARM_PRESENTS = 30
T95_DF6 = 2.447


def require(condition: bool, message: str) -> None:
    if not condition:
        raise ValueError(message)


def read_csv(path: Path) -> list[dict[str, str]]:
    with path.open("r", encoding="utf-8-sig", newline="") as source:
        return list(csv.DictReader(source))


def read_run(campaign: Path, repeat: int) -> dict[str, tuple[str, str, int]]:
    frames = [row for row in read_csv(campaign / "frames.csv")
              if row["Scene"] == "p4" and row["Mode"] == "exact" and
              int(row["Repeat"]) == repeat]
    metrics = read_csv(campaign / f"p4-exact-r{repeat}" / "profile" /
                       "metrics.csv")
    require(len(frames) == len(metrics),
            f"{campaign.name} repeat {repeat}: frame/metric row count differs")
    frames_by_index = {int(row["PresentIndex"]): row for row in frames}
    result: dict[str, tuple[str, str, int]] = {}
    for metric in metrics:
        index = int(metric["present_index"])
        require(index in frames_by_index,
                f"{campaign.name} repeat {repeat}: no frame metadata at {index}")
        frame = frames_by_index[index]
        require(int(metric["vbl_frame"]) == int(frame["VblFrame"]) and
                int(metric["modpos"]) == int(frame["ModPos"]) and
                metric["index_hash_fnv1a64"] == frame["IndexHash"] and
                metric["palette_hash_fnv1a64"] == frame["PaletteHash"],
                f"{campaign.name} repeat {repeat}: profile/frame key mismatch at {index}")
        result[frame["FrameKey"]] = (
            frame["IndexHash"], frame["PaletteHash"],
            int(metric["p4_scene_submit_wall_ns"]))
    require(len(result) == len(frames),
            f"{campaign.name} repeat {repeat}: duplicate exact frame key")
    return result


def main(root: Path) -> int:
    require(root.is_dir(), f"campaign root does not exist: {root}")
    pair_deltas: list[float] = []
    control_medians: list[float] = []
    candidate_medians: list[float] = []
    matching_frames = 0
    for pair in range(1, PAIRS + 1):
        control_dir = root / f"pair-{pair:02d}-control"
        candidate_dir = root / f"pair-{pair:02d}-candidate"
        require(control_dir.is_dir() and candidate_dir.is_dir(),
                f"pair {pair} is incomplete")
        control_repeat_medians: list[float] = []
        candidate_repeat_medians: list[float] = []
        for repeat in (1, 2):
            control = read_run(control_dir, repeat)
            candidate = read_run(candidate_dir, repeat)
            require(control.keys() == candidate.keys(),
                    f"pair {pair} repeat {repeat}: exact frame keys differ")
            paired_control: list[int] = []
            paired_candidate: list[int] = []
            for key in control:
                control_hashes = control[key][:2]
                candidate_hashes = candidate[key][:2]
                require(control_hashes == candidate_hashes,
                        f"pair {pair} repeat {repeat}: exact frame hash differs at {key}")
                matching_frames += 1
            # Ignore the first 30 presentations as startup/cold-cache frames.
            for metric_index, key in enumerate(control):
                if metric_index < WARM_PRESENTS:
                    continue
                before = control[key][2]
                after = candidate[key][2]
                if before > 0 and after > 0:
                    paired_control.append(before)
                    paired_candidate.append(after)
            require(paired_control and paired_candidate,
                    f"pair {pair} repeat {repeat}: no measured P4 face submissions")
            control_repeat_medians.append(statistics.median(paired_control))
            candidate_repeat_medians.append(statistics.median(paired_candidate))
        control_pair = statistics.median(control_repeat_medians)
        candidate_pair = statistics.median(candidate_repeat_medians)
        regression = 100.0 * (candidate_pair / control_pair - 1.0)
        control_medians.append(control_pair)
        candidate_medians.append(candidate_pair)
        pair_deltas.append(regression)
        print(f"pair {pair:02d}: control={control_pair:.0f} ns "
              f"candidate={candidate_pair:.0f} ns change={regression:+.2f}%")

    mean = statistics.mean(pair_deltas)
    half_width = T95_DF6 * statistics.stdev(pair_deltas) / math.sqrt(PAIRS)
    median_change = statistics.median(pair_deltas)
    print(f"P4 exact face submission: control median="
          f"{statistics.median(control_medians):.0f} ns, candidate median="
          f"{statistics.median(candidate_medians):.0f} ns, paired median="
          f"{median_change:+.2f}%, 95% CI=[{mean-half_width:+.2f}%,"
          f"{mean+half_width:+.2f}%], byte-identical frames={matching_frames}")
    return 0


if __name__ == "__main__":
    try:
        if len(sys.argv) != 2:
            raise ValueError("usage: p4_profile_compare.py <exact-pairs-directory>")
        raise SystemExit(main(Path(sys.argv[1]).resolve()))
    except (OSError, ValueError, KeyError, statistics.StatisticsError) as error:
        print(f"P4 profile comparison failed: {error}", file=sys.stderr)
        raise SystemExit(1)
