# SPDX-License-Identifier: GPL-3.0-only
"""Verify BFI1 decoding, signed axes, timestamps and calibration arithmetic."""
import binascii
import io
from pathlib import Path
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import imu


def frame(n, fault=0, offset=0, frozen=False, pulse=0):
    tick = (0xffff0000 + n * 2000 + offset) & 0xffffffff
    raw = (-1, 0, 4096 + n // 500 + pulse, -120 + n // 500, -3, 5, -2 if frozen else n % 2 - 2)
    data = struct.pack("<II7hHH", n, tick, *raw, 210, fault)
    return data + binascii.crc_hqx(data, 0xffff).to_bytes(2, "little")


trace = b"".join(frame(n) for n in range(1000))
rows, windows = imu.summarize(io.BytesIO(trace))
assert windows == [(-3, 5, -1.5)] * 2
assert imu.quantized_bias(-1.5) == -1.5
assert imu.quantized_bias(32 / 256) == 500 / 3996
assert imu.quantized_bias(-32 / 256) == -500 / 3996
assert imu.analyze(rows, windows) == [0, 0, 1, 1, 0, 0, 0]
motion = []
pulses = {499: 128, 500: -129}
test = b"".join(frame(n, pulse=pulses.get(n, 0)) for n in range(1000))
assert len(imu.summarize(io.BytesIO(test), motion)[0]) == 2
assert motion == [1]
for bad in (b"", trace[:-1], trace[:-28], frame(1), frame(0, 1), frame(0, 2),
            frame(0) + frame(1, offset=200), frame(0) + frame(2),
            bytes([1]) + trace[1:], b"".join(frame(n, frozen=True) for n in range(500))):
    try:
        imu.summarize(io.BytesIO(bad))
    except ValueError:
        continue
    raise AssertionError("Invalid trace accepted")
