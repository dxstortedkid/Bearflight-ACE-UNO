# Flight Core · one millisecond on Elbear

dxstortedkid · GPL-3.0-only · `flight-core`

[Project](README.md) · [Current checkpoint](docs/development/flight-roadmap.md#current-checkpoint) · [Measurements](docs/verification/README.md) · [Decisions](docs/decisions/README.md)

Flight Core is a USB bench firmware for the MIK32 Amur. A timer releases
work every millisecond. The foreground checks the motion sensor and
supervises each dispatch. You can observe the result over USB. There is
no receiver or motor driver in this path.

## Architecture atlas

| Follow the system | What to look for |
| --- | --- |
| 1. [Power-up to first sample](docs/architecture/startup.md) | Where the SDK hands control to `main`, why SPI waits and when the gyro first becomes valid |
| 2. [One 1 ms dispatch](docs/architecture/dispatch.md) | Timer interrupts, foreground budgets, deferred USB work and a decoded bench report |
| 3. [IMU and fault recovery](docs/architecture/imu.md) | Bytes, timestamps, filter arithmetic, expired observations and latched faults |
| 4. [Memory map](docs/architecture/memory.md) | SPIFI load addresses, SRAM placement, stack limits and EEPROM ownership |
| 5. [Module dependencies](docs/architecture/modules.md) | Writers, readers, interrupt boundaries and retests |

These pages describe the bench implementation at `110a18d`. For future
work see the [design study](docs/architecture/irq-study.md) and
[first-flight criteria](docs/development/flight-roadmap.md#delivery-order).

## Execution order

```mermaid
flowchart TD
    T[SCR1 timer interrupt] --> R[Publish tick]
    R --> S[Foreground admits latest release]
    S --> H[Expire stale observations]
    H --> P[Advance sensor setup or poll SPI]
    P --> Q{Fresh sample accepted?}
    Q -->|Yes| F[Seed or update gyro filter]
    Q -->|No| V[Check faults and virtual permission]
    F --> V
    V --> B[Run eligible USB work within remaining time]
    B --> E[Check progress, budget and finish time]
    E --> W[Wait for a new tick]
```

Read [`main()` and `dispatch()`](firmware/flight-core/src/main.c) together.
The [timer](firmware/flight-core/src/platform/timer.c) supplies time;
the [scheduler](firmware/flight-core/src/runtime/scheduler.c) accounts for
missed releases. The foreground never runs a burst of old sensor jobs to
catch up. The static [task table](firmware/flight-core/src/app.h) separates
mandatory callbacks from snapshot and transmit work.

The [shared header map](firmware/shared/README.md) identifies which
timing and sensor changes also require Runtime Lab checks.

## Follow one reading

```mermaid
flowchart LR
    G[GY-91 / MPU6500] -->|SPI1| M[Status and motion data]
    M --> A[Observation checks]
    A -->|Accepted| I[Gyro and acceleration counts]
    I --> F[Filtered gyro]
    A -->|Validity and age| S[Supervisor]
    F --> D[Diagnostics]
    S --> D
    D --> U[USART0 to USB]
```

1. The [board binding](firmware/shared/elbear_gy91.h) supplies the bus.
   The [MPU protocol](firmware/shared/mpu6500.h) reads readiness over SPI.
   The harness needs no sensor interrupt wire.
2. The [IMU service](firmware/flight-core/src/sensors/imu.c) uses
   [observation state](firmware/shared/observation.h) to track timing.
   An empty poll skips filtering. Expiry clears the sample and filter
   state. A 1 kHz schedule therefore does **not** imply 1,000 new samples/s.
3. The [supervisor](firmware/flight-core/src/safety/supervisor.c) checks
   timing, validity and task progress. A valid sample alone cannot grant
   permission. The [bench boundary](firmware/flight-core/safety.md#watchdog-boundary)
   explains why software checks cannot establish physical shutdown.
4. The default image sends [periodic reports](firmware/flight-core/src/diagnostics/status.h).
   `core-cli` accepts [read-only queries](firmware/flight-core/console.md).
   Only `core-config` loads settings at boot. A confirmed save leaves
   the dispatch loop, writes [EEPROM](firmware/flight-core/configuration.md)
   and requires reset.

## Where the flight design begins

The [delivery plan](docs/development/flight-roadmap.md#delivery-order)
adds calibrated body-frame measurements first. Rate control, virtual
Quad X mixing, self-leveling, radio input and physical outputs are later
steps. [Runtime Lab](firmware/runtime-lab/) measures isolated mechanisms;
the [earlier application](docs/historical/refactor-superloop.md) has a separate
500 Hz control path. Neither is linked into Flight Core as a controller.

## Generated reference

From the repository root, with Doxygen and Graphviz `dot` on `PATH`:

```sh
doxygen Doxyfile
```

Open `build/doxygen/index.html` locally. Use **Files** for include
dependencies and source, then select a function for callers and callees.
The reference selects the `core-config` source paths to include the console
and storage. Fault and load fixtures are excluded. Static graphs can miss
indirect callbacks; use the dispatch diagram for execution order and the
[ELF checks](firmware/flight-core/README.md#reproduction) for linked placement.
Generated files stay outside Git.
