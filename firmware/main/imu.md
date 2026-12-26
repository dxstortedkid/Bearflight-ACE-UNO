# MPU-6500 warm-up bench

> **Refactor Superloop · historical copy.** [Study index](../../docs/historical/README.md) · [Maintained source](https://github.com/dxstortedkid/Bearflight-ACE-UNO/tree/refactor-superloop/firmware/main) · [Current Flight Core](../../ARCHITECTURE.md)

Use the USB-powered Elbear ACE UNO rev. 1.1.0 and D4/D8 GY-91 stand. Disconnect the receiver, ESCs and propulsion battery. This image has no controller, motor output or arming path. It requires the external clock and MPU ID `0x70`. It uses the normal GY-91 initialization, then polls the MPU directly, without running the application's startup calibration.

## Capture

From `firmware/main`, with PlatformIO, Python 3.10+ and pyserial:

```sh
pio run -e mik32v2-imu
# Upload .pio/build/mik32v2-imu/firmware.hex using the local uploader.
python tools/imu.py warm.bin --capture /dev/ttyUSB0 --seconds 8
# Disconnect USB and let the board cool. Leave the module untouched.
# Reconnect USB at the computer and start capture immediately.
python tools/imu.py startup.bin --capture /dev/ttyUSB0 --seconds 600
python tools/imu.py startup.bin
python tests/imu.py
```

Keep the board still and away from direct heat or drafts. Use a new filename for each run. Opening the serial port resets this board. A serial reset alone leaves the sensor powered. Time zero is the first poll after USB enumeration, bootloader, reset and sensor setup. The capture misses the initial power-on transient. The module has no independent temperature reference.

## BFI1

After `[BFI1]` at 500000 baud the [recorder](src/vertical/imu.c) sends 28 little-endian bytes per tick (14,000 B/s). The layout is distinct from [BFV1](vertical.md#full-rate-recording-and-replay).

| Offset | Format | Meaning |
| --- | --- | --- |
| 0 | 2 × uint32 | Zero-based sequence, tick start in µs |
| 8 | 7 × int16 | Accel XYZ, die temperature code, gyro XYZ from the same burst |
| 22 | 2 × uint16 | Previous peak work in µs, sticky faults (1: MPU/SPI, 2: late finish) |
| 26 | uint16 | CRC-16/CCITT-FALSE over bytes 0–25 |

These are sensor axes with hardware filtering, before mounting rotation, bias subtraction, accelerometer calibration and software filters. Nominal scales: 4096 counts/g, 16.4 counts/(°/s), 333.87 counts/°C for temperature **changes**. Polls are scheduled by the MCU; consecutive polls may read the same conversion.

For per-axis noise, [Welch spectra and filter response](gyro_filters.md) use the same validated recordings and a temporary FFTW3 host executable.

## Interpretation

Compare first and last 30 s means at fixed orientation. Axis changes include any movement, noise and environmental changes. The first 256 gyro readings approximate the application's 512 ms calibration with the default mounting. The legacy arithmetic right shift of the signed sum rounds toward negative infinity. The tool compares this with the current Q16.16 bias. For each axis the reported residual is the final raw mean minus the candidate bias expressed in counts, divided by 16.4, before software filtering.

For longer traces each group uses 30 separate 256-sample calibrations starting one second apart. Score each against the same final 30 s gyro mean using the Euclidean norm of the three rate errors. The median reduces sensitivity to a single noisy calibration. These are windows from one warm-up, not independent power cycles.

## Fixed stand, 2026-12-23

The board was unpowered for a little over three minutes between the warm check and startup run. This was a partial cool-down. The 8 s warm check captured 4,000 frames. The 600 s startup run captured 300,000 frames at 1994–2000 µs intervals, with 190 µs peak reported work. Neither run showed a dropped frame, CRC mismatch, late tick or MPU fault. The recorder used 5,220 B RAM and 7,912 B flash.

![MPU-6500 temperature, Z acceleration and X angular rate over ten minutes](../../docs/assets/mpu6500-warmup.svg)

Last 30 s mean minus first 30 s mean: **+1.184 °C** on the sensor, acceleration **−1.136 / +0.808 / −15.651 mg** and gyro **+0.05235 / −0.01470 / +0.00133 °/s** (X/Y/Z). The change on Z alone corresponds to about 15.35 cm/s². Temperature and Z acceleration had Pearson r = −0.9898 across 600 one-second means. Time and temperature changed together. See the [independent repeat](#longer-cool-down-2026-12-24) for the transfer test.

Applying the individual accelerometer profile to each 30 s mean vector on the host gave these deviations of its magnitude from 1 g:

| Start (s) | 0 | 30 | 60 | 120 | 180 | 300 | 570 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Deviation (mg) | +16.05 | +10.36 | +7.28 | +4.51 | +2.89 | +1.59 | +0.59 |

The first gyro calibration mean was +9.75391 / −20.94531 / −3.87109 counts. Integer bias was +9 / −21 / −4. The last 30 s residual on X was +0.11897 °/s with this integer bias or +0.07300 °/s with the fractional mean. The group comparison below separates the effect of calibration timing from rounding.

| Calibration starts (s) | Legacy median error (°/s) | Fractional median error (°/s) |
| --- | ---: | ---: |
| 0–29 | 0.07234 | 0.05407 |
| 30–59 | 0.07234 | 0.04441 |
| 60–89 | 0.07234 | 0.02921 |
| 120–149 | 0.07234 | 0.01782 |
| 300–329 | 0.07234 | 0.01626 |

The fractional column above used the unquantized mean. Rounding the bias to Q16.16 changes the 120–149 s entry to 0.01783 °/s; the other displayed entries are unchanged. An unconditional delay alone did not improve the median integer result in these windows. For repeatable bench measurements allow several minutes of settling and inspect the norm. No automatic startup delay or thermal correction was added.

## Comparing separate warm-ups

Use the same sensor, mounting, range and [individual accelerometer profile](README.md#six-position-accelerometer-calibration) for both captures. Keep the stand still throughout each recording. Use separate power cycles and record the time without power. Select the earlier run as the reference **before** examining the repeat.

```sh
python tools/warmup.py startup.bin repeat.bin
python tools/imu.py repeat.bin --attitude
python tests/warmup.py
python tests/attitude.py
```

The [comparison](tools/warmup.py) checks BFI1 integrity and uses whole 30 s blocks, at least 90 s per file. It applies the individual Q16.16 offset and gain to the averaged raw vector in floating point. The signed deviation is `1000 × (|a| − 1)` in mg (thousandths of g). Taking the norm after averaging reduces the contribution of high-frequency noise. The difference from the final block measures remaining change within the recording. The end of a capture does not guarantee thermal equilibrium.

One-second direction changes from the first 30 s mean help identify movement. A change of inclination between runs affects individual axes; compare within-run changes and the norm. Residual axis calibration errors can still affect the norm.

For a transfer check, fit a straight line to one-second temperature codes and signed norm deviations **only in the reference run**. Use its slope and intercept unchanged on the repeat. Compare RMS deviation from 1 g before and after subtracting the prediction. Exclude all repeat samples outside the reference temperature range and report coverage. The tool also compares means in fixed 0.1 °C bins, retaining bins with at least five seconds from each run in the shared range. Sample counts describe coverage; consecutive readings are correlated.

The model is a stationary host diagnostic. A scalar norm error cannot identify a three-axis correction, discriminate temperature from elapsed time or establish accuracy under acceleration. With little overlap or large differences between matched bins, collect additional traces under controlled conditions. Do not extrapolate or change flight coefficients from a single fit.

### Longer cool-down, 2026-12-24

The USB-only stand stayed disconnected for approximately 11 min 28 s (kernel detach to attach). The recorder opened the port on attachment. The mounting was unchanged; the initial mean acceleration directions differed by 5.093° between runs. The repeat contained 300,000 consecutive frames, periods of 1995–2000 µs, a 191 µs reported peak and no CRC, sequence, timing or sensor faults.

![Temperature codes, calibrated gravity magnitude and gyro changes during two ten-minute runs](../../docs/assets/mpu6500-repeat.svg)

The chart uses five-second means. The gyro panel shows the distance from each run's final 30 s mean. The table compares the first and last 30 s of each run.

| Quantity | Dec 23 reference | Dec 24 repeat |
| --- | ---: | ---: |
| Mean temperature code, start → end | 698.48 → 1093.83 | 411.25 → 1002.30 |
| Temperature change (°C) | +1.184 | +1.770 |
| Raw Z change (mg) | −15.651 | −18.371 |
| Temperature vs raw Z, Pearson r (1 s means) | −0.9898 | −0.9871 |
| Calibrated magnitude deviation, start → end (mg) | +16.049 → +0.590 | +18.443 → +0.619 |
| Gyro change X / Y / Z (°/s) | +0.05235 / −0.01470 / +0.00133 | +0.09710 / −0.01326 / +0.00601 |

**The linear correction increased the error.** The Dec 23 fit predicted `40.121 − 0.0362445 × temperature_code` mg (−12.101 mg/°C). Of 600 repeat seconds, 554 fell inside the reference range, covering 1.240 °C. Subtracting the prediction raised RMS deviation from **3.541 to 5.213 mg**, with mean residual −5.058 mg. Across 11 matched bins, the repeat mean was 2.535–8.880 mg lower. The similar within-run correlations did not yield a transferable coefficient. Ambient conditions, thermal history and inclination were not independently controlled.

The motion check flagged seconds 26, 27, 33, 270, 273, 322, 334, 335 and 339. Z spanned 359 counts during second 322. The source of these brief excursions is unknown. The largest one-second direction change from the initial 30 s mean was 0.260°. The primary comparison includes all samples. Omitting the nine flagged seconds from the repeat left 548 overlapping seconds and the same conclusion (3.556 → 5.217 mg). Both attitude replays retain every tick.

### Settling before manual calibration

Each row uses the stated 30 s interval. The acceleration column subtracts the final block's magnitude; gyro entries are median Q16.16 calibration errors against the final gyro mean as defined above.

| Start (s) | Remaining magnitude change, Dec 23 / 24 (mg) | Gyro error, Dec 23 / 24 (°/s) |
| ---: | ---: | ---: |
| 0 | 15.459 / 17.825 | 0.05407 / 0.09404 |
| 60 | 6.692 / 7.605 | 0.02921 / 0.04700 |
| 120 | 3.914 / 4.184 | 0.01783 / 0.03287 |
| 300 | 1.001 / 0.866 | 0.01626 / 0.01514 |

For this stand, allow about five minutes before precision bench calibration, then check stability and repeat `c` while still. Two runs cannot establish a universal delay or an automatic readiness threshold. The firmware retains its original startup timing and has no temperature correction.

After restoring `mik32v2-stored`, the board reported `[EEPROM] Profile loaded`, offset `{361, 5, 4008}`, gain `{65382, 65292, 65007}`, `DISARMED`, `RC=OFF`, `PRE=0x22` and four STOP commands. Over 7,492 ticks, work was 193/223/761 µs min/mean/max, period 1998–2002 µs and critical peak 221 µs, with zero late finishes, overruns or SPI errors. No EEPROM write or six-face calibration was performed.

## Fractional gyro calibration

On 2026-12-24 the [application](src/gy91/calibration.c) switched to scaling the full 256-sample sum with a signed 64-bit intermediate. The [conversion](include/gyro.h) rounds `sum × 3996 / 256` to the nearest Q16.16 °/s code, with ties away from zero. The earlier implementation discarded up to 255/256 of one count before scaling, adding up to 0.0608 °/s to a corrected rate. A tick now computes `raw × 3996 − bias` before the existing low-pass filter. The gain, sample count, spread check and filter weights remain unchanged. The six-face capture uses the same corrected rate for its 50-count motion threshold.

The bias is kept in RAM. With `RC=OFF` and `DISARMED`, `v` reports `[GYRO] bias dps Q16` in XYZ order. Divide by 65536 for °/s. Keep still and use `c` to repeat calibration. The [EEPROM profile](settings.md) holds only accelerometer coefficients.

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -Iinclude tests/gyro.c -o /tmp/bearflight-gyro
/tmp/bearflight-gyro
python tools/imu.py startup.bin --attitude
```

The [arithmetic test](tests/gyro.c) checks all 16,776,961 possible sums, both signs of half-step rounding, opposite rails and all constant input codes. The [GY-91 fixture](tests/gy91.c) checks the first accepted window after motion. An independent host calculation matched the three rates and angles for all 1,200 subsequent updates.

### Paired replay

Both runs of `--attitude` use exactly the same raw data and filters. The legacy option reproduced every one-second output line from the pre-change host program on all three recordings (309,000 input frames). Values below use the first calibration only. For the residual norm, the final comparison windows were 30, 4 and 5 s respectively.

| Stationary recording | Rate residual norm, legacy → Q16.16 (°/s) | Final complementary yaw (°) | Final Mahony yaw (°) |
| --- | ---: | ---: | ---: |
| Startup, 600 s | 0.12233 → 0.07791 | +6.208 → +1.499 | +6.170 → +2.144 |
| Warm, 8 s | 0.04330 → 0.02550 | +0.121 → +0.016 | +0.173 → +0.062 |
| Timing, 10 s | 0.04034 → 0.01271 | +0.093 → −0.109 | +0.157 → −0.048 |

![Yaw from the same stationary MPU recording with both calibrations](../../docs/assets/gyro-bias.svg)

The vector residual decreased on each recording. The short timing run had a slightly larger absolute complementary yaw at the end. The 4.45× ratio from the 300–329 s calibration group describes that group's median rate error only. Temperature, calibration noise and fixed-point integration still affect yaw. No in-flight accuracy claim follows from these stationary tests.

### Yaw drift on the independent repeat

On Dec 24 the final three-axis rate residual again decreased (0.17747 → 0.12938 °/s). Absolute final yaw increased for both the complementary filter (+0.235 → −7.474°) and Mahony (−1.451 → −10.582°). The three-axis metric uses the final 30 s, whereas complementary yaw accumulates the Z rate over the entire run after calibration.

`python tools/imu.py repeat.bin --attitude` now reports four unwrapped complementary yaw totals in degrees. The first two integrate bias-corrected and low-pass filtered Z rates using exactly 1/500 s. The third uses the firmware time step, 131/65536 s, on the sum of filtered rates. The last applies the firmware's signed right shift to each increment. The replay checks agreement with application yaw modulo 360° on every tick.

| Recording and bias | Before LPF | After LPF | Q16.16 time step | Per-tick result | Per-tick rounding contribution |
| --- | ---: | ---: | ---: | ---: | ---: |
| Dec 23 legacy | +8.51113 | +8.49736 | +8.49269 | +6.20784 | −2.28485 |
| Dec 23 Q16.16 | +3.80019 | +3.78645 | +3.78437 | +1.49878 | −2.28559 |
| Dec 24 legacy | +2.53299 | +2.51891 | +2.51753 | +0.23488 | −2.28265 |
| Dec 24 Q16.16 | −5.17832 | −5.19235 | −5.18949 | −7.47426 | −2.28476 |

On Dec 24 the first 256 Z readings averaged −1.78906 counts. The legacy bias was −2; the fractional code was −7149. This difference alone shifts the pre-filter integral by −7.71131° over 599.488 s. Rounding each product toward negative infinity nearly cancelled the positive legacy integral on this run. The same rounding increased the magnitude of the negative Q16.16 result. The arithmetic contribution is measurable without an external heading reference. Physical heading accuracy remains unknown.

An independent integer replay matched the four totals at every one-second snapshot across five recordings (612,000 input frames, both bias modes) and [synthetic rotations](tests/attitude.py) crossing ±180° in both directions.

### Fractional yaw integration on the host

The [two candidates](tools/yaw.h) use the application's filtered gyro Z. Both keep the signed remainder after rounding to the nearest Q16.16 angle, with ties to the even **final angle**. This keeps the result steady at zero rate after a half-code step. Wrapping to (−180°, 180°] preserves the remainder; setting a new reference clears both fields.

- **Fixed step:** add `rate × 131` to the remainder and divide by 65536. This isolates the effect of rounding every increment down. The step is still 0.05493% short of 2 ms.
- **Nominal step:** add `rate` to the remainder and divide by 500. The unwrapped result stays within half an angle code (0.00000763°) of `sum(filtered rates) / 500`, in Q16.16 units. This assumes the nominal loop period. Neither method corrects sampling jitter, gyro bias or axis coupling.

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -Iinclude tests/yaw.c -o /tmp/bearflight-yaw
/tmp/bearflight-yaw
python tests/attitude.py
python tools/imu.py startup.bin --settled-yaw
python tools/imu.py repeat.bin --settled-yaw
```

`--attitude` reports both candidates alongside the application. The table shows final unwrapped yaw in degrees, using the Q16.16 startup bias. All three integrators start at zero after the first 256 samples.

| Recording | Application | Fixed step with carry | Nominal step with carry |
| --- | ---: | ---: | ---: |
| Dec 23 startup, 600 s | +1.49878 | +3.78436 | +3.78645 |
| Dec 23 warm, 8 s | +0.01646 | +0.04494 | +0.04497 |
| Dec 23 timing, 10 s | −0.10864 | −0.07239 | −0.07242 |
| Dec 24 precheck, 6 s | −0.10313 | −0.08287 | −0.08292 |
| Dec 24 repeat, 600 s | −7.47426 | −5.18950 | −5.19235 |

![Complementary yaw with application rounding and nominal-step carry on both ten-minute traces](../../docs/assets/yaw-carry.svg)

Across all five traces and both gyro bias modes, an independent calculation matched all 2,448 one-second snapshots. Maximum absolute differences from the summed filtered Z integral at 500 Hz were 2.28952° (application), 0.00467° (fixed step with carry) and 0.00000763° (nominal step with carry). These numbers measure arithmetic error. The first long trace ended farther from zero when the negative rounding drift was removed.

The [integer test](tests/yaw.c) checks both denominators against exact accumulated rates at every tick, including half codes, reference reset, full signed rate limits, 300,000 sub-code updates per sign, repeated wraps, reversal and one million deterministic mixed rates. It also passed with undefined-behavior sanitization. At ±360°/s for 5 s the nominal method produces exactly ±1800° before wrapping. The host implementation uses 64-bit arithmetic. Check generated instructions and MCU timing before any application change.

### Calibration timing on identical input

`--settled-yaw` includes `--attitude` and requires at least 360 whole seconds. It compares the initial 256-sample calibration with 30 separate windows starting at seconds 300 through 329. Every trial starts with zero filtered rate and zero yaw, then consumes the same samples from 329.512 s to the end. On each long recording this leaves 135,244 updates (270.488 s) with no overlap between calibration and evaluation. Only the calibration block changes. The replay rejects gyro spreads above 250 counts.

| Nominal carry, Q16.16 bias | Startup yaw (°) | Later absolute yaw, median (°) | Later absolute range (°) | Closer to zero than startup |
| --- | ---: | ---: | ---: | ---: |
| Dec 23 | +1.57089 | 1.50692 | 0.08922–6.85379 | 15/30 |
| Dec 24 | −2.61317 | 1.57868 | 0.09431–4.61076 | 26/30 |

The Dec 24 windows include second 322, flagged for acceleration span. Omitting this window gave a median of 1.57600°. Later calibration helped more consistently in the second recording. Windows share one warm-up and evaluation interval, so they cannot establish a reliable startup delay. Keep the nominal-step candidate on the host pending bias and timing checks. Application firmware, shared fixed-point math and EEPROM are unchanged.

### Gyro calibration window length

The [host comparison](tools/gyro_windows.py) tests four sample counts on the two 600 s recordings. It needs a stationary BFI1 trace of at least 364 whole seconds, with the original sensor orientation. It checks sequence, CRC, timing and sensor status, then computes each bias from the signed mean scaled by 3996, rounding half steps away from zero. A spread above 250 counts on any gyro axis stops the comparison.

```sh
python tools/gyro_windows.py startup.bin repeat.bin
python tools/gyro_windows.py --evaluate-from 340 repeat.bin
python tests/gyro_windows.py
```

The [C replay](tools/attitude.c) resets filtered rates and yaw, then runs the application MPU update on the evaluation samples. It reports unwrapped yaw for both the application and the host integrator with fractional carry at 1/500 s. The **nominal** column uses the latter to isolate bias from the application's accumulated rounding error. Rate residual is the distance from the final 30 s mean across all three gyro axes. Each pair below gives **Dec 23 / Dec 24** in that order.

#### Starting at the first sample

Each calibration starts at tick zero. Integration begins at the next sample after calibration. The last column also resets all candidates at 4.096 s so that each has exactly the same evaluation time.

| Samples | Duration (s) | Rate residual (°/s) | Application yaw (°) | Nominal yaw (°) | Nominal yaw from 4.096 s (°) |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 256 | 0.512 | 0.07791 / 0.12938 | +1.499 / −7.474 | +3.786 / −5.192 | +3.788 / −5.190 |
| 512 | 1.024 | 0.07629 / 0.12714 | −1.649 / −6.898 | +0.637 / −4.616 | +0.660 / −4.617 |
| 1024 | 2.048 | 0.07793 / 0.12808 | −0.783 / −8.035 | +1.498 / −5.760 | +1.515 / −5.754 |
| 2048 | 4.096 | 0.07014 / 0.12565 | +1.705 / −7.179 | +3.979 / −4.908 | +3.979 / −4.908 |

512 samples gave the smallest absolute nominal endpoint on both starts at a cost of 0.512 s extra. Application yaw on Dec 23 worsened slightly at 512 samples. Even the longest window left a substantial three-axis residual during warm-up.

#### Matching the end of calibration

Compare windows ending at each whole second from 5 through 34 and from 305 through 334. Each window excludes its end tick. Every trial evaluates exactly `[334, 600)` s, or 133,000 updates. These medians use 30 paired end times per group. Longer calibration windows overlap, and all trials in a recording share the same evaluation input.

| Samples | Early median absolute nominal yaw (°) | Settled median absolute nominal yaw (°) | Settled largest absolute endpoint (°) | Settled median rate residual (°/s) |
| ---: | ---: | ---: | ---: | ---: |
| 256 | 1.657 / 1.887 | 2.176 / 1.585 | 9.111 / 4.605 | 0.01856 / 0.01510 |
| 512 | 1.468 / 1.887 | 1.485 / 1.027 | 6.010 / 3.339 | 0.01521 / 0.01352 |
| 1024 | 1.299 / 2.125 | 1.132 / 0.680 | 3.729 / 2.121 | 0.01488 / 0.01206 |
| 2048 | 1.550 / 1.840 | 1.216 / 0.506 | 2.974 / 1.297 | 0.01381 / 0.01156 |

![Absolute final yaw for four calibration lengths, early and after five minutes](../../docs/assets/gyro-windows.svg)

**Motion sensitivity:** exclude an entire paired end time if the longest window touches a [flagged second](#longer-cool-down-2026-12-24). This retained 23 early and 25 settled end times on Dec 24. Moving evaluation to 340 s also excluded the last flagged seconds from the common input. For 256 / 512 / 1024 / 2048 samples the resulting Dec 24 median absolute nominal yaw was 1.611 / 1.766 / 1.984 / 1.726° early and 1.734 / 0.992 / 0.559 / 0.504° after settling. The benefit of longer calibration was more consistent after warm-up.

**Decision:** retain 256 samples in the application. Test 512 on additional independent starts. For a deliberate stationary recalibration after settling, 2048 is the candidate with the smallest worst observed endpoint on both recordings. The [startup code](src/gy91/calibration.c) also uses the 256-sample window for accelerometer averaging and pressure sum bounds. Separate those limits before changing the gyro count. No automatic delay or EEPROM change follows from this experiment.

The [tests](tests/gyro_windows.py) cover signed half steps, input limits, calibration boundaries, spread rejection, motion exclusions, wrap, reversal and invalid streams. An independent integer calculation matched bias codes, both yaw endpoints and nominal peak in 976 comparisons across the two recordings and evaluation starts. These include repeated inputs for cross-checking. Both primary replays passed with undefined-behavior sanitization. The measurements have no external heading reference.

### Receiver-free hardware check, 2026-12-24

Two separate starts of `mik32v2-stored` with the board stationary, 300 UART reports each. Yaw has 0.1° display resolution. The new image used 11,364 B RAM and 20,436 B flash (+80 B RAM, +116 B flash). Both images reported `DISARMED`, `RC=OFF`, `PRE=0x22` and four STOP commands throughout.

| Image | Ticks | Yaw change (°) | Work min/mean/max (µs) | Period (µs) | Critical peak (µs) | Late / overruns / SPI errors |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| `951008e` | 29,994 | +1.8 | 190 / 220 / 735 | 1998–2002 | 221 | 0 / 0 / 0 |
| Q16.16 | 29,992 | −0.4 | 193 / 223 / 761 | 1998–2002 | 221 | 0 / 0 / 0 |

The new startup bias codes were `{40897, -87178, -12737}` and changed to `{40288, -86835, -12519}` after `c`. The accelerometer offsets and gains matched the EEPROM profile before and after the retest. These measurements include telemetry and separate sensor starts. Armed timing and live i-BUS traffic remain untested.

## Quaternion comparison

The experimental [Mahony IMU filter](src/vertical/mahony.c) represents a body-to-world quaternion in Q16.16. It starts at identity and expects a near-level start. It uses gravity feedback at 0.85–1.15 g, proportional gain 2/s, integral gain 0.05/s² and a 0.1 rad/s integral limit. A magnitude gate alone cannot detect all translational acceleration. Neither filter has an absolute heading reference.

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -Iinclude tests/mahony.c src/vertical/mahony.c -lm -o /tmp/bearflight-mahony
/tmp/bearflight-mahony
python tools/imu.py startup.bin --attitude
# Optional recorder timing build:
PLATFORMIO_BUILD_FLAGS=-DIMU_MAHONY_TIMING=1 pio run -e mik32v2-imu
```

The [host replay](tools/attitude.c) uses the recorded burst, the original sensor orientation, individual bench coefficients and the application MPU filters. Both algorithms receive the same filtered vectors for each bias mode. With the legacy bias, over 570 one-second snapshots after 30 s, roll/pitch SD was 0.02935/0.02073° for the complementary filter and 0.02223/0.02037° for Mahony. With Q16.16 bias the corresponding values were 0.02935/0.02074° and 0.02293/0.02049°. This stationary comparison measures variation. It cannot establish attitude accuracy in motion.

On the board the optional timing image ran the quaternion update on scaled, uncalibrated data for 5,000 ticks (1995–2000 µs, no faults). Peak **whole recorder tick** work was 527 µs, including sampling and packet construction. This build used 5,220 B RAM and 9,104 B flash. It sets fault bit 4 if the filter rejects an input. The flight images continue to use the complementary filter.

## Troubleshooting

- **Observed:** Z spanned 129 counts across ten minutes, tripping an initial motion warning. The largest span within a single second was 57 counts. The tool now reports both and applies the motion warning to local spans. Inspect slow changes separately.
- **Observed:** the repeat exceeded the 128-count local acceleration limit in nine seconds. `warmup.py` prints the zero-based seconds and repeats the transfer check without them. Keep the original file, isolate the stand from vibration and inspect the direction trace before accepting a stationary comparison.
- **Observed:** rounding each normalized quaternion component down failed the 90° synthetic rotation test. Carrying fractional corrections through subsequent updates passed rotations in both directions, slow rotation, tilt, free fall and bias tests.

- **Possible:** no `[BFI1]` marker. Check the image, port, baud rate and reset. `[ERROR]` indicates the oscillator or MPU check failed. Verify D4 wiring with power removed.
- **Possible:** gaps, CRC errors, frozen gyro, sensor faults or periods outside 1900–2100 µs. Discard the partial recording. Close competing serial clients and repeat from reset. The parser accepts timestamp rollover.
- **Possible:** large axis spans indicate movement or vibration. Inspect the stand and cable. The motion warning is a heuristic; a quiet trace alone cannot verify absolute orientation.

License: GPL-3.0-only · Author: dxstortedkid
