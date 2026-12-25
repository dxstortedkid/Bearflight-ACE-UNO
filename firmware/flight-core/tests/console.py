#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Exercise a read-only Flight Core console or replay a USB capture."""
import argparse
from pathlib import Path
import re
import time


def exchanges():
    for query in (b"version\r\n", b"help\r", b"statuX\bs\n", b"tasks\n", b"health\n",
                  b"faults\n", b"sensors\n", b"resources\n", b"arm\n", b"save\n",
                  b"he\0lp\n", b"x" * 16 + b"\n"):
        yield query
    # One damaged line during uninterrupted RX, then force a queue overflow
    # during the slow transmission of a task snapshot.
    yield b"x" * 32768 + b"\n"
    yield b"resources\n"
    yield b"tasks\n" + b"x" * 256
    yield b"\n"
    for _ in range(12):
        yield b"tasks\n"
    yield b"health\n"
    yield b"faults\n"
    yield b"status\n"
    yield b"resources\n"


def capture(port, path):
    import serial
    with path.open("xb") as log, serial.Serial(
            port, 115200, timeout=3, write_timeout=6, exclusive=True) as uart:
        time.sleep(5)  # Serial reset, bootloader, IMU setup and fault fixture.
        for index, request in enumerate(exchanges(), 1):
            uart.write(request)
            uart.flush()
            line = uart.read_until(b"\n", size=256)
            log.write(line)
            log.flush()
            if not line.endswith(b"\r\n"):
                raise ValueError(f"exchange {index}: incomplete response: {line!r}")


def fields(line, command, names):
    words = line.split(" ")
    if words[0] != command or len(words) != len(names.split()) + 1:
        raise ValueError(line)
    data = {}
    for key, word in zip(names.split(), words[1:]):
        if not re.fullmatch(key + r"=-?[0-9]+", word):
            raise ValueError(line)
        value = int(word.split("=")[1])
        axis = re.fullmatch("[agf][xyz]", key)
        low, high = (-32768, 32767) if axis else (0, 0xffffffff)
        if not low <= value <= high:
            raise ValueError(line)
        data[key] = value
    return data


def check(profile, path):
    raw = path.read_bytes().splitlines(keepends=True)
    requests = list(exchanges())
    if len(raw) != len(requests) or any(not r.endswith(b"\r\n") for r in raw):
        raise ValueError("incomplete capture")
    lines = [r[:-2].decode("ascii") for r in raw]
    fault = int(profile.endswith("-fault"))
    state = 5 if fault else 2
    if lines[:2] != [f"version Bearflight Flight Core cli=1 board=elbear-ace-uno profile={profile}",
                     "help status tasks health faults sensors resources version"]:
        raise ValueError(lines[:2])
    if lines[8:13] != ["error unknown"] * 2 + ["error invalid"] * 3 or lines[15] != "error invalid":
        raise ValueError("malformed input accepted")
    last_tick = 0
    peak = 0
    previous = {}
    limits = dict(health=60, poll=600, filter=100, safe=140, cli=240, tx=120)
    for i in [2, 3, 14, *range(16, 28), 30]:
        if i in (2, 30):
            row = fields(lines[i], "status", "tick state block valid load peak_us grants done")
            if (row["state"] != state or row["block"] != 14 or row["valid"] != 1
                    or row["grants"] or row["done"] != row["tick"] - 1 or not 0 < row["load"] < 1000):
                raise ValueError(lines[i])
        else:
            tasks = fields(lines[i], "tasks", "tick checks health poll filter safe cli tx "
                           "defer skip over budget peak_us")
            row = tasks
            if (any(row[k] for k in ("skip", "over", "budget")) or row["tick"] != row["checks"]
                    or row["defer"] < previous.get("defer", 0)
                    or any(not previous.get(k, 1) <= row[k] <= v for k, v in limits.items())):
                raise ValueError(lines[i])
            previous = row
        if row["tick"] <= last_tick or not max(peak, 1) <= row["peak_us"] < 1000:
            raise ValueError(lines[i])
        last_tick = row["tick"]
        peak = row["peak_us"]
    if bool(tasks["defer"]) != profile.endswith("-load"):
        raise ValueError(tasks)
    last_steps = 0
    for i in (4, 28):
        h = fields(lines[i], "health", "phase gate valid reads steps expired faults rejected")
        if (h["phase"] != 6 or h["gate"] != 1 or h["valid"] != 1 or h["rejected"]
                or not last_steps < h["steps"] < h["reads"]
                or h["expired"] != fault or h["faults"] != fault):
            raise ValueError(lines[i])
        last_steps = h["steps"]
        if lines[i+1] != (f"faults state={state} block=14 active=0 latch={3*fault} "
                          f"hist={3*fault} last={256*fault} grants=0"):
            raise ValueError(lines[i+1])
    axes = fields(lines[6], "sensors", "valid dt ax ay az gx gy gz fx fy fz")
    if axes["valid"] != 1 or not 0 < axes["dt"] < 3000:
        raise ValueError(lines[6])
    static_bytes = None
    for i in (7, 13, 31):
        r = fields(lines[i], "resources", "static_bytes sram_bytes rx_size rx_bytes rx_drop rx_error")
        if static_bytes is None:
            static_bytes = r["static_bytes"]
        if (not 0 < r["static_bytes"] < r["sram_bytes"] == 16384 or r["rx_size"] != 64
                or r["static_bytes"] != static_bytes or r["rx_error"]
                or r["rx_drop"] != (256 - r["rx_size"] if i == 31 else 0)
                or r["rx_bytes"] + r["rx_drop"] != sum(map(len, requests[:i+1]))):
            raise ValueError(lines[i])
    print("PASS:", profile, lines[27], lines[30], lines[31])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("profile", choices=("core-cli", "core-cli-fault", "core-cli-load"))
    parser.add_argument("log", type=Path)
    parser.add_argument("--capture", metavar="PORT")
    args = parser.parse_args()
    if args.capture:
        capture(args.capture, args.log)
    check(args.profile, args.log)
