# Road Rash 64 decompilation

A matching decompilation of Road Rash 64 (N64, USA v1.0): C source that compiles
with the original compiler to a ROM identical, byte for byte, to the retail game.

Using AI tools to help speed up the decoding and decomp'ing process while utilizing claude

**No ROM and none of the game's graphics, models, sounds or tracks are included.** You need your own copy of the game.

[![Progress map: every function, sized by bytes, green matched](docs/progress.svg)](https://mistakenmuffins.github.io/RR64_Decomp/progress.html)

Click the map for the interactive version (hover a square for the function). Rebuild both
with `python -I tools/progress.py`.

## Mission

My mission is to decompile Road Rash 64 and give Road Rash fans a clean, usable project to work from.

I do not want money, and I won't be posting donation links or any socials. I am doing this simply for the love of the game
itself, and out of my own desire to delve deep into its code and understand how it works.

## Status

- **Compiler found:** egcs 1.1.0 + SN Systems' `asn64` (see
  [docs/compiler.md](docs/compiler.md)).
- **Data in C:** the game's and its libraries' variables and tables have their values in the C files
  (see [docs/data.md](docs/data.md)).
- **100% of the game's code matches:** the game itself and its music and audio
  libraries are C in `src/` that compiles to the retail ROM, byte for byte.
- **Not game code, kept as assembly:** Nintendo's N64 OS library with the C library
  (libultra, libc) and SN Systems' debugger stub.
- **Names:** every function, global variable, type and struct member of the game's code
  has a name, except about 60 variables that nothing uses (`s_unused_` and their address).
  Modes, states, weapons and flags are constants (`include/constants.h`), and graphics
  commands have the names of Nintendo's `gbi.h` (`include/gfx.h`).
- **Readable:** local variables, menus and tables have names, and every function has a comment
  that says what it does and how it works.
- **Bugs of the original game** are kept, as the ROM has them, and marked `ORIGINAL BUG:` with what
  goes wrong and what was probably meant; `ORIGINAL BUG (likely):` where it may be on purpose.
- **Unused** functions, variables, parameters and struct members are marked `UNUSED:`.

## Setup

Put your ROM in the repo root as `baserom.us.z64`. It must be big-endian
(`.z64`), with SHA-1 `87727a298f583ec8325f5655088ff21e37b335b2`.

The build runs in Linux. On Windows, use WSL with Ubuntu:

```
sudo apt install binutils-mips-linux-gnu make python3-venv
python3 -m venv ~/rr64-venv
~/rr64-venv/bin/pip install "splat64[mips]"
```

Then, from the repo root inside Ubuntu:

```
make split    # split the ROM into asm/ and assets/ (needed once, and after symbol changes)
make          # build build/roadrash64.z64 and check it against the retail ROM
```

`tools/make_symbols.py` rebuilds `symbol_addrs.txt` from `symbols/`. Run it
after naming things, then run `make split` again.

### Compilers

C needs the original toolchain in `tools/vendor/` (git ignores it; see
[docs/compiler.md](docs/compiler.md) for where each piece comes from):

| Folder | What |
|---|---|
| `tools/vendor/egcs-1.1.0/` | egcs 1.1.0: run `bash tools/build_egcs.sh` in WSL (needs `gcc-multilib` and `bison`) |
| `tools/vendor/sn272_0006/` | SN Systems `asn64.exe` (decomp.me `n64_sn272_0006`) |
| `tools/vendor/gcc-2.7.2/` | gcc 2.7.2 (`gcc`, `cpp`, `cc1`), only for Nintendo's music and audio libraries: [mips-gcc-2.7.2](https://github.com/decompals/mips-gcc-2.7.2) release v0.2, `gcc-2.7.2-linux.tar.gz` |
| `tools/vendor/binutils-2.6/` | GNU `as` 2.6, the same: [mips-binutils-2.6](https://github.com/decompals/mips-binutils-2.6) release v0.4, `binutils-2.6-linux.tar.gz` |

How a C file is built (all from `make`):

1. `tools/egcs_cc.sh` compiles it with egcs (`-O2 -mips2 -mcpu=r4300 -G1 -msplit-addresses`).
2. `tools/sn_fixup.py` rewrites the few directives SN's assembler rejects.
3. `asn64.exe -q -G0` (a Windows program, run directly from WSL) assembles it into
   an SN "LNK" object.
4. `tools/lnk2elf.py` converts that to an ELF object for the GNU linker.

Nintendo's music and audio libraries (`src/audio/libmus/*.c`, `src/audio/n_audio/`) are the exception: gcc 2.7.2 and GNU as 2.6
build them directly.

### Matching a function

1. Write the C in `src/`, then run `bash tools/try_match.sh src/file.c ROM_OFFSET SIZE`
   from Git Bash. It shows each instruction next to the ROM's.
2. Once it matches, add the file to `roadrash64.yaml` as a `c` subsegment, plus
   a `.rodata` entry if it has constants. Then run `make split` and `make`.

## Layout

| Folder | What's in it |
|---|---|
| `roadrash64.yaml` | splat config: where each part of the ROM starts |
| `symbols/` | Function and variable names worked out so far, and the list of non-C code |
| `tools/` | Build and matching helpers |
| `src/` | The game's code in C, by subject: `core`, `gfx`, `menu`, `race`, `physics`, `ai`, `world`, `audio` |
| `include/` | Constants, basic types, and the headers of Nintendo's libraries |
| `docs/` | Notes on how parts of the game work, on the compiler, and [matching tips](docs/matching-tips.md) |

## Later: PC port

The decomp matches, so a native PC port can be built from it in a separate
branch. Enhancements such as widescreen, a sharp font and mouse support belong
in the port, not in the matching source.
