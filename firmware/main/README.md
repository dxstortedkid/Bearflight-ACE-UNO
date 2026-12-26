# Refactor Superloop · application snapshot at `2d3b17c`

> **Refactor Superloop · historical copy.** [Study index](../../docs/historical/README.md) · [Maintained source](https://github.com/dxstortedkid/Bearflight-ACE-UNO/tree/refactor-superloop/firmware/main) · [Current Flight Core](../../ARCHITECTURE.md)

Development branch for Elbear ACE UNO rev. 1.1.0 (8 MB). The [v4.6 tag](https://github.com/dxstortedkid/Bearflight-ACE-UNO/tree/v4.6/firmware/main) preserves the flight-tested firmware by [@dxstortedkid](https://github.com/dxstortedkid). The refactor has been tested on the board in receiver-free diagnostics only. Flight operation remains unverified.

## Select an image before startup

Run one command from `firmware/main`. Each image has its own entry point or compile-time output setting. Reset starts the installed image; switching images requires reflashing.

| Image | Build command | Boot message |
| --- | --- | --- |
| Receiver-free diagnostics (default) | `pio run` | `[BOOT] Bearflight RC OFF` |
| Receiver-free, measured MPU-6500 profile | `pio run -e mik32v2-calibrated` | `ACC=bench profile` |
| [Receiver-free, persistent MPU-6500 profile](settings.md) | `pio run -e mik32v2-stored` | `[EEPROM]` status |
| [Vertical estimator bench](vertical.md) | `pio run -e mik32v2-vertical` | `[BOOT] Bearflight VERTICAL` |
| [500 Hz binary recorder](vertical.md#full-rate-recording-and-replay) | `pio run -e mik32v2-record` | `[BOOT] Bearflight RECORD` |
| [Raw MPU-6500 recorder](imu.md) | `pio run -e mik32v2-imu` | `[BFI1]` |
| Flight with i-BUS on D7 | `pio run -e mik32v2-ibus` | `[BOOT] Bearflight FLIGHT` |
| ESC preview (no motor outputs) | `pio run -d ../component-tests/esc-dshot -e preview` | `[BOOT] Bearflight ESC PREVIEW` |
| ESC bench | `pio run -d ../component-tests/esc-dshot -e bench` | `[BOOT] Bearflight ESC BENCH` |

`mik32v2` links [rc_stub.c](src/rc_stub.c) instead of the USART1 driver. Leave the receiver disconnected. The stub leaves D7 untouched, ignores incoming bytes, reports `RC=OFF` and never provides a valid link. After successful calibration the FSM stays `DISARMED` with the RC prearm blocker. No synthetic switch inputs or failsafe bypass are provided. E-stop recovery requires a valid link, so restart after a stop in this build. **Keep ESCs disconnected:** the application still initializes their outputs and can send STOP and configured direction commands.

`mik32v2-ibus` links [rc.c](src/rc.c). Only this image distinguishes a missing stream (`RC=NO`) from a valid stream (`RC=OK`). Check replacement hardware with the [i-BUS tester](../component-tests/ibus/) before resuming receiver tests.

The [ESC tester](../component-tests/esc-dshot/) owns keyboard motor tests. It provides bounded single-channel pulses and beacon commands. Legacy direct multi-motor throttle, bench PID operation, live protocol switching and direction overrides are not available. The flight image has no keyboard arming or bench-mode switch.

## Application structure

| File | Responsibility |
| --- | --- |
| [main.c](src/main.c) | Startup sequence, module initialization and the single static `App` instance |
| [app.h](src/app.h) | Private application state and interfaces between the files below |
| [flight.c](src/flight.c) | 500 Hz scheduling, emergency stop, sensor and receiver updates, state machine, control and outputs |
| [console.c](src/console.c) | Startup messages, diagnostics, calibration and E-stop acknowledgement requests |
| [fsm.c](src/fsm.c) | State transitions and fault handling from an input snapshot without driver calls |
| [telemetry.c](src/telemetry.c) | Periodic status line and receiver polling between groups of fields |
| [ctrl.c](src/ctrl.c) | Throttle slew, idle handling, angle-to-rate targets and three rate PIDs |
| [mixer.c](src/mixer.c) | Quad-X allocation, common throttle shift and output clipping |

`flight_run` owns the deadline. It services serial input between ticks, then measures `flight_step` separately from the barometer, telemetry and LED work in `background_step`. The periodic `L` and `C` fields cover the critical step only.

### Controller regression

The [derivative and integral study](dterm.md) quantifies filtering delay, mixer clipping and signed integration error on the host. It includes a test procedure independent of the local sensor recordings.

The [closed-loop study](rate_control.md) evaluates fractional I, anti-windup, Feedforward, Relax and missing gyro updates in a simulated rotational plant. The [MIK32 execution study](../../docs/historical/mik32-execution.md) describes the actual scheduling, SRAM layout and peripheral service constraints.

The [host test](tests/ctrl.c) covers motor stop, idle, integral clamps, saturation, throttle slew and alternating angle/rate requests. A deterministic 50,000-tick simulation matched `460b88f` byte for byte for the four motor commands, three controller outputs, three integrals and filtered throttle. The integrator has a fixed clamp; the mixer does not feed clipping back into it. No gains changed. This does not test physical outputs, stability or armed timing.

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -Iinclude tests/ctrl.c src/ctrl.c src/mixer.c -o /tmp/bearflight-ctrl
/tmp/bearflight-ctrl | sha256sum
# 9e389ed224e4839b4ee7b90a56291c6b9b8f01c43ac54a4a30bdbf6f9d373b1b
```

## Timing profile

After calibration, press `r` to clear statistics, wait about 15 seconds and press `p` for a report. Press `s` to pause periodic telemetry, repeat the measurement, then press `s` to resume. Both `p` and `s` are ignored while armed.

- `n`: completed ticks since reset. `work_us`: minimum, integer mean and maximum elapsed time from tick start through background work. This excludes statistics recording, inter-tick polling, console commands and draining the UART queue. It is not total CPU utilization.
- `period_us`: minimum and maximum start-to-start interval. `critical_max_us`: longest critical step. `late`: work finished after the next scheduled deadline. `overruns`: scheduler resynchronizations after a start more than one period late.
- `spi_errors`: driver error counter. `imu_us` and `spi_us`: latest recorded IMU update and SPI transfer durations. Console commands can perturb the following interval; request the report at the end of the run.

### Receiver-free bench baseline, 2026-12-23

Elbear ACE UNO rev. 1.1.0, OSC32M, MPU-6500 on D4 (`0x70`), BMP280 on D8 (`0x58`), `RC=OFF`, `DISARMED`. PlatformIO Core 6.2.0, MIK32 0.6.0, SDK 0.3.0, RISC-V toolchain package 1.130200.2. The profiled build used 9,600 B RAM and 14,336 B flash.

| Telemetry | Host window | Ticks | Work min/mean/max (µs) | Period min/max (µs) | Critical max (µs) | Late / overruns / SPI errors |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 5 Hz, 75 lines | 15.000 s | 7500 | 167 / 188 / 528 | 1998 / 2002 | 178 | 0 / 0 / 0 |
| Paused | 15.048 s | 7524 | 166 / 184 / 225 | 1998 / 2002 | 179 | 0 / 0 / 0 |

Both windows exclude calibration and follow a statistics reset. A separate command sequence with reporting and recalibration produced a wider 1930–2071 µs interval range. Recalibration completed. E-stop from `DISARMED` produced `FAILSAFE` with `FLT=0x08`; `k` and `r` did not clear it without RC. Restart restored `DISARMED` with `PRE=0x22`. These tests did not measure physical ESC outputs or the armed control path.

## GY-91 driver and replay

The [public API](include/gy91.h) stays unchanged. [gy91.c](src/gy91.c) handles initialization and scheduled reads. Its private modules are:

| Module | Responsibility |
| --- | --- |
| [bus.c](src/gy91/bus.c) | SPI1 setup, chip selects, FIFO transfers and clock divider |
| [mpu.c](src/gy91/mpu.c) | Big-endian samples, axis rotation, frozen sample detection, Q16.16 filters and angles |
| [calibration.c](src/gy91/calibration.c) | Stationary window, gyro bias and pressure reference |
| [bmp280.c](src/gy91/bmp280.c) | Factory coefficients, Q24.8 pressure, temperature and relative altitude |

The driver supports one module. Calibration and BMP coefficients use static storage. IMU and barometer updates still service the receiver between calculations. The default configuration uses 256 samples per calibration window, a [40 Hz input low-pass setting](gyro_filters.md) and a 500 ms complementary filter time constant. Only roll and pitch receive accelerometer corrections; yaw can drift.

Run the host replay from `firmware/main` with the default configuration. `-Itests` selects the test clock; the test supplies SPI responses and does not link `bus.c`.

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -Itests -Iinclude -Isrc \
  tests/gy91.c src/gy91.c src/gy91/mpu.c src/gy91/calibration.c src/gy91/bmp280.c \
  -o /tmp/bearflight-gy91
/tmp/bearflight-gy91 > /tmp/bearflight-gy91.trace
sha256sum /tmp/bearflight-gy91.trace
```

The [fixture](tests/gy91.c) repeats 12 pairs of real MPU/BMP samples and 24 factory coefficient bytes captured on D4/D8. It injects movement during the first calibration window, resets the reference mid-run and checks failed transfers, missing BMP and frozen gyro samples. At extraction, all 1,201 numeric trace lines matched the pre-split `a637800` implementation with hardware calls replaced. Expected SHA-256 with [fractional gyro calibration](imu.md#fractional-gyro-calibration): `57f4c808e2f5e77d494b0531ee856e67ace861e1f9b50d558aa0a58459029b7c`. The trace now reports gyro bias in Q16.16 °/s. The accelerometer and pressure columns match the previous trace.

The original Z mean of 1.070 g led to the six-position check below. The original integer pressure reference was 102892.6 Pa; floating-point compensation on the captured samples gave 102888.4–102888.9 Pa. The later compensation change is described below.

### Board retest after extraction

On the same D4/D8 setup in `DISARMED` with `RC=OFF`, the default image used 9,380 B RAM and 14,128 B flash. Recalibration succeeded. Each 15 s window recorded 7,501 ticks, a 1998–2002 µs period, a 180 µs critical maximum and zero late ticks, overruns or SPI errors.

| Telemetry | Baseline work min/mean/max (µs) | After split (µs) |
| --- | ---: | ---: |
| 5 Hz | 167 / 188 / 528 | 167 / 189 / 528 |
| Paused | 166 / 184 / 225 | 166 / 185 / 227 |

The alternative D8-only MPU configuration and i-BUS image were build-tested only.

## Six-position accelerometer calibration

Disconnect ESCs, the propulsion battery and receiver. Use the default build for a new module. The `mik32v2-calibrated` image starts with the [measured bench profile](../component-tests/gy91/README.md#six-position-accelerometer-profile) for one MPU-6500 in its original mounting orientation. The default and i-BUS images start with zero offset and unit gain.

The following keys work only with `RC=OFF` in `DISARMED` at 115200 baud. Keep the port open: opening it can reset the board.

1. Press `a` with one axis vertical and the module stationary. Wait for `Accepted` and the list of missing faces. Each window uses 160 consecutive IMU updates (about 320 ms).
2. Repeat in any order for ±X, ±Y and ±Z. Movement, excessive tilt or a failed read rejects the current window. Duplicate faces preserve the first reading. Press `x` to discard all pending readings without changing the active profile.
3. Return to level, hold still and press `y`. A complete, plausible fit replaces the active profile in RAM and starts normal gyro and reference calibration. If the fit fails, press `x` and repeat. Reset restores the startup profile. Only `mik32v2-stored` accepts an explicit [save to EEPROM](settings.md).
4. Press `v` to inspect active offsets (g), gains, gyro bias (°/s) and filtered acceleration (g). Divide each signed Q16.16 value by 65536. `c` repeats gyro and reference calibration while keeping the active accelerometer profile.

The correction is `(raw / 4096 − offset) × gain` in board axes, after mounting rotation and before low-pass filtering. The initial attitude uses the same correction. The fit assumes independent axes. A tilted support or slow motion can bias the result even if the window passes.

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -Iinclude tests/accel.c src/gy91/accel.c -o /tmp/bearflight-accel
/tmp/bearflight-accel
```

The host test synthesizes samples preserving the measured primary-axis sums. A separate console replay of the original 960 readings accepted all six faces and applied the fit. Q16.16 truncation changed the Y gain by one unit versus the rounded bench profile. The default GY-91 replay digest remained unchanged.

On 2026-12-23 the calibrated D4/D8 image used 9,836 B RAM and 17,252 B flash. The board accepted +Z, rejected a duplicate and an incomplete fit, cleared pending measurements and retained the compiled profile through `c`. A filtered Z reading after `c` was 65530/65536 g. With telemetry enabled, 7,503 disarmed ticks took 187/199/559 µs min/mean/max, period 1998–2002 µs, with zero late ticks, overruns or SPI errors. Full six-face UART application was tested on the host only.

## BMP280 compensation and filters

The shared driver puts an active sensor to sleep before changing `config` and verifies `config` and `ctrl_meas` after starting normal mode. This prevents a warm MCU reset from silently retaining a previous sensor filter setting. A readback mismatch disables barometer updates.

The [driver](src/gy91/bmp280.c) uses the Bosch BMP280 data sheet §3.11.3 integer equations with 64-bit intermediates and Q24.8 pressure. The earlier calculation discarded fractional gain before division. On the first captured pair (P=350806, T=518704), the old result was 102892.488 Pa, the revised result 102888.352 Pa and the double calculation 102888.372 Pa. An additive offset would not account for the variation with temperature.

The [host test](tests/bmp280.c) checks Bosch's example (25.08 °C, 25767233/256 Pa), invalid data, a symmetric pressure step and a grid with the bench trim. Of the synthetic ADC pairs, 43,515 fell within the comparison interval of 30100–109900 Pa. Maximum absolute differences from double precision were 6.390 Pa before and 0.071 Pa after, rounded up. This measures numerical agreement only.

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -Iinclude -Isrc tests/bmp280.c src/gy91/bmp280.c -o /tmp/bearflight-bmp
/tmp/bearflight-bmp
```

### Stationary bench, 2026-12-23

A temporary instrumented build logged 1,750 D8 register reads in 35 s. The first 250 were excluded. The 50 Hz polling rate includes repeated values: 1,314 of 1,749 consecutive pairs had identical ADC codes. The sensor uses normal mode, ×2 temperature and ×16 pressure oversampling, with a requested internal IIR coefficient of 16. The following comparison uses the original board output and host replay of the same ADC sequence. Standard deviations include environmental changes and drift.

| Metric over 30 s | Original | Revised |
| --- | ---: | ---: |
| Maximum absolute difference vs double (Pa) | 3.158 | 0.053 |
| Pressure standard deviation before software filtering (Pa) | 1.055 | 0.647 |
| Filtered pressure standard deviation (Pa) | 0.909 | 0.560 |
| Relative height standard deviation (cm) | 7.31 | 4.75 |
| Mean vertical speed (cm/s) | −3.20 | +0.26 |
| Vertical speed standard deviation (cm/s) | 9.79 | 6.89 |

The pressure filter carries fractional changes between polls. Vertical speed now uses filtered pressure increments before rounding height to whole centimetres. Signed division removes the old downward rounding bias. Replaying only the revised filters on the old compensated pressure gave +0.036 cm/s mean speed. The 1/16 and 1/8 filter weights and local 8.43 cm/Pa approximation are unchanged. The rate estimate assumes successful reads at 20 ms intervals. No independent pressure standard or controlled vertical motion was used.

The final `mik32v2-calibrated` image (10,544 B RAM, 18,016 B flash) ran 15,098 disarmed ticks with telemetry, `RC=OFF`, 186/208/665 µs work min/mean/max, 1998–2002 µs period and zero late ticks, overruns or SPI errors. After `z`, 151 telemetry heights ranged from −30 to +3 cm (standard deviation 6.63 cm) in this separate run. Recalibration succeeded. Recheck UART1 timing under live i-BUS traffic before flight.

### 40 cm chair test

On 2026-12-23, `01ab271` (`mik32v2-calibrated`, D4/D8, `RC=OFF`, `DISARMED`) recorded a floor → chair → floor transfer. The seat was measured at 40 cm above the floor. The console stayed open for both moves. `z` was sent once at the start. The plot shows 510 subsequent 5 Hz height reports. Times are host timestamps relative to opening the port. Stationary windows exclude both transfers and the initial settling periods.

![Barometric height during the chair test](../../docs/assets/bmp280-chair.svg)

| Surface | Window (s) | Reports | Mean height (cm) | Standard deviation (cm) |
| --- | ---: | ---: | ---: | ---: |
| Floor | 6–44 | 190 | 11.4 | 7.0 |
| Chair | 49–82 | 165 | 72.3 | 6.2 |
| Floor | 88–107.4 | 97 | 38.6 | 4.1 |

The measured changes were +60.9 and −33.7 cm. The two floor means differed by 27.2 cm (about 3.2 Pa, versus 4.7 Pa for a 40 cm step). Linear interpolation between the floor means at the chair window midpoint estimates a 45.8 cm rise. This estimate assumes linear baseline drift; the cause and trajectory of the drift are unknown. No scale adjustment was made.

The software pressure filter alone reaches 90% of an ideal step after 36 updates (0.72 s at 50 Hz). Manual motion, sensor filtering and polling are additional factors. Without a synchronized height reference, this run cannot isolate latency or overshoot. Repeat with shorter alternating holds and a reference for the start and end of motion before tuning.

The [fixed-height test](vertical.md#stationary-pressure-and-airflow-tests) later reproduced a 31 cm apparent descent with the stand untouched. Compare pressure changes over the duration of a transfer before interpreting the height difference.

### BMP280 filter comparison

The bench procedure uses a temporary sensor-only image with no ESC initialization. Sample the IMU at 500 Hz and log compensated pressure and motion at 50 Hz. To change the BMP280 settings, enter sleep, wait 60 ms, write `config` and `ctrl_meas`, wait 60 ms and verify both registers. Keep temperature oversampling at ×2 and standby at 0.5 ms.

| Mode | Pressure oversampling | Sensor IIR | `config` / `ctrl_meas` | Software weight | Software-only 90% rise time |
| --- | ---: | ---: | --- | ---: | ---: |
| A (current) | ×16 | 16 | `10` / `57` | 1/16 | 720 ms |
| B (balanced) | ×8 | 4 | `08` / `53` | 1/8 | 360 ms |
| C (fast) | ×4 | 2 | `04` / `4F` | 1/4 | 180 ms |

Rise times are calculated for an ideal pressure step at 50 Hz, excluding conversion time and the sensor IIR. The comparison uses host replay of the pressure and speed filters, including signed truncation and the retained pressure remainder. Mode A replay matched the compiled filters on 1,750 earlier pressure readings.

On 2026-12-23 the D4/D8 stand ran A → B → C → C → B → A. Each run contained 950 readings at 50 Hz. All six register checks passed and no SPI errors were reported. Exclude the first 4 s of each run, leaving two 15 s windows per mode. The table reports the root mean square of the two within-window population standard deviations. Detrending subtracts a least-squares line separately in each window.

| Mode | Filtered pressure (Pa) | Height (cm) | Detrended height (cm) | Vertical speed (cm/s) |
| --- | ---: | ---: | ---: | ---: |
| A | 0.96 | 8.11 | 5.31 | 6.45 |
| B | 1.11 | 9.36 | 9.18 | 21.49 |
| C | 1.17 | 9.88 | 9.67 | 34.88 |

These are sequential measurements in room air. They include environmental fluctuations, and changing three parameters together prevents attributing the differences to any one setting.

#### Mode B chair repeat

The same 40 cm chair transfer yielded 3,945 consecutive reports at 50 Hz with no SPI errors. IMU motion helped identify transfer intervals; it did not provide an independent height reference. The plot averages five adjacent readings per point. Means use all readings in each indicated window, referenced to the first pressure reading.

![Mode B height during the chair test](../../docs/assets/bmp280-chair-b.svg)

| Surface | Window (s) | Mean height (cm) | Standard deviation (cm) |
| --- | ---: | ---: | ---: |
| Floor | 4–26 | 7.2 | 8.0 |
| Chair | 30–58 | 60.1 | 11.1 |
| Floor | 64–78.9 | 3.8 | 12.8 |

The changes were +52.9 and −56.3 cm. The two floor means differed by −3.4 cm. Replaying all three software weights on this same mode B pressure trace changed the upward estimate by 0.30 cm and the downward estimate by 0.36 cm across the full range of weights. The earlier mode A transfer happened at another time. Neither run isolates physical latency or establishes a scale correction. Retain mode A for its lower stationary speed variation until repeated transfers with a synchronized reference justify a change.

## Hardware boundary

Build the flight application from the monorepo. PlatformIO includes the [Elbear BSP](../../libraries/elbear-ace-uno-bsp/) directly. The flight drivers still use direct register access. Board startup uses the BSP's nominal clock frequency and checks pin assignments at compile time.

| File | Responsibility |
| --- | --- |
| [board.c](src/hal/board.c) and [board.h](src/hal/board.h) | Clock selection, timer and LED setup, baud dividers and LED writes |
| [board_pins.h](src/hal/board_pins.h) | GPIO bit indices, ESC mask and D4/D8 chip-select routing |
| [mik32_regs.h](src/hal/mik32_regs.h) | Private MIK32 register addresses, bit masks and peripheral layouts |
| [timebase.h](src/hal/timebase.h) | Inline microsecond timer and cycle counter reads, startup delays |
| [compiler.h](include/compiler.h) | Inlining and target-specific SRAM placement |
| [q16.h](include/q16.h) | Hardware-independent Q16.16 arithmetic |

Public headers do not include the register map or SDK. Keep hardware access in `src/hal` and device drivers. Use unsigned differences for elapsed time: both `time_us()` and `cpu_cycles()` wrap at 32 bits.

## Flight states

| State | Meaning and exit condition |
| --- | --- |
| `BOOT` | Initialize hardware. A recognized IMU starts calibration, otherwise enter `ERROR`. |
| `CALIBRATING` (`CALIB`) | Wait for a complete calibration. Success returns to `DISARMED` or `FAILSAFE` if another fault remains. Failure enters `ERROR`. |
| `DISARMED` | Outputs stopped. All prearm checks must pass with a fresh, low ARM switch to enter `READY`. |
| `READY` | Outputs still stopped. Only a subsequent high switch with all checks passing enters `ARMED`. A blocker or ambiguous switch cancels readiness. |
| `ARMED` | RC control. A low switch disarms. IMU failure, RC timeout or sustained excessive tilt enters `FAILSAFE`. |
| `FAILSAFE` | Outputs stopped. Recovery requires fresh RC, ARM low and all prearm checks passing. E-stop additionally requires explicit acknowledgement. Recovery always returns to `DISARMED`. |
| `ERROR` | Missing IMU, failed/interrupted calibration or invalid state. Retry calibration only if the IMU was detected and the state is valid. Otherwise fix the cause and restart. |

`Space` requests an immediate stop. `k` acknowledges a latched E-stop on the next FSM tick only; a premature request is discarded. If calibration was interrupted, first retry with `c`. `r` resets counters only. `z` resets yaw and altitude in `DISARMED` or `READY`. `?` displays help when not armed.

`PRE` reports prearm blockers, `FLT` the current fault episode and `LAST` the most recent fault mask, retained after recovery. RC validity measures serial frame freshness, not transmitter connectivity. The [v4.6 FSM review](fsm-review.md) records the issues behind these changes.

## Verification

The [development environment](../../docs/development/environment.md) produces the ELF and HEX under `.pio/build/<environment>/`. The custom upload command references a local Elbear uploader bundle that is not included.

Run the host regression checks from this directory:

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -Iinclude -Isrc tests/profile.c -o /tmp/bearflight-profile
/tmp/bearflight-profile
cc -std=c11 -O2 -Wall -Wextra -Werror -Iinclude tests/rc_stub.c src/fsm.c src/rc_stub.c -o /tmp/bearflight-stub
/tmp/bearflight-stub
cc -std=c11 -O2 -Wall -Wextra -Werror -Iinclude tests/fsm.c src/fsm.c src/rc.c -o /tmp/bearflight-fsm
/tmp/bearflight-fsm
```

The tests cover startup, rejected requests, recovery, simultaneous faults, calibration retry, tilt delay and stale RC data across timer wrap. They use synthetic inputs without initializing hardware.

Check the ELF symbol table for `flight_run`, `flight_step`, `console_handle` and `telemetry_print` in SRAM (`0x0200…`). Check loop times, overruns and receiver errors on hardware before comparing timing with v4.6. A successful build alone does not establish timing equivalence.

`SHA256SUMS.v4.6` records the original 17 files, not this development tree. To verify the original, run `sha256sum -c SHA256SUMS` from `firmware/main` in a checkout of tag `v4.6`.

See the [v4.6 technical notes in Russian](../../docs/reference/mik32-uav-flight-stack-v4.6/) and [development environment](../../docs/development/environment.md).
