# Observation-driven virtual updates without an INT wire

> **Runtime Lab · isolated experiment.** [Experiment index](../../docs/experiments/README.md) · [Integrated Flight Core results](../../docs/verification/README.md)

dxstortedkid · GPL-3.0-only · 2026-12-25 · [Stage 07](../../docs/experiments/irq-roadmap.md)

## Question and hardware assumptions

Can the foreground consume a ready indication once, detect silence without
waiting for a sensor interrupt, and recover without integrating a gap?
Compare polling at 1 and 2 kHz with the same nominal 1 kHz sensor output.

Treat the current GY-91 harness as SPI-only. The MPU-6500 package has an
INT pin, but breakout access on this unit remains unconfirmed. No jumper,
D2 configuration or GPIO interrupt is required. The [candidate DRDY
route](acquisition.md#drdy-route-to-verify) remains optional for future hardware.

The [source index](../../docs/architecture/irq-study.md#hardware-evidence)
identifies MIK32 V2.2.3, the errata, SCR1 and the board schematic. Retain
the [timer handoff](README.md#method) and [SPI binding](acquisition.md#implementation-evidence),
including the P1.3 pull-up required by erratum 7.2. The sensor register
map §§4.19–4.21 distinguishes the internal ready bit from its propagation
to the pin. Set `INT_ENABLE=0` and `INT_PIN_CFG=0`. Read `INT_STATUS`
and all axes in one 16-byte mode-0 burst at nominal 1 MHz. Discard one
burst before arming each window to clear status accumulated during reporting.

## Timing and state

The timer ISR publishes a release count. The foreground consumes the most
recent release and runs supervision before and after the sensor operation,
including on an empty poll. The periodic release is independent of sensor
activity. Supervision still depends on foreground progress. A blocked CPU
requires separate watchdog coverage.

The [observation gate](../shared/observation.h) uses only unsigned timestamps
and job sequences. It has no chip or board dependency. The lab records:

- `target`: scheduled poll time; `completed`: time after SPI and decoding;
  `sequence`: the release index of this job. These refer to MCU activity.
  The sensor provides no per-conversion sequence in this burst.
- `dt_min/max`: intervals between accepted completion timestamps within
  an uninterrupted run. `gap_min/max`: intervals between consecutive
  virtual step starts within a run. `delay_us`: largest completion-to-step
  interval. `finish_us`: peak time from scheduled release to the final
  supervision check. All use the low SCR1 timer word at nominal 1 µs.
- `age_us`: maximum observed age since the last accepted completion while
  live, including the check that detects expiry. This excludes unknown
  sensor conversion, filtering and polling delays. Exact sample age and
  missed conversions require an independent reference.

The first ready observation establishes time. A later timely observation
releases one virtual calculation using `dt` and the raw gyro Z code. The
reported signature makes the calculation observable. Equal axis codes
are allowed. A repeated sequence, a timestamp outside the job interval
or a result presented at or beyond the next poll deadline cannot advance
the calculation. The checker balances ready indications against suppressed
results, late jobs, seeds and steps. A replay is an extra presentation of
an existing job, so it contributes no additional ready indication.

The expiry limit is three nominal sensor periods (3 ms), selected to
exercise a gap longer than the approximately 2 ms observed in earlier
polling tests. This is a lab stimulus parameter. On expiry the next
accepted observation only reseeds time. A transport fault blocks admission
until an explicit restart. No output permission or actuator exists.

## Experimental procedure

Run five groups of three two-second windows on each image. The low timer
word wraps after one second in every window.

| Trial | Intervention | Required outcome |
| ---: | --- | --- |
| 0 | Normal polling | One seed, no expiry, step on each subsequent ready result |
| 1 | Withhold ready results from 996 ms inclusive to 1004 ms exclusive, while continuing SPI | One expiry, then one new seed. No catch-up steps. |
| 2 | Present a ready job twice at or after 250 ms. Hold one ready job at or after 500 ms until the next release. At 1 s reduce the SPI exchange budget to 32 µs. | Reject one replay and one late job. Detect the timeout, reserve the next release for bus setup and a `WHO_AM_I` read, then reseed on fresh input. |

Trial 1 simulates silence at the software boundary. Trial 2 interrupts
a real read using a deadline shorter than its 128 µs nominal wire time.
The [fixture](src/fresh_lab.h) disables SPI on timeout and releases CS.
Only the designated timeout permits a restart. Any unexpected error
latches until reset. Identity alone cannot validate calibration, all
registers or continued operation after a sensor power cycle.

## Board evidence

Revision `c522e8e`, Elbear ACE UNO rev. 1.1.0, [serial-reset
bench](bench.md#setup), nominal OSC32M and unit bus divisors. Each row
combines five two-second windows. Ranges are extrema over the windows.
Finish times are the minimum, median and maximum of five window peaks;
nearest-rank p99 of those peaks equals the maximum.

| Poll Hz | Trial | Completed bursts | Ready | Virtual steps | Completion dt (µs) | Step gap (µs) | Finish (µs) |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1000 | 0 | 10000 | 9981 | 9976 | 978–1974 | 978–1975 | 294 / 313 / 313 |
| 1000 | 1 | 10000 | 9981 | 9932 | 978–1974 | 978–1974 | 310 / 310 / 310 |
| 1000 | 2 | 9990 | 9972 | 9957 | 954–2046 | 947–2054 | 350 / 350 / 350 |
| 2000 | 0 | 20000 | 9996 | 9991 | 490–1500 | 511–1501 | 322 / 326 / 326 |
| 2000 | 1 | 20000 | 9996 | 9946 | 490–1500 | 511–1501 | 320 / 324 / 324 |
| 2000 | 2 | 19990 | 9994 | 9979 | 488–1986 | 519–1986 | 330 / 331 / 331 |

All 90,000 timer releases had a foreground dispatch and a supervision
pass. The 89,980 completed bursts exclude ten interrupted reads and
ten releases used for identity checks. There were no unplanned transport
faults, early entries, window timeouts or deadline overruns. The maximum
ISR timer-read lateness was 1 µs. At 1 and 2 kHz respectively, peak
dispatch delays were 9 and 8 µs; instrumented ISR bodies peaked at 183
and 185 cycles. Both linked handlers remained leaf functions with
48-byte frames. Static SRAM use was 1,424 and 1,440 bytes.

In the ten silence windows, 39 ready results were withheld at 1 kHz and
40 at 2 kHz. Each window produced exactly one expiry. The last accepted
completion was 3,805 µs old at detection for 1 kHz and 3,308 µs for 2 kHz.
The 3 ms limit was crossed between foreground checks. Detection latency
must be budgeted separately from the age limit.

All ten replays and ten late jobs were rejected. All ten deliberate
timeouts were followed by a successful identity check and a new seed.
No window ended waiting for a new step. Across all windows the 59,920
ready results account for 79 withheld, ten late, 50 seeds and 59,781
virtual steps. Intervals spanning a reseed are excluded from both timing
ranges. The largest measured completion-to-step delay was 75 µs.

### Interpretation

For normal windows, polling twice as often reduced the longest observed
step interval by 474 µs, but also produced intervals as short as 511 µs.
This quantization makes a fixed 1 ms assumption about the measured
completion interval inappropriate. Neither the ready count nor the
distribution of completion intervals establishes sensor conversion times.
No comparison of absolute clock accuracy was made.

Keep both rates for workload tests. At 2 kHz the largest observed normal
finish left 174 µs in that poll period, compared with 687 µs at 1 kHz.
The virtual calculation is much smaller than a full estimator and
controller. A final rate requires measurements with real arithmetic and
background traffic. Access to INT is optional for the present design.

After the run, the previous `imu-1000` image was restored. A verification
group completed 6,000 bursts without errors or missed deadlines.
The local captures `2026-12-25-fresh-1000.log`, `2026-12-25-fresh-2000.log`
and `2026-12-25-post-fresh-imu-1000.log` have these SHA-256 digests in order:

```text
40d9da941861da99d1a45f6c94356e0463f22ace0e10ca2f092790329c771e3d
6c4842a0232f8374c905fb690a781dc10bed1176e4598ec8bff12d4f328d8c95
79e3dfafcad80eb060a8259e587c5ab502f83f11f4960e41d0b61eed899040bc
```

## Reproduction

Follow the [wiring and identity checks](acquisition.md#procedure). Use USB
power only, with the receiver, ESCs and propulsion supply disconnected.
From `firmware/runtime-lab`:

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -pedantic -fsanitize=undefined -fno-sanitize-recover=all -Isrc -I../shared tests/observation.c -o /tmp/bf-observation
/tmp/bf-observation
pio run -e fresh-1000 -e fresh-2000 -e imu-1000
python tests/check_elf.py fresh-1000 fresh-2000
```

Use the [board capture procedure](README.md#board-capture) and upload the
matching image before each command. For offline replay omit `--capture`
and its port. These two images repeat fault injections every group.

```sh
python tests/bench.py fresh-1000 fresh-1000.log --groups 5 --capture /dev/ttyUSB0
python tests/bench.py fresh-2000 fresh-2000.log --groups 5 --capture /dev/ttyUSB0
```

The [host test](tests/observation.c) compares 200,000 releases with a
64-bit time reference. Boundary cases cover initial silence, deadline
equality, time and sequence wrap, replay, out-of-order results, recovery
and a blocked gate. Host checks cannot establish target timing.
