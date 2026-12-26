# Derivative filtering, command limits and integral rounding

> **Refactor Superloop · historical copy.** [Study index](../../docs/historical/README.md) · [Maintained source](https://github.com/dxstortedkid/Bearflight-ACE-UNO/tree/refactor-superloop/firmware/main) · [Current Flight Core](../../ARCHITECTURE.md)

dxstortedkid · 2026-12-25 · GPL-3.0-only

Application reference: `refactor/app` at `6f6c3ec`. All calculations in this study ran on the host.

## Abstract

Two 600 s MPU-6500 recordings and synthetic inputs were processed through the rate controller and Quad-X mixer. Relative to bypassing the derivative filter, the application filter reduced quiet roll and pitch derivative RMS by 57.8–58.5%. At 20 Hz the additional phase delay was 4.77 ms. The derivative changed individual integer motor commands by at most 1 µs in quiet intervals. A simultaneous two-axis reversal from +300 to −300 °/s produced 12 ticks of insufficient mixer range with the filter and seven without it. A separate numerical analysis identified a negative integral contribution of approximately 2.29 µs per ten-minute replay from rounding each increment. These results describe open-loop software behavior.

## Research questions

1. How much does the second low-pass filter attenuate the derivative of the already filtered gyro rate? What delay accompanies this attenuation?
2. How much does D change the four integer commands when the rates, P and I are held identical across alternatives?
3. Do lower transient peaks coincide with fewer ticks of saturation?

The integral analysis was added after observing a full roll output much larger than its derivative component. It is exploratory.

## Materials and methods

### Input and state initialization

The [recording register](../../docs/historical/research.md#recording-register) identifies both BFI1 files. The loader checks CRC, sequence, timestamps, sensor flags, frozen samples and initial gyro spread. The first 256 frames determine a signed Q16.16 bias. Frame 256 (zero-based) starts the replay with zero filter state. Each later burst is processed once by [mpu_update](src/gy91/mpu.c). Recorded data already include sensor filtering.

The [host program](tools/dterm.c) calls [ctrl_step_500hz](src/ctrl.c) in ACRO mode with zero rate targets and a constant 1500 µs throttle request. The simulated armed input enables the calculation. No receiver, FSM, ESC driver or plant is connected. Throttle starts at 1065 µs and rises by 12 µs per tick. The first tick updates the derivative reference while control is inactive. The integral starts on the second tick. Controller and filter states persist across interval boundaries.

For D and command statistics, discard the first 2 s from the start of each file. Label each remaining second independently: a span **above** 128 acceleration counts or 50 gyro counts on any axis flags its 500 samples. Dec 24 seconds 26, 27, 33, 270, 273, 322, 334, 335 and 339 were flagged. The cause is unknown. This grouping differs from [overlapping spectral windows](gyro_filters.md). Quiet denotes passage of this screen.

### Paired calculations

Let `x` denote corrected gyro rate in °/s, `g` its filtered value, and `q(a,b) = floor(a b / 65536)` the multiplication of two signed fixed-point codes. The following equations use physical quantities with Q16.16 multiplication at the application boundaries:

```text
g[n] = g[n−1] + αg (x[n] − g[n−1])        αg = 21922/65536
Δ[n] = g[n] − g[n−1]
v[n] = v[n−1] + αd (Δ[n] − v[n−1])        αd = 16372/65536
D[n] = −6 v[n]                             6 = 0.012 × 500
```

The derivative acts on measurement. Roll and pitch use `Kp = 0.65`, `Ki = 0.35`; yaw uses 1.20 and 0.25, with zero D. The integral limit is ±200 µs. The three comparisons are PI (`D = 0`), application PID and bypass (`D = −6 Δ`). The latter retains the gyro PT1. The reconstructed application sums after limiting must match the controller on every active tick.

An **axis limit** event occurs when either roll or pitch sum changes under the ±350 µs clamp. For limited axes `r,p,y`, the [Quad-X mixer](src/mixer.c) requires a span of `2 max(|r|+|p|, |p|+|y|, |r|+|y|)`. A **mixer clipping** event occurs when this exceeds `2000 − 1065 = 935 µs` before integer conversion. A common shift that fits the requested span preserves differential authority. Counts are ticks, with each criterion evaluated separately.

RMS is `sqrt(Σx²/N)` without mean subtraction. Peaks are absolute maxima. Command differences are computed after both applications of the production mixer, including common shift, quantization and clipping. Their RMS pools all `4N` paired PID minus PI differences. Units of µs refer to internal command values; DShot pulse widths were not measured.

## Results

### Recorded inputs

Within each pair, entries are **roll / pitch** in µs. D is measured before the axis limit. Full PID includes slow integral accumulation.

| Group | Ticks | D RMS | Bypass D RMS | D peak | Bypass D peak |
| --- | ---: | ---: | ---: | ---: | ---: |
| Dec 23 quiet | 299,000 | 0.04403 / 0.04654 | 0.10466 / 0.11033 | 0.2030 / 0.2285 | 0.5271 / 0.5030 |
| Dec 24 quiet | 294,500 | 0.04476 / 0.04306 | 0.10777 / 0.10270 | 0.3758 / 0.2710 | 1.5740 / 0.6910 |
| Dec 24 flagged | 4,500 | 0.12270 / 0.10596 | 0.32336 / 0.25252 | 0.9600 / 0.4908 | 3.6231 / 1.5022 |

| Group | PID RMS | PID peak | Motor difference RMS | Motor difference peak |
| --- | ---: | ---: | ---: | ---: |
| Dec 23 quiet | 9.286 / 0.761 | 16.813 / 1.751 | 0.2271 | 1 |
| Dec 24 quiet | 14.154 / 0.918 | 26.033 / 1.379 | 0.2246 | 1 |
| Dec 24 flagged | 9.759 / 0.911 | 13.684 / 1.770 | 0.2715 | 2 |

All three variants completed 598,000 scored ticks without either limit event. On Dec 24, flagged D RMS was 2.74 and 2.46 times the corresponding quiet RMS. Small sub-unit changes can move a mixer output across an integer boundary.

### Synthetic frequency response

Each independent roll sinusoid had 20 °/s amplitude, rounded to integer counts using 16.4 counts/(°/s). Bias was zero. After one second of settling, complex projection at the stimulus frequency used four seconds containing an integer number of cycles. Gain is relative to the quantized input. For `z = exp(j2πf/500)` and `Hα = α/[1 − (1−α)z⁻¹]`, the linear prediction is `T = −6(1−z⁻¹)Hαg Hαd`. Bypass omits `Hαd`. Phase delay relative to a negative ideal derivative is `−arg(jT)/(2πf)` seconds. This includes the backward difference and gyro PT1. The D stage alone has a digital half-power frequency of 23.033 Hz at the configured 26.5 Hz setting.

![Derivative gain and phase delay at twelve test frequencies](../../docs/assets/dterm-response.svg)

Lines connect the tested frequencies. Gain units are µs per (°/s).

| Hz | PID D gain | Bypass D gain | PID D delay (ms) | Bypass D delay (ms) |
| ---: | ---: | ---: | ---: | ---: |
| 5 | 0.3641 | 0.3726 | 10.839 | 4.941 |
| 10 | 0.6606 | 0.7205 | 10.439 | 4.832 |
| 20 | 0.9686 | 1.2832 | 9.233 | 4.468 |
| 49.25 | 0.8735 | 2.0408 | 5.983 | 3.264 |
| 100 | 0.5535 | 2.3230 | 3.262 | 2.071 |
| 200 | 0.3606 | 2.4050 | 1.411 | 1.198 |

The 49.25 Hz stimulus corresponds to a line in the first recording. Its synthetic amplitude was selected for numerical resolution. The test does not identify a physical vibration source.

### Synthetic steps and reversals

Both axes simultaneously followed `0, +A, −A, 0`, each plateau lasting 100 ticks (200 ms). Yaw input remained zero. These are imposed **measured rates**, independent of the setpoint limits. Peak times were 4 ms with the D filter and 0 ms with bypass, measured from the first changed sample. PI produced zero limit events throughout.

| A (°/s) | Transition | D peak, PID / bypass (µs) | Axis limit ticks, PID / bypass | Mixer clipping ticks, PID / bypass |
| ---: | --- | ---: | ---: | ---: |
| 100 | Step | 75.45 / 200.70 | 0 / 0 | 0 / 0 |
| 100 | Reversal | 150.90 / 401.39 | 0 / 1 | 0 / 2 |
| 100 | Return | 75.45 / 200.70 | 0 / 0 | 0 / 0 |
| 300 | Step | 226.36 / 602.09 | 3 / 3 | 11 / 7 |
| 300 | Reversal | 452.71 / 1204.18 | 7 / 5 | 12 / 7 |
| 300 | Return | 226.36 / 602.09 | 0 / 1 | 0 / 2 |

At 300 °/s the D filter reduced the maximum derivative but prolonged the response. Across the three transitions, the mixer lacked range on 23 filtered ticks and 16 bypass ticks. Axis limits alone undercounted these events. The discontinuities impose a stress condition without a mechanical model.

### Exploratory analysis of integral rounding

For each axis the [analysis](tools/dterm.py) independently accumulated all 299,743 active increments per file, including settling and flagged intervals. Let `e[n]` be the negative filtered rate in integer codes, `Q = 65536`, `a[n] = floor(22937 e[n]/Q)` and `h = 131`. No integral clamp was reached. Endpoints in µs were evaluated as:

```text
Nominal        = 0.35 Σe[n] / (500 Q)
Before shifts  = h Σa[n] / Q²
Application    = Σfloor(h a[n] / Q) / Q
Shift effect   = Application − Before shifts
```

| Recording | Axis | Nominal | Before shifts | Application | Shift effect |
| --- | --- | ---: | ---: | ---: | ---: |
| Dec 23 | Roll | −14.31137 | −14.30771 | −16.59177 | −2.28406 |
| Dec 23 | Pitch | +3.83240 | +3.82562 | +1.53888 | −2.28674 |
| Dec 24 | Roll | −23.46635 | −23.45741 | −25.74881 | −2.29140 |
| Dec 24 | Pitch | +1.26864 | +1.26333 | −1.02078 | −2.28411 |

The arithmetic right shift rounds toward negative infinity. Its cumulative contribution has a fixed nonpositive sign and reversed the second pitch endpoint. The large negative roll integral was already present in the nominal calculation. The nominal column includes all residual rate and motion effects in the measurement; separating those requires an external reference. The modeled armed controller continuously integrated the error without feedback. Physical disarmed operation resets the integrator.

## Limitations and decision

Two recordings from one module constrain generalization. Adjacent samples share filter state. Neither a population variance nor a probability of saturation in flight can be inferred. Synthetic stimuli enter after sensor hardware filtering. The experiments contain no running motors, airframe response, actuator dynamics or measured tracking error. Phase delay excludes sensor conversion, scheduling, communications and mechanics.

Retain the application gains and both low-pass settings. The [follow-up study](rate_control.md) tests fractional integral accumulation, tracking and recovery under bounded actuator authority.

## Reproduction and verification

From `firmware/main`, with Python 3.10+ and a C11 compiler:

```sh
python tests/dterm.py
python tools/dterm.py
python tools/dterm.py recordings/2026-12-23/imu-startup.bin recordings/2026-12-24/imu-repeat.bin
```

The first two commands require no recordings. The last requires local BFI1 data with the original orientation and at least three whole seconds. The integral audit assumes the current gains, throttle ramp and unsaturated integrator. It rejects divergence or an integral at the clamp. The [test](tests/dterm.py) compares all output fields over 6,000 deterministic mixed-axis ticks against an independent integer controller and explicit motor extrema. It checks all twelve complex responses against the linear equations within 0.00002, counts limit events on both transient sequences and rejects short, empty, dead and frozen inputs. Both physical recordings also passed replay with `-fsanitize=undefined -fno-sanitize-recover=all`.
