# SPDX-License-Identifier: GPL-3.0-only
"""Independent integer controller, mixer and linear frequency-response checks."""
import binascii
import cmath
import contextlib
import io
import math
from pathlib import Path
import random
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import dterm as d
from imu import BURST

Q = 65536


def limit(x, bound):
    return max(-bound * Q, min(x, bound * Q))


def mix(axes, throttle):
    r, p, y = axes
    motors = [throttle * Q + offset for offset in (p-r+y, -p-r-y, p+r-y, -p+r+y)]
    lo, hi = 1065 * Q, 2000 * Q
    a, b = lo - min(motors), hi - max(motors)
    shift = (a + b + 1) // 2 if a > b else max(a, min(0, b))
    return [max(1065, min(2000, (m + shift) // Q)) for m in motors], a > b


def reference(data, bias):
    rate, integ, filt = [0] * 3, [0] * 3, [0] * 3
    exact = [0, 0]
    for n, frame in enumerate(BURST.iter_unpack(data)):
        raw = [v * 3996 - b for v, b in zip(frame[4:], bias)]
        delta = [(x - y) * 21922 // Q for x, y in zip(raw, rate)]
        rate = [x + y for x, y in zip(rate, delta)]
        if n == 0:
            yield (raw[0], rate[0], *([0] * 10), rate[1], 0, 0, 0, 0)
            continue
        pi = []
        for i in range(3):
            kp, ki = (0.65, 0.35) if i < 2 else (1.2, 0.25)
            di = (-rate[i] * int(ki * Q) // Q) * 131 // Q
            integ[i] = limit(integ[i] + di, 200)
            pi.append((-rate[i] * int(kp * Q) // Q) + integ[i])
            filt[i] = (16372 * delta[i] + (Q - 16372) * filt[i]) // Q
        motors = []
        limited = clipped = 0
        for m, diff in enumerate(((0, 0), filt, delta)):
            u = [pi[0] - 6 * diff[0], pi[1] - 6 * diff[1], pi[2]]
            axes = [limit(x, 350) for x in u]
            if u[:2] != axes[:2]:
                limited |= 1 << m
            if m == 1:
                pid = axes[:2]
            out, clip = mix(axes, min(1500, 1065 + 12 * (n + 1)))
            clipped |= clip << m
            motors.append(out)
        change = [abs(a - b) for a, b in zip(*motors[:2])]
        exact = [limit(total - 7 * r, 200 * 10000) for total, r in zip(exact, rate)]
        yield (raw[0], rate[0], -6*filt[0], -6*filt[1], -6*delta[0], -6*delta[1],
               sum(v*v for v in change), max(change), limited, clipped, *pid, rate[1],
               *integ[:2], *(round(v / 10000) for v in exact))


with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / "dterm"
    d.build(exe)
    for hz in d.TONES:
        z = cmath.exp(-1j * math.tau * hz / 500)
        gyro = 21922 / (Q - (Q - 21922) * z)
        bypass = -6 * (1 - z) * gyro
        filtered = bypass * 16372 / (Q - (Q - 16372) * z)
        for measured, ideal in zip(d.tone(exe, hz), (gyro, filtered, bypass)):
            assert abs(measured - ideal) < 0.00002

    rng = random.Random(42)
    data = b"".join(d.burst(*(rng.uniform(-a, a) for _ in range(3)))
                    for a in (1, 100, 800) for _ in range(2000))
    bias = (38977, -83697, -15469)
    rows = list(d.replay(exe, data, bias))
    assert rows == list(reference(data, bias))
    assert any(r[8] for r in rows) and any(r[9] for r in rows)
    for a, expected in ((100, [0, 0, 1, 0, 0, 2]), (300, [0, 10, 9, 0, 23, 16])):
        data = b"".join(d.burst(x, x) * 100 for x in (0, a, -a, 0))
        stats = d.Stats()
        for row in d.replay(exe, data):
            stats.add(row)
        assert stats.limits == expected

    for bad in (b"", d.burst(0)[:-1], bytes(14), d.burst(0) * 250):
        try:
            d.replay(exe, bad)
        except subprocess.CalledProcessError:
            continue
        raise AssertionError("Invalid input accepted")

    # Nonzero bias, a one-count rate change after calibration, and a span
    # flag exactly at the boundary between the two scored seconds.
    trace = Path(tmp) / "test.bin"
    with trace.open("wb") as stream:
        for n in range(2000):
            x = 10 + (n >= 256)
            z = 4096 + 129 * (n == 1500)
            frame = struct.pack("<II7hHH", n, n * 2000, 0, 0, z, 0, x, -x, n % 2, 0, 0)
            stream.write(frame + struct.pack("<H", binascii.crc_hqx(frame, 0xffff)))
    output = io.StringIO()
    with contextlib.redirect_stdout(output):
        d.recording(exe, trace)
    text = output.getvalue()
    assert "bias codes (39960, -39960, 1998) flagged seconds [3]" in text
    assert "Quiet: 500 ticks" in text and "Flagged: 500 ticks" in text
    assert "Roll I (us): nominal -" in text and "Pitch I (us): nominal +" in text
