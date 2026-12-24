# SPDX-License-Identifier: GPL-3.0-only
"""Verify physical units, FFT bins, overlap, motion selection and the Q16.16 LPF."""
import cmath
import math
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import gyro_fft as fft
from imu import BURST, GYRO_Q16, HZ


def signal(n):
    x = round(1000 * math.sin(math.tau * 49.25 * n / HZ))
    y = (0, 1000, 0, -1000)[n % 4]
    return BURST.pack(0, 0, 4096, 0, x + 7, y - 9, 31 if n % 2 else -31)


with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / "gyro_fft"
    fft.build(exe)
    alpha, ratios = fft.response(exe)
    assert alpha == int(65536 * math.tau * 40 / (math.tau * 40 + HZ)) / 65536
    for f, response in ratios.items():
        expected = alpha / (1 - (1 - alpha) * cmath.exp(-1j * math.tau * f / HZ))
        assert abs(response - expected) < 1e-6

    lead = BURST.pack(0, 0, 4096, 0, 7, -9, 0) * HZ
    bursts = lead + b"".join(signal(n) for n in range(9 * HZ))
    _, windows = fft.replay(exe, bursts)
    assert len(windows) == 3
    groups = fft.welch(windows, [1, 4])
    assert groups["flagged"][0] == [2, 4] and groups["quiet"][0] == [6]
    assert fft.welch(windows, [6])["flagged"][0] == [4, 6]
    x, y, z = groups["quiet"][1][:3]
    scale = GYRO_Q16 / 65536
    assert max(range(len(x)), key=x.__getitem__) * fft.DF == 49.25
    assert math.isclose(fft.rms(x), 1000 * scale / math.sqrt(2), rel_tol=1e-4)
    assert math.isclose(fft.rms(y), 1000 * scale / math.sqrt(2), rel_tol=1e-12)
    assert math.isclose(fft.rms(z), 31 * scale, rel_tol=1e-12)
    assert fft.rms(y, 0, 100) < 1e-9
    assert math.isclose(fft.rms(y, 100, 250), fft.rms(y))
    # Compare one filtered bin with a direct DFT, preserving state across overlaps.
    filtered = []
    rate = 0
    for row in list(BURST.iter_unpack(bursts))[256:]:
        rate += ((row[4] - 7) * GYRO_Q16 - rate) * 21922 // 65536
        filtered.append(rate / 65536)
    last = filtered[-fft.SIZE:]
    mean = sum(last) / fft.SIZE
    expected = sum((v - mean) * math.sin(math.pi * n / fft.SIZE)**2
                   * cmath.exp(-1j * math.tau * 197 * n / fft.SIZE) for n, v in enumerate(last))
    actual = complex(*fft.BIN.unpack_from(windows[-1][3], 197 * fft.BIN.size))
    assert abs(actual - expected) < 1e-7
    line = [1.0] * fft.BINS
    line[197] = 100
    assert fft.peaks(line) == [(49.25, 20)]
    assert not fft.peaks([1.0] * fft.BINS)
    for bad in (bursts[:5 * HZ * BURST.size], bursts[:-1], lead * 6):
        try:
            fft.replay(exe, bad)
        except (ValueError, subprocess.CalledProcessError):
            continue
        raise AssertionError("Short, truncated or frozen input accepted")
