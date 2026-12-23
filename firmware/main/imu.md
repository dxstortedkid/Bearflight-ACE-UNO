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

## Troubleshooting

- **Possible:** no `[BFI1]` marker. Check the image, port, baud rate and reset. `[ERROR]` indicates the oscillator or MPU check failed. Verify D4 wiring with power removed.
- **Possible:** gaps, CRC errors, frozen gyro, sensor faults or periods outside 1900–2100 µs. Discard the partial recording. Close competing serial clients and repeat from reset. The parser accepts timestamp rollover.
- **Possible:** large axis spans indicate movement or vibration. Inspect the stand and cable. The motion warning is a heuristic; a quiet trace alone cannot verify absolute orientation.

License: GPL-3.0-only · Author: dxstortedkid
