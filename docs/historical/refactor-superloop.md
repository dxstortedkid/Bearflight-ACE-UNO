# Refactor Superloop · historical architecture roadmap

> **Historical plan · through `2d3b17c`.** The proposals and handoff below
> describe the former `refactor/app` workflow. Use [generation history](README.md)
> for maintenance branches. For Flight Core use the
> [architecture map](../../ARCHITECTURE.md) and [current checkpoint](../development/flight-roadmap.md#current-checkpoint).

## Refactor checkpoint

The [Refactor Superloop branch](https://github.com/dxstortedkid/Bearflight-ACE-UNO/tree/refactor-superloop/firmware/main) contains the application refactor. The [v4.6 tag](https://github.com/dxstortedkid/Bearflight-ACE-UNO/tree/v4.6/firmware/main) preserves the flight-tested original. The refactor has a receiver-free bench baseline only.

**Next host task:** inject one through ten rejected gyro updates at different command phases. Compare holding the old rate with freezing I and reseeding D at recovery. Check concurrent RC loss and the tenth-error FSM transition. Keep controller candidates on the host pending MCU timing and independent physical validation.

The [MIK32 execution study](mik32-execution.md) distinguishes the 2 ms deadline, the 86.8 µs receiver byte interval and the age of the last valid measurement. The [closed-loop study](../../firmware/main/rate_control.md) found stronger D transients after missing updates, especially with Feedforward. Both results motivate testing observation validity before tuning gains.

The [research report](research.md) consolidates the bench, replay and synthetic studies. The [derivative study](../../firmware/main/dterm.md) supports retaining both low-pass settings and zero yaw D. It also identified approximately −2.29 µs of integral rounding per axis over each ten-minute replay. Actual motor vibration and dynamic attitude checks remain pending.

The [gyro filter comparison](../../firmware/main/gyro_filters.md) supports keeping the current PT1. The 49.25 Hz Y peak persisted throughout the first recording and did not recur in quiet segments on the second. FFTW3 is a host analysis dependency only.

The [calibration length comparison](../../firmware/main/imu.md#gyro-calibration-window-length) supports keeping 256 samples in the application. Check 512 on more independent starts and 2048 for manual recalibration after settling. Separate gyro sampling from accelerometer and pressure accumulation before changing the count. The [nominal yaw integrator](../../firmware/main/imu.md#fractional-yaw-integration-on-the-host) remains host-only pending an MCU timing check.

The [repeat warm-up](../../firmware/main/imu.md#longer-cool-down-2026-12-24) did not support the proposed temperature correction or an automatic startup delay. `mik32v2-stored` is back on the board with the original [EEPROM profile](../../firmware/main/settings.md). Defer the full six-position UART calibration until the operator is available. Allow about five minutes of settling on this stand, apply in RAM and reset to verify the stored profile. Keep the receiver, ESCs and propulsion battery disconnected.

Retain mode A and the complementary attitude filter. Keep Mahony and vertical estimation isolated from flight control. The [stationary test](../../firmware/main/vertical.md#fixed-height-measurements-2026-12-23) measured 31 cm of apparent descent at rest. Independent pressure or distance measurements and live i-BUS/armed testing are deferred until hardware is available.

### Completed checkpoints

| Commit | What changed | Evidence |
| --- | --- | --- |
| [`4e99e25`](https://github.com/dxstortedkid/Bearflight-ACE-UNO/commit/4e99e25) | Separated startup, scheduling, console and telemetry. One static `App` owns module state. | 32,768 host comparisons against v4.6 with hardware calls stubbed. This comparison predates the FSM changes. |
| [`7d3750a`](https://github.com/dxstortedkid/Bearflight-ACE-UNO/commit/7d3750a) | Recorded the original state transitions and five edge cases. | [Historical FSM review and characterization tests](https://github.com/dxstortedkid/Bearflight-ACE-UNO/tree/7d3750a/firmware/main). |
| [`206e7a8`](https://github.com/dxstortedkid/Bearflight-ACE-UNO/commit/206e7a8) | Introduced seven states, separated bench and flight images and revised receiver freshness handling. | Host regression tests and builds of flight, ESC preview and ESC bench. |
| [`f737f17`](https://github.com/dxstortedkid/Bearflight-ACE-UNO/commit/f737f17) | Split register access, board startup, timing, compiler attributes and Q16.16 arithmetic. Checked pin assignments against the BSP. | Both MPU chip-select configurations built. Default build: 10,436 B RAM, 13,308 B flash. SRAM instruction differences were limited to relocated flash references. |
| `2078d79`, `e62b350` | [Raw IMU capture and Q16.16 Mahony](../../firmware/main/imu.md) | 300,000 warm-up ticks; 5,000 timing ticks with Mahony, 527 µs peak. |
| `7c6b736` | [Host Kalman comparison](../../firmware/main/vertical.md#three-state-kalman-comparison) | 98,302 baseline ticks matched. The second 40 cm ascent measured 24.81 cm with Kalman. |
| `6bd5600` | [PID and mixer split](../../firmware/main/README.md#controller-regression) | 50,000 deterministic host ticks matched. Controller and mixer entry points remained in SRAM. |
| `0b42101`, `951008e` | [EEPROM profile storage](../../firmware/main/settings.md) | 11,284 B RAM, 20,320 B flash. 7,594 disarmed ticks after reconnect, 727 µs peak. |
| `ac99a8c` | [Fractional gyro bias](../../firmware/main/imu.md#fractional-gyro-calibration) | 309,000 raw frames replayed. `mik32v2-stored`: 11,364 B RAM, 20,436 B flash; 29,992 disarmed ticks, 761 µs peak. |
| `d195c20`, `e2ad36b` | [Independent warm-up and yaw replay](../../firmware/main/imu.md#longer-cool-down-2026-12-24) | 300,000 new ticks. The prior fit raised RMS deviation from 3.541 to 5.213 mg. Verified yaw totals on 612,000 frames. |
| `f02423a` | [Yaw integration and calibration timing](../../firmware/main/imu.md#calibration-timing-on-identical-input) | 2,448 snapshots verified. Nominal carry stayed within half an angle code of the 500 Hz integral. Later calibration reduced absolute final yaw in 15/30 and 26/30 windows. |
| `0994267` | [Gyro calibration length](../../firmware/main/imu.md#gyro-calibration-window-length) | 976 host comparisons verified. With 2048 samples the largest settled nominal yaw endpoint fell from 9.111° to 2.974° and from 4.605° to 1.297°. |
| `1052589`, `21cff02` | [Welch spectra and filter replay](../../firmware/main/gyro_filters.md#host-filter-comparison) | 600,000 input frames. PT1 reduced quiet RMS by 30.5–31.9%. PT2 saved another 1.82–2.14% with 0.81 ms more phase delay at 20 Hz. |
| `bfe0f98` | [D-term, integral and mixer replay](../../firmware/main/dterm.md) | 598,000 scored ticks. D filtering reduced quiet derivative RMS by 57.8–58.5% and added 4.77 ms at 20 Hz. An independent model matched 6,000 mixed-axis ticks. |
| `cdb50aa`, `c77cc89` | [Fractional integration and closed-loop rate control](../../firmware/main/rate_control.md) | 1,198,972 axis updates within half a code. 216 synthetic cases at two plant resolutions. Anti-windup improved recovery in the six saturated plants. |
| `8be5fb4` | [Linked MIK32 execution paths](mik32-execution.md) | Stored and i-BUS ELF layouts, SRAM-to-flash calls, stack frame observations and isolated RISC-V integral probes. |

The [receiver-free baseline](../../firmware/main/README.md#timing-profile) at `a637800` preceded GY-91 extraction. The [board retest](../../firmware/main/README.md#board-retest-after-extraction) recorded 15,002 ticks without deadline misses or SPI errors. The test fixture preserves the captured data and expected trace digest.

### Reproduce the checkpoint

From the repository root, export a temporary snapshot so the working branch stays intact. The commands require the [development environment](../development/environment.md) and a host C compiler.

```sh
snapshot=$(mktemp -d)
git archive f737f17 | tar -x -C "$snapshot"
cd "$snapshot/firmware/main"
pio run -e mik32v2
cc -std=c11 -O2 -Wall -Wextra -Werror -Iinclude tests/fsm.c src/fsm.c src/rc.c -o /tmp/bearflight-fsm
/tmp/bearflight-fsm
```

For ongoing work, use `git switch refactor-superloop` in a clean checkout. See the [application guide at the checkpoint](https://github.com/dxstortedkid/Bearflight-ACE-UNO/blob/f737f17/firmware/main/README.md) for build modes, states and telemetry fields.

## Boundaries to preserve

| Area | Owns | Keep outside |
| --- | --- | --- |
| `main.c`, `app.h` | Startup order and static storage | Periodic work and register definitions |
| `flight.c` | Deadlines, input snapshots, ordered calls and profiling | Console formatting and sensor calculations |
| `fsm.c` | Transitions, blockers and fault history | Peripheral reads, printing and LED patterns |
| `ctrl.c`, `mixer.c`, `q16.h` | Numeric operations on explicit inputs | GPIO, serial I/O and mutable global configuration |
| `src/settings/` | Versioned profile, page selection, validation and EEPROM access | Flight loop and implicit writes |
| `src/hal/`, board BSP | Pin mapping, clock setup, counters and register access | Flight policy and sensor interpretation |
| `console.c`, `telemetry.c` | Commands and status reporting | Direct changes to FSM internals and bench motor control |

Keep the vendor SDK unchanged. Use C11, static allocation and explicit units. Preserve separate PlatformIO projects for component testers. The ESC tester selects preview or bench at build time; flight firmware has no runtime bench switch. Keep timing-sensitive code in SRAM and inspect the linked ELF after moving functions.

## Proposed sequence

Work in small commits. Extract existing behavior first, verify it, then make any intentional algorithm change separately.

1. **GY-91 (split complete).** Keep `gy91.h` as the application interface. Repeat the host replay and build both D4 and D8 configurations when changing the driver. Use the [GY-91 tester](../../firmware/component-tests/gy91/) for independent hardware observations.
2. **i-BUS.** Separate UART byte acquisition from frame parsing and channel interpretation. Replay valid, truncated and damaged frames, timestamp wrap and long silence. Keep the application channel mapping distinct from the tester's 14-word display. Compare frame and UART counters with the [i-BUS tester](../../firmware/component-tests/ibus/) under similar console load.
3. **Configuration.** Keep user values in `user_config.h`, derived constants and compile-time checks in `tune_cfg.h`, and physical pin definitions in the board layer. Document units, ranges and incompatible settings. Add build checks for invalid timing divisors and conflicting pin assignments.
4. **Diagnostics.** Distinguish critical-step duration, complete tick duration, missed deadlines and lost telemetry. Record peak values and counter reset semantics. Compare receiver errors before and after diagnostic output changes.
5. **Integration and documentation.** Repeat host checks and board measurements. Update the application guide, state table and [tester findings](../../firmware/component-tests/). Record what was measured, what changed and what remains unverified. Review changes against `refactor-superloop`; publish a release separately.

## Handoff after each stage

Append the commit, build commands, resource usage and host results to the checkpoint table. For hardware runs, record the setup, duration, observed values and unresolved issues. Update **Next task** so another contributor can resume without reconstructing the conversation. Keep deferred tooling in [Future plans](../plans/deferred.md).
