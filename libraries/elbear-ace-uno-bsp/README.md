# Elbear ACE UNO BSP

`elbear-ace-uno-bsp` is the board support package for the **Elbear ACE UNO rev. 1.1.0 (8 MB)**. It lives in the Bearflight repository and has its own [release history](CHANGELOG.md).

**Scope:** a header-only overlay for the official MIK32 SDK. It describes the board without changing the SDK, startup code, clock configuration or interrupt handlers.

## Use in a PlatformIO project

1. Install the [vendor packages](#development-baseline).
2. Copy [`boards/elbear-ace-uno-8mb.json`](boards/elbear-ace-uno-8mb.json) into your project's `boards/` directory and the headers from this library's `include/` into your project's `include/` directory.
3. Use this environment in `platformio.ini`:

```ini
[env:elbear]
platform = mik32 @ 0.6.0
board = elbear-ace-uno-8mb
framework = framework-mik32v2-sdk
platform_packages = framework-mik32v2-sdk @ 0.3.0
build_flags = -std=c11
```

Run `pio run` from the project root. The profile targets external SPIFI flash. USB upload is a separate step; see [Blink](examples/blink/#upload-over-usb). Installing only the library headers does not register a PlatformIO board.

| Header | Purpose |
| --- | --- |
| [`elbear.h`](include/elbear.h) | BSP version and board constants, no HAL dependency |
| [`elbear_clock.h`](include/elbear_clock.h) | Read-only clock source, detection flags, fallback policy and bus divisors |
| [`elbear_pins.h`](include/elbear_pins.h) | Optional GPIO aliases for the vendor HAL: `*_PORT` is a port pointer and `*_PIN` is a bit mask |

See [extension rules](docs/architecture.md) before adding a device or another board.

## Clock diagnostics

```c
#include "elbear_clock.h"

bool external_clock_selected(void)
{
    const elbear_clock_info_t clock = elbear_clock_read();
    return clock.source == ELBEAR_CLOCK_OSC32M && clock.osc32m;
}
```

`source` reports the multiplexer selection. A detection flag alone only indicates that a signal is present. `nominal_hz` is the selected source's SDK frequency before division, not a measured frequency. Divisors start at 1. `automatic_fallback` indicates permission to switch sources, not whether a switch occurred. Read again after clock changes; registers are sampled sequentially.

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
