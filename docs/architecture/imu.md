# 3 · One sensor observation and its lifetime

[Atlas](../../ARCHITECTURE.md#architecture-atlas) · [Dispatch](dispatch.md) · [Next: memory](memory.md)

Flight Core · `110a18d` source · SPI-only MPU6500. Three independent
questions govern each dispatch: did the bus transfer succeed, did the
sensor have new data, and can the foreground still use it?

## Decode the 16-byte burst

[`mpu_sample`](../../firmware/shared/mpu6500.h) sends `0xBA` (read
starting at `INT_STATUS`, address `0x3A`). The [Elbear binding](../../firmware/shared/elbear_gy91.h)
asserts D4 for the exchange. Its normal transfer budget is 12,800 CPU
cycles, nominally 400 µs. The separate 600 µs poll allowance covers
the whole callback.

| Frame offset | Handling |
| --- | --- |
| 0 | Address phase; discard the returned byte. |
| 1 | `0` means empty, `1` means ready. Any other bit set is a status error, including `0xff`. |
| 2–7 | Accelerometer X, Y, Z as signed big-endian 16-bit counts. |
| 8–9 | Temperature bytes pass through the bus; the service skips them. |
| 10–15 | Gyro X, Y, Z in the same signed format. |

The register table selects ±2 g and ±250 °/s. The current service
publishes **counts**. Only `core-config` can rotate both XY pairs
according to the selected mounting yaw. Bias correction, scale and
verified body-frame units belong to [F1](../development/flight-roadmap.md#delivery-order).
Never treat `gx` or `fx` as degrees per second.

## Freshness and validity

```mermaid
stateDiagram-v2
    [*] --> WAIT: Identity confirmed
    WAIT --> LIVE: First accepted read seeds
    LIVE --> LIVE: Accepted step updates dt
    WAIT --> EXPIRED: Age reaches 3 ms
    LIVE --> EXPIRED: Age reaches 3 ms
    EXPIRED --> LIVE: Fresh read seeds again
    WAIT --> FAULT: Transport error
    LIVE --> FAULT: Transport error
    EXPIRED --> FAULT: Error or 50 ms silence
    FAULT --> WAIT: Retry and configuration succeed
```

The diagram tracks [`ObservationGate`](../../firmware/shared/observation.h).
The separate [`ImuPhase`](../../firmware/flight-core/src/sensors/imu.h)
tracks bus setup and streaming. Expiry is checked before polling and
again after SPI. `sequence` identifies a job; equal numeric readings
can be fresh. `target` is the scheduled release. `completed` is sampled
after the read, so the exact physical conversion instant remains unknown.

The gate rejects repeated or backwards sequences, offers at or beyond
the 1 ms deadline and impossible completion order. For a live stream,
`dt` is the unsigned difference between accepted completion timestamps
in µs. The service assumes differences within the documented wrap bounds.

| Event | Stored state | Filter action |
| --- | --- | --- |
| First accepted read after setup or expiry | `LIVE`, `dt=0`, `imu_valid=false` | Seed from raw gyro |
| Next accepted read | `LIVE`, positive `dt`, valid | Update once |
| Empty poll before expiry | Previous observation may still be valid | None |
| Expiry | Clear sample, interval and filter history | Wait for a seed |
| Transfer error or 50 ms of silence | Invalidate and enter `IMU_BUS` with a 250 ms retry delay | Reconfigure before reseeding |

`sample_ready` is a one-dispatch event. `imu_valid()` describes the
retained observation. A future calibration consumer must distinguish
these: a valid retained sample cannot advance a fresh-sample counter.

## Filter arithmetic

[`imu_filter`](../../firmware/flight-core/src/sensors/imu.c) keeps six
fractional bits. Each axis uses `x = gyro_count × 64`. On a seed,
`y = x`. Later steps use the following equations; rounding is nearest,
with half steps away from zero:

```text
w = round(256 × dt / (dt + tau))
y = y + round((x − y) × w / 256)
```

At `dt=1000 µs`, default `tau=2000 µs`, `w=85`. For a previous output
of 100 counts and new input of 130 counts the increment is 638 internal
units. The result is `7038 / 64 = 109.96875` counts. [USB reporting](../../firmware/flight-core/src/diagnostics/status.h)
uses integer division toward zero and prints `109`. With maintenance
smoothing disabled (`tau=0`), a positive interval gives `w=256`.

## What survives a fault

The `core-fault` fixture suppresses readiness at ticks 1480–1519 and
shortens the SPI budget at tick 2480. Selected observations from
`2026-12-26-safety-ram-core-fault.log`, revision `e85138c`:

| Tick | Gate | Valid | Seeds | Active / latched fault masks | Meaning |
| ---: | --- | ---: | ---: | --- | --- |
| 1500 | Expired | 0 | 1 | 1 / 1 | Stale data cleared |
| 2000 | Live | 1 | 2 | 0 / 1 | Stream recovered; stale fault retained |
| 2500 | Fault | 0 | 2 | 2 / 3 | SPI timeout, bus retry pending |
| 3000 | Live | 1 | 3 | 0 / 3 | Reconfigured; both faults retained |

All four snapshots show `SAFE_FAULT` and zero grants. The
[supervisor](../../firmware/flight-core/src/safety/supervisor.c)
requires a separate acknowledgement edge with no blocks and no arm
request to clear a latch. The bench provides no such path.
See the [trial](../../firmware/flight-core/safety.md#elbear-measurements)
and [fixture](../../firmware/flight-core/src/main.c).
