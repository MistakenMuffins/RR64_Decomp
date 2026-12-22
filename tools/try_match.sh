#!/bin/bash
# Compile one C file the way Road Rash 64 was built and compare it with the ROM.
#
#   bash tools/try_match.sh path/to/func.c ROM_OFFSET SIZE      (hex, e.g. 13490 8C)
#
# Pipeline (see docs/compiler.md):
#   1. egcs 1.1.2 (gcc 2.91.66) in WSL:  -O2 -mips2 -mcpu=r4300 -G0, no PIC
#   2. strip the ELF-only directives SN's assembler doesn't know
#   3. SN Systems asn64 2.72 (Windows):  -q -G0
#   4. tools/sncmp.py compares the code with baserom.us.z64
# Run from Git Bash in the repo root.
set -e
cd "$(dirname "$0")/.."
src="$1"; off="$2"; size="$3"
work=build/match; mkdir -p "$work"
cp "$src" "$work/in.c"

MSYS_NO_PATHCONV=1 wsl -d Ubuntu -e bash -c '
  set -e
  W=/tmp/rr64; mkdir -p $W; cp "/mnt/p/Decomps/RoadRash64/build/match/in.c" $W/in.c; cd $W
  G=/mnt/p/Decomps/RoadRash64/tools/vendor/egcs
  $G/gcc -B$G/ -S -O2 -mips2 -mcpu=r4300 -mno-abicalls -fno-PIC -G0 -o out.s in.c
  cp out.s /mnt/p/Decomps/RoadRash64/build/match/out.s'

python -I - "$work/out.s" "$work/sn.s" <<'EOF'
import re, sys
seen, out = set(), []
for line in open(sys.argv[1]).read().splitlines():
    s = line.strip()
    if re.match(r'\.(version|type|size|ident)\b', s):
        continue
    if re.match(r'^[A-Za-z_]\w*:$', s):
        if s in seen:
            continue
        seen.add(s)
    out.append(line)
open(sys.argv[2], 'w', newline='\r\n').write('\n'.join(out) + '\n')
EOF

sn=tools/vendor/sn272_0006
cp "$work/sn.s" "$sn/rr64_tmp.s"
(cd "$sn" && rm -f rr64_tmp.obj && ./asn64.exe -q -G0 rr64_tmp.s -o rr64_tmp.obj)
mv "$sn/rr64_tmp.obj" "$work/out.obj"; rm -f "$sn/rr64_tmp.s"
python -I tools/sncmp.py "$work/out.obj" "$off" "$size"
