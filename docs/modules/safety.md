# Foreground supervision and output inhibition

[Module guide](README.md) · [Architecture](../../ARCHITECTURE.md)

## Scope

Verify that loss of a valid observation revokes eligibility and that
restoring sensor service cannot by itself acknowledge a fault. Check
timely progress separately from sensor validity. These USB bench images
have no receiver input, calibrated flight configuration, authorization
source, actuator peripheral setup or command publication. The positive
permission path is exercised only by a host fixture.

The [foreground](../../src/main.c) evaluates [supervision](../../src/safety/supervisor.c)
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
the WDT. The [MIK32 technical description and errata](../hardware/README.md)
(M p. 249, E §12.5.1) specify independent timing and reset of the core
and watchdog itself. Peripheral outputs may persist across reset. Test
reset behavior with passive loads and independent instrumentation before
considering any output enable path. A software progress count alone
cannot detect or stop a stalled core.
