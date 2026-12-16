# Bearflight application refactor

Development branch for Elbear ACE UNO rev. 1.1.0 (8 MB). The [v4.6 tag](https://github.com/dxstortedkid/Bearflight-ACE-UNO/tree/v4.6/firmware/main) preserves the flight-tested firmware by [@dxstortedkid](https://github.com/dxstortedkid). This refactor has been built and compared on a host, but has not been tested on the board.

## Application structure

| File | Responsibility |
| --- | --- |
| [main.c](src/main.c) | Board startup, module initialization and the single static `App` instance |
| [app.h](src/app.h) | Private application state and interfaces between the files below |
| [flight.c](src/flight.c) | 500 Hz scheduling, emergency stop, sensor and receiver updates, state machine, control and outputs |
| [console.c](src/console.c) | Startup messages, keyboard commands and requests to resynchronize the scheduler after blocking work |
| [telemetry.c](src/telemetry.c) | Periodic status line and receiver polling between groups of fields |

`flight_run` owns the deadline. It services serial input between ticks, then measures `flight_step` separately from the barometer, telemetry and LED work in `background_step`. The timing fields therefore describe the critical step, not the entire period. The boot banner identifies the development build.

See the [FSM review](fsm-review.md) for the v4.6 transition rules, reproduced edge cases and proposed changes awaiting review.

## Verification

Run `pio run -e mik32v2` here using the [development environment](../../docs/development/environment.md). The ELF and HEX are under `.pio/build/mik32v2/`. The custom upload command references a local Elbear uploader bundle that is not included.

Check the ELF symbol table for `flight_run`, `flight_step`, `console_handle` and `telemetry_print` in SRAM (`0x0200…`). Check loop times, overruns and receiver errors on hardware before comparing timing with v4.6. A successful build alone does not establish timing equivalence.

`SHA256SUMS.v4.6` records the original 17 files, not this development tree. To verify the original, run `sha256sum -c SHA256SUMS` from `firmware/main` in a checkout of tag `v4.6`.

See the [v4.6 technical notes in Russian](../../docs/reference/mik32-uav-flight-stack-v4.6/) and [development environment](../../docs/development/environment.md).
