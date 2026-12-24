#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Capture raw MPU6500 samples from mik32v2-imu and check the BFI1 stream."""
import argparse
import binascii
import math
from pathlib import Path
import statistics as st
import struct
import subprocess
import tempfile
import time

HZ = 500
FRAME = struct.Struct("<II7h3H")
BURST = struct.Struct(">7h")
CAL_SAMPLES = 256
CAL_MAX_SPREAD = 250
GYRO = 16.4
GYRO_Q16 = 3996
ACCEL = 4096
TEMP = 333.87


def samples(stream, count=None):
    last = None
    frozen = n = 0
    while count is None or n < count:
        data = stream.read(FRAME.size)
        if not data and count is None:
            break
        if len(data) != FRAME.size:
            raise ValueError(f"Short frame at {n}")
        frame = FRAME.unpack(data)
        if binascii.crc_hqx(data[:-2], 0xffff) != frame[-1] or frame[0] != n:
            raise ValueError(f"CRC or sequence error at {n}")
        if frame[-2]:
            raise ValueError(f"Sensor or timing fault at {n}: {frame[-2]}")
        if last:
            period = (frame[1] - last[1]) & 0xffffffff
            if not 1900 <= period <= 2100:
                raise ValueError(f"Unexpected period at {n}: {period} us")
            frozen = frozen + 1 if frame[6:9] == last[6:9] else 0
            if frozen >= 250:
                raise ValueError(f"Frozen gyro at {n}")
        last = frame
        yield data, frame
        n += 1
    if not n:
        raise ValueError("Empty recording")


def capture(path, port_name, seconds):
    import serial
    with path.open("xb") as out, serial.Serial(port_name, 500000, timeout=2, exclusive=True) as port:
        deadline = time.monotonic() + 12
        while time.monotonic() < deadline:
            line = port.readline(256).strip()
            if line == b"[BFI1]":
                break
            if line.startswith(b"[ERROR]"):
                raise RuntimeError(line.decode())
        else:
            raise RuntimeError("No BFI1 marker. Reset mik32v2-imu with the port open.")
        for data, frame in samples(port, seconds * HZ):
            out.write(data)
            if frame[0] == 0 or (frame[0] + 1) % (60 * HZ) == 0:
                print(f"Tick {frame[0]}: {frame[2:9]}, peak {frame[9]} us", flush=True)


def average(rows):
    return tuple(st.fmean(axis) for axis in zip(*rows))


def summarize(stream, motion=None):
    """Keep one-second means, the startup calibration and raw motion bounds."""
    if motion is None:
        motion = []
    seconds, block, windows = [], [], []
    low, high = [32767] * 6, [-32768] * 6
    local_span = [0] * 6
    fastest, slowest = 2**32, 0
    previous = None
    for _, frame in samples(stream):
        n, timestamp = frame[:2]
        if previous is not None:
            dt = (timestamp - previous) & 0xffffffff
            fastest, slowest = min(fastest, dt), max(slowest, dt)
        previous = timestamp
        raw = frame[2:9]
        for i, v in enumerate(raw[:3] + raw[4:]):
            low[i], high[i] = min(v, low[i]), max(v, high[i])
        block.append(raw)
        if len(block) == CAL_SAMPLES:
            if not seconds and any(hi - lo > CAL_MAX_SPREAD for hi, lo in zip(high[3:], low[3:])):
                raise ValueError("First calibration window rejected by gyro spread")
            windows.append(average(block)[4:])
        if len(block) == HZ:
            seconds.append(average(block))
            spans = [max(axis) - min(axis) for axis in zip(*(r[:3] + r[4:] for r in block))]
            local_span = list(map(max, local_span, spans))
            if max(spans[:3]) > 128 or max(spans[3:]) > 50:
                motion.append(len(seconds) - 1)
            block.clear()
    if block or not seconds:
        raise ValueError("Use a whole number of seconds")
    print(f"{n+1} ticks, period {fastest}..{slowest} us, peak {frame[9]} us")
    spans = [hi - lo for hi, lo in zip(high, low)]
    print("Raw peak-to-peak counts AX AY AZ GX GY GZ:", *spans)
    print("Maximum within one second:", *local_span)
    if motion:
        print("WARNING: check for motion before interpreting stationary bias")
    return seconds, windows


def vector(values, scale=1):
    return " ".join(f"{v / scale:+.5f}" for v in values)


def bias_code(mean):
    """Power-of-two window means are exact in binary; round half steps away from zero."""
    code = math.floor(abs(mean) * GYRO_Q16 + 0.5)
    return -code if mean < 0 else code


def quantized_bias(mean):
    """Firmware bias expressed back in counts for the raw-window comparison."""
    return bias_code(mean) / GYRO_Q16


BIAS_MODES = (("legacy", math.floor), ("Q16.16", quantized_bias))


