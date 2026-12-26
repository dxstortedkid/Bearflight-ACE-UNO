# Receiver interface and radio options

> **Flight Core · F4 proposal.** [Current wiring](README.md) · [Required radio tests](../plans/README.md)

dxstortedkid · GPL-3.0-only · Design proposal, no receiver connected

## Boundary

Use an external serial ExpressLRS receiver configured for ordinary CRSF
as the first integration target. Both 2.4 GHz and sub-GHz receivers can
present the same serial interface. Match the transmitter, receiver, antennas,
firmware compatibility and legal frequency plan on the radio side. A
915 MHz label alone does not establish local authorization. SPI-integrated
receivers require different software.

```text
receiver TX → USART1 RX → timestamped bytes → CRSF decoder → validated RC snapshot
receiver RX ← USART1 TX ← bounded optional telemetry            ↓
                                                input mapping and supervisor
```

Only the selected transport reads RXDATA. An ISR or DMA captures bytes;
the foreground checks framing, length, CRC, supported type and payload.
Publish all channels together with a sequence, reception time and validity.
Record link diagnostics separately. A queued frame retains its original
arrival time. Software dispatch cannot make an old command fresh.

Only accepted control frames can renew the control timeout. Link statistics,
telemetry and corrupt data cannot. On an overrun or queue discontinuity
discard partial frames and require resynchronization. Test frame loss, receiver
hold behavior, reconnect, time wrap and simultaneous IMU loss. A receiver
that repeats held commands can hide an RF outage; verify its actual failsafe
configuration with the transmitter switched off. Reconnection alone must
never authorize output. A disabled backend publishes no valid input.

## Board allocation and service time

- Keep USART0 for diagnostics. Reserve D7 (P1.8, RXD1) for receiver TX and
  D8 (P1.9, TXD1) for optional return telemetry to receiver RX. Common ground
  and compatible 3.3 V logic are required. Verify supply voltage and current
  against the specific receiver data sheet before powering it.
- A BMP280 chip select on D8 conflicts with telemetry. For two-wire CRSF,
  move that select to a verified free GPIO before enabling TXD1. A2 (P0.4)
  is a candidate subject to pin and wiring review. Keep D8 assigned to a
  single function per build. No wiring change is needed for the timer lab.
- The [ExpressLRS 4.1.0 receiver option](https://github.com/ExpressLRS/ExpressLRS/blob/4.1.0/src/lib/OPTIONS/options.cpp#L197)
  defaults to 420000 baud. The [TBS specification](https://github.com/tbs-fpv/tbs-crsf-spec/blob/main/crsf.md)
  gives 416666 baud for dual-wire CRSF. Select the configured peer rate.
  At a nominal 32 MHz peripheral clock, `BRR=76` gives 421053 baud
  (+0.251% relative to 420000). `BRR=77` gives 415584 baud for the second
  profile. Verify the actual line with an analyzer.
- Continuous 420000 baud 8N1 gives 23.81 µs per byte, about 762 CPU cycles
  at 32 MHz. A 26-byte packed channel frame occupies about 619 µs.
  A hypothetical 53.33 µs masked interval spans more than two byte times.
  A software queue cannot recover a hardware overrun. Stress RX under timer
  and console load before choosing interrupts or DMA. Include DMA rearm gaps.
  The [host timing study](../../firmware/runtime-lab/serial.md) isolates these
  effects with synthetic traffic and a fixed service delay.

## Alternative radio work

LoRa specifies a modulation. An independent radio protocol needs two endpoints
and decisions on timing, packet integrity, identity, replay protection, loss,
recovery and regional compliance. It does not interoperate automatically
with ExpressLRS. Prefer a separate radio MCU and a documented serial boundary.
First qualify it with recorded or synthetic controls and passive test loads.
It can emit the same CRSF subset or use an adapter to the same snapshot.
Keep radio scheduling and SPI contention outside the flight runtime.

References: [receiver wiring](https://www.expresslrs.org/quick-start/receivers/wiring-up/),
[board mapping](../reference/elbear-ace-uno-rev1.1.0-8MB/),
[MIK32 and timing sources](../architecture/irq-study.md) (MIK32 tables 21 and 71).
