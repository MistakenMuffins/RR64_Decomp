#!/usr/bin/env python3
"""One tool for the per-function loop: look, name, translate, test.

  python tools/rr.py show <func>               draft C, callers, callees, status
  python tools/rr.py name <func> <new> [note]  record a name, refresh the drafts it touches
  python tools/rr.py next                      unnamed functions called by code we know
  python tools/rr.py test [--original] [--no-run]
        build RoadRash64Recompiled with the swaps in hybrid/swaps.cpp and start it
        (--original: build with no swaps, to compare against the recompiled game)

<func> can be a name (func_80021B0C, game_frame) or an address (0x80021B0C).
"""

from __future__ import annotations

import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import progress  # noqa: E402

ASM = ROOT / "asm" / "funcs" / "text"
M2C_OUT = ROOT / "build" / "m2c"
NAMES = ROOT / "symbols" / "names.txt"
NAME_RE = re.compile(r"^[A-Za-z_][A-Za-z0-9_]*$")


def load_rows() -> list[dict]:
    return progress.classify()


def find(rows: list[dict], key: str) -> dict:
    if key.lower().startswith("0x"):
        addr = int(key, 16)
        for r in rows:
            if int(r["addr"], 16) == addr:
                return r
    else:
        for r in rows:
            if r["name"] == key:
                return r
    sys.exit(f"error: no function '{key}' (try an address like 0x80021B0C)")


def call_graph() -> dict[str, set[str]]:
    """Direct calls (jal) per function, from the per-function asm."""
    graph = {}
    for path in ASM.glob("*.s"):
        graph[path.stem] = set(re.findall(r"\bjal\s+(\w+)", path.read_text()))
    return graph


def cmd_show(key: str) -> None:
    rows = load_rows()
    r = find(rows, key)
    name = r["name"]
    graph = call_graph()
    callers = sorted(f for f, callees in graph.items() if name in callees)
    callees = sorted(graph.get(name, ()))
    by_name = {x["name"]: x for x in rows}

    def tag(n: str) -> str:
        s = by_name.get(n, {}).get("status", "?")
        return f"{n} [{s}]"

    print(f"{name}  {r['addr']}  size {r['size']:#x}  status: {r['status']}")
    print(f"callers ({len(callers)}): " + ", ".join(tag(c) for c in callers))
    print(f"callees ({len(callees)}): " + ", ".join(tag(c) for c in callees))
    print(f"asm:   asm/funcs/text/{name}.s")
    draft = M2C_OUT / f"{name}.c"
    print(f"draft: build/m2c/{name}.c\n")
    if draft.exists():
        print(draft.read_text())


def cmd_name(key: str, new: str, note: str) -> None:
    if not NAME_RE.match(new):
        sys.exit(f"error: '{new}' is not a valid C identifier")
    rows = load_rows()
    r = find(rows, key)
    if any(x["name"] == new and x is not r for x in rows):
        sys.exit(f"error: '{new}' is already used")
    old = r["name"]
    addr = r["addr"]

    # Replace an existing line for this address, or append a new one.
    lines = NAMES.read_text().splitlines()
    entry = f"{new} = {addr};" + (f"  // {note}" if note else "")
    pattern = re.compile(rf"=\s*{addr}\s*;", re.IGNORECASE)
    for i, line in enumerate(lines):
        if pattern.search(line.split("//")[0]):
            lines[i] = entry
            break
    else:
        lines.append(entry)
    NAMES.write_text("\n".join(lines) + "\n")

    # Regenerate the asm, then the drafts that mention the function.
    subprocess.run([sys.executable, str(ROOT / "tools" / "disasm.py")], check=True,
                   stdout=subprocess.DEVNULL)
    touched = [p.stem for p in ASM.glob("*.s") if re.search(rf"\b{new}\b", p.read_text())]
    subprocess.run([sys.executable, str(ROOT / "tools" / "m2c_all.py"), *touched], check=True,
                   stdout=subprocess.DEVNULL)
    stale = M2C_OUT / f"{old}.c"
    if old != new and stale.exists():
        stale.unlink()

    print(f"{old} -> {new}  ({addr}); refreshed {len(touched)} drafts")
    src_hits = [p for p in (ROOT / "src").rglob("*") if p.suffix in {".cpp", ".hpp"}
                and re.search(rf"\b{old}\b", p.read_text(errors="ignore"))]
    src_hits += [p for p in (ROOT / "include").rglob("*.hpp")
                 if re.search(rf"\b{old}\b", p.read_text(errors="ignore"))]
    if old != new and src_hits:
        print("C++ still uses the old name in:")
        for p in src_hits:
            print(f"  {p.relative_to(ROOT)}")


