# Variables and tables in C

The `.data` and `.bss` of the game, libmus and n_audio are defined in the C files, with their values. `s_` variables are `static`, `g_` ones have
one `extern` in the header of the file that owns them. What stays in the assembly: libultra's data, the SN debug stub's
memory map (0x8009CB40), and the bytes between the files (the original linker's garbage).

## Rules
- Never `const`: a const table goes to .rodata, and a const number is folded into the code.
- `.data`: egcs writes variables in the order of their definitions, so define them in address order. `= 0` stays in .data;
  without a value a variable goes to .bss.
- Every file's .data starts 16-aligned. Its piece in `roadrash64.yaml` ends with the last variable; the garbage up to the
  next file is a `data` or `databin` piece.
- `.bss`: the order in the C file doesn't matter. `tools/sn_fixup.py` sorts by the addresses in `symbols/names.txt`, so
  every .bss variable must be listed there or end in its address (`s_unused_800D6928`).
- `.sdata`: 1-byte variables with a value; at the very end of .data in the ROM.
- Strings of a table go to the file's .rodata, before its functions' constants. egcs writes each table's strings last to
  first, tables in order. If a file's strings end between two words, a `rodatabin` piece covers the rest of the word.
- Every `bss` piece in the yaml needs its own `name`, or they overwrite each other's file.
- Before `make split` after changing pieces, remove old `asm/data/*.data.s` and `*.bss.s`.

## libmus and n_audio
gcc 2.7.2 keeps the order of definition in `.bss` too, and puts a shared variable without a value into COMMON, which the
linker places behind the file's own `.bss` (`bss_contains_common` in the yaml). The ROM shows this order: each file's
`static` variables, then its shared one (`mus_control_flag`, `mus_fx_memory`, `mus_diskrom_handle`). Every file starts
16-aligned. Two structs of libmus are 8-aligned in the ROM, where this gcc would give them 4: `aligned(8)`.

## Which file owns a variable
Data lies in the order of the code: files come in the same order in .text, .data and .bss. Tables without code are files of
their own (`ai/racer_profiles.c`, `race/race_tables.c` ...). A few owners are likely, not proven: `g_racers`,
`g_track_length`, `g_grid_columns`, `g_physics` and its neighbours, `g_rsp_yield_data`.

### Where `g_racers` belongs

Tested by defining it in each file in turn and building the ROM (its address must be 0x800D8570):

| File | ROM | Address |
|---|---|---|
| `race/race_setup.c` (uses it most) | different | 0x800D8508 |
| `race/race_load.c` | different | 0x800D8568 |
| `race/race_over.c`, `race/pause.c`, `race/density.c`, `core/state_hooks.c`, `world/traffic.c`, `world/particle.c` | identical | 0x800D8570 |
| `race/race_tables.c` (where it is now) | identical | 0x800D8570 |

So it comes after `race_load.c` and before `event.c`. None of the matching files has other .bss variables, so the ROM
can't tell them apart. Only `race_over.c` and `pause.c` among them use it, once each. It stays in `race_tables.c`, next
to the other shared race data.

Prototype B of the game doesn't settle it either: its .bss has the same size (0x3F440), and `g_racers` sits between the
same neighbours, all 0x1B0 higher.
