# Read-only USB diagnostics

[Module guide](README.md) · [Architecture](../../ARCHITECTURE.md)

## Operation

Build `core-cli` and follow the [USB upload procedure](../../lib/elbear-ace-uno-bsp/examples/blink/#upload-over-usb)
for `.pio/build/core-cli/firmware.hex`. Use USB bench power only, with
the receiver, ESCs and propulsion supply disconnected. Open USART0 at
115200 8N1 with no flow control. Opening the port can reset the board.
Wait for startup, type `help` and press Enter. There is no banner, echo
or prompt. Enable local echo in the terminal if needed.

Send one command at a time and wait for its CRLF-terminated response.
Use lowercase ASCII, with no arguments, spaces or leading `>` character.
CR, LF and CRLF are accepted. Empty lines are ignored. Backspace and DEL
remove the last character. The line limit is 15 characters. An unknown
command returns `error unknown`. Invalid bytes, excessive length and
detected data loss invalidate the line through the next received delimiter
and return `error invalid`. After loss, send a newline to resynchronize
before retrying. There is no command to alter settings, reset fault
history, arm, change outputs or write memory.

| Command | Response |
| --- | --- |
| `help` | Command names |
| `version` | Firmware family, CLI protocol revision, board and build profile |
| `status` | Tick, state, preflight blocks, IMU validity, foreground load in permille, peak finish in µs, grants and progress |
| `tasks` | Health check count, task peaks in µs, deferred steps, skips, overruns, budget violations and peak finish |
| `health` | IMU phase, observation gate, validity, reads, updates, expiries, faults and rejections |
| `faults` | [State and masks](safety.md#state-and-masks), last sensor error and permission count |
| `sensors` | Validity, interval in µs, raw acceleration, raw gyro and smoothed gyro counts |
| `resources` | Linked static SRAM through `_end`, total SRAM, queue capacity, accepted bytes, dropped bytes and error events |

Use the [field definitions](README.md#reading-status) when interpreting
results. Each response reflects the foreground at command processing.
The current dispatch has yet to complete, so `done` normally trails
`tick` by one. RX counters are individual volatile reads and can change
between reads during a burst. `static_bytes` excludes dynamic stack use.

## Design and constraints

Determine whether interactive traffic can coexist with the 1 kHz
superloop, including sensor recovery and delayed background work. On
Elbear ACE UNO rev. 1.1.0, D0/P0.5 and D1/P0.6 route USART0 RX and TX.
At 115200 baud a ten-bit character occupies about 86.8 µs. A single
SPI transaction can exceed this interval. See the serial timing constraints
and [hardware sources](../hardware/README.md)
(M pp. 47–51, 152–155, 294; E §10.1 concerns synchronous USART1).

The [UART handler](../../src/platform/uart_irq.h) services one flags snapshot,
reads RXDATA on RXNE and writes observed error bits back to FLAGS.
The [ring](../../src/platform/console_rx.h) holds 64 entries. The non-nested
handler owns the producer index, the foreground owns the consumer index
and neither waits for the other. The producer marks the next accepted
byte after an error or overflow. This prevents a command spanning a
detected gap. `rx_error` counts observed error events; it cannot measure
how many bytes were lost in hardware.

The console owns the only enabled EPIC line. A 25th external entry
between timer interrupts disables external interrupts until reset.
This precaution bounds repeated requests. A future receiver requires
separate interrupt routing and isolation. USART1 remains disabled.

The [parser](../../src/diagnostics/cli.c) consumes at most 16 bytes and
prepares at most one response per admitted step (240 µs allowance).
While that response is pending, the foreground transmits at most one
byte per release (120 µs allowance) and leaves input in the ring.
At most 1,000 output bytes per second are possible. A sender that
pipelines queries can exhaust the queue. Both tasks are subject to
[scheduler admission](runtime.md#execution-order) after supervision.
The interrupt can still preempt a task. Idle-time interrupt costs are
outside the foreground load metric.
