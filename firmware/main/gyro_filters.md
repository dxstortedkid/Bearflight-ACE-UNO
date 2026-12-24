# Gyro spectra and filter response

The [BFI1 recorder](imu.md#capture) captures MPU-6500 bursts at 500 Hz. These bench recordings were made without a receiver, ESCs or propulsion battery. The sensor already applies hardware filtering (`CONFIG=0x03`, `GYRO_CONFIG=0x18`, `SMPLRT_DIV=1`). Here “before” means bias-corrected gyro data entering the software filter. The tests cannot recover frequencies above 250 Hz, identify aliases or measure total sensor-to-motor latency.

## Reproduce

Run from `firmware/main` with Python 3.10+, a host C11 compiler and the double-precision FFTW3 development files (`fftw` on Arch Linux, `libfftw3-dev` on Debian). FFTW is only linked into a temporary host executable. No Python packages or board connection are required for replay.

```sh
python tools/gyro_fft.py                         # Synthetic response only
python tools/gyro_fft.py startup.bin repeat.bin  # Use local stationary BFI1 files
python tests/gyro_fft.py
```

The [Python tool](tools/gyro_fft.py) validates BFI1 and sends the original bursts to the [C replay](tools/gyro_fft.c). It computes the 256-sample startup bias, then runs the application's [MPU update](src/gy91/mpu.c) continuously. Analysis starts at 2 s. Each 4 s segment contains 2,000 updates with 50% overlap. Incomplete final segments are dropped. Use whole-second recordings of at least 6 s. Filter state is preserved across all segments.

For each axis and segment, remove the mean, apply a periodic Hann window and compute a real FFT. Divide squared magnitudes by `500 × (3N/8)` and double all bins except DC and Nyquist. Average these one-sided power spectral densities (PSD) within each group. RMS in `(low, high]` is the square root of summed PSD times the 0.25 Hz bin spacing. DC is excluded. This measures short-term rate variation; use the [warm-up analysis](imu.md#longer-cool-down-2026-12-24) for slow bias changes.

A segment is flagged if any of its four seconds exceeds the existing motion check (acceleration span above 128 counts or gyro span above 50 counts on any axis). Quiet means the segment passed that check. Overlapping segments share readings. The screen cannot rule out small vibrations.

## Measured rate variation

Both 600 s runs yielded 298 segments. The nine flagged seconds on Dec 24 touched 13 segments. Entries are RMS in °/s over `(0, 250]` Hz **before → after** the application LPF.

| Recording and segments | X | Y | Z |
| --- | ---: | ---: | ---: |
| Dec 23, 298 quiet | 0.05913 → 0.04108 | 0.06122 → 0.04167 | 0.06037 → 0.04187 |
| Dec 24, 285 quiet | 0.05965 → 0.04098 | 0.05758 → 0.03987 | 0.06058 → 0.04196 |
| Dec 24, 13 flagged | 0.10889 → 0.06195 | 0.09006 → 0.05527 | 0.06566 → 0.04375 |

Quiet RMS fell by **30.5–31.9%**. On Dec 24 quiet X, the 0–10 Hz band changed from 0.02376 to 0.02341 °/s, while 100–250 Hz fell from 0.02590 to 0.00673 °/s. A lower broadband RMS alone does not establish better control.

![Gyro Y power spectra and a close-up of the 40–60 Hz band](../../docs/assets/gyro-fft.svg)

**Peak screen:** for groups of at least ten segments, check local maxima from 5 through 245 Hz against the median power 1–5 Hz away on both sides. Report the top five at least 6 dB above that median. For persistence, group segments by start minute, require at least 15 segments per minute and allow a one-bin difference. This is a diagnostic threshold, not a significance test.

- Dec 23: Y had a **49.25 Hz** line 16.2 dB above its local median, present in 10/10 covered minutes. The software LPF reduced that bin by 5.07 dB. Neither X nor Z passed the peak screen.
- Dec 24: no quiet axis passed the screen. The quiet Y bin at 49.25 Hz was 15.25 dB below its Dec 23 level. Flagged X and Y peaked at 49.75 Hz (11.6 and 13.9 dB above their local medians); Y also showed 48.50 Hz. The source remains unknown. The bench had no motor load.

## Software delay

The configured 40 Hz PT1 uses `alpha = 21922/65536` at 500 Hz. Its linear response is `H(z) = alpha / (1 − (1 − alpha) z⁻¹)`. The half-power point is **32.863 Hz** and group delay at DC is **3.979 ms**. The coefficient formula uses the nominal setting; `40 Hz` is not the measured half-power point.

The synthetic check injects integer gyro counts at 11 frequencies and measures the complex FFT ratio of filtered to input data after settling. Phase delay equals `−phase / (2πf)` for each sinusoid. It excludes the hardware LPF, SPI, loop scheduling, PID, outputs and mechanics.

| Hz | Gain (dB) | Phase (°) | Phase delay (ms) |
| ---: | ---: | ---: | ---: |
| 5 | −0.101 | −7.093 | 3.941 |
| 10 | −0.389 | −13.793 | 3.831 |
| 20 | −1.379 | −24.970 | 3.468 |
| 40 | −3.929 | −37.566 | 2.609 |
| 50 | −5.148 | −40.279 | 2.238 |
| 100 | −9.647 | −38.547 | 1.071 |
| 200 | −13.525 | −14.266 | 0.198 |

## Verification and troubleshooting

- **Verified:** the [host test](tests/gyro_fft.py) checks tone frequency, RMS, Nyquist scaling, overlap, motion grouping, malformed input, frozen data and a direct DFT of a filtered bin. Maximum complex response error across the 11 tones was below `3e-8` versus the linear model. Both full recordings passed undefined-behavior sanitization.
- **Observed:** a single segment from the 6 s precheck produced many apparent narrow peaks. The tool now skips screening groups below ten segments. Prefer longer, independent stationary runs before selecting a notch.
- **Possible:** `fftw3.h` missing or `-lfftw3` unavailable. Install the host development files. Keep FFTW out of PlatformIO and the board SDK.
- **Possible:** unexpected peaks during movement. Separate flagged segments and repeat with the same support and wiring. Never infer a motor harmonic from these USB-only captures.

License: GPL-3.0-only · Author: dxstortedkid
