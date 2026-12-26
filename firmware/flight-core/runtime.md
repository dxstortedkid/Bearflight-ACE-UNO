# Cooperative scheduling on SCR1

> **Flight Core · USB bench.** [Architecture](../../ARCHITECTURE.md) · [Evidence by revision](../../docs/verification/README.md) · [Open checks](../../docs/plans/README.md)

dxstortedkid · GPL-3.0-only · 2026-12-26 · [Flight Core](README.md)

This record covers the scheduler before [system supervision](safety.md)
was added. The supervisor now runs after the conditional filter and
before background admission.

## Objective

Preserve the 1 ms polling deadline during IMU startup, normal acquisition,
sensor silence and recovery. Verify that lack of time postpones telemetry
while the foreground continues to supervise the sensor. The initial
[host model](../runtime-lab/foreground.md) motivated a check against both
the next timer release and sample expiry.

## Execution order

The [timer ISR](src/platform/timer.c) writes one aligned release counter.
The [foreground](src/main.c) owns all task state. One pass consumes the
latest publication and counts any intermediate releases as skipped.
The dispatcher does not replay work on an old sample. There is no RTOS,
heap, interrupt-driven queue or unbounded list of pending jobs.

| Priority | Task | Release | Initial allowance (µs) |
| --- | --- | --- | ---: |
| 1 | Health | Every dispatch, including silence and setup | 60 |
| 2 | IMU poll | Every dispatch; at most one SPI transaction | 600 |
| 3 | Gyro filter | Accepted burst, including a seed after reset or expiry | 100 |
| Background | Status snapshot | Every 500 ticks, absolute phase | 200 |
| Background | UART TX | Pending report, one byte if TXE is set | 120 |

The first three tasks run in fixed order. The poll checks expiry again
after SPI, before accepting a measurement. `checks` counts only the
independently scheduled health calls. This permits testing supervision
even when the IMU yields no new samples. The filter event is consumed
in the same dispatch. Sensor initialization and retry remain incremental.

The [scheduler](src/runtime/scheduler.c) selects at most one background
step from a static table. Eligibility requires:

```text
callback allowance + 120 µs reserve < time until the earlier of tick and expiry
```

Only a waiting or live observation has an expiry deadline. The oldest
eligible job wins, with ties in table order. The clock is checked again
after the scan. Postponement preserves the original due tick. Repeated
requests for a pending event retain its age. A late periodic task runs
once and advances to the first future release in its original phase.
`defer` counts waiting jobs per dispatch; `merge` counts obsolete
periodic releases at execution. A task whose allowance never fits can
remain pending indefinitely.

The reserve covers scheduling overhead, timing resolution and possible
interference. All allowances are experimental. A budget violation is
counted after the callback returns. Cooperative dispatch cannot interrupt
a stalled callback. The time checks require release and pending ages
below half the tick counter range, elapsed durations shorter than a
microsecond counter revolution, and bounded service between dispatches.
The foreground health task cannot detect a stalled CPU by itself.

## Instrumentation

`peak_us` measures elapsed time from the scheduled release to the clock
read before final accounting. Task peaks use the same nominal 1 MHz timer
around each callback, including call overhead and any interruption.
The report sees the current health, poll and filter counters; the current
snapshot and final dispatch cost appear in later reports. Individual
peaks can occur on different ticks.

`load` measures foreground dispatch time in permille of nominal elapsed
periods, truncated to an integer. It includes scheduler work and SPI
polling between dispatch entry and the finish timestamp. It excludes
the idle polling loop, initial ISR and final accounting. The CPU remains
awake. A report at tick 1000 covers ticks 1–500; the first report has
no completed window. A release gap contributes to the denominator.
Use `skip` and `over` alongside load when assessing timing.

## Procedure

