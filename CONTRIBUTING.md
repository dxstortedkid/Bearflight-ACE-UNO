# Working on Bearflight

Start with [Blink](libraries/elbear-ace-uno-bsp/examples/blink/) to check the local toolchain. Each example must build from its own directory with the documented PlatformIO packages installed.

## Code style

- Write C11 with four spaces, Allman braces and a 100-column limit.
- Use `snake_case` for functions and variables, `UPPER_CASE` for macros and `elbear_` for public BSP functions.
- Keep comments in English. Use Doxygen for public APIs, including units and error conditions.
- Keep the vendor SDK unchanged. Avoid dynamic allocation in the BSP.

## Before submitting

1. Run `clang-format -i` on the C files and headers you changed.
2. Run `pio run` in each affected project. Keep `.pio/` and generated binaries out of Git.
3. Update the example README if its setup or expected behavior changed. Report build results separately from observations on the board.
4. Use a short English commit message describing one change.
