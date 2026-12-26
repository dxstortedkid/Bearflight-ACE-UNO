# Runtime lab: SCR1 timer and foreground dispatch

> **Runtime Lab · isolated experiment.** [Experiment index](../../docs/experiments/README.md) · [Integrated Flight Core results](../../docs/verification/README.md)

dxstortedkid · GPL-3.0-only · [Roadmap stages 01–02](../../docs/experiments/irq-roadmap.md)

## Objective

Distinguish a delayed interrupt from delayed foreground service. Both can
produce fewer foreground dispatches. Only the former should reduce the number
of productive interrupts. A second question is whether the application can
replace the weak SDK trap entry while preserving stack alignment and keeping
the complete active handler in SRAM.

The two default builds use SCR1, the clock registers and USART0 TX.
They contain no actuator driver, receiver, SPI transaction or persistent write.
Use USB power only. Keep the receiver, ESCs and propulsion supply disconnected.

Optional experiments:

- [Fixed computation and SPIFI versus SRAM](load.md) runs without sensors.
- [SPI and MPU6500 acquisition](acquisition.md) requires the D4/D8 GY-91 harness.
  Start with `mpu-probe`. The acquisition and DMA profiles configure the sensor.
- [Paired SPI DMA](dma.md) compares polling, immediate waiting and overlapping
  independent work. It also tests timed abort and optional SRAM traffic.
- [Observation-driven virtual updates](freshness.md) use the SPI-only GY-91
  harness. No INT lead is required. Both images inject short read timeouts.
- [Arithmetic and execution budgets](arithmetic.md) compare six numeric
  representations and Q31 code placement. Only the `budget-*` variants
  of this experiment configure the MPU. Use `tests/math_study.py` for
  `math-*` images and `tests/bench.py` for `budget-*`.

## Reproduction

Install the [pinned vendor packages](../../docs/development/environment.md).
Run from `firmware/runtime-lab` with Python 3 and a host C11 compiler:

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -pedantic -fsanitize=undefined -fno-sanitize-recover=all -Isrc -I../shared tests/deadline.c -o /tmp/bf-deadline
/tmp/bf-deadline
pio run
python tests/check_elf.py
```

`scr1-500` and `scr1-1000` differ only in release frequency. Building does
not upload. The two HEX files are under `.pio/build/<environment>/`. A
separately authorized bench run uses the matching HEX and USART0 at 115200
baud, 8N1. Record the reset method, revision, board and clock source. Keep
cold power-on and serial reset trials separate.

### Board capture

After confirming the wiring and port, follow the [USB upload procedure](../../libraries/elbear-ace-uno-bsp/examples/blink/#upload-over-usb)
with `.pio/build/<environment>/firmware.hex`. Flashing replaces the running
image. Close all other monitors. With `pyserial` installed, run:

```sh
python tests/bench.py scr1-500 scr1-500.log --capture /dev/ttyUSB0
python tests/bench.py scr1-500 scr1-500.log
```

The first command opens the port, which may reset the board. It sends no
commands and creates a new local log. The second command replays that log
offline. Repeat with `scr1-1000`, then `epic-500` after building the
[optional environment](epic.md#reproduction). Use a distinct log for each
image. The default is ten consecutive groups of trials 0, 1 and 2, starting
at trial 0. No lines are skipped. Preserve incomplete runs separately.
The checker compares event counts to the tables for OSC32M with no external
GPIO stimulus. A mismatch requires investigation. The timer-only checker
applies no timing acceptance limit. Workload profiles check the next deadline.

### Foreground period measurement

The optional `jitter-500` and `jitter-1000` images repeat only trial 0.
They store a 32-bit cycle stamp after each new publication is seen in
the foreground. Each report is followed by a `CYCLES` line containing
successive unsigned differences, excluding the gap between windows.
UART work starts only after stopping the timer. The extra sample buffer
costs 4,000 or 8,000 bytes. Keep these profiles separate from baseline
timings; recording the stamps changes the foreground code and memory use.

```sh
pio run -e jitter-500 -e jitter-1000
python tests/check_elf.py jitter-500 jitter-1000
```

After uploading each corresponding image, use the same capture command
with its environment and a new filename. Here `--groups 10` means ten
baseline windows. The checker requires exactly 999 or 1,999 intervals per
window and reports absolute errors against 64,000 or 32,000 cycles.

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

**Board observations, 2026-12-25:** both timer-only images reproduced the
predicted counts in all 60 windows on one Elbear ACE UNO. See the [bench
record](bench.md) for the observed delays, instrumentation and limitations.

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
