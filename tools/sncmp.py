#!/usr/bin/env python3
"""Compare one function compiled by SN's ccn64 with the ROM.

Usage: python tools/sncmp.py OBJ ROM_OFFSET SIZE [ROM]

Pulls the code bytes out of an SN 'LNK' object (code records are
0x02 + u16 little-endian length + bytes) and lists every instruction,
marking real differences. Relocated fields (jal targets, %hi/%lo) are
ignored because the object isn't linked yet.
"""
import os, struct, sys

def code_bytes(obj):
    """The .text bytes of an SN LNK object (parsed with tools/lnk2elf.py), and
    the offsets of every word that has a relocation."""
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import lnk2elf
    sections, _, _ = lnk2elf.parse(obj)
    text = [s for s in sections.values() if s.name == ".text"][0]
    return bytes(text.data), {pos & ~3 for pos, _, _, _ in text.relocs}

def norm(w):
    op = w >> 26
    if op in (2, 3): return w & 0xFC000000                       # j / jal
    if op == 0x0F: return w & 0xFFFF0000                         # lui
    if (w >> 21) & 31 == 1 and op in (0x09, 0x23, 0x31, 0x2B, 0x39): return w & 0xFFFF0000  # %lo($at)
    return w

def masked(w, reloc):
    if reloc:
        w = w & 0xFC000000 if w >> 26 in (2, 3) else w & 0xFFFF0000
    return norm(w)

def find_start(code, relocated, rom):
    """Offset of the function in the object: where the most of its words match
    the ROM, ignoring relocated fields. Ties go to the earliest place."""
    n = len(rom) // 4
    want = [struct.unpack('>I', rom[k*4:k*4+4])[0] for k in range(n)]
    best, best_score = 0, -1
    for start in range(0, len(code) - 3, 4):
        score = 0
        for k in range(n):
            if start + k * 4 + 4 > len(code):
                break
            a = struct.unpack('>I', code[start+k*4:start+k*4+4])[0]
            r = start + k * 4 in relocated
            score += masked(a, r) == masked(want[k], r)
        if score > best_score:
            best, best_score = start, score
    return best

def main():
    obj = open(sys.argv[1], 'rb').read()
    off, size = int(sys.argv[2], 16), int(sys.argv[3], 16)
    rom = open(sys.argv[4] if len(sys.argv) > 4 else 'baserom.us.z64', 'rb').read()[off:off+size]
    code, relocated = code_bytes(obj)
    start = find_start(code, relocated, rom)
    code = code[start:start+size]
    relocated = {p - start for p in relocated}
    diffs = 0
    for k in range(0, size, 4):
        a = struct.unpack('>I', code[k:k+4])[0] if k + 4 <= len(code) else 0
        b = struct.unpack('>I', rom[k:k+4])[0]
        if k in relocated:
            a, b = a & 0xFFFF0000 if a >> 26 not in (2, 3) else a & 0xFC000000, b & 0xFFFF0000 if b >> 26 not in (2, 3) else b & 0xFC000000
        bad = norm(a) != norm(b)
        diffs += bad
        print(f'{k:4x}  ours {a:08x}  rom {b:08x}{"  <-- differs" if bad else ""}')
    print(f'{diffs} of {size // 4} instructions differ')

main()
