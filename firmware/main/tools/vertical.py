#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Capture BFV1 or verify and compare an existing recording."""
import argparse
import binascii
import math
from pathlib import Path
import statistics
import struct
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
FRAME = struct.Struct("<2sBBII9iHH")
NAMES = ("barometer", "baseline", "direct", "soft", "soft-direct", "kalman")


def frames(port):
    deadline = time.monotonic() + 12
    while time.monotonic() < deadline:
        line = port.readline(256)
        if line.strip() == b"[BFV1]":
            break
    else:
        raise RuntimeError("No BFV1 boot marker. Reset the recorder with the port open.")
    n = 0
    while True:
        data = port.read(FRAME.size)
        if len(data) != FRAME.size:
            raise RuntimeError(f"Short frame at {n}: {data[:48]!r}")
        magic, version, flags, seq, *_ = FRAME.unpack(data)
        if (magic != b"BF" or version != 1 or seq != n or
                binascii.crc_hqx(data[:-2], 0xffff) != int.from_bytes(data[-2:], "little")):
            raise RuntimeError(f"Framing, sequence or CRC error at {n}")
        if flags & 8 or not flags & 1:
            raise RuntimeError(f"Timing or IMU fault at {n}")
        yield data
        n += 1


def capture(path, port_name, seconds):
    import serial
    with path.open("xb") as out, serial.Serial(port_name, 500000, timeout=3, exclusive=True) as port:
        try:
            for n, data in enumerate(frames(port), 1):
                out.write(data)
                if n % 2500 == 0:
                    print(f"{n // 500} s recorded", flush=True)
                if seconds and n == seconds * 500:
                    break
        except KeyboardInterrupt:
            pass


def replay(path):
    with tempfile.TemporaryDirectory() as tmp, path.open("rb") as src:
        exe = Path(tmp) / "replay"
        subprocess.run(["cc", "-O2", "-std=c11", "-Wall", "-Wextra", "-Werror",
                        "-Iinclude", "-Isrc", "tools/vertical_replay.c",
                        "src/vertical/observer.c", "-o", exe], cwd=ROOT, check=True)
        output = subprocess.check_output([exe], stdin=src, text=True)
    for line in output.splitlines():
        n, h, v, az, *est = map(int, line.split())
        yield (n / 500, az / 65536, h, v, *(x / 65536 for x in est))


def compare(rows, bounds):
    windows = list(zip(bounds[::2], bounds[1::2]))
    if (any(a >= b for a, b in zip(bounds, bounds[1:])) or
            bounds[0] < 0 or bounds[-1] > rows[-1][0] + 0.02):
        raise ValueError("Use three ordered, non-overlapping windows within the recording")
    segments = [[r for r in rows if a <= r[0] < b] for a, b in windows]
    if any(len(s) < 2 for s in segments):
        raise ValueError("Too few readings in a window")
    print("Stationary windows (s):", ", ".join(f"{a:.3f}..{b:.3f}" for a, b in windows))
    print("cm, cm/s       up    down   return    height SD   speed SD")
    for j, name in enumerate(NAMES):
        col = 2 + j * 2
        floor, seat, back = [statistics.mean(r[col] for r in s) for s in segments]
        # Pool within-window variation, excluding the height steps.
        sd = [(sum(statistics.pvariance(r[i] for r in s) for s in segments) / 3)**0.5
              for i in (col, col + 1)]
        print(f"{name:12} {seat-floor:6.2f} {back-seat:7.2f} {back-floor:8.2f}"
              f" {sd[0]:12.2f} {sd[1]:10.2f}")


def chair(rows):
    """Locate two transfers using the same projected acceleration for all variants."""
    events = []
    for t, az, *_ in rows:
        if abs(az) <= 50:
            continue
        if not events or t - events[-1][1] > 3:
            events.append([t, t])
        events[-1][1] = t
    if len(events) != 2:
        raise ValueError(f"Expected two transfers, found {len(events)}; use --windows")
    (up, seat), (down, back) = events
    compare(rows, [5, up-1, seat+2, down-2, back+3, rows[-1][0]+0.01])
    print("Speed RMS (cm/s) in the 2 s after each acceleration burst:")
    for j, name in enumerate(NAMES):
        rms = [math.sqrt(statistics.mean(r[3+2*j]**2 for r in rows if t <= r[0] < t+2))
               for t in (seat, back)]
        print(f"{name:12} {rms[0]:6.2f} {rms[1]:6.2f}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("file", type=Path)
    parser.add_argument("--capture", metavar="PORT")
    parser.add_argument("--seconds", type=int, default=0, help="0: capture until Ctrl-C")
    scoring = parser.add_mutually_exclusive_group()
    scoring.add_argument("--windows", nargs=6, type=float, metavar="S",
                         help="floor, seat and return start/end seconds")
    scoring.add_argument("--chair", action="store_true", help="detect a floor-chair-floor transfer")
    args = parser.parse_args()
    if args.seconds < 0 or (args.seconds and not args.capture):
        parser.error("--seconds requires --capture and a non-negative duration")
    try:
        if args.capture:
            capture(args.file, args.capture, args.seconds)
        samples = list(replay(args.file))
        if args.windows:
            compare(samples, args.windows)
        elif args.chair:
            chair(samples)
    except (OSError, RuntimeError, ValueError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"{error}\n")
