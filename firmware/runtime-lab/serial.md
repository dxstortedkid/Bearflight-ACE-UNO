# Serial reception during interrupt masking and DMA rearm

> **Runtime Lab · isolated experiment.** [Experiment index](../../docs/experiments/README.md) · [Integrated Flight Core results](../../docs/verification/README.md)

dxstortedkid · GPL-3.0-only · [Roadmap stage 05](../../docs/experiments/irq-roadmap.md)

## Question

How much uninterrupted time may the CPU spend elsewhere while bytes arrive?
Separate loss at RXDATA, loss at a full queue and rejection of an intact
but late frame. This experiment runs on the host. USART1 remains disabled
in every lab image.

## Model

[M, table 4 and pp. 47, 50; E, §12.1.1](../../docs/architecture/irq-study.md#hardware-evidence)
describe USART1 DMA request 1, `DMAR`, `RXNE` and `ORE`. Reading `RXDATA`
clears `RXNE`. A write attempt while data are pending raises `ORE`. The
[test](tests/serial.c) represents one unread byte and counts each collision
as one loss, retaining the older byte. A simultaneous read and arrival is
counted as a collision. Actual tie ordering, the retained value and the
number of observable flag transitions require a bench trace.

Each burst contains 52 consecutive 8N1 bytes. Use the peer rate, with an
exact integer time unit of 1/252 µs. A read takes an assumed 2 µs from the
later of byte arrival or service becoming available. This choice isolates
the effect of the gap; it is not a measured cost for either transport.

- **IRQ:** start with an empty register. Block service once at the start
  and sweep the first byte completion over one byte interval, one time unit
  per step. Check each run against the number of further bytes completed by
  the time of the first read.
- **DMA:** start the rearm gap at the preceding block's final read, 2 µs
  after its last byte arrived. The next byte completes one byte interval
  minus 2 µs later. This fixes the phase. An already active, uncontended
  DMA channel is represented by a zero gap even when CPU IRQs are masked.
- **Queue:** the consumer is suspended through the final read. Compare 32
  and 64 usable slots. These capacities are test values.

## Host results

The IRQ columns count phases with at least one collision. DMA columns
count lost bytes at one block boundary. These counts do not estimate the
probability of a fault on an aircraft.

| Gap (µs) | IRQ 115200 (of 21875) | IRQ 420000 (of 6000) | DMA 115200 | DMA 420000 |
| ---: | ---: | ---: | ---: | ---: |
| 0 | 0 | 0 | 0 | 0 |
| 20 | 0 | 0 | 0 | 0 |
| 24 | 0 | 553 | 0 | 0 |
| 40 | 0 | 4585 | 0 | 0 |
| 53⅓ | 0 | 6000 | 0 | 1 |
| 90 | 1310 | 6000 | 0 | 2 |

At 420000 baud, a 53⅓ µs mask (the wire time of 16 bits at 300 kbit/s)
lost one or two bytes in every tested phase. This result applies to a
continuous burst overlapping the mask. No DShot hardware was exercised.
Timer-driven output could remove this mask. Verify DMA channel availability,
bus contention and output cessation independently. A rearm delay of the
same duration also lost data in this model.

With immediate service, a 32-slot queue discarded 20 bytes at both rates
despite zero hardware overruns. A 64-slot queue held both frames. At 420000
baud the first frame was already 621 µs old when the second readout ended,
using whole microsecond timestamps. With a synthetic 500 µs expiry, only
the second frame passed the [foreground age check](src/foreground.h).

## Frame checks

The [candidate filter](src/crsf_lab.h) expects an intact, delimited serial
frame with sync `0xC8`, type `0x16` and at least 22 payload bytes. Check
the declared length and CRC-8 with polynomial `0xD5` over type and full
payload, including extensions, per the [TBS specification](https://github.com/tbs-fpv/tbs-crsf-spec/blob/a73f7dc5386e5b8744aa4a23b3af5354ee0d4c92/crsf.md).
The fixture uses payload bytes `00` through `15` hexadecimal and CRC `8D`,
computed separately by polynomial division. All 208 single-bit changes,
26 truncated prefixes, a reported discontinuity, a different type with
valid CRC and a damaged extension were rejected. A rejected frame did
not extend the previous command deadline.

This covers one serial profile and known frame boundaries. Stream recovery,
channel decoding, command validation, RF failsafe behavior and authorization
remain separate work. See the [receiver proposal](../../docs/hardware/receiver-options.md).

## Target checks still required

Measure worst RXDATA read delay, DMA rearm time, partial block delivery,
queue occupancy and command age under simultaneous timer and bus activity.
The documented `IDLE` condition includes `RXNE`; DMA may already have
cleared it. Verify this case with short bursts before depending on an idle
interrupt to deliver the final bytes. Disable the channel before changing
configuration. On a discontinuity, discard partial state and resynchronize.
No receiver, target DMA driver or physical signal is needed for this test.

## Reproduction

From `firmware/runtime-lab`:

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -pedantic -fsanitize=undefined -fno-sanitize-recover=all -Isrc tests/serial.c -o /tmp/bf-serial
/tmp/bf-serial
```
