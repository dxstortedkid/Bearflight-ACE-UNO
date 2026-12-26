# Elbear ACE UNO BSP changelog

## Unreleased

- Added read-only clock diagnostics in `elbear_clock.h` and verified the expanded Board Info report on hardware.

- Added the project-local `elbear-ace-uno-8mb` PlatformIO profile and optional GPIO aliases.
- Documented device integration, shared resources and standalone example conventions.
- Added UART Echo with a host-side byte comparison test.
- Verified the standalone Blink and Board Info examples on Elbear ACE UNO rev. 1.1.0.

- Added the PlatformIO library manifest and public version header.
- Documented the 8 MiB board profile and pinout, including shared analog inputs.
- Exposed board identity, nominal clock, logic level and memory sizes through `elbear.h`.
