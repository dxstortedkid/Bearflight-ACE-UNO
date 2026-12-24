# SPDX-License-Identifier: GPL-3.0-only
"""Verify that temperature scoring uses only the first trace and never extrapolates."""
import math
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import warmup


def reading(code, shift=0, tilt=0):
    # Invert the profile with a known +2 mg/C slope and arbitrary inclination.
    length = 1 + (2 * code / warmup.TEMP + shift) / 1000
    axis = (math.sin(tilt), 0, math.cos(tilt))
    raw = [(v * length * 65536**2 / g + o) / 16
           for v, o, g in zip(axis, warmup.OFFSET, warmup.GAIN)]
    return (*raw, code, 0, 0, 0)


ref = [reading(i) for i in range(-100, 101)]
repeat = [reading(i, shift=3, tilt=0.25) for i in range(0, 201)]
count, before, after = warmup.score(ref, repeat)
assert count == 101 and before > 3 and abs(after - 3) < 1e-10
assert abs(warmup.angle(warmup.corrected(ref[100]), warmup.corrected(repeat[0]))
           - math.degrees(0.25)) < 1e-10
assert abs(warmup.departure(ref[100])) < 1e-10
assert warmup.score(ref, [reading(101)] * 90) is None
assert not list(warmup.common_bins(ref, [reading(101)] * 90))
bins = list(warmup.common_bins(ref, repeat))
assert len(bins) == 3 and all(abs(b - a - 3) < 1e-10 for _, _, _, a, b in bins)
assert not list(warmup.common_bins(ref, repeat[:4]))
assert [k for k, *_ in warmup.common_bins(ref, ref)] == list(range(-3, 3))
for invalid in ([reading(10)] * 90, repeat.copy()):
    try:
        warmup.score(invalid, repeat)
    except ValueError:
        pass
    else:
        raise AssertionError("Constant temperature or duplicate capture accepted")
