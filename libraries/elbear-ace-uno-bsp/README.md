# Elbear ACE UNO BSP

`elbear-ace-uno-bsp` is the board support package for the **Elbear ACE UNO rev. 1.1.0 (8 MB)**. It lives in the Bearflight repository and has its own [release history](CHANGELOG.md).

**Status:** 0.1.0 in development. Include [`elbear.h`](include/elbear.h) for the BSP version and [board constants](include/elbear_board.h). These definitions do not initialize hardware.

## Board reference

- [Hardware profile](docs/hardware.md) — clock, logic levels, memory capacities and sources.
- [Pinout](docs/pinout.md) — header labels, MCU ports and shared signals.
- [Blink](examples/blink/) — standalone board check using the vendor HAL.
- [Board Info](examples/board-info/) — read the board profile and system clock over USB serial.
- [UART Echo](examples/uart-echo/) — verify two-way serial communication with a byte-for-byte check.

## Development baseline

| Component | Version |
| --- | --- |
| [MIK32 PlatformIO platform](https://gitflic.ru/project/mikron-mik32/platform-mik32) | 0.6.0 |
| [MIK32V2 SDK](https://gitflic.ru/project/mikron-mik32/framework-mik32v2-sdk) | 0.3.0 |

Keep the vendor SDK unmodified. Board-specific code belongs in this library and must build without Bearflight application headers.

## Conventions

- Put public C headers in `include/` and implementations in `src/`. Define shared mutable state in one translation unit.
- Use `elbear_` for public functions and `ELBEAR_` for macros.
- Write concise English Doxygen comments. Document units, return values and error conditions.
- Keep the version in `library.json` and `ELBEAR_BSP_VERSION` in sync. Tag releases as `bsp/vX.Y.Z`.

Maintained by [@dxstortedkid](https://github.com/dxstortedkid) · [GPL-3.0-only](../../LICENSE)
