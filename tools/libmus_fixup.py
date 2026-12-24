#!/usr/bin/env python3
"""Turn gcc 2.7.2's output for libmus (src/libmus*.c) into input for today's GNU as.

libmus came with Nintendo's SDK, built with a Cygnus gcc 2.7.2 and a 1990s GNU as, not with the game's
egcs + asn64 (docs/compiler.md). gas still fills delay slots and inserts hazard nops as it did then; what
it does differently today is written out here:
  move d,s           old gas: addu d,s,$0        (now: or)
  div/rem[u]         old gas: divide first, then the zero check (now: divide in the check's delay slot)
  li.d f,K           old gas: always an 8-byte constant in .rodata
  .set noreorder     old gas: first writes all the nops the last two instructions could need (1 after a
                     move to or from the FPU, 2 after a compare or mflo/mfhi; now: only what is needed)
  mul.s/mul.d/mult   a nop in front, right after another one, a label or a branch's delay slot (the first
                     VR4300s' multiply bug)
The file's .text and .rodata are padded to 16 bytes at the end, as the SDK's objects were.

Usage: python tools/libmus_fixup.py in.s out.s
"""
import re
import struct
import sys


def divide(op, rd, rs, rt, n):
    """The checked divide the 1990s gas expanded div/rem to."""
    signed = not op.endswith("u")
    out = [".set\tnoreorder", ".set\tnoat", f"{'div' if signed else 'divu'}\t$0,{rs},{rt}",
           f"bne\t{rt},$0,$LD{n}a", "nop", "break\t7", f"$LD{n}a:"]
    if signed:
        out += ["li\t$1,-1", f"bne\t{rt},$1,$LD{n}b", "lui\t$1,0x8000", f"bne\t{rs},$1,$LD{n}b",
                "nop", "break\t6", f"$LD{n}b:"]
    out += [".set\tat", ".set\treorder", f"{'mfhi' if op.startswith('rem') else 'mflo'}\t{rd}"]
    return [s if s.endswith(":") else "\t" + s for s in out]


def delay(s):
    """How many instructions after s the 1990s gas kept clear of it."""
    op = s.split()[0]
    if op.startswith("c.") or op in ("mflo", "mfhi", "mult", "div", "divu", "rem", "remu"):
        return 0 if op == "mult" and "," in s and s.count(",") == 1 else 2
    return 1 if op in ("mtc1", "mfc1", "li.s", "ctc1", "cfc1") else 0


def fixup(text):
    out, n, doubles, start, need, noreorder, mul = [], 0, 0, 0, 0, False, False
    for line in text.splitlines():
        s = line.split("#")[0].strip() if not line.lstrip().startswith(".") else line.strip()
        if s == ".set\tnoreorder":
            out += ["\tnop"] * need
            need, noreorder = 0, True
        elif s == ".set\treorder":
            noreorder, mul = False, True
        elif s.endswith(":"):
            mul = True
        elif s and not s.startswith((".", "$")):
            if s.startswith(("div", "rem")) and not s.startswith("div."):
                out += ["\tnop"] * need
            if s.startswith("mul") and mul:
                out.append("\tnop")
            mul = s.startswith("mul")
            size = 2 if re.match(r"(l|s)\S+\t\$\w+,[A-Za-z_]", s) else 1    # a global: lui + load or store
            need = 0 if noreorder else max(need - size, delay(s))
        m = re.match(r"move\t(\$\w+),(\$\w+)$", s)
        if m:
            out.append(f"\taddu\t{m[1]},{m[2]},$0")
            continue
        m = re.match(r"(div|divu|rem|remu)\t(\$\w+),(\$\w+),(\$\w+)$", s)
        if m:
            n += 1
            out += divide(*m.groups(), n)
            continue
        m = re.match(r"li\.d\t(\$f\d+),(\S+)$", s)
        if m:
            hi, lo = struct.unpack(">II", struct.pack(">d", float(m[2])))
            # in front of the function: a section switch inside it would cost hazard nops
            out[start:start] = ["\t.section\t.rodata", "\t.align\t3", f"$LCD{doubles}:",
                                f"\t.word\t0x{hi:08x},0x{lo:08x}", "\t.text"]
            start += 5
            out.append(f"\tl.d\t{m[1]},$LCD{doubles}")
            doubles += 1
            continue
        if re.match(r"\.(set\s+nobopt|file|loc|set\s+volatile|set\s+novolatile)\b", s):
            continue
        if s.startswith(".ent"):
            start = len(out)
        out.append(line)
    out += ["\t.text", "\t.align\t4", "\t.section\t.rodata", "\t.align\t4"]
    return "\n".join(out) + "\n"


if __name__ == "__main__":
    src = open(sys.argv[1], encoding="latin-1").read()
    open(sys.argv[2], "w", encoding="latin-1", newline="\n").write(fixup(src))
