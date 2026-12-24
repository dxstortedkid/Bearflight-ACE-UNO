# SPDX-License-Identifier: GPL-3.0-only
"""Verify matched digital cutoffs, section state and the fixed notch in host replay."""
import math
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import gyro_fft as fft
import gyro_filters as filters
from imu import BURST, HZ


with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / "gyro_fft"
    fft.build(exe)
    alpha, _ = fft.probe(exe)
    designs = filters.designs(alpha)
    for name, sections in designs.items():
        assert abs(filters.transfer(sections, 0) - 1) < 1e-12
        if name != "PT1+notch":
            power = abs(filters.transfer(sections, fft.half_power(alpha)))**2
            assert abs(power - 0.5) < 1e-12
        _, response = fft.probe(exe, sections)
        for f, measured in response.items():
            assert abs(measured - filters.transfer(sections, f)) < 1e-8
        step = filters.step(sections)
        assert abs(step[-1] - 1) < 1e-6
        if name in ("PT1", "PT2"):
            assert all(y >= x for x, y in zip(step, step[1:]))
        else:
            assert 1.02 < max(step) < 1.05

    # Drive the notch at its center and off-center on separate axes. Z must stay quiet.
    notch = designs["PT1+notch"]
    assert abs(filters.transfer(notch, filters.NOTCH_HZ)) < 1e-12
    data = b"".join(BURST.pack(0, 0, 4096, 0, round(5000 * math.sin(math.tau * 49.25 * n / HZ)),
                               round(5000 * math.sin(math.tau * 49.75 * n / HZ)), 0)
                    for n in range(8 * HZ))
    _, windows = fft.replay(exe, data, notch)
    for block in windows:
        for axis, f in enumerate((49.25, 49.75)):
            offset = round(f / fft.DF) * fft.BIN.size
            x, y = (complex(*fft.BIN.unpack_from(block[i], offset)) for i in (axis, axis + 3))
            assert abs(y / x - filters.transfer(notch, f)) < 1e-7
        assert fft.rms(fft.density(block[5])) == 0
    try:
        fft.replay(exe, data, notch * 2)
    except subprocess.CalledProcessError:
        pass
    else:
        raise AssertionError("Oversized cascade accepted")
