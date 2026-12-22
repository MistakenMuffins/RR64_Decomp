# Which compiler built Road Rash 64

**Answer so far: GCC (a 2.7.2-era N64 toolchain, KMC or SN Systems), with
optimization on. Not IDO.** The exact version and flags still need confirming
by compiling test functions and comparing the bytes.

## Evidence

Counted over all 1,627 functions in the code segment (2026-12-22):

| Tell | Game code (1,294 funcs) | Library (333 funcs) | Means |
|---|---|---|---|
| Register copy encoded as `addu rd, rs, $zero` | 8,734 | 1,834 | GNU assembler (GCC) |
| Register copy encoded as `or rd, rs, $zero` | 0 | 0 | would mean IDO; none found |
| `$fp` set up as a frame pointer | 0 | 0 | optimized build (`-O1`/`-O2`) |
| Branch-likely instructions (`beql`, `bnezl` …) | about 1,100 in total | | MIPS II or later code |

- **The library is GCC-built too.** Nintendo shipped two builds of `libultra`:
  an IDO one (`libultra.a`) and a GCC one (`libgultra.a`) for teams using
  GCC toolchains. The library here uses GCC-style encodings, so it's
  `libgultra`, which confirms the team used a GCC toolchain.
- **"SN Systems" appears in the ROM** at 0x2750, in the credits list next to
  "Special Thanks To". SN Systems sold a GCC-based N64 dev kit, so this points
  the same way but doesn't prove which toolchain was used.

## First compile test (2026-12-22)

Test function: `func_80012890` (2D vector normalize, 0x8C bytes, uses `sqrtf`).
Compiler: decompals `mips-gcc-2.7.2` v0.2 (KMC GCC 2.7.2), run in WSL Ubuntu.

- **`-O2` is right; `-O1` is not.** `-O2` gives the same register allocation, the same
  prologue order (`sw s0`, `move s0,a0`, `sw ra`) and the same inline
  `sqrt.s` / NaN-check / fall back to `sqrtf` sequence as the ROM.
- **The assembler must be a 1990s GNU `as`, not a modern one.** Modern binutils
  encodes `move` as `or` (ROM: `addu`), builds `1.0f` with `lui`+`mtc1`
  (ROM: loads it from `.rodata`) and drops the `nop` after `c.eq.s` (ROM has it).
- **Two scheduling differences remain** that no `-mcpu` or scheduling flag
  changes. The ROM loads `v[0]` before the `div.s`, and puts the return-value
  `mov.s` once in the epilogue instead of on both paths. This points to a
  slightly different GCC build, possibly SN Systems' (see the credit above),
  rather than KMC 2.7.2 exactly.

## Still to confirm

1. **KMC GCC 2.7.2 or SN's GCC build.** Compile a few small functions with
   each and see which gives identical bytes.
2. **Flags:** the optimization level (`-O1`/`-O2`), `-mips2`/`-mips3`, `-G 0`,
   and whether `-g` was used.
3. **libgultra version:** compare the library functions with the known
   releases (2.0I, 2.0J, 2.0K, 2.0L).
