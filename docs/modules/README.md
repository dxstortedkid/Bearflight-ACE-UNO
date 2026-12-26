# Bearflight Flight Core: cooperative runtime

[Module guide](README.md) · [Architecture](../../ARCHITECTURE.md)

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
| Wiring, clock and bus | [Board startup](../../src/board/elbear_core.h), [GY-91 binding](../../include/elbear_gy91.h) | Elbear rev. 1.1.0, SPI1 and USART0 |
| Timing and interrupts | [SCR1 trap](../../src/platform/timer.c), [USART0 service](../../src/platform/uart_irq.h) | One non-nested handler, one optional external source |
| Task admission | [Scheduler](../../src/runtime/scheduler.c) | Static table, callbacks and time budgets |
| Sensor input | [IMU service](../../src/sensors/imu.c), [MPU protocol](../../include/mpu6500.h) | `ImuPort` injects bus and time operations; setup and samples target MPU6500 |
| Supervision | [Safety](../../src/safety/supervisor.c) | Explicit inputs, state transitions and separate permission check |
| Diagnostics | [Periodic report](../../src/diagnostics/status.h), [console](../../src/diagnostics/cli.c) | Both reuse the same incremental transmitter |
| Target and settings | [Elbear](../../src/targets/elbear.h), [settings](../../src/config/settings.h), [maintenance session](../../src/config/session.c) | Compiled wiring and capabilities, validated gyro smoothing and XY rotation |
| Storage | [Record selection](../../src/storage/store.c), [MIK32 EEPROM](../../src/storage/eeprom.c) | Two rows with target and version checks, offline commit |
| Composition | [Application](../../src/main.c), [build profiles](../../platformio.ini) | Statically selected services, mandatory order and fixtures |

| USB mode | Normal | IMU fault injection | Background contention |
| --- | --- | --- | --- |
| Periodic TX | `core` | `core-fault` | `core-load` |
| Interactive RX/TX | `core-cli` | `core-cli-fault` | `core-cli-load` |

The six profiles above and `core-config` share one hardware configuration.
A new background
service needs a slot in [Runtime](../../src/app.h), a bounded callback and a
period or event request in the application. Mandatory work also requires
an explicit position and review of the progress checks. Remeasure timing
after either change. A second external interrupt source requires shared
EPIC dispatch and source-specific isolation. A different IMU requires
protocol and service changes. No runtime hardware selection is provided.

## Operation

- The [timer ISR](../../src/platform/timer.c) advances an absolute 1 ms deadline in SRAM.
  One aligned counter publishes the latest release. The foreground counts
  skipped releases and dispatches the latest tick. The timer continues
  through setup, telemetry and recovery.
- The [foreground](../../src/main.c) checks freshness on every dispatch, polls
  the IMU and runs the filter only on an accepted sample. The
  [supervisor](safety.md) checks preflight conditions and records faults
  even on ticks with no new sample. The [scheduler](runtime.md) then
  admits at most one background step per tick.
- The [IMU service](../../src/sensors/imu.c) performs at most one bounded SPI transaction
  per call. After a 120 ms power-up interval it verifies `WHO_AM_I`, selects
  SPI, writes and reads back the [register settings](../../include/mpu6500.h),
  waits for settling and confirms identity. All long waits use deadlines.
  A communication or configuration failure clears the observation, waits
  250 ms, restarts the bus and repeats the full sequence.
- In streaming mode each burst starts at `INT_STATUS`. The first accepted
  observation initializes the clock and filter. Subsequent fresh results
  update all three gyro axes once each. The [gate](../../include/observation.h)
  rejects replay and late results. At 3 ms without an accepted observation
  the service invalidates the sample and filter. Continued silence for
  50 ms triggers reconfiguration. These are bench parameters.
- The initial smoother uses `y += dt / (dt + 2000) * (x - y)` with `dt` in
  microseconds between read completions. State has six fractional bits
  in gyro counts. The weight has eight fractional bits. The 2 ms constant
  exercises the live path; filter tuning and flight validation remain open.
  The maintenance profile can override the time constant and rotate both
  sensor vectors before filtering.

The [hardware sources](../hardware/README.md),
SPI wiring and board constraints
apply here. SPI1 uses D4 for MPU select, D8 held high for the BMP, and
D10 as NSS input with pull-up per MIK32V2 Errata §7.2. No INT lead is
required. USART0 transmits asynchronously at 115200 8N1 using TXE and
TXDATA (MIK32 technical description 2.2.3, table 24). Errata §10.1
concerns the USART1 synchronous clock.

### Reading status

In periodic profiles a [snapshot](../../src/diagnostics/status.h) becomes due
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
