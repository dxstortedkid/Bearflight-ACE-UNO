#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Replay the 500 Hz derivative path and compare paired Quad-X commands."""
import argparse
import cmath
import math
from pathlib import Path
import struct
import subprocess
import tempfile

from imu import BURST, CAL_SAMPLES, GYRO, HZ, bias_code, samples, summarize

Q = 65536
# Raw and filtered roll; D and bypass roll/pitch; motor SSE and peak;
# axis and mixer masks (PI, PID, bypass); limited PID roll/pitch;
# filtered pitch; application and fractional roll/pitch integrals.
ROW = struct.Struct("=17i")
TONES = (1, 5, 10, 20, 30, 40, 49.25, 50, 80, 100, 150, 200)


def build(exe, flags=()):
    root = Path(__file__).resolve().parents[1]
    subprocess.run(["cc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", *flags,
                    "-Iinclude", "-Isrc", "tools/dterm.c", "src/gy91/mpu.c", "src/rc_stub.c",
                    "src/ctrl.c", "src/mixer.c", "-o", exe], cwd=root, check=True)


def replay(exe, bursts, bias=(0, 0, 0)):
    data = struct.pack("=3i", *bias) + bursts
    result = subprocess.check_output([exe], input=data)
    if len(result) * BURST.size != len(bursts) * ROW.size:
        raise ValueError("Incomplete controller output")
    return ROW.iter_unpack(result)


class Stats:
    def __init__(self):
        self.n = self.motor_ss = self.motor_peak = 0
        self.ss = [0] * 6
        self.peak = [0] * 6
        self.limits = [0] * 6

    def add(self, row):
        self.n += 1
        for i, v in enumerate(row[2:6] + row[10:12]):
            self.ss[i] += v * v
            self.peak[i] = max(self.peak[i], abs(v))
        self.motor_ss += row[6]
        self.motor_peak = max(self.motor_peak, row[7])
        for i, mask in enumerate(row[8:10]):
            for m in range(3):
                self.limits[3 * i + m] += (mask >> m) & 1

    def report(self, name):
        if not self.n:
            return
        print(f"{name}: {self.n} ticks; RMS / absolute peak (us)")
        for i, axis in enumerate(("D roll", "D pitch", "Bypass roll", "Bypass pitch",
                                  "PID roll", "PID pitch")):
            print(f"  {axis:13} {math.sqrt(self.ss[i] / self.n) / Q:.6f} / {self.peak[i] / Q:.6f}")
        print(f"  PID-PI motors {math.sqrt(self.motor_ss / (4 * self.n)):.6f} / {self.motor_peak}")
        print("  PI / PID / bypass: RP limited", *self.limits[:3], "mixer clipped", *self.limits[3:])


class Integral:
    """Audit the unclamped I path with exact integer sums, in Q16.16 codes."""
    def __init__(self):
        self.error = self.weighted = self.actual = 0
        self.peak_error = self.carry = 0

    def add(self, gyro, value, carry):
        self.error -= gyro
        term = (-gyro * int(0.35 * Q)) // Q
        self.weighted += term
        self.actual += term * (Q // HZ) // Q
        if abs(self.actual) >= 200 * Q or self.actual != value:
            raise ValueError("Integral limited or unexpected I configuration")
        self.carry = carry
        diff = abs(10000 * carry - 7 * self.error)
        if diff > 5000 or (diff == 5000 and carry % 2):
            raise ValueError("Fractional I differs from the exact nominal sum")
        self.peak_error = max(self.peak_error, diff)

    def report(self, axis):
        nominal = 0.35 * self.error / (HZ * Q)
        accumulated = self.weighted * (Q // HZ) / Q**2
        actual = self.actual / Q
        print(f"{axis} I (us): nominal {nominal:+.6f}, before final shifts {accumulated:+.6f}, "
              f"actual {actual:+.6f}, shift contribution {actual - accumulated:+.6f}")
        print(f"  carry {self.carry / Q:+.8f}, peak error {self.peak_error / (10000 * Q):.10f} us")


def recording(exe, path):
    motion = []
    with path.open("rb") as stream:
        seconds, windows = summarize(stream, motion)
        if len(seconds) <= 2:
            raise ValueError("Need more than two seconds for replay")
        stream.seek(0)
        bursts = b"".join(BURST.pack(*frame[2:9]) for _, frame in samples(stream)
                          if frame[0] >= CAL_SAMPLES)
    bias = tuple(map(bias_code, windows[0]))
    print(path, "bias codes", bias, "flagged seconds", motion)
    groups = [Stats(), Stats()]
    roll, pitch = Integral(), Integral()
    for i, row in enumerate(replay(exe, bursts, bias), start=CAL_SAMPLES):
        if i > CAL_SAMPLES:  # First tick is below the active throttle threshold.
            roll.add(row[1], row[13], row[15])
            pitch.add(row[12], row[14], row[16])
        if i >= 2 * HZ:
            groups[i // HZ in motion].add(row)
    for name, group in zip(("Quiet", "Flagged"), groups):
        group.report(name)
    roll.report("Roll")
    pitch.report("Pitch")


def burst(x, y=0, z=0):
    return BURST.pack(0, 0, 4096, 0, round(GYRO * x), round(GYRO * y), round(GYRO * z))


def tone(exe, hz):
    """Complex response relative to the quantized input, over four complete seconds."""
    w = math.tau * hz / HZ
    bursts = b"".join(burst(20 * math.sin(w * i)) for i in range(5 * HZ))
    rows = list(replay(exe, bursts))[HZ:]
    weights = [cmath.exp(-1j * w * i) for i in range(len(rows))]

    def component(k):
        return sum(row[k] * z for row, z in zip(rows, weights))

    x = component(0)
    return tuple(component(k) / x for k in (1, 2, 4))


def sweep(exe):
    print("Hz | gyro gain / delay ms | D gain / delay ms | bypass gain / delay ms")
    for hz in TONES:
        gyro, d, bypass = tone(exe, hz)
        # A negative ideal derivative has phase -pi/2 for positive frequencies.
        delay = -1000 / (math.tau * hz)
        print(f"{hz:6.2f} {abs(gyro):.5f} {delay * cmath.phase(gyro):.4f}",
              *(f"{abs(v):.5f} {delay * cmath.phase(1j * v):.4f}" for v in (d, bypass)))


def transient(exe, amplitude):
    # Short plateaus keep the application frozen-sample detector active.
    block = HZ // 5
    data = b"".join(burst(x, x) * block for x in (0, amplitude, -amplitude, 0))
    rows = list(replay(exe, data))
    for i, name in enumerate(("Step", "Reversal", "Return"), 1):
        segment = rows[i * block:(i + 1) * block]
        stats = Stats()
        for row in segment:
            stats.add(row)
        stats.report(f"{name} ({amplitude} deg/s)")
        print("  D / bypass peak time (ms):",
              *(max(range(block), key=lambda j: abs(segment[j][k])) * 1000 / HZ for k in (2, 4)))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("files", nargs="*", type=Path)
    args = parser.parse_args()
    try:
        with tempfile.TemporaryDirectory() as tmp:
            exe = Path(tmp) / "dterm"
            build(exe)
            sweep(exe)
            for amplitude in (100, 300):
                transient(exe, amplitude)
            for path in args.files:
                recording(exe, path)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"{error}\n")
