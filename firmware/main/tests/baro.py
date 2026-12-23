# SPDX-License-Identifier: GPL-3.0-only
"""Check pressure units, missing data and timing of the three LED cues."""
from contextlib import nullcontext
from pathlib import Path
import sys
import tempfile
from unittest.mock import Mock, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import baro


def stream(count=5000, cue=750):
    for i in range(count):
        if i == cue:
            yield f"[AIR] {cue}"
        # A linear ramp plus exactly 2 Pa in each 10 s fan window.
        pulse = cue is not None and i >= cue and (i - cue) % 1500 < 500
        p = 100000 * 256 + i + 512 * pulse
        yield f"V {i} 1 1 0 0 0 0 128 0 256 -256 {p} 2312"
        if i % 50 == 0:
            yield "[STAT] peak_us late spi_errors 700 0 0"


with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "test.log"
    lines = list(stream())
    path.write_text("\n".join(lines))
    rows, cue, peak = baro.load(path)
    assert len(rows) == 5000 and peak == 700 and cue == 750
    assert rows[0] == baro.Reading(0, 100000, 23.12, 0, 0.5, 1, -1)
    assert all(abs(d - 2) < 1e-8 for d in baro.airflow(rows, cue))
    assert baro.delayed([r.pressure for r in rows], cue, 50) == 750 / 256
    assert baro.delayed([0] * 15 + [2] * 5, 5, 1) == 2
    assert baro.corr([1, 1], [1, 2]) is None
    ramp = [r._replace(pressure=100000 + r.slot / 256) for r in rows]
    change, quiet = baro.drift(ramp)
    assert change == 80 * 50 / 256 and len(quiet) == 56 and max(map(abs, quiet)) < 1e-8
    for fan, count in ((True, 5001), (False, 1500)):
        # The command follows slot 750. The board acknowledges it at slot 751.
        port = Mock()
        source = stream(count, 751 if fan else None)
        port.readline.side_effect = ((line + "\n").encode() for line in source)
        output = Path(tmp) / f"{count}.log"
        with patch.dict(sys.modules, {"serial": Mock()}) as modules:
            modules["serial"].Serial.return_value = nullcontext(port)
            baro.capture(output, "test", 30, fan)
        captured, marker, _ = baro.load(output)
        assert len(captured) == count and marker == (751 if fan else None)
        if fan:
            port.write.assert_called_once_with(b"f")
        else:
            port.write.assert_not_called()
    for bad in (lines[:5] + lines[6:], lines[:1] + lines[2:], lines + ["[ZERO]"],
                lines + ["[AIR] 5000"], ["[AIR] 13"] + lines,
                ["[STAT] peak_us late spi_errors 700 1 0"] + lines,
                lines + ["V 5000 0 1 0 0 0 0 128 0 256 -256 25600000 2312"]):
        path.write_text("\n".join(bad))
        try:
            baro.load(path)
        except ValueError:
            continue
        raise AssertionError("Invalid trace accepted")