def analyze(seconds, windows):
    n = len(seconds)
    width = min(30, n // 2)
    if not width:
        raise ValueError("Use at least two seconds")
    first, last = average(seconds[:width]), average(seconds[-width:])
    delta = [b - a for a, b in zip(first, last)]
    bias = windows[0]
    print("First 256 gyro counts (mean):", vector(bias))
    print("Legacy integer bias:", *map(math.floor, bias))
    print("Firmware bias (Q16.16 deg/s codes):", *map(bias_code, bias))
    print(f"First vs last {width} s: temperature change {delta[3] / TEMP:+.3f} C")
    print("Accel change (mg):", vector(delta[:3], ACCEL / 1000))
    print("Gyro change (deg/s):", vector(delta[4:], GYRO))
    if n >= 30:
        t = [r[3] for r in seconds]
        z = [r[2] for r in seconds]
        if min(t) != max(t) and min(z) != max(z):
            print(f"One-second temperature vs accel Z correlation: {st.correlation(t, z):+.4f}")
    for label, fn in BIAS_MODES:
        residual = [v - fn(b) for v, b in zip(last[4:], bias)]
        print(f"Final gyro residual ({label}, deg/s):", vector(residual, GYRO),
              f"norm {math.hypot(*residual) / GYRO:.5f}")
    print("Start s | mean temperature code | mean gyro counts | mean accel counts")
    for i in range(0, n, 60):
        row = average(seconds[i:i + 60])
        print(f"{i:7d} | {row[3]:.2f} | {vector(row[4:])} | {vector(row[:3])}")
    if n >= 90:
        # Compare disjoint 256-sample windows against the same held-out end.
        print("Calibration starts (s) | median vector error vs final 30 s (deg/s)")
        for i in (0, 30, 60, 120, 300):
            if i + 30 > n - width:
                continue
            trials = windows[i:i + 30]
            for label, fn in BIAS_MODES:
                errors = [math.dist(list(map(fn, b)), last[4:]) / GYRO for b in trials]
                print(f"{i:3d}..{i+29:3d} {label:10s} {st.median(errors):.5f}")
    return delta


def build_attitude(exe):
    root = Path(__file__).resolve().parents[1]
    subprocess.run(["cc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", "-Iinclude",
                    "-Isrc", "tools/attitude.c", "src/gy91/mpu.c", "src/rc_stub.c",
                    "src/vertical/mahony.c", "-lm", "-o", exe], cwd=root, check=True)


def settled_yaw(exe, bursts):
    """Vary the calibration only. Replay the same disjoint tail from zero each time."""
    stride = HZ * BURST.size
    size = CAL_SAMPLES * BURST.size
    if len(bursts) < 360 * stride or len(bursts) % stride:
        raise ValueError("Settled yaw needs at least 360 whole seconds")
    starts = range(300, 330)
    tail = bursts[starts[-1] * stride + size:]
    results = []
    for start in (0, *starts):
        block = bursts[start * stride:start * stride + size]
        axes = list(zip(*BURST.iter_unpack(block)))[4:]
        if any(max(axis) - min(axis) > CAL_MAX_SPREAD for axis in axes):
            raise ValueError(f"Gyro spread exceeded at {start} s; check for motion")
        output = subprocess.check_output([exe, "--yaw"], input=block + tail)
        fields = output.splitlines()[-1].split()
        results.append((float(fields[10]), float(fields[12])))
    print(f"Same {len(tail) / stride:.3f} s tail, Q16.16 gyro bias. Final yaw (deg):")
    for label, (startup, *trials) in zip(("application", "nominal carry"), zip(*results)):
        errors = list(map(abs, trials))
        wins = sum(e < abs(startup) for e in errors)
        print(f"{label}: startup {startup:+.5f}; calibration at 300..329 s: "
              f"median absolute {st.median(errors):.5f}, range {min(errors):.5f}..{max(errors):.5f}, "
              f"lower absolute endpoint {wins}/{len(errors)}")
    return results


def attitude(path, settled=False):
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "attitude"
        build_attitude(exe)
        with path.open("rb") as source:
            bursts = b"".join(BURST.pack(*f[2:9]) for _, f in samples(source))
        for label, args in (("legacy", ["--legacy"]), ("Q16.16", [])):
            output = subprocess.check_output([exe, "--yaw", *args], input=bursts)
            print(f"Gyro calibration: {label}")
            report_attitude(output)
        if settled:
            settled_yaw(exe, bursts)


def report_attitude(output):
    rows = [list(map(float, line.split())) for line in output.splitlines()]
    print("Final degrees: complementary R P Y | Mahony R P Y")
    print(vector(rows[-1][1:4]), "|", vector(rows[-1][4:7]))
    raw, filtered, fixed, integrated, carry_fixed, carry_nominal = rows[-1][7:]
    print("Unwrapped complementary yaw (deg), bias-corrected / filtered / Q16 dt / per-tick:",
          vector([raw, filtered, fixed, integrated]))
    print(f"Per-tick rounding contribution: {integrated - fixed:+.5f} deg")
    print(f"Host carry (deg), Q16 dt / 1/{HZ} s: {carry_fixed:+.8f} {carry_nominal:+.8f}")
    print(f"Max absolute error vs summed filtered Z at 1/{HZ} s (deg, 1 Hz snapshots), "
          "application / Q16 carry / nominal carry:",
          " ".join(f"{max(abs(r[j] - r[8]) for r in rows):.8f}" for j in (10, 11, 12)))
    if len(rows) > 30:
        print("Roll/pitch SD from 1 Hz snapshots after 30 s, degrees:")
        for label, col in (("complementary", 1), ("Mahony", 4)):
            print(label, vector(st.pstdev(r[j] for r in rows[30:]) for j in (col, col + 1)))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("file", type=Path)
    parser.add_argument("--capture", metavar="PORT")
    parser.add_argument("--seconds", type=int, default=600)
    parser.add_argument("--attitude", action="store_true", help="compare filters for the bench MPU")
    parser.add_argument("--settled-yaw", action="store_true",
                        help="include attitude replay and compare startup vs 300..329 s gyro biases")
    args = parser.parse_args()
    if args.seconds < 2:
        parser.error("Use at least two seconds")
    try:
        if args.capture:
            capture(args.file, args.capture, args.seconds)
        with args.file.open("rb") as source:
            analyze(*summarize(source))
        if args.attitude or args.settled_yaw:
            attitude(args.file, args.settled_yaw)
    except (OSError, ValueError, RuntimeError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"{error}\n")
