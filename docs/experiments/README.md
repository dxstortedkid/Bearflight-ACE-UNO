# Experiments by engineering question

[Documentation](../README.md) · [Technical milestones](irq-roadmap.md#milestones) · [Trial history](irq-roadmap.md#experiment-record)

Runtime Lab uses separate test images. For measurements of the integrated
firmware, use [Flight Core evidence by revision](../verification/README.md).

| Question | Report | How to interpret it |
| --- | --- | --- |
| Did the interrupt or the foreground run late? | [Timer and dispatch](../../firmware/runtime-lab/bench.md) · [Load and placement](../../firmware/runtime-lab/load.md) | Compare interrupt count, dispatch count and elapsed time separately. |
| Is a new measurement available at every poll? | [SPI acquisition](../../firmware/runtime-lab/acquisition.md) · [Observation freshness](../../firmware/runtime-lab/freshness.md) | Compare transfers with ready samples before choosing a control interval. |
| What does bus offload cost? | [Paired DMA](../../firmware/runtime-lab/dma.md) | Check contention, recovery and CPU time under the measured load. |
| What happens during overload or input silence? | [Foreground](../../firmware/runtime-lab/foreground.md) · [Arithmetic](../../firmware/runtime-lab/arithmetic.md) | Check deadlines and input validity independently. |
| Can UART service lose data? | [Serial reception](../../firmware/runtime-lab/serial.md) · [EPIC isolation](../../firmware/runtime-lab/epic.md) | Host parsing cannot establish peripheral service timing. |
| Which component interfaces were exercised? | [GY-91, iBUS and DShot](../../firmware/component-tests/) | Earlier tests cover specific equipment and profiles. |
| What did the earlier controller studies show? | [Refactor Superloop studies](../historical/README.md) | Compare assumptions before transferring a result to Flight Core. |

Use the [lab guide](../../firmware/runtime-lab/README.md) for setup.
Read the individual report before replaying or capturing a run.
