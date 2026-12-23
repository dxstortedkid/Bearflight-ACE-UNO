#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Measure stationary drift or run a timed paper-fan test on the vertical bench."""
import argparse
from pathlib import Path
import statistics as st
import time
from typing import NamedTuple

HZ = 50


class Reading(NamedTuple):
    slot: int
    pressure: float
    temperature: float
    height: int
    az: float
    roll: float
    pitch: float


def decode(line):
    fields = line.split()
    if len(fields) != 14:
        raise ValueError("Expected vertical telemetry with P_q8 and T_x100")
    n, baro, valid, h, _, _, _, az, _, roll, pitch, pressure, temp = map(int, fields[1:])
    if baro != 1 or valid != 1 or not 30000 * 256 <= pressure <= 110000 * 256:
        raise ValueError(f"Invalid observation at slot {n}")
    return Reading(n, pressure / 256, temp / 100, h, az / 256, roll / 256, pitch / 256)


def cue_slot(line):
    marker, number = line.split()
    if marker != b"[AIR]":
        raise ValueError("Invalid cue marker")
    return int(number)


def capture(path, port_name, seconds, fan):
    import serial
    with path.open("xb") as out, serial.Serial(port_name, 115200, timeout=1, exclusive=True) as port:
        deadline = time.monotonic() + (110 if fan else seconds) + 15
        start = cue = None
        triggered = False
        while time.monotonic() < deadline:
            line = port.readline()
            if not line:
                continue
            out.write(line)
            if line.startswith(b"[ERROR]"):
                raise RuntimeError(line.decode().strip())
            if line.startswith(b"[AIR]"):
                if not triggered:
                    raise ValueError("Unexpected LED sequence")
                cue = cue_slot(line)
            if not line.startswith(b"V ") or line.startswith(b"V n"):
                continue
            n = decode(line).slot
            if start is None:
                start = n
            if fan:
                if not triggered and n - start >= 15 * HZ:
                    port.write(b"f")
                    triggered = True
                if cue is not None and n >= cue + 85 * HZ - 1:
                    return
            elif n - start >= seconds * HZ - 1:
                return
        raise RuntimeError("Capture timed out; check the image, port and LED command")


def load(path):
    rows = []
    cue = peak = None
    status_due = False
    for line in path.read_bytes().splitlines():
        if status_due and not line.startswith(b"[STAT] "):
            raise ValueError(f"Missing timing report at slot {rows[-1].slot}")
        if line.startswith(b"[STAT] "):
            status_due = False
            peak, late, errors = map(int, line.split()[-3:])
            if late or errors:
                raise ValueError(f"Late ticks: {late}, SPI errors: {errors}")
        elif line.startswith((b"[ZERO]", b"[ERROR]")) or (rows and line.startswith(b"[BOOT]")):
            raise ValueError(f"Interrupted recording: {line!r}")
        elif line.startswith(b"[AIR]"):
            if cue is not None:
                raise ValueError("Multiple cue sequences")
            cue = cue_slot(line)
            if not rows or cue != rows[-1].slot + 1:
                raise ValueError("Misaligned cue")
        elif line.startswith(b"V ") and not line.startswith(b"V n"):
            r = decode(line)
            if rows and r.slot != rows[-1].slot + 1:
                raise ValueError(f"Sequence discontinuity at {r.slot}")
            rows.append(r)
            status_due = r.slot % HZ == 0
    if not rows or peak is None:
        raise ValueError("Missing telemetry or timing report")
    return rows, cue, peak


def corr(x, y):
    return st.correlation(x, y) if min(x) != max(x) and min(y) != max(y) else None


def contrast(before, during, after):
    # Interpolate between control midpoints at -5 and +20 s, evaluated at +5 s.
    return during - (0.6 * before + 0.4 * after)


def delayed(values, begin, hz):
    """First 5 s after a cue minus the last 5 s before it."""
    return (st.mean(values[begin + 10 * hz:begin + 15 * hz])
            - st.mean(values[begin - 5 * hz:begin]))


