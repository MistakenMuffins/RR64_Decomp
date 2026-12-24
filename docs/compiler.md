# Which compiler built Road Rash 64

**Answer: egcs 1.1.0 (gcc 2.91.57) for the compiler and SN Systems' `asn64` for the assembler.**
Compiler flags: `-O2 -mips2 -mcpu=r4300 -G1 -msplit-addresses`, no PIC. `tools/build_egcs.sh` builds the
compiler from the official source. Until 2026-12-23 this project used egcs 1.1.2, so older notes below
say 1.1.2; see "Which egcs?" for how the two differ.
Assembler flags: `-q -G0` (see "-G1" for why the two differ). This rebuilds the test function `RR_vec2Normalize`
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

Test function: `RR_vec2Normalize` (2D vector normalize, 0x8C bytes, uses `sqrtf`).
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

Results on `RR_vec2Normalize` (35 instructions):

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

Pipeline of this test (the build gives egcs `-G1`; `asn64` still gets `-G0`):
1. `egcs gcc -S -O2 -mips2 -mcpu=r4300 -mno-abicalls -fno-PIC -G0 -msplit-addresses`
2. Strip `.version`, `.type`, `.size`, `.ident` and the duplicate function
   label, then convert to CRLF line endings.
3. `asn64.exe -q -G0`
4. `tools/sncmp.py` compares the result with the ROM.

## Still to confirm

1. **`-mips2` vs `-mips3 -mgp32 -mfp32`:** both may give the same bytes for
   this function. Look for a function where they differ.
2. **Library code:** the library (`libgultra`) was built by Nintendo with
   its own compiler, so it may need different settings. Compare it with the
   known releases (2.0I, 2.0J, 2.0K, 2.0L).

## Matching tips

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

- **Dead zones:** `if (d < 1.0f && d > -1.0f) return 0.0f; return d;` (`RR_planeDistance`).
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

- **A global read before pointer stores:** read it directly first; if the order is still off, copy it into a
  local (`head = s_node_free;`).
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

- **All register saves first, then one zeroed stack variable, then the other zeros:** a local array or struct with an
  initialiser (`f32 side[2] = {-999.0f, -999.0f};`). Its place among the declarations decides which initialisations come
  before and after it (`RR_routeFindTurns`).
- **One global object, but the ROM builds each member's address from scratch:** a join between the two uses stops egcs from
  deriving one address from the other (`RR_instUpdateLod`). One base register for two "separate" globals means one object.
- **A return value also stored to the stack and never read:** a member of a local struct (`st.path_length = f(); return st.path_length;`).
- **An `||` whose halves lead to the same returning body:** two separate `if`s with the body repeated (`RR_obstacleAdd`).
- **A saved register copied to a spill slot, where the ROM uses only the slot:** index with the newly computed value and keep
  the "last" variable only for the comparison.
- **`sltiu x,1` against `xori x,1`:** `ok = 1; if (x < 4) ok = 0;` gives the first, `ok = x >= 4` the second.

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

- **Global reads in loops:** read the global directly first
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
  (`const f32 D_80002718 = 98.0f;`) so its own doubles land 8-aligned.

