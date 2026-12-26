# Foreground supervision and output inhibition

> **Flight Core · USB bench.** [Architecture](../../ARCHITECTURE.md) · [Evidence by revision](../../docs/verification/README.md) · [Open checks](../../docs/plans/README.md)

dxstortedkid · GPL-3.0-only · 2026-12-26 · [Flight Core](README.md)

## Scope

Verify that loss of a valid observation revokes eligibility and that
restoring sensor service cannot by itself acknowledge a fault. Check
timely progress separately from sensor validity. These USB bench images
have no receiver input, calibrated flight configuration, authorization
source, actuator peripheral setup or command publication. The positive
permission path is exercised only by a host fixture.

The [foreground](src/main.c) evaluates [supervision](src/safety/supervisor.c)
once after polling and any filter event, before spending time on
background work. Initial IMU setup and retry continue independently.
Only the foreground updates the supervisor. A new sensor configuration
does not recreate its state.

## State and masks

| `state` | Meaning |
| ---: | --- |
| 0 | Boot, zero-initialized, no authorization |
| 1 | Checking the IMU, including initial setup and seeding |
| 2 | Inhibited, preflight conditions or switch sequence incomplete |
| 3 | Ready, disarmed, conditions satisfied with arm request low |
| 4 | Armed, eligible for a separate virtual permission check |
| 5 | Fault detected while disarmed; latched |
| 6 | Authorization revoked after an armed fault; latched failsafe |

`block` is a bit mask of unmet prerequisites. Add the values for
simultaneous causes: 1 invalid or stale IMU, 2 missing calibration,
4 unavailable or invalid receiver, 8 output authority disabled, 16
throttle above the arming condition on a valid link. The last condition
is a preflight check. The current bench reports 14 with healthy
observations and 15 while the IMU is unavailable.

| Bit value | Fault source |
| ---: | --- |
| 1 | Observation expired, including an expiry followed by reseeding in the same dispatch |
| 2 | Sensor transport, identity, readback or prolonged silence fault |
| 4 | Nonconsecutive release sequence |
| 8 | Reached or crossed the scheduled 1 ms deadline |
| 16 | Task budget exceeded |
| 32 | Ready observation rejected by the admission gate |
| 64 | Missing or inconsistent mandatory work, evaluation or completion |
| 128 | Loss of a required permission input while armed or in failsafe |

`active` describes current faults. `latch` retains reasons until an
accepted acknowledgement. `hist` retains all observed reasons for this
boot. None are stored in EEPROM. A healthy sensor can resume streaming
with `active=0` and `latch` still set. A late background step can add a
fault at completion after the current snapshot was taken.

The host model requires low throttle and an observed low arm request
before a subsequent high request. Acknowledgement requires a fresh edge
with all conditions satisfied, no current faults and arm low. It returns
the system to inhibited. A separate ready transition and arm request are
required afterwards. No bench command can acknowledge, arm or activate
outputs. Failsafe here means revocation only; vehicle behavior in flight
is outside this test.

`safety_permit` checks the current dispatch, authorization generation,
arm request, preflight inputs, observation age, deadline and fault state.
The generation changes on entry to and exit from armed. Completion closes
the dispatch. A future command producer must preserve the originating
generation and release, and obtain current input validity again immediately
before use. The receiver-valid flag will require independent command age
and integrity checks from the future receiver service.

## Watchdog boundary

The `done` counter advances once per completed dispatch with consistent
mandatory work and no skip, deadline, budget or progress fault. The check
includes health and poll counts, consumption of the accepted sample, and
supervisor execution. Deliberate handling of an IMU fault while inhibited
can still demonstrate progress. A status snapshot precedes completion, so
an uninterrupted run reports `done=tick-1` modulo 2³².

