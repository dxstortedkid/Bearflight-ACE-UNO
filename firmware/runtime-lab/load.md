# Foreground load and code placement on MIK32

> **Runtime Lab · isolated experiment.** [Experiment index](../../docs/experiments/README.md) · [Integrated Flight Core results](../../docs/verification/README.md)

dxstortedkid · GPL-3.0-only · 2026-12-25 · [Stage 04](../../docs/experiments/irq-roadmap.md)

## Questions and method

Can the timer meet its schedule while the foreground falls behind? Can a
short, frequently repeated calculation recover the lost time by moving
from SPIFI to SRAM? [M, pp. 193–194 and 200–203](../../docs/architecture/irq-study.md#hardware-evidence)
describes SPIFI caching, prefetch and arbitration. The relative costs
depend on the actual instruction stream and working set.

Use the [same board and counters](bench.md#setup). For each image, record
five groups of three two-second windows. Start the unsigned 32-bit state
at 1. Each foreground dispatch performs 0, 512 or 1,536 dependent updates
of `x = (x ^ (x >> 13)) * 1664525 + 1013904223` in trials 0, 1 and 2.
This tests shift, XOR, multiplication, addition and branching. It represents
no particular estimator. There is deliberately no admission check.

`work_cycles` is the maximum interval around the calculation, including
any interrupt interference. `finish_us` is the largest time from the
latest consumed release to the post-work timer read. `late` counts finishes
at or beyond the next deadline. Time spent updating metrics follows that
read. Coalesced releases do not trigger repeated computations. The host
checks the final state against the **actual** number of dispatches and
checks the requested dispatch count separately. This distinction matters
when the foreground is overloaded.

## Initial load measurements

The original inlined workload (`87072ca`) produced the following results.
The repeat with `91d0f12` yielded byte-identical logs for both rates.
Counts are per window. Maxima refer to the five reported peaks per trial.

| Hz | Iterations | Timer IRQ | Dispatches | Late | Max work (cycles) | Max finish (µs) |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 500 | 0 | 1000 | 1000 | 0 | 81 | 15 |
| 500 | 512 | 1000 | 1000 | 0 | 20562 | 654 |
| 500 | 1536 | 1000 | 1000 | 0 | 61522 | 1934 |
| 1000 | 0 | 2000 | 2000 | 0 | 81 | 14 |
| 1000 | 512 | 2000 | 2000 | 0 | 20562 | 654 |
| 1000 | 1536 | 2000 | 1033 | 1033 | 61958 | 3179 |

At 1 kHz, the heavy workload exceeded the available 32,000 cycles. The
timer remained productive for all 2,000 releases. At 500 Hz the same
calculation left as little as 66 µs to the next deadline at the finish
read. Neither observation establishes sufficient margin for flight.

## Controlled placement comparison

Extract the calculation into a function with interprocedural optimization
disabled. Compare this pair separately from the inlined version. Check
the instruction encodings in both ELFs. The 42-byte function occupied
`0x800004d4` in SPIFI and `0x02000254` in SRAM. Both reported
`SPIFI_CONFIG.CTRL=0x4010ffff` (`CACHE_EN=1`, `PRFTCH_DIS=0`) and
`CLIMIT=65536`. These settings were read without reprogramming the cache.

| Placement at 1 kHz | Iterations | Max work (cycles) | Max finish (µs) | Dispatches / late |
| --- | ---: | ---: | ---: | ---: |
| SPIFI | 0 | 255 | 21 | 2000 / 0 |
| SRAM | 0 | 94 | 17 | 2000 / 0 |
| SPIFI | 512 | 21085 | 671 | 2000 / 0 |
| SRAM | 512 | 21086 | 673 | 2000 / 0 |
| SPIFI | 1536 | 63505 | 2985 | 1007 / 1007 |
| SRAM | 1536 | 63506 | 2985 | 1007 / 1007 |

All nonzero workload peaks were identical across five repetitions within
each profile and trial. The median zero-work SPIFI peak was 93 cycles.
The nearest-rank p99 of five values equals the maximum. All final states
matched the independent recurrence for the work completed.

The SRAM version showed no improvement on the repeated calculation.
Call sites, branch distances and data layout may differ. There was no
cache eviction test, DMA contention or separate measurement of multiplication
latency. Keep the trap path in SRAM. Require measurements of the specific
foreground code before allocating more SRAM to it.

## Reproduction

From `firmware/runtime-lab`, use `91d0f12` for the placement comparison
and the latest inlined profiles. The initial load images preceded the
extraction of the common calculation.

```sh
pio run -e load-500 -e load-1000 -e flash-1000 -e ram-1000
python tests/check_elf.py load-500 load-1000 flash-1000 ram-1000
```

Follow the [upload and capture procedure](README.md#board-capture) for
each image. Example after loading `flash-1000`:

```sh
python tests/bench.py flash-1000 flash-1000.log --groups 5 --capture /dev/ttyUSB0
python tests/bench.py flash-1000 flash-1000.log --groups 5
```

The checker returns a nonzero status on a deadline violation, including
the intentionally excessive 1 kHz workload. Inspect the affected trial
and retain that result. A state mismatch, early entry or timeout requires
separate investigation. Rebuilding after editing `platformio.ini` can
remove other environments' HEX files. Build all required environments
together before uploading.

The local captures are `2026-12-25-final-load-500.log`,
`2026-12-25-final-load-1000.log`, `2026-12-25-flash-1000.log` and
`2026-12-25-ram-1000.log`. Their SHA-256 digests in this order are:

```text
6b230a6576abf3f18e2aa6a9028d297cf48db59f4941f1b883557dda2f990745
e2ae3b9a408160d41729276d07d54ea9dbfcc105c6fcf155b8c8fec5a658f89c
341e5b274913b0cf18629e3ede9d132a6e30ecfbf0c29d063978dd952ba08172
6c20e8270fca1f96bc4b8794674bd7ed228b801a4cf1586bfae2684c4d832870
```