- **`li 2` in a `beqz` delay slot, then `li 1`:** `s32 pic = 2; if (roll < 50) pic = 1;`
  (the ternary and if/else forms don't match).
- **The ROM shares one register for `lui %hi` and an `lbu` value:** the global is one byte. Declare it
  `extern u8 g_cont_pattern;` (`frontend.c`); see "-G1".
- **A jump table makes the C file's rodata 8-aligned** (egcs emits `.align 3`).
- **A global's name can change the code.** gcse gives out new registers in the order of a hash table,
  and a symbol's hash comes from the text of its name. So any rename needs a full build. If the only
  difference left is swapped stack slots of spilled values, give the globals involved proper names:
  `RR_multiSetupRender` only matches with `s_menu_slide_x_max`, `RR_frameBegin` with
  `s_frame_fog_red`, `s_frame_fog_green` and `s_frame_fog_blue`, and `RR_propContactForces` with
  `g_surface_props`. To test a name quickly, `#define` it over the old one.
- **Identical string literals are merged within one C file**, so functions sharing a literal
  have to be in the same file.

- **An INCLUDE_ASM function's constants can live in the C file:** `migrate_rodata_to_functions`
  is off (sn_fixup can't take rodata inside an included `.s`), so define them as `const`
  globals just before the INCLUDE_ASM. No file split needed.
- **`cvt.d.w`, then add 2^32 when negative** = an unsigned int to float, e.g. `strlen(s) + 2`.
- **Display lists that store g_gfx_head after every command and never reload it:**
  `gCmd(g_gfx_head++, w0, w1)` with the real gbi macro shape (`RR_rectFill`). Other writers use a local
  `Gfx *gfx = g_gfx_head; ... g_gfx_head = gfx;`. Follow the ROM's stores.
- **reorder.py from Git Bash:** run it as `MSYS_NO_PATHCONV=1 python -I tools/reorder.py ...`
  (otherwise `"// START"` markers become `"/ START"` and every try fails, score 1000000),
  (a FILE.c in a subfolder works since the path fix).
- **A `const` global right after an INCLUDE_ASM lands in .text:** egcs thinks it is still in
  .rodata and emits no section switch (the ROM came out 0x10 long). Put the constants of
  consecutive parked functions together, before the first INCLUDE_ASM.
- **reorder.py ignores data dependencies:** it can "improve" the count with wrong code. Use it
  only on independent statements.
- **Long float blocks where the ROM holds more values in registers:** write the maths plainly, reading
  fields and globals directly (`RR_bodyPredictLinear`).
- **Test a function inside its full file:** prototypes of same-file functions change register
  choice, so a test file without them can mislead.
- **egcs's rodata order isn't first use in the source** (`RR_riderReset`'s FLT_MAX lands before
  its 1.0f). Don't reorder statements to chase rodata order; the full build decides.
- **Take a struct-member pointer early:** `Body *b = &r->body;` before the outer `if`, plus
  splitting `f = (...) * b->unk28;` into two statements, fixed 47 differences (`rider.c`).
- **Base+index `addu` operands swapped:** load the base into a local first
  (`Bike *k = r->bike; if (k->arr[n] < 4)`).
- **`make split` writes a stub `src/<name>.c` for a new `c` piece:** delete it or read it before
  writing your own.
- **A global read in the middle of float math that stores through a pointer:** copy it into a
  local (`dt = g_frame_dt;`) right before the stores. RR_bikeIntegrateAngularSkid went from ~190 differences
  to 0.
- **ROM reloads a field after a store through `r->body.x`:** do those stores through a
  `Body *b = &r->body` local (different base register, so egcs assumes they may alias).
  `r->body.x` vs `b->x` also picks which address stays in a saved register (CSE folds them
  within a block, not across a branch join).
- **First-load register off:** read that field into a fresh temporary declared before the
  constants (`f32 h = k->terrain_pitch;`). Reusing one float variable for two unrelated values can
  fix the saved-register choice (RR_bikeIntegrateAngularGrip).
- **Compile-time offset checks:** egcs 1.1 has no `__builtin_offsetof`; use
  `typedef char x[((u32)&((T *)0)->f == o) ? 1 : -1];` (`BIKE_ASSERT_OFFSET` in src/physics/bike.h).
- **Side-by-side diff:** convert out.obj with lnk2elf.py, `mips-linux-gnu-objdump -d -M
  reg-names=numeric` it, objdump the same range of baserom.us.z64 (`-b binary -m mips -EB
  --start-address/--stop-address`), and `diff -y`. Clearer than sncmp when counts shift.
- **INCLUDE_ASM with a jump table, inside a C file's .rodata:** declare each target as
  `extern char L80040D0C[] asm("$L80040D0C");` and define `void *const jtbl_80004960[] = {...};`
  in place (plus a zero word before it if the ROM pads to 8).
- **The ROM shares one call between if/else branches** (only a pointer argument differs): put
  the in-branch result in a temporary and do the arithmetic after the join (28 → 0).
- **`lhu` and `lh` of the same field, `sll/sra` at a join:** use the struct field directly
  (`k->gear++`), not a local (88 → 3).
- **A shared constant reloaded later:** split the product into its own `*=` statement.
- **`if (c) { a = b = K; } else a = b;`** gives the ROM's two paths without a reload.
- **A `swc1` in a beqz delay slot before a limit choice:** do the store before the `if`
  (`lim = 0.99f; p->sliding_fract = x; if (p->unk0) lim = 0.9f;`).
- **Dead float code in the ROM** (computed, never used): our egcs deletes it. Park.
- **Every callee needs a prototype.** Without one egcs assumes an int return and keeps `$v0`
  busy after the call, which shifts the next registers (`RR_riderReset`: FLT_MAX's `%hi` went to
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
- **A zero store through a struct pointer lands above a store to a global scalar:** try the order of the
  pointer's stores (`p->drive_mode = 0; p->index = -1;` after the global's store, `RR_trafficFree`).
- **`ori` in an index** (`sll` by 5, then `ori 8`) is `tbl[r * 4 | 1]`, not `+ 1`. Indexing the
  array each time beat a pointer local in that loop (63 → 10).
- **Several return blocks in the ROM:** write early `return n;` statements.
- **`lui` register order off:** read the global into a local before the stores
  (`v = *p; A = p + 1; B = v;`). A counter read into a local can fix which register holds a
  constant (`n = G; if (n == 0) { ...; n = 10; G = n; } else G = n - 1;`).
- **Cartridge addresses like `g_skins_rom`:** keep them extern symbols; an integer constant gives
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
- **Search loops that look unoptimised** (no strength reduction, field reloaded each pass):
  `for (i = 0;; i++) { if (...) { ...; break; } }` (`RR_racerFindStyles`).
- **A load the ROM does before a run of zero stores** goes first in the source. A table base
  taken into a local (`t = &g_physics; ta = t->grip_friction; tb = t->slide_friction;`) plus a fresh variable for a
  sum fixed one function (64 → 0).
- **A parked function that owns all of a file's rodata** (and the C functions have none): no
  `const` definitions needed, a plain `rodata` piece is enough. Whoever matches it
  later moves the constants into C.

- **A field the ROM reloads later instead of keeping in a register:** look for a store to an address-taken
  local in between. `d = o->dist - pos; dist = speed;` forces the reload, the other order doesn't. That
  swap was the last fix for `RR_cpuAvoidTraffic` (0xC50, the first function over 2 KB to match).
- **A load before a branch that both sides use:** `rel = speed; if (c) rel -= x; else rel += x; dist = rel;`.
- **A global array walked twice, its address set up early:** a pointer local initialised in the
  declarations (`Traffic **list = g_traffic_order;`).
- **Two parameters with swapped saved registers:** the use count is off by one. Writing the final store in
  both if/else branches can fix it (egcs merges the tails).
- **`mtc1 $zero` before a `mov.s`:** `jb = i; best = d; if (best == 0.0f)`.
- **`blez` to a final return block:** `if (n <= 0) { ...; return a; } return b;`.

### More tips, by symptom

Check in this order: wrong symbol or member (the compare tools mask these), missing or extra calls, block and
branch structure, registers last. Fix types before tuning registers: a member's new type can undo a match.

**Registers**
- **Two saved registers swapped, each holding a global's `%hi`:** change how often one global is referenced.
  Identical `case` bodies written out separately do that without changing the code.
- **Two saved registers swapped in a big function:** write the clean-up and `return` out in an early-return
  block, instead of nesting to share them.
- **Only float registers off:** group the values by the ROM register they share and let one variable serve
  each group. A value whose register looks avoided wants its own variable.
- **Float registers off around a division or test that several branches share:** write the whole calculation and
  its returns out in every branch. egcs merges them.
- **Many registers off in a multi-result solve:** try every order of the result statements before changing formulas.
- **Vector maths:** write it plainly, without locals. Shared temporaries often hurt; use a block-local per use.
- **Swapped `mul.s` operands:** put the product in a new variable (`fric = t * f;`).
- **An unexplained `mov.s` copy of a product, used after a later join:** write the expression out at every use.
- **A float constant copied from one saved register to another:** a chained assignment (`a = b = 1.0f`).
- **A global loaded into a scratch float register, copied to a saved one, then divided by the scratch one:**
  fresh block-local variables, the division declared first (`f32 step = D / n; f32 k = D;`).
- **Only `$v0`/`$v1`/`$a2` choices around a call off:** the callee's prototype is missing.
- **A parameter and a local with swapped saved registers:** copy the parameter to a local at the top (`RR_cellDrawDirect`).
- **A copy `addu a2,v0,zero` after every call:** one variable for the whole function, not one per block
  (`RR_raceStart`).
- **The quotient's register off in a remainder:** `x - x / 5 * 5` and `x % 5` differ (`RR_worldTexturesExpire`).
- **`oldest = frame = g_x` and `frame = oldest = g_x` differ** (`RR_worldUpdate`).
- **`li 0xFFFF; addu` for a "- 1":** `(u16)(view - 1)` (`RR_raceRender`).
- **A colour byte kept in a register while the same number is loaded again elsewhere:** `u8` locals for the byte
  parameters (`RR_scoreResultsDraw`).

**Stack**
- **Spilled locals, integers too, take their slots in declaration order.** If the wrong one of two nearly tied
  locals is spilled, declare the one that should get the register first.
- **Spilled pointers' slots before the floats':** the floats are declared in a nested block that opens after the
  pointers' first use.
- **Two spilled addresses with swapped slots:** try one more or one fewer pointer local (`mu = &g_physics.slide_friction[i];`).
- **Pointers reloaded from the stack before every use:** a local pointer array (`PathSeg *seg[3]`).
- **A slot stored twice, numerator then quotient:** an address-taken local written `x = a; x /= b;`.
- **A frame 8 or 32 bytes out:** a local buffer has the wrong size.
- **`%hi` values spilled to the stack** are normal: egcs does that by itself.
- **The same global's address rebuilt over and over (`lui $t8` / `addiu $t8`):** a pointer local set at the top.
- **Wrong stack slots in long maths:** move the statement that sets a 0.0f variable.

**Branches and blocks**
- **`bnez a` landing on a second `beqz a`:** `if (G == NULL) { ...load... } a = G; if (a != NULL) {`.
- **A join block recomputes a stack address the call just before it used:** that call is written in both branches.
- **The last store finished before the epilogue's restores:** write that store in both branches.
- **Jumps between switch cases into a shared call:** write the call out in every case. No `goto` needed.
- **`addiu -8; sltiu 3` inside a longer `&&`/`||` chain:** a range test (`x < 8 || x > 10`), not three compares.
- **`lw` on a pair of `u16` fields, then `beqz`:** `a->x || a->y`.
- **`if (f < 0.0f) f = 0.0f;` and the ternary form** compile differently, and so do
  `if (a) f = 0; else if (b) f = 0;` and `if (a || b) f = 0;`. Try both.
- **The second half of an `||` computed in the first half's delay slot:** both values are computed before the
  `if`, each in its own new local.
- **An unused parameter still copied to a saved register, or a constant that loads late:** the source has a dead
  `if` there. Use this only when the ROM shows such traces, and say in a comment that it's inferred.
- **A sort loop that ends in `bgtz swaps, top`, tests `i` at the top and has no copy of that test before it:**
  `swaps = 1; for (i = 0; swaps > 0 && i < n; i++)` (`RR_trafficSort`).
- **`slt; beqz` before a loop whose counter was just set to 0 (we give `blez`):** the counter is set again in the skipped
  body of the `if` before the loop, after another variable got the same value (`n = i = 0;`, `RR_raceResultsDraw`).
- **`beql` with the next statement's store in its slot:** `if (i < 4) a = x; b = y;`, not `b = y` in both branches
  (`RR_raceTakeRacers`).
- **Address and float registers off where two branches run the same test and tail:** write the whole `if`/`else` body in
  each branch; egcs merges the tails (`RR_trafficUpdate`).
- **`sltiu` in a `switch` on a member:** the member is unsigned (`Traffic.drive_mode`).
- **Loops with a `goto` out of them:** pointer locals for the list and its element, and nested `if`s instead of `&&`
  (`RR_worldTexturesExpire`).
- **A zeroed register tested in a loop around dead printf code:** `s32 debug = 0;` at the top and `if (debug)`
  in the loop.

**Loads, stores and order**
- **A store that lands after a global's load though the ROM has it before:** that global is a member of a struct.
- **`lwc1 0x30(base + i*4)` on a table:** an array field inside a struct, not a flat array with an offset index.
- **The same address computed twice in different forms:** the source spells it two ways. Copy the form from a
  matched function that reads the same global.
- **Only the argument loads before a call swapped, and a flag cleared there:** clear the flag after the call.
- **Several locals zeroed before a loop, stores in the wrong order:** the order follows their last uses in the
  function, not the assignments.
- **Only the loop counters' increments in the wrong order:** move them from the `for` header to the end of the body.
- **Two loop pointers stepped in the wrong order:** they follow the statements that step them (`y += 15; n++;`,
  `RR_scoreResultsDraw`).
- **A global reloaded after a store through a struct pointer:** store through an `f32 *` to the member (`RR_worldSetOrigin`).
- **A base plus an index plus a value from a table:** put base + index in a variable of its own first (`RR_sceneryInit`).
  In `index[n] = a * w + (b + j)` the brackets decide which sum the loop turns into a counter.
- **A global loaded and not used:** `X += Y;` with `Y` just set to 0 (`RR_levelRaceEnter`, `RR_attractRaceEnter`).
- **The wrong things hoisted out of a loop:** try an inline accessor, or a local in the outer loop, instead of a macro.
- **A float constant loaded between two calls into a saved register:** pass the literal in both calls.
- **Several `|=` on one struct:** a local struct pointer and local masks (`bit = 1 << id;`), which also keep
  `sllv`/`and`.
- **`lhu` plus a separate `lbu` of the same `u16`'s low byte:** a cast, `(u8)x & 0x1F`.
- **`andi v0,v1,0xFFFF` left before a test of a 0/1 value:** `x & 0xFFFF` on an `s32`, not a `(u16)` cast.

**Constants and display lists**
- **Rodata order is output order**, so it doesn't always show source order.
- **A literal `-0.0f`** compiles to a split `%hi`/`%lo` load, with its constant before the function's others.
  It only looks like a global.
- **Display lists:** start from the real `gbi.h` macro shapes, `MAX`/`MIN` and `CALC_DXT` included. Odd branches
  and divides come from them.

**Before you start**
- **Code after `jr $ra` and its delay slot** can mean several functions merged into one. Split them in
  `symbols/roadrash64.us.syms.toml`.
- **Look for a matched sibling** (load/multiply, set/get) before writing from scratch.

## -G1

The C compiler gets `-G1`; `asn64` gets `-G0`, so nothing uses `$gp`. With `-G1`, egcs leaves the address of a
one-byte global (`extern u8 g_cont_pattern;`) whole, and `asn64` expands the load with one register, as the ROM
does. Larger globals are still split into `%hi`/`%lo`. Declare a one-byte global as a plain `u8`, not an array.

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
odd one out, `RR_riderTakePickup`, matches once the two times are elements of an array, `s_pickup_time`.

- **Read globals directly, inside the loop.** egcs now hoists them as the ROM does (`RR_animCursorsReset`).
  Local copies made to dodge the old behaviour can now be what breaks the match. A loop bound may
  still need a local (`s32 n = g_bike_pool_size;`, `pool.c`).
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
  8 parked ones become exact: clampF, clampI, wrapF, wrapI, RR_cpuEasyRadius, RR_instAddSign, RR_saveRead,
  RR_bikeEngineTorque. The 4 that break are `gSPMatrix` users in `view.c`: `+ 0x80000000` comes out as `subu`,
  a bug the decompals KMC repo patched by hand.
- **KMC cc1 with the loop.c rule patched:** RR_nodeListBuild, RR_nodeListBuildB, RR_viewBuildMatrices,
  RR_bodyHitProp and RR_bodyHitPost become exact.

## INCLUDE_ASM (unmatched functions inside a C file)

`INCLUDE_ASM("asm/nonmatchings/<file>", name);` (from `include/include_asm.h`)
keeps a function as its original assembly. egcs copies the `.include` line
into its output; `tools/sn_fixup.py` then inlines the splat file in SN syntax:
comments and `nonmatching` lines dropped, `glabel`/`endlabel` turned into
`.globl`/`.ent`/`.end`, `.L` labels into `$L`, and spimdisasm's register
names (`$a0`, `$fv0`) into numbers. asn64 assembles it byte for byte.

Two instructions need more than renaming, because asn64 reads them differently:

- `div $zero, a, b` is asn64's checking macro, so it is written `div a, b`.
- `break n` gets its code in different bits, so it is written as a `.word`.

## Display-list writers: a compiler difference (2026-12-23)

**Solved: egcs 1.1.0 always applies the rule described here, and the `view.c` functions match (see "Which egcs?").**
The rest of this section is a record of tests with egcs 1.1.2.

Seven functions in `view.c` that write Gfx commands don't match, and the cause is
in the compiler, not the source:

- **What the ROM does.** Loads of scalar globals move above stores through the Gfx
  pointer. In `RR_mtxLoadQuat`, for example, the matrix counter is read before `w0` is
  written, and `s_mtx_count_max` between `w0` and `w1`. Array loads such as
  `g_mtx_pool[g_gfx_buffer]` stay below the stores. That is exactly GCC's later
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
- **Loops hit it too.** `RR_animCursorsReset` (`anim.c`) reads two globals once, outside
  its loops, while storing through object pointers inside. egcs reloads them every time,
  with or without `-msplit-addresses`. So the original compiler's alias rule shows up
  in loop-invariant motion as well as in scheduling.
- **Ideas not tried yet:** a different SN `ccn64` build (the original toolchain), and
  libultra's real types (`s32`/`u32` are `long`, Gfx words `unsigned int`) under a
  compiler that keeps alias sets on split addresses.

## libmus and n_audio (0x8007FD50 - 0x800878B0): their own compiler (2026-12-24)

The music player of Nintendo's N64 Sound Tools, and the SDK's audio library under it, were not built with egcs and
asn64, but with gcc 2.7.2 and GNU as 2.6, a pair as used for Nintendo's SDK. `src/audio/libmus/*.c` (0x8007FD50 -
0x80084970, 134 functions) and `src/audio/n_audio/*.c` (0x80084970 - 0x800878B0, 42) therefore have their own rules in the
Makefile, with the same tools and flags: one call of the gcc driver, `gcc -O2 -G0 -mips2 -mcpu=r4000`, with no fix-up
step. All 176 functions match.

Where the tools come from (Linux programs, unpacked into `tools/vendor/`):

| Folder | Files | From |
|---|---|---|
| `gcc-2.7.2/` | gcc, cpp, cc1 | github.com/decompals/mips-gcc-2.7.2, release v0.2, `gcc-2.7.2-linux.tar.gz` |
| `binutils-2.6/` | as | github.com/decompals/mips-binutils-2.6, release v0.4, `binutils-2.6-linux.tar.gz` |

What decides the flags:

- `-O3` inlines more and breaks 5 functions, all in `libmus_player.c`: n_audio alone can't tell it from `-O2`.
- Without `-mcpu`, 18 of the 176 break. `-mcpu=r4300`, which it does not know, is no better.
- Not decidable: `-mips3` gives the same code as `-mips2 -mcpu=r4000`, and so does the cc1 of a plain gcc 2.7.2
  (github.com/decompals/old-gcc, release 0.17, `gcc-2.7.2.tar.gz`, run with `-meb`) in the files tried.
- SN's `cc1n64.exe` (2.7.2-970404) is a later version and does not match: no 8 unused bytes of stack in functions
  with a `for` loop up to a variable, and a repeated constant copied with `move`.

How to recognize this code: a nop in front of each `mul.s`/`mult` after a label, a delay slot or another multiply
(the first VR4300s' multiply bug); `div` before its zero check; `move` written as `addu`; 16-aligned file ends.
`sqrtf`, `__cosf` and what follows (0x800878B0 on, still asm) show the same marks, so libultra was probably built with
this pair too. Not tested.

Tips for it:

- An inline function's pointer copied to a second register at each call: its body starts with a local copy of the
  parameter (`u32 offset = (u32)base;`) or moves it on (`*data++`).
- A table's address loaded in a loop at every turn instead of once before it: gcc 2.7.2 did not see a loop there.
  A `goto` back gives that (the two loops that run commands by `jumptable`); `while`, `for` and `do` do not.
- `/ 65536.0f` turns into a multiply unless the divisor is a variable.
- Order of chained assignments counts: `ch->tempo = ch->base_tempo = x` stores base_tempo last.
- A function still in asm works as usual with INCLUDE_ASM. as 2.6 rejects a comment behind `.set noat`: hence
  `asm_inc_header` in roadrash64.yaml.
