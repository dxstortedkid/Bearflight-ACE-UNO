<p align="center">
  <img src="docs/assets/BearFlightAceUnoLogo.jpg" width="500" alt="Bearflight ACE UNO">
</p>

<h1 align="center">Bearflight ACE UNO</h1>

<p align="center">
  <img src="https://img.shields.io/badge/MCU-MIK32_Amur-orange" alt="MCU: MIK32 Amur">
  <img src="https://img.shields.io/badge/Architecture-RISC--V-blue" alt="Architecture: RISC-V">
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-GPLv3-green" alt="License: GPLv3"></a>
</p>

UAV firmware for the **Elbear ACE UNO v1.1.0 (8 MB)** development board, powered by the **MIK32 Amur (К1948ВК018)** 32-bit RISC-V microcontroller.

## Explore the project

**[First-flight roadmap and current checkpoint](docs/development/flight-roadmap.md)** — follow this plan for `feature/irq-superloop`. The goal is repeatable pilot-controlled flight on one Quad X aircraft.

**Interrupt-driven development:** [Flight Core](firmware/flight-core/) runs continuous IMU acquisition, gyro filtering, recovery and USB status on the Elbear bench. Its [cooperative scheduler](firmware/flight-core/runtime.md) runs [system supervision](firmware/flight-core/safety.md) on every dispatch. Receiver and actuator outputs remain disabled. See the [superloop roadmap](docs/development/irq-roadmap.md) and [MIK32 design study](docs/development/irq-study.md).

Choose [periodic or interactive diagnostics](firmware/flight-core/README.md#modules-and-build-variants) at build time. The [USB console](firmware/flight-core/console.md) exposes timing, IMU, fault and resource queries in `core-cli`.

The opt-in [`core-config` profile](firmware/flight-core/configuration.md) stages IMU mounting rotation and gyro smoothing settings and verifies confirmed EEPROM saves. Check the Elbear memory allocation before use.

**Earlier application (`refactor/app`):** see the [architecture record](docs/development/architecture.md) and [receiver-free bench results](firmware/main/README.md#timing-profile). The refactored application has passed initial disarmed checks on the board. Flight validation is pending.

**Research:** [Experimental studies and numerical verification](docs/research.md) covers component tests, inertial calibration, sensor fusion, pressure drift, filtering and the rate controller.

**Architecture:** [MIK32 execution and timing](docs/development/mik32-execution.md) traces a control tick through the compiled firmware. The [closed-loop study](firmware/main/rate_control.md) evaluates simulated actuator limits and missing sensor updates.

Follow the [environment setup guide](docs/development/environment.md) to build [Blink](libraries/elbear-ace-uno-bsp/examples/blink/) and check the onboard LED. See [Contributing](CONTRIBUTING.md) for coding and build conventions.

| Section | Contents |
| --- | --- |
| [Flight Core](firmware/flight-core/) | Continuous interrupt-driven firmware under development, USB bench only |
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
