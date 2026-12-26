# Gyro spectra and filter response

> **Refactor Superloop · historical copy.** [Study index](../../docs/historical/README.md) · [Maintained source](https://github.com/dxstortedkid/Bearflight-ACE-UNO/tree/refactor-superloop/firmware/main) · [Current Flight Core](../../ARCHITECTURE.md)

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

## Host filter comparison

```sh
python tools/gyro_filters.py                          # Synthetic response and step
python tools/gyro_filters.py startup.bin repeat.bin   # Also replay the recorded bursts
python tests/gyro_filters.py
```

The [comparison](tools/gyro_filters.py) uses the application Q16.16 PT1 as the baseline. Each candidate processes exactly the same bias-corrected samples continuously in double precision, with independent state for each axis. A floating-point PT1 control differed from application RMS by less than 0.00000006 °/s across all nine axis/group combinations.

- **PT2:** cascade two identical PT1 sections, each with power gain `1/√2` at 32.863 Hz, giving half power for the pair.
- **Butterworth:** second-order low-pass biquad, bilinear transform with prewarping to the same 32.863 Hz half-power point.
- **PT1 + notch:** cascade the PT1 with a notch centered on the Dec 23 Y peak at 49.25 Hz. Use `Q = 10` as a trial value. Keep both parameters fixed for Dec 24. This candidate changes the response near the notch and does not share the exact low-pass cutoff.

![Linear gain and step response of the four gyro filters](../../docs/assets/gyro-filter-response.svg)

The first four columns after the filter name use the integer test signals. Step metrics use the linear coefficients with zero initial state, a unit step at sample zero and 2 ms sample spacing. Settling time starts at the first changed input and ends when all subsequent samples remain within 2% of the target over a one-second test.

| Filter | Phase delay 10 Hz (ms) | Phase delay 20 Hz (ms) | Gain 50 Hz (dB) | Gain 100 Hz (dB) | 90% (ms) | Overshoot | Settling (ms) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| PT1 | 3.831 | 3.468 | −5.15 | −9.65 | 10 | 0% | 18 |
| PT2 | 4.506 | 4.277 | −5.76 | −12.88 | 10 | 0% | 16 |
| Butterworth | 6.952 | 7.399 | −8.32 | −21.64 | 12 | 4.63% | 28 |
| PT1 + notch | 4.157 | 3.840 | −15.40 | −9.66 | 12 | 2.96% | 60 |

### Recorded data

Filtered RMS in °/s, using the same segments as above. The first three columns after the filter name cover `(0, 250]` Hz. The final column includes both 48 and 51 Hz bins. Within each cell, values follow the same order: **Dec 23 quiet / Dec 24 quiet / Dec 24 flagged**.

| Filter | X | Y | Z | Y, 48–51 Hz |
| --- | ---: | ---: | ---: | ---: |
| PT1 | 0.04108 / 0.04098 / 0.06195 | 0.04167 / 0.03987 / 0.05527 | 0.04187 / 0.04196 / 0.04375 | 0.01225 / 0.00498 / 0.03464 |
| PT2 | 0.04034 / 0.04018 / 0.05839 | 0.04078 / 0.03914 / 0.05300 | 0.04110 / 0.04119 / 0.04271 | 0.01146 / 0.00465 / 0.03237 |
| Butterworth | 0.04024 / 0.04002 / 0.05131 | 0.04012 / 0.03903 / 0.04754 | 0.04102 / 0.04110 / 0.04211 | 0.00863 / 0.00350 / 0.02437 |
| PT1 + notch | 0.04040 / 0.04029 / 0.05188 | 0.03948 / 0.03921 / 0.04269 | 0.04119 / 0.04129 / 0.04276 | 0.00184 / 0.00176 / 0.01013 |

**Decision: keep PT1 in the application.** PT2 reduced quiet RMS by a further 1.82–2.14% with 0.81 ms more phase delay at 20 Hz. Butterworth attenuated 100 Hz strongly but more than doubled the 20 Hz phase delay. The notch reduced total Y RMS by 5.25% on Dec 23, 1.67% on quiet Dec 24 segments and 22.76% on flagged Dec 24 segments. Its step response rang for several cycles. The quiet peak did not recur on the second power cycle. A narrow filter can also suppress real motion at the same frequency. These measurements do not establish closed-loop stability or the best settings with motors running.

## Verification and troubleshooting

- **Verified:** the [host test](tests/gyro_fft.py) checks tone frequency, RMS, Nyquist scaling, overlap, motion grouping, malformed input, frozen data and a direct DFT of a filtered bin. Maximum complex response error across the 11 tones was below `3e-8` versus the linear model. Both full recordings passed undefined-behavior sanitization.
- **Verified:** [candidate tests](tests/gyro_filters.py) check unity DC gain, half-power matching, complex response against the transfer function, step settling, notch rejection at 49.25 Hz and gain at 49.75 Hz. The unexcited axis stayed at zero. All four filters passed both complete replays under undefined-behavior sanitization.
- **Observed:** a single segment from the 6 s precheck produced many apparent narrow peaks. The tool now skips screening groups below ten segments. Prefer longer, independent stationary runs before selecting a notch.
- **Possible:** `fftw3.h` missing or `-lfftw3` unavailable. Install the host development files. Keep FFTW out of PlatformIO and the board SDK.
- **Possible:** unexpected peaks during movement. Separate flagged segments and repeat with the same support and wiring. Never infer a motor harmonic from these USB-only captures.

License: GPL-3.0-only · Author: dxstortedkid
