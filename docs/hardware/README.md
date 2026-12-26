# Flight Core · hardware boundaries

[Documentation](../README.md) · [Board profile](../../lib/elbear-ace-uno-bsp/docs/hardware.md) · [Pinout](../../lib/elbear-ace-uno-bsp/docs/pinout.md)

| Interface | Bench status | Source |
| --- | --- | --- |
| Elbear ACE UNO rev. 1.1.0 | MIK32 Amur, 32 MHz nominal clock, external flash | [Startup](../../src/board/elbear_core.h) |
| GY-91 | SPI1 on D11/D12/D13. D4 selects the MPU6500. D8 holds the BMP deselected. Read readiness over SPI without INT. | [Bus setup and D10 NSS handling](../../include/elbear_gy91.h) |
| USB diagnostics | USART0, 115200 baud. Profiles select periodic or interactive operation. | [Console](../modules/console.md) |
| EEPROM | Only the dedicated maintenance image loads and saves Flight Core settings. | [Allocation and recovery](../modules/configuration.md#storage-and-recovery) |
| Receiver and actuators | Disconnected; no flight authorization. | [Safety](../modules/safety.md) |

Review the [target reservations](../../src/targets/elbear.h) before wiring.
Check the board pinout and MIK32V2 errata, including SPI NSS requirements.
Module references use M for the MIK32 technical description 2.2.3 and E
for the MIK32V2 errata.
