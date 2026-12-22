#!/usr/bin/env python3
"""Report how far the C++ reimplementation has got, function by function.

Each function in the symbol map gets one status:
  translated  src/ has an `// orig: 0x8XXXXXXX` comment for its address
  library     libultra / audio / music-player / debug code; the port layer
              replaces it instead of translating it
  named       has a real name (from names.txt or the recomp map), not yet translated
  unnamed     still func_XXXXXXXX
  not_c       data or hand-written asm (symbols/not_c.txt); excluded from totals

Usage:
  python tools/progress.py                 # summary
  python tools/progress.py --list named    # list functions with a status
  python tools/progress.py --csv out.csv   # full table
"""

from __future__ import annotations

import argparse
import csv
import re
import tomllib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SYMS = ROOT / "symbols" / "roadrash64.us.syms.toml"
NAMES = ROOT / "symbols" / "names.txt"
NOT_C = ROOT / "symbols" / "not_c.txt"
SRC = ROOT / "src"

STATUSES = ["translated", "library", "named", "unnamed"]

# Names from the recomp map that are game code, not library code.
GAME_NAMES = re.compile(r"^(recomp_entrypoint|game_thread_entry|audio_thread_entry)")
# The recomp map's "__dummy_copy_X" / "X_copy_Y" names come from matching tiny
# functions by signature. They aren't reliable, so they count as unnamed.
UNRELIABLE = re.compile(r"_copy_[0-9A-F]{8}$")
# Library prefixes also applied to names we assign ourselves.
LIBRARY = re.compile(r"^(_*os[A-Z_]|__rmon|rmon|_*al[A-Z]|alN_|n_al|_n_|_*gu[A-Z]|__sc|_*Mus|__udiv|__ll)")


def read_list(path: Path) -> list[str]:
    out = []
    if path.exists():
        for line in path.read_text().splitlines():
            line = line.split("//")[0].strip()
            if line:
                out.append(line)
    return out


def load_names() -> dict[int, str]:
    names = {}
    for line in read_list(NAMES):
        name, addr = (p.strip().rstrip(";") for p in line.split("="))
        names[int(addr, 16)] = name
    return names


def translated_addrs() -> set[int]:
    found = set()
    pattern = re.compile(r"\borig:\s*0x(8[0-9A-Fa-f]{7})\b")
    for path in SRC.rglob("*"):
        if path.suffix in {".cpp", ".hpp", ".h", ".cc"}:
            found.update(int(m, 16) for m in pattern.findall(path.read_text(errors="ignore")))
    return found


def classify() -> list[dict]:
    with SYMS.open("rb") as f:
        doc = tomllib.load(f)
    names = load_names()
    not_c = set(read_list(NOT_C))
    done = translated_addrs()

    rows = []
    for section in doc["section"]:
        for fn in section.get("functions", []):
            addr, orig = fn["vram"], fn["name"]
            name = names.get(addr, orig)
            recomp_named = not orig.startswith("func_") and not UNRELIABLE.search(orig)
            if name in not_c or orig in not_c:
                status = "not_c"
            elif addr in done:
                status = "translated"
            elif LIBRARY.match(name) or (recomp_named and not GAME_NAMES.match(orig)
                                         and addr not in names):
                status = "library"
            elif addr in names or recomp_named:
                status = "named"
            else:
                status = "unnamed"
            rows.append({"addr": f"0x{addr:08X}", "name": name, "size": fn["size"],
                         "status": status})
    return rows


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--list", choices=STATUSES + ["not_c"], help="list functions with this status")
    parser.add_argument("--csv", type=Path, help="write the full table to a CSV file")
    args = parser.parse_args()

    rows = classify()
    if args.csv:
        with args.csv.open("w", newline="") as f:
            writer = csv.DictWriter(f, fieldnames=["addr", "name", "size", "status"])
            writer.writeheader()
            writer.writerows(rows)
    if args.list:
        for r in rows:
            if r["status"] == args.list:
                print(f"{r['addr']}  {r['size']:#7x}  {r['name']}")
        return 0

    counted = [r for r in rows if r["status"] != "not_c"]
    total_n = len(counted)
    total_b = sum(r["size"] for r in counted)
    game = [r for r in counted if r["status"] != "library"]
    game_b = sum(r["size"] for r in game)

    print(f"{'status':<12}{'functions':>10}{'%':>7}{'bytes':>10}{'%':>7}")
    for status in STATUSES:
        sel = [r for r in counted if r["status"] == status]
        n, b = len(sel), sum(r["size"] for r in sel)
        print(f"{status:<12}{n:>10}{100*n/total_n:>6.1f}%{b:>10}{100*b/total_b:>6.1f}%")
    print(f"{'total':<12}{total_n:>10}{'':>7}{total_b:>10}")
    done_b = sum(r["size"] for r in game if r["status"] == "translated")
    print(f"\nGame code (excluding library): {len(game)} functions, {game_b:#x} bytes; "
          f"{100*done_b/game_b:.1f}% translated by size")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
