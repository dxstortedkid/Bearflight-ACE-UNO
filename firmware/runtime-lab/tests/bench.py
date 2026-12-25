#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Capture or verify consecutive runs of the SCR1 lab images."""

import argparse
from functools import lru_cache
from pathlib import Path
from statistics import median

COMMON = "source hz trial periods irq early dispatch irq_late_us dispatch_late_us body_cycles span_cycles timeout"
EXTERNAL = "ext peak empty both tx edges no_latch isolated stopped ext_cycles"
LOAD = "iterations state work_cycles finish_us late"
IMU = "odr error transfers ready sample_cycles gap_cycles ax ay az gx gy gz"
DMA = "setup wait busy copies abort active id"
FRESH = ("odr error checks reads ready masked seeds steps repeats late expires expired_at "
         "cuts probes live age_us dt_min dt_max gap_min gap_max delay_us finish_us overruns signature")


@lru_cache(maxsize=6)
def workload_state(count):
    x = 1
    for _ in range(count):
        x = ((x ^ (x >> 13)) * 1664525 + 1013904223) & 0xffffffff
    return x


def capture(port, path, groups, jitter):
    import serial

    # Opening this port may reset the board. Never send commands or overwrite a log.
    with path.open("xb") as log, serial.Serial(port, 115200, timeout=6, exclusive=True) as uart:
        for _ in range(groups * (2 if jitter else 3)):
            line = uart.read_until(b"\n", size=24000 if jitter else 768)
            log.write(line)
            log.flush()
            if not line.endswith(b"\r\n"):
                raise ValueError(f"timeout or incomplete record: {line!r}")
            if line.startswith(b"FAULT "):
                raise ValueError(f"device setup failed: {line!r}")


def records(path, env, groups):
    epic = env == "epic-500"
    jitter = env.startswith("jitter-")
    prefix = "EPIC" if epic else "SCR1"
    keys = set(COMMON.split())
    if epic:
        keys.update(EXTERNAL.split())
    if env.startswith("load-"):
        prefix = "LOAD"
        keys.update(LOAD.split())
    if env.startswith(("ram-", "flash-")):
        prefix = "PLACE"
        keys.update(LOAD.split() + ["addr", "ctrl", "climit"])
    if env.startswith(("imu-", "oversample-")):
        prefix = "IMU"
        keys.update(LOAD.split() + IMU.split())
    if env in ("dma-1000", "contend-1000"):
        prefix = "DMA"
        keys.update(LOAD.split() + IMU.split() + DMA.split())
        if env == "contend-1000":
            keys.update(("concurrent", "sample_sum", "work_sum"))
    if env.startswith("fresh-"):
        prefix = "FRESH"
        keys.update(FRESH.split())
    if env.startswith("budget-"):
        prefix = "BUDGET"
        keys.update(FRESH.split() + ["math_peak", "math_sum", "command", "qz"])
    hz = int(env.split("-")[1])
    lines = path.read_bytes().split(b"\r\n")
    count = (2 if jitter else 3) * groups
    if len(lines) != count + 1 or lines[-1]:
        raise ValueError(f"expected {count} complete CRLF records")
    rows = []
    intervals = []
    for i, line in enumerate(lines[:-1]):
        tag, *fields = line.decode("ascii").split()
        if jitter and i % 2:
            if tag != "CYCLES" or len(fields) != 2 * hz - 1:
                raise ValueError(f"missing intervals at line {i + 1}")
            if any(not v.isdecimal() or not 0 < int(v) <= 0xffffffff for v in fields):
                raise ValueError(f"invalid interval at line {i + 1}")
            intervals.extend(map(int, fields))
            continue
        row = dict(field.split("=") for field in fields)
        if tag != prefix or row.keys() != keys or len(fields) != len(keys):
            raise ValueError(f"unexpected fields at line {i + 1}")
        if any(not v.isdecimal() or int(v) > 0xffffffff for v in row.values()):
            raise ValueError(f"invalid counter at line {i + 1}")
        row = {k: int(v) for k, v in row.items()}
        if row["hz"] != hz or row["trial"] != (0 if jitter else i % 3):
            raise ValueError(f"unexpected rate or trial at line {i + 1}")
        rows.append(row)
    return rows, intervals


