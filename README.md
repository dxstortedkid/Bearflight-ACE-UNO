<p align="center">
  <img src="docs/assets/BearFlightAceUnoLogo.jpg" width="180" alt="Bearflight ACE UNO">
</p>

<h1 align="center">Bearflight ACE UNO</h1>

<p align="center">
  <img src="https://img.shields.io/badge/MCU-MIK32_Amur-orange" alt="MCU: MIK32 Amur">
  <img src="https://img.shields.io/badge/Architecture-RISC--V-blue" alt="Architecture: RISC-V">
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-GPLv3-green" alt="License: GPLv3"></a>
</p>

UAV firmware for the **Elbear ACE UNO v1.1.0 (8 MB)** development board, powered by the **MIK32 Amur (К1948ВК018)** 32-bit RISC-V microcontroller.

## Flight Core · `feature/irq-superloop`

**F1 · IMU calibration in progress. USB bench only.** The goal is two
controlled Quad X flights after separate power-ups with the same firmware and settings.

| Question | Answer |
| --- | --- |
| What works on Elbear? | [1 kHz scheduling, SPI sensor acquisition, gyro filtering, fault recovery, USB diagnostics and maintenance settings](docs/verification/README.md) |
| What comes next? | [Estimate gyro offset while stationary and reject motion](docs/development/flight-roadmap.md#current-checkpoint). If calibration includes movement, the gyro can report a turn even at rest. |
| Can it fly? | **No.** Receiver and motor outputs are disabled. [Control, shutdown and flight checks](docs/development/flight-roadmap.md#delivery-order) remain open. |

[Architecture and data flow](ARCHITECTURE.md) · [Build profiles](firmware/flight-core/README.md#modules-and-build-variants) · [Engineering decisions](docs/decisions/README.md) · [Documentation index](docs/README.md)

## Explore the project

Follow the [environment setup guide](docs/development/environment.md) to build [Blink](libraries/elbear-ace-uno-bsp/examples/blink/) and check the onboard LED. See [Contributing](CONTRIBUTING.md) for coding and build conventions.

| Section | Contents |
| --- | --- |
| [Flight Core](firmware/flight-core/) | Continuous interrupt-driven firmware under development, USB bench only |
| [Runtime Lab](firmware/runtime-lab/) | Isolated timing, bus and interrupt experiments |
| [Main firmware](firmware/main/) | Earlier application source and its guide |
| [Component tests](firmware/component-tests/) | Standalone test projects, each with its own guide |
| [Elbear ACE UNO BSP](libraries/elbear-ace-uno-bsp/) | PlatformIO board profile and GPIO aliases for the official MIK32 SDK |
| [Tools](tools/) | Companion utilities and usage notes |
| [Documentation](docs/) | Board information, project history and shared references |

## Releases

The [v4.6 source snapshot](https://github.com/dxstortedkid/Bearflight-ACE-UNO/tree/v4.6/firmware/main) preserves the firmware flown by [@dxstortedkid](https://github.com/dxstortedkid) before refactoring.

For a stable version, use [GitHub Releases](https://github.com/dxstortedkid/Bearflight-ACE-UNO/releases). Each release will link to the exact source and documentation for that version. The `main` branch tracks ongoing work.

## License

Bearflight ACE UNO is licensed under the [GNU General Public License, version 3 only](LICENSE) (`GPL-3.0-only`).

Maintained by [@dxstortedkid](https://github.com/dxstortedkid).
