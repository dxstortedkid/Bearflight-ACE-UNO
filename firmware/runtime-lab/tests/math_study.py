#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Compare host traces to binary64, check linked RV32 code and replay target timings."""

import argparse
import math
import os
from pathlib import Path
import statistics
import struct
import subprocess
import tempfile

KINDS = ("int", "q15", "q16", "q31", "float", "mixed", "ram")
SCALES = (1000, 32768, 65536, 2147483648, None, 65536, 2147483648)
SIGNATURES = (1847276389, 1844247061, 896400132, 3995496570, 2513479653, 381724572, 3995496570)
METRICS = ("empty", "mul", "div", "filter", "vector", "quat", "pid", "pipeline")
COUNT = 2048


def unit(v):
    length = math.hypot(*v)
    if not math.isfinite(length) or length == 0:
        raise ValueError("invalid norm")
    return tuple(x / length for x in v)


def angle(a, b):
    # Unit quaternions q and -q denote the same orientation.
    a = unit(a)
    diff = math.dist(a, b)
    opposite = math.dist(a, tuple(-x for x in b))
    return math.degrees(4 * math.atan2(min(diff, opposite), max(diff, opposite)))


def reference():
    q = (1, 0, 0, 0)
    last = integral = 0
    for i in range(COUNT):
        x = 0.5 - abs(i % 256 - 128) / 128
        y = 0.625 + x / 8
        dt = (0.0005, 0.001, 0.0015, 0.001)[i % 4]
        rate = (0, 0, 1 / 256) if i < COUNT // 2 else (x, 0.25, -0.375)
        w, r, s, t = q
        hamilton = ((-r, -s, -t), (w, -t, s), (t, w, -r), (-s, r, w))
        q = unit(tuple(v + dt / 2 * math.fsum(a * b for a, b in zip(row, rate))
                       for v, row in zip(q, hamilton)))
        filtered = (7 * last + x) / 8
        integral = min(0.25, max(-0.25, integral + dt * filtered))
        command = filtered / 2 + integral + 0.000125 * (filtered - last) / dt
        yield (x * y, x / y, filtered, *unit((x, y, 0.25)), *q, integral,
               min(1, max(-1, command)))
        last = filtered


def host(kind, compiler):
    with tempfile.TemporaryDirectory() as tmp:
        binary = Path(tmp) / "trace"
        profile = 4 if KINDS[kind] == "ram" else kind + 1
        subprocess.run([compiler, "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
                        "-pedantic", "-ffp-contract=off", "-fsanitize=undefined",
                        "-fno-sanitize-recover=all", "-Isrc", f"-DLAB_MATH={profile}",
                        "tests/math_trace.c", "-lm", "-o", binary], check=True)
        run = subprocess.run([binary], check=True, capture_output=True)
    signature, stress = run.stderr.splitlines()
    if len(run.stdout) != COUNT * 48 or int(signature) != SIGNATURES[kind]:
        raise ValueError("host trace or signature changed")
    x, y, w, z = map(float, stress.split())
    # Each normalized Euler step rotates by twice the arctangent of the half step.
    half = 100000 * math.atan(0.001 / 512)
    drift = angle((w, 0, 0, z), (math.cos(half), 0, 0, math.sin(half)))
    length = math.hypot(x, y)
    if not math.isfinite(length) or not math.isfinite(drift) or abs(math.hypot(w, z) - 1) > 0.001:
        raise ValueError("invalid stress result")
    if kind >= 3 and (drift > 0.1 or abs(length - 1) > 0.00001):
        raise ValueError("high-precision regression")
    print(f"  small_norm={length:.9g} drift_100s_deg={drift:.9g}")
    errors = [[] for _ in range(8)]
    scale = SCALES[kind]
    digest = 1
    for i, ref in enumerate(reference()):
        raw = run.stdout[i * 48:(i + 1) * 48]
        for word in struct.unpack("=12I", raw):
            digest = (digest * 33 + word) & 0xffffffff
        decoded = struct.unpack("=12f", raw) if scale is None else [
            x / scale for x in struct.unpack("=12i", raw)]
        if KINDS[kind] == "mixed":
            decoded[3:10] = struct.unpack_from("=7f", raw, 12)
        if not all(map(math.isfinite, decoded)):
            raise ValueError("nonfinite trace")
        for j, k in enumerate((0, 1, 2, 10, 11)):
            errors[j].append(abs(decoded[k] - ref[k]))
        errors[5].append(math.dist(decoded[3:6], ref[3:6]))
        errors[6].append(angle(decoded[6:10], ref[6:10]))
        errors[7].append(abs(math.hypot(*decoded[6:10]) - 1))
    if digest != SIGNATURES[kind]:
        raise ValueError("trace checksum mismatch")
    print(f"  signature={digest} slow_end_deg={errors[6][COUNT // 2 - 1]:.9g}")
    for key, values in zip(("mul", "div", "filter", "I", "pid", "vector", "angle_deg", "norm"), errors):
        rms = math.sqrt(math.fsum(x * x for x in values) / COUNT)
        print(f"  {key} rms={rms:.7g} max={max(values):.7g}")
    return run.stdout


