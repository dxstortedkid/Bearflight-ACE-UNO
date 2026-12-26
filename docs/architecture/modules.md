# 5 · Module boundaries and dependencies

[Atlas](../../ARCHITECTURE.md#architecture-atlas) · [Memory](memory.md) · [Build profiles](../getting-started/README.md)

Flight Core · arrows below point from a consumer to the
service it uses. See [one dispatch](dispatch.md) for time order.

```mermaid
flowchart TD
    M[main.c] --> B[Board binding]
    M --> T[Timer]
    M --> S[Scheduler]
    M --> I[IMU service]
    M --> V[Safety supervisor]
    M --> D[Diagnostics]
    B --> H[BSP and MIK32 SDK]
    T --> H
    T --> L[Shared deadlines]
    I --> P[MPU protocol and observation gate]
    I -->|ImuPort callbacks| B
    I -->|ImuPort clock| T
    D -->|CLI only| Q[RX queue]
    T -->|External interrupt| Q
    D -->|Maintenance only| C[Settings session]
    M -->|Maintenance only| R[Record store]
    R -->|Storage callbacks| E[EEPROM driver]
    E --> H
```

## Who can change the data?

| State | Writer | Reader and invariant |
| --- | --- | --- |
| `schedule`, `published` in [timer.c](../../src/platform/timer.c) | Startup sets the origin. Timer ISR advances deadlines and publishes a 32-bit tick. | `main` reads the latest tick. Repeated reads do not release work. |
| [`ConsoleRx`](../../src/platform/console_rx.h) | USART0 ISR writes slots then `head`; foreground consumes slots then advances `tail`. | CLI reads a 64-slot queue. A dropped or erroneous byte marks a gap on the next retained byte. |
| [`Runtime`](../../src/app.h) and `app.schedule` | Main loop and scheduler callbacks | The foreground scheduler owns dispatch accounting. This schedule is distinct from the timer ISR's `LabDeadline`. |
| [`Imu`](../../src/sensors/imu.h) and `sample_ready` | IMU service updates samples; the foreground filter callback clears the event. | Supervision checks progress and validity. Diagnostics can read retained values between updates. |
| [`Safety`](../../src/safety/supervisor.h) | Foreground supervision and final accounting | `safety_permit` checks current dispatch, generation, request, age and faults. The bench only counts hypothetical grants. |
| [`Report`](../../src/diagnostics/status.h) | Snapshot or CLI prepares a reply; TX advances the cursor. | A ready UART accepts at most one byte per TX step. Snapshot time precedes the final transmitted byte. |
| [Pending settings](../../src/config/session.c) | Maintenance CLI stages edits. | A confirmed [store](../../src/storage/store.c) operation runs outside dispatch. Active settings load on boot. |

## Interrupt boundary

The [trap handler](../../src/platform/timer.c) runs
without nested interrupts. Timer service publishes time and leaves SPI
and filtering to the foreground. In CLI builds a machine external interrupt
enters [USART0 service](../../src/platform/uart_irq.h).
It takes at most one byte per entry. The 25th external entry without
intervening timer service masks the source and marks an RX error. Reset
is required to resume RX after that cutoff. An unexpected trap cause
loops indefinitely; this is one reason the [independent shutdown test](../testing/README.md)
remains open.

## Choosing a retest

- **New sensor or bus change:** trace the [shared headers](../../include/)
  into the service. Check identity, timeouts, observation expiry and
  recovery with the [service test](../../tests/service.c).
- **New callback:** check static order, pending work, progress counters
  and timing with [scheduler](../../tests/scheduler.c)
  and [safety](../../tests/safety.c) tests. Remeasure
  the affected profiles before carrying timing results forward.
- **New external interrupt:** the existing handler assumes exclusive
  ownership of USART0 as an external source. Review routing and isolation
  before adding another source. Repeat EPIC routing
  and [USB](../modules/console.md) checks.
- **New storage field:** check layout, target filtering, interrupted writes,
  schema version and [settings tests](../../tests/config.c).

Use the [generated API graphs](../../ARCHITECTURE.md#generated-reference)
for direct calls and includes. The [composition root](../../src/main.c)
shows which callbacks the selected profile actually installs.
