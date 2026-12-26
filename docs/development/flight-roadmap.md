# Flight Core: first controlled flight

dxstortedkid · GPL-3.0-only · `flight-core`

**Release objective:** build one reproducible firmware image for one Quad X
aircraft. From a cold start, the pilot can arm deliberately, take off,
hold a controlled hover, demonstrate roll, pitch and yaw response,
land and disarm. Repeat the sequence after a separate power-up with
the same image and settings. Record both flights and inspect the results.

## Current checkpoint

[Architecture atlas](../../ARCHITECTURE.md#architecture-atlas) · [IMU validity and units](../architecture/imu.md) · [Results by tested revision](../verification/README.md) · [Design decisions](../decisions/README.md)

| Item | Status |
| --- | --- |
| Active stage | **F1 — calibrated IMU**. No aircraft output is authorized. |
| Latest bench record | `362330a` documents the settings trial on `5220ab7`. Seven build profiles; [Elbear results by firmware revision](../verification/README.md). |
| Next change | In [Flight Core](../../firmware/flight-core/), consume each fresh IMU observation once. Collect gyro bias only while stationary. Test motion rejection, interruption, recovery and signed fractional bias before measuring a stationary run on the board. |
| Missing evidence | No integrated rate loop, attitude control, real RC path, verified output shutdown or flight on this branch. `v4.6` flight evidence belongs to a different image. |
| External dependencies | Operator for accelerometer poses and airframe checks; replacement ELRS receiver and compatible transmitter; known ESC model and protocol, power system, Quad X hardware, signal capture equipment and pilot. Verify availability before each hardware test. |

Update this block and the stage table when results change. Keep one
active stage. For a partially blocked stage, identify the exact missing
check and the next independent task here.

## Scope of the first image

- MIK32 Amur on Elbear ACE UNO rev. 1.1.0, SPI-only GY-91/MPU6500,
  existing interrupt-driven runtime. Start with the measured 1 kHz
  schedule. Account for each missed release; never integrate an old
  sample a second time.
- One pilot mode: **ANGLE**, self-leveling roll and pitch, commanded
  yaw rate and manual throttle. Use the inner rate controller directly
  in tests. A selectable ACRO mode can follow the first flight.
- One external [ELRS receiver using CRSF](../hardware/receiver-options.md), initially
  RX only on D7. D8 remains BMP chip select. Use one Quad X motor order
  and one protocol supported by the actual ESCs. Prefer hardware PWM
  if the selected ESCs and measured service rate support it.
- One explicitly selected flight image. Keep the existing default build
  safe for USB use. Exclude synthetic RC, test faults, keyboard motor
  controls, settings writes and maintenance commands from flight builds.
  Preserve only diagnostics needed to explain a failed check.
- Freeze wiring, sensor axes, units, gains, limits, battery criteria and
  failsafe behavior in the candidate record before powered testing.
  Derive limits from the actual hardware and evidence. Existing bench
  allowances, the ±250 °/s and ±2 g setup, and legacy gains need review
  before flight. Verify sensor range and clipping on the intended apparatus.

## Delivery order

| Stage | Status | Deliverable and required evidence |
| --- | --- | --- |
| F1 | Active | **Calibrated IMU.** Timestamped rates and acceleration in documented body axes and physical units. Correct sensor bias and scale before mounting rotation. Verify stationary startup, motion rejection, stale data and reconfiguration invalidation. Check known orientations and rotation signs on the actual module. Keep arming blocked until required calibration is valid. |
| F2 | Pending | **Rate control to four virtual motors.** Run the real control path with synthetic timestamped commands in a bench-only fixture. Check all axis signs, interval handling, bounded PID, integral reset, saturation feedback, Quad X allocation and output expiry. Verify a controlled disturbance produces restoring torque in a host simulation and the four virtual outputs respond correctly on Elbear. |
| F3 | Pending | **Self-leveling control.** Integrate one six-axis attitude estimator and the outer roll/pitch loop. Test known tilts, center-stick recovery, yaw-rate response, bad observations and loss of estimator validity. Demonstrate the complete IMU → ANGLE → rate → virtual motor path on the board, including invalidation without a new sample. |
| F4 | Pending | **Pilot control.** Connect the same command interface to CRSF. Exercise framing, CRC, queue loss, arrival-time expiry, channel mapping, low throttle and deliberate arm/disarm on the host. On the actual radio and board verify switch directions, startup with ARM high, RF loss including held frames, cable loss and reconnect. Require a new arm sequence after recovery. Keep outputs virtual. |
| F5 | Pending | **Four physical signals and independent shutdown.** Review pin ownership and the actual ESC input specification. First use passive loads and independent signal capture. Verify all four channels, synchronization, disarmed startup, stale command rejection, generation changes, stop time, CPU stall, watchdog and reset. Resolve retained peripheral output explicitly before connecting ESCs. |
| F6 | Pending | **Integrated aircraft candidate.** Freeze a reproducible build and complete the qualification checklist below. With operator approval and propellers removed verify motor identity, order, direction, disarm and link-loss response. Recheck power, vibration, sensor headroom and feedback signs under appropriate controlled conditions. Record the go/no-go decision. |
| F7 | Pending | **Repeatable controlled flight.** After explicit pilot approval, complete the release objective twice. Record aircraft, image, settings, conditions, observations, faults and pilot assessment. Abort on unsafe behavior. Resolve failures and repeat affected qualification checks before another attempt. |

**First useful bench result: F3.** A hand tilt on the real board should
produce the expected restoring changes on four virtual channels. This
can be developed while the receiver is unavailable. The first flight
still requires F4–F6 with the actual equipment.

## Qualification before flight

Complete these checks on the actual candidate, including its enabled
interrupts, receiver traffic and four output channels. Bench timing for
earlier profiles cannot qualify a different binary.

- [ ] Record commit, toolchain, build command, HEX hash, effective settings,
      calibration provenance, component list, wiring and supply limits.
      Verify the flight image excludes test and maintenance paths.
- [ ] Verify cold startup, stationary calibration, IMU range and orientation,
      pilot controls, arm interlocks, battery monitoring and power integrity.
      Confirm the pilot has an independent way to stop the test.
- [ ] Define measured acceptance limits and test duration before each trial.
      Under representative simultaneous load, require no unexplained
      skips, deadline overruns, budget faults, receiver loss or stale
      publications. Record peak finish, stack high-water mark, static SRAM
      and margin. A peak from a finite run is not a worst-case bound.
- [ ] Specify and review the aircraft response to RC loss, invalid attitude,
      stale IMU, low supply, task failure and concurrent faults. Inject
      failures safely on the bench. Measure command expiry and output
      cessation externally. Verify disarm priority and no automatic rearm.
- [ ] Demonstrate safe outputs during boot, stall, brownout, watchdog
      and restart with passive loads. MIK32V2 erratum §12.5.1 permits
      retained peripheral state. Require an effective independent cutoff
      if the hardware can continue issuing commands after core failure.
- [ ] Confirm the actual propulsion installation, motor mapping, propeller
      orientation, safe test site, pilot, abort procedure and explicit
      authorization. A failed or unmeasured safety check blocks flight.

## Rules for changing scope

1. Before coding, identify the open criterion the change will close.
   Implement the smallest complete path through the existing modules.
   Stop improving that subsystem once its evidence is sufficient.
2. Keep host tests, board measurements and pilot observations distinct.
   For each result link the exact revision and reproduction procedure,
   record failures and update the checkpoint. Reopen affected checks
   when hardware, timing, gains or safety behavior change.
3. If blocked by equipment or operator participation, leave the check
   open. Continue with the earliest independent host, replay or virtual
   task, using the same interfaces. Never bypass a physical safety check
   or promote simulated evidence to hardware approval.
4. Reopen a deferred item only on an explicit scope change or a recorded
   blocker. State which criterion failed, the minimum remedy and the
   retest. Do not spend a milestone comparing algorithms or protocols
   once a suitable implementation passes.

**After first flight:** selectable flight modes, alternative boards,
receivers and ESC protocols, telemetry, expanded CLI and storage, GPS,
barometer, magnetometer, altitude or position hold, autonomous modes,
OSD, Blackbox, GUI, advanced filtering and tuning. Keep DShot research
deferred unless required by the selected hardware.

## Evidence and history

Use the [IRQ roadmap](../experiments/irq-roadmap.md) for technical dependencies and
experimental records. Its numbered rows describe studies; they do not
set the delivery order above. Consult the [hardware source index](../architecture/irq-study.md#hardware-evidence)
before peripheral changes. The [earlier application](../historical/refactor-superloop.md)
and [research](../historical/research.md) provide historical evidence. Preserve
the [generation baselines](../../README.md#firmware-generations).
