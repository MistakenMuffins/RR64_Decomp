# Road Rash 64 decompilation

A matching decompilation of Road Rash 64 (N64, USA v1.0): C source that compiles
with the original compiler to a ROM identical, byte for byte, to the retail game.

**No game code, assets or ROM are included.** You need your own copy of the game.

## Status

- **Compiler found:** egcs 1.1.2 + SN Systems' `asn64` (see
  [docs/compiler.md](docs/compiler.md)).
- **All-assembly build matches:** splat splits the ROM, and `make` rebuilds
  a ROM identical to the retail game.
- **Next:** start replacing assembly with matching C, one function at a time.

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

To match a function in C, the compilers go in `tools/vendor/` (see
[docs/compiler.md](docs/compiler.md)). `tools/try_match.sh` compiles one C file
and compares it with the ROM.

## Layout

| Folder | What's in it |
|---|---|
| `roadrash64.yaml` | splat config: where each part of the ROM starts |
| `symbols/` | Function and variable names worked out so far, and the list of non-C code |
| `tools/` | Build and matching helpers |
| `docs/` | Notes on how parts of the game work |
| `reference/openroad64/` | An earlier, non-matching C++ reimplementation. It is kept only as notes on what functions do and is not part of the build. |

## Later: PC port

Once the decomp matches, a native PC port can be built from it in a separate
branch. Enhancements such as widescreen, a sharp font and mouse support belong
in the port, not in the matching source.
