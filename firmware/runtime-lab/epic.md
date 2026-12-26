# External interrupts: bounded service and source isolation

> **Runtime Lab · isolated experiment.** [Experiment index](../../docs/experiments/README.md) · [Integrated Flight Core results](../../docs/verification/README.md)

dxstortedkid · GPL-3.0-only · [Roadmap stage 03](../../docs/experiments/irq-roadmap.md)

## Question

Can a pending level prevent a timer release from reaching the foreground
when the core repeatedly enters the external trap? A short handler alone
places no bound on the number of consecutive entries. This study tests a
local mask followed by a separate limit on total entries.

## Method

The [dispatcher](src/epic_lab.h) takes one `RAW_STATUS` snapshot per entry
and intersects it with the software mask of **owned, enabled** sources.
On MIK32V2 the SDK checks raw status for both USART0 and GPIO. The timer
uses a separate SCR1 cause. See [M, tables 71–79 and 101–102; E, §3.1](../../docs/architecture/irq-study.md#hardware-evidence).

1. D2 (P0.10) uses GPIO IRQ line 2, mux 1, rising edge and pull-down.
   The complete mux word is maintained in software because hardware readback
   omits bits 8–31. The edge latch drives EPIC level line 5. Clear only a
   sampled D2 latch; count a GPIO request without that latch separately.
2. USART0 uses EPIC level line 1. Its TX-empty interrupt can be disabled
   once serviced or deliberately left enabled. No data are sent by the ISR.
3. Handle both bits in the same pass, mask any source seen three times
   since the last foreground timer dispatch, then acknowledge only the
   sampled bits at EPIC. There is no drain loop. A masked source stays
   isolated until the next trial. Its raw level may remain asserted.
4. On the eighth external entry, including empty snapshots, clear only
   `mie.MEIE`. `mie.MTIE` remains available to the timer. The foreground
   resets the burst counters with interrupts briefly disabled after each
   dispatch. It never restores isolated inputs within that window.

Three and eight are **diagnostic limits** for a single TX request and slow
test edges. A legitimate burst can cross them. At 420000 baud up to 84
byte intervals fit in 2 ms. Reusing these limits for a receiver would
discard valid traffic. The serial experiment needs a separate service policy.

The [host test](tests/epic.c) uses SDK register structures in memory.
It enumerates the four raw input combinations at each of eight entries
and checks writes against independent occurrence counters. Unrelated raw
bits and another GPIO latch are present throughout. A second model holds
TX empty and delivers external traps before each due timer event until
the level is masked or external interrupts are stopped. One D2 edge is
present per timer period. This is a conservative ordering assumption,
without an estimate of elapsed CPU cycles.

## Software results

All 65,536 sequences (524,288 entries), mux updates and missing-latch checks
passed. The two fault trials produced the following counts:

| Simulated mask | Largest burst | TX requests serviced | Empty entries | D2 latches serviced | Foreground dispatches |
| --- | ---: | ---: | ---: | ---: | ---: |
| Effective | 3 | 3 | 0 | 1000 | 1000 |
| Ignored by model | 8 | 3 | 5 | 1 | 1000 |

The local mask preserves service for the other line. If hardware masking
fails, stopping external interrupts preserves timer progress at the cost
of all subsequent external inputs. In this case input validity must expire
even while the foreground continues to execute. The model checks register
write values; real deassertion latency and edges coincident with clearing
require hardware tests. Multiple edges can share one latch.

For `epic-500` the linked handler is in SRAM at `0x02000158`, contains no
calls, saves nine registers and reserves a 48-byte frame. `.ram_text` spans
856 bytes; static SRAM including padding spans 1,592 bytes. The two default
timer-only HEX files matched the pre-experiment files byte for byte.

## Reproduction

From `firmware/runtime-lab` with the [vendor bundle](../../docs/development/environment.md):

```sh
sdk="${PLATFORMIO_CORE_DIR:-$HOME/.platformio}/packages/framework-mik32v2-sdk"
cc -std=c11 -O2 -Wall -Wextra -Werror -pedantic -fsanitize=undefined -fno-sanitize-recover=all -Isrc -I../shared -isystem "$sdk/shared/periphery" tests/epic.c -o /tmp/bf-epic
/tmp/bf-epic
pio run -e scr1-500 -e scr1-1000 -e epic-500
python tests/check_elf.py scr1-500 scr1-1000 epic-500
```

## Bench procedure and unresolved cases

Record the [two timer baselines](README.md) first.
The optional `epic-500` image is for a bench run on USB power with receiver,
propulsion and ESCs disconnected. Start with D2 open. The only configured
external inputs are D2 and the internal TX-empty condition. USART0 reports
at 115200 baud between windows. The image owns EPIC and GPIO IRQ globally.

| `trial` | Stimulus | Prediction with D2 open, assuming a held TX-empty level |
| ---: | --- | --- |
| 0 | No TX interrupt | `tx=0`, `isolated=0` |
| 1 | Enable TX interrupt and remove it on service | `tx=1`, `isolated=0` |
| 2 | Leave TX interrupt enabled | `tx=3`, `isolated=2`, `stopped=0` |

Record `ext` (all entries), `peak` (largest burst), `both`, `empty`,
`no_latch`, `edges`, `isolated` (decimal bitmask), `stopped` (MEIE cutoff)
and `ext_cycles` (maximum instrumented body cycles). Timer fields retain
their [baseline meanings](README.md#measurements-and-interpretation).

If `tx=0` in trial 1 or 2, verify whether enabling TXEIE on an already
empty transmitter asserts the level. An absent stimulus cannot validate
containment. If `empty` or `no_latch` grows, inspect pending propagation and
clear order. If `stopped=1`, treat subsequent external inputs as unavailable.
For a separate D2 run use a slow 0–3.3 V pulse source with common ground
and independently count edges inside each window. Check `both` before
claiming a simultaneous hardware event. Do not infer sensor sample count
from the number of GPIO interrupts.

## Board results, 2026-12-25

The [serial-start experiment](bench.md#setup) reproduced all three predicted
TX counts and masks in ten consecutive groups without an external pulse
source. Every window had `source=0`, `periods=irq=dispatch=1000`,
`early=timeout=0`, `irq_late_us=1`, `dispatch_late_us=9` and
`body_cycles=186`. These last three fields are window maxima. The following
values were identical across all ten repetitions of each trial.

| Trial | External entries / peak / TX | Isolated mask | Max external body (cycles) | Window span (cycles) |
| ---: | --- | ---: | ---: | ---: |
| 0 | 0 / 0 / 0 | 0 | 0 | 64000493 |
| 1 | 1 / 1 / 1 | 0 | 114 | 64000493 |
| 2 | 3 / 3 / 3 | 2 | 112 | 64000501 |

`empty`, `both`, `edges`, `no_latch` and `stopped` remained zero. The
held TX request was isolated without the global cutoff. This stimulus
occurs at window startup; it does not demonstrate overlap with a timer
deadline. Physical D2 edge capture, coincident sources and the fallback
after a failed local mask remain unverified. Keep the three-entry limit
specific to this diagnostic.
