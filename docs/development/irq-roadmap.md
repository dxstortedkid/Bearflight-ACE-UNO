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

## Milestones

Advance the board validation column only after a recorded experiment. Host
tests and ELF inspection cannot establish physical timing or reset behavior.

| ID | Deliverable and purpose | Evidence required to close | Software | Board |
| --- | --- | --- | --- | --- |
| 00 | [Source and hardware review](irq-study.md) | Compare two releases per stack; identify chip errata and board conflicts | Reviewed | N/A |
| 01 | [SCR1 trap entry and clock](../../firmware/runtime-lab/) | Check linked entry, stack alignment, saved registers, `mret`, clock source and dividers | ELF checks passed | Serial reset, OSC32M and unit dividers observed |
| 02 | [Absolute timer deadlines and foreground handoff](../../firmware/runtime-lab/bench.md) | Compare 500/1000 Hz, cross low-word wrap, account for skipped periods and late dispatches | Host checks passed | 60 windows matched predictions |
| 03 | [EPIC and GPIO](../../firmware/runtime-lab/epic.md) | Exercise simultaneous sources, clear order, mux shadow, stuck lines and bounded service | Host model and ELF checked | TX isolation passed; D2 and simultaneous requests pending |
| 04 | [Foreground scheduler](../../firmware/runtime-lab/foreground.md) | Test input silence, deferrals, budget enforcement, counter wrap and overload with synthetic work | Six host trials passed | Pending |
| 05 | [Serial transport](../../firmware/runtime-lab/serial.md) and [receiver boundary](receiver-options.md) | Stress USART interrupts at receiver rates, compare DMA, reject stale or corrupt frames | Host timing and frame checks passed; streaming pending | Receiver deferred |
| 06 | IMU acquisition | Compare bounded SPI and DMA; verify mode faults, completion, timestamp origin and DRDY availability | Planned | Pending |
| 07 | Sensor validation | Inject repeated, missing and late observations; verify freshness and recovery independently of link health | Planned | Pending |
| 08 | Estimation | Compare delay, noise, precision, memory and runtime using replay and independent references | Planned | Pending |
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

**Next bench work:** verify the D2 route with a known pulse source and
independently count edges. Exercise simultaneous requests and repeat
timing measurements under bounded synthetic load. Keep cold starts
separate from USB serial resets.

For each trial state the question before executing it. Record source revision,
configuration, clock, instrumentation overhead, workload, sample count,
distribution, maxima and losses. Separate observations, explanations and
unverified failure hypotheses. Update this table and the tester README after
each new result. Preserve reproducible commands and keep raw captures local.
