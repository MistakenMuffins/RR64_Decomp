#!/usr/bin/env python3
"""Run m2c over every per-function .s file to produce draft C (reference only).

Drafts land in build/m2c/<func>.c (ROM-derived, git-ignored). They are a
starting point for hand-written C++ in src/, never compiled directly.

Usage:
  python tools/m2c_all.py                 # all functions
  python tools/m2c_all.py func_80008794   # specific functions
"""

from __future__ import annotations

import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
M2C = ROOT / "tools" / "vendor" / "m2c" / "m2c.py"
FUNCS = ROOT / "asm" / "funcs" / "text"  # each file carries its own rodata (jump tables, floats)
DATA = sorted((ROOT / "asm" / "data").glob("*.s"))
CONTEXT = ROOT / "include" / "m2c_context.h"
OUT = ROOT / "build" / "m2c"


NOT_C = ROOT / "symbols" / "not_c.txt"


def load_not_c() -> set[str]:
    names = set()
    for line in NOT_C.read_text().splitlines():
        line = line.split("//")[0].strip()
        if line:
            names.add(line)
    return names


def run(asm: Path) -> tuple[str, bool]:
    cmd = [sys.executable, str(M2C), "--target", "mips-gcc-c", "--valid-syntax"]
    if CONTEXT.exists():
        cmd += ["--context", str(CONTEXT)]
    cmd += [str(asm), *map(str, DATA)]
    proc = subprocess.run(cmd, capture_output=True, text=True)
    # m2c prints its error messages to stdout, so keep both streams on failure.
    out = proc.stdout if proc.returncode == 0 else f"/* m2c failed:\n{proc.stdout}{proc.stderr}\n*/\n"
    (OUT / f"{asm.stem}.c").write_text(out)
    return asm.stem, proc.returncode == 0


def main() -> int:
    OUT.mkdir(parents=True, exist_ok=True)
    wanted = set(sys.argv[1:])
    skip = load_not_c()
    files = [
        p for p in sorted(FUNCS.glob("*.s"))
        if ((p.stem in wanted) if wanted else (p.stem not in skip and not p.stem.startswith("T_")))
    ]
    failed = []
    with ThreadPoolExecutor() as pool:
        for i, (name, ok) in enumerate(pool.map(run, files), 1):
            if not ok:
                failed.append(name)
            if i % 100 == 0:
                print(f"  {i}/{len(files)}")
    print(f"done: {len(files) - len(failed)} ok, {len(failed)} failed -> {OUT}")
    for name in failed:
        print(f"  failed: {name}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
