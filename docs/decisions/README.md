# Flight Core · engineering decisions

dxstortedkid · GPL-3.0-only · [Architecture](../../ARCHITECTURE.md) · [Evidence](../verification/README.md)

| Decision | Reason and consequence | Revisit when |
| --- | --- | --- |
| [Poll readiness over SPI](../../firmware/flight-core/README.md#operation) | The existing GY-91 harness has no INT connection. Count fresh observations independently of timer ticks. | Measured sample age or loss prevents a calibration or control check. |
| [Run the scheduler and supervisor from SRAM](../../firmware/flight-core/safety.md#elbear-measurements) | In the normal trial the supervisor peak fell from 118 to 13 µs. Copied code consumes SRAM. | Code placement or workload changes. Check ELF, timing and stack margin again. |
| [Isolate EEPROM writes](../../firmware/flight-core/configuration.md#scope-and-ownership) | Programming can span several releases. Only the maintenance build may save; it stops scheduling first. | A different target or storage layout requires a fresh ownership review. |
| [Qualify virtual outputs first](../development/flight-roadmap.md#qualification-before-flight) | A stopped CPU may leave peripherals active. Software permission checks alone cannot prove shutdown. | F5 requires independent capture and passive loads before connecting ESCs. |
| [Target ELRS via CRSF](../development/receiver-options.md) · planned | F4 uses one receiver path. Earlier iBUS work cannot qualify the replacement radio. | Receiver and transmitter are available for real link-loss tests. |

Record a changed decision with its reason and evidence. Keep unresolved
checks in the [flight plan](../development/flight-roadmap.md); use the
[experiment record](../development/irq-roadmap.md#experiment-record) for trial history.
