# Bearflight ACE UNO: experimental studies and numerical verification

> **Refactor Superloop · synthesis through `2d3b17c`.** [Historical studies](README.md) · [Tested revisions](refactor-superloop.md#completed-checkpoints)

dxstortedkid · Research report · 2026-12-25 · GPL-3.0-only

## Abstract

This report consolidates experiments on the Elbear ACE UNO rev. 1.1.0, a single GY-91 module and the `refactor/app` firmware. It examines peripheral reliability, inertial calibration, attitude estimation, relative height and rate control. Six-position calibration reduced the deviation of the upright mean acceleration magnitude from 69.8 to 0.5 mg in a separate sample. A temperature model fitted to one warm-up increased the repeat's RMS deviation from 3.541 to 5.213 mg. At fixed height the pressure sensor indicated a 31 cm descent. In open-loop replay the derivative filter reduced quiet derivative RMS by 57.8–58.5%, with 4.77 ms additional phase delay at 20 Hz. These experiments support specific numerical corrections and identify unresolved measurement errors. Dynamic flight performance of the refactored application remains unverified.

## Scope and design

The [v4.6 tag](https://github.com/dxstortedkid/Bearflight-ACE-UNO/tree/v4.6) preserves the flight-tested firmware. This retrospective synthesis covers the subsequent development branch through the [closed-loop rate study](../../firmware/main/rate_control.md). The [revision history](refactor-superloop.md#completed-checkpoints) identifies the implementation used at each stage. Questions below reconstruct the purpose of the experiments; the series was exploratory and had no preregistered statistical protocol.

**Apparatus.** MIK32 Amur, external 8 MiB flash, 16 KiB SRAM, 8 KiB EEPROM, nominal OSC32M. The main bench used 3.3 V, common ground, SPI1 on D13/D11/D12, MPU-6500 on D4 and BMP280 on D8. MPU ranges were ±8 g and ±2000 °/s. The default application runs at 500 Hz; barometer updates are requested at 50 Hz. The [environment guide](../development/environment.md) specifies the PlatformIO and SDK setup. The standalone receiver and ESC tests used separate images. Inertial and pressure recordings used USB power without propulsion.

**Evidence.** A board observation describes a particular firmware image and load. A replay applies algorithms to recorded input. A synthetic experiment supplies a specified mathematical input or fault. A build verifies compilation and linking. In particular, identical host and MCU outputs establish reproducibility for the supplied inputs; physical accuracy requires an independent reference.

**Analysis.** Unless stated otherwise, SD is the population standard deviation within a window and RMS is the square root of the mean square without centering. `mg` denotes 10⁻³ g. Signed changes are final minus initial. Sampling intervals, repeated conversions, overlapping windows and shared initial conditions introduce dependence. Frame counts report coverage. No population confidence intervals or claims of statistical significance are inferred from repeated samples of this module.

## Recording register

The following local [BFI1 recordings](../../firmware/main/imu.md#capture) supplied the primary paired comparisons. Both contain 300,000 consecutive 28-byte frames at 500 Hz, with zero CRC, sequence, timing or sensor faults. Timestamps refer to MCU polls. The recorder starts after enumeration, reset and initialization. The first power-on transient is unobserved.

| Date | File under `firmware/main/recordings/` | Unpowered interval | Period (µs) | Reported peak work (µs) |
| --- | --- | --- | ---: | ---: |
| 2026-12-23 | `2026-12-23/imu-startup.bin` | Slightly over 3 min | 1994–2000 | 190 |
| 2026-12-24 | `2026-12-24/imu-repeat.bin` | About 11 min 28 s | 1995–2000 | 191 |

SHA-256, in table order:

```text
5c7c773abc75d1cd5b80b6b2fcb2d41f9a5ce1d95084833750b1d13c536abac4
b6fb417a8b47619eeac6f5f10e99b8cc43046a2a0054e9d06e9cd8044c02bfb3
```

Three shorter BFI1 series (warm, timing and precheck: 4,000, 5,000 and 3,000 frames) supplemented arithmetic checks. [BFV1](../../firmware/main/vertical.md#full-rate-recording-and-replay) contains 52-byte observer records with filtered inputs, reference outputs and CRC. Separate UART reports were used for initial pressure, timing and airflow studies. Raw captures and serial logs remain local. The repository provides acquisition protocols, synthetic tests and selected fixtures. Exact replay of historical series requires access to the corresponding files.

## 1. Hardware and application reliability

### 1.1 Board identity, clocks and serial transport

**Objective and method.** Establish the board configuration and verify the host transport before attributing faults to the sensor drivers. Observe the [Blink example](../../libraries/elbear-ace-uno-bsp/examples/blink/), compare consecutive [Board Info](../../libraries/elbear-ace-uno-bsp/examples/board-info/) reports and compare transmitted and returned bytes at 115200 baud, 8N1 with [UART Echo](../../libraries/elbear-ace-uno-bsp/examples/uart-echo/).

**Results and limitations.** The LED blinked after upload. Two consecutive reports selected OSC32M with AHB, APB_M and APB_P divisors of one. Text, the full byte range and a longer block passed at 22, 256 and 4,096 bytes respectively. Memory sizes are compiled metadata. Register readback identifies the clock selection; frequency accuracy and sustained full-load communication require separate measurements.

### 1.2 Standalone component tests

| Question and method | Observed result | Interpretation and verification |
| --- | --- | --- |
| [GY-91](../../firmware/component-tests/gy91/): probe each chip, inspect raw and scaled readings, estimate zero rate while stationary. | IDs `0x70` and `0x58`. Example gyro bias `(9, −19, −1)` counts; raw `(13, −18, 3)` became `(4, 1, 4)`. Upright Z reached 4,378 counts. | Repeat zero estimation after reset and examine multiple samples. The large upright Z value motivated the six-position study. Recognition alone establishes no accuracy bound. |
| [DShot300](../../firmware/component-tests/esc-dshot/): compare preview behavior and idle submissions before and after bench initialization was moved to startup (`4882ecf`). | The original bench sent no idle STOP frames before its first test. The revised console displayed 953 idle submissions with no motor selected. Preview passed selection, preparation, timed completion, cancellation and timeout. | Retain periodic idle STOP and compile-time separation of preview and powered bench operation. The operator reported bench operation. Pulse widths, spacing and ESC reception were unmeasured. |
| [FlySky i-BUS](../../firmware/component-tests/ibus/): compare reporting enabled and paused, then repeat with SRAM polling and polling during console transmission. | Initial 32 s: 17 unclassified UART events. Over equal 12 s windows: five overruns at a maximum poll interval of 136.4 µs versus zero at 78.6 µs with printing paused. Updated 30 s run: 4,296 valid frames, zero UART events, partial discards or checksum failures; maximum interval 50.2 µs. | One byte takes 86.8 µs at 115200 8N1. Reporting delays plausibly explain the diagnosed overruns. The interventions were combined. Repeat under changed console load. The receiver later failed; its failure mechanism was not established. |

The component reports distinguish observed symptoms from proposed checks for wiring, clock and protocol faults. The current receiver stub leaves USART1/D7 unused and prevents arming. `mik32v2-ibus` retains the driver for later independent validation.

### 1.3 State transitions, timing and software equivalence

**Objective and method.** Characterize exceptional transitions using injected inputs, verify refactoring against fixed traces and compare disarmed execution time with telemetry enabled and paused.

**Results.** The [v4.6 characterization](../../firmware/main/fsm-review.md) reproduced five cases: acceptance of a first high ARM sample after missing data, acceptance after throttle recovery with ARM held, implicit E-stop clearance, loss of a simultaneous fault in reporting and renewed freshness after 2³¹ µs of silence. The [replacement FSM](../../firmware/main/README.md#flight-states) separates readiness, arming and faults. It requires fresh low then high ARM inputs and explicit E-stop acknowledgement. On the receiver-free board, E-stop produced `FAILSAFE` with `FLT=0x08`; acknowledgement and counter reset did not permit recovery without RC.

The initial application split matched 32,768 host comparisons before the policy change. [GY-91 extraction](../../firmware/main/README.md#gy-91-driver-and-replay) matched 1,201 numeric trace lines at the time of extraction. [PID and mixer extraction](../../firmware/main/README.md#controller-regression) preserved four commands, three outputs, three integrals and filtered throttle over 50,000 deterministic ticks. These comparisons apply to their respective revisions.

| Disarmed image and load | Ticks | Minimum / mean / maximum work (µs) | Period (µs) |
| --- | ---: | ---: | ---: |
| Baseline, 5 Hz telemetry | 7,500 | 167 / 188 / 528 | 1998–2002 |
| Baseline, paused | 7,524 | 166 / 184 / 225 | 1998–2002 |
| GY-91 split, 5 Hz | 7,501 | 167 / 189 / 528 | 1998–2002 |
| GY-91 split, paused | 7,501 | 166 / 185 / 227 | 1998–2002 |
| Stored profile and fractional bias, 5 Hz | 29,992 | 193 / 223 / 761 | 1998–2002 |

**Limitations.** No late finishes, overruns or SPI errors occurred in these windows. A [separate recalibration sequence](../../firmware/main/README.md#timing-profile) reached 1930–2071 µs. The maxima are observations under specified conditions. Worst-case execution time, live receiver traffic and armed operation remain open.

## 2. Inertial measurement and attitude

### 2.1 Accelerometer calibration and persistence

**Question.** Can a diagonal offset and scale model account for the excess apparent gravity? For each axis, acquire 160 samples in each of two opposite vertical orientations. With means `P,N`, compute `offset = (P+N)/2` and `scale = (P−N)/2`. Apply `(raw−offset)/scale`. Reserve a separate set of 160 upright readings for evaluation.

**Results.** The [960-sample fit](../../firmware/component-tests/gy91/README.md#six-position-accelerometer-profile) gave offsets `(22.54, 0.30, 250.51)` counts and scales `(4105.66, 4111.29, 4129.34)` counts/g. The magnitude of the evaluation mean changed from 1.0698 to 1.0005 g. The [application replay](../../firmware/main/README.md#six-position-accelerometer-calibration) accepted six faces. Y gain differed by one Q16.16 code from the rounded profile. Hardware accepted +Z and rejected a duplicate and an incomplete fit. The entire UART sequence remains pending on hardware.

**Persistence verification.** The opt-in [EEPROM test](../../firmware/main/settings.md#verification) exercised 32 truncated write lengths, 1,024 single-bit changes, generation wrap, read failure and unknown contents in a host model. A confirmed board save to the first of two 128-byte pages survived reflashing without embedded coefficients and a logged USB disconnect/reconnect. Offsets `(361, 5, 4008)` and gains `(65382, 65292, 65007)` were recovered in Q16.16. The board test did not interrupt programming. Page alternation was verified in the model.

**Inference.** The principal upright discrepancy was consistent with a positive Z offset. The fitted profile is specific to the module and mounting. Independent validation of five other faces, alignment, cross-axis response and temperature dependence is incomplete.

### 2.2 Warm-up and transfer of a thermal model

**Hypothesis and protocol.** A single linear relationship between temperature and calibrated gravity magnitude might transfer between starts. Fit the Dec 23 one-second data only. Apply the fixed intercept and slope to Dec 24 within the reference temperature range. Compare RMS deviation from 1 g. Report endpoint differences using the first and last 30 s means.

| Quantity | Dec 23 | Dec 24 |
| --- | ---: | ---: |
| Die temperature change (°C) | +1.184 | +1.770 |
| Raw Z change (mg) | −15.651 | −18.371 |
| Pearson correlation, temperature and raw Z | −0.9898 | −0.9871 |
| Magnitude deviation at start / end (mg) | +16.049 / +0.590 | +18.443 / +0.619 |
| Remaining change at 300–329 s relative to final block (mg) | 1.001 | 0.866 |

**Results and decision.** The [fitted slope](../../firmware/main/imu.md#longer-cool-down-2026-12-24) of −12.101 mg/°C increased repeat RMS from 3.541 to 5.213 mg over 554 shared seconds. Excluding flagged seconds retained 548 seconds and yielded 3.556 to 5.217 mg. Initial inclinations differed by 5.093°. Time, temperature and thermal history were confounded. Retain the current startup sequence without thermal correction. Approximately five minutes of settling is a bench procedure for this stand.

### 2.3 Gyroscope bias, yaw integration and sample count

**Bias representation.** The legacy signed shift discarded a fractional count. The [replacement](../../firmware/main/imu.md#fractional-gyro-calibration) rounds `3996 × sum / 256` to the nearest rate code with symmetric ties. All 16,776,961 possible sums and 1,200 subsequent fixture updates were checked. With identical input, the final 30 s three-axis residual norm fell from 0.12233 to 0.07791 °/s on Dec 23 and from 0.17747 to 0.12938 °/s on Dec 24. Absolute complementary yaw increased on the second recording. A final vector residual and a time integral of one axis measure different quantities.

**Integration.** Compare unwrapped yaw to the exact sum of filtered Z rates divided by 500. Across five recordings, two bias representations and 2,448 snapshots, maximum arithmetic differences were 2.28952° for the application, 0.00467° with fractional carry at `131/65536 s` and 0.00000763° with carry at `1/500 s`. [Signed test sequences](../../firmware/main/imu.md#fractional-yaw-integration-on-the-host) included wraps, reversals, resets and one million mixed rates. Retain the nominal candidate on the host pending MCU timing tests. There was no absolute heading reference.

**Calibration timing.** Thirty 256-sample windows starting at seconds 300–329 were compared with the startup window over the same 270.488 s tail. Later calibration reduced the absolute nominal yaw endpoint in 15/30 and 26/30 comparisons, respectively. All windows within a recording shared the evaluation sequence.

**Calibration length.** Compare 256, 512, 1024 and 2048 samples both from startup and at matched end times. For the latter, use end seconds 5–34 and 305–334 and evaluate `[334,600)` s. The [sensitivity analysis](../../firmware/main/imu.md#gyro-calibration-window-length) excluded flagged windows and repeated evaluation from second 340. Independent integer checks matched 976 comparisons. At startup, 512 samples minimized absolute nominal yaw on both traces. At settled end times, 2048 samples reduced the worst endpoint from 9.111° to 2.974° and from 4.605° to 1.297°. Retain 256 samples in the application. More independent starts and separation of gyro, acceleration and pressure accumulation limits are required before changing this count.

### 2.4 Attitude estimator comparison

**Method.** Compare the complementary filter with a [Q16.16 Mahony IMU filter](../../firmware/main/imu.md#quaternion-comparison) using identical filtered vectors, fractional gyro bias and 570 one-second snapshots after 30 s on the startup recording. Test synthetic rotations, tilt, free fall and bias. Time the entire optional recorder tick on hardware.

**Results and limitations.** Roll/pitch SD was 0.02935/0.02074° for the complementary estimate and 0.02293/0.02049° for Mahony. Rounding normalized quaternion components down initially failed a 90° rotation test; retaining fractional corrections resolved the test. The timing image reached 527 µs peak over 5,000 ticks on scaled, uncalibrated data. Static variation provides limited evidence about dynamic accuracy. Translational acceleration may pass a magnitude gate. The application retains the complementary filter.

### 2.5 Rate spectra and low-pass alternatives

**Method.** After 2 s, use mean-removed 4 s segments, a periodic Hann window, 50% overlap and 0.25 Hz resolution. Average one-sided spectra separately for quiet segments and those touching any flagged second. Integrate `(0,250]` Hz. Screen peaks against the median power 1–5 Hz away with a 6 dB threshold. Compare matched digital half-power frequencies and a fixed 49.25 Hz notch at Q = 10.

**Results.** The [spectral analysis](../../firmware/main/gyro_filters.md) included 298 quiet segments on Dec 23 and 285 quiet plus 13 flagged segments on Dec 24. The 40 Hz PT1 setting corresponds to 32.863 Hz digital half power. Quiet RMS decreased by 30.5–31.9%. Dec 23 Y had a 49.25 Hz peak 16.2 dB above its local median in 10/10 covered minutes. No quiet axis met the threshold on Dec 24. Flagged X and Y peaked at 49.75 Hz.

**Decision.** Matched PT2 reduced quiet RMS by a further 1.82–2.14% with 0.81 ms additional phase delay at 20 Hz. Butterworth increased delay from 3.468 to 7.399 ms. The notch extended 2% settling from 18 to 60 ms. Retain PT1. The source of the line remains unknown; the recordings cannot establish motor harmonics or exclude aliasing.

## 3. Pressure and vertical estimation

### 3.1 Compensation and filtering

**Method and results.** Compare integer BMP280 compensation to double precision using the same factory coefficients. Across 43,515 synthetic ADC pairs in range, the maximum absolute difference decreased from 6.390 to 0.071 Pa after retaining fractional gain with 64-bit intermediates. In a separate [1,750-read stationary trace](../../firmware/main/README.md#stationary-bench-2026-12-23), 1,314 consecutive pairs had identical ADC codes. Excluding five seconds, revised compensation and signed filtering reduced relative height SD from 7.31 to 4.75 cm. Mean vertical speed changed from −3.20 to +0.26 cm/s. The double calculation provides an arithmetic reference only.

**Mode comparison.** Six sequential runs in order A–B–C–C–B–A contained 950 readings each at 50 Hz. Exclude 4 s, detrend height within each remaining 15 s window, and pool paired within-window variances. Temperature oversampling stayed at ×2.

| Mode | Pressure oversampling / sensor IIR / software weight | Detrended height SD (cm) | Speed SD (cm/s) |
| --- | --- | ---: | ---: |
| A | ×16 / 16 / 1⁄16 | 5.31 | 6.45 |
| B | ×8 / 4 / 1⁄8 | 9.18 | 21.49 |
| C | ×4 / 2 / 1⁄4 | 9.67 | 34.88 |

The [comparison](../../firmware/main/README.md#bmp280-filter-comparison) supports retaining A for lower stationary variation. Three factors varied together. Room pressure and sensor conversion times were uncontrolled.

### 3.2 Transfers, stationary drift and directed airflow

**Protocol and observations.** A floor–chair–floor transfer used a seat 40 cm above the floor. Differences of stationary window means gave +60.9/−33.7 cm in the [initial test](../../firmware/main/README.md#40-cm-chair-test) and +52.9/−56.3 cm in a separate mode B series. Floor means differed by +27.2 and −3.4 cm. The two runs occurred at different times.

**Control experiment.** During a 190 s fixed-height run, endpoint 10 s mean pressures changed from 102961.411 to 102965.085 Pa, equivalent to approximately −31 cm at −8.43 cm/Pa. Two paper-fan series bracketed an LED-only control. For three 10 s cues per series, subtract a weighted estimate of the two surrounding control means (0.6 before, 0.4 after). A secondary five-second endpoint comparison was defined after the first fan series.

**Results and limitations.** The [four runs](../../firmware/main/vertical.md#fixed-height-measurements-2026-12-23) contained 24,503 consecutive valid reports. The die cooled after all six fan cues and warmed after all three control cues. Pressure differences stayed within the stationary range. The apparent descent after the first three fan cues failed to recur consistently. Air speed, ambient pressure and operator reaction were unmeasured. The results do not isolate thermal, airflow or environmental contributions.

### 3.3 Inertial and barometric fusion

**Method.** Project calibrated acceleration onto the vertical axis, subtract gravity and predict height and velocity at 500 Hz. At 50 Hz correct height, speed and bias from pressure. The baseline uses two lag filters. Compare direct residuals, lower gains, both modifications (`soft-direct`) and a double-precision three-state Kalman model. Test 625 stationary attitudes and synthetic disturbances. In the first physical test, 5,587 sequential reports showed lower speed SD and higher height SD in all three stationary windows relative to the barometer.

**Full-rate replication.** A stationary recording and two transfers contained 5,000, 53,851 and 39,451 ticks. All 98,302 baseline outputs matched host replay bit for bit. There were 9,830 successful pressure reads, 2,000 µs periods and 669 µs peak reported work. No sequence gaps, missed deadlines or CRC errors were detected. [Motion-based boundaries](../../firmware/main/vertical.md#comparing-corrections) were held constant across algorithms. Entries below are first / repeated transfer.

| Method | Ascent (cm) | Descent (cm) | Floor change (cm) | Stationary speed SD (cm/s) |
| --- | ---: | ---: | ---: | ---: |
| Barometer | 42.33 / 24.42 | −46.10 / −61.07 | −3.77 / −36.65 | 7.46 / 7.41 |
| Baseline | 39.85 / 23.10 | −45.66 / −61.60 | −5.81 / −38.50 | 4.45 / 4.06 |
| Soft-direct | 40.22 / 23.91 | −44.14 / −62.50 | −3.93 / −38.58 | 1.83 / 1.36 |
| Kalman | 42.27 / 24.81 | −46.25 / −61.92 | −3.97 / −37.11 | 3.97 / 3.73 |

**Inference.** Lower stationary speed variation did not ensure faster recovery. In the two seconds after the second descent, speed RMS was 3.74, 5.46 and 8.44 cm/s for baseline, soft-direct and Kalman respectively. Repeated conversions undermine the assumed independence of Kalman observations. The repeated floor shift is comparable with the intended displacement. Keep fusion isolated from flight control pending synchronized pressure or distance measurements.

## 4. Rate controller and control allocation

**Protocol.** [Derivative filtering, command limits and integral rounding](../../firmware/main/dterm.md) reports the full equations and paired comparisons. The production MPU update, rate controller and mixer processed both recordings at a simulated zero rate target. Synthetic tests added twelve independent tones and two simultaneous roll/pitch step sequences.

**Findings.** No axis limit or loss of mixer range occurred over 598,000 scored recording ticks. D changed integer commands by at most 1 µs in quiet seconds and 2 µs in flagged seconds. At 20 Hz the derivative path had 9.233 ms phase delay relative to a negative ideal derivative, compared with 4.468 ms on bypass. During a +300 to −300 °/s two-axis reversal the filtered derivative peak decreased from 1204.18 to 452.71 µs while mixer clipping increased from seven to twelve ticks. The integral audit isolated a negative contribution of 2.284–2.291 µs from per-tick rounding. The second pitch endpoint changed sign.

**Decision.** Retain gains and filters. The imposed-rate comparison isolates the arithmetic. Its lack of feedback motivated a separate closed-loop study.

## 5. Execution constraints and closed-loop response

**Purpose.** An accurate controller calculation can still act on an old measurement or request more torque than the mixer can deliver. Two complementary studies examined execution on MIK32 and the response of the controller to a modeled plant.

**Target code.** The [execution study](mik32-execution.md) examined both stored and i-BUS ELF files. SRAM code occupied 9,604 and 9,628 bytes respectively. `rate_pid` was resident in SRAM. `ctrl_reset` called `memset` in flash. At nominal clock the loop budget is 64,000 cycles, while consecutive receiver bytes can arrive about 2,778 cycles apart. Per-tick work alone cannot establish receiver service continuity.

**Calculation and simulation.** The [fractional integrator and SIL experiment](../../firmware/main/rate_control.md) verified 1,198,972 recorded axis updates within half a Q16.16 code of the nominal sum. Six controller variants, nine hypothetical rotational plants and four scenarios gave 216 cases at each of two integration resolutions. Conditional integration reduced median peak I from 52.74 to 25.33 µs during the overload and recovery sequence. Feedforward reduced median reversal tracking RMS by 7.7%, while Relax alone increased reversal recovery error across the grid. Under nine simulated missing gyro updates, the maximum ratio of interrupted to uninterrupted peak roll D was 1.369 for the application and 1.492 with fractional I and Feedforward at the primary resolution.

**Decision.** Prioritize observation age, recovery from missing samples and target timing. All new controller algorithms remain host-only. A linear motor model with unmeasured parameters cannot establish flight gains or stability margins.

## Reproducibility and subsequent studies

Run the following from `firmware/main` with Python 3.10+ and a C11 compiler. The two spectrum tools require host FFTW3. Hardware acquisition requires pyserial. The linked studies contain the individual C test commands, acquisition procedures, settings and exclusion criteria.

```sh
# Synthetic checks, independent of historical recordings
python tests/imu.py
python tests/attitude.py
python tests/warmup.py
python tests/gyro_windows.py
python tests/gyro_fft.py
python tests/gyro_filters.py
python tests/baro.py
python tests/vertical_replay.py
python tests/dterm.py
python tests/rate_sil.py

# Set RECORDINGS to the local data root when captures are stored elsewhere.
a="${RECORDINGS:-recordings}/2026-12-23/imu-startup.bin"
b="${RECORDINGS:-recordings}/2026-12-24/imu-repeat.bin"
sha256sum "$a" "$b"
python tools/warmup.py "$a" "$b"
python tools/imu.py "$a" --settled-yaw
python tools/imu.py "$b" --settled-yaw
python tools/gyro_windows.py "$a" "$b"
python tools/gyro_fft.py "$a" "$b"
python tools/gyro_filters.py "$a" "$b"
python tools/dterm.py "$a" "$b"
```

Further studies should identify the revision, question, apparatus, independent experimental units, reference, input and exclusion rules, estimators, numerical results with units, uncertainty, limitations and resulting decision. Mark analyses selected after inspection as exploratory. Preserve unsuccessful transfer tests and report the conditions under which they failed. Priority measurements are independent power cycles, controlled rotation, synchronized height or pressure, and timing under restored receiver traffic. Propulsion tests require a separate validation protocol.
