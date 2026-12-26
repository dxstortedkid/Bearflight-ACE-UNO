# Working on Bearflight

Start with [Blink](libraries/elbear-ace-uno-bsp/examples/blink/) to check the local toolchain. Each example must build from its own directory with the documented PlatformIO packages installed.

## Code style

- Write C11 with four spaces, Allman braces and a 100-column limit.
- Use `snake_case` for functions and variables, `UPPER_CASE` for macros and `elbear_` for public BSP functions.
- Keep comments in English. Use Doxygen for public APIs, including units and error conditions.
- Keep the vendor SDK unchanged. Avoid dynamic allocation in the BSP.

## Engineering records

Start each engineering guide with the generation or test image, the
evidence type and a link back to its index. Label proposals and open
questions explicitly. For a report covering several builds, give the
tested revision next to each result. Keep the following together:

1. Question, hardware or simulated input, units and acceptance criteria.
2. Source revision, build profile, commands and reproducible procedure.
3. Observations including failures, sample count, duration and limitations.
4. Decision, remaining uncertainty and the condition for retesting.

Separate host replay, board observations and pilot reports. Keep raw
captures local; include SHA-256, filename and acquisition date in the
report. Link it from the [experiment index](docs/experiments/README.md)
or [integrated results](docs/verification/README.md). Update the
[checkpoint](docs/development/flight-roadmap.md#current-checkpoint)
when acceptance evidence changes. Keep detailed guides beside their code.

## Before submitting

1. Run `clang-format -i` on the C files and headers you changed.
2. Run `pio run` in each affected project. Keep `.pio/` and generated binaries out of Git.
3. Update the example README if its setup or expected behavior changed. Report build results separately from observations on the board.
4. Use a short English commit message describing one change.
