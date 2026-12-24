#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Compare gyro calibration lengths on a stationary BFI1 warm-up recording."""
import argparse
import math
from pathlib import Path
import statistics as st
import struct
import subprocess
import tempfile
from typing import NamedTuple

from imu import (BURST, CAL_MAX_SPREAD, GYRO, GYRO_Q16, HZ, average, bias_code,
                 build_attitude, samples, summarize)

LENGTHS = (256, 512, 1024, 2048)
EARLY = range(5, 35)
SETTLED = range(305, 335)
EVAL_START = SETTLED[-1]


class Result(NamedTuple):
    residual: float
    application: float
    nominal: float
    peak: float


def calibrate(bursts, end, size):
    """Use the half-open tick interval [end-size, end) with firmware rounding."""
    if size not in LENGTHS or end < size or end * BURST.size > len(bursts):
        raise ValueError("Invalid calibration interval")
    block = bursts[(end - size) * BURST.size:end * BURST.size]
    axes = list(zip(*BURST.iter_unpack(block)))[4:]
    if any(max(axis) - min(axis) > CAL_MAX_SPREAD for axis in axes):
        raise ValueError(f"Gyro spread exceeded in {size} ticks ending at {end / HZ:.3f} s")
    return tuple(bias_code(sum(axis) / size) for axis in axes)


def measure(exe, bias, tail, reference):
    data = struct.pack("=3i", *bias) + tail
    output = subprocess.check_output([exe, "--yaw-tail"], input=data)
    count, application, nominal, peak = map(int, output.split())
    if count * BURST.size != len(tail):
        raise ValueError("Incomplete yaw replay")
    residual = math.dist([b / GYRO_Q16 for b in bias], reference) / GYRO
    return Result(residual, application / 65536, nominal / 65536, peak / 65536)


def clean_ends(ends, motion):
    """Drop a paired trial if any candidate overlaps a flagged one-second block."""
    return [end for end in ends if not any((end * HZ - max(LENGTHS)) // HZ <= s < end
                                          for s in motion)]


def report(results, ends):
    print("Samples | median rate residual | median abs app / nominal yaw | "
          "median peak | max abs final nominal | lower abs nominal vs 256")
    for size in LENGTHS:
        rows = [results[end, size] for end in ends]
        medians = [st.median(map(abs, column)) for column in zip(*rows)]
        wins = sum(abs(results[end, size].nominal) < abs(results[end, 256].nominal)
                   for end in ends)
        worst = max(abs(row.nominal) for row in rows)
        print(f"{size:7d}", *(f"{v:12.5f}" for v in (*medians, worst)),
              f"{wins}/{len(ends)}" if size != 256 else "-")


def compare(exe, path, start=EVAL_START):
    if start < EVAL_START:
        raise ValueError(f"Evaluation would overlap calibration; start at {EVAL_START} s or later")
    motion = []
    with path.open("rb") as stream:
        seconds, _ = summarize(stream, motion)
        if len(seconds) < start + 30:
            raise ValueError(f"Need at least {start + 30} whole seconds")
        stream.seek(0)
        bursts = b"".join(BURST.pack(*frame[2:9]) for _, frame in samples(stream))
    reference = average(seconds[-30:])[4:]
    tail = bursts[start * HZ * BURST.size:]
    print(f"Rate residual vs final 30 s (deg/s); yaw in degrees. Flagged seconds: {motion}")
    print(f"Aligned ends: common evaluation [{start}, {len(seconds)}) s")
    for ends in (EARLY, SETTLED):
        results = {(end, size): measure(exe, calibrate(bursts, end * HZ, size), tail, reference)
                   for end in ends for size in LENGTHS}
        print(f"Calibration ends {ends[0]}..{ends[-1]} s")
        report(results, ends)
        clean = clean_ends(ends, motion)
        if len(clean) < len(ends):
            print(f"Without flagged calibration seconds: {len(clean)}/{len(ends)} paired ends")
            if clean:
                report(results, clean)

    print("Start at tick zero: samples | duration s | rate residual | app yaw | "
          "nominal yaw | peak | nominal yaw from common 4.096 s start")
    common = bursts[max(LENGTHS) * BURST.size:]
    for size in LENGTHS:
        bias = calibrate(bursts, size, size)
        direct = measure(exe, bias, bursts[size * BURST.size:], reference)
        matched = measure(exe, bias, common, reference) if size != max(LENGTHS) else direct
        print(f"{size:7d} {size / HZ:.3f}", *(f"{v:12.5f}" for v in (*direct, matched.nominal)))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("files", nargs="+", type=Path)
    parser.add_argument("--evaluate-from", type=int, default=EVAL_START, metavar="SECOND",
                        help="first second for aligned trials (default: 334); startup unchanged")
    args = parser.parse_args()
    try:
        with tempfile.TemporaryDirectory() as tmp:
            exe = Path(tmp) / "attitude"
            build_attitude(exe)
            for path in args.files:
                print(path)
                compare(exe, path, args.evaluate_from)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"{error}\n")
