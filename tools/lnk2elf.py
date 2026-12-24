#!/usr/bin/env python3
"""Convert an SN Systems 'LNK' object (from asn64) into a MIPS ELF object.

Road Rash 64 was assembled with SN's asn64, which writes Psy-Q style LNK
objects that GNU ld can't read. This turns one into a big-endian
ELF32 relocatable with .text/.rodata/.data/.bss, a symbol table and REL
relocations, so the rest of the build can stay GNU.

Only the records asn64 produces for plain C are handled; anything else
stops with an error naming the record, so it can be added deliberately.

Usage: python tools/lnk2elf.py in.obj out.o
"""
from __future__ import annotations

import struct
import sys
from dataclasses import dataclass, field

# LNK section name -> ELF section name
SECTION_NAMES = {".rdata": ".rodata", ".text": ".text", ".data": ".data",
                 ".bss": ".bss", ".sdata": ".sdata", ".sbss": ".sbss"}
# LNK patch type -> (ELF reloc type, field)
R_MIPS_32, R_MIPS_26, R_MIPS_HI16, R_MIPS_LO16 = 2, 4, 5, 6
# 0x08: the words of a C switch's jump table (confirmed by RR_frontendRender, 2026-12-23).
PATCH_TYPES = {0x08: R_MIPS_32, 0x10: R_MIPS_32, 0x5C: R_MIPS_26, 0x60: R_MIPS_HI16, 0x62: R_MIPS_LO16}


@dataclass
class Section:
    name: str
    align: int
    data: bytearray = field(default_factory=bytearray)
    bss_size: int = 0
    relocs: list = field(default_factory=list)   # (offset, type, target, addend)


@dataclass
class Symbol:
    name: str
    section: int | None      # LNK section id, None = undefined
    value: int = 0
    is_global: bool = True


class Reader:
    def __init__(self, data: bytes):
        self.d, self.i = data, 0

    def u8(self):
        v = self.d[self.i]; self.i += 1; return v

    def u16(self):
        v = struct.unpack_from("<H", self.d, self.i)[0]; self.i += 2; return v

    def u32(self):
        v = struct.unpack_from("<I", self.d, self.i)[0]; self.i += 4; return v

    def pstr(self):
        n = self.u8(); s = self.d[self.i:self.i + n].decode("latin-1"); self.i += n; return s


def read_expr(r: Reader):
    """Return (target, addend): target is ('sym', id) or ('sect', id) or None."""
    t = r.u8()
    if t == 0x00:
        return None, r.u32()
    if t == 0x02:
        return ("sym", r.u16()), 0
    if t == 0x04:
        return ("sect", r.u16()), 0
    if t == 0x2C:                                   # add
        a_t, a_v = read_expr(r)
        b_t, b_v = read_expr(r)
        if a_t and b_t:
            raise SystemExit("lnk2elf: can't add two symbols")
        return a_t or b_t, (a_v + b_v) & 0xFFFFFFFF
    if t == 0x2E:                                   # symbol minus constant (&sym + 0x80000000 comes out so)
        a_t, a_v = read_expr(r)
        b_t, b_v = read_expr(r)
        if bool(a_t) == bool(b_t):
            raise SystemExit("lnk2elf: can only subtract a constant from a symbol")
        return (a_t, (a_v - b_v) & 0xFFFFFFFF) if a_t else (b_t, (b_v - a_v) & 0xFFFFFFFF)
    raise SystemExit(f"lnk2elf: unknown expression type {t:#x} at {r.i - 1:#x}")


