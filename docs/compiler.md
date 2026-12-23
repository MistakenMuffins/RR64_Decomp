# Which compiler built Road Rash 64

**Answer: egcs 1.1.0 (gcc 2.91.57) for the compiler and SN Systems' `asn64` for the assembler.**
Compiler flags: `-O2 -mips2 -mcpu=r4300 -G0 -msplit-addresses`, no PIC. `tools/build_egcs.sh` builds the
compiler from the official source. Until 2026-12-23 this project used egcs 1.1.2, so older notes below
say 1.1.2; see "Which egcs?" for how the two differ.
Assembler flags: `-q -G0`. This rebuilds the test function `func_80012890`
exactly (see the bottom of this file). Run it with `tools/try_match.sh`.

The sections below are in the order the tests were done.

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

## SN Systems GCC test (2026-12-22)

SN's N64 compiler (`ccn64`, "cygnus-2.7.2-970404 SN32"), builds 0001 and 0006
from decomp.me's compiler archive. These are Windows programs and run directly
on Windows. SN's driver runs `cc1n64 -O2 -G0`, then SN's own assembler
`asn64 -q -G0`, and writes SN "LNK" objects. `tools/sncmp.py` pulls the code
out of one of those objects and compares it with the ROM.

Results on `func_80012890` (35 instructions):

| Compiler and flags | Instructions that differ |
|---|---|
| KMC GCC 2.7.2 `-O2` + modern GNU as | 24 (mostly assembler encoding) |
| SN build 0001 `-O2` | 7 |
| SN build 0006 `-O2` | 5 |
| **SN build 0006 `-O2 -fno-delayed-branch`** | **4** |
| either SN build `-O1` | 23 |

- **SN build 0006 gets the encodings, the literal pool, the hazard `nop`s and
  the load-before-divide order all right.** That's much closer than KMC.
- **What's left is the epilogue.** The ROM fills the branch delay slot with
  `lw $ra` taken from the branch target, and mixes the return-value `mov.s`
  in with the register restores (`lw s0; mov.s; jr ra; addiu sp`). GCC 2.7.2
  prints the epilogue as fixed text, so neither SN build can schedule it like
  that. That points to a **newer GCC**: a later SN build, or a GCC
  2.8/egcs-based one such as KMC's egcs 1.1.2.

## egcs 1.1.2 + SN assembler: exact match (2026-12-22)

Compiler: decompals `mips-gcc-egcs-2.91.66` v0.7 (KMC egcs 1.1.2), run in WSL.
It's a 32-bit Linux program, so it can't read files on `/mnt/p`
("Value too large"), and the script compiles in `/tmp` instead.

- **egcs schedules the epilogue as the ROM does.** It puts `lw $ra` in
  the branch delay slot and ends with `lw s0; mov.s; jr ra; addiu sp`.
  GCC 2.7.2 can't do this.