def cmd_next() -> None:
    rows = load_rows()
    by_name = {r["name"]: r for r in rows}
    graph = call_graph()
    known = {r["name"] for r in rows if r["status"] in ("translated", "named")}
    found: dict[str, set[str]] = {}
    for caller in known:
        for callee in graph.get(caller, ()):
            if by_name.get(callee, {}).get("status") == "unnamed":
                found.setdefault(callee, set()).add(caller)
    print("Unnamed functions called by named or translated code, smallest first:")
    for name in sorted(found, key=lambda n: by_name[n]["size"]):
        r = by_name[name]
        print(f"  {r['addr']}  {r['size']:#6x}  {name:<16} called by {', '.join(sorted(found[name]))}")


RECOMP = ROOT / "RoadRash64Recompiled"
SWAPS = ROOT / "hybrid" / "swaps.cpp"
VSENV = ROOT / "tools" / "vsenv.cmd"
HYBRID_CMAKE_LINE = 'if(OPENROAD64_HYBRID)\n    include("${OPENROAD64_HYBRID}")\nendif()\n'


def run_vs(args: list[str], cwd: Path, log: Path) -> None:
    """Run a command inside the MSVC + clang-cl environment, output to a log."""
    with log.open("w") as f:
        proc = subprocess.run(["cmd", "/c", str(VSENV), *args], cwd=cwd, stdout=f,
                              stderr=subprocess.STDOUT)
    if proc.returncode != 0:
        tail = log.read_text(errors="ignore").splitlines()[-25:]
        print("\n".join(tail))
        sys.exit(f"error: {' '.join(args[:3])} failed; full log: {log}")


def active_swaps() -> list[int]:
    addrs = []
    for line in SWAPS.read_text().splitlines():
        if line.strip().startswith("//"):
            continue
        m = re.search(r"OPENROAD64_SWAP\(([0-9A-Fa-f]{8})\)", line)
        if m:
            addrs.append(int(m.group(1), 16))
    return addrs


def recomp_names() -> dict[int, str]:
    import tomllib
    with (RECOMP / "symbols" / "roadrash64.us.syms.bootstrap.toml").open("rb") as f:
        doc = tomllib.load(f)
    return {fn["vram"]: fn["name"] for s in doc["section"] for fn in s.get("functions", [])}


def write_config(swaps: list[int]) -> Path:
    """The recomp's config, with each swapped function's hooks replaced by ours."""
    names = recomp_names()
    swapped = {names[a]: a for a in swaps}

    # Declarations for the generated code. They must be extern "C" at file
    # scope: the recomp also compiles copies of the game code inside C++
    # namespaces (replay/prediction workers). Both include rr64_native.hpp,
    # which picks this header up next to it.
    native_src = RECOMP / "native" / "src"
    header = native_src / "openroad64_swaps.h"
    decls = "".join(f"void openroad64_swap_{a:08X}(uint8_t* rdram, recomp_context* ctx);\n"
                    for a in swaps)
    header.write_text("#pragma once\n// Generated by OpenRoad64 tools/rr.py test.\n"
                      "#include \"recomp.h\"\n"
                      "#ifdef __cplusplus\nextern \"C\" {\n#endif\n" + decls +
                      "#ifdef __cplusplus\n}\n#endif\n")
    native_hpp = native_src / "rr64_native.hpp"
    if "openroad64_swaps.h" not in native_hpp.read_text():
        with native_hpp.open("a") as f:
            f.write('\n// OpenRoad64 hybrid build (added by OpenRoad64 tools/rr.py)\n'
                    '#if __has_include("openroad64_swaps.h")\n#include "openroad64_swaps.h"\n#endif\n')

    src = (RECOMP / "config" / "roadrash64.us.toml").read_text()

    out_lines, dropped, in_hooks = [], {}, False
    for line in src.splitlines():
        if re.match(r"^hook\s*=\s*\[", line):
            in_hooks = True
            out_lines.append(line)
            for name, addr in swapped.items():
                fn = f"openroad64_swap_{addr:08X}"
                out_lines.append(f'    {{ func = "{name}", text = "{fn}(rdram, ctx); return;" }},')
            continue
        if in_hooks:
            if line.startswith("]"):
                in_hooks = False
            else:
                m = re.search(r'func\s*=\s*"(\w+)"', line)
                if m and m.group(1) in swapped:
                    dropped[m.group(1)] = dropped.get(m.group(1), 0) + 1
                    continue
        out_lines.append(line)
    config = RECOMP / "config" / "openroad64.generated.toml"
    text = "\n".join(out_lines) + "\n"
    write_config.changed = not config.exists() or config.read_text() != text
    if write_config.changed:
        config.write_text(text)
    for name, addr in swapped.items():
        note = f", dropped {dropped[name]} recomp hook(s)" if name in dropped else ""
        print(f"  swap 0x{addr:08X} {name}{note}")
    return config


