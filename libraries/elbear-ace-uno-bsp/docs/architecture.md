# Board overlay and extension rules

Keep the board description small. A device change should affect the project's wiring and the device driver, not the board profile.

| Owner | Responsibility |
| --- | --- |
| Vendor SDK | Register definitions, HAL, startup and linker scripts |
| Board overlay | Physical memory, connector labels, onboard devices and available routes |
| Project | Select devices, assign buses and routes, initialize hardware and own shared resources |
| Device driver | Device protocol, data conversion and errors, independent of the selected board |

## Adding a device

1. Keep wiring in the project's `include/config.h`. Use board aliases there, not MCU pin numbers in the driver.
2. Choose one owner for each bus. Check shared routes against the [pinout](pinout.md). D9 and D10 require an explicit route; A4 and A5 share one input.
3. Pass the required operations and per-device context into the driver. Keep SDK types and register access in the board-specific implementation. Two instances must not share mutable driver state.
4. Document units, timeouts and error results. Return errors to the caller rather than logging or retrying indefinitely inside the driver.
5. Add a standalone example with its own build configuration and expected output. Introduce a shared abstraction only when multiple projects need it.

## Changing boards or architectures

Give each board variant a distinct PlatformIO ID. When changing MCU families, replace the board profile and bus implementation. Keep the device API independent of HAL types. Do not copy vendor startup code into examples.

## Keeping examples standalone

The top-level `boards/` and `include/` directories in this library are canonical. Copy only the required files into each example. Update the originals first, then refresh the copies and build each example outside the repository. Never edit snapshots independently.
