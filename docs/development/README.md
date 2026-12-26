# Development

[src/main.c](../../src/main.c) selects statically allocated services.
Start with the [module boundaries](../architecture/modules.md) to find
the writer of each field. Keep interrupt work bounded and check deadlines
using the existing wrap-safe helpers.

| Directory | Responsibility |
| --- | --- |
| [src](../../src/) | Application, platform and service implementations |
| [include](../../include/) | Timing, SPI, MPU6500 and observation contracts |
| [lib](../../lib/) | Board support and examples |
| [tests](../../tests/) | C fixtures run on the host |
| [tools](../../tools/) | Build, documentation and ELF checks |

Use the [test guide](../testing/README.md) before submitting changes.
