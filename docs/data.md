# Variables and tables in C

The game's `.data` and `.bss` are defined in the C files, with their values. `s_` variables are `static`, `g_` ones have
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

## Which file owns a variable
Data lies in the order of the code: files come in the same order in .text, .data and .bss. Tables without code are files of
their own (`ai/racer_profiles.c`, `race/race_tables.c` ...). A few owners are likely, not proven: `g_racers`,
`g_track_length`, `g_grid_columns`, `g_physics` and its neighbours, `g_rsp_yield_data`.
