# Bearflight firmware architecture roadmap

## Resume here

The [development branch](https://github.com/dxstortedkid/Bearflight-ACE-UNO/tree/refactor/app/firmware/main) contains the application refactor. The [v4.6 tag](https://github.com/dxstortedkid/Bearflight-ACE-UNO/tree/v4.6/firmware/main) preserves the flight-tested original. The refactor has a receiver-free bench baseline only.

**Next task:** repeat the [MPU-6500 warm-up test](../../firmware/main/imu.md) after a longer cool-down. Compare the temperature and acceleration changes with the original trace before fitting a thermal correction. Use `--attitude` for paired replay of the legacy and current gyro calibration on independent starts. Repeat the six-face UART calibration after settling. The [stored profile](../../firmware/main/settings.md) survived a USB reconnect in `mik32v2-stored`. Keep the receiver, ESCs and propulsion battery disconnected.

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

The [receiver-free baseline](../../firmware/main/README.md#timing-profile) at `a637800` preceded GY-91 extraction. The [board retest](../../firmware/main/README.md#board-retest-after-extraction) recorded 15,002 ticks without deadline misses or SPI errors. The test fixture preserves the captured data and expected trace digest.

### Reproduce the checkpoint

From the repository root, use a separate checkout so the working branch stays intact. The commands require the [development environment](environment.md) and a host C compiler.

```sh
git worktree add --detach ../bearflight-checkpoint f737f17
cd ../bearflight-checkpoint/firmware/main
pio run -e mik32v2
cc -std=c11 -O2 -Wall -Wextra -Werror -Iinclude tests/fsm.c src/fsm.c src/rc.c -o /tmp/bearflight-fsm
/tmp/bearflight-fsm
```

For ongoing work, use `git switch refactor/app` in the original checkout. See the [application guide at the checkpoint](https://github.com/dxstortedkid/Bearflight-ACE-UNO/blob/f737f17/firmware/main/README.md) for build modes, states and telemetry fields.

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
5. **Integration and documentation.** Repeat host checks and board measurements. Update the application guide, state table and [tester findings](../../firmware/component-tests/). Record what was measured, what changed and what remains unverified. Review the branch diff before merging into `main`; publish a release separately.

## Handoff after each stage

Append the commit, build commands, resource usage and host results to the checkpoint table. For hardware runs, record the setup, duration, observed values and unresolved issues. Update **Next task** so another contributor can resume without reconstructing the conversation. Keep deferred tooling in [Future plans](../future-plans.md).