def drift(rows):
    # Use one-second averages for trends. Adjacent reads need not be independent.
    usable = rows[10 * HZ:]
    blocks = [usable[i:i + HZ] for i in range(0, len(usable) - HZ + 1, HZ)]
    if len(blocks) < 20:
        raise ValueError("Need at least 30 seconds including settling")
    p = [st.mean(r.pressure for r in b) for b in blocks]
    t = [st.mean(r.temperature for r in b) for b in blocks]
    dp = [a - b for a, b in zip(p[1:], p)]
    dt = [a - b for a, b in zip(t[1:], t)]
    change = st.mean(p[-10:]) - st.mean(p[:10])
    jump = max(abs(a.pressure - b.pressure) for a, b in zip(usable, usable[1:]))
    print(f"Largest pressure step in 20 ms: {jump:.3f} Pa")
    print(f"{len(p)} s: one-second means P={min(p):.3f}..{max(p):.3f} Pa, "
          f"T={min(t):.3f}..{max(t):.3f} C")
    print(f"Last minus first 10 s: {change:+.3f} Pa, {-8.43*change:+.2f} cm equivalent, "
          f"{st.mean(t[-10:])-st.mean(t[:10]):+.3f} C")
    print("Pearson r(P,T):", corr(p, t), "r(delta P, delta T):", corr(dp, dt))
    means = [st.mean(p[i:i + 10]) for i in range(len(p) - 9)]
    for lag in (30, 60, 90):
        shifts = [8.43 * (a - b) for a, b in zip(means, means[lag:])]
        if shifts:
            print(f"10 s means {lag} s apart: {min(shifts):+.2f}..{max(shifts):+.2f} cm")
    # Apply the fan contrast to overlapping 35 s windows without a fan.
    # This is a scale for ordinary changes, not a significance test.
    contrasts = [contrast(means[i], means[i + 10], means[i + 25])
                 for i in range(len(means) - 25)]
    if contrasts:
        print(f"Quiet 35 s contrasts: {min(contrasts):+.3f}..{max(contrasts):+.3f} Pa; "
              f"median absolute {st.median(map(abs, contrasts)):.3f} Pa")
    for values, unit in ((p, "Pa"), (t, "C")):
        changes = [delayed(values, i, 1) for i in range(5, len(values) - 14)]
        print(f"Quiet 5 s means 15 s apart: {min(changes):+.3f}..{max(changes):+.3f} {unit}")
    return change, contrasts


def airflow(rows, cue):
    print("Trial: mean Pa before / during / after; change from interpolated baseline")
    changes = []
    p = [r.pressure for r in rows]
    t = [r.temperature for r in rows]
    for i in range(3):
        begin = cue - rows[0].slot + i * 30 * HZ
        if begin < 10 * HZ or begin + 25 * HZ > len(rows):
            raise ValueError("Missing control window")
        # 10 s before, 10 s on, then 5 s recovery and 10 s after.
        windows = [rows[begin + s * HZ:begin + (s + 10) * HZ] for s in (-10, 0, 15)]
        before, during, after = [st.mean(r.pressure for r in w) for w in windows]
        delta = contrast(before, during, after)
        dt = contrast(*(st.mean(r.temperature for r in w) for w in windows))
        changes.append(delta)
        print(f"{i+1}: {before:.3f} / {during:.3f} / {after:.3f}; "
              f"{delta:+.3f} Pa, {-8.43*delta:+.2f} cm equivalent, {dt:+.3f} C")
        dp = delayed(p, begin, HZ)
        print(f"   5 s after minus 5 s before: {dp:+.3f} Pa, "
              f"{-8.43*dp:+.2f} cm equivalent, {delayed(t, begin, HZ):+.3f} C")
    return changes


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("file", type=Path)
    parser.add_argument("--capture", metavar="PORT")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--seconds", type=int, default=190)
    mode.add_argument("--fan", action="store_true", help="start three timed LED cues")
    args = parser.parse_args()
    if args.seconds < 30 or (args.fan and not args.capture):
        parser.error("Use at least 30 seconds; --fan requires --capture")
    try:
        if args.capture:
            capture(args.file, args.capture, args.seconds, args.fan)
        data, marker, peak_us = load(args.file)
        print(f"{len(data)} samples, peak {peak_us} us, "
              f"max |Az| {max(abs(r.az) for r in data):.2f} cm/s², "
              f"roll/pitch SD {st.pstdev(r.roll for r in data):.3f}/"
              f"{st.pstdev(r.pitch for r in data):.3f} deg")
        if marker is None:
            drift(data)
        else:
            airflow(data, marker)
    except (OSError, ValueError, RuntimeError) as error:
        parser.exit(1, f"{error}\n")
