# 2 · One millisecond of foreground work

[Atlas](../../ARCHITECTURE.md#architecture-atlas) · [Startup](startup.md) · [Next: IMU](imu.md)

Flight Core · `110a18d` source · timing examples from `e85138c` on Elbear.
The interrupt publishes **when to run**. The foreground owns **what to run**.

```mermaid
sequenceDiagram
    participant T as SCR1 timer
    participant I as Trap handler
    participant M as Main loop
    participant S as IMU service
    participant V as Supervisor
    participant U as USB work
    T->>I: Compare reached
    I->>I: Advance absolute deadline
    I-->>M: Publish latest tick and return
    M->>M: Count skipped releases
    M->>S: Check age, then poll
    opt New accepted measurement
        M->>S: Seed or step filter once
    end
    M->>V: Evaluate faults and virtual permission
    opt Eligible job fits twice
        M->>U: Capture or transmit one step
    end
    M->>M: Read finish time and account
    M->>V: Close dispatch and latch final faults
```

## Delayed service

[`raw_trap_handler`](../../firmware/flight-core/src/platform/timer.c)
uses [`lab_release`](../../firmware/shared/deadline.h). If the interrupt
arrives early, no tick is published. Otherwise the number due is
`1 + floor((now − next) / 1000)` with times in microseconds. The compare
advances from the previous deadline. The foreground polls `timer_tick()`;
there is no queue of past samples.

**Worked example, not a measurement:** tick 9 was consumed. The next
compare was 10,000 µs but the handler runs at 12,350 µs. It publishes
tick 12 and sets the next compare to 13,000 µs. The foreground counts
two skips, uses 12,000 µs as the target and dispatches once. The gap
raises `FAULT_SKIP`. A delayed foreground can also skip publications
even when the timer handler itself runs on time.

## Where the time goes

[`dispatch`](../../firmware/flight-core/src/main.c) runs callbacks through
[`task_run`](../../firmware/flight-core/src/runtime/scheduler.c).
Allowances detect excessive cost **after** a callback returns. The CPU
cannot preempt a stuck foreground callback through this scheduler.

| Callback | When | Allowance, µs | Recorded peak, µs |
| --- | --- | ---: | ---: |
| `health` | Every dispatch | 60 | 15 |
| `poll` | Every dispatch, including setup | 600 | 272 |
| `filter` | Accepted sample only | 100 | 35 |
| `supervise` | Every dispatch | 140 | 13 |
| `capture` | Periodic report every 500 ticks | 200 | 133 |
| `transmit` | Pending report, at most one byte | 120 | 48 |

Peaks above come from the last normal report below. They may occur on
different ticks. The **513 µs** finish peak includes release latency;
adding callback peaks cannot reconstruct that dispatch.

The four mandatory allowances total 900 µs when filtering. They do not
reserve a USB slot. Background selection uses actual elapsed time and
the earlier of tick end and observation expiry. The oldest eligible job
wins, ties in table order. Selection and commitment both require
`remaining > allowance + 120 µs`. With 320 µs left, a periodic snapshot
must wait; a pending transmit could fit. CLI capture needs more than
360 µs. Only one background step can run per dispatch.

## Read a real report

Selected fields from `2026-12-26-safety-ram-core.log` ([procedure and
hashes](../../firmware/flight-core/safety.md#elbear-measurements)):

```text
tick=500   reads=257   seeds=1 steps=251   checks=500   done=499
tick=60000 reads=59757 seeds=1 steps=59450 checks=60000 done=59999
peak_us=513 load=390 skip=0 over=0 budget=0 rejected=0
state=2 block=14 active=0 latch=0 grants=0
```

- `60000 − 59757 = 243` dispatches did not yield a successful stream
  read. This normal run had setup and no transport faults.
- `59757 − 1 − 59450 = 306` reads had no ready measurement. One seed
  plus 59,450 steps produced 59,451 filter calls. No ready sample was rejected.
- `done` trails `checks` by one because the snapshot precedes
  `safety_finish`. `load=390` is 39.0% over the last completed load
  window. The [scheduler](../../firmware/flight-core/src/runtime/scheduler.h)
  uses 500 ticks and reports per mille.
- `state=2` means inhibited. `block=14` combines missing calibration
  (2), receiver (4) and output authority (8). `grants=0` is expected.

The finish timestamp precedes `schedule_end`, `safety_finish` and the
return to the main loop. The load measurement starts at foreground
admission. Neither metric covers every instruction in the firmware.
See [instrumentation](../../firmware/flight-core/runtime.md#instrumentation)
and [physical shutdown limits](../../firmware/flight-core/safety.md#watchdog-boundary).