def cmd_test(original: bool, launch: bool) -> None:
    logs = ROOT / "build" / "hybrid"
    logs.mkdir(parents=True, exist_ok=True)
    swaps = [] if original else active_swaps()
    print(f"{'Original build (no swaps)' if original else f'{len(swaps)} swapped function(s)'}:")
    config = write_config(swaps)

    if write_config.changed or not (RECOMP / "build" / "RecompiledFuncs" / "funcs_0.c").exists():
        print("Recompiling game code (swap list changed)...")
        run_vs([str(RECOMP / "build" / "toolchain" / "N64Recomp.exe"), str(config)],
               RECOMP, logs / "n64recomp.log")

    # Our small edits to the recomp's own sources (hybrid/recomp_edits.py).
    sys.path.insert(0, str(ROOT / "hybrid"))
    import recomp_edits
    for rel in recomp_edits.apply(RECOMP):
        print(f"  applied OpenRoad64 edit to {rel}")

    cmakelists = RECOMP / "native" / "CMakeLists.txt"
    if "OPENROAD64_HYBRID" not in cmakelists.read_text():
        with cmakelists.open("a") as f:
            f.write("\n# OpenRoad64 hybrid build (added by OpenRoad64 tools/rr.py)\n" + HYBRID_CMAKE_LINE)

    build_dir = RECOMP / "native" / "build"
    hybrid_cmake = (ROOT / "hybrid" / "hybrid.cmake").as_posix()
    cache = build_dir / "CMakeCache.txt"
    if not cache.exists() or hybrid_cmake not in cache.read_text(errors="ignore"):
        print("Configuring (first time only)...")
        run_vs(["cmake", "-S", "native", "-B", "native/build", "-G", "Ninja",
                "-DCMAKE_BUILD_TYPE=Release", "-DCMAKE_C_COMPILER=clang-cl",
                "-DCMAKE_CXX_COMPILER=clang-cl", "-DRR64_BUILD_TESTS=OFF",
                f"-DOPENROAD64_HYBRID={hybrid_cmake}"], RECOMP, logs / "configure.log")

    print("Building...")
    run_vs(["cmake", "--build", "native/build", "--target", "RoadRash64Recompiled"],
           RECOMP, logs / "build.log")
    exe = build_dir / "bin" / "RoadRash64Recompiled.exe"
    print(f"Built {exe}")

    if launch:
        run_log = logs / "game.log"
        subprocess.Popen([str(exe)], cwd=exe.parent, stdout=run_log.open("w"),
                         stderr=subprocess.STDOUT)
        print(f"Started the game; its output goes to {run_log}")


def main() -> int:
    args = sys.argv[1:]
    if not args or args[0] in {"-h", "--help"}:
        print(__doc__)
        return 0
    cmd = args[0]
    if cmd == "show" and len(args) == 2:
        cmd_show(args[1])
    elif cmd == "name" and len(args) >= 3:
        cmd_name(args[1], args[2], " ".join(args[3:]))
    elif cmd == "next" and len(args) == 1:
        cmd_next()
    elif cmd == "test" and set(args[1:]) <= {"--original", "--no-run"}:
        cmd_test("--original" in args, "--no-run" not in args)
    else:
        print(__doc__)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
