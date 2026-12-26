# Shared firmware headers

[Flight Core](../flight-core/) and [Runtime Lab](../runtime-lab/) both
compile these headers through `-I../shared`. Each project selects its
own entry point. Keep test fixtures in their respective projects.

| Contract | Implementation | Check after changes |
| --- | --- | --- |
| Release timing and elapsed cycles | [Deadline](deadline.h), [cycle counter](mik32_cycles.h) | [Lab timing](../runtime-lab/bench.md) and [dispatch](../flight-core/runtime.md) |
| Elbear SPI1 and sensor transactions | [Harness](elbear_gy91.h), [SPI](mik32_spi.h), [MPU6500](mpu6500.h) | [Acquisition](../runtime-lab/acquisition.md) and [IMU service](../flight-core/README.md#reproduction) |
| Observation validity | [Gate](observation.h) | [Freshness](../runtime-lab/freshness.md) and [supervision](../flight-core/safety.md#verification) |

Build affected profiles in both projects and rerun their host tests.
Timing, wiring or protocol changes require new hardware measurements
before reusing previous conclusions.
