# Runtime lab: SCR1 timer and foreground dispatch

dxstortedkid · GPL-3.0-only · [Roadmap stages 01–02](../../docs/development/irq-roadmap.md)

## Objective

Distinguish a delayed interrupt from delayed foreground service. Both can
produce fewer foreground dispatches. Only the former should reduce the number
of productive interrupts. A second question is whether the application can
replace the weak SDK trap entry while preserving stack alignment and keeping
the complete active handler in SRAM.

This standalone experiment uses SCR1, the clock registers and USART0 TX.
It contains no actuator driver, receiver, SPI transaction or persistent write.
Use USB power only. Keep the receiver, ESCs and propulsion supply disconnected.

## Reproduction

Install the [pinned vendor packages](../../docs/development/environment.md).
Run from `firmware/runtime-lab` with Python 3 and a host C11 compiler:

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -pedantic -fsanitize=undefined -fno-sanitize-recover=all -Isrc tests/deadline.c -o /tmp/bf-deadline
/tmp/bf-deadline
pio run
python tests/check_elf.py
```

`scr1-500` and `scr1-1000` differ only in release frequency. Building does
not upload. The two HEX files are under `.pio/build/<environment>/`. A
separately authorized bench run uses the matching HEX, a cold boot and
USART0 at 115200 baud, 8N1. Record consecutive complete groups of three
lines, the revision, board and clock source. Do not mix the two frequencies.

## Method

The timer starts one nominal second before the low 32 bits roll over.
The first deadline follows one period later. The high/low/high time read
retries across rollover; the compare update writes high all-ones, then low,
then final high. The ISR advances an absolute deadline by the number of
elapsed periods. An early interrupt republishes nothing. A single aligned
32-bit counter passes the latest release number to the foreground. Other
ISR state is read or initialized only with interrupts masked. This handoff
assumes a single RV32 core and no nested handlers.

Each two-second window uses the internal timer source with divisor 32.
The foreground folds any backlog into one dispatch. Trials 1 and 2 inject a
3.5-period delay starting just after the release preceding low-word wrap.
The masked delay is intentional and restricted to this diagnostic. UART
reporting occurs between windows. The foreground abandons a stalled window
after approximately three nominal seconds using `mcycle`.

| `trial` | Intervention | Ideal `periods` | Ideal `irq` | Ideal `dispatch` |
| ---: | --- | ---: | ---: | ---: |
| 0 | Baseline | N | N | N |
| 1 | Busy foreground, IRQ enabled | N | N | N − 2 |
| 2 | Machine interrupts masked during delay | N | N − 2 | N − 2 |

`N = 1000` at 500 Hz and `2000` at 1 kHz. These are predictions for an
otherwise timely system. `periods − irq` counts missed interrupt releases;
`irq − dispatch` counts coalesced foreground notifications for a complete
window. The two differences must be interpreted separately.

## Measurements and interpretation

Each line starts with `SCR1`. `source` is the clock mux value sampled after
the window (0: OSC32M, 1: HSI32M). `hz` is requested. `early` counts timer
entries before the next deadline. `irq_late_us` is maximum lateness at the
handler's timer read relative to the oldest due deadline. `dispatch_late_us`
uses the latest consumed deadline, so missed periods must be examined too.
`body_cycles` is the maximum interval between two instrumented `mcycle`
reads. It excludes trap entry, register saves, the final maximum update,
restores and return. `span_cycles` covers the window including start/stop
overhead. Both counters share a clock; use independent instrumentation to
verify absolute frequency and total interrupt latency.

**Software verification, 2026-12-25.** With SDK 0.3.0 and RISC-V GCC 13.2.0,
both linked images jump from `0x020000c0` to `0x02000158`. The handler
uses a 48-byte frame, saves/restores nine registers, makes no calls and
returns with `mret`. `.ram_text` spans 596 bytes; static SRAM including
alignment through `_end` spans 1,272 bytes. The reserved stack and its
actual peak are separate quantities. Six simulated windows, 200,000 schedule
comparisons against iterative advancement and a publication counter wrap
passed with undefined-behavior checks enabled.

**Board observations:** pending. The host model covers the arithmetic and
consumption rules. It does not execute MMIO, interrupt entry or the clock.

The [EPIC and GPIO experiment](epic.md) shares the timer test fixture and
adds an opt-in `epic-500` build. Record the timer-only baselines first.
The [foreground scheduling experiment](foreground.md) runs only on the host.
The [serial timing and CRSF tests](serial.md) also use synthetic input only.

## Failure analysis

| Status | Problem or symptom | Cause and check |
| --- | --- | --- |
| Observed in SDK source | Default raw entry subtracts 124 bytes before calling C | This changes 16-byte alignment. Override `raw_trap_handler` with the compiler machine interrupt attribute. Verify the actual vector jump; the unused SDK stub remains in the section. |
| Observed in tooling | The end symbol was absent from `nm` | The linker can omit an unreferenced `PROVIDE`. The checker uses the copied image length and SRAM start. |
| Hypothesis | No report | Check the selected image, USB port, clock and bus dividers first. Startup rejects unexpected clock settings. Inspect `trap_cause` and `trap_pc` via JTAG if a non-timer trap halted the lab. |
| Hypothesis | `timeout=1`, early repeats or unexpected count differences | Reject the window. Inspect `mie`, `mstatus`, the compare halves, rollover and the duration of masked work. An IRQ storm can also prevent the foreground timeout from running. |
| Hypothesis | Truncated lines | Check the USART clock, TX readiness and monitor rate. TX waits are bounded. Retain complete windows only. |