- **`-mcpu=r4300` (the N64's CPU) gives the ROM's load-before-divide order.**
  Every other `-mcpu` value puts the divide first.
- **The assembler is SN's `asn64`, not GNU `as`.** Only `asn64` loads `1.0f`
  from `.rodata` with `lui`/`lwc1` and adds exactly the ROM's hazard `nop`s.
  GNU `as` 2.6 builds `1.0f` inline and adds extra `nop`s.
- **Result: 0 of 35 instructions differ.** Only link-time fields (the `jal`
  target and `%hi`/`%lo` addresses) are left, and the linker fills those in.

The original team probably used one of SN's later, egcs-based `ccn64`
releases, which pair this compiler with `asn64`. We rebuild the same
pipeline from the two pieces.

Pipeline (`tools/try_match.sh`):
1. `egcs gcc -S -O2 -mips2 -mcpu=r4300 -mno-abicalls -fno-PIC -G0 -msplit-addresses`
2. Strip `.version`, `.type`, `.size`, `.ident` and the duplicate function
   label, then convert to CRLF line endings.
3. `asn64.exe -q -G0`
4. `tools/sncmp.py` compares the result with the ROM.

## Still to confirm

1. **One function isn't proof.** Check more functions with this pipeline,
   especially integer-only code, `switch` tables and functions with many
   saved registers.
2. **`-mips2` vs `-mips3 -mgp32 -mfp32`:** both may give the same bytes for
   this function. Look for a function where they differ.
3. **Library code:** the library (`libgultra`) was built by Nintendo with
   its own compiler, so it may need different settings. Compare it with the
   known releases (2.0I, 2.0J, 2.0K, 2.0L).

## Matching tips (egcs 1.1.2)

What has moved registers or instructions so far, when the logic was already right:

- **Declaration order.** Variables are numbered in the order they're declared, and that breaks ties
  in register choice. Declaring without initialisers and assigning separately lets you change the
  two orders independently.
- **Assignment order.** Even for independent statements (`dx` before `det` in `RR_vec2InTriangleUv`).
- **Reusing a variable** (`det = 1.0f / det;` rather than a new `inv`).
- **Result variables.** `ret = 1; ... ret = 0;` puts the result in `$v0` when there are no calls;
  with calls it takes a saved register, so use plain `return`s there.
- **Pointer temporaries** (`u8 *pc = p->cn;`) make egcs step the base pointer.
- **Truncated literals.** 1/127 is `0.007874015f`, not `1.0f / 127.0f`.

Not matched yet: the plane dead-zone functions at 0x80014254-0x8001447C. The closest version
(21 instructions off) is `if (d < 1.0f) { r = 0.0f; if (!(d > -1.0f)) r = d; } else r = d;`,
where the ROM keeps `r` in `$f0` but egcs picks `$f2`.
- **Separate zero stores.** `x = 0.0f;` on its own line compiles to `sw $zero`; a chain
  `a = b = c = 0.0f;` loads 0 into a float register and uses `swc1`.
- **Integer copies.** Fields copied with `lw`/`sw` (not `lwc1`/`swc1`) are integers, even if they
  are zeroed like vectors.
- **Return values.** If every float register looks one pair too low and the ROM never touches
  `$f0` after a call, the function returns that call's result (`RR_quatNormalize` returns the length).
- **Branch order.** egcs keeps the `if` body first; if the ROM's blocks are swapped, invert the
  condition (`RR_axesToEuler`).
- **Reusing a parameter.** A result sharing a dead argument's register suggests the source
  reused the argument (`t = t * sign;` in `RR_quatSlerp`).
- **Store order follows source order.** `RR_quatToMatrix` fills its matrix column by column.

- **A global read before pointer stores:** copy it into a local first (`head = D_800BACD0;`).
  This works around the alias difference once, but not when the ROM rereads it every loop pass.
- **Switch case order sets the code layout.** Keep cases separate (`case 0x10:` and
  `case 0x11:` with their own bodies) when the ROM's decision tree tests them separately.
- **`if (n) do { ... } while (...)`** instead of `while` can fix prologue order.
- **Index form `ref[i]`** rather than `ref++` gives two pointer induction variables.
- **sncmp counts look worse than they are when our function is shorter or longer:** it picks the
  best-aligned start, so everything after the size change shows as different.

- **A variable the ROM keeps in `$s0` across a call:** declare and initialise it before the call
  (`s32 flag = 1;` ahead of the call in `RR_atan2Fast`); the scheduler still puts the `li` after the `jal`.

- **A float if-chain with the wrong branch kind** (likely vs plain, a value set again on the
  fall-through): write nested "set, then maybe override" steps (`RR_instUpdateLod`).
- **Loads in the wrong order before a run of stores:** read the values into locals first.
- **Saved registers permuted in a loop:** use a fresh counter variable declared after the
  existing ones (`RR_instFree`).

- **sncmp masks relocated fields**, so two swapped globals still show 0 differences. Only the
  full build (or `cmp -l baserom.us.z64 build/roadrash64.z64`) catches it.
- **Two arrays cleared in one loop:** if the second array's pointer is set up first, swap the
  two statements.
- **`pad + 8` computed before adding a size:** write the header size as a pointer difference
  (`(u8 *)DATA(b) - (u8 *)b`) so egcs keeps the order (`heap.c`).
- **An unexplained `move $t0, $a1` at the start:** the source used two pointer variables for
  the same parameter.

- **A `lui` hoisted for a global only stored on a loop's exit path:** put the exit code inside
  the loop (`if (msg != X) { ... } else { shutdown; for (;;); }`); that also gives the ROM's
  block order (`sched.c`).

- **Float zeros stored as `mtc1 $zero` + `swc1`** (not `sw $zero`) come from a chain
  `a = b = c = 0.0f` or a local `f32 zero`; the store order follows the chain from the right.
- **A shared tail of two branches** is merged by egcs itself: write the same statements in both.

- **A pointer from a base plus an offset field:** two statements,
  `e = (T *)((u8 *)bank + bank->entries); e += id;` (a one-liner changes register choice).
  For a table reached that way, put its base in a local first (fixes load order).
- **Queue counters:** `if (cnt[b] < 96) q = &queue[b][cnt[b]++];` gives the ROM's redundant
  `andi 0xFFFF`; a `u16 n = cnt[b]` copy does not.
- **A lone float before a double in rodata:** give the float its own plain piece so the next one
  starts 8-aligned; otherwise the ROM comes out 0x10 bytes off.
- **Jump tables in INCLUDE_ASM code** build since 9f8a3ac (sn_fixup exports `jlabel`s,
  lnk2elf renames them back to `.L`).

- **`nop` left in a `jal` delay slot before a global load:** the global is `volatile`.
  Flags read with `lhu` must be declared `u16`.
- **`if (arr[i] == 2) {...} return arr[i];`:** use plain indexing; a pointer local swaps the
  `lui` and `sll`. Same when splat splits a global into base+8 symbols: index the array again
  in each statement.

- **Only store order or register choice off?** Run `tools/reorder.py` (hill-climbs line order
  between two markers, about 0.5 s a try; writes FILE.best.c). `RR_audioInit` went from 10 to 0
  in 41 tries, `RR_audioRunTask` from 18 to 0 in 250. The order it finds can look odd.
- **A ROM segment's end and the next one's start at the same address:** if the ROM reloads the
  address, the source used two symbols. Add separate names as aliases in `include/boot_syms.ld`.
- **Parameters copied to saved registers in another order:** copy them into locals first.
- **Stack frame 8 bytes too small:** the struct has another field (libmus's `musConfig` has 17).
- **A textbin after a C file starts right after the last `jr ra`'s delay slot**, including a
  zero padding word, or the whole ROM shifts.

- **Global reads in loops aren't always the limitation:** try reading the global directly first
  (`g_clock` in `RR_menuStickToDpad` was hoisted by egcs); a local copy can be what breaks it.
- **A float passed to a `u8` parameter:** keep it `f32` and let the call convert; a `u8` local
  moves the conversion and adds saved FP registers (220 differences to 0).
- **An index computed at the top of a loop (`i % 24`):** put it in a local and index with it.
- **One `1.0f - t` used in an if/else chain:** compute it into a local before the chain.
- **Rodata order:** egcs emits a function's strings before its float constants (as the ROM does).
- **Pointer-walk loops:** `for (i = 0; tbl[i] != NULL; i++)` rather than `do { } while (*p++)`.
- **Files are 16-aligned**; functions inside a file usually aren't. A run of non-16-aligned
  starts means one file continues.
- **String literals in C** assemble since ecbf080 (sn_fixup turns `.string` into `.byte`).

- **sncmp also masks constant loads:** a wrong float or double literal only shows in the full build.
- **`a = b = c = 0.0f` can also be wrong the other way:** separate statements give `sw $zero`;
  the chain keeps 0.0f in a float register (130 differences in one function).
- **`x + y * K` vs `y * K + x`** changes the add's destination register and the load order.
- **Pointer loads the ROM does before a call** mean the source read them into locals first.
- **A frame 32 bytes too big with `Vec3f` locals:** there's an unused local array (`Vec3f pos[4]`).
- **Rodata starting off-alignment:** a C file can define the asm neighbour's last constant
  (`const f32 D_80002718 = 98.0f;` in `frontend_c.c`) so its own doubles land 8-aligned.

- **`li 2` in a `beqz` delay slot, then `li 1`:** `s32 pic = 2; if (roll < 50) pic = 1;`
  (the ternary and if/else forms don't match).
- **The ROM shares one register for `lui %hi` and an `lbu` value:** read through a fixed address
  (`*(u8 *)0x800A98A0`, see `CONT_PATTERN` in `frontend_e.c`).
- **A jump table makes the C file's rodata 8-aligned** (egcs emits `.align 3`).
- **Identical string literals are merged within one C file**, so functions sharing a literal
  have to be in the same file.

- **An INCLUDE_ASM function's constants can live in the C file:** `migrate_rodata_to_functions`
  is off (sn_fixup can't take rodata inside an included `.s`), so define them as `const`
  globals just before the INCLUDE_ASM (RR_rectFill in `frontend_e.c`). No file split needed.
- **`cvt.d.w`, then add 2^32 when negative** = an unsigned int to float, e.g. `strlen(s) + 2`.
- **Display lists that store g_gfx_head after every command and never reload it:** a local
  `p` with `g = p + k; g_gfx_head = p + k + 1;` gets the shape, not the registers (parked).
- **reorder.py from Git Bash:** run it as `MSYS_NO_PATHCONV=1 python -I tools/reorder.py ...`
  (otherwise `"// START"` markers become `"/ START"` and every try fails, score 1000000),
  (a FILE.c in a subfolder works since the path fix).
- **A `const` global right after an INCLUDE_ASM lands in .text:** egcs thinks it is still in
  .rodata and emits no section switch (the ROM came out 0x10 long). Put the constants of
  consecutive parked functions together, before the first INCLUDE_ASM (`body.c`).
- **reorder.py ignores data dependencies:** it can "improve" the count with wrong code. Use it
  only on independent statements.
- **Long float blocks where the ROM holds more values in registers** (one more saved float
  register, frame 8 bytes bigger): reading every field into locals in the ROM's load order
  helps (62 → 53 in `RR_bodyPredictLinear`) but doesn't close the gap. Park.
- **Test a function inside its full file:** prototypes of same-file functions change register
  choice, so a test file without them can mislead.
- **egcs's rodata order isn't first use in the source** (`RR_bikeReset`'s FLT_MAX lands before
  its 1.0f). Don't reorder statements to chase rodata order; the full build decides.
- **Take a struct-member pointer early:** `Body *b = &k->body;` before the outer `if`, plus
  splitting `f = (...) * b->unk28;` into two statements, fixed 47 differences (`bike.c`).
- **Base+index `addu` operands swapped:** load the base into a local first
  (`Rider *r = k->rider; if (r->arr[n] < 4)`).
- **`make split` writes a stub `src/<name>.c` for a new `c` piece:** delete it or read it before
  writing your own.
- **A global read in the middle of float math that stores through a pointer:** copy it into a
  local (`dt = g_frame_dt;`) right before the stores. func_80038E48 went from ~190 differences
  to 0: this gets past the alias limitation in some cases, so try it before parking.
- **ROM reloads a field after a store through `r->body.x`:** do those stores through a
  `Body *b = &r->body` local (different base register, so egcs assumes they may alias).
  `r->body.x` vs `b->x` also picks which address stays in a saved register (CSE folds them
  within a block, not across a branch join).
- **First-load register off:** read that field into a fresh temporary declared before the
  constants (`f32 h = r->unk4AC;`). Reusing one float variable for two unrelated values can
  fix the saved-register choice (func_80039324).
- **Compile-time offset checks:** egcs 1.1 has no `__builtin_offsetof`; use
  `typedef char x[((u32)&((T *)0)->f == o) ? 1 : -1];` (`BIKE_ASSERT_OFFSET` in include/bike.h).
- **Side-by-side diff:** convert out.obj with lnk2elf.py, `mips-linux-gnu-objdump -d -M
  reg-names=numeric` it, objdump the same range of baserom.us.z64 (`-b binary -m mips -EB
  --start-address/--stop-address`), and `diff -y`. Clearer than sncmp when counts shift.
- **INCLUDE_ASM with a jump table, inside a C file's .rodata:** declare each target as
  `extern char L8003F758[] asm("$L8003F758");` and define `void *const jtbl_80004858[] = {...};`
  in place (plus a zero word before it if the ROM pads to 8). Builds and matches (`rider.c`).
- **The ROM shares one call between if/else branches** (only a pointer argument differs): put
  the in-branch result in a temporary and do the arithmetic after the join (28 → 0).
- **`lhu` and `lh` of the same field, `sll/sra` at a join:** use the struct field directly
  (`r->unk48C++`), not a local (88 → 3).
- **A shared constant reloaded later:** split the product into its own `*=` statement.
- **`if (c) { a = b = K; } else a = b;`** gives the ROM's two paths without a reload.
- **A `swc1` in a beqz delay slot before a limit choice:** do the store before the `if`
  (`lim = 0.99f; p->unkB0 = x; if (p->unk0) lim = 0.9f;`).
- **Dead float code in the ROM** (computed, never used): our egcs deletes it. Park.
- **Every callee needs a prototype.** Without one egcs assumes an int return and keeps `$v0`
  busy after the call, which shifts the next registers (`RR_bikeReset`: FLT_MAX's `%hi` went to
  `$v1`; adding `void RR_objInit(Obj *o);` fixed it). Grep for the prototype: `-Wall` through
  tools/egcs_cc.sh prints nothing.
- **`const` on a stack parameter** (`T *const p`) lets egcs move its load above stores through
  pointers; plain stack parameters sink to their use, even when copied into a local first.
  `volatile` on a parameter pins its load where the source puts it (good for checking the
  intended order, though it can change registers).
- **A stack slot inside a vector-sized gap** (0x58 between vectors at 0x40 and 0x60) is a
  `Vec3f` local's field used as a scalar (`m.z = b->mass / ...`). Fixed frame and registers in
  5 functions (`contact.c`).
- **ROM reloads a field right after an if that stores it:** store in both branches
  (`if (d != 0.0f) p->z = v / d; else p->z = v;`).
- **Spilled float slots follow the f32 locals' declaration order:** declare them in the ROM's
  slot order. (Declaration order doesn't change register-kept variables.)
- **Two float variables with swapped registers:** let the later one reuse an earlier dead
  variable; a shell loop over candidate names finds the right one fast.
- **Product with swapped operands:** `q = -m.y * dc * dd;` into a fresh variable rather than
  `dd *= ...` (86 → 0). `n *= dot; p->y += n;` when the ROM writes the product into n's register.
- **Inline calls instead of temporaries** when the ROM puts the first call's result straight
  into the sum's register (`rhs = -dot(..) - x * dot(..) + dot(..)`; 75 → 25).
- **Free-list pop/push:** read the count into a local before the stores
  (`old = head; n = count; head = p; p->f = 0; p->next = old; count = n - 1;`).
- **An early `return NULL` laid out inline** (`bnez` to the main path): write
  `if (p != NULL) { ...; return p; } return NULL;`; the `if (p == NULL) return NULL;` form puts
  the NULL return last.
- **egcs moves a zero store through a struct pointer above a store to a global scalar**; the
  ROM doesn't, and source order can't put it back (park, `pool.c`).
- **`ori` in an index** (`sll` by 5, then `ori 8`) is `tbl[r * 4 | 1]`, not `+ 1`. Indexing the
  array each time beat a pointer local in that loop (63 → 10).
- **Several return blocks in the ROM:** write early `return n;` statements.
- **`lui` register order off:** read the global into a local before the stores
  (`v = *p; A = p + 1; B = v;`). A counter read into a local can fix which register holds a
  constant (`n = G; if (n == 0) { ...; n = 10; G = n; } else G = n - 1;`).
- **Cartridge addresses like `D_B0F6C440`:** keep them extern symbols; an integer constant gives
  `lui`+`ori` instead of `lui`+`addiu`.
- **The ROM keeps `&b->count` in a register or stack slot:** `s32 *n = &b->unk2C;` and loop on
  `i < *n`.
- **A local struct reached through a saved register:** `Hit *hp = &h;` and use `hp->` (109 → 33).
- **A float zero copied after the loop test:** `i = 0; if (i < *n) { zero = 0.0f; do { ... }
  while (++i < *n); }` (a plain `for` puts the copy first).
- **Load order in a float compare:** `a->z >= p.z` loads `a->z` first; `p.z <= a->z` doesn't.
- **The same constant in several statements** gets a rodata entry each, in egcs as in the ROM.
- **A float constant reused from a callee-saved register:** write the literal at each use, not
  a local `k` (a local made egcs hoist the load above a branch and use `bgezl`; 7 → 0).
- **Float literals must round exactly:** 1/30 squared is 0x3A91A2B5, one ulp above
  `1.0f / 900.0f`; write `0.0011111112f`. sncmp masks literals: only the full build catches it.
- **The ROM branches back to an earlier `return 0` block:** `if (x >= 3) { ...; return 1; }
  return 0;` lets egcs merge the returns.
- **A flag the ROM clears in the outer loop's `blez` delay slot:** make `found = 0;` the first
  statement inside the outer loop, and write `if (n) {...} n++;` rather than `if (n++)`
  (fixed five path functions together, 70 → 0).
- **Branches ending in `return f(X.x - p.x, ...)` with different X:** egcs merges the tails
  itself; write early returns in the ROM's block order.
- **Search loops that look unoptimised** (no strength reduction, field reloaded each pass): a
  `goto` loop gets closest, but not exact (park).
- **A load the ROM does before a run of zero stores** goes first in the source. A table base
  taken into a local (`t = D_8009F260; ta = t + 4; tb = t + 12;`) plus a fresh variable for a
  sum fixed one function (64 → 0).
- **A parked function that owns all of a file's rodata** (and the C functions have none): no
  `const` definitions needed, a plain `rodata` piece is enough (`hud.c`). Whoever matches it
  later moves the constants into C.

- **A field the ROM reloads later instead of keeping in a register:** look for a store to an address-taken
  local in between. `d = o->dist - pos; dist = speed;` forces the reload, the other order doesn't. That
  swap was the last fix for `RR_cpuAvoidTraffic` (0xC50, the first function over 2 KB to match).
- **A load before a branch that both sides use:** `rel = speed; if (c) rel -= x; else rel += x; dist = rel;`.
- **A global array walked twice, its address set up early:** a pointer local initialised in the
  declarations (`Traffic **list = D_800D76E0;`).
- **Two parameters with swapped saved registers:** the use count is off by one. Writing the final store in
  both if/else branches can fix it (egcs merges the tails).
- **`mtc1 $zero` before a `mov.s`:** `jb = i; best = d; if (best == 0.0f)`.
- **`blez` to a final return block:** `if (n <= 0) { ...; return a; } return b;`.

## -msplit-addresses

Found with the first function that reads globals (`RR_objFindCell`): the ROM loads a global as
`lui $v1, %hi(x)` + `lw $a3, %lo(x)($v1)`, with the high half in its own register. Without the
flag egcs emits `lw $a3, x` and the assembler expands it with one register, which shifts register
choice everywhere. With `-msplit-addresses` egcs splits the address itself. Everything matched
before still matches with it.

## -fstructure-noalias: the first clue (2026-12-23)

**No longer used:** egcs 1.1.0 always applies this rule and doesn't have the flag. The tips still hold.

**The load-ordering difference was a flag, not another compiler.** egcs 1.1.2's `alias.c` has a rule that
a scalar global can't overlap a store through a struct pointer, but 1.1.2 turned it off by default
("Disabled by default for egcs 1.1.x") behind `-fstructure-noalias`. In 1.1.1 it is always on. The
original was either 1.1.2 with this flag or a build with the rule on, like 1.1.1; we haven't
told those apart.

With the flag, 376 of the 377 functions matched before still matched, and 11 parked ones match. The
odd one out, `RR_bikeEvent`, matches once `D_8009F4B8` / `D_8009F4BC` are struct fields.

- **Read globals directly, inside the loop.** egcs now hoists them as the ROM does (`func_8001802C`).
  Local copies made to dodge the old behaviour can now be what breaks the match. A loop bound may
  still need a local (`s32 n = D_800BC9C0;`, `pool.c`).
- **An INCLUDE_ASM function that becomes C:** delete its `const f32 D_...` lines, and put later functions'
  constants after it. Its literals are emitted at its own position.
- **A float-to-u32 cast** adds a 2147483648.0f literal to rodata.
- **Near misses:** split a call's result into its own variable, or do the last use in place
  (`k *= x; v += k;`).
- **If a global's load now moves above a store and the ROM's doesn't,** the global is a struct field or
  array element, so declare it that way.
- **Attempts parked before this date were judged without the flag:** retry them.

### SN Systems GCC 2.8.1 (`tools/vendor/sn281`): not the compiler

"2.8.1 SN32 BUILD 4.0.0010", from github.com/marijnvdwerf/sn64. It has the load rule, but matches only
95 of the 377 functions, so the compiler really is egcs-based.

## Which egcs? 1.1.0 (2026-12-23)

**Confirmed by test: with egcs 1.1.0, all 410 matched functions still match, 17 parked ones became exact,
and the full ROM matches.** No flag and no patched compiler is needed. 1.0.x also fits the table but
wasn't built or tested.

Three behaviours of the ROM, checked against the released sources:

| Version | Scalar/struct load rule | Hoists constants from conditional loop code | No KMC jump.c checks |
|---|---|---|---|
| 1.0.x (2.90.x) | on | yes | yes |
| **1.1.0 (2.91.57)** | **on** | **yes** | **yes** |
| 1.1.1 (2.91.60) | on | no | yes |
| 1.1.2 (2.91.66) | off without `-fstructure-noalias` | no | yes |
| KMC 1.1.2 (what we used before) | off without the flag | no | **no** |

1.1.0 is far closer than 1.0.x to the 1.1.2 code that already matched (`mips.c`, `mips.md`,
`haifa-sched.c` and `reload1.c` are identical).

Earlier tests that led here, function by function:
- **Plain 2.91.66** (`tools/vendor/oldgcc-2.91.66`, `-meb`): 406 of 410 matched functions still match, and
  8 parked ones become exact: clampF, clampI, wrapF, wrapI, func_80052668, func_800478A4, RR_saveRead,
  func_80037B24. The 4 that break are `gSPMatrix` users in `view.c`: `+ 0x80000000` comes out as `subu`,
  a bug the decompals KMC repo patched by hand.
- **KMC cc1 with the loop.c rule patched:** RR_nodeListBuild, RR_nodeListBuildB, RR_viewBuildMatrices,
  func_800499E0 and func_8004A378 become exact.

## INCLUDE_ASM (unmatched functions inside a C file)

`INCLUDE_ASM("asm/nonmatchings/<file>", name);` (from `include/include_asm.h`)
keeps a function as its original assembly. egcs copies the `.include` line
into its output; `tools/sn_fixup.py` then inlines the splat file in SN syntax:
comments and `nonmatching` lines dropped, `glabel`/`endlabel` turned into
`.globl`/`.ent`/`.end`, `.L` labels into `$L`, and spimdisasm's register
names (`$a0`, `$fv0`) into numbers. asn64 assembles it byte for byte; the
first users were `RR_objFindGround` and `RR_objUpdateGround`.

Two instructions need more than renaming, because asn64 reads them differently:

- `div $zero, a, b` is asn64's checking macro, so it is written `div a, b`.
- `break n` gets its code in different bits, so it is written as a `.word`.

## Display-list writers: a compiler difference (2026-12-23)

**Solved: see "-fstructure-noalias" above.** Kept as a record of the tests.

Seven functions in `view.c` that write Gfx commands don't match, and the cause is
in the compiler, not the source:

- **What the ROM does.** Loads of scalar globals move above stores through the Gfx
  pointer. In `RR_mtxLoadQuat`, for example, the matrix counter is read before `w0` is
  written, and `D_8009DBE8` between `w0` and `w1`. Array loads such as
  `D_800B6550[g_gfx_buffer]` stay below the stores. That is exactly GCC's later
  "a fixed-address scalar can't alias a varying struct access" rule
  (`fixed_scalar_and_varying_struct_p`, from gcc 2.95).
- **What our egcs 1.1.2 does.** It never moves a load above a store through an
  unknown pointer. The `-dS` dump shows the load depending on both Gfx stores (which
  are `mem/s`) even with a plain `symbol_ref` address. Nothing changes this:
  `-fstrict-aliasing`, `-fargument-noalias(-global)`, scheduling flags, without
  `-msplit-addresses`, the pointer as a parameter, a `const` global, a struct field
  or an array element.
- **So the original compiler could reorder these, and ours can't.** Which compiler,
  and why, is still open.

### Tested: decompals/old-gcc 0.17 builds (`tools/vendor/oldgcc-*`, run with `-meb`)

`tools/egcs_cc.sh` takes `RR64_CC_DIR` (compiler folder) and `RR64_CFLAGS` (extra flags)
for tests like these.

- **gcc 2.91.66 (control): the whole build still matches.** Same version as ours,
  built separately, so these builds are a fair comparison.
- **gcc 2.95.2: not the original compiler.** Already-matched code changes a lot:
  `vec.c` grows 0x30 bytes, and 1,217 of 1,657 instructions differ. It doesn't fix the
  display-list writers either; their globals' loads still stay below the Gfx stores.
- **Why strict aliasing can't help with these flags.** With `-msplit-addresses`, 2.95.2
  gives global loads alias set 0 ("may alias anything"), even with `-fstrict-aliasing`.
  egcs shows no effect from the flag at all.
- **Loops hit it too.** `func_8001802C` (`code_18C20.c`) reads two globals once, outside
  its loops, while storing through object pointers inside. egcs reloads them every time,
  with or without `-msplit-addresses`. So the original compiler's alias rule shows up
  in loop-invariant motion as well as in scheduling.
- **Ideas not tried yet:** a different SN `ccn64` build (the original toolchain), and
  libultra's real types (`s32`/`u32` are `long`, Gfx words `unsigned int`) under a
  compiler that keeps alias sets on split addresses.
