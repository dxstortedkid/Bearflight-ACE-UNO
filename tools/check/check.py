#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Device-free Flight Core checks. Run with Python 3.9+."""

import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

from markdown_checks import check_links, check_mermaid

ROOT = Path(__file__).resolve().parents[2]
CORE = ROOT
PIO_HOME = Path(os.environ.get("PLATFORMIO_CORE_DIR", Path.home() / ".platformio"))
HOST = '-DCORE_PROFILE="host"'
CONFIG = "-DCORE_CONFIG=1"
TESTS = {
    "service": ["tests/service.c", "src/sensors/imu.c"],
    "scheduler": ["tests/scheduler.c", "src/runtime/scheduler.c"],
    "safety": ["tests/safety.c", "src/safety/supervisor.c"],
    "cli": [HOST, "tests/cli.c", "src/diagnostics/cli.c"],
    "config": [HOST, CONFIG, "tests/config.c", "src/diagnostics/cli.c",
               "src/config/session.c", "src/storage/store.c"],
    "config-imu": [CONFIG, "tests/service.c", "src/sensors/imu.c"],
}


def host(project, tests, extra_flags=()):
    flags = ["-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", "-pedantic",
             "-fsanitize=undefined", "-fno-sanitize-recover=all", "-Isrc", "-Iinclude", *extra_flags]
    with tempfile.TemporaryDirectory() as tmp:
        for name, sources in tests.items():
            print(f"{project.name}: {name}", flush=True)
            exe = Path(tmp) / name
            subprocess.run([os.environ.get("CC", "cc"), *flags, *sources, "-o", exe],
                           cwd=project, check=True)
            subprocess.run([exe], cwd=project, check=True)


def build(project, checker=ROOT / "tools/check/check_elf.py"):
    profiles = re.findall(r"^\[env:([\w-]+)\]", (project / "platformio.ini").read_text(), re.M)
    if not profiles:
        raise ValueError(f"No profiles found in {project}")
    pio = shutil.which("pio") or PIO_HOME / "penv/bin/pio"
    args = [arg for profile in profiles for arg in ("-e", profile)]
    subprocess.run([pio, "run", "-s", *args], cwd=project, check=True)
    print("ELF static span includes alignment. Stack high-water is unmeasured.", flush=True)
    subprocess.run([sys.executable, checker, *profiles],
                   cwd=project, check=True)
    print(f"PASS: {project.name}: {len(profiles)} builds and ELF checks")


def api():
    subprocess.run(["dot", "-V"], check=True)
    config = (ROOT / "Doxyfile").read_text()
    # Generate separately so stale graphs cannot satisfy this check.
    output = ROOT / "build"
    output.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output) as tmp:
        config += f'\nOUTPUT_DIRECTORY = "{tmp}"\nWARN_AS_ERROR = YES\n'
        subprocess.run(["doxygen", "-"], cwd=ROOT, input=config, text=True, check=True)
        html = Path(tmp) / "doxygen"
        graphs = list(html.glob("*_cgraph.svg"))
        if not (html / "index.html").is_file() or not graphs:
            raise ValueError("Missing HTML index or Graphviz call graphs")
        shutil.copytree(html, output / "doxygen", dirs_exist_ok=True)
        print(f"PASS: {len(list(html.glob('*.html')))} HTML pages, {len(graphs)} call graphs")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("step", choices=["all", "links", "host", "build", "api", "mermaid"])
    args = parser.parse_args()
    if not __debug__:
        parser.error("Python assertions must be enabled for ELF checks")
    if args.step in ("links", "all", "mermaid"):
        diagrams = check_links(ROOT)
        if args.step == "mermaid":
            check_mermaid(diagrams)
    if args.step in ("host", "all"):
        host(CORE, TESTS)
    if args.step in ("build", "all"):
        build(CORE)
    if args.step == "api":
        api()


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        sys.exit(f"FAIL: {error}")
