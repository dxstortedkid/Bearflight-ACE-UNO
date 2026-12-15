# Development environment

Start with [Blink](../../libraries/elbear-ace-uno-bsp/examples/blink/). A board is only needed for the hardware check. The repository root contains multiple independent projects, so run PlatformIO from the directory containing the example's `platformio.ini`.

## 1. Install PlatformIO

Use [PlatformIO IDE for VS Code](https://platformio.org/install/ide?install=vscode) or [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/index.html). In VS Code, open a **PlatformIO Core CLI** terminal. Check the version and locate the active Core directory:

```sh
pio --version
pio system info
```

If `pio` is missing from the shell's `PATH`, use the IDE terminal or the full path to the executable. On Linux the IDE usually installs it at `~/.platformio/penv/bin/pio`.

## 2. Install the MIK32 vendor bundle

Download the complete PlatformIO bundle from [Mikron's MIK32 download page](https://docs.mikron.ru/wiki/dev-tools/soft/pio/download-libraries.html). The verified Linux setup uses `mik32-platformio-0.6.0`. Extract both `platforms/` and `packages/`; the platform repository alone does not include the SDK.

Copy the following directories from the extracted bundle into the **PlatformIO Core Directory** reported above, keeping the relative paths. Reuse matching installations. If other projects need different versions, use a separate Core directory instead of replacing their packages.

| Relative path | Version |
| --- | --- |
| `platforms/mik32/` | 0.6.0 |
| `packages/framework-mik32v2-sdk/` | 0.3.0 |
| `packages/tool-mik32-uploader/` | 0.4.0 |

For an isolated Linux setup, run the following from the repository root. Set `bundle` to your extracted directory. Keep the same terminal for the build.

```sh
bundle="/path/to/mik32-platformio-0.6.0"
export PLATFORMIO_CORE_DIR="$HOME/.platformio-bearflight"
mkdir -p "$PLATFORMIO_CORE_DIR"
cp -Rn "$bundle/platforms" "$bundle/packages" "$PLATFORMIO_CORE_DIR/"
```

For VS Code, use the same Core directory as the extension. An environment variable exported in a terminal does not change the settings of an already running editor.

## 3. Build Blink

```sh
cd libraries/elbear-ace-uno-bsp/examples/blink
pio run
pio pkg list
```

The first build needs internet access to download the RISC-V toolchain and OpenOCD. A successful build produces `.pio/build/elbear/firmware.hex`. PlatformIO should report **32 MHz, 16 KB RAM, 8 MB Flash**. The project already includes the [board profile](../../libraries/elbear-ace-uno-bsp/boards/elbear-ace-uno-8mb.json); no global board definition is needed.

In VS Code, open the `blink/` directory and select **PlatformIO: Build**. To switch examples, open the other example's directory.

**Verified on Linux x86-64:** PlatformIO Core 6.2.0 with a fresh Core directory, the vendor bundle above, `toolchain-riscv` 1.130200.2 and `tool-openocd` 3.1200.7 produced the same Blink HEX file as the hardware-tested build.

## 4. Optional hardware check

Run `pio device list` to identify the serial port. Follow [Blink's USB instructions](../../libraries/elbear-ace-uno-bsp/examples/blink/#upload-over-usb). The Elbear USB bootloader uses a separate `elbear_uploader` executable. The SDK's `tool-mik32-uploader` is a different tool.

For a serial check, see [Board Info](../../libraries/elbear-ace-uno-bsp/examples/board-info/) or [UART Echo](../../libraries/elbear-ace-uno-bsp/examples/uart-echo/). The latter's Python check requires `pyserial`.

## Troubleshooting

| Symptom | Check |
| --- | --- |
| Unknown platform `mik32` | Verify that `platforms/mik32/platform.json` is directly under the active Core directory. |
| Unknown board `elbear-ace-uno-8mb` | Open the complete example folder, including its `boards/` directory. |
| USB port busy | Close other serial monitors before uploading or running the echo check. |
