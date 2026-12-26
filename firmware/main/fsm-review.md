# Flight state machine review

> **Refactor Superloop · historical copy.** [Study index](../../docs/historical/README.md) · [Maintained source](https://github.com/dxstortedkid/Bearflight-ACE-UNO/tree/refactor-superloop/firmware/main) · [Current Flight Core](../../ARCHITECTURE.md)

Historical baseline: `v4.6`. The application split at `4e99e25` retained the original FSM, receiver logic and thresholds. See the [current state table and regression tests](README.md#flight-states) for the replacement. Bench operation now uses a separate image.

## v4.6 transitions

The [flight loop](src/flight.c) updates the IMU and receiver before calling the FSM. The controller and ESC driver use the resulting state in the same tick. The default period is 2 ms.

| From | Condition | To |
| --- | --- | --- |
| Startup | IMU recognized / not recognized | `CALIBRATING` / `FAILSAFE` |
| `CALIBRATING` | Calibration pending, including a restarted sampling window | `CALIBRATING` |
| `CALIBRATING` | Calibration completed successfully and no other faults remain | `DISARMED` |
| `CALIBRATING` | Calibration failed or another fault remains | `FAILSAFE` |
| `DISARMED` | IMU unhealthy | `FAILSAFE` |
| `DISARMED` | Active arm request and no prearm blockers | `ARMED` |
| `ARMED` | IMU unhealthy, or RC mode with stale receiver data | `FAILSAFE` |
| `ARMED` | Request released after the checks above | `DISARMED` |
| `ARMED` | Request held and excessive tilt persists for the configured interval | `FAILSAFE` |
| `FAILSAFE` | No request, all fault bits cleared and throttle considered low | `DISARMED` |
| Any | Emergency stop | `FAILSAFE` |
| Any except `ARMED` | Calibration requested with IMU recognized at startup | `CALIBRATING` |

Other inputs leave the state unchanged. A valid RC link during bench operation also forces an exit from bench mode before the normal FSM step. The console tests `!fsm_is_armed()`, which includes calibration and failsafe, and the bench toggle writes `arm_lockout` directly.

With the [current settings](include/user_config.h), RC prearm checks require fresh data, raw throttle at most 1050, roll and pitch within ±15°, each gyro axis within ±15 °/s, a healthy IMU and no switch lockout. Bench mode substitutes the keyboard request and treats throttle as low. The runtime tilt check uses **more than** 65° for 100 consecutive ticks (200 ms nominal). Runtime IMU health requires fewer than 10 consecutive SPI errors. The receiver timeout is 350 ms since the last accepted **serial frame**, not a measurement of the radio link.

## Reproduced on a host

Run from `firmware/main` in a checkout of [review commit 7d3750a](https://github.com/dxstortedkid/Bearflight-ACE-UNO/tree/7d3750a/firmware/main):

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -Iinclude tests/fsm_v46.c src/fsm.c src/rc.c -o /tmp/fsm-v46
/tmp/fsm-v46
```

These are characterization tests, not desired behavior. They supply synthetic inputs to the real FSM and receiver update functions. They do not initialize peripherals, drive outputs or measure board timing. Once behavior changes, run these against the baseline and use separate acceptance tests for the revised policy.

| Scenario | Observed result and cause |
| --- | --- |
| Calibration succeeds, one tick without RC data, then the first valid frame has ARM high | The FSM enters `ARMED` if other checks pass. No link makes the request false, which clears the switch lockout without observing a valid low switch. |
| ARM high while throttle is too high, followed by low throttle with ARM still high | The request is accepted without another switch movement. The check uses a level rather than an edge. |
| E-stop with no link, healthy IMU, last raw throttle low and no other faults | The next step clears E-stop and returns to `DISARMED`. This does not itself arm the system. An absent request doubles as acknowledgement. |
| IMU failure and link timeout on the same armed tick | The FSM enters `FAILSAFE`, but the first matching branch records only `FAULT_IMU`. |
| No new packet for 2³¹ µs (35 min 47.484 s) after a previous valid packet | The signed age becomes negative and `link_ok` becomes true again. The test advances a synthetic timestamp; the short timeout across timer wrap works correctly. |

## Original proposal

Keep the four states and the existing numeric thresholds. Make the following changes independently testable:

1. **Receiver validity:** use unsigned elapsed time and latch expiration until another validated frame arrives. Unsigned subtraction alone cannot distinguish stale data after a full timer wrap. Test both the 350 ms boundary and a full wrap without new data.
2. **Arming:** distinguish `UNKNOWN`, `LOW` and `HIGH` from a valid switch sample. Require an observed low followed by a fresh rising edge after startup, source changes, recovery or a rejected attempt. Missing data and the switch deadband do not count as low. Never arm on the recovery tick.
3. **Fault recovery:** keep E-stop latched until deliberate acknowledgement, distinct from clearing statistics. Require valid source-specific idle inputs and resolved faults before returning to `DISARMED`. Acknowledgement must not start a motor. Recalibration must not erase unrelated faults.
4. **Ownership:** the FSM alone writes its lockout, state and fault fields. Console and receiver provide events. Permit bench entry only from `DISARMED`; a source change cancels pending requests. Treat calibration retry as a separate recovery event.
5. **Diagnostics:** collect simultaneous faults before choosing one transition. Keep active blockers separate from the last fault history. Report invalid states as unknown instead of displaying `DISARMED`.

The implemented version adds `BOOT`, `READY` and `ERROR` to distinguish initialization, readiness and errors from the four baseline states. Serial formatting, LED patterns and sensor acquisition live outside the transition logic.
