# Flight Core · hardware boundaries

[Documentation](../README.md) · [Board profile](../../libraries/elbear-ace-uno-bsp/docs/hardware.md) · [Pinout](../../libraries/elbear-ace-uno-bsp/docs/pinout.md)

| Interface | Bench status | Source |
| --- | --- | --- |
| Elbear ACE UNO rev. 1.1.0 | MIK32 Amur, 32 MHz nominal clock, external flash | [Startup](../../firmware/flight-core/src/board/elbear_core.h) |
| GY-91 | SPI1 on D11/D12/D13. D4 selects the MPU6500. D8 holds the BMP deselected. Read readiness over SPI without INT. | [Bus setup and D10 NSS handling](../../firmware/shared/elbear_gy91.h) |
| USB diagnostics | USART0, 115200 baud. Profiles select periodic or interactive operation. | [Console](../../firmware/flight-core/console.md) |
| EEPROM | Only the dedicated maintenance image loads and saves Flight Core settings. | [Allocation and recovery](../../firmware/flight-core/configuration.md#storage-and-recovery) |
| Receiver | Disconnected. D7 RX is proposed for F4. | [ELRS / CRSF proposal](receiver-options.md) |
| Actuators | Disconnected. Pin allocation and independent shutdown remain open. | [Qualification plan](../plans/README.md) |

Before changing wiring, check the [target reservations](../../firmware/flight-core/src/targets/elbear.h)
and [MIK32 hardware evidence](../architecture/irq-study.md#hardware-evidence).
The standalone [component tests](../../firmware/component-tests/) use their own images.
