# Fractional integration and closed-loop rate control

> **Refactor Superloop · historical copy.** [Study index](../../docs/historical/README.md) · [Maintained source](https://github.com/dxstortedkid/Bearflight-ACE-UNO/tree/refactor-superloop/firmware/main) · [Current Flight Core](../../ARCHITECTURE.md)

dxstortedkid · 2026-12-25 · GPL-3.0-only

## Abstract

Two recorded gyro sequences were used to verify a fractional rate integrator. A separate software-in-the-loop (SIL) study compared six controller variants in nine hypothetical rotational plants. The integrator reproduced the nominal cumulative input within half a Q16.16 code. Under a two-axis external load, conditional integration reduced recovery error in the six plants that saturated. Feedforward reduced tracking error in both command tests across the grid. Suppressing integral growth during rapid commands increased recovery error after reversal. Nine omitted gyro updates increased the peak derivative by up to 36.9% with the application controller. The results characterize software under stated assumptions; the airframe parameters have not been identified.

## Rationale

The [previous replay](dterm.md) held the gyro sequence fixed. That design isolates numerical differences between controllers. In flight, torque changes subsequent measurements. A smaller output or quieter derivative can coexist with poor response to a command. Closing the simulated loop permits separate tests of tracking, recovery and saturation. Five questions guide the study:

1. **Fractional accumulation.** Can small errors integrate with equal fidelity in both directions, including after a clamp or reset?
2. **Anti-windup.** When two axes compete for the same motor range, can the integrator recognize the unavailable part of a command? A per-axis integral clamp alone contains no information about mixer allocation.
3. **Feedforward.** Can the controller respond to a changing target before a large rate error develops? The application derivative responds only to measured rate.
4. **I-Term Relax.** Can transient command error be prevented from creating a persistent integral without delaying recovery?
5. **Observation age.** What happens when the scheduler runs on time but the measured rate stops updating? This question followed the [MIK32 execution study](../../docs/historical/mik32-execution.md).

## 1. Numerical verification with measured inputs

### Method

For integer Q16.16 error `e[n]` and nominal 500 Hz, the roll and pitch gain of 0.35 gives an increment of `7 e[n]/10000` codes. Yaw uses `5 e[n]/10000`. The [candidate](tools/integral.h) stores an integer output `I` and signed remainder `r`. The exact recurrence, in units of one ten-thousandth of a command code, is:

```text
S[n] = clamp(10000 I[n−1] + r[n−1] + k e[n], ±10000 × 200 × 65536)
I[n] = round_to_nearest_even(S[n] / 10000)
r[n] = S[n] − 10000 I[n]
```

Only `k e[n] + r[n−1]` needs division. For an input and startup bias at opposite sensor rails, `|e| ≤ 65535 × 3996 + 200 × 65536`. The maximum numerator magnitude is 1,924,900,420, within signed 32-bit range. The PT1 remains between its previous state and the current input. The candidate assumes the current rate limits and gains. Its compile-time checks require a new derivation if these change. A remainder pointing beyond a clamp is discarded. An inward fraction is retained. The inactive path clears both fields.

The [two BFI1 records](../../docs/historical/research.md#recording-register) were replayed under the same ACRO conditions as the [earlier analysis](dterm.md#exploratory-analysis-of-integral-rounding). The first 256 frames determine bias. The first subsequent tick establishes the derivative reference. The remaining 299,743 active increments per file include all flagged seconds. A separate Python integer calculation checks the exact nominal sum after every roll and pitch update.

### Results

Final command contributions in µs. The nominal column uses the filtered measurements with exact decimal gain and time step.

| Recording | Axis | Application | Nominal | Fractional candidate |
| --- | --- | ---: | ---: | ---: |
| Dec 23 | Roll | −16.59177 | −14.311373 | −14.31137085 |
| Dec 23 | Pitch | +1.53888 | +3.832396 | +3.83239746 |
| Dec 24 | Roll | −25.74881 | −23.466345 | −23.46633911 |
| Dec 24 | Pitch | −1.02078 | +1.268636 | +1.26863098 |

Across 1,198,972 axis updates the largest discrepancy was 0.0000076294 µs, half a command code. The candidate removes cumulative rounding and the approximation of the gain and time step. The remaining roll integral reflects the supplied rate sequence. No correction for temperature, gyro bias or sample timing follows from this arithmetic result.

The [wide-integer test](tests/integral.c) independently clamps the exact sum. It includes one million mixed errors across the two gains, sub-code inputs, ties, zeros, both rails and recovery. The [target object comparison](../../docs/historical/mik32-execution.md#cost-of-fractional-integration) found 136 bytes versus 66 bytes for the isolated application calculation. Hardware cycle cost is unknown.

## 2. Closed-loop experimental design

### Controller

The [trial code](tools/rate_trial.h) calls the production `ctrl_step_500hz` and `ctrl_mix_quadx`. It uses the actual throttle slew and D state, checks the reconstructed application outputs on every active tick and checks all four integer commands in mode 0. Each variant evolves its own plant. No console, ESC output, radio, attitude loop or flight-state transition is invoked. The input is an ACRO target with throttle request 1500 µs.

| Mode | Calculation |
| ---: | --- |
| 0 | Application PID |
| 1 | Nominal fractional I; reference for incremental comparisons |
| 3 | Mode 1 plus mixer-aware anti-windup |
| 5 | Mode 1 plus Feedforward |
| 9 | Mode 1 plus I-Term Relax |
| 15 | Mode 1 plus all three changes |

**Conditional integration.** Compute provisional outputs, limit each axis, and run the actual mixer. For the configured sign matrix `M` with four rows and three columns, `MᵀM = 4 Id` and `Mᵀ1 = 0`. Therefore `u_alloc = Mᵀ motor / 4` recovers the differential command after allocation, independent of collective shift. If `u_requested − u_alloc` exceeds 1 µs in magnitude and has the sign of the current error, restore that axis's previous integral and remainder. Apply one further mix if needed. The 1 µs threshold exceeds differential quantization error. This rule addresses both axis limits and shared mixer clipping. It cannot observe motor lag, thrust loss or battery voltage.

**Target changes.** For each tick, `Δs = trunc((target − s)/10)` in fixed-point codes and `s ← s + Δs`. On roll and pitch, Feedforward adds `5 Δs`, equivalent to a trial derivative coefficient of 0.010 at 500 Hz after smoothing. Relax holds I if `|target − s| > 15 °/s` and the error reinforces the displayed integral or the integral is zero. Opposing errors can unwind it. Both choices are experimental. Yaw retains zero D without either target modification.

### Plant, sampling and interventions

The [rotational model](tools/rate_sil.c) contains four independent first-order motor states in command units and three body rates. Motor command `c` is held for each 2 ms controller tick. For plant step `h`, update `m ← m + (1 − exp(−h/τ))(c − m)`. Use the updated motor states and fixed Quad-X signs to obtain `(R,P,Y)` in µs. With `(x,y,z)` in °/s and `w = πz/180`:

```text
dx/dt = G (R − L) − 1.5 x − y w
dy/dt = G (P − L) − 1.5 y + x w
dz/dt = G Y / 2 − 1.5 z
```

The coupling assumes `Ixx = Iyy`, `Izz = 2 Ixx`. Forward Euler updates the three rates using their previous values. The trial grid crosses `G = 6, 12, 24 (°/s²)/µs` with `τ = 10, 20, 40 ms`. The grid spans different response speeds; it is not a fit to measured hardware. Body rates are rounded to MPU counts at 16.4 counts/(°/s) and passed through the application's conversion and Q16.16 gyro PT1 once per controller tick. No noise or extra sensor delay is injected.

Each run begins from rest with 250 unscored zero-target ticks. The command or load then lasts for the interval in the table. Recovery uses a further 500 ticks at zero target and zero external load.

| Scenario | Intervention |
| --- | --- |
| Reversal | Roll +120 °/s for 0.6 s, then −120 °/s for 0.6 s. |
| Held frames | For 1.2 s, hold samples on a 7 ms synthetic frame grid: roll and yaw sinusoids at 2 Hz with amplitudes 120 and 40 °/s; pitch at 4 Hz and 60 °/s. The 500 Hz loop uses the most recent frame. |
| Overload | Zero targets; simultaneous opposing load `L = 310 µs` on roll and pitch for 0.4 s. The combined requested compensation exceeds available static mixer span. |
| Observation gap | Repeat reversal with no gyro or PT1 update for control ticks 300–308 inclusive. Plant motion continues. This exploratory condition models the data path below the ten-error threshold. |

The outcome is vector RMS rate error `sqrt(Σₙ ||target[n] − rate[n]||² / N)` in °/s. True model rates are sampled before the command changes the plant. Tracking and recovery use separate windows. Peak I is the largest absolute integral across axes and both windows. Clipping counts ticks whose final requested mixer span exceeds 935 µs. One result per grid point is used in each median; the nine plants form a deterministic sensitivity analysis.

### Results

Medians over nine plants, one plant step per controller tick. The two values per command scenario are tracking / recovery RMS (°/s). The last three columns refer to overload.

| Mode | Reversal | Held frames | Recovery (°/s) | Peak I (µs) | Clipped ticks |
| --- | ---: | ---: | ---: | ---: | ---: |
| Application | 68.19 / 28.47 | 93.06 / 17.88 | 142.08 | 52.70 | 118 |
| Fractional I | 68.20 / 28.46 | 93.06 / 17.89 | 142.09 | 52.74 | 118 |
| + Anti-windup | 68.20 / 28.46 | 93.06 / 17.89 | 133.10 | 25.33 | 113 |
| + Feedforward | 62.94 / 26.10 | 85.74 / 16.33 | 142.09 | 52.74 | 118 |
| + Relax | 67.79 / 29.23 | 92.73 / 17.57 | 142.09 | 52.74 | 118 |
| Combined | 62.57 / 26.65 | 85.42 / 15.89 | 133.10 | 25.33 | 113 |

**Integral precision.** The short scenarios showed little change between modes 0 and 1. The ten-minute arithmetic result does not imply a comparable short-term tracking benefit.

**Anti-windup.** All three low-gain plants remained within range during the finite load. Their outputs were unchanged. The other six showed lower peak I, fewer clipped ticks and lower recovery RMS. Over the grid, median peak I fell by 52.0% and recovery RMS by 6.3%. Median RMS during the imposed load remained 444.58 °/s. Conditional integration cannot supply the missing torque.

**Feedforward.** Tracking and recovery RMS decreased at all nine grid points in each command scenario. Median tracking RMS fell by 7.7% on reversal and 7.9% with held frames. The median peak roll derivative after reversal increased from 15.83 to 19.44 µs. An improvement in tracking therefore had a measurable cost in transient command amplitude.

**Relax.** Median peak I fell from 7.46 to 6.48 µs on reversal, but recovery RMS increased in all nine plants. Recovery improved in the held-frame scenario. The two interventions provide insufficient evidence for a general relaxation threshold.

### Observation gap

Compare the maximum absolute roll D over the first 100 ms of the reversal against the corresponding uninterrupted run. Both experiments use the same controller configuration, plant and target. The nine skipped polls add 18 ms of sample age; consecutive accepted polls are 20 ms apart.

![Ratio of roll D peaks with nine missing gyro updates to the uninterrupted controller](../../docs/assets/rate-gap.svg)

The largest application ratio occurred at `G = 24`, `τ = 10 ms`: 29.51 → 40.40 µs (1.369×). Mode 5 gave 40.17 → 59.93 µs (1.492×) at this point. These are transient D peaks. They do not establish an observed SPI failure or the probability of loss of control. Tracking RMS over 1.2 s obscured the local change.

### Numerical sensitivity and limitations

Each of the 216 cases was repeated with four 0.5 ms plant steps per 2 ms controller tick. The number of cases improved by Feedforward and anti-windup remained unchanged. For example, overload recovery medians with fractional I and with anti-windup were 142.21 and 133.07 °/s. The largest gap ratios fell to 1.316× and 1.440× respectively for modes 0 and 5. The magnitude of a short peak is sensitive to simulation step size.

The plant omits translation, thrust nonlinearity, actuator dead time, battery sag, frame flexibility, sensor hardware filtering, packet jitter and vibration. Inertias, damping and actuator response were assumed. The simulated gyro count range was checked on every accepted update. No external measurement validates absolute response, stability margins or gains. The nine plants are neither independent experimental aircraft nor a statistical sample.

## Decision

Retain the application PID and mixer. Fractional integration has an exact numerical reference and warrants target timing checks. Anti-windup warrants further tests with asymmetric authority and delayed actuators. Before considering Feedforward, test sensor recovery at different command phases and receiver frame intervals. Keep Relax experimental. An explicit treatment of observation validity at the controller boundary is the next architectural question. No safety threshold was changed.

## Reproduction

From `firmware/main`, with Python 3.10+ and a C11 compiler:

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -Iinclude tests/integral.c -o /tmp/bf-integral
/tmp/bf-integral
cc -std=c11 -O2 -Wall -Wextra -Werror -Iinclude tests/rate_trial.c src/ctrl.c src/mixer.c -o /tmp/bf-trial
/tmp/bf-trial
python tests/dterm.py
python tests/rate_sil.py
cc -std=c11 -O2 -Wall -Wextra -Werror -Iinclude tools/rate_sil.c src/ctrl.c src/mixer.c -lm -o /tmp/bf-sil
/tmp/bf-sil
# Historical recordings required only for this command:
python tools/dterm.py recordings/2026-12-23/imu-startup.bin recordings/2026-12-24/imu-repeat.bin
```

The [trial tests](tests/rate_trial.c) check common shift, pure mixer clipping, pure yaw limiting, opposite-sign recovery, reset, Feedforward sign and absence of derivative response to a target-only step. The [SIL test](tests/rate_sil.py) checks repeatability, paired effects and both integration resolutions. The raw table uses scenario IDs 0–3 in the order above. `blocked` and `relaxed` count ticks with at least one affected axis. `reversal_D` is evaluated only for scenarios 0 and 3. The default simulation, C tests for the new algorithms and recorded replay also passed undefined-behavior sanitization.
