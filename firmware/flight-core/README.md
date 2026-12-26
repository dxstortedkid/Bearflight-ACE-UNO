# Bearflight Flight Core: cooperative runtime

> **Flight Core · USB bench.** [Architecture](../../ARCHITECTURE.md) · [Evidence by revision](../../docs/verification/README.md) · [Open checks](../../docs/plans/README.md)

dxstortedkid · GPL-3.0-only · Elbear ACE UNO rev. 1.1.0 · USB bench only

Follow the [first-flight roadmap](../../docs/development/flight-roadmap.md)
for the active task, required measurements and flight qualification.

The default `core` image starts the SCR1 timer, configures the MPU6500,
reads the accelerometer and gyro, and reports sensor health while the
loop runs. It has no arming path, motor driver, receiver, persistent writes
or keyboard commands. Keep ESCs, propulsion power and the receiver disconnected.

For interactive USB diagnostics select [`core-cli`](console.md). It
accepts eight read-only queries. The default profile and its fixtures
continue to stream records without a command parser.

For staged settings and persistence use the separate
[`core-config` maintenance image](configuration.md). Check the EEPROM
allocation first. Only this image loads or saves Flight Core settings.

## Modules and build variants

| Responsibility | Change here | Current boundary |
| --- | --- | --- |
| Wiring, clock and bus | [Board startup](src/board/elbear_core.h), [GY-91 binding](../shared/elbear_gy91.h) | Elbear rev. 1.1.0, SPI1 and USART0 |
| Timing and interrupts | [SCR1 trap](src/platform/timer.c), [USART0 service](src/platform/uart_irq.h) | One non-nested handler, one optional external source |
| Task admission | [Scheduler](src/runtime/scheduler.c) | Static table, callbacks and time budgets |
| Sensor input | [IMU service](src/sensors/imu.c), [MPU protocol](../shared/mpu6500.h) | `ImuPort` injects bus and time operations; setup and samples target MPU6500 |
| Supervision | [Safety](src/safety/supervisor.c) | Explicit inputs, state transitions and separate permission check |
| Diagnostics | [Periodic report](src/diagnostics/status.h), [console](src/diagnostics/cli.c) | Both reuse the same incremental transmitter |
| Target and settings | [Elbear](src/targets/elbear.h), [settings](src/config/settings.h), [maintenance session](src/config/session.c) | Compiled wiring and capabilities, validated gyro smoothing and XY rotation |
| Storage | [Record selection](src/storage/store.c), [MIK32 EEPROM](src/storage/eeprom.c) | Two rows with target and version checks, offline commit |
| Composition | [Application](src/main.c), [build profiles](platformio.ini) | Statically selected services, mandatory order and fixtures |

| USB mode | Normal | IMU fault injection | Background contention |
| --- | --- | --- | --- |
| Periodic TX | `core` | `core-fault` | `core-load` |
| Interactive RX/TX | `core-cli` | `core-cli-fault` | `core-cli-load` |

The six profiles above and `core-config` share one hardware configuration.
A new background
service needs a slot in [Runtime](src/app.h), a bounded callback and a
period or event request in the application. Mandatory work also requires
an explicit position and review of the progress checks. Remeasure timing
after either change. A second external interrupt source requires shared
EPIC dispatch and source-specific isolation. A different IMU requires
protocol and service changes. No runtime hardware selection is provided.

## Operation

- The [timer ISR](src/platform/timer.c) advances an absolute 1 ms deadline in SRAM.
  One aligned counter publishes the latest release. The foreground counts
  skipped releases and dispatches the latest tick. The timer continues
  through setup, telemetry and recovery.
- The [foreground](src/main.c) checks freshness on every dispatch, polls
  the IMU and runs the filter only on an accepted sample. The
  [supervisor](safety.md) checks preflight conditions and records faults
  even on ticks with no new sample. The [scheduler](runtime.md) then
  admits at most one background step per tick.
- The [IMU service](src/sensors/imu.c) performs at most one bounded SPI transaction
  per call. After a 120 ms power-up interval it verifies `WHO_AM_I`, selects
  SPI, writes and reads back the [register settings](../shared/mpu6500.h),
  waits for settling and confirms identity. All long waits use deadlines.
  A communication or configuration failure clears the observation, waits
  250 ms, restarts the bus and repeats the full sequence.
