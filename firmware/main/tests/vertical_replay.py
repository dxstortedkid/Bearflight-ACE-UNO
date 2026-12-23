# SPDX-License-Identifier: GPL-3.0-only
"""Verify BFV1 with independent Python framing and deliberate trace faults."""
import binascii
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

tool = Path(__file__).resolve().parents[1] / "tools/vertical.py"


def frame(n, height=0, flags=0, skip=False, skew=0):
    flags |= 5 | (2 if n % 10 == 0 and not skip else 0)
    data = struct.pack("<2sBBII9iH", b"BF", 1, flags, n, (0xfffff000 + 2000*n + skew) & 0xffffffff,
                       0, 0, 65536, 0, 0, 0, 0, height, 0, 800)
    return data + struct.pack("<H", binascii.crc_hqx(data, 0xffff))


def check(path, data, expected):
    path.write_bytes(data)
    run = subprocess.run([sys.executable, tool, path], capture_output=True, text=True)
    assert (run.returncode == 0) == (expected == "identical"), run.stderr
    assert expected in run.stderr, run.stderr


with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "test.bin"
    good = b"".join(frame(i) for i in range(50))
    check(path, good, "identical")
    check(path, good[:-1], "bad framing")
    check(path, good[:-1] + bytes([good[-1] ^ 1]), "CRC")
    check(path, good + frame(51), "sequence gap")
    check(path, good + frame(50, height=1), "disagree")
    check(path, good + frame(50, flags=8), "deadline missed")
    check(path, good + frame(50, skip=True), "barometer cadence")
    check(path, good + frame(50, skew=3000), "timestamp discontinuity")
