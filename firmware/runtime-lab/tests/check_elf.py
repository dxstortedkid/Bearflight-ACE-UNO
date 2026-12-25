#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Check the linked trap path with the pinned MIK32 toolchain."""

import os
from pathlib import Path
import re
import subprocess
import sys

core = Path(os.environ.get("PLATFORMIO_CORE_DIR", Path.home() / ".platformio"))
prefix = core / "packages/toolchain-riscv/bin/riscv-none-elf-"


def check(elf):
    def run(tool, *args):
        return subprocess.check_output([str(prefix) + tool, *args, elf], text=True)

    symbols = {}
    for line in run("nm", "-n").splitlines():
        addr, kind, name = line.split()
        symbols[name] = int(addr, 16)
        if name == "raw_trap_handler":
            assert kind == "T", "SDK weak handler still selected"

    base = symbols["__RAM_TEXT_START__"]
    entry = symbols["__TRAP_TEXT_START__"]
    handler = symbols["raw_trap_handler"]
    # The linker can omit an unreferenced PROVIDE(__RAM_TEXT_END__).
    end = base + symbols["__RAM_TEXT_IMAGE_END__"] - symbols["__RAM_TEXT_IMAGE_START__"]
    assert base == 0x02000000 and entry % 64 == 0
    assert base <= entry < handler < end <= symbols["_end"] <= symbols["_heap_end"]
    assert symbols["published"] % 4 == 0
    config = elf.parent.name == "core-config"
    cli = config or elf.parent.name.startswith("core-cli")
    if cli or elf.parent.name in ("core", "core-fault", "core-load"):
        for name in ("schedule_begin", "schedule_end", "task_run", "task_request",
                     "schedule_background", "timer_now", "timer_tick", "supervise",
                     "safety_update", "safety_permit", "safety_finish"):
            assert base <= symbols[name] < end, name
        assert ("test_exchange" in symbols) == elf.parent.name.endswith("-fault")
        assert ("console_rx" in symbols) == ("cli_step" in symbols) == cli
        if cli:
            assert base <= symbols["cli_step"] < end
        for name in ("store_load", "store_save", "HAL_EEPROM_Write", "HAL_EEPROM_Erase"):
            assert (name in symbols) == config, name
        if config:
            assert base <= symbols["config_command"] < end
            assert symbols["main"] >= 0x80000000
    if elf.parent.name.startswith("budget-"):
        assert "math_run" not in symbols
        for name in ("normalize", "math_filter", "math_vector", "math_quat", "math_pid", "math_pipeline"):
            assert base <= symbols[name] < end
    if elf.parent.name.startswith("math-"):
        in_ram = elf.parent.name == "math-ram"
        for name in ("math_filter", "math_vector", "math_quat", "math_pid", "math_pipeline"):
            assert (base <= symbols[name] < end) == in_ram
        if in_ram:
            assert base <= symbols["normalize"] < end
            assert symbols["__divdi3"] >= 0x80000000
        code = run("objdump", "-d", "--disassemble=math_run")
        assert len(re.findall(r"\bcsrr\s+\w+,mcycle", code)) == 16
    if elf.parent.name in ("dma-1000", "contend-1000"):
        buffers = {"dma_rx": 16, "dma_tx": 16}
        if elf.parent.name == "contend-1000":
            buffers.update(copy_src=512, copy_dst=512)
        sizes = {name: int(size, 16) for size, name in re.findall(
            r"^[0-9a-f]+ ([0-9a-f]+) [bB] (\w+)$", run("nm", "-S"), re.M)}
        assert all(sizes[k] == size for k, size in buffers.items())
        ranges = sorted((symbols[k], symbols[k] + size) for k, size in buffers.items())
        assert all(end <= lo < hi <= symbols["_end"] for lo, hi in ranges)
        assert all(a[1] <= b[0] for a, b in zip(ranges, ranges[1:]))
    stub = run("objdump", "-d", f"--start-address={entry}", f"--stop-address={entry + 4}")
    assert re.search(rf"\bj\s+{handler:x} <raw_trap_handler>", stub), stub
    body = run("objdump", "-d", "--disassemble=raw_trap_handler")
    assert len(re.findall(r"\bmret\b", body)) == 1
    if cli:
        assert re.search(r"\bcsrc\s+mie,", body), "missing UART interrupt cutoff"
    elif elf.parent.name == "epic-500":
        assert re.search(r"\bcsrc\s+mie,", body), "missing external interrupt cutoff"
        assert "external_stopped" in symbols
    else:
        assert "external_stopped" not in symbols
    assert not re.search(r"\b(?:jal|jalr|jr|call|ret)\b", body), "ISR must remain a leaf"
    for dest in re.findall(r"\b(?:j|b\w+)\s+(?:\S+,)?([0-9a-f]+) <", body):
        assert handler <= int(dest, 16) < end, dest
    changes = [int(n) for n in re.findall(r"\baddi?\s+sp,sp,(-?\d+)", body)]
    frame = -changes[0]
    assert changes == [-frame, frame] and frame > 0 and frame % 16 == 0
    saves = re.findall(r"\bsw\s+(\w+),(\d+)\(sp\)", body)
    restores = re.findall(r"\blw\s+(\w+),(\d+)\(sp\)", body)
    assert saves and sorted(saves) == sorted(restores)
    print(f"{elf.parent.name}: entry={entry:#x} ISR={handler:#x} frame={frame} B "
          f"saved={len(saves)} ram_text={end-base} B static={symbols['_end']-base} B")
    if "integer_step" in symbols:
        address = symbols["integer_step"]
        if elf.parent.name == "ram-1000":
            assert base <= address < end
        else:
            assert 0x80000000 <= address < 0x80800000
        code = run("objdump", "-d", "--disassemble=integer_step")
        return re.findall(r"^\s*[0-9a-f]+:\s+([0-9a-f]+)\s+", code, re.M)


if __name__ == "__main__":
    kernels = {}
    for env in sys.argv[1:] or ("scr1-500", "scr1-1000"):
        kernels[env] = check(Path(f".pio/build/{env}/firmware.elf"))
    if {"flash-1000", "ram-1000"} <= kernels.keys():
        assert kernels["ram-1000"] and kernels["ram-1000"] == kernels["flash-1000"]
        print("PASS: matching SPIFI and SRAM instruction encodings")
    if {"dma-1000", "contend-1000"} <= kernels.keys():
        assert kernels["dma-1000"] and kernels["dma-1000"] == kernels["contend-1000"]
        print("PASS: separate SRAM buffers and matching DMA workload encodings")
