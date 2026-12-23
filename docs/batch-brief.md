<!-- The brief each matching subagent gets (the coordinator adds the batch's range). -->
# Batch brief (Road Rash 64 matching decomp, P:\Decomps\RoadRash64)

You match one batch (one original source file) and report back to the coordinator.
Goal: C that compiles to the exact ROM bytes, added to the build, whole ROM still matching, committed.
Windows host; WSL Ubuntu runs the toolchain. main segment vram = rom + 0x7FFFF400.

## Commands (all work, use as-is, from /p/Decomps/RoadRash64 in Git Bash)
- Try a C file: `bash tools/try_match.sh <file.c> <ROM_OFF_HEX> <SIZE_HEX>` -> build/match/out.obj, prints "N of M instructions differ". Per function: `python -I tools/sncmp.py build/match/out.obj <ROM_OFF> <SIZE>` (last line = count). Our asm: build/match/out.s. sncmp picks the best-aligned start, so a size difference makes the count look much worse than it is.
- Full rebuild (the real check): `MSYS_NO_PATHCONV=1 wsl -d Ubuntu -e bash -c 'cd /mnt/p/Decomps/RoadRash64 && rm -rf asm assets && make split >/dev/null 2>&1; make clean >/dev/null && make -j8 2>&1 | tail -1'` -> "build/roadrash64.z64: OK, matches the retail ROM". `make clean` deletes build/: keep scratch files in a scratch folder outside build/ (make clean deletes build/) (give them a batch-specific prefix).
- After editing symbols/names.txt or symbols/roadrash64.us.syms.toml: `python -I tools/make_symbols.py`, then the full rebuild.
- Keep LF line endings in files you edit (Python on Windows writes CRLF with plain open(...,'w'); pass newline='\n' or newline='').

## Adding a file (copy the existing ones: src/node.c, src/atan.c, src/util.c, src/bezier2.c, roadrash64.yaml)
- yaml: replace the batch's `[0xROM, asm]` piece with `[0xROM, c, <name>]`; stray bytes at the end become a `textbin` piece with a comment; then `[<next>, asm]`. Rodata: a `[0xXXXX, .rodata, <name>]` piece with plain `rodata` pieces around it. A piece containing a double must start 8-aligned; give odd unreferenced words their own small `rodata` piece. C rodata comes out in function order. Wrong ROM length -> check rodata alignment first.
- Unmatched functions: `INCLUDE_ASM("asm/nonmatchings/<name>", func);` in the C file (include "include_asm.h"), best attempt + short note in nonmatching/<name>.c. If an asm function's rodata sits between C functions' constants, split the file in the yaml (like bezier2.c + bezier2_b.c).
- Boundaries: splat sometimes merges two functions (code after `jr ra` inside one glabel): fix sizes/add entries in symbols/roadrash64.us.syms.toml. Library-signature names on tiny game functions can be false positives; rename in names.txt. File ends usually show as stray bytes (a `dlabel`, often a string tail like "os\0\0" or "burst").
- Names in symbols/names.txt (`name = 0xADDR;  // comment`). Naming rule: original game functions are `RR_` + camelCase (`RR_heapAlloc`, `RR_spriteDraw`); variables/globals/struct fields snake_case (`g_view_fov`); constants ALL_CAPS; library functions keep their names (osCreateThread, guMtxF2L); leave func_XXXXXXXX if unsure. If you name a function other C files already call by its func_ name, update those calls. Types: include/common.h (u8..u64/s64, Vec2f, Vec3f, f32, s32, sqrtf, fabsf...), include/*.h. Check names.txt for already-named callees and declare prototypes at the top of your file.

## Matching tips (docs/compiler.md "Matching tips" has more)
- Statement order and variable reuse change register choice; try small rewrites. Store order follows source order. All float regs one pair off -> probably returns a value. Invert an if/else to match block order. Unused params = skipped stack slots. A helper called in each branch vs once after matters. fabsf -> abs.s. Switch case order sets layout; keep cases separate when the ROM tests them separately. `if (n) do {} while ()` can fix prologue order. `ref[i]` vs `ref++` changes induction variables. Copy a global into a local before pointer stores to fix a single early load. A variable the ROM keeps in $s0 across a call: declare/initialise it before the call. Wrong branch kind in a float if-chain: nested "set, then maybe override". Loads out of order before stores: read into locals first. Saved regs permuted in a loop: fresh counter declared after the others.
- Known compiler limitation, don't fight it: the ROM's compiler moves loads of global scalars above stores through pointers and hoists global reads/constants out of loops that store through pointers; ours doesn't. Also tiny clamp/min/max-style functions where the ROM puts the result straight into $v0 and fills delay slots from the branch target. Park these.
- sncmp masks relocated fields: swapped globals still show 0 differences, so always do the full build. A side-by-side diff of out.s against the asm file often helps more than sncmp . An unexplained `move $t0,$a1` at the start = two pointer variables for one parameter.
- A `lui` hoisted for a global only stored on a loop's exit path: put the exit code inside the loop.
- Float zeros as `mtc1 $zero`+`swc1`: a chain `a = b = 0.0f` or a local `f32 zero` (store order = chain from the right). egcs merges identical branch tails itself.
- Pointer from base + offset field: two statements (`e = (T *)((u8 *)bank + bank->entries); e += id;`); table base reached that way: local first. Queue counters: `if (cnt[b] < 96) q = &queue[b][cnt[b]++];`. A lone float before a double in a plain rodata piece: give it its own piece. INCLUDE_ASM with jump tables works now.
- `nop` in a `jal` delay slot before a global load = the global is volatile; `lhu` flags are u16. Repeated `arr[i]` beats a pointer local. From Python, run Git Bash as `C:/Program Files/Git/bin/bash.exe` (plain `bash` is WSL's here).
- Code right but store order / register choice off: run `python -I tools/reorder.py FILE.c "START MARKER" "END MARKER" ROM_OFF SIZE [TRIES]` on a scratch copy (hill-climbs line order; writes FILE.best.c; ~0.5 s a try). It often gets the last few differences.
- Same address as one segment's end and the next's start, reloaded by the ROM: use separate symbols (aliases in include/boot_syms.ld). Params copied to saved regs in another order: copy into locals first. Frame 8 bytes too small: struct missing a field. A textbin at a file's end starts right after the last jr ra delay slot (zero padding word included).
- Try reading a global directly in a loop before assuming the hoisting limitation. Float to a u8 param: keep it f32. Loop index computed at the top: local. Pointer walks: `for (i = 0; tbl[i] != NULL; i++)`. String literals in C work (sn_fixup). Files start 16-aligned; non-16-aligned function starts mean the same file continues.
- C switch statements: SN writes jump-table words as patch type 0x08; tools/lnk2elf.py maps it to R_MIPS_32 (confirmed in the full build by RR_frontendRender). sncmp also masks float/double literal values: only the full build catches a wrong literal. `a = b = 0.0f` chains vs separate statements both matter (mtc1+swc1 vs sw $zero): try both. A C file can define its asm neighbour's last rodata constant to fix its own alignment.
- `li 2` in a beqz delay slot then `li 1`: `s32 v = 2; if (c) v = 1;`. ROM sharing one register for `lui %hi` and an `lbu`: read through a fixed address. Jump tables make the C rodata 8-aligned. Identical string literals merge within one C file.
- An INCLUDE_ASM function's rodata: define its constants as `const` globals in the C file just before the INCLUDE_ASM (rodata migration is off). `cvt.d.w` + add 2^32 when negative = unsigned to float (`strlen(s) + 2`).
- reorder.py: run as `MSYS_NO_PATHCONV=1 python -I tools/reorder.py ...` (delete its .try.c/.best.c after).
- If a parked function owns all of its file's rodata, leave it as a plain `rodata` piece (no `const` definitions needed).
- Time-box: a function still off after a handful of tries -> park it, move on.

## Rules
- Don't download anything. Don't push. Don't touch HANDOFF.md or docs/ (put new tips in your report). Don't change tools/ unless something is broken (say so).
- Commit only when the full rebuild prints OK; only your batch's files (src/, nonmatching/, roadrash64.yaml, symbols/, symbol_addrs.txt, include/ if changed); message's last line: `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. Leave the tree clean apart from untracked HANDOFF.md.

## Report back (short)
File name, range, how you decided the end; matched functions (name + one line each); parked ones with why; commit hash; rebuild result line; where the next batch starts; new tips; quirks (yaml/rodata, boundary fixes, renames, surprises).