def parse(data: bytes):
    if data[:3] != b"LNK":
        raise SystemExit("lnk2elf: not an SN LNK object")
    r = Reader(data); r.i = 4
    sections: dict[int, Section] = {}
    symbols: dict[int, Symbol] = {}
    locals_: list[Symbol] = []
    cur = None
    chunk_start = 0
    while r.i < len(data):
        at = r.i
        t = r.u8()
        if t == 0x00:
            break
        elif t == 0x02:                              # bytes
            n = r.u16()
            sec = sections[cur]
            if sec.name in (".bss", ".sbss"):        # .align writes its zeros as bytes
                sec.bss_size += n; r.i += n
                continue
            chunk_start = len(sec.data)
            sec.data += data[r.i:r.i + n]; r.i += n
        elif t == 0x06:                              # switch section
            cur = r.u16()
        elif t == 0x08:                              # zeroes
            n = r.u32()
            sec = sections[cur]
            if sec.name in (".bss", ".sbss"):
                sec.bss_size += n
            else:
                chunk_start = len(sec.data)
                sec.data += bytes(n)
        elif t == 0x0A:                              # patch
            ptype, off = r.u8(), r.u16()
            target, addend = read_expr(r)
            if ptype not in PATCH_TYPES:
                raise SystemExit(f"lnk2elf: unknown patch type {ptype:#x} at {at:#x}")
            rtype = PATCH_TYPES[ptype]
            sec = sections[cur]
            pos = chunk_start + off
            if rtype in (R_MIPS_HI16, R_MIPS_LO16):
                pos -= 2                             # patch points at the low halfword
            sec.relocs.append((pos, rtype, target, addend))
        elif t == 0x0C:                              # exported symbol
            sid, sect, off = r.u16(), r.u16(), r.u32()
            symbols[sid] = Symbol(r.pstr(), sect, off)
        elif t == 0x0E:                              # imported symbol
            sid = r.u16()
            symbols[sid] = Symbol(r.pstr(), None)
        elif t == 0x10:                              # section definition
            sid, _group, align = r.u16(), r.u16(), r.u8()
            name = r.pstr()
            sections[sid] = Section(name, align)
        elif t == 0x12:                              # local symbol
            sect, off = r.u16(), r.u32()
            locals_.append(Symbol(r.pstr(), sect, off, is_global=False))
        elif t == 0x1C:                              # source file name
            r.u16(); r.pstr()
        elif t == 0x2E:                              # cpu type
            r.u8()
        else:
            raise SystemExit(f"lnk2elf: unknown record {t:#x} at {at:#x}")
    return sections, symbols, locals_


def apply_addend(data: bytearray, pos: int, rtype: int, addend: int):
    """MIPS REL: the addend lives in the instruction/word itself."""
    w = struct.unpack_from(">I", data, pos)[0]
    if rtype == R_MIPS_32:
        w = (w + addend) & 0xFFFFFFFF
    elif rtype == R_MIPS_26:
        w = (w & 0xFC000000) | (((w & 0x3FFFFFF) + (addend >> 2)) & 0x3FFFFFF)
    elif rtype == R_MIPS_HI16:
        w = (w & 0xFFFF0000) | (((addend + 0x8000) >> 16) & 0xFFFF)
    elif rtype == R_MIPS_LO16:
        w = (w & 0xFFFF0000) | (addend & 0xFFFF)
    struct.pack_into(">I", data, pos, w)


