# SPDX-License-Identifier: GPL-3.0-only
"""Verify unwrapped yaw totals against integer arithmetic through both wrap directions."""
import math
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import imu


def check(exe, sign, legacy):
    # Alternate counts during calibration, then cross +/-180 degrees repeatedly.
    z = [i % 2 + (sign * 5000 if i >= 256 else 0) for i in range(2500)]
    data = b"".join(struct.pack(">7h", 23, 0, 4379, 0, 0, 0, v) for v in z)
    args = ["--legacy"] if legacy else []
    base = subprocess.check_output([exe, *args], input=data).splitlines()
    extra = subprocess.check_output([exe, "--yaw", *args], input=data).splitlines()
    assert len(base) == len(extra) == 5
    alpha = int(65536 * 2 * math.pi * 40 / (2 * math.pi * 40 + 500))
    bias = 0 if legacy else 1998
    rate = raw = filtered = yaw = 0
    for n, value in enumerate(z[256:], 257):
        sample = value * 3996 - bias
        rate += (sample - rate) * alpha // 65536
        raw += sample
        filtered += rate
        yaw += rate * 131 // 65536
        if n % 500:
            continue
        i = n // 500 - 1
        fields = extra[i].split()
        assert len(fields) == 13 and fields[:7] == base[i].split()
        expected = (raw / 65536 / 500, filtered / 65536 / 500,
                    filtered * 131 / 65536**2, yaw / 65536,
                    round(filtered * 131 / 65536) / 65536, round(filtered / 500) / 65536)
        assert all(abs(float(a) - b) < 1e-8 for a, b in zip(fields[7:], expected))
        assert abs(math.remainder(float(fields[3]) - yaw / 65536, 360)) < 1e-6


with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / "attitude"
    imu.build_attitude(exe)
    for direction in (-1, 1):
        for old in (False, True):
            check(exe, direction, old)

    # A one-count Z bias change before 300 s. Vary X to avoid frozen gyro data.
    def second(z):
        return b"".join(imu.BURST.pack(23, 0, 4379, 0, n % 2, 0, z) for n in range(500))

    trace = second(0) * 300 + second(1) * 60
    results = imu.settled_yaw(exe, trace)
    assert results[0][1] > 1.8 and results[1:] == [(0, 0)] * 30
    moved = bytearray(trace)
    imu.BURST.pack_into(moved, 300 * imu.HZ * imu.BURST.size, 23, 0, 4379, 0, 0, 0, 252)
    for bad, reason in ((trace[:-14], "whole seconds"), (moved, "spread exceeded at 300 s")):
        try:
            imu.settled_yaw(exe, bad)
        except ValueError as error:
            assert reason in str(error)
        else:
            raise AssertionError("Invalid calibration input accepted")