- In streaming mode each burst starts at `INT_STATUS`. The first accepted
  observation initializes the clock and filter. Subsequent fresh results
  update all three gyro axes once each. The [gate](../shared/observation.h)
  rejects replay and late results. At 3 ms without an accepted observation
  the service invalidates the sample and filter. Continued silence for
  50 ms triggers reconfiguration. These are bench parameters.
- The initial smoother uses `y += dt / (dt + 2000) * (x - y)` with `dt` in
  microseconds between read completions. State has six fractional bits
  in gyro counts. The weight has eight fractional bits. The 2 ms constant
  exercises the live path; filter tuning and flight validation remain open.
  The maintenance profile can override the time constant and rotate both
  sensor vectors before filtering.

The [hardware sources](../../docs/architecture/irq-study.md#hardware-evidence),
[SPI wiring](../runtime-lab/acquisition.md) and [timing evidence](../runtime-lab/arithmetic.md)
apply here. SPI1 uses D4 for MPU select, D8 held high for the BMP, and
D10 as NSS input with pull-up per MIK32V2 Errata §7.2. No INT lead is
required. USART0 transmits asynchronously at 115200 8N1 using TXE and
TXDATA (MIK32 technical description 2.2.3, table 24). Errata §10.1
concerns the USART1 synchronous clock.

### Reading status

In periodic profiles a [snapshot](src/diagnostics/status.h) becomes due
every 500 releases.
It sends up to one byte per dispatch while TXE is set. If an earlier
report is still pending, the new snapshot is dropped. Use `tick` as the
snapshot time; receiving the last byte takes hundreds of milliseconds.

| Fields | Meaning |
| --- | --- |
| `test`, `tick` | 0 normal, 1 fault fixture, 2 load fixture; release number at capture |
| `phase` | 0 bus/retry, 1 probe, 2 SPI selection, 3 write, 4 verify, 5 confirm, 6 stream |
| `gate`, `valid` | 0 waiting, 1 live, 2 expired, 3 fault; `valid=1` requires a subsequent accepted update after seeding |
| `config`, `reads`, `seeds`, `steps` | Completed configurations, successful bursts including empty polls, initial samples and filter updates |
| `expired`, `faults`, `last`, `rejected` | Expiries, failures, last error retained across recovery, rejected ready observations |
| `skip`, `over`, `peak_us`, `drops` | Skipped releases, finishes at or past 1 ms, maximum finish time from scheduled release, skipped reports |
| `load`, `checks` | Foreground time in permille for the last completed 500-tick window (zero on the first report); freshness task executions |
| `health`, `poll`, `filter`, `snap`, `tx` | Maximum callback times in µs since startup |
| `defer`, `merge`, `budget` | Background steps postponed, periodic releases coalesced, task budget violations |
| `safe`, `state`, `block` | Peak supervisor time in µs, [state and preflight mask](safety.md); normal bench values are state 2 and mask 14 |
| `active`, `latch`, `hist` | Current, latched and cumulative fault masks since boot |
| `grants`, `done` | Successful permission checks (must remain zero), verified dispatch completions before this snapshot |
| `dt`, `a{x,y,z}`, `g{x,y,z}`, `f{x,y,z}` | Last accepted interval in µs, signed acceleration, gyro and filtered gyro in raw sensor counts; filtered values truncate toward zero |

Use the validity flag even when all axes read zero. Counts are uncalibrated
in sensor coordinates.

## Reproduction

Use the [pinned packages](../../docs/development/environment.md) and run
from `firmware/flight-core`:

```sh
pio run -e core -e core-fault -e core-load
python ../runtime-lab/tests/check_elf.py core core-fault core-load
cc -std=c11 -O2 -Wall -Wextra -Werror -pedantic -fsanitize=undefined -fno-sanitize-recover=all -Isrc -I../shared tests/service.c src/sensors/imu.c -o /tmp/bf-service
/tmp/bf-service
cc -std=c11 -O2 -Wall -Wextra -Werror -pedantic -fsanitize=undefined -fno-sanitize-recover=all -Isrc tests/scheduler.c src/runtime/scheduler.c -o /tmp/bf-scheduler
/tmp/bf-scheduler
cc -std=c11 -O2 -Wall -Wextra -Werror -pedantic -fsanitize=undefined -fno-sanitize-recover=all -Isrc -I../shared tests/safety.c src/safety/supervisor.c -o /tmp/bf-safety
/tmp/bf-safety
```

Verify the [sensor harness and identity](../runtime-lab/acquisition.md#procedure).
Follow the [USB upload procedure](../../libraries/elbear-ace-uno-bsp/examples/blink/#upload-over-usb)
for `.pio/build/core/firmware.hex`. Use Python 3.9+ with pyserial. The
checker expects a reset on serial open and a new log path. It sends no
commands. Omit `--capture` for offline replay.

```sh
python tests/check.py core core.log --capture /dev/ttyUSB0
```

Only for recovery testing, load `.pio/build/core-fault/firmware.hex`:

```sh
python tests/check.py core-fault core-fault.log --capture /dev/ttyUSB0
```

The test image suppresses ready bits during ticks 1480–1519, crosses
the low timer word rollover at tick 2000 and limits the SPI exchange at
tick 2480 to 32 µs. For background admission testing load the separate
`.pio/build/core-load/firmware.hex` image and run:

```sh
python tests/check.py core-load core-load.log --capture /dev/ttyUSB0
```

Restore the selected non-injecting image after the tests. See
[supervisor results](safety.md) for the current firmware. Use `--runtime`
for archived `17f3334` records and `--legacy` for the original records below.

## Board record before scheduler integration

Revision `53d486d`, serial reset, nominal OSC32M, unit bus divisors, 1 kHz
MPU and poll rates. The question was whether setup, streaming, filtering,
reporting and recovery could share a continuous schedule without missing
the next deadline. Each row represents one run. Timing includes elapsed
time from release through the TX service, excluding the final counter
updates. Each snapshot contains timing through the **previous** dispatch.

| Image | Reports | Last tick | Reads | Filter steps | Peak finish | Skips / overruns / drops |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| `core` | 120 | 60000 | 59757 | 59617 | 403 µs | 0 / 0 / 0 |
| `core-fault` | 20 | 10000 | 9381 | 9318 | 394 µs | 0 / 0 / 0 |

The normal image used the first 243 releases for setup. One burst seeded
the filter and 139 returned no ready indication. Between consecutive
reports there were 492–500 updates. No unplanned expiry or transport
error was observed. The reports contain cumulative maxima; individual
dispatch percentiles cannot be recovered.

In the fault run, tick 1500 reported expiry and cleared axes. Tick 2000
showed valid data after reseeding. Tick 2500 showed fault 256 (timeout)
and invalid data. By tick 3000 configuration had completed twice, the
third seed had been accepted and updates had resumed. This exercised
software silence and a timed abort on the real bus. Physical disconnect,
sensor power loss, CPU stalls and watchdog recovery remain unverified.
The `imu-1000` diagnostic was restored and passed 6,000 further reads.

Both images used 1,400 static SRAM bytes through `_end`, including
504 bytes of copied code. The ISR saved six registers in a 32-byte
frame. Stack high-water usage is unmeasured. ELF text plus initialized
data was 4,852 bytes for `core` and 4,856 bytes for `core-fault`.
The [host test](tests/service.c) covers identity and readback failure,
retry, expiry, wrap, variable intervals, 100,000 alternating extreme
inputs and a busy reporter. All 26 laboratory HEX files matched their
pre-extraction SHA-256 values after sharing the drivers.

Local captures (`2026-12-25-<name>.log`), SHA-256:

```text
core               843a2ca3f72d1e79ed37f59168e71dbe46ebced6a8b04e8f9f3bc41c3397e84a
core-fault         cace9524d7cfa0a5557cf1aba5cd9acf5162e9fb119bb094d2e74c5b78b82cac
post-core-imu-1000 dabe8ae48131af9e430f402ae152bc5ed022c7e5303bc3dce2282f0150a4f7e6
```
