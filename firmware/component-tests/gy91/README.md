# GY-91 bench tester

One standalone PlatformIO project for the GY-91 sensor board. It reads the MPU and barometer independently over SPI and prints text over USB serial. No other Bearflight project files are required.

## Connections

Connect with power off. Use 3.3 V logic and a common ground.

| GY-91 signal | Elbear ACE UNO rev. 1.1.0 |
| --- | --- |
| 3.3 V supply / GND | 3V3 / GND |
| SCLK | D13 |
| MOSI / SDI | D11 |
| MISO / SDO | D12 |
| MPU CS | D4 |
| Barometer CS | D8 |

The project uses SPI1 in mode 3 at a nominal 1 MHz. Chip selects and the console baud rate are in [`include/config.h`](include/config.h).

## Build and run

Use PlatformIO Core with MIK32 platform 0.6.0 and `framework-mik32v2-sdk` 0.3.0. With the Elbear USB bootloader and separate `elbear_uploader` installed, run from this directory. Substitute your serial port.

```sh
pio run
elbear_uploader .pio/build/elbear/firmware.hex --com=/dev/ttyUSB0
pio device monitor --port /dev/ttyUSB0 --baud 115200
```

Wait three seconds after opening the port. The console is silent until you press a key. Start with `i`, then `r`. No Enter key is required.

| Key | Action |
| --- | --- |
| `?` | Show help |
| `i` | Print IDs from the last probe |
| `p` | Probe both chips again and clear the gyro offsets |
| `r` | Print one reading |
| `s` | Toggle continuous readings, roughly four per second |
| `c` | Estimate gyro zero offsets while the board is stationary |

## Observed on hardware

```text
MPU WHO_AM_I=0x70 OK
BARO ID=0x58 OK
Gyro bias: 9 -19 -1
ACC raw: -172 340 4378
GYR raw: 13 -18 3
GYR corrected: 4 1 4
ACC (g): -0.042 0.083 1.069
GYR (deg/s): 0.244 0.061 0.244
BARO raw P=363360 T=532096
BARO: 27.07 °C | 101429 Pa
```

The IDs match an MPU-6500 and BMP280. `OK` indicates a recognized ID and completed setup transfers, not a sensor accuracy check. If a chip is unavailable, check its select line and shared SPI wiring, then press `p`.

Both `r` and `s` show raw counts and converted readings from the same samples.

- `ACC (g)` includes gravity. The ±8 g range uses 4096 counts/g. The axes are in sensor X, Y, Z order.
- `GYR (deg/s)` uses bias-corrected counts at 16.4 counts per degree per second (±2000 °/s).
- `BARO` uses the barometer's factory coefficients to compensate both readings. Temperature is the sensor die temperature, not necessarily ambient air temperature. Pressure is absolute, not sea-level corrected.

The tester does not read a magnetometer.

## Six-position accelerometer profile

`pio run` keeps nominal scaling. `pio run -e calibrated` builds `.pio/build/calibrated/firmware.hex` for the specific MPU-6500 measured on 2026-12-23. This image adds `ACC calibrated (g)` alongside the original readings. The [profile](include/accel_profile.h) is compiled into the tester only. Neither `p` nor `c` changes it.

For each sensor axis, hold the module stationary with the axis pointing up and then down. Record the mean raw count for that axis in each position. The bench run used 160 readings per position at ±8 g. For means P and N, use offset = (P + N)/2 and counts/g = (P − N)/2. Correct each reading as (raw − offset) / counts per g.

| Axis | P (counts) | N (counts) | Offset (counts) | Counts/g |
| --- | ---: | ---: | ---: | ---: |
| X | 4128.19375 | -4083.11875 | 22.54 | 4105.66 |
| Y | 4111.58750 | -4110.98750 | 0.30 | 4111.29 |
| Z | 4379.85000 | -3878.83750 | 250.51 | 4129.34 |

The positive Z offset accounts for most of the excess upright reading. On a fresh +Z series of 160 readings, the magnitude of the mean acceleration vector changed from 1.0698 g to 1.0005 g. The other five positions were used for fitting only. Alignment, cross-axis sensitivity and temperature dependence remain unverified. For another sensor, repeat the measurements and replace both arrays in hundredths of a count before using this build.

## Bench findings and troubleshooting

### Stationary gyro readings were not zero

On Elbear ACE UNO rev. 1.1.0, the GY-91 reported `0x70` (MPU-6500) and `0x58` (BMP280). The gyro showed a small zero-rate offset. The sample above illustrates the correction on the same reading, in raw counts:

| Axis | Raw | Estimated bias | Corrected |
| --- | ---: | ---: | ---: |
| X | 13 | 9 | 4 |
| Y | -18 | -19 | 1 |
| Z | 3 | -1 | 4 |

The largest offset was on Y: -19 counts, about -1.16 °/s. A constant offset accumulates into angle error if integrated. Press `c` with the board still, then inspect several `r` readings. Expect small fluctuations around zero. One sample demonstrates subtraction but cannot establish long-term drift. Repeat the check after a reset or `p`; both clear the offsets.

### Interpreting the readings

- The stationary Z reading was 4378 counts (1.069 g). Gravity contributes to the reading, and orientation changes its distribution across axes. Gyro zeroing does not correct accelerometer scale or offset. Compare readings in multiple known orientations before diagnosing an axis error.
- The BMP280 reported 27.07 °C and 101429 Pa. Compare pressure with a local absolute-pressure reference, not a weather report adjusted to sea level. The temperature reading comes from the chip itself.

### Other possible faults

These are diagnostic checks, not failures recorded in the sample above.

| Symptom | Possible cause and next check |
| --- | --- |
| Only one chip is unavailable | Check that chip's select line (D4 for MPU, D8 for barometer). Press `p` to repeat setup; `i` only prints the previous result. |
| Both chips are unavailable | Check shared power, ground, SPI wiring and mode 3 before replacing either chip. |
| `BARO compensation unavailable` | Raw data alone is insufficient. Repeat `p` to reload calibration coefficients, then `r` to check converted readings. |
| Calibration fails or leaves a persistent rate | Movement or invalid samples can spoil the estimate. Follow the zero check below and compare raw and corrected readings. |

## Gyro zero check

Leave the module still, press `c` and wait for `Gyro bias`. The tester averages 256 samples over about one second. It rejects invalid frames, excessive variation or large rates, keeping any previous offsets on failure. Slow steady motion can still bias the result. `GYR corrected` subtracts the offsets without changing `GYR raw`. Offsets are held in RAM only and cleared by `p` or reset.

The sensor code in `src/gy91.c` uses injected register transfers and delays. Board-specific GPIO, SPI and serial access live in `src/main.c`.

License: GPL-3.0-only · Author: dxstortedkid
