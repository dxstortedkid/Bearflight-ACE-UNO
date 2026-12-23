# Bearflight application refactor

Development branch for Elbear ACE UNO rev. 1.1.0 (8 MB). The [v4.6 tag](https://github.com/dxstortedkid/Bearflight-ACE-UNO/tree/v4.6/firmware/main) preserves the flight-tested firmware by [@dxstortedkid](https://github.com/dxstortedkid). This refactor has been built and compared on a host, but has not been tested on the board.

## Select an image before startup

Run one command from `firmware/main`. Each image has its own entry point or compile-time output setting. Reset starts the installed image; switching images requires reflashing.

| Image | Build command | Boot message |
| --- | --- | --- |
| Receiver-free diagnostics (default) | `pio run` | `[BOOT] Bearflight RC OFF` |
| Flight with i-BUS on D7 | `pio run -e mik32v2-ibus` | `[BOOT] Bearflight FLIGHT` |
| ESC preview (no motor outputs) | `pio run -d ../component-tests/esc-dshot -e preview` | `[BOOT] Bearflight ESC PREVIEW` |
| ESC bench | `pio run -d ../component-tests/esc-dshot -e bench` | `[BOOT] Bearflight ESC BENCH` |

`mik32v2` links [rc_stub.c](src/rc_stub.c) instead of the USART1 driver. Leave the receiver disconnected. The stub leaves D7 untouched, ignores incoming bytes, reports `RC=OFF` and never provides a valid link. After successful calibration the FSM stays `DISARMED` with the RC prearm blocker. No synthetic switch inputs or failsafe bypass are provided. E-stop recovery requires a valid link, so restart after a stop in this build. **Keep ESCs disconnected:** the application still initializes their outputs and can send STOP and configured direction commands.

`mik32v2-ibus` links [rc.c](src/rc.c). Only this image distinguishes a missing stream (`RC=NO`) from a valid stream (`RC=OK`). Check replacement hardware with the [i-BUS tester](../component-tests/ibus/) before resuming receiver tests.

The [ESC tester](../component-tests/esc-dshot/) owns keyboard motor tests. It provides bounded single-channel pulses and beacon commands. Legacy direct multi-motor throttle, bench PID operation, live protocol switching and direction overrides are not available. The flight image has no keyboard arming or bench-mode switch.

## Application structure

| File | Responsibility |
| --- | --- |
| [main.c](src/main.c) | Startup sequence, module initialization and the single static `App` instance |
| [app.h](src/app.h) | Private application state and interfaces between the files below |
| [flight.c](src/flight.c) | 500 Hz scheduling, emergency stop, sensor and receiver updates, state machine, control and outputs |
| [console.c](src/console.c) | Startup messages, diagnostics, calibration and E-stop acknowledgement requests |
| [fsm.c](src/fsm.c) | State transitions and fault handling from an input snapshot without driver calls |
| [telemetry.c](src/telemetry.c) | Periodic status line and receiver polling between groups of fields |

`flight_run` owns the deadline. It services serial input between ticks, then measures `flight_step` separately from the barometer, telemetry and LED work in `background_step`. The timing fields therefore describe the critical step, not the entire period. The boot banner identifies the development build.

## Hardware boundary

Build the flight application from the monorepo. PlatformIO includes the [Elbear BSP](../../libraries/elbear-ace-uno-bsp/) directly. The flight drivers still use direct register access. Board startup uses the BSP's nominal clock frequency and checks pin assignments at compile time.

| File | Responsibility |
| --- | --- |
| [board.c](src/hal/board.c) and [board.h](src/hal/board.h) | Clock selection, timer and LED setup, baud dividers and LED writes |
| [board_pins.h](src/hal/board_pins.h) | GPIO bit indices, ESC mask and D4/D8 chip-select routing |
| [mik32_regs.h](src/hal/mik32_regs.h) | Private MIK32 register addresses, bit masks and peripheral layouts |
| [timebase.h](src/hal/timebase.h) | Inline microsecond timer and cycle counter reads, startup delays |
| [compiler.h](include/compiler.h) | Inlining and target-specific SRAM placement |
| [q16.h](include/q16.h) | Hardware-independent Q16.16 arithmetic |

Public headers do not include the register map or SDK. Keep hardware access in `src/hal` and device drivers. Use unsigned differences for elapsed time: both `time_us()` and `cpu_cycles()` wrap at 32 bits.

## Flight states

| State | Meaning and exit condition |
| --- | --- |
| `BOOT` | Initialize hardware. A recognized IMU starts calibration, otherwise enter `ERROR`. |
| `CALIBRATING` (`CALIB`) | Wait for a complete calibration. Success returns to `DISARMED` or `FAILSAFE` if another fault remains. Failure enters `ERROR`. |
| `DISARMED` | Outputs stopped. All prearm checks must pass with a fresh, low ARM switch to enter `READY`. |
| `READY` | Outputs still stopped. Only a subsequent high switch with all checks passing enters `ARMED`. A blocker or ambiguous switch cancels readiness. |
| `ARMED` | RC control. A low switch disarms. IMU failure, RC timeout or sustained excessive tilt enters `FAILSAFE`. |
| `FAILSAFE` | Outputs stopped. Recovery requires fresh RC, ARM low and all prearm checks passing. E-stop additionally requires explicit acknowledgement. Recovery always returns to `DISARMED`. |
| `ERROR` | Missing IMU, failed/interrupted calibration or invalid state. Retry calibration only if the IMU was detected and the state is valid. Otherwise fix the cause and restart. |

`Space` requests an immediate stop. `k` acknowledges a latched E-stop on the next FSM tick only; a premature request is discarded. If calibration was interrupted, first retry with `c`. `r` resets counters only. `z` resets yaw and altitude in `DISARMED` or `READY`. `?` displays help when not armed.

`PRE` reports prearm blockers, `FLT` the current fault episode and `LAST` the most recent fault mask, retained after recovery. RC validity measures serial frame freshness, not transmitter connectivity. The [v4.6 FSM review](fsm-review.md) records the issues behind these changes.

## Verification

The [development environment](../../docs/development/environment.md) produces the ELF and HEX under `.pio/build/<environment>/`. The custom upload command references a local Elbear uploader bundle that is not included.

Run the host regression checks from this directory:

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -Iinclude tests/rc_stub.c src/fsm.c src/rc_stub.c -o /tmp/bearflight-stub
/tmp/bearflight-stub
cc -std=c11 -O2 -Wall -Wextra -Werror -Iinclude tests/fsm.c src/fsm.c src/rc.c -o /tmp/bearflight-fsm
/tmp/bearflight-fsm
```

The tests cover startup, rejected requests, recovery, simultaneous faults, calibration retry, tilt delay and stale RC data across timer wrap. They use synthetic inputs without initializing hardware.

Check the ELF symbol table for `flight_run`, `flight_step`, `console_handle` and `telemetry_print` in SRAM (`0x0200…`). Check loop times, overruns and receiver errors on hardware before comparing timing with v4.6. A successful build alone does not establish timing equivalence.

`SHA256SUMS.v4.6` records the original 17 files, not this development tree. To verify the original, run `sha256sum -c SHA256SUMS` from `firmware/main` in a checkout of tag `v4.6`.

See the [v4.6 technical notes in Russian](../../docs/reference/mik32-uav-flight-stack-v4.6/) and [development environment](../../docs/development/environment.md).
