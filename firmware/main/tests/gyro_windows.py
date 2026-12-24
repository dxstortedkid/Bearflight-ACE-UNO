# SPDX-License-Identifier: GPL-3.0-only
"""Verify bias window boundaries, rejection rules and the yaw-only C replay."""
import math
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import gyro_windows as gw
import imu


def burst(x=0, y=0, z=0):
    return imu.BURST.pack(23, 0, 4379, 0, x, y, z)


def reject(fn, *args):
    try:
        fn(*args)
    except ValueError:
        return
    raise AssertionError(f"{fn.__name__} accepted invalid input")


for size in gw.LENGTHS:
    # One eighth of a count is exactly 499.5 bias codes. Exclude both sentinels.
    block = burst(1, -1, 0) * (size // 8) + burst() * (size * 7 // 8)
    data = burst(999) + block + burst(-999)
    assert gw.calibrate(data, size + 1, size) == (500, -500, 0)
    assert gw.calibrate(burst(-32768, 32767) * size, size, size) == (-32768 * 3996, 32767 * 3996, 0)
    gw.calibrate(burst(z=250) + block, size, size)
    reject(gw.calibrate, burst(z=251) + block, size, size)
    reject(gw.calibrate, data, size - 1, size)
    reject(gw.calibrate, data, size + 3, size)

# The 2048-tick window ending at 305 s reaches into second 300, never 299 or 305.
assert gw.clean_ends([305], [299, 305]) == [305]
assert gw.clean_ends([305], [300]) == []
assert gw.clean_ends(range(320, 329), [322]) == [320, 321, 322, 328]
reject(gw.compare, None, None, gw.EVAL_START - 1)

with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / "attitude"
    imu.build_attitude(exe)
    z = [5000] * 1000 + [-5000] * 2000
    tail = b"".join(burst(i % 2, 0, value) for i, value in enumerate(z))
    bias = (0, 0, -500)
    result = gw.measure(exe, bias, tail, (0, 0, 0))
    alpha = int(65536 * 2 * math.pi * 40 / (2 * math.pi * 40 + 500))
    rate = total = peak = app = 0
    for value in z:
        rate += (value * 3996 + 500 - rate) * alpha // 65536
        total += rate
        peak = max(peak, abs(total))
        app += rate * 131 // 65536
    assert math.isclose(result.residual, (500 / 3996) / 16.4)
    assert result.application == app / 65536
    assert result.nominal == round(total / 500) / 65536 < -360
    assert result.peak == round(peak / 500) / 65536
    for bad in (b"", tail[:-1], burst() * 300):
        try:
            gw.measure(exe, bias, bad, (0, 0, 0))
        except subprocess.CalledProcessError:
            continue
        raise AssertionError("Invalid tail accepted")
