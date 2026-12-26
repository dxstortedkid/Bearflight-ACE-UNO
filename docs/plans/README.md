# Flight Core · open risks and retests

[Documentation](../README.md) · [Current checkpoint](../development/flight-roadmap.md#current-checkpoint) · [Deferred ideas](deferred.md)

The [F1–F7 table](../development/flight-roadmap.md#delivery-order) owns
priority and acceptance. Use this register to see which evidence is
missing and what would resolve each risk. Rows can span several stages.

| Stage | Risk and existing evidence | Required retest |
| --- | --- | --- |
| F1 | [SPI readiness](../../firmware/runtime-lab/acquisition.md) can be empty on a scheduled poll. Reusing an old value would bias calibration. | Host: interrupt stationary sampling with motion, duplicates, expiry and reset. Verify signed fractional offsets. Board: measure rest bias and verify known rotations and poses with the operator. |
| F2–F3 | [Older simulations](../../firmware/main/rate_control.md) show transients after gaps. The new controller still needs its own checks. | Inject timing gaps and saturation in the host model. Check restoring signs on four virtual channels on Elbear. |
| F4 | [CRSF receiver](../hardware/receiver-options.md) and transmitter are required. A receiver can keep sending held commands after RF loss. | Test actual radio loss, cable loss, expiration and reconnect. Verify disarm and a fresh arm sequence. |
| F5 | [Retained peripheral state](../../firmware/flight-core/safety.md#watchdog-boundary) can outlive the CPU. Zero software grants only demonstrate bench inhibition. | Review ESC requirements. On passive loads, independently measure startup, stall, reset and cutoff before connecting ESCs. |
| F6 | [Scheduler peaks](../../firmware/flight-core/runtime.md#elbear-measurements) and static SRAM figures omit the integrated candidate's worst observed stack and workload. | Measure stack high-water usage, margins, skips, deadlines and signal timing on the frozen candidate under representative load. |

Add a report link when a risk closes. Reopen it when the relevant wiring,
timing or implementation changes. Use the [qualification checklist](../development/flight-roadmap.md#qualification-before-flight)
for the final go/no-go decision.
