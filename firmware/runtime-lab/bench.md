# SCR1 and EPIC bench record, 2026-12-25

> **Runtime Lab · isolated experiment.** [Experiment index](../../docs/experiments/README.md) · [Integrated Flight Core results](../../docs/verification/README.md)

dxstortedkid · GPL-3.0-only · [Runtime lab](README.md)

## Setup

One Elbear ACE UNO rev. 1.1.0, USB serial CH340, 115200 baud 8N1.
The operator confirmed the ESCs and propulsion supply were disconnected.
There was no radio input or actuator driver in the images. The board stayed
powered during USB uploads and serial port reopens. Treat these runs as
serial starts. Cold power-on and watchdog recovery remain untested.

The three original images used revision `bfc7190`, PlatformIO MIK32 0.6.0,
SDK 0.3.0 and RISC-V GCC 13.2.0. Use the [capture procedure](README.md#board-capture)
and keep raw logs local. The original 500 Hz pilot group was excluded
before recording ten consecutive groups per environment. No complete
groups were discarded from the subsequent captures. Each group consists
of three two-second windows. Each window starts at a fixed timer phase
and crosses the low-word wrap. USART0 transmits results between windows.

## Timer service and foreground delay

The [predictions](README.md#method) separate a blocked foreground from
blocked timer service. In every window the end-of-window clock selector
reported OSC32M and the startup divider checks passed. There were no
early entries or timeouts. All observed counts matched the predictions.

| Hz | Trial | Periods / IRQ / dispatch per window | IRQ lateness (µs) | Dispatch lateness (µs) | Span above 64,000,000 cycles |
| ---: | --- | --- | --- | --- | --- |
| 500 | Baseline | 1000 / 1000 / 1000 | 1 | 9 | 393 / 393 / 481 |
| 500 | Busy | 1000 / 1000 / 998 | 1 | 1011 / 1011 / 1013 | 395 / 399 / 399 |
| 500 | Masked | 1000 / 998 / 998 | 5011 | 1019 | 399 |
| 1000 | Baseline | 2000 / 2000 / 2000 | 1 | 9 | 398 / 398 / 485 |
| 1000 | Busy | 2000 / 2000 / 1998 | 1 | 511 / 511 / 513 | 390 / 390 / 397 |
| 1000 | Masked | 2000 / 1998 / 1998 | 2511 | 519 | 390 |

Triples in the final three columns are minimum / median / maximum across
ten window reports. Single numbers were identical across all ten. The
nearest-rank 99th percentile equals the maximum for ten reports. Each
lateness report is itself a window maximum with 1 µs resolution. The IRQ
reference is the oldest due deadline; the dispatch reference is the newest
consumed deadline. A masked delay of 3.5 periods therefore produces about
2.5 periods of IRQ lateness and 0.5 periods of dispatch lateness. Two
periods are accounted for without extra foreground work in that window.

The maximum instrumented timer body was 182 cycles in every timer-only
window (5.6875 µs at nominal 32 MHz). This interval includes instrumentation
and the final release path can disable interrupts. It excludes entry,
register saves, the final maximum update, restores and return. It cannot
establish typical ISR cost, total CPU occupancy or interrupt latency.
The timer and cycle counter share a clock. Frequency accuracy needs an
independent reference. The foreground was otherwise idle, with no SPI,
receiver, estimator, controller or concurrent DMA transfers.

## Foreground period variation

Window maxima alone cannot describe the distribution of successive
dispatch intervals. Two separate [instrumented builds](README.md#foreground-period-measurement)
from `25bf6a4` recorded ten two-second baseline windows per rate. Static
SRAM including alignment was 5,272 and 9,272 bytes, respectively. The
linked handlers retained the 48-byte frame. Relative to the matching
timer-only image, five `gp` offsets changed in the handler; the referenced
addresses and instruction sequence were unchanged. The added `mcycle`
read, indexing and store occur in the foreground. Their overhead was
included in the experiment and was not calibrated separately.

All 30,000 releases were dispatched. The first dispatch in each window
has no preceding interval. No difference spans the UART reporting gap.
For each within-window interval subtract the nominal cycle count and
take the absolute value before computing error percentiles.

| Hz | Intervals | Period in cycles (min / median / p99 / max) | Absolute error in cycles (min / median / p99 / max) | Maximum absolute error at 32 MHz |
| ---: | ---: | --- | --- | ---: |
| 500 | 9,990 | 63994 / 63996 / 64011 / 64012 | 2 / 4 / 11 / 12 | 0.375 µs |
| 1000 | 19,990 | 31990 / 31994 / 32007 / 32008 | 0 / 7 / 7 / 10 | 0.3125 µs |

The observed range was 18 cycles peak to peak at both rates. At 1 kHz,
19,969 intervals were either 31,993 or 32,007 cycles. These observations
are correlated. They do not establish an advantage for either rate under
flight workloads.

In the first instrumented window at each rate the maximum dispatch delay
was 12 µs, then 9 µs in each remaining window. The cause of the difference
is unresolved. Preserve the first window in subsequent runs. IRQ lateness
and instrumented body maxima remained 1 µs and 182 cycles respectively.
The instrumented timestamp precedes the `MTIME` read used for the dispatch
delay. A nearly constant delay contributes little to interval variation.

## External service and accounting

The [EPIC results](epic.md#board-results-2026-12-25) cover 30 additional
windows. Across the five images, 110 windows accounted for 150,000 timer
periods, 149,960 productive timer interrupts and 149,920 dispatches.
The deliberately injected delays account for both differences:
40 releases were folded into delayed timer service and 40 notifications
were coalesced by the busy foreground. No unplanned count discrepancy,
early timer entry or timeout was observed.

## Capture identification

Local logs use the name `2026-12-25-<environment>.log` and retain CRLF
line endings. The digests identify the recorded runs. A repeat can produce
different values. For example, replay the 1 kHz period measurements with
`python tests/bench.py jitter-1000 2026-12-25-jitter-1000.log`.

| Environment | SHA-256 of local capture |
| --- | --- |
| `scr1-500` | `7b8bbcbd06cd3a5a0dfdf87adc2680e593c5708302abeb732167ad020a379b32` |
| `scr1-1000` | `b049e6459988d652f8264ef3ddfb1bd8209026020b9be27817d17d36302cf331` |
| `epic-500` | `008d3bc37d904fe4880345c424206d6f95eae834912d1d2568dab560b6a179fd` |
| `jitter-500` | `e7d21cafd52faf73a8ac8aa397194e42b0d611a0ae2fb5ee839f74f8d1b4475d` |
| `jitter-1000` | `e9d4ba27ea4246cc2d8779bb1d210dbfd5adab8642dfb3112c7ea1e735047859` |
