#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Capture or replay the first status reports after a serial reset."""
import argparse
from pathlib import Path
import re

FIELDS = ("test tick phase gate valid config reads seeds steps expired faults last rejected "
          "skip over peak_us drops dt ax ay az gx gy gz fx fy fz").split()
RUNTIME = "load checks health poll filter snap tx defer merge budget".split()


def parse(line, legacy=False):
    fields = FIELDS if legacy else FIELDS[:-9] + RUNTIME + FIELDS[-9:]
    parts = line.removesuffix(b"\r\n").split(b" ")
    if not line.endswith(b"\r\n") or parts[0] != b"CORE" or len(parts) != len(fields) + 1:
        raise ValueError(f"incomplete record: {line!r}")
    row = {}
    for key, part in zip(fields, parts[1:]):
        name, _, value = part.partition(b"=")
        if name != key.encode() or not re.fullmatch(rb"-?[0-9]+", value):
            raise ValueError(f"expected {key}, got {part!r}")
        row[key] = int(value)
        low, high = (-32768, 32767) if key in FIELDS[-9:] else (0, 0xffffffff)
        if not low <= row[key] <= high:
            raise ValueError(f"out of range: {part!r}")
    return row


def check(lines, env, legacy=False):
    fault, load = env == "core-fault", env == "core-load"
    previous = {"reads": 0, "steps": 0, "peak_us": 0}
    for index, line in enumerate(lines, 1):
        row = parse(line, legacy)
        tick = index * 500
        silent = fault and tick == 1500
        retry = fault and tick == 2500
        cut = int(fault and tick >= 2500)
        resumed = int(fault and tick >= 3000)
        expected = dict(test=int(fault) + 2 * load, tick=tick, phase=0 if retry else 6,
                        gate=3 if retry else 2 if silent else 1, valid=int(not (silent or retry)),
                        config=1 + resumed, expired=int(fault and tick >= 1500),
                        seeds=1 + int(fault and tick >= 2000) + resumed,
                        faults=cut, last=256 * cut, rejected=0, skip=0, over=0, drops=0)
        if not legacy:
            expected.update(checks=tick, merge=0, budget=0, defer=2 * (index - 1) if load else 0)
            if not (row["load"] == 0 if index == 1 else 0 < row["load"] < 1000):
                raise ValueError(f"tick {tick}: invalid foreground load")
            for key, limit in zip(("health", "poll", "filter", "snap", "tx"),
                                  (60, 600, 100, 200, 120)):
                minimum = 0 if index == 1 and key in ("snap", "tx") else 1
                if not max(minimum, previous.get(key, 0)) <= row[key] <= limit:
                    raise ValueError(f"tick {tick}: invalid {key} peak")
        for key, value in expected.items():
            if row[key] != value:
                raise ValueError(f"tick {tick}: {key}={row[key]}, expected {value}")
        reads = row["reads"] - previous["reads"]
        steps = row["steps"] - previous["steps"]
        if not (0 < steps <= reads <= 500 and row["steps"] + row["seeds"] <= row["reads"]):
            raise ValueError(f"tick {tick}: inconsistent progress")
        if index > 1 and not (fault and tick in (2500, 3000)) and reads != 500:
            raise ValueError(f"tick {tick}: incomplete SPI service")
        if not (0 < row["peak_us"] < 1000 and row["peak_us"] >= previous["peak_us"]):
            raise ValueError(f"tick {tick}: inconsistent peak")
        if row["valid"]:
            if not 0 < row["dt"] < 3000:
                raise ValueError(f"tick {tick}: invalid interval")
        elif row["dt"] or any(row[k] for k in FIELDS[-9:]):
            raise ValueError(f"tick {tick}: stale data exposed")
        previous = row
    print("PASS:", " ".join(f"{key}={previous[key]}" for key in
                            ("tick", "reads", "steps", "expired", "faults", "peak_us", "over")))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("env", choices=("core", "core-fault", "core-load"))
    parser.add_argument("log", type=Path)
    parser.add_argument("--capture", metavar="PORT")
    parser.add_argument("--legacy", action="store_true", help="replay pre-scheduler records")
    args = parser.parse_args()
    if args.legacy and (args.capture or args.env == "core-load"):
        parser.error("--legacy is for offline core and core-fault records only")
    count = 120 if args.env == "core" else 20
    if args.capture:
        import serial
        with args.log.open("xb") as log, serial.Serial(
                args.capture, 115200, timeout=4, exclusive=True) as uart:
            for _ in range(count):
                line = uart.read_until(b"\n", size=512)
                log.write(line)
                log.flush()
                parse(line)
    lines = args.log.read_bytes().splitlines(keepends=True)
    if len(lines) != count:
        raise ValueError(f"expected {count} records, got {len(lines)}")
    check(lines, args.env, args.legacy)
