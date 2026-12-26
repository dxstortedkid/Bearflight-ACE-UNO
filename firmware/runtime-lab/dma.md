# Paired SPI DMA on MIK32 Amur

> **Runtime Lab · isolated experiment.** [Experiment index](../../docs/experiments/README.md) · [Integrated Flight Core results](../../docs/verification/README.md)

dxstortedkid · GPL-3.0-only · 2026-12-25 · [Stage 06](../../docs/experiments/irq-roadmap.md)

## Questions

How long does a foreground job take if two DMA channels serve a 16-byte
SPI burst? How much independent computation can run before the last byte
arrives? Can a short timeout interrupt an active read and leave the
controller usable? Does a third channel change the result?

## Chip constraints

References M, E and B are listed in the [hardware study](../../docs/architecture/irq-study.md#hardware-evidence).
The [polling experiment](acquisition.md) gives the sensor register map,
clock setup and Elbear rev. 1.1.0 wiring. Retain mode 0, nominal 1 MHz,
D4 software select and inactive D8. Follow E §7.2 for P1.3. The MPU and
SCR1 timer both run at nominal 1 kHz from independent clocks.

| Source | Consequence for this fixture |
| --- | --- |
| M pp. 11, 14–17 | Four channels share a DMA master. An equal priority favors the lower channel number. Give RX the highest priority to drain the FIFO, TX the next priority, and the optional SRAM copy the lowest. Channel numbers here are zero-based, as in table 12 and SDK arrays. |
| M tables 5–12, E §12.1.1 | Access the DMA registers at `0x40000` with 32-bit operations. Check `READY`, explicitly disable before changing descriptors, then write complete configuration words. `CFG` has different read semantics. No read-modify-write. |
| M pp. 170–171 | SPI1 DMA request 4 is independent of SPI interrupt masks. Use byte transfers and one-byte bursts. Read from fixed `0x83420`, write to fixed `0x8341c`, increment SRAM addresses only. The one-byte example uses `LEN=0`; table 8 gives `LEN=15` for 16 bytes. |
| M tables 8, 12 and 85 | The length counter can advance before a write completes. Wait for both channels ready, check both bus error bits and each SPI status snapshot, require bus idle and reject residual RX data. |

[Chip code](src/mik32_spi_dma.h) takes the DMA block, SPI instance and
request number. The [binding](src/elbear_gy91_dma.h) supplies the route and
select timing. The [experiment](src/dma_lab.h) owns its channels exclusively,
including on errors. The transport uses two distinct static SRAM buffers,
RISC-V I/O fences and a poisoned status byte (`0xff`) before starting.
Arm RX on channel 0 and require it to leave READY before enabling TX on
channel 1. The linked setup writes `0x00080057` and `0x0080002d` respectively.
The foreground checks completion. Only the timer interrupts the measurement.

## Method

Use the [serial-reset setup](bench.md#setup). Each group consists of three
two-second windows. Every dispatch reads `INT_STATUS` through `GYRO_ZOUT_L`
and performs the same [integer recurrence](load.md) in calls of 80 and 176
iterations. The two calls run even when the ready bit is clear in a
successful transaction. The first call has no sensor dependency.

| Trial | SPI service | Order of operations |
| ---: | --- | --- |
| 0 | CPU polling | Exchange and decode, then both calls |
| 1 | DMA, immediate wait | Launch, wait, decode, then both calls |
| 2 | DMA, overlap | Launch, first call, wait, decode, second call |

`setup` covers staging TX, poisoning RX, CS assertion and descriptor
programming through the return from launch. `wait` starts after the optional
first call and includes the busy check, completion loop and CS release.
`busy` counts RX channels still active at that check. `sample_cycles`
includes staging, return copy, decoding, any overlapped work and optional
copy checks. `work_cycles` covers the complete foreground job through the
last calculation. `finish_us` includes dispatch delay from the scheduled
release. These times are window maxima. They measure elapsed CPU cycles
or timer ticks, including instrumentation. They do not measure wire time,
conversion age or CPU sleep time.

Before each group, outside the timed windows, expire one DMA burst 32 µs
after launch. Require RX busy (`active=1`), disable TX then RX, disable SPI,
check both READY bits and SPI idle within a separate 100 µs loop budget,
and release CS. `abort` covers this cleanup through deselection. Reinitialize
SPI and read `WHO_AM_I` by DMA. Require `id=112` before running the group.
The three rows repeat the result of that **one** injection. Normal transfers
use a 400 µs budget from launch, including the overlapped computation.
Any unexpected error stops new acquisition until reset. Static buffers
remain allocated if hardware fails to stop.

## Initial comparison

Revision `04a2a15`, five groups per image. The first image used only
channels 0 and 1. The second started a 512-byte SRAM copy on channel 2
before every sample. Peaks below repeated in each of the five windows of
the corresponding trial. Each row represents 10,000 completed reads.

| Copy | Trial | Ready observations | Peak setup / wait (cycles) | Peak sample / work (cycles) | Peak finish (µs) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Off | 0 | 9970 | — | 6166 / 17655 | 564 |
| Off | 1 | 9985 | 1365 / 4470 | 7747 / 19226 | 614 |
| Off | 2 | 9975 | 1365 / 1065 | 7753 / 15935 | 511 |
| On | 0 | 9974 | — | 8233 / 19697 | 627 |
| On | 1 | 9974 | 1381 / 4454 | 10008 / 21256 | 676 |
| On | 2 | 9975 | 1381 / 928 | 10136 / 18270 | 583 |

All 60,000 dispatches completed before the next deadline. RX was still
busy at the check in all 40,000 DMA reads. All ten deliberate timeouts
passed the stop and identity checks. Cleanup took 717 cycles without
the copy code and 715 with it. No copy ran during injection. No claim
about the cost of arbitration can follow from the difference between
these images: their layouts differ and the first test counted completed
copies without checking simultaneous activity.

## Controlled comparison

Revision `14a824c`, `contend-1000`. Alternate five control groups with five
copy groups in one image, starting with the control. The addresses of code
and data stay fixed. For enabled copies, use 512 one-byte transfers from
SRAM to SRAM per dispatch. Check READY, bus status and a reset sentinel
at the last byte after every copy. Compare all 512 bytes after each loaded
window. Count `concurrent` when a single DMA status read immediately after
launch finds both RX and the copy busy. Measure the sum of sample and work
cycles in each window for means over **all** dispatches, including those
without a new observation.

| Copy | Trial | Ready / 10000 | Mean sample (µs) | Mean work (µs) | Peak setup / wait (cycles) | Peak sample / work (cycles) | Peak finish (µs) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Off | 0 | 9972 | 200.20 | 560.78 | — | 6407 / 17948 | 574 |
| Off | 1 | 9973 | 244.95 | 605.54 | 1365 / 4287 | 8049 / 19581 | 626 |
| Off | 2 | 9975 | 244.89 | 502.45 | 1365 / 983 | 8057 / 16292 | 523 |
| On | 0 | 9975 | 254.96 | 616.30 | — | 8159 / 19724 | 630 |
| On | 1 | 9975 | 306.21 | 667.55 | 1380 / 4286 | 10006 / 21562 | 687 |
| On | 2 | 9975 | 306.56 | 564.86 | 1380 / 886 | 10143 / 18402 | 589 |

Within each row the five window peaks were identical. Their median and
nearest-rank p99 equal the reported peak. No per-dispatch percentiles
were recorded. The three trials ran in fixed order; external clock drift
and phase were uncontrolled.

- All 60,000 timer releases had a dispatch and a completed transaction.
  No early entries, late finishes, timeouts inside the windows, SPI errors,
  unexpected status bits or DMA bus errors were reported. Maximum timer
  lateness was 1 µs, dispatch delay 11 µs and instrumented ISR duration
  182 cycles. Static SRAM including alignment was 2,436 bytes (`dma-1000`:
  1,400 bytes).
- All 30,000 copies completed. All 20,000 loaded DMA bursts showed both
  RX and copy busy after launch. All 40,000 DMA bursts still showed RX
  busy before waiting. The measurements include software copy setup,
  verification and contention. They cannot isolate AHB stall cycles.
- All ten injected timeouts found RX busy. Cleanup took 717 cycles
  (22.41 µs nominal), excluding reinitialization and the successful
  identity read. This covers one interruption phase on one board.
  Stuck hardware, invalid bus addresses and electrical faults were not
  injected on the target.
- There were 59,845 ready indications and a longest within-window gap of
  64,017 cycles between completed ready reads. The remaining 155 reads
  cannot establish the number of missed conversions. Timing of a physical
  data-ready edge remains unknown.

**Decision.** Retain bounded polling for the first observation-driven
prototype. It delivered the decoded sample sooner in these builds and
leaves all four DMA channels available. With a fixed independent 80-step
job, trial 2 reduced peak finish by 51 µs without the copy and 41 µs
with it relative to polling. A calculation that requires the new sample
cannot fill this interval. Reconsider DMA when a real independent task
and the UART and output channel requirements are known. Test a split
start/complete path separately before relying on CPU availability. No
DMA completion ISR, actual receiver or output engine ran here.

After testing, restore the previous `imu-1000` image to stop the periodic
fault injection. One verification group completed 6,000 transfers without
errors or deadline misses; peak finishes were 212, 551 and 887 µs.

## Local evidence

SHA-256 of the raw captures, in order: `2026-12-25-dma-1000.log`,
`2026-12-25-contend-1000.log` (initial comparison),
`2026-12-25-paired-contend-1000.log` (controlled comparison) and
`2026-12-25-post-dma-imu-1000.log` (restored image).

```text
3712fac685eff1fc901ac4c5d7aa31297fdbb0ba4f589a76076c691a13364343
f5a9a2c41cb72e254ed7913d5c869df169f5d155a4dd7f7993a43efb9415b5e5
7691e252a7474e530d48b17409628b2f6e0ad3cf2c919a5d863cbdd6ac85a9de
49c255bde0831a8c78227dded14de7030db5534884b6af75eb9ce1ad669a3f0b
```

## Reproduction

Follow the [MPU probe and wiring checks](acquisition.md#procedure) with
USB power only. Keep the receiver, ESCs and propulsion supply disconnected.
From `firmware/runtime-lab`:

```sh
sdk="${PLATFORMIO_CORE_DIR:-$HOME/.platformio}/packages/framework-mik32v2-sdk"
cc -std=c11 -O2 -Wall -Wextra -Werror -pedantic -fsanitize=undefined -fno-sanitize-recover=all -Isrc -I../shared -isystem "$sdk/shared/periphery" tests/dma.c -o /tmp/bf-dma
/tmp/bf-dma
pio run -e dma-1000 -e contend-1000
python tests/check_elf.py dma-1000 contend-1000
```

Upload one matching image at a time using the [board procedure](README.md#board-capture).
Use a new log name for each capture. Omit `--capture /dev/ttyUSB0` to replay.
The current `contend-1000` requires an even group count for equal exposure.
Use `04a2a15` and its checker with five groups for the original always-on
copy comparison. Both DMA profiles repeat the short timeout every group.

```sh
python tests/bench.py dma-1000 dma-1000.log --groups 5 --capture /dev/ttyUSB0
python tests/bench.py contend-1000 contend-1000.log --groups 10 --capture /dev/ttyUSB0
```

The [host test](tests/dma.c) checks 4,096 DMA status combinations,
unsigned cycle wrap, descriptors, stale READY, delayed bus idle, residual
RX and a failed stop. The passive register model cannot execute DMA.
The [ELF check](tests/check_elf.py) verifies buffer placement, matching
arithmetic instructions and the unchanged leaf trap path. Interpret
`error` using the [polling table](acquisition.md#failure-handling) plus
`0x2000` busy, `0x4000` bus fault, `0x8000` abort failure, `0x10000`
invalid launch and `0x20000` copy failure. Preserve failed captures.
