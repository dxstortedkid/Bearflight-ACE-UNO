#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Replay a three-boot configuration trial offline. Never open a serial port."""
import argparse
from pathlib import Path
import struct
import zlib

from console import fields


def page(generation, tau, yaw):
    payload = struct.pack("<5I", 0x31434642, 0x01100001, generation, tau, yaw) + bytes(104)
    return payload + struct.pack("<I", zlib.crc32(payload))


def verify_images(before, saved, restored):
    if len(before) != 1024 or before[512:768] != bytes(256):
        raise ValueError("expected two zero-filled rows in the original 1 KiB user image")
    if saved != before[:512] + page(1, 0, 90) + page(2, 2000, 0) + before[768:]:
        raise ValueError("unexpected record or change outside assigned rows")
    if restored != before:
        raise ValueError("original user image was not restored")


def replay(data):
    raw = data.splitlines(keepends=True)
    if any(not r.endswith(b"\r\n") for r in raw):
        raise ValueError("incomplete response")
    lines = iter(r[:-2].decode("ascii") for r in raw)

    def expect(text):
        line = next(lines, None)
        if line != text:
            raise ValueError(f"expected {text!r}, got {line!r}")

    prompt = "send confirm within 5s; save stops loop until reset"
    for generation, tau, yaw in [(0, 2000, 0), (1, 0, 90), (2, 2000, 0)]:
        expect("version Bearflight Flight Core cli=1 board=elbear-ace-uno profile=core-config")
        expect("target elbear-ace-uno rev=1.1.0 imu=mpu6500 spi=1 cs=D4 bmp_cs=D8 "
               "usb=uart0 rx=off esc=off")
        header = (f"config schema=1 store={2 if generation else 1} generation={generation} "
                  f"writable=1 tau={tau} yaw={yaw}")
        expect(f"{header} pending_tau={tau} pending_yaw={yaw}")
        expect("ok unchanged")
        for _ in range(3):
            line = next(lines, "")
            s = fields(line, "sensors", "valid dt ax ay az gx gy gz fx fy fz")
            if s["valid"] != 1 or not 0 < s["dt"] < 3000:
                raise ValueError(line)
            if tau == 0 and any(s["g"+k] != s["f"+k] for k in "xyz"):
                raise ValueError("filter bypass mismatch")

        tick = 0
        for checkpoint in range(1 if generation == 2 else 2):
            if checkpoint:
                if generation == 0:
                    for _ in range(5):
                        expect("error setting")
                    expect("ok staged")
                    expect("ok staged")
                    expect(prompt)
                    expect("yaw_deg=90")
                    expect("error locked")
                    expect("tau_us=0")
                    expect(header + " pending_tau=0 pending_yaw=90")
                else:
                    expect("ok staged")
                    expect(header + " pending_tau=2000 pending_yaw=0")
                expect("diff tau=1 yaw=1")
            st = fields(next(lines, ""), "status", "tick state block valid load peak_us grants done")
            if (st["state"] != 2 or st["block"] != 14 or st["grants"] or st["valid"] != 1
                    or st["done"] + 1 != st["tick"] or st["tick"] <= tick):
                raise ValueError(st)
            t = fields(next(lines, ""), "tasks", "tick checks health poll filter safe cli tx "
                       "defer skip over budget peak_us")
            if (t["tick"] != t["checks"] or t["tick"] <= st["tick"]
                    or any(t[k] for k in ("skip", "over", "budget", "defer"))
                    or not 0 < st["peak_us"] <= t["peak_us"] < 1000 or not 0 < t["cli"] <= 240):
                raise ValueError(t)
            tick = t["tick"]
            expect("faults state=2 block=14 active=0 latch=0 hist=0 last=0 grants=0")
            r = fields(next(lines, ""), "resources",
                       "static_bytes sram_bytes rx_size rx_bytes rx_drop rx_error")
            if r["rx_drop"] or r["rx_error"] or not 0 < r["static_bytes"] < r["sram_bytes"]:
                raise ValueError(r)
        if generation < 2:
            expect(prompt)
            expect("saved verified; reset")
        else:
            expect("diff tau=0 yaw=0")
    if next(lines, None) is not None:
        raise ValueError("unexpected extra response")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("--images", nargs=3, type=Path, metavar=("BEFORE", "SAVED", "RESTORED"))
    args = parser.parse_args()
    replay(args.log.read_bytes())
    print("PASS: staged edits, cancellation, two commits, reload and sensor service")
    if args.images:
        verify_images(*(p.read_bytes() for p in args.images))
        print("PASS: both records, CRCs, untouched neighbors and full user-area restoration")
