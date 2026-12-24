# SPDX-License-Identifier: GPL-3.0-only
"""Verify the synthetic rate loop and summarize paired plant comparisons."""
from pathlib import Path
from statistics import median
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
MODES = (0, 1, 3, 5, 9, 15)
SCENARIOS = ("reversal", "held", "overload", "stale")
GRID = [(g, lag) for g in (6, 12, 24) for lag in (10, 20, 40)]


def simulate(exe, steps):
    subprocess.run(["cc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", "-Iinclude",
                    f"-DPLANT_SUBSTEPS={steps}", "tools/rate_sil.c", "src/ctrl.c", "src/mixer.c",
                    "-lm", "-o", exe], cwd=ROOT, check=True)
    output = subprocess.check_output([exe], text=True)
    assert output == subprocess.check_output([exe], text=True)
    results = {}
    for line in output.splitlines()[1:]:
        fields = line.split()
        key = tuple(map(int, fields[:4]))
        assert key not in results and len(fields) == 11
        results[key] = tuple(map(float, fields[4:]))
    assert len(results) == len(GRID) * len(MODES) * len(SCENARIOS)
    return results


def summarize(results):
    print("scenario mode | medians: tracking recovery peak_I clipped blocked relaxed reversal_D"
          " | lower than carry: tracking recovery peak_I")
    for s, name in enumerate(SCENARIOS):
        baseline = [results[(s, 1, *pair)] for pair in GRID]
        for mode in MODES:
            rows = [results[(s, mode, *pair)] for pair in GRID]
            assert all(0 <= v < 10000 for row in rows for v in row)
            lower = [sum(x[k] < y[k] for x, y in zip(rows, baseline)) for k in range(3)]
            print(f"{name:9s} {mode:2d}", *(f"{median(col):8.4f}" for col in zip(*rows)), "|", *lower)
            if s in (0, 1) and mode == 3:
                assert rows == baseline
            if s == 2 and mode in (5, 9):
                assert rows == baseline
            if s == 2 and mode == 3:
                assert lower == [0, 6, 6]
                for x, y in zip(rows, baseline):
                    if not y[3]:
                        assert x == y
                    else:
                        assert x[4] > 0 and x[3] < y[3] and x[2] < y[2]
            if s in (0, 1) and mode == 5:
                assert lower[:2] == [9, 9]
            if s == 0 and mode == 9:
                assert all(x[1] > y[1] for x, y in zip(rows, baseline))
    for mode in MODES:
        ratios = [results[(3, mode, *p)][-1] / results[(0, mode, *p)][-1] for p in GRID]
        print(f"Stale/fresh D peak, mode {mode}: {min(ratios):.3f} .. {max(ratios):.3f}")
        if mode in (0, 5):
            assert max(ratios) > 1.3 and GRID[ratios.index(max(ratios))] == (24, 10)


with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / "rate_sil"
    for steps in (1, 4):
        print("Plant substeps per controller tick:", steps)
        summarize(simulate(exe, steps))
