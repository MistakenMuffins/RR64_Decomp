#!/usr/bin/env python3
"""Disassemble Road Rash 64 (USA v1.0) into one .s file per function.

Inputs:
  rom/roadrash64.us.z64                 user-supplied ROM (never committed)
  symbols/roadrash64.us.syms.toml       function boundaries + names

Outputs (ROM-derived, git-ignored):
  build/symbol_addrs.txt                splat/spimdisasm style symbol list
  asm/funcs/text/<func>.s               per-function assembly + its rodata (m2c input)
  asm/funcs/rodata/                     rodata not owned by a single function
  asm/data/                             .data and leftover .rodata
"""

from __future__ import annotations

import hashlib
import subprocess
import sys
import tomllib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ROM = ROOT / "rom" / "roadrash64.us.z64"
SYMS = ROOT / "symbols" / "roadrash64.us.syms.toml"
EXTRA_SYMS = ROOT / "symbols" / "names.txt"  # hand-assigned names (name = 0xADDR;)
SUPPORTED_SHA1 = "87727a298f583ec8325f5655088ff21e37b335b2"

# Main code segment: ROM offset -> VRAM is a constant shift.
VRAM_SHIFT = 0x80000400 - 0x1000
RODATA_START = 0x1040                    # after the entry stub: jump tables, floats, strings
TEXT_START, TEXT_END = 0x9230, 0x9D740   # main_text_0 .. end of main_text_1
DATA_START, DATA_END = 0x9D740, 0xAA4C0  # .data up to .bss (0x800A98C0)


def write_splits(out: Path) -> None:
    """spimdisasm file-splits csv: one entry per region, so rodata gets
    attached to the functions that reference it."""
    rows = [
        (".rodata", None), (RODATA_START, "rodata"),
        (".text", None), (TEXT_START, "text"),
        (".data", None), (DATA_START, "data"),
    ]
    lines = []
    for item, name in rows:
        if name is None:
            lines.append(f"offset,vram,{item}")
        else:
            lines.append(f"{item:X},{item + VRAM_SHIFT:X},{name}")
    lines.append(f"{DATA_END:X},{DATA_END + VRAM_SHIFT:X},.end")
    out.write_text("\n".join(lines) + "\n")


def load_symbols() -> list[dict]:
    with SYMS.open("rb") as f:
        doc = tomllib.load(f)
    funcs = []
    for section in doc["section"]:
        for fn in section.get("functions", []):
            funcs.append({**fn, "section": section["name"]})
    return funcs


def load_overrides() -> dict[int, str]:
    """Hand-picked names; these win over the generated func_XXXXXXXX names."""
    names: dict[int, str] = {}
    if EXTRA_SYMS.exists():
        for line in EXTRA_SYMS.read_text().splitlines():
            line = line.split("//")[0].strip()
            if not line:
                continue
            name, addr = (p.strip().rstrip(";") for p in line.split("="))
            names[int(addr, 16)] = name
    return names


def write_symbol_addrs(funcs: list[dict], out: Path) -> None:
    overrides = load_overrides()
    lines = []
    func_addrs = set()
    for fn in funcs:
        func_addrs.add(fn["vram"])
        name = overrides.get(fn["vram"], fn["name"])
        lines.append(f"{name} = 0x{fn['vram']:08X}; // type:func size:0x{fn['size']:X}")

    # Names for non-function addresses become plain data symbols. A data
    # symbol inside .text makes spimdisasm treat the rest of .text as data,
    # so those are rejected.
    text_lo, text_hi = TEXT_START + VRAM_SHIFT, TEXT_END + VRAM_SHIFT
    for addr, name in sorted(overrides.items()):
        if addr in func_addrs:
            continue
        if text_lo <= addr < text_hi:
            print(f"warning: {name} (0x{addr:08X}) is inside .text but not a known "
                  "function start; ignored", file=sys.stderr)
            continue
        lines.append(f"{name} = 0x{addr:08X};")
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text("\n".join(lines) + "\n")


def main() -> int:
    if not ROM.exists():
        print(f"error: put your ROM at {ROM}", file=sys.stderr)
        return 1
    if hashlib.sha1(ROM.read_bytes()).hexdigest() != SUPPORTED_SHA1:
        print("error: ROM is not Road Rash 64 USA v1.0 (big-endian .z64)", file=sys.stderr)
        return 2

    funcs = load_symbols()
    sym_addrs = ROOT / "build" / "symbol_addrs.txt"
    write_symbol_addrs(funcs, sym_addrs)
    splits = ROOT / "build" / "splits.csv"
    write_splits(splits)

    cmd = [
        sys.executable, "-m", "spimdisasm", "singleFileDisasm",
        str(ROM), str(ROOT / "asm" / "text"),
        "--file-splits", str(splits),
        "--data-output", str(ROOT / "asm" / "data"),
        "--split-functions", str(ROOT / "asm" / "funcs"),
        "--symbol-addrs", str(sym_addrs),
        "--compiler", "GCC",
        "--libultra-syms", "--hardware-regs",
        "--quiet",
    ]
    print(f"Disassembling {len(funcs)} functions...")
    return subprocess.call(cmd)


if __name__ == "__main__":
    raise SystemExit(main())
