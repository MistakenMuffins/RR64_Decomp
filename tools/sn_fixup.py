#!/usr/bin/env python3
"""Make egcs assembly output acceptable to SN Systems' asn64.

egcs writes a few GNU-as/ELF-only directives that asn64 rejects:
  .version / .type / .size / .ident     dropped
  duplicate `func:` label (before .ent)  second copy dropped
  .local X + .comm X,n,a                 -> .lcomm X,n   (what SN's own cc1n64 writes)
  .comm X,n,a                            -> .comm X,n
  .include "asm/nonmatchings/..."       inlined, converted from splat's GNU syntax
                                         (INCLUDE_ASM; see convert_splat below)
  .include "include/labels.inc"          dropped (GNU-as macros)
  .string "..." / .ascii "..."           -> .byte lists (asn64 has no .string)
Output uses CRLF line endings, which asn64 requires.

Usage: python tools/sn_fixup.py in.s out.s
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# spimdisasm's register names -> the plain numbers egcs writes.
GPR = ["zero", "at", "v0", "v1", "a0", "a1", "a2", "a3",
       "t0", "t1", "t2", "t3", "t4", "t5", "t6", "t7",
       "s0", "s1", "s2", "s3", "s4", "s5", "s6", "s7",
       "t8", "t9", "k0", "k1", "gp", "sp", "fp", "ra"]
FPR = ["fv0", "fv0f", "fv1", "fv1f", "ft0", "ft0f", "ft1", "ft1f",
       "ft2", "ft2f", "ft3", "ft3f", "fa0", "fa0f", "fa1", "fa1f",
       "ft4", "ft4f", "ft5", "ft5f", "fs0", "fs0f", "fs1", "fs1f",
       "fs2", "fs2f", "fs3", "fs3f", "fs4", "fs4f", "fs5", "fs5f"]
REGS = {n: f"${i}" for i, n in enumerate(GPR)}
REGS["s8"] = "$30"
REGS.update({n: f"$f{i}" for i, n in enumerate(FPR)})
REG_RE = re.compile(r"\$(" + "|".join(sorted(REGS, key=len, reverse=True)) + r")\b")


def convert_splat(path: str) -> list[str]:
    """Turn one splat/spimdisasm function file into SN asn64 syntax."""
    out: list[str] = []
    text = open(os.path.join(ROOT, path), encoding="latin-1").read()
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    for line in text.splitlines():
        s = line.strip()
        if not s or s.startswith(("nonmatching ", ".include", ".section", ".set gp")):
            continue
        m = re.match(r"glabel\s+(\w+)", s)
        if m:
            name = m.group(1)
            out += [f"\t.globl\t{name}", f"\t.ent\t{name}", f"{name}:"]
            continue
        m = re.match(r"endlabel\s+(\w+)", s)
        if m:
            out.append(f"\t.end\t{m.group(1)}")
            continue
        s = re.sub(r"(?<![\w$])\.L(\w+)", r"$L\1", s)   # .L800142BC -> $L800142BC
        m = re.match(r"jlabel\s+(\S+)", s)                 # jump-table target: global, so
        if m:                                              # the rodata's table can reach it
            out += [f"\t.globl\t{m.group(1)}", f"{m.group(1)}:"]
            continue
        s = REG_RE.sub(lambda m: REGS[m.group(1)], s)
        # `div $zero, a, b` is the bare instruction to GNU as but asn64's checking
        # macro; asn64 writes the bare instruction for `div a, b`.
        s = re.sub(r"^(d?divu?)\s+\$0\s*,\s*", r"\1\t", s)
        # GNU as puts `break n`'s code in bits 16-25; asn64 puts it lower.
        m = re.match(r"break\s+(\w+)$", s)
        if m:
            s = f".word\t0x{(int(m.group(1), 0) << 16) | 0xD:08X}"
        out.append(s if s.endswith(":") else "\t" + s)
    return out


def string_bytes(body: str) -> list[int]:
    """Decode the C-style escapes egcs writes inside a .string/.ascii operand."""
    out: list[int] = []
    i = 0
    while i < len(body):
        c = body[i]
        if c != "\\":
            out.append(ord(c))
            i += 1
            continue
        i += 1
        c = body[i]
        if c in "01234567":
            j = i
            while j < len(body) and j < i + 3 and body[j] in "01234567":
                j += 1
            out.append(int(body[i:j], 8) & 0xFF)
            i = j
            continue
        out.append({"n": 10, "t": 9, "r": 13, "b": 8, "f": 12, "v": 11, "a": 7}.get(c, ord(c)))
        i += 1
    return out


def fixup(text: str) -> str:
    seen_labels: set[str] = set()
    local_syms: set[str] = set()
    out: list[str] = []
    for line in text.splitlines():
        s = line.strip()
        m = re.match(r'\.include\s+"([^"]+)"$', s)
        if m:
            inc = m.group(1)
            if inc.startswith("asm/nonmatchings/"):
                out += convert_splat(inc)
            elif not inc.endswith("labels.inc"):
                out.append(line)
            continue
        m = re.match(r'\.(string|ascii)\s+"(.*)"$', s)
        if m:
            data = string_bytes(m.group(2)) + ([0] if m.group(1) == "string" else [])
            for k in range(0, len(data), 16):
                out.append("\t.byte\t" + ",".join(str(b) for b in data[k:k + 16]))
            continue
        if s == ".section .text":
            out.append("\t.text")
            continue
        if re.match(r"\.(version|type|size|ident)\b", s):
            continue
        m = re.match(r"\.local\s+(\w+)$", s)
        if m:
            local_syms.add(m.group(1))
            continue
        m = re.match(r"\.comm\s+(\w+)\s*,\s*(\d+)(?:\s*,\s*\d+)?$", s)
        if m:
            name, size = m.groups()
            directive = ".lcomm" if name in local_syms else ".comm"
            out.append(f"\t{directive}\t{name},{size}")
            continue
        if re.match(r"^[A-Za-z_]\w*:$", s):
            if s in seen_labels:
                continue
            seen_labels.add(s)
        out.append(line)
    return "\n".join(out) + "\n"


if __name__ == "__main__":
    src, dst = sys.argv[1], sys.argv[2]
    text = open(src, encoding="latin-1").read()
    open(dst, "w", encoding="latin-1", newline="\r\n").write(fixup(text))
