#!/usr/bin/env python3
"""Make egcs assembly output acceptable to SN Systems' asn64.

egcs writes a few GNU-as/ELF-only directives that asn64 rejects:
  .version / .type / .size / .ident     dropped
  duplicate `func:` label (before .ent)  second copy dropped
  .local X + .comm X,n,a                 -> .lcomm X,n   (what SN's own cc1n64 writes)
  .comm X,n,a                            -> .comm X,n
Output uses CRLF line endings, which asn64 requires.

Usage: python tools/sn_fixup.py in.s out.s
"""
import re
import sys


def fixup(text: str) -> str:
    seen_labels: set[str] = set()
    local_syms: set[str] = set()
    out: list[str] = []
    for line in text.splitlines():
        s = line.strip()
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
