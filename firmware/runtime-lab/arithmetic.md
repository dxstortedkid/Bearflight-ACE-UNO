# Arithmetic on MIK32 Amur

> **Runtime Lab · isolated experiment.** [Experiment index](../../docs/experiments/README.md) · [Integrated Flight Core results](../../docs/verification/README.md)

dxstortedkid · GPL-3.0-only · 2026-12-25 · [Estimation preparation](../../docs/experiments/irq-roadmap.md)

## Objective

Compare arithmetic error, elapsed cycles, SRAM and image size on identical
inputs before selecting a representation for each flight function. The
experiments use no flight gains, calibration, receiver or physical outputs.
See the [hardware source index](../../docs/architecture/irq-study.md#hardware-evidence).

M pp. 4–6 specifies a three-stage RV32IMC core, 32 MHz maximum clock and
16 KiB SRAM. M pp. 200–203 describes the SPIFI cache. The M extension
supports integer multiplication and division. The target ISA has no F
extension. See S §3.2.4.14 for `mcycle`. E was reviewed for core and
interrupt limitations; this isolated fixture keeps interrupts masked.
B p. 2 identifies the diagnostic UART route. The Elbear-specific setup
is confined to the existing lab entry point and console.

## Experiment

Each isolated image processes the same 2,048 synthetic observations. The repeated
intervals are 500, 1000, 1500 and 1000 µs. They exercise time scaling;
the benchmark itself runs continuously with no timer deadlines. Let
`x = 0.5 - abs(i % 256 - 128) / 128` and `y = 0.625 + x / 8`. The vector
is `(x, y, 0.25)`. The first 1,024 rates are `(0, 0, 1/256)` rad/s.
The second half uses `(x, 0.25, -0.375)` rad/s. Inputs use exact multiples
of 1/16384 before conversion and time stays in integer microseconds.

| Image suffix | Scalar path | Vector and attitude |
| --- | --- | --- |
| `int` | Signed int32 in thousandths | Same |
| `q15` | Signed int16 with 15 fractional bits | Same |
| `q16` | Signed int32 with 16 fractional bits | Same |
| `q31` | Signed int32 with 31 fractional bits | Same |
| `float` | Software binary32 | Same |
| `mixed` | Q16.16 | Convert Q16.16 inputs to binary32 inside each kernel |
| `ram` | Q31 | Q31 pipeline and normalization in SRAM |

The [numeric primitives](src/numeric.h) restrict application values to
the normalized domain. Signed Q15 and Q31 use the largest positive code
for +1. Fixed-point operations widen to int64, round ties away from zero,
and clamp the result. The integer square root uses 32 restoring rounds
and rounds to the nearest integer. Reject zero divisors and zero norms.
The floating path uses `sqrtf` with contraction disabled. The baseline
prioritizes simple checked intermediate ranges; timings depend on these
implementations and compiler choices. The normalized test inputs and
intermediate width assumptions are part of the fixture. Rate in rad/s can
exceed unity in practice; a real gyro path needs explicit physical scaling,
range tests and headroom before adopting a fixed format.

The [workloads](src/math_kernels.h) measure bounded scalar multiplication
and division, a first-order smoother `f += (x - f)/8`, 3D normalization,
a scalar-first Euler quaternion step `normalize(q + q*(0, rate*dt/2))`
and one synthetic PID axis. The PID input is `f`, its integral accumulates
`f*dt` with a ±0.25 bound and the output is `f/2 + I + 0.000125*delta_f/dt`,
limited to ±1. The filter coefficient is constant across the variable
intervals. These are arithmetic probes; their dynamics have no flight
validation.

The [fixture](src/math_lab.h) times each kernel with two cycle reads. A
separate state runs filter, vector, quaternion and PID in one interval for
the pipeline result. It excludes stimulus generation, scalar probes,
checking, reporting and all sensor I/O. The separately measured pipeline
and individual kernels must produce identical state at every step. Report
the first cost, sum and peak across all inputs. The empty bracket measures
instrumentation. Calls, argument setup, branches, software helpers and cache
effects remain in the measured interval. There is no cache flush. A first
call is not a controlled cold-cache measurement.

## Accuracy checks

The [independent Python model](tests/math_study.py) uses binary64, the
unquantized inputs, a matrix form of the quaternion product and Euclidean
normalization. Orientation error accounts for equivalent signs and removes
norm error before measuring the angle. Norm error is reported separately.
This tests agreement with the discrete equation, without assuming that
Euler integration reproduces continuous dynamics exactly.

The [host harness](tests/math_trace.c) emits 12 words per step and tests
clamping, zero division, zero length and integral limits. The fixed builds
also check integer square-root boundaries. GCC and Clang traces matched
the pinned signatures. Running the linked `math_run` entries under Unicorn
RV32 yielded the same signatures. The emulator initializes SRAM, loadable
sections, stack and global pointer directly. It bypasses startup and
peripherals. No elapsed time from emulation is used.

| Format | Peak filter error | Peak vector L2 error | Peak PID error | Orientation error at 1.024 s (°) | Peak orientation error (°) |
| --- | ---: | ---: | ---: | ---: | ---: |
| int | 3.19e-3 | 1.47e-3 | 1.32e-2 | 0.229183 | 26.2504 |
| Q15 | 1.22e-4 | 3.94e-5 | 1.30e-4 | 0.229183 | 0.237126 |
| Q16.16 | 6.10e-5 | 2.18e-5 | 1.39e-4 | 0.229183 | 0.229183 |
| Q31 | 1.00e-9 | 5.11e-10 | 1.54e-9 | 1.65e-5 | 2.36e-5 |
| float | 1.17e-7 | 1.01e-7 | 7.92e-8 | 1.77e-7 | 4.69e-5 |
| mixed | 6.10e-5 | 1.01e-7 | 1.39e-4 | 1.77e-7 | 4.69e-5 |

At the slow rate, even the largest half-angle increment is approximately
2.93e-6. This is below half a Q16.16 LSB. Quantizing each increment before
accumulation loses the entire 0.229° motion in the first three profiles.
A quaternion can have unit norm while its direction is wrong. Retain
greater precision through the update or preserve the fractional residual.

Two additional host-only probes (`724dc21`) use the same kernels outside the timed
trace. At 1/256 rad/s about Z for 100,000 steps of 1 ms, the discrete
reference angle is `2 * 100000 * atan(0.001 / 512)` radians. The final
angular errors were 22.3812° for thousandths, Q15 and Q16.16, 0.001584°
for Q31 and 0.001396° for both binary32 attitude paths. These results
exclude sensor bias, time uncertainty and physical drift.

For `(1, -1, 0) / 16384`, the thousandths conversion produced zero and
normalization failed as expected. Q15 and Q16.16 produced lengths of
0.942795 and 0.942816 after normalization. Rounding the square root to
3 or 6 counts introduced substantial relative error. Q31 returned
0.999998921 and the binary32 paths returned 0.999999983. Check vector
validity in physical units before normalizing, and preserve precision in
the length calculation. A zero check alone cannot establish reliability.
The host regression limits of 0.1° and 1e-5 absolute length error for
the higher-precision paths apply only to these two fixtures.

## Isolated board measurements

Revision `0769ae5`, Elbear ACE UNO rev. 1.1.0, [serial-reset bench](bench.md#setup), nominal
32 MHz, RISC-V GCC 13.2.0. All three consecutive runs of each image
produced identical records. In each row the median and maximum of the
three reported peaks coincide. Individual execution times are summarized
by their mean and maximum; no per-input percentiles were recorded.
All 21 records passed the host signature and state checks.

| Image | Peak multiply | Peak divide | Peak filter | Peak vector | Peak quaternion | Peak PID | Pipeline mean / peak (cycles) | Peak (µs) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `int` | 2389 | 2925 | 771 | 6689 | 15864 | 4507 | 25642 / 26968 | 842.75 |
| `q15` | 652 | 3006 | 913 | 6875 | 16785 | 4255 | 25942 / 28210 | 881.56 |
| `q16` | 755 | 2806 | 677 | 7543 | 15910 | 5030 | 24760 / 26160 | 817.50 |
| `q31` | 648 | 2429 | 771 | 6564 | 15636 | 4039 | 26142 / 27085 | 846.41 |
| `float` | 4206 | 4620 | 8486 | 27879 | 91212 | 25779 | 136660 / 151208 | 4725.25 |
| `mixed` | 559 | 2862 | 747 | 32481 | 90479 | 4501 | 114194 / 128431 | 4013.47 |
| `ram` | 588 | 2449 | 150 | 2549 | 5024 | 1316 | 7222 / 7986 | 249.56 |

These are complete kernel costs. They include scaling, saturation, calls
and fetches. Treating the first two columns as instruction latencies
would be incorrect. The empty bracket cost 1–2 cycles except for `q31`
where it cost 71. Layout-dependent fetch stalls are a possible cause.
No constant overhead was subtracted. The linked binary shows `mul` and
`mulh` for wide Q31 multiplication, `__divdi3` for signed wide divisions,
and software helpers including `__mulsf3`, `__divsf3` and `sqrtf` for
binary32. Even Q15 uses widened intermediates in this implementation.

| Image | ELF text + initialized data (bytes) | Static SRAM through `_end` (bytes) |
| --- | ---: | ---: |
| `int` | 7556 | 1376 |
| `q15` | 7768 | 1376 |
| `q16` | 7668 | 1376 |
| `q31` | 7720 | 1376 |
| `float` | 10112 | 1440 |
| `mixed` | 11404 | 1408 |
| `ram` | 7720 | 3696 |

ELF sizes include the fixture and runtime helpers. Static SRAM includes
alignment and copied code; stack usage is separate. The SRAM variant
moves six functions: filter, vector, normalization, quaternion, PID and
pipeline. The individual multiply and divide probes and `__divdi3`
remain in SPIFI. The `.ram_text` section grew from 604 to 2,920 bytes.
Both Q31 profiles produced signature `3995496570`. Locating the pipeline
in SRAM reduced the observed peak by 70.5% for 2,320 additional static
bytes. The compiler can change call encodings and layout. The working set
is larger than the 1 KiB SPIFI cache; this test measures the net effect
of placement without counting cache misses. The [earlier small arithmetic
loop](load.md) yielded a different result.

## Budget under real sensor polling

The [observation gate](freshness.md) released the Q31 SRAM workload after
a real MPU-6500 ready indication. The first accepted result seeded the
clock in every window. The arithmetic uses synthetic rates and intervals
indexed by completed step count. The measured gyro Z word and completion
interval feed the existing virtual signature. No estimator or control output is
connected to the airframe. Fault injection is disabled; all three trial
indices repeat the same workload. Record five groups, 15 two-second
windows per image, with the MPU configured at 1 kHz.

| Poll rate | Dispatches | Ready | Steps | Mean / peak arithmetic (µs) | Peak finish (µs) | Late finishes |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1 kHz | 30000 | 29934 | 29919 | 326.75 / 359.44 | 695 | 0 |
| 2 kHz | 60000 | 29988 | 29973 | 327.32 / 353.41 | 853 | 32963 |

`math_sum` and `math_peak` include stimulus generation and any timer
interference during calculation. The integrated image also has a different
code layout. Its cost cannot be inferred by adding isolated kernel peaks.
Both builds used 3,808 static SRAM bytes. Final Q31 quaternion Z and PID
command words agreed with the host at each window's actual step count.
There were no unexpected transport errors, expired observations or lost
dispatches. Step start intervals ranged from 1,000 to 1,958 µs at 1 kHz
and 638 to 1,501 µs at 2 kHz.

Disassembly of both `budget-*` ELFs shows frame sizes of 224, 128, 80,
16, 112 and 64 bytes on `main → run_window → offer → math_pipeline →
math_quat → normalize`. The linked `__divdi3` uses no additional frame.
This path accounts for 624 bytes, or 672 bytes with one 48-byte timer
handler frame, within the 1,024-byte linker reservation. The calculation
covers this call chain only. Stack high-water measurement remains open.

**The 2 kHz schedule failed in all 15 windows.** Window peaks were
852–853 µs (median 852 µs), with 2,179–2,209 late finishes per window
(median 2,198). The deadline applies to every poll, including empty polls
that start late after a long preceding calculation. Maximum dispatch
delay reached 371 µs. A timer publication could still be consumed while
its job finished beyond its 500 µs budget. The bench checker deliberately
returns a failure for this capture.

At 1 kHz all 15 window peaks were 695 µs. The remaining 305 µs at the
finish check is specific to this workload. It excludes a complete
three-axis controller, actual filter chain, receiver, actuator service
and other concurrent tasks. After testing, the original `imu-1000`
diagnostic was restored and 6,000 additional transfers passed.

### Decision

Use 1 kHz polling as the baseline for the next filter experiment. Carry
Q31 with widened intermediates and selected code in SRAM as a candidate
for normalized attitude work. Keep binary64 as the analysis reference.
Test Q16.16 and Q31 separately for filters; check coefficient range,
roundoff and low-amplitude limit cycles. Avoid rounding small increments
to Q15 or Q16.16 before accumulation. Recheck the integrated budget with
each added workload. The measured peaks apply to one board. Worst-case
bounds for flight remain unverified.

## Reproduction

From `firmware/runtime-lab`, use the [pinned packages](../../docs/development/environment.md)
and a host C11 compiler. The emulator is optional and requires `pyelftools`
and `unicorn==2.1.4`.

```sh
pio run -e math-int -e math-q15 -e math-q16 -e math-q31 -e math-float -e math-mixed -e math-ram
python tests/check_elf.py math-int math-q15 math-q16 math-q31 math-float math-mixed math-ram
python tests/math_study.py
python tests/math_study.py --cc clang
python tests/math_study.py --emulate
```

Follow the [USB bench procedure](README.md#board-capture). Use only USB
power and keep the ESCs, propulsion supply and receiver disconnected.
Upload one matching image at a time. For example, after loading `math-q31`:

```sh
python tests/math_study.py q31 --log q31.log --capture /dev/ttyUSB0
python tests/math_study.py q31 --log q31.log
```

Three complete records are required by default. Opening the port may
reset the board. The reader sends no commands and refuses to overwrite a
log. Retain any failed capture. Check the image identifier, clock, sample
count, signature, error count and timing fields before comparing results.
The 32-bit signature is a regression check; it cannot prove full trace
identity. A changed input or arithmetic rule requires a new comparison.

For the integrated test, first follow the [GY-91 wiring and identity
procedure](acquisition.md#procedure). Build both profiles, then flash
each matching image separately before its capture command. Preserve the
failed 2 kHz log for independent numerical replay.

```sh
pio run -e budget-1000 -e budget-2000 -e imu-1000
python tests/check_elf.py budget-1000 budget-2000
python tests/bench.py budget-1000 b1.log --groups 5 --capture /dev/ttyUSB0
python tests/math_study.py q31 --budget budget-1000 b1.log
python tests/bench.py budget-2000 b2.log --groups 5 --capture /dev/ttyUSB0
python tests/math_study.py q31 --budget budget-2000 b2.log
```

### Local captures

SHA-256 of `2026-12-25-<profile>.log`. The final row is the restoration
check. Raw UART records remain local.

```text
math-int          fbb97ec4e5839d930427952de5e2b58312cffe0f4ce4b14f68fa4f308abf0c4c
math-q15          3ef71b50a78d69a663a7574ac92de89b5ec18de1ff34b5eeb9f2381748d8da71
math-q16          2f8ff1f5ced8ff8b6aea62ef6f1f02ed9bc48b9b08d7d4a331ba73b6eb3609d3
math-q31          f57871a14bc48430e8dce37c698f56da4c87bd07b25f1cc5bdedf7c75c3eac95
math-float        88be205a6521dc3fea12912198d2889d9d877ee82ab20839560911a31b5933f9
math-mixed        942dfb2e83b822d6d1e0bc7725682087da47d359591046c1dd6329ccd2ea0422
math-ram          08438108065ca35769c2019af6cd7160a1640d0ae8aba860dcc73135942d6385
budget-1000       4dae374531ab6c3f02888cb41839bd500c191d20e82f90a4c31b13274130a4dd
budget-2000       4da025bb72d66627f8249b925b14846a5a28bf826f9f65e93fb125d1b75fc363
post-math-imu-1000 b8f1052f5beef6a82af525d312477e99e1cce7d0e048ba79549bc4d5125ffac9
```
