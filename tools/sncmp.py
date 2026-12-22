#!/usr/bin/env python3
"""Compare one function compiled by SN's ccn64 with the ROM.

Usage: python tools/sncmp.py OBJ ROM_OFFSET SIZE [ROM]

Pulls the code bytes out of an SN 'LNK' object (code records are
0x02 + u16 little-endian length + bytes) and lists every instruction,
marking real differences. Relocated fields (jal targets, %hi/%lo) are
ignored because the object isn't linked yet.
"""
import struct, sys

def code_bytes(obj):
    """Concatenate the .text code records of an SN LNK object.

    Sections are declared by 0x10 records (u16 id, u16 group, u8 align,
    pascal-string name) and selected by 0x06 records (u16 id). The walk
    is loose (patch records aren't decoded), so it resyncs on bytes that
    look like a valid record.
    """
    text_ids = set()
    i = 0
    while True:
        i = obj.find(b'\x10', i)
        if i < 0: break
        n = obj[i+6] if i + 7 < len(obj) else 0
        if obj[i+7:i+7+n] == b'.text': text_ids.add(struct.unpack('<H', obj[i+1:i+3])[0])
        i += 1
    out, cur, i = bytearray(), None, 0
    while i < len(obj) - 3:
        t = obj[i]
        if t == 0x06 and struct.unpack('<H', obj[i+1:i+3])[0] in text_ids | {1, 2, 3, 4, 5}:
            cur = struct.unpack('<H', obj[i+1:i+3])[0]; i += 3; continue
        if t == 0x02:
            n = struct.unpack('<H', obj[i+1:i+3])[0]
            if n and n % 4 == 0 and i + 3 + n <= len(obj):
                if cur in text_ids: out += obj[i+3:i+3+n]
                i += 3 + n; continue
        i += 1
    return bytes(out)

def norm(w):
    op = w >> 26
    if op in (2, 3): return w & 0xFC000000                       # j / jal
    if op == 0x0F: return w & 0xFFFF0000                         # lui
    if (w >> 21) & 31 == 1 and op in (0x09, 0x23, 0x31, 0x2B, 0x39): return w & 0xFFFF0000  # %lo($at)
    return w

def main():
    obj = open(sys.argv[1], 'rb').read()
    off, size = int(sys.argv[2], 16), int(sys.argv[3], 16)
    rom = open(sys.argv[4] if len(sys.argv) > 4 else 'baserom.us.z64', 'rb').read()[off:off+size]
    code = code_bytes(obj)
    start = code.find(rom[:4])
    code = code[start:start+size]
    diffs = 0
    for k in range(0, size, 4):
        a = struct.unpack('>I', code[k:k+4])[0] if k + 4 <= len(code) else 0
        b = struct.unpack('>I', rom[k:k+4])[0]
        bad = norm(a) != norm(b)
        diffs += bad
        print(f'{k:4x}  ours {a:08x}  rom {b:08x}{"  <-- differs" if bad else ""}')
    print(f'{diffs} of {size // 4} instructions differ')

main()
