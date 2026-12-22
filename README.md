# Road Rash 64 decompilation

A matching decompilation of Road Rash 64 (N64, USA v1.0): C source that compiles
with the original compiler to a ROM identical, byte for byte, to the retail game.

**No game code, assets or ROM are included.** You need your own copy of the game.

## Status

Setting up. Next steps:

1. Identify the original compiler (IDO or GCC) and libultra version.
2. Split the ROM with [splat](https://github.com/ethteck/splat) and get an
   all-assembly build that rebuilds an identical ROM.
3. Match functions one at a time, checked with
   [asm-differ](https://github.com/simonlindholm/asm-differ).

## Setup

Put your ROM in the repo root as `baserom.us.z64`. It must be big-endian
(`.z64`), with SHA-1 `87727a298f583ec8325f5655088ff21e37b335b2`.

## Layout

| Folder | What's in it |
|---|---|
| `symbols/` | Function and variable names worked out so far, and the list of non-C code |
| `docs/` | Notes on how parts of the game work |
| `reference/openroad64/` | An earlier, non-matching C++ reimplementation. It is kept only as notes on what functions do and is not part of the build. |

## Later: PC port

Once the decomp matches, a native PC port can be built from it in a separate
branch. Enhancements such as widescreen, a sharp font and mouse support belong
in the port, not in the matching source.