Follow the [build and USB bench instructions](README.md#reproduction).
The [host scheduler test](tests/scheduler.c) models competing tasks,
equal deadlines, stale releases, timer wrap, a step longer than its
allowance and 100,000 releases with a known busy-time distribution.
The [sensor test](tests/service.c) checks recovery, expiry, variable
intervals, extreme values and a busy reporter.

For each build, use a serial reset, nominal OSC32M with unit dividers,
the same SPI-only GY-91 harness, 1 kHz MPU and polling, and USART0 TX
at 115200 baud. Record 120 reports for `core` and 20 each for the two
test images. `core-fault` exercises ready-bit suppression, timer wrap
and an interrupted SPI transaction. `core-load` deliberately consumes
slack up to 800 µs after release on ticks 600, 601 and every 500 ticks
thereafter. The wait has a separate cycle bound. At most 200 µs remain,
below the 240 µs required for TX with reserve. Expect two deferrals
between successive reports, 38 by tick 10000. No blocked UART hardware
or receiver is required.

The [capture checker](tests/check.py) rejects missing reports, late or
skipped dispatches, task budget violations, incorrect recovery and
unexpected postponement. It checks final counters at snapshot times;
the outgoing bytes of the final report extend beyond the last snapshot.

## Elbear measurements

Each row covers one serial-reset run on Elbear ACE UNO rev. 1.1.0.
Revision `4c3e343` kept the foreground scheduler in SPIFI. Revision
`17f3334` moved five scheduler functions and the two timer accessors
to SRAM. The timer handler was in SRAM throughout. The original
[continuous firmware](README.md#board-record-before-scheduler-integration)
peaked at 403 µs without per-task timing or admission.

| Scheduler | Image | Checks | Reads | Filter steps | Peak finish (µs) | Deferrals |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| SPIFI | `core` | 60000 | 59757 | 59600 | 583 | 0 |
| SPIFI | `core-fault` | 10000 | 9381 | 9312 | 540 | 0 |
| SPIFI | `core-load` | 10000 | 9757 | 9738 | 844 | 38 |
| SRAM | `core` | 60000 | 59757 | 59523 | 479 | 0 |
| SRAM | `core-fault` | 10000 | 9381 | 9317 | 450 | 0 |
| SRAM | `core-load` | 10000 | 9757 | 9717 | 816 | 38 |

Across the six captures there were no reported skips, deadline overruns,
task budget violations, merged periodic releases or dropped reports.
Both fault runs reported one expiry and one SPI timeout, followed by
successful reconfiguration. Both load runs showed exactly two deferrals
per report interval. The 40 ms silence was simulated in software.
Reconfiguration after a physical power interruption remains untested.

| SRAM image | Health | Poll | Filter | Snapshot | TX |
| --- | ---: | ---: | ---: | ---: | ---: |
| `core` | 16 | 271 | 33 | 112 | 48 |
| `core-fault` | 20 | 298 | 33 | 72 | 48 |
| `core-load` | 17 | 280 | 34 | 71 | 48 |

These are peak callback durations in µs. The SRAM `core` report at
tick 1000 showed 20.9% foreground time including startup. The following
118 completed windows ranged from 36.5% to 36.6% (median 36.6%).
There were 492–500 filter updates between adjacent reports. The first
revision used 250-tick accounting windows and reported every 500 ticks.
That sampled only alternate windows. The final build uses 500 ticks for
both, so load comparisons between the revisions are omitted.

Static SRAM through `_end` increased from 1,624 to 2,120 bytes, including
an increase in copied code from 504 to 996 bytes. ELF text plus initialized
data for `core` changed from 5,856 to 5,904 bytes. Both handlers saved
six registers in a 32-byte frame. The ELF checker verifies the seven
function addresses and handler layout. Stack high-water usage is open.

Retain the SRAM placement. The final `core` peak was 104 µs below the
first scheduler build and 76 µs above the pre-scheduler baseline. Code
layout and accounting cadence also changed. These runs give no isolated
cache miss count or worst-case execution bound. The 521 µs remaining at
the slowest observed normal finish must be rechecked with each added task.
The `imu-1000` diagnostic was restored after each series and passed 6,000
additional transfers each time.

## Capture provenance

Local `2026-12-26-<series>-<image>.log` files, SHA-256. Replay `runtime`
with the checker from `4c3e343` and `sram` with `--runtime` on the current checker.
Replay the restoration records with `../runtime-lab/tests/bench.py`
using `imu-1000` and `--groups 1`.

```text
runtime-core       ade8763ee3ad2ba82199596018213f12a21630869d3f4048f7799c797544ee57
runtime-core-fault 4469a7459b8b2cd5b136524d56e2a22028260d5decbf903a32ff7a010b98e726
runtime-core-load  22ecfb541fc048a864e84afb68de33af48928ed80122811212767134aaa36f1d
runtime-restore    9dbf8826730f26cf222192c3fe955f92a25d9b64f476b6706c7e3404809f29fa
sram-core          2624b86c3f25a0c8fb67bc2571ac4539e5d2c72dbb2ea05a5798596f04669d3f
sram-core-fault    1c697a81fae4c9a9b5b20bce67212bab6a19c6b9c2e42579734cf7c35e405b8a
sram-core-load     54dc135d12c790db762728f83df9dc6a37568e89367608396e5db2cc9602731b
sram-restore       bbb1f0f83ea81d563712a3d890d2ca6853d5304d9cccb73dc54fab05d42542be
```
