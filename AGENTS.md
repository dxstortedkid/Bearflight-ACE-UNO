# Flight Core

Check branch and working tree first. This branch builds from the root
`platformio.ini`. Start at `src/main.c` and `ARCHITECTURE.md`. Keep C11,
static memory, bounded foreground work and ISR boundaries. Use English
documentation and comments. Follow CONTRIBUTING.md.

Run `python tools/check/check.py all` after code changes. Rebuild API
graphs with `python tools/check/check.py api` when changing interfaces.
Keep generated files, raw data, measurements and research out of Git.
The default image is for USB diagnostics. No receiver or actuator service.
Never infer permission for hardware tests from successful host checks.
