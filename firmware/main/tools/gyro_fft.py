#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Welch spectra for stationary BFI1 recordings and the application gyro LPF."""
import argparse
import cmath
import math
from pathlib import Path
import statistics as st
import struct
import subprocess
import tempfile

from imu import BURST, HZ, samples, summarize

SIZE = 4 * HZ
HOP = SIZE // 2
DF = HZ / SIZE
BINS = SIZE // 2 + 1
HEADER = struct.Struct("=3i")
BIN = struct.Struct("=dd")
FREQUENCIES = (1, 5, 10, 20, 30, 40, 50, 80, 100, 150, 200)


def build(exe):
    root = Path(__file__).resolve().parents[1]
    subprocess.run(["cc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", "-Iinclude",
                    "-Isrc", "tools/gyro_fft.c", "src/gy91/mpu.c", "src/rc_stub.c",
                    "-lfftw3", "-lm", "-o", exe], cwd=root, check=True)


def replay(exe, bursts, sections=()):
    n, partial = divmod(len(bursts), BURST.size)
    if partial or n < HOP + SIZE:
        raise ValueError("Need at least six seconds of complete MPU bursts")
    command = [exe]
    if sections:
        command.append("--cascade")
        bursts = (struct.pack("=i", len(sections))
                  + b"".join(struct.pack("=5d", *section) for section in sections) + bursts)
    data = memoryview(subprocess.check_output(command, input=bursts))
    count = (n - SIZE) // HOP
    width = BINS * BIN.size
    if len(data) != HEADER.size + count * 6 * width:
        raise ValueError("Incomplete FFT output")
    hz, size, alpha = HEADER.unpack_from(data)
    if (hz, size) != (HZ, SIZE) or not 0 < alpha < 65536:
        raise ValueError("Unexpected filter configuration")
    data = data[HEADER.size:]
    axes = [data[i:i + width] for i in range(0, len(data), width)]
    return alpha / 65536, [axes[i:i + 6] for i in range(0, len(axes), 6)]


def density(axis):
    """One-sided PSD; periodic Hann energy is 3N/8. DC and Nyquist occur once."""
    scale = 2 / (HZ * SIZE * 3 / 8)
    psd = [(re * re + im * im) * scale for re, im in BIN.iter_unpack(axis)]
    psd[0] *= 0.5
    psd[-1] *= 0.5
    return psd