def distribution(field, values):
    values = sorted(values)
    p99 = values[(99 * len(values) - 1) // 100]
    print(f"  {field}={values[0]}/{median(values):.12g}/{p99}/{values[-1]}")


def report(env, rows, intervals):
    epic = env == "epic-500"
    failed = []
    for i, row in enumerate(rows):
        trial = row["trial"]
        n = 2 * row["hz"]
        expected = dict(source=0, periods=n, early=0, timeout=0, irq=n, dispatch=n)
        if epic:
            tx = (0, 1, 3)[trial]
            expected.update(ext=tx, peak=tx, tx=tx, empty=0, both=0, edges=0, no_latch=0,
                            isolated=2 if trial == 2 else 0, stopped=0)
        elif "steps" in row:
            quiet, recovery = int(trial == 1), int(trial == 2)
            if "math_peak" in row:
                quiet = recovery = 0
                if not 0 < row["math_peak"] <= row["math_sum"] <= row["steps"] * row["math_peak"]:
                    failed.append(f"window {i + 1} invalid pipeline cost")
            period = 1000000 // row["hz"]
            expected.update(odr=1000, error=0, checks=n, reads=n - 2 * recovery,
                            seeds=1 + quiet + recovery, repeats=recovery, late=recovery,
                            expires=quiet, cuts=recovery, probes=recovery, live=1, overruns=0)
            expected["steps"] = row["ready"] - row["masked"] - expected["seeds"] - recovery
            if not (0 < row["steps"] < row["ready"] <= row["reads"]):
                failed.append(f"window {i + 1} invalid observation counts")
            if quiet:
                if not (0 < row["masked"] <= 8000 // period and
                        3000 <= row["expired_at"] < 3000 + period and
                        row["expired_at"] == row["age_us"]):
                    failed.append(f"window {i + 1} invalid silence response")
            else:
                expected.update(masked=0, expired_at=0)
            if not (0 < row["dt_min"] <= row["dt_max"] < 3000 and
                    0 < row["gap_min"] <= row["gap_max"] and
                    row["delay_us"] <= row["finish_us"] < period):
                failed.append(f"window {i + 1} invalid update timing")
        elif "iterations" in row:
            if "addr" in row:
                base, size = (0x02000000, 16384) if env.startswith("ram-") else (0x80000000, 8388608)
                if not base <= row["addr"] < base + size:
                    failed.append(f"window {i + 1} unexpected function placement")
            iterations = (0, 512, 1536)[trial]
            if "odr" in row:
                iterations = 256 * trial
                expected.update(odr=500 if env in ("imu-500", "oversample-1000") else 1000,
                                error=0, transfers=n)
                if "abort" in row:
                    iterations = 256
                    copies = n if env == "contend-1000" and (i // 3) % 2 else 0
                    expected.update(id=112, active=1, copies=copies)
                    if "concurrent" in row:
                        if row["concurrent"] > (copies if trial else 0):
                            failed.append(f"window {i + 1} invalid overlap count")
                        if trial and copies and not row["concurrent"]:
                            failed.append(f"window {i + 1} no concurrent RX and copy observed")
                        for k in ("sample", "work"):
                            peak = row[k + "_cycles"]
                            if not 0 < peak <= row[k + "_sum"] <= peak * n:
                                failed.append(f"window {i + 1} inconsistent {k} timing")
                        if row["work_sum"] < row["sample_sum"]:
                            failed.append(f"window {i + 1} sample sum exceeds work sum")
                    if not row["abort"] or row["busy"] > n:
                        failed.append(f"window {i + 1} invalid DMA diagnostics")
                    if trial == 0:
                        expected.update(setup=0, wait=0, busy=0)
                    elif not row["setup"] or not row["wait"]:
                        failed.append(f"window {i + 1} missing DMA timing")
                if not 0 < row["ready"] <= row["transfers"]:
                    failed.append(f"window {i + 1} invalid ready count")
                if any(row[k] > 65535 for k in ("ax", "ay", "az", "gx", "gy", "gz")):
                    failed.append(f"window {i + 1} invalid axis encoding")
            if row["dispatch"] > n:
                raise ValueError("dispatch count exceeds window size")
            expected.update(iterations=iterations, state=workload_state(row["dispatch"] * iterations),
                            late=0)
            if row["finish_us"] >= 1000000 // row["hz"]:
                failed.append(f"window {i + 1} exceeded the period")
        else:
            expected["irq"] -= 2 if trial == 2 else 0
            expected["dispatch"] -= 2 if trial else 0
        for k, v in expected.items():
            if row[k] != v:
                failed.append(f"window {i + 1} {k}={row[k]} expected {v}")
    print(f"{env}: {len(rows)} windows; min/median/p99/max across windows")
    stride = 1 if intervals else (6 if env == "contend-1000" else 3)
    for offset in range(min(stride, len(rows))):
        subset = rows[offset::stride]
        print(f"trial={offset % 3}" + (f" copy={offset // 3}" if stride == 6 else ""))
        for field in subset[0]:
            distribution(field, (r[field] for r in subset))
        if stride == 6:
            total = sum(r["transfers"] for r in subset)
            if total:
                print(f"  total_ready={sum(r['ready'] for r in subset)}")
                for k in ("sample", "work"):
                    cycles = sum(r[k + "_sum"] for r in subset)
                    print(f"  mean_{k}_us={cycles / (32 * total):.2f}")
    if failed:
        raise SystemExit("\n".join(failed))
    if intervals:
        target = 32000000 // rows[0]["hz"]
        print(f"{len(intervals)} within-window intervals; nominal={target} cycles")
        distribution("period_cycles", intervals)
        distribution("abs_error_cycles", (abs(v - target) for v in intervals))
    print("PASS: expected clock source, window order and event counts")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    profiles = ["scr1", "jitter", "load", "imu"]
    extra = ["epic-500", "ram-1000", "flash-1000", "oversample-1000", "dma-1000", "contend-1000"]
    extra += ["fresh-1000", "fresh-2000", "budget-1000", "budget-2000"]
    parser.add_argument("env", choices=extra + [
        f"{profile}-{hz}" for profile in profiles for hz in (500, 1000)
    ])
    parser.add_argument("log", type=Path)
    parser.add_argument("--capture", metavar="PORT", help="open serial port; may reset the board")
    parser.add_argument("--groups", type=int, default=10)
    args = parser.parse_args()
    if args.groups < 1:
        parser.error("--groups must be positive")
    if args.capture:
        capture(args.capture, args.log, args.groups, args.env.startswith("jitter-"))
    report(args.env, *records(args.log, args.env, args.groups))
