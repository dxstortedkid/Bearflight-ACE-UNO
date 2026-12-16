# Component tests

| Module | Standalone tester | Status |
| --- | --- | --- |
| [FlySky i-BUS](ibus/) | Channel ranges, switch transitions, RSSI and UART diagnostics | Tested with FS-i6 and FS-A8S |
| [ESC / DShot300](esc-dshot/) | Single-channel frame preview and timed bench pulse | Preview verified on board; bench operation reported by user, waveform not measured |
| [GY-91](gy91/) | SPI identification, raw and converted measurements, live stream and gyro zero offsets | Tested on Elbear ACE UNO rev. 1.1.0 |

Keep all checks for one physical module in a single project.

Each standalone test belongs in its own directory, named after the component or check. Keep its project configuration, source and `README.md` together.

Start with the [firmware guide template](../../docs/firmware-template.md). Include the expected result and the limits of the check so readers know exactly what a passing test confirms.

Every tester README must include a **Bench findings and troubleshooting** section. Record the setup, symptoms, evidence, changes and retest results. Distinguish observed faults from possible causes and untested checks. See [GY-91](gy91/#bench-findings-and-troubleshooting), [ESC / DShot300](esc-dshot/#bench-findings-and-troubleshooting) and [i-BUS](ibus/#bench-findings-and-troubleshooting).

Component tests are separate from [main firmware](../main/) releases.