def mean_psd(windows, starts, axis):
    total = [0.0] * BINS
    for start in starts:
        for k, power in enumerate(density(windows[start * HZ // HOP - 1][axis])):
            total[k] += power
    return [v / len(starts) for v in total]


def welch(windows, motion):
    groups = {}
    for i in range(len(windows)):
        start = (i + 1) * HOP // HZ
        flagged = any(start <= second < start + SIZE // HZ for second in motion)
        groups.setdefault("flagged" if flagged else "quiet", []).append(start)
    return {name: (starts, [mean_psd(windows, starts, i) for i in range(6)])
            for name, starts in groups.items()}


def rms(psd, low=0, high=HZ / 2):
    """Integrate (low, high] Hz, excluding DC."""
    return math.sqrt(math.fsum(psd[int(low / DF) + 1:int(high / DF) + 1]) * DF)


def peaks(psd):
    """Screen for narrow lines at least 6 dB above the local median power."""
    found = []
    for k in range(20, BINS - 20):
        if not psd[k - 1] < psd[k] >= psd[k + 1]:
            continue
        base = st.median(psd[k - 20:k - 3] + psd[k + 4:k + 21])
        if base > 0 and psd[k] >= base * 10**0.6:
            found.append((k * DF, 10 * math.log10(psd[k] / base)))
    return sorted(found, key=lambda pair: -pair[1])


def persistence(windows, starts, axis, frequency):
    """Check the same bin or an immediate neighbor in well-covered minutes."""
    minutes = {}
    for start in starts:
        minutes.setdefault(start // 60, []).append(start)
    matches = []
    for times in minutes.values():
        if len(times) >= 15:
            lines = peaks(mean_psd(windows, times, axis))
            matches.append(any(abs(f - frequency) <= DF for f, _ in lines))
    return sum(matches), len(matches)


def load(path):
    motion = []
    with path.open("rb") as stream:
        summarize(stream, motion)
        stream.seek(0)
        bursts = b"".join(BURST.pack(*frame[2:9]) for _, frame in samples(stream))
    return bursts, motion


def analyze(exe, path):
    bursts, motion = load(path)
    _, windows = replay(exe, bursts)
    groups = welch(windows, motion)
    print(f"{len(windows)} windows, flagged seconds: {motion}")
    for name, (starts, axes) in groups.items():
        print(f"{name}: {len(starts)} windows, RMS deg/s before -> after LPF")
        if len(starts) < 10:
            print("Fewer than 10 windows: skipping the narrow peak screen")
        for i, axis in enumerate("XYZ"):
            raw, lpf = axes[i], axes[i + 3]
            bands = [(0, 250), (0, 10), (10, 40), (40, 100), (100, 250)]
            print(axis, " | ".join(f"{a}-{b} Hz {rms(raw, a, b):.5f} -> {rms(lpf, a, b):.5f}"
                                   for a, b in bands))
            if len(starts) < 10:
                continue
            lines = peaks(raw)
            print("  Raw peaks (Hz / dB above local median):",
                  ", ".join(f"{f:.2f} / {db:.1f}" for f, db in lines[:5]) or "none")
            for frequency, _ in lines[:5]:
                hits, count = persistence(windows, starts, i, frequency)
                k = round(frequency / DF)
                if count:
                    print(f"  {frequency:.2f} Hz: present in {hits}/{count} covered minutes")
                if lpf[k] > 0:
                    print(f"  {frequency:.2f} Hz: LPF gain {10 * math.log10(lpf[k] / raw[k]):+.2f} dB")
    return groups


def probe(exe, sections=()):
    """Measure gain and phase from integer test inputs after a two-second lead-in."""
    cycle = [round(1000 * sum(math.sin(math.tau * f * n / HZ) for f in FREQUENCIES))
             for n in range(HZ)]
    bursts = b"".join(BURST.pack(0, 0, 4096, 0, cycle[n % HZ] if n >= HZ else 0, n % 2, 0)
                      for n in range(HOP + SIZE))
    alpha, (block,) = replay(exe, bursts, sections)
    ratios = {}
    for f in FREQUENCIES:
        offset = round(f / DF) * BIN.size
        x, y = (complex(*BIN.unpack_from(block[i], offset)) for i in (0, 3))
        ratios[f] = y / x
    return alpha, ratios


def half_power(alpha):
    return math.acos(1 - alpha**2 / (2 * (1 - alpha))) * HZ / math.tau


def response(exe):
    alpha, ratios = probe(exe)
    pole = 1 - alpha
    cutoff = half_power(alpha)
    print(f"LPF alpha {alpha:.8f}; linear -3 dB {cutoff:.3f} Hz; "
          f"DC group delay {1000 * pole / (alpha * HZ):.3f} ms")
    print("Synthetic input: Hz | gain dB | phase deg | phase delay ms")
    for f, ratio in ratios.items():
        phase = cmath.phase(ratio)
        print(f"{f:3d} | {20 * math.log10(abs(ratio)):7.3f} | {math.degrees(phase):7.3f} | "
              f"{-1000 * phase / (math.tau * f):.3f}")
    return alpha, ratios


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("files", nargs="*", type=Path, help="BFI1 recordings; omit for LPF response only")
    args = parser.parse_args()
    try:
        with tempfile.TemporaryDirectory() as tmp:
            exe = Path(tmp) / "gyro_fft"
            build(exe)
            response(exe)
            for path in args.files:
                print(path)
                analyze(exe, path)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"{error}\n")
