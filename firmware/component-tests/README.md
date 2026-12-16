# Component tests

| Module | Standalone tester | Status |
| --- | --- | --- |
| [FlySky i-BUS](ibus/) | Receive-only channel monitor and frame statistics | Parser and onboard console verified; live receiver pending |
| [ESC / DShot300](esc-dshot/) | Single-channel frame preview and timed bench pulse | Preview verified on board; physical output unverified |
| [GY-91](gy91/) | SPI identification, raw and converted measurements, live stream and gyro zero offsets | Tested on Elbear ACE UNO rev. 1.1.0 |

Keep all checks for one physical module in a single project.

Each standalone test belongs in its own directory, named after the component or check. Keep its project configuration, source and `README.md` together.

Start with the [firmware guide template](../../docs/firmware-template.md). Include the expected result and the limits of the check so readers know exactly what a passing test confirms.

Component tests are separate from [main firmware](../main/) releases.
