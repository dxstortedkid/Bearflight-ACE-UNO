# 1 · Power-up to first sample

[Atlas](../../ARCHITECTURE.md#architecture-atlas) · Flight Core · `core` ELF at `110a18d` · [Next: one dispatch](dispatch.md)

**The first timer tick does not produce a measurement.** The application
starts supervision while the MPU6500 is still waiting for its first probe.
The sensor then configures one transaction at a time.

```mermaid
flowchart TD
    P[Power or reset] --> B[Board boot path]
    B --> A[SPIFI image entry: _start]
    A --> C[Set stack and globals, copy data, zero BSS]
    C --> V[Install trap address, copy RAM code]
    V --> M[Initialize C runtime and call main]
    M --> Q{Expected clock and divisors?}
    Q -->|No| X[Return from main; SDK waits]
    Q -->|Yes| U[Configure USART0 and SPI1]
    U --> O[Load settings only in core-config]
    O --> T[Start SCR1 timer and enable interrupts]
    T --> F[Dispatch on published ticks]
    F --> I[Probe, configure, confirm, stream]
```

## What executes before `main`

The linked application starts at `0x80000000`. Board boot selection,
loader activity and time from power to this address are outside this ELF.
The [hardware references](irq-study.md#hardware-evidence) describe the
target. No reset-to-entry or power-to-first-sample time was measured here.

| `core` address | What the disassembly shows |
| --- | --- |
| `0x80000000` | SDK `_start` runs a delay loop, then initializes `sp` to `0x02004000` and `gp` to `0x02000ef0`. Loop iterations alone cannot establish wall time. |
| `0x8000001c` | Copy initialized data from flash into SRAM, then clear the small and regular BSS. This supplies the task table and zero-initialized counters. |
| `0x8000006a` | Write `mtvec = 0x020000c0`. The trap destination is selected before its contents are copied. |
| `0x800007b0` | `SmallSystemInit` copies 1,804 bytes of `.ram_text` from flash, including the trap entry. |
| `0x800007da` | `SystemInit` returns immediately in this image. Startup then calls `__libc_init_array` and `main`. |
| `0x80000d26` | Application entry. If `main` returns, the SDK calls `__libc_fini_array` and loops around `wfi`. |

See the [ELF inspection commands](memory.md#reproduce-the-map). For SDK
0.3.0 the relevant installed sources are `shared/runtime/crt0.S` and
`shared/ldscripts/spifi.ld` under `framework-mik32v2-sdk`.

## Board handoff

1. [`board_init`](../../firmware/flight-core/src/board/elbear_core.h)
   masks machine interrupts and checks OSC32M, nominal 32 MHz and unit
   AHB/APB divisors. Failure returns `1` from `main` before USB setup;
   this path cannot print a diagnosis. The check reads clock configuration.
2. USART0 transmits at nominal 115200 baud. CLI builds also enable RX.
   The [GY-91 binding](../../firmware/shared/elbear_gy91.h) initializes
   SPI1 and deselects both devices. See [wiring](../hardware/README.md).
3. Only `core-config` calls `store_load` before timer start. The
   [application](../../firmware/flight-core/src/main.c) sets `imu.phase`
   to `IMU_PROBE` and the due time to `origin + 120000` µs.
4. [`timer_start`](../../firmware/flight-core/src/platform/timer.c) sets
   the divider to 31, giving a nominal 1 MHz timer. The first compare is
   `origin + 1000` µs. It enables timer interrupts and, for CLI builds,
   the external interrupt source, then global machine interrupts.
   Normal origin is zero. Fault fixtures start 2,000,000 µs before
   low-word wrap to exercise that boundary.

## Sensor startup on the running schedule

| Phase in [`setup`](../../firmware/flight-core/src/sensors/imu.c) | Operation | Earliest next operation |
| --- | --- | --- |
| `PROBE` | At or after 120 ms of timer time, read `WHO_AM_I`; require `0x70`. | Next dispatch |
| `SPI` | Write `0x10` to `USER_CTRL`. | At least 1 ms after completion |
| `WRITE` / `VERIFY` | Write and read back ten [register pairs](../../firmware/shared/mpu6500.h) individually. | Wait at least 50 ms after the first write; other operations occupy separate dispatches. |
| `CONFIRM` | At least 50 ms after the final verification, check identity again. Reset observation history. | Next dispatch |
| `STREAM` | Poll readiness and motion data in one burst. | First accepted sample seeds the filter. The next accepted step supplies a nonzero interval. |

The waits are deadlines checked on later dispatches. Summing them misses
transaction time and tick alignment. In the [recorded run](dispatch.md#read-a-real-report),
257 successful streaming reads had occurred by tick 500. That count alone
cannot timestamp the first conversion.
