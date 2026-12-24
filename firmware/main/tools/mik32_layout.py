#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Inspect linked MIK32 application images and compile isolated integral probes."""
import argparse
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
PREFIX = Path.home() / ".platformio/packages/toolchain-riscv/bin/riscv-none-elf-"
SRAM = 0x02000000
FLASH = 0x80000000
HOT = ("flight_run", "flight_step", "update_inputs", "gy91_transfer", "mpu_update",
       "rc_poll", "fsm_step_500hz", "update_control", "ctrl_step_500hz", "rate_pid",
       "ctrl_mix_quadx", "esc_write_500hz", "dshot300_tx_sram")


def output(prefix, tool, *args, **kwargs):
    return subprocess.check_output([str(prefix) + tool, *args], cwd=ROOT, text=True, **kwargs)


def symbols(prefix, image):
    found = {}
    for line in output(prefix, "nm", "-Sn", image).splitlines():
        fields = line.split()
        if len(fields) in (3, 4):
            found[fields[-1]] = (int(fields[0], 16), int(fields[1], 16) if len(fields) == 4 else 0)
    return found


def inspect(prefix, image):
    syms = symbols(prefix, image)
    end = syms["_end"][0]
    heap_end = syms["_heap_end"][0]
    stack = syms["__stack_size"][0]
    sections = output(prefix, "objdump", "-h", image)
    ram = re.search(r"\.ram_text\s+(\w+)\s+(\w+)\s+(\w+)", sections)
    if not ram:
        raise ValueError(f"{image}: missing .ram_text")
    size, vma, lma = [int(x, 16) for x in ram.groups()]
    print(image, f"RAM code {size} B, load {lma:#010x}, run {vma:#010x}")
    print(f"  static extent {end - SRAM} B; gap to _heap_end {heap_end - end} B; "
          f"linker stack {stack} B")
    if not (SRAM <= vma < vma + size <= end <= heap_end <= SRAM + 16384 - stack):
        raise ValueError("Unexpected SRAM layout")
    for name in HOT:
        addr, length = syms[name]
        if not (vma <= addr < addr + length <= vma + size):
            raise ValueError(f"{name} outside .ram_text")
        print(f"  {name:23s} {addr:#010x} {length:4d} B")

    # GNU objdump resolves AUIPC/JALR pairs to a target in the comment.
    # This screen cannot resolve function pointers or flash data loads.
    edges = set()
    frames = {}
    caller = None
    for line in output(prefix, "objdump", "-d", image).splitlines():
        label = re.match(r"^\w+ <([^>]+)>:", line)
        if label:
            caller = label[1]
        frame = re.search(r"\baddi?\s+sp,sp,-([0-9]+)", line)
        if frame:
            frames.setdefault(caller, []).append(int(frame[1]))
        jump = re.search(r"\b(?:j|jal|jr|jalr)\s+.*?\b([0-9a-f]{8}) <([^>]+)>", line)
        if jump and vma <= syms.get(caller, (0,))[0] < vma + size and int(jump[1], 16) >= FLASH:
            edges.add((caller, jump[2]))
    print("  Observed immediate SP decrements (bytes; not a stack bound):")
    for name in ("main", *HOT):
        if name in frames:
            print(f"    {name}:", *frames[name])
    print("  Resolved transfers from SRAM to flash:")
    for caller in sorted({a for a, _ in edges}):
        print(f"    {caller}: " + ", ".join(sorted(b for a, b in edges if a == caller)))


PROBE = """
#include "integral.h"
void baseline(Integral *i, q16_t error, q16_t ki)
{
    q16_t delta = q16_mul(q16_mul(ki, error), LOOP_DT_Q16);
    i->value = q16_clamp(i->value + delta, -PID_I_MAX_US_Q16, PID_I_MAX_US_Q16);
}
void carry(Integral *i, q16_t error, int32_t gain)
{
    *i = integral_next(*i, error, gain);
}
"""


def probe(prefix):
    with tempfile.TemporaryDirectory() as tmp:
        obj = Path(tmp) / "probe.o"
        output(prefix, "gcc", "-std=gnu11", "-march=rv32imc_zicsr_zifencei", "-mabi=ilp32",
               "-mcmodel=medlow", "-Os", "-fsigned-char", "-ffunction-sections", "-Iinclude",
               "-Itools", "-fstack-usage", "-x", "c", "-c", "-", "-o", obj, input=PROBE)
        syms = symbols(prefix, obj)
        for name in ("baseline", "carry"):
            dis = output(prefix, "objdump", "-d", "-j", ".text." + name, obj)
            ops = re.findall(r"^\s*[0-9a-f]+:\s+[0-9a-f]+\s+(\w+)", dis, re.M)
            arithmetic = [op for op in ops if op.startswith(("mul", "div", "rem"))]
            print(f"{name}: {syms[name][1]} B, {len(ops)} instructions, arithmetic:", *arithmetic)
        print(obj.with_suffix(".su").read_text().strip())
        helpers = output(prefix, "nm", "-u", obj).strip()
        print("Undefined symbols:", helpers or "none")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--prefix", default=PREFIX)
    parser.add_argument("images", type=Path, nargs="*")
    args = parser.parse_args()
    try:
        for image in args.images or [ROOT / ".pio/build" / e / "firmware.elf"
                                     for e in ("mik32v2-stored", "mik32v2-ibus")]:
            inspect(args.prefix, image.resolve())
        probe(args.prefix)
    except (OSError, KeyError, ValueError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"{error}\n")
