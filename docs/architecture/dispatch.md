# 2 · One millisecond of foreground work

[Atlas](../../ARCHITECTURE.md#architecture-atlas) · [Startup](startup.md) · [Next: IMU](imu.md)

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

[`raw_trap_handler`](../../src/platform/timer.c)
uses [`lab_release`](../../include/deadline.h). If the interrupt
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

[`dispatch`](../../src/main.c) runs callbacks through
[`task_run`](../../src/runtime/scheduler.c).
Allowances detect excessive cost **after** a callback returns. The CPU
cannot preempt a stuck foreground callback through this scheduler.

| Callback | When | Allowance, µs |
| --- | --- | ---: |
| `health` | Every dispatch | 60 |
| `poll` | Every dispatch, including setup | 600 |
| `filter` | Accepted sample only | 100 |
| `supervise` | Every dispatch | 140 |
| `capture` | Periodic report every 500 ticks | 200 |
| `transmit` | Pending report, at most one byte | 120 |

The four mandatory allowances total 900 µs when filtering. They do not
reserve a USB slot. Background selection uses actual elapsed time and
the earlier of tick end and observation expiry. The oldest eligible job
wins, ties in table order. Selection and commitment both require
`remaining > allowance + 120 µs`. With 320 µs left, a periodic snapshot
must wait; a pending transmit could fit. CLI capture needs more than
360 µs. Only one background step can run per dispatch.
