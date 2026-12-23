# Vertical estimator bench

Experimental, receiver-free image for the calibrated D4/D8 stand. Keep the receiver, ESCs and propulsion battery disconnected. The image links the GY-91 drivers, board support, clock, UART, receiver stub and [observer](src/vertical/observer.c). It has no controller, motor driver or arming path. The other images exclude `src/vertical/`.

## Run

Build `pio run -e mik32v2-vertical` from `firmware/main`. Flash `.pio/build/mik32v2-vertical/firmware.hex` using the local uploader. Keep the module still at startup. This environment inherits the [individual accelerometer profile](README.md#six-position-accelerometer-calibration); use the matching sensor and mounting orientation. The console runs at 115200 baud. Press `z` while stationary to reset the relative height reference and estimator, including the learned bias.

At 50 Hz the console sends:

```text
V n baro_ok valid H Vz H_q8 Vz_q8 Az_q8 bias_q8 roll_q8 pitch_q8
```

`n` counts 20 ms slots since calibration started. `baro_ok` indicates a successful read, which may repeat the previous conversion. `valid` indicates an initialized estimate. `H` and `Vz` are the barometer-only height (cm) and speed (cm/s). Divide `_q8` fields by 256 for estimated height, speed, projected acceleration before bias subtraction (cm/s²), estimated bias (cm/s²), roll and pitch (degrees). Positive vertical values point up. `[STAT]` reports the maximum post-calibration tick work in microseconds, late finishes and SPI errors.

## Algorithm

At 500 Hz the estimator projects calibrated specific force onto the upward axis using roll and pitch, subtracts 1 g, and integrates acceleration and velocity with a 2 ms step. The MCU uses Q16.16 and bounded polynomial sine and cosine. It assumes zero roll and pitch trim. At 50 Hz it approximates [mode A](README.md#bmp280-filter-comparison) delay with two filters on predicted height (weights 1/34 and 1/16). The pressure observation minus this delayed prediction corrects height, speed and accelerometer bias. The residual is limited to ±100 cm and the bias to ±30 cm/s². These initial gains are experimental.

An invalid IMU frame, roll or pitch outside ±60°, accelerometer component outside ±8 g, missed full tick or more than 250 ms without a pressure correction resets the estimate. The next accepted pair initializes height from the barometer and speed at zero. The bench envelope is ±100 m and ±10 m/s. Repeated successful reads of a frozen pressure code are not detected by the timeout.

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -Iinclude tests/vertical.c src/vertical/observer.c -lm -o /tmp/bearflight-vertical
/tmp/bearflight-vertical
```

The host test covers 625 stationary attitudes, synthetic ±40 cm transfers, constant acceleration bias, missing pressure, invalid attitudes and recovery. The synthetic pressure lag uses the same two filters as the observer. This checks implementation consistency; physical latency requires an independent reference.

## Bench results, 2026-12-23

Elbear ACE UNO rev. 1.1.0, calibrated MPU-6500, BMP280 mode A, 6,000 B RAM and 9,456 B flash. The 40 cm chair transfer produced 5,587 consecutive 50 Hz reports with valid estimates and successful pressure reads. The last statistics report showed 656 µs peak work, zero late finishes and zero SPI errors.

![Barometer and estimator during the two transfers](../../docs/assets/vertical-chair.svg)

| Window | Mean height: barometer / fused (cm) | Height SD (cm) | Speed SD (cm/s) |
| --- | ---: | ---: | ---: |
| Floor, 5–62 s | −23.0 / −22.4 | 10.33 / 12.96 | 9.34 / 4.47 |
| Chair, 66–88 s | 27.7 / 27.2 | 10.86 / 17.97 | 8.20 / 6.93 |
| Floor, 92–112 s | −35.8 / −36.4 | 6.24 / 8.52 | 7.12 / 3.53 |

SD is the population standard deviation within each stationary window. The estimate showed lower speed variation and **higher height variation** in all three windows. Its mean height changes were +49.6 and −63.6 cm. Upward speed peaked at 63.60 s (fused) and 63.98 s (barometer); downward speed peaked at 88.98 s and 89.84 s respectively. The time differences cannot establish absolute delay or speed accuracy without a synchronized reference.

In an exploratory host replay of the first floor window, bypassing the delay model reduced estimated height SD from 12.91 to 10.60 cm. This replay used the 50 Hz logged acceleration and a floating-point model, so it only suggests a tuning direction. Compare gains with full-rate input and repeat physical transfers before using the output for any control.

### Troubleshooting

- **Observed:** stationary pressure changes also moved the estimate. The delay compensation can amplify these changes. Compare both height traces and verify the physical reference before changing gain or scale.
- **Possible:** `[ERROR] Check MPU and BMP` indicates a probe, trim or setup failure. Check wiring with power removed and run the [GY-91 tester](../component-tests/gy91/) independently.
- **Possible:** `valid=0` after a tilt, sensor error or timeout. Return the stand to level, check `baro_ok` and `[STAT]`, and wait for a valid pair. A reset loses the previous speed and bias estimates.

## Full-rate recording and replay

The separate `mik32v2-record` image uses the same calibrated bench and mode A settings. It has no ESC or receiver driver. Keep the module still for startup. Close any serial monitor. The recorder streams binary at **500000 baud** and ignores keyboard commands. Use Linux, Python 3, pyserial for capture and a host C11 compiler for replay. From `firmware/main`:

```sh
pio run -e mik32v2-record
# Flash .pio/build/mik32v2-record/firmware.hex with the local uploader.
python tools/vertical.py level.bin --capture /dev/ttyUSB0 --seconds 10
python tools/vertical.py chair.bin --capture /dev/ttyUSB0 --chair
python tools/vertical.py chair.bin --chair
python tests/vertical_replay.py
```

For the second command with `--capture`, leave the stand on the floor for at least 15 s, move it to the 40 cm chair, hold for at least 15 s, return it to the floor and wait at least 15 s. Press Ctrl-C to finish. Use a new filename for each capture. `.bin` files are local and ignored by Git. Opening the port must trigger a reset or the operator must reset the board while the capture tool waits for `[BFV1]`.

The [52-byte record](src/vertical/record.h) contains a version, status flags, sequence, MCU timestamp, three calibrated and filtered acceleration components, roll, pitch, barometer height and speed, observer height and speed, previous peak work duration and CRC-16/CCITT-FALSE. The little-endian stream requires 26,000 bytes/s. IMU inputs and observer outputs retain all Q16.16 bits. Barometer fields are in whole cm and cm/s; only `BARO_OK` ticks apply a correction. Recording begins after gyro calibration. This captures observer inputs, not raw SPI or gyro data.

The [host program](tools/vertical_replay.c) compiles with the same observer C source. It checks every tick against the recorded height, speed and validity. A gap, bad checksum, timing fault, missed sensor update or output mismatch invalidates the run. The rollover and fault tests use independent Python framing. A failed capture may leave a partial file: discard it and retry from boot. Do not join traces across resets.

### Comparing corrections

The board always runs `baseline`. The alternatives run on the host. A larger divisor reduces the correction. `direct` compares the barometer against current predicted height, bypassing the two lag filters in the residual.

| Variant | Height / speed / bias divisors | Lag model |
| --- | --- | --- |
| baseline | 25 / 50 / 500 | yes |
| direct | 25 / 50 / 500 | no |
| soft | 50 / 200 / 2500 | yes |
| soft-direct | 50 / 200 / 2500 | no |

`--chair` detects two groups of projected accelerations above 50 cm/s² in magnitude, separated by more than 3 s. Scoring uses the 50 Hz correction slots for every method, with 500 Hz prediction between them. The initial window starts at 5 s and ends 1 s before the first burst. The chair window excludes 2 s on either side. The final window starts 3 s after the last burst. Inspect detected times: bumps and slow transfers can invalidate this heuristic. Use `--windows S1 E1 S2 E2 S3 E3` to specify three stationary intervals in seconds manually. Standard deviations (SD) are the square root of the mean of three within-window population variances.

### Two 40 cm transfers, 2026-12-23

On Elbear ACE UNO rev. 1.1.0, D4/D8, the image used 6,148 B RAM and 9,320 B flash. A stationary check (5,000 ticks), first transfer (53,851) and independent repeat (39,451) all matched bit-for-bit on replay. The recorded start intervals were 2,000 µs, with peak reported work of 669 µs. No sequence gaps, missed deadlines or CRC errors were detected. The three recordings contained 9,830 successful barometer reads.

| Run / method | Up (cm) | Down (cm) | Floor change (cm) | Height SD (cm) | Speed SD (cm/s) |
| --- | ---: | ---: | ---: | ---: | ---: |
| First / barometer | 42.33 | −46.10 | −3.77 | 9.42 | 7.46 |
| First / baseline | 39.85 | −45.66 | −5.81 | 12.73 | 4.45 |
| First / direct | 41.94 | −46.17 | −4.22 | 9.94 | 3.10 |
| First / soft | 36.59 | −41.15 | −4.55 | 10.09 | 2.21 |
| First / soft-direct | 40.22 | −44.14 | −3.93 | 9.29 | 1.83 |
| Repeat / barometer | 24.42 | −61.07 | −36.65 | 7.53 | 7.41 |
| Repeat / baseline | 23.10 | −61.60 | −38.50 | 9.88 | 4.06 |
| Repeat / direct | 24.60 | −61.68 | −37.08 | 7.82 | 2.82 |
| Repeat / soft | 22.14 | −62.72 | −40.58 | 8.44 | 1.75 |
| Repeat / soft-direct | 23.91 | −62.50 | −38.58 | 7.23 | 1.36 |

The same window rule was used on both runs. `soft-direct` reduced stationary variation but showed higher speed RMS in the first two seconds after the descent burst: 13.50 vs 13.11 cm/s on the first run, 5.46 vs 3.74 cm/s on the repeat. Burst end is a motion proxy. The repeat's 36.65 cm barometer floor shift makes the absolute step unreliable. No coefficient change was promoted. An independent pressure or distance reference is needed to distinguish drift, air movement and estimator error.

License: GPL-3.0-only · Author: dxstortedkid