def write_elf(sections, symbols, locals_, path):
    # ELF sections we emit, in order (index 0 is the null section).
    out = [s for s in sections.values() if s.name in SECTION_NAMES and (s.data or s.bss_size)]
    elf_index = {id(s): i + 1 for i, s in enumerate(out)}
    lnk_to_elf = {sid: elf_index[id(s)] for sid, s in sections.items() if id(s) in elf_index}

    # Symbol table: null, section symbols, locals, then globals.
    strtab = bytearray(b"\0")
    def add_str(s):
        off = len(strtab); strtab.extend(s.encode("latin-1") + b"\0"); return off

    syms = [(0, 0, 0, 0, 0, 0)]                       # name, value, size, info, other, shndx
    sect_sym = {}
    for sec in out:
        sect_sym[elf_index[id(sec)]] = len(syms)
        syms.append((0, 0, 0, 3, 0, elf_index[id(sec)]))          # STT_SECTION, STB_LOCAL
    for s in locals_:
        if s.section in lnk_to_elf:
            syms.append((add_str(s.name), s.value, 0, 0, 0, lnk_to_elf[s.section]))
    # One local symbol per variable that %hi/%lo reach by section + offset. With the offset in the
    # instructions instead, ld pairs a %hi with the next %lo of the same section, which after
    # scheduling can be another variable's, and gets the carry wrong.
    local_sym = {}
    for sec in out:
        for pos, rtype, (kind, tid), addend in sec.relocs:
            if rtype not in (R_MIPS_HI16, R_MIPS_LO16):
                continue
            if kind == "sym":
                if symbols[tid].section is None:
                    continue
                key = (symbols[tid].section, symbols[tid].value + addend)
            else:
                key = (tid, addend)
            if key not in local_sym:
                local_sym[key] = len(syms)
                syms.append((0, key[1], 0, 0, 0, lnk_to_elf[key[0]]))
    first_global = len(syms)
    sym_index = {}
    for sid, s in sorted(symbols.items()):
        shndx = lnk_to_elf.get(s.section, 0) if s.section is not None else 0
        stype = 2 if shndx and sections[s.section].name == ".text" else (1 if shndx else 0)
        sym_index[sid] = len(syms)
        # Jump-table targets in INCLUDE_ASM code: sn_fixup exports splat's `.L` labels as
        # `$L` (asn64 drops `.L` symbols); give them back the name splat's rodata uses.
        name = ".L" + s.name[2:] if s.name.startswith("$L") else s.name
        syms.append((add_str(name), s.value, 0, (1 << 4) | stype, 0, shndx))

    # Relocations, addends folded into the data.
    rel_sections = []
    for sec in out:
        if not sec.relocs:
            continue
        rel = bytearray()
        for pos, rtype, target, addend in sec.relocs:
            kind, tid = target
            if kind == "sym":
                s = symbols[tid]
                if s.section is not None:            # defined here: make it section-relative
                    sym = sect_sym[lnk_to_elf[s.section]]
                    addend += s.value
                else:
                    sym = sym_index[tid]
            else:
                sym = sect_sym[lnk_to_elf[tid]]
            if rtype in (R_MIPS_HI16, R_MIPS_LO16):
                key = (tid, addend) if kind == "sect" else (symbols[tid].section, addend)
                if key in local_sym:
                    sym, addend = local_sym[key], 0
            apply_addend(sec.data, pos, rtype, addend)
            rel += struct.pack(">II", pos, (sym << 8) | rtype)
        rel_sections.append((sec, rel))

    shstrtab = bytearray(b"\0")
    def add_shstr(s):
        off = len(shstrtab); shstrtab.extend(s.encode() + b"\0"); return off

    # Lay out: header, section data, then section headers.
    blobs = []          # (name, type, flags, data, link, info, align, entsize, size)
    for sec in out:
        name = SECTION_NAMES[sec.name]
        if sec.name in (".bss", ".sbss"):
            blobs.append((name, 8, 3, b"", 0, 0, sec.align, 0, sec.bss_size))      # NOBITS, WA
        else:
            flags = 6 if name == ".text" else (3 if name in (".data", ".sdata") else 2)
            blobs.append((name, 1, flags, bytes(sec.data), 0, 0, sec.align, 0, len(sec.data)))
    symtab_idx = len(out) + 1 + len(rel_sections)
    for sec, rel in rel_sections:
        blobs.append((".rel" + SECTION_NAMES[sec.name], 9, 0, bytes(rel), symtab_idx,
                      elf_index[id(sec)], 4, 8, len(rel)))
    symdata = b"".join(struct.pack(">IIIBBH", *s) for s in syms)
    blobs.append((".symtab", 2, 0, symdata, symtab_idx + 1, first_global, 4, 16, len(symdata)))
    blobs.append((".strtab", 3, 0, bytes(strtab), 0, 0, 1, 0, len(strtab)))
    shstr_name = add_shstr(".shstrtab")
    names = [add_shstr(b[0]) for b in blobs]
    blobs.append((".shstrtab", 3, 0, b"", 0, 0, 1, 0, 0))

    body = bytearray()
    offsets = []
    pos = 52
    for i, b in enumerate(blobs):
        data = bytes(shstrtab) if b[0] == ".shstrtab" and i == len(blobs) - 1 else b[3]
        pad = (-pos) % max(b[6], 1)
        body += bytes(pad); pos += pad
        offsets.append(pos)
        body += data; pos += len(data)
    pad = (-pos) % 4
    body += bytes(pad); pos += pad
    shoff = pos

    shdrs = bytearray(bytes(40))
    for i, b in enumerate(blobs):
        name_off = shstr_name if i == len(blobs) - 1 else names[i]
        size = len(shstrtab) if i == len(blobs) - 1 else b[8]
        shdrs += struct.pack(">IIIIIIIIII", name_off, b[1], b[2], 0, offsets[i], size,
                             b[4], b[5], b[6], b[7])

    ehdr = struct.pack(">16sHHIIIIIHHHHHH",
                       b"\x7fELF\x01\x02\x01" + bytes(9),
                       1, 8, 1, 0, 0, shoff,
                       0x20000000 | 0x1000 | 0x1,      # EF_MIPS_ARCH_3? use MIPS II + noreorder
                       52, 0, 0, 40, len(blobs) + 1, len(blobs))
    with open(path, "wb") as f:
        f.write(ehdr + body + shdrs)


def main():
    data = open(sys.argv[1], "rb").read()
    sections, symbols, locals_ = parse(data)
    write_elf(sections, symbols, locals_, sys.argv[2])


if __name__ == "__main__":
    main()
