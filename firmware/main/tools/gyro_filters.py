#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Compare matched low-pass filters and a fixed notch on the same gyro bursts."""
import argparse
import cmath
import math
from pathlib import Path
import subprocess
import tempfile

import gyro_fft as fft
from imu import HZ

NOTCH_HZ = 49.25
NOTCH_Q = 10


def pt1(alpha):
    return alpha, 0, 0, alpha - 1, 0


def designs(alpha):
    """Normalized b0, b1, b2, a1, a2. Match the application's digital half-power point."""
    w = math.tau * fft.half_power(alpha) / HZ
    # Each identical PT2 stage must have power gain 1/sqrt(2) at the target.
    d = 2 * (1 - math.cos(w)) / (math.sqrt(2) - 1)
    stage = pt1((math.sqrt(d * d + 4 * d) - d) / 2)

    k = math.tan(w / 2)
    norm = 1 / (1 + math.sqrt(2) * k + k * k)
    b = k * k * norm
    butter = (b, 2 * b, b, 2 * (k * k - 1) * norm, (1 - math.sqrt(2) * k + k * k) * norm)

    angle = math.tau * NOTCH_HZ / HZ
    width = math.sin(angle) / (2 * NOTCH_Q)
    gain = 1 / (1 + width)
    c = -2 * math.cos(angle) * gain
    notch = (gain, c, gain, c, (1 - width) * gain)
    return {"PT1": (pt1(alpha),), "PT2": (stage, stage), "Butterworth": (butter,),
            "PT1+notch": (pt1(alpha), notch)}


def transfer(sections, hz):
    z = cmath.exp(-1j * math.tau * hz / HZ)
    return math.prod((b0 + b1 * z + b2 * z * z) / (1 + a1 * z + a2 * z * z)
                     for b0, b1, b2, a1, a2 in sections)


def step(sections):
    """Linear unit step, time zero at the first changed input sample."""
    values = [1.0] * HZ
    for b0, b1, b2, a1, a2 in sections:
        x1 = x2 = y1 = y2 = 0.0
        for i, x in enumerate(values):
            y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2
            x2, x1, y2, y1 = x1, x, y1, y
            values[i] = y
    return values


def response(exe):
    alpha, baseline = fft.probe(exe)
    filters = designs(alpha)
    print(f"PT1/PT2/Butterworth half-power {fft.half_power(alpha):.3f} Hz; "
          f"notch {NOTCH_HZ} Hz Q={NOTCH_Q}")
    print("Filter | phase delay ms at 10 / 20 Hz | gain dB at 50 / 100 Hz | "
          "step 90% ms | overshoot % | settle +/-2% ms")
    for name, sections in filters.items():
        ratios = baseline if name == "PT1" else fft.probe(exe, sections)[1]
        delays = [-1000 * cmath.phase(ratios[f]) / (math.tau * f) for f in (10, 20)]
        gains = [20 * math.log10(abs(ratios[f])) for f in (50, 100)]
        values = step(sections)
        rise = next(i for i, v in enumerate(values) if v >= 0.9)
        settle = 1 + max(i for i, v in enumerate(values) if abs(v - 1) > 0.02)
        print(f"{name:12s}", *(f"{v:8.3f}" for v in (*delays, *gains)),
              f"{rise * 1000 / HZ:6.1f} {max(0, max(values) - 1) * 100:8.3f} {settle * 1000 / HZ:6.1f}")
    return filters


def compare(exe, path, filters):
    bursts, motion = fft.load(path)
    print("Group | windows | filter | RMS X/Y/Z (deg/s) | Y 48-51 Hz (deg/s)")
    for name, sections in filters.items():
        # Keep the application Q16.16 path as the baseline. Candidates are double precision.
        _, windows = fft.replay(exe, bursts, () if name == "PT1" else sections)
        groups = fft.welch(windows, motion)
        for label, (starts, axes) in groups.items():
            y_band = fft.rms(axes[4], 48 - fft.DF, 51)
            print(f"{label:8s} {len(starts):4d} {name:12s}",
                  *(f"{fft.rms(p):.6f}" for p in axes[3:]), f"{y_band:.6f}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("files", nargs="*", type=Path)
    args = parser.parse_args()
    try:
        with tempfile.TemporaryDirectory() as tmp:
            exe = Path(tmp) / "gyro_fft"
            fft.build(exe)
            filters = response(exe)
            for path in args.files:
                print(path)
                compare(exe, path, filters)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"{error}\n")
