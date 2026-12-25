# Interrupt-driven superloop roadmap

dxstortedkid · GPL-3.0-only · `feature/irq-superloop`

## Scope

Design a bare-metal C11 runtime for Elbear ACE UNO rev. 1.1.0 from the
[hardware and flight stack study](irq-study.md). Start with independent
PlatformIO experiments. Share the board definitions and unmodified vendor SDK.
Keep application code independent of `firmware/main`. No flight image, receiver,
actuator output or storage writes are required for initial timing work.

The foreground owns flight state. Short, non-nested interrupt handlers capture
events. A new sensor observation releases control work. A separate clock
deadline releases health checks even during sensor silence. A delayed loop
accounts for lost work without integrating a repeated observation. Every
foreground step must have a bound, including error handling.

## Design and porting rules

Start each peripheral change with the applicable revision of the Mikron
technical description and MIK32V2 errata. Record register semantics,
reset state, clock domain and limits before selecting an SDK API. Check
the SCR1 specification for core behavior, the component manufacturer's
specification for its interface, and the actual board schematic for pin
routing, power, pull resistors and conflicts. The SDK supplies register
definitions. Resolve discrepancies explicitly in the experiment record.
See the [source index](irq-study.md#hardware-evidence).

Keep the chip driver independent of connector names and sensor types.
Keep the device protocol independent of the SPI instance. A board binding
owns pins, chip selects, clock assumptions and wiring. When the board
changes, review the binding, boot path, memory map and diagnostic port;
repeat target checks even if the MIK32 part number stays the same.
The [first SPI binding](../../firmware/runtime-lab/acquisition.md) follows
this separation. The lab entry point and console still target Elbear.

## Milestones

Advance the board validation column only after a recorded experiment. Host
tests and ELF inspection cannot establish physical timing or reset behavior.

| ID | Deliverable and purpose | Evidence required to close | Software | Board |
| --- | --- | --- | --- | --- |
| 00 | [Source and hardware review](irq-study.md) | Compare two releases per stack; identify chip errata and board conflicts | Reviewed | N/A |
| 01 | [SCR1 trap entry and clock](../../firmware/runtime-lab/) | Check linked entry, stack alignment, saved registers, `mret`, clock source and dividers | ELF checks passed | Serial reset, OSC32M and unit dividers observed |
| 02 | [Absolute timer deadlines and foreground handoff](../../firmware/runtime-lab/bench.md) | Compare 500/1000 Hz, cross low-word wrap, account for skipped periods and late dispatches | Host checks passed | 60 windows matched predictions |
| 03 | [EPIC and GPIO](../../firmware/runtime-lab/epic.md) | Exercise simultaneous sources, clear order, mux shadow, stuck lines and bounded service | Host model and ELF checked | TX isolation passed; D2 and simultaneous requests pending |
| 04 | [Foreground scheduler](../../firmware/runtime-lab/foreground.md) | Test input silence, deferrals, budget enforcement, counter wrap and overload with synthetic work | Six host trials passed | [Load and placement measured](../../firmware/runtime-lab/load.md); admission pending |
| 05 | [Serial transport](../../firmware/runtime-lab/serial.md) and [receiver boundary](receiver-options.md) | Stress USART interrupts at receiver rates, compare DMA, reject stale or corrupt frames | Host timing and frame checks passed; streaming pending | Receiver deferred |
| 06 | [IMU acquisition](../../firmware/runtime-lab/acquisition.md) | Compare bounded SPI and DMA; verify mode faults, completion, timestamp origin and DRDY availability | SPI, MPU and DMA tests passed | [Paired DMA, abort and SRAM contention measured](../../firmware/runtime-lab/dma.md); physical mode faults and DRDY pending |
| 07 | [Sensor validation](../../firmware/runtime-lab/freshness.md) | Inject repeated, missing and late observations; verify freshness and recovery independently of link health | Expiry, replay, wrap and recovery tested | SPI-only virtual updates, simulated silence and timed abort verified; physical disconnect pending |
| 08 | Estimation | Compare delay, noise, precision, memory and runtime using replay and independent references | [Arithmetic and reference traces](../../firmware/runtime-lab/arithmetic.md) checked; filters pending | Q31 SRAM workload passed at 1 kHz; 2 kHz missed deadlines |
| 09 | Control and allocation | Check units, reset, saturation feedback, sample interval and virtual output constraints | Planned | Virtual first |
| 10 | Supervision and reset | Test simultaneous faults, inhibit, reauthorization and retained peripheral state through WDT reset with passive loads | Planned | Pending |
| 11 | Integrated simulation | Run the foreground logic against deterministic events, a simulated plant and recorded inputs | Planned | N/A |
| 12 | Target qualification | Verify service bounds, stack margin, output inhibition and reset with external instrumentation | Planned | Pending |

Safety checks and host tests accompany each milestone. The first target for
integration is an instrumented **virtual output**. Keep motor test controls
exclusively in separately selected bench builds. Any physical output requires
a separate review of boot, reset, expiry and pin ownership.

## Experiment record

**Next host work:** test bounded stream parsing across arbitrary block boundaries,
truncation, corruption, discontinuities and recovery. Confirm that the receiver
cannot renew a command from a stale or partial frame.

**Next bench work:** characterize gyro noise, bandwidth and delay at 1 kHz
polling. Compare filter responses and execution costs with common traces,
including unequal observation intervals, coefficient quantization, small
inputs and saturation. Recheck the [measured budget](../../firmware/runtime-lab/arithmetic.md#budget-under-real-sensor-polling)
before increasing the poll rate or committing to a numeric format.
The present GY-91 harness assumes no access to INT. If a future module
exposes it, independently verify [D2](../../firmware/runtime-lab/acquisition.md#drdy-route-to-verify)
with a known pulse source before connecting DRDY. Keep cold starts separate
from USB serial resets.

For each trial state the question before executing it. Record source revision,
configuration, clock, instrumentation overhead, workload, sample count,
distribution, maxima and losses. Separate observations, explanations and
unverified failure hypotheses. Update this table and the tester README after
each new result. Preserve reproducible commands and keep raw captures local.
