# Cooperative scheduling on SCR1

[Module guide](README.md) · [Architecture](../../ARCHITECTURE.md)

## Execution order

The [timer ISR](../../src/platform/timer.c) writes one aligned release counter.
The [foreground](../../src/main.c) owns all task state. One pass consumes the
latest publication and counts any intermediate releases as skipped.
The dispatcher does not replay work on an old sample. There is no RTOS,
heap or unbounded list of pending jobs.

| Priority | Task | Release | Initial allowance (µs) |
| --- | --- | --- | ---: |
| 1 | Health | Every dispatch, including silence and setup | 60 |
| 2 | IMU poll | Every dispatch; at most one SPI transaction | 600 |
| 3 | Gyro filter | Accepted burst, including a seed after reset or expiry | 100 |
| 4 | Supervision | Every dispatch | 140 |
| Background | Status snapshot | Every 500 ticks, absolute phase | 200 |
| Background | UART TX | Pending report, one byte if TXE is set | 120 |

The four mandatory tasks run in fixed order. The poll checks expiry again
after SPI, before accepting a measurement. `checks` counts health calls. This permits testing supervision
even when the IMU yields no new samples. The filter event is consumed
in the same dispatch. Sensor initialization and retry remain incremental.

The [scheduler](../../src/runtime/scheduler.c) selects at most one background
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