def verify_budget(trace, env, path):
    """Check arithmetic independently of deadline acceptance in bench.py."""
    from bench import records

    log = Path(path)
    if env not in ("budget-1000", "budget-2000"):
        raise ValueError("expected a budget profile")
    rows, _ = records(log, env, len(log.read_bytes().splitlines()) // 3)
    if not rows:
        raise ValueError("empty budget capture")
    for i, row in enumerate(rows, 1):
        steps = row["steps"]
        if not 0 < steps <= COUNT:
            raise ValueError(f"window {i} outside reference trace")
        words = struct.unpack_from("=12I", trace, (steps - 1) * 48)
        if row["qz"] != words[9] or row["command"] != words[11]:
            raise ValueError(f"window {i} state mismatch after {steps} steps")
    print(f"  PASS: {len(rows)} final Q31 states; check deadlines separately with bench.py")


def emulate(kind):
    from elftools.elf.elffile import ELFFile
    import unicorn as uc
    from unicorn.riscv_const import UC_RISCV_REG_GP, UC_RISCV_REG_PC, UC_RISCV_REG_RA, UC_RISCV_REG_SP

    cpu = uc.Uc(uc.UC_ARCH_RISCV, uc.UC_MODE_RISCV32)
    cpu.mem_map(0x02000000, 16384)
    cpu.mem_map(0x80000000, 65536)
    with Path(f".pio/build/math-{KINDS[kind]}/firmware.elf").open("rb") as f:
        elf = ELFFile(f)
        symbols = {s.name: s["st_value"] for s in elf.get_section_by_name(".symtab").iter_symbols()}
        for section in elf.iter_sections():
            if section["sh_flags"] & 2 and section["sh_size"] and section["sh_type"] != "SHT_NOBITS":
                cpu.mem_write(section["sh_addr"], section.data())
    stop = 0x8000ff00
    cpu.reg_write(UC_RISCV_REG_GP, symbols["__global_pointer$"])
    cpu.reg_write(UC_RISCV_REG_SP, 0x02004000)
    cpu.reg_write(UC_RISCV_REG_RA, stop)
    cpu.emu_start(symbols["math_run"], stop, timeout=10000000)
    digest, errors = struct.unpack("<II", cpu.mem_read(symbols["results"], 8))
    if cpu.reg_read(UC_RISCV_REG_PC) != stop or digest != SIGNATURES[kind] or errors:
        raise ValueError(f"RV32 mismatch: {digest=} {errors=}")
    print("  PASS: linked arithmetic entry; emulator timing discarded")


def parse(kind, line):
    header = (f"MATH kind={kind + 1} source=0 samples={COUNT} "
              f"signature={SIGNATURES[kind]} errors=0 ")
    if not line.startswith(header.encode()) or not line.endswith(b"\r\n"):
        raise ValueError(f"unexpected firmware, clock, signature or error: {line!r}")
    fields = line[len(header):-2].split()
    if len(fields) != 3 * len(METRICS) or any(not v.isdigit() for v in fields):
        raise ValueError("invalid timing fields")
    triples = list(zip(*[iter(map(int, fields))] * 3))
    for first, total, peak in triples:
        minimum = first + COUNT - 1 + (peak - 1 if peak > first else 0)
        maximum = first + (COUNT - 1) * peak
        if not (0 < first <= peak and minimum <= total <= min(0xffffffff, maximum)):
            raise ValueError("inconsistent timing")
    return triples


def target(kind, args):
    if args.capture:
        import serial
        with args.log.open("xb") as log, serial.Serial(
                args.capture, 115200, timeout=35, exclusive=True) as uart:
            for _ in range(args.runs):
                line = uart.read_until(b"\n", size=768)
                log.write(line)
                log.flush()
                parse(kind, line)
    lines = args.log.read_bytes().splitlines(keepends=True)
    if len(lines) != args.runs:
        raise ValueError("unexpected record count")
    rows = [parse(kind, line) for line in lines]
    for name, costs in zip(METRICS, zip(*rows)):
        first, total, peak = zip(*costs)
        mean = statistics.mean(total) / COUNT
        print(f"  {name} first={first} mean={mean:.2f} peaks={peak} max_us={max(peak)/32:.2f}")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("kind", choices=KINDS, nargs="?")
    p.add_argument("--cc", default=os.environ.get("CC", "cc"))
    p.add_argument("--emulate", action="store_true")
    p.add_argument("--log", type=Path)
    p.add_argument("--capture", metavar="PORT")
    p.add_argument("--budget", nargs=2, metavar=("ENV", "LOG"))
    p.add_argument("--runs", type=int, default=3)
    args = p.parse_args()
    if args.runs < 1 or (args.capture and not args.log) or (args.log and not args.kind):
        p.error("capture needs --log; logs need one profile and a positive run count")
    if args.budget and (args.log or args.kind != "q31"):
        p.error("--budget requires q31 and a separate budget capture")
    for index, name in enumerate(KINDS):
        if args.kind in (None, name):
            print(name)
            trace = host(index, args.cc)
            if args.budget:
                verify_budget(trace, *args.budget)
            if args.emulate:
                emulate(index)
            if args.log:
                target(index, args)
