<p align="center">
  <img src="docs/getting-started/BearFlightAceUnoLogo.jpg" width="160" alt="Bearflight ACE UNO">
</p>

<h1 align="center">Bearflight ACE UNO · Flight Core</h1>

<p align="center">
  <img src="https://img.shields.io/badge/MCU-MIK32_Amur-orange" alt="MCU: MIK32 Amur">
  <img src="https://img.shields.io/badge/Architecture-RISC--V-blue" alt="Architecture: RISC-V">
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-GPLv3-green" alt="License: GPLv3"></a>
</p>

Bare-metal C11 firmware for the **Elbear ACE UNO / MIK32 Amur**.
The 1 kHz foreground loop reads a GY-91 over SPI, filters gyro data,
checks sensor health and reports status over USB.

**USB bench only.** Keep the receiver, ESCs and propulsion supply disconnected.
This image has no motor driver or arming path.

## Build

Open this directory in PlatformIO. From the repository root:

```sh
pio run -e core
```

The default image is `.pio/build/core/firmware.hex`.
[Setup and profiles](docs/getting-started/README.md) · [Wiring](docs/hardware/README.md) · [USB commands](docs/modules/console.md)

## Read the code

Start at **[src/main.c](src/main.c)**. Follow the [timer](src/platform/timer.c)
to the [scheduler](src/runtime/scheduler.c), [IMU service](src/sensors/imu.c)
and [safety supervisor](src/safety/supervisor.c).

| I want to… | Open |
| --- | --- |
| Understand a complete dispatch | [Architecture atlas](ARCHITECTURE.md) |
| Find a module or interpret a status field | [Module guide](docs/modules/README.md) |
| Check a change without hardware | [Tests and builds](docs/testing/README.md) |
| Navigate the project | [Documentation](docs/README.md) |

Maintained by [dxstortedkid](https://github.com/dxstortedkid) · [GPL-3.0-only](LICENSE)
