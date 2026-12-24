#!/bin/bash
# Compile one C file to assembly with egcs 1.1.0, the way Road Rash 64 was built.
#
#   tools/egcs_cc.sh src/file.c out.s
#
# egcs is a 32-bit Linux program, and in WSL it can't read files on Windows
# drives ("Value too large for defined data type"), so the source and
# the headers are copied to a private folder under /tmp first.
#
# -G1: one-byte globals (g_cont_pattern, the cartridge symbols declared `extern u8 X;`) are loaded
# with one lw/lbu/la macro in the ROM instead of a split %hi/%lo pair. asn64 still gets -G0 (no $gp).
set -e
root="$(cd "$(dirname "$0")/.." && pwd)"
src="$(realpath "$1")"; out="$(realpath -m "$2")"
# RR64_CC_DIR picks another compiler build and RR64_CFLAGS adds flags (for tests).
egcs="${RR64_CC_DIR:-$root/tools/vendor/egcs-1.1.0}"
work="$(mktemp -d /tmp/rr64cc.XXXXXX)"
trap 'rm -rf "$work"' EXIT
cp -r "$root/include" "$work/include"
(cd "$root" && cp --parents src/*/*.h "$work")
cp "$src" "$work/in.c"
cd "$work"
"$egcs/gcc" -B"$egcs/" -S -O2 -mips2 -mcpu=r4300 -mno-abicalls -fno-PIC -G1 -msplit-addresses $RR64_CFLAGS \
    -I include -I src -D_LANGUAGE_C -D__n64__ -o out.s in.c
cp out.s "$out"
