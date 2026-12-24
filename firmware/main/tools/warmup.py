#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Compare two stationary BFI1 runs of the same calibrated bench MPU-6500."""
import argparse
import math
from pathlib import Path
import statistics as st

from imu import GYRO, TEMP, average, summarize, vector

# Individual D4/D8 bench profile. Apply to averaged raw axes before taking the norm.
OFFSET = (361, 5, 4008)
GAIN = (65382, 65292, 65007)
WINDOW = 30


def corrected(row):
    return tuple((16 * raw - bias) * gain / 65536**2
                 for raw, bias, gain in zip(row[:3], OFFSET, GAIN))


def departure(row):
    """Signed deviation of the mean acceleration vector's length from 1 g, in mg."""
    return 1000 * (math.hypot(*corrected(row)) - 1)


def angle(a, b):
    dot = sum(x * y for x, y in zip(a, b)) / (math.hypot(*a) * math.hypot(*b))
    return math.degrees(math.acos(max(-1, min(1, dot))))


def describe(rows):
    """Report within-run changes; different stand inclinations change the absolute axes."""
    blocks = [average(rows[i:i + WINDOW]) for i in range(0, len(rows), WINDOW)]
    first, last = blocks[0], blocks[-1]
    norm = list(map(departure, blocks))
    a = corrected(first)
    tilt = max(angle(a, corrected(row)) for row in rows)
    print(f"First vs last {WINDOW} s: T change {(last[3] - first[3]) / TEMP:+.3f} C, "
          f"|a|-1g {norm[0]:+.3f} -> {norm[-1]:+.3f} mg, delta {norm[-1]-norm[0]:+.3f} mg")
    print("Corrected axis change (mg):",
          vector([1000 * (b - x) for b, x in zip(corrected(last), a)]))
    print("Gyro change (deg/s):", vector([b - x for b, x in zip(last[4:], first[4:])], GYRO))
    print(f"Maximum 1 s direction change from first {WINDOW} s mean: {tilt:.3f} deg")
    print("Start s | mean temperature code | |a|-1g (mg) | vs final block (mg)")
    for i, block in enumerate(blocks):
        print(f"{i * WINDOW:7d} | {block[3]:.2f} | {norm[i]:+.3f} | {norm[i]-norm[-1]:+.3f}")


def load(path, motion=None):
    print(path)
    with path.open("rb") as stream:
        rows, _ = summarize(stream, motion)
    if len(rows) < 3 * WINDOW or len(rows) % WINDOW:
        raise ValueError(f"Need at least 90 s in whole {WINDOW} s blocks")
    if any(not 0.8 <= math.hypot(*corrected(r)) <= 1.2 for r in rows):
        raise ValueError("Check mounting, calibration and motion before comparing stationary runs")
    return rows


def score(reference, repeat):
    """Fit only the reference run. No intercept adjustment on the second run."""
    if reference == repeat:
        raise ValueError("Identical sensor means; provide independent recordings")
    codes = [r[3] for r in reference]
    low, high = min(codes), max(codes)
    if high - low < 0.1 * TEMP:
        raise ValueError("Reference temperature span below 0.1 C")
    model = st.linear_regression(codes, list(map(departure, reference)))
    inside = [r for r in repeat if low <= r[3] <= high]
    print(f"Reference: codes {low:.2f}..{high:.2f}, slope {model.slope * TEMP:+.3f} mg/C, "
          f"intercept at code 0 {model.intercept:+.3f} mg")
    print(f"Repeat in reference range: {len(inside)}/{len(repeat)} s")
    if not inside:
        print("No common temperature range; no prediction scored")
        return None
    predicted = [model.slope * r[3] + model.intercept for r in inside]
    raw = list(map(departure, inside))
    residual = [x - y for x, y in zip(raw, predicted)]
    span = (max(r[3] for r in inside) - min(r[3] for r in inside)) / TEMP
    before, after = [math.sqrt(st.fmean(x * x for x in v)) for v in (raw, residual)]
    print(f"Overlap span {span:.3f} C; RMS deviation from 1 g: "
          f"{before:.3f} -> {after:.3f} mg; mean residual {st.fmean(residual):+.3f} mg")
    if span < 0.1 or len(inside) < WINDOW:
        print("WARNING: narrow overlap; insufficient coverage to assess transfer")
    return len(inside), before, after


def common_bins(reference, repeat):
    """Match 1 s means by die temperature code in fixed 0.1 C bins."""
    low = max(min(r[3] for r in trace) for trace in (reference, repeat))
    high = min(max(r[3] for r in trace) for trace in (reference, repeat))

    def bins(rows):
        grouped = {}
        for r in rows:
            if low <= r[3] <= high:
                grouped.setdefault(math.floor(r[3] * 10 / TEMP), []).append(departure(r))
        return grouped

    left, right = bins(reference), bins(repeat)
    for key in sorted(left.keys() & right.keys()):
        a, b = left[key], right[key]
        if min(len(a), len(b)) >= 5:
            yield key, len(a), len(b), st.fmean(a), st.fmean(b)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path)
    parser.add_argument("repeat", type=Path)
    args = parser.parse_args()
    try:
        first = load(args.reference)
        describe(first)
        motion = []
        second = load(args.repeat, motion)
        describe(second)
        print(f"Initial direction difference: "
              f"{angle(corrected(average(first[:WINDOW])), corrected(average(second[:WINDOW]))):.3f} deg")
        score(first, second)
        if motion:
            print("Sensitivity check: omit flagged repeat seconds:", *motion)
            flagged = set(motion)
            score(first, [row for i, row in enumerate(second) if i not in flagged])
        print("Bin start code | seconds per run | mean |a|-1g per run (mg) | repeat - reference (mg)")
        for k, n, m, x, y in common_bins(first, second):
            print(f"{k * TEMP / 10:14.2f} | {n:3d} {m:3d} | {x:+.3f} {y:+.3f} | {y-x:+.3f}")
    except (OSError, ValueError) as error:
        parser.exit(1, f"{error}\n")
