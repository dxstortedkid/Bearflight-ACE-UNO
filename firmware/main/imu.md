# MPU-6500 warm-up bench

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

## Interpretation

Compare first and last 30 s means at fixed orientation. Axis changes include any movement, noise and environmental changes. The first 256 gyro readings approximate the application's 512 ms calibration with the default mounting. The legacy arithmetic right shift of the signed sum rounds toward negative infinity. The tool compares this with the current Q16.16 bias. For each axis the reported residual is the final raw mean minus the candidate bias expressed in counts, divided by 16.4, before software filtering.

For longer traces each group uses 30 separate 256-sample calibrations starting one second apart. Score each against the same final 30 s gyro mean using the Euclidean norm of the three rate errors. The median reduces sensitivity to a single noisy calibration. These are windows from one warm-up, not independent power cycles.

## Fixed stand, 2026-12-23

The board was unpowered for a little over three minutes between the warm check and startup run. This was a partial cool-down. The 8 s warm check captured 4,000 frames. The 600 s startup run captured 300,000 frames at 1994–2000 µs intervals, with 190 µs peak reported work. Neither run showed a dropped frame, CRC mismatch, late tick or MPU fault. The recorder used 5,220 B RAM and 7,912 B flash.

![MPU-6500 temperature, Z acceleration and X angular rate over ten minutes](../../docs/assets/mpu6500-warmup.svg)

Last 30 s mean minus first 30 s mean: **+1.184 °C** on the sensor, acceleration **−1.136 / +0.808 / −15.651 mg** and gyro **+0.05235 / −0.01470 / +0.00133 °/s** (X/Y/Z). The change on Z alone corresponds to about 15.35 cm/s². Temperature and Z acceleration had Pearson r = −0.9898 across 600 one-second means. Time and temperature changed together. Repeat after a longer cool-down before fitting a temperature correction.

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
python tests/warmup.py
```

The [comparison](tools/warmup.py) checks BFI1 integrity and uses whole 30 s blocks, at least 90 s per file. It applies the individual Q16.16 offset and gain to the averaged raw vector in floating point. The signed deviation is `1000 × (|a| − 1)` in mg (thousandths of g). Taking the norm after averaging reduces the contribution of high-frequency noise. The difference from the final block measures remaining change within the recording. The end of a capture does not guarantee thermal equilibrium.

One-second direction changes from the first 30 s mean help identify movement. A change of inclination between runs affects individual axes; compare within-run changes and the norm. Residual axis calibration errors can still affect the norm.

For a transfer check, fit a straight line to one-second temperature codes and signed norm deviations **only in the reference run**. Use its slope and intercept unchanged on the repeat. Compare RMS deviation from 1 g before and after subtracting the prediction. Exclude all repeat samples outside the reference temperature range and report coverage. The tool also compares means in fixed 0.1 °C bins, retaining bins with at least five seconds from each run in the shared range. Sample counts describe coverage; consecutive readings are correlated.

The model is a stationary host diagnostic. A scalar norm error cannot identify a three-axis correction, discriminate temperature from elapsed time or establish accuracy under acceleration. With little overlap or large differences between matched bins, collect additional traces under controlled conditions. Do not extrapolate or change flight coefficients from a single fit.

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
- **Observed:** rounding each normalized quaternion component down failed the 90° synthetic rotation test. Carrying fractional corrections through subsequent updates passed rotations in both directions, slow rotation, tilt, free fall and bias tests.

- **Possible:** no `[BFI1]` marker. Check the image, port, baud rate and reset. `[ERROR]` indicates the oscillator or MPU check failed. Verify D4 wiring with power removed.
- **Possible:** gaps, CRC errors, frozen gyro, sensor faults or periods outside 1900–2100 µs. Discard the partial recording. Close competing serial clients and repeat from reset. The parser accepts timestamp rollover.
- **Possible:** large axis spans indicate movement or vibration. Inspect the stand and cable. The motion warning is a heuristic; a quiet trace alone cannot verify absolute orientation.

License: GPL-3.0-only · Author: dxstortedkid
