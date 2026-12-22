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

## Still to confirm

1. **KMC GCC 2.7.2 or SN's GCC build.** Compile a few small functions with
   each and see which gives identical bytes.
2. **Flags:** the optimization level (`-O1`/`-O2`), `-mips2`/`-mips3`, `-G 0`,
   and whether `-g` was used.
3. **libgultra version:** compare the library functions with the known
   releases (2.0I, 2.0J, 2.0K, 2.0L).
