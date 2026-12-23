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

Compare first and last 30 s means at fixed orientation. Axis changes include any movement, noise and environmental changes. The first 256 gyro readings approximate the application's 512 ms calibration with the default mounting. Arithmetic right shift of the signed sum rounds toward negative infinity. Compare this with keeping the fractional mean. The reported residual is the final raw mean minus the candidate bias, before software filtering.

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

| Calibration starts (s) | Current median error (°/s) | Fractional median error (°/s) |
| --- | ---: | ---: |
| 0–29 | 0.07234 | 0.05407 |
| 30–59 | 0.07234 | 0.04441 |
| 60–89 | 0.07234 | 0.02921 |
| 120–149 | 0.07234 | 0.01782 |
| 300–329 | 0.07234 | 0.01626 |

An unconditional delay alone did not improve the median integer result in these windows. Test fractional calibration across independent starts. For repeatable bench measurements allow several minutes of settling and inspect the norm. No automatic startup delay or thermal correction was added.

## Quaternion comparison

The experimental [Mahony IMU filter](src/vertical/mahony.c) represents a body-to-world quaternion in Q16.16. It starts at identity and expects a near-level start. It uses gravity feedback at 0.85–1.15 g, proportional gain 2/s, integral gain 0.05/s² and a 0.1 rad/s integral limit. A magnitude gate alone cannot detect all translational acceleration. Neither filter has an absolute heading reference.

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -Iinclude tests/mahony.c src/vertical/mahony.c -lm -o /tmp/bearflight-mahony
/tmp/bearflight-mahony
python tools/imu.py startup.bin --attitude
# Optional recorder timing build:
PLATFORMIO_BUILD_FLAGS=-DIMU_MAHONY_TIMING=1 pio run -e mik32v2-imu
```

The [host replay](tools/attitude.c) uses the recorded burst, the original sensor orientation, individual bench coefficients, integer startup gyro bias and the application MPU filters. Both algorithms receive the same filtered vectors. Over 570 one-second snapshots after 30 s, roll/pitch SD was 0.02935/0.02073° for the complementary filter and 0.02223/0.02037° for Mahony. Final yaw was +6.21° and +6.17° respectively. This stationary comparison measures variation. It cannot establish attitude accuracy in motion.

On the board the optional timing image ran the quaternion update on scaled, uncalibrated data for 5,000 ticks (1995–2000 µs, no faults). Peak **whole recorder tick** work was 527 µs, including sampling and packet construction. This build used 5,220 B RAM and 9,104 B flash. It sets fault bit 4 if the filter rejects an input. The flight images continue to use the complementary filter.

## Troubleshooting

- **Observed:** Z spanned 129 counts across ten minutes, tripping an initial motion warning. The largest span within a single second was 57 counts. The tool now reports both and applies the motion warning to local spans. Inspect slow changes separately.
- **Observed:** rounding each normalized quaternion component down failed the 90° synthetic rotation test. Carrying fractional corrections through subsequent updates passed rotations in both directions, slow rotation, tilt, free fall and bias tests.

- **Possible:** no `[BFI1]` marker. Check the image, port, baud rate and reset. `[ERROR]` indicates the oscillator or MPU check failed. Verify D4 wiring with power removed.
- **Possible:** gaps, CRC errors, frozen gyro, sensor faults or periods outside 1900–2100 µs. Discard the partial recording. Close competing serial clients and repeat from reset. The parser accepts timestamp rollover.
- **Possible:** large axis spans indicate movement or vibration. Inspect the stand and cable. The motion warning is a heuristic; a quiet trace alone cannot verify absolute orientation.

License: GPL-3.0-only · Author: dxstortedkid
