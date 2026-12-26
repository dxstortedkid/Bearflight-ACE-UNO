# Build Flight Core

Install [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/index.html)
or the PlatformIO IDE extension. Open the directory containing
[platformio.ini](../../platformio.ini). PlatformIO resolves MIK32 0.6.0 and
the MIK32V2 SDK 0.3.0. The board definition is bundled in [lib](../../lib/elbear-ace-uno-bsp/).

```sh
pio run -e core
```

Builds do not access the board. The HEX file is under `.pio/build/<profile>/`.
Use a USB-only setup and check [the wiring](../hardware/README.md) before
following the [board upload instructions](../../lib/elbear-ace-uno-bsp/examples/blink/README.md#upload-over-usb)
with the **selected Flight Core HEX**.

| Profile | Purpose |
| --- | --- |
| `core` | Default periodic IMU and health reports at 115200 baud |
| `core-cli` | [Read-only commands](../modules/console.md) instead of periodic output |
| `core-fault`, `core-cli-fault` | Inject sensor silence and a transfer abort |
| `core-load`, `core-cli-load` | Exercise background scheduling with limited time |
| `core-config` | [Dedicated maintenance image](../modules/configuration.md); can change EEPROM |

Keep the receiver, ESCs and propulsion supply disconnected. Use `core`
unless a specific check requires another image.