No interrupt services a watchdog. The firmware does not configure or feed
the WDT. The [MIK32 technical description and errata](../../docs/architecture/irq-study.md#hardware-evidence)
(M p. 249, E §12.5.1) specify independent timing and reset of the core
and watchdog itself. Peripheral outputs may persist across reset. Test
reset behavior with passive loads and independent instrumentation before
considering any output enable path. A software progress count alone
cannot detect or stop a stalled core.

## Verification

Use the [build, test and capture commands](README.md#reproduction).
The [host fixture](tests/safety.c) checks all 32 combinations of five
preflight inputs and 256 combinations of publication conditions. It also
exercises tick and time wrap, simultaneous stale data, bus and receiver
loss, a held acknowledgement, stale authorization generations, missing
completion and late work. A separate 100,000-dispatch sequence alternates
synthetic arm and acknowledgement requests while calibration, receiver
and output authority remain absent. The host supplies synthetic inputs only.

On Elbear, require zero grants on every report, including two independent
recovery paths. Expect a stale latch during the 40-tick ready suppression
and a second bit after the timed SPI abort. The scheduler load fixture
must preserve supervision and defer TX twice per report interval.

The supervisor has a provisional allowance of 140 µs for the callback.
`safe` includes input collection, evaluation and a prospective permission
check. The deadline check uses the same finish timestamp as the scheduler
after background service. Final accounting and progress bookkeeping follow
that timestamp. The 1 ms deadline and 3 ms observation age limit are
inherited from the [bench configuration](README.md#operation); neither
establishes a flight safety limit.

For comparison, use the same nominal 32 MHz clock, board, GY-91 harness,
serial reset, 1 kHz polling and report lengths in both placement trials.
Record 120 snapshots for `core` and 20 each for `core-fault` and
`core-load`. Verify event counts and masks at each snapshot, then compare
peak dispatch time, supervisor duration, load after startup and static
SRAM through `_end`. The first report has no completed load window and
the second includes startup. The remaining 118 normal reports describe
steady operation. Each task duration is a cumulative maximum; summing
those maxima cannot reconstruct a single dispatch.

## Elbear measurements

Each row covers one USB bench run. In `1c59404` the supervisor executed
from SPIFI. In `e85138c` its callback and decision functions executed
from SRAM. The scheduler and timer handler remained in SRAM.

| Placement | Image | Checks | Filter steps | Supervisor peak (µs) | Finish peak (µs) | Grants |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| SPIFI | `core` | 60000 | 59578 | 118 | 661 | 0 |
| SPIFI | `core-fault` | 10000 | 9313 | 112 | 615 | 0 |
| SPIFI | `core-load` | 10000 | 9730 | 116 | 823 | 0 |
| SRAM | `core` | 60000 | 59450 | 13 | 513 | 0 |
| SRAM | `core-fault` | 10000 | 9313 | 13 | 496 | 0 |
| SRAM | `core-load` | 10000 | 9716 | 13 | 823 | 0 |

All 320 reports passed the state, progress and scheduling checks. No
skipped dispatches, late finishes, task budget violations or dropped
reports were observed. Both load runs postponed TX 38 times. The final
normal image completed 59,757 bursts, including a seed and 306 empty
polls. Foreground time after startup ranged from 38.9% to 39.1%
(median 39.1%), compared with 53.0–53.2% (median 53.2%) for SPIFI.
The [previous runtime](runtime.md#elbear-measurements) peaked at 479 µs
without supervision. The observed 513 µs includes the extra work and
the longer report. Placement also changes code layout; these results
do not establish worst-case timing.

The fault images showed the following sequence. Both times the sensor
resumed operation while the fault remained latched.

| Tick | IMU valid | State | Block | Active | Latch | History |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1500 | 0 | 5 | 15 | 1 | 1 | 1 |
| 2000 | 1 | 5 | 14 | 0 | 1 | 1 |
| 2500 | 0 | 5 | 15 | 2 | 3 | 3 |
| 3000 | 1 | 5 | 14 | 0 | 3 | 3 |

Retain the SRAM placement. Static SRAM increased from 2,232 to 3,032
bytes, including copied code growing from 996 to 1,804 bytes. Normal
ELF text plus initialized data changed from 7,028 to 7,012 bytes.
Stack high-water usage is unmeasured. The timer handler retained its
32-byte frame and six saved registers. The original `imu-1000` diagnostic
was restored after each series and passed 6,000 further reads each time.

Neither a live receiver nor a physical output was attached to the
permission check. No WDT reset, external fault or flight was exercised.
The observed grant count describes the software decision only.

Local `2026-12-26-<name>.log` records, SHA-256:

```text
safety-core           d6d912f5f9ae7cf68487806a374dda84a35bd70dbe0c1e136abfa859c9d08eb8
safety-core-fault     314eadc80b01288666e60e69eef02a90585267590ce0106dd8305ad89abb6036
safety-core-load      8f09f803adc802a801b737550f75bc2748d678b8e6ecb821a729f0415f3bcc02
safety-restore        3c31a9399dd4e4cd4eac8ddb0c79da4ad48509af8b5363764aa2a27cd085fd13
safety-ram-core       3de36c88cdbe170c1368395d9b30b7aae6f9a20c6d5e657b285b5a6026de86e4
safety-ram-core-fault 902c35a1ff7c240fa143febb1f57451feb655bfceee623cbd3ca08434ace6604
safety-ram-core-load  c1542136058cffbc19637a76ce7b55be01f4a44ecee3e886b4cbef1d42066983
safety-ram-restore    2371dd0396bfd2cbb8761366978eb58cc854eca96772d64bedd751f23fea7874
```
