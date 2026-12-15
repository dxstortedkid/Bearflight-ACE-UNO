# Elbear ACE UNO rev. 1.1.0 pinout

`P1.5` means MCU port 1, bit 5. The signal names below follow the [board reference](hardware.md#sources), pp. 1–2. They describe the wiring, not the active peripheral configuration.

## Digital headers

| Header | MCU port | Signal |
| --- | --- | --- |
| D0 | P0.5 | RXD0 |
| D1 | P0.6 | TXD0 |
| D2 | P0.10 | SCL0 |
| D3 | P0.0 | MISO0 |
| D4 | P0.8 | RTS0 |
| D5 | P0.1 | MOSI0 |
| D6 | P0.2 | SCLK0 |
| D7 | P1.8 | RXD1 |
| D8 | P1.9 | TXD1 |
| D9 | P0.3 or P1.14 | NSS0IN or NSS0OUT |
| D10 | P1.3 or P1.4 | NSS1IN or NSS1OUT |
| D11 | P1.1 | MOSI1 |
| D12 | P1.0 | MISO1 |
| D13 | P1.2 | SCLK1 |
| D18 | P1.12 | SDA1 / DAC0 |
| D19 | P1.13 | SCL1 / DAC1 |

## Analog headers

| Header | MCU port | MCU signal |
| --- | --- | --- |
| A0 / D14 | P1.5 | ADC0 |
| A1 / D15 | P1.7 | ADC1 |
| A2 / D16 | P0.4 | ADC3 |
| A3 / D17 | P0.7 | ADC4 |
| A4 | P0.9 | ADC5, shared with A5 |
| A5 | P0.9 | ADC5, shared with A4 |
| AREF | P1.11 | AREF / RTS1, disconnected by default |

Header numbers do not always match ADC channels. A4 and A5 share one ADC input and cannot be sampled simultaneously through that input.

## Board controls

| Board signal | MCU port | Function |
| --- | --- | --- |
| User LED | P2.7 | Indicator |
| User button | P2.6 | Push button |
| SELA45 | P1.15 | Selects A4 or A5 for P0.9 |
| SEL_NSS0 | P1.10 | Selects the D9 route |
| SEL_NSS1 | P1.6 | Selects the D10 route |
