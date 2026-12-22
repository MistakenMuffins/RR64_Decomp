# OpenRoad64

A clean, hand-written C++ reimplementation of Road Rash 64 (USA v1.0), aiming
to behave like the original while running natively on any platform.

This is **not** a byte-matching decomp. The goal is readable C++ that does what
the original code does. Behavior is checked against the original, not compiled
bytes. **No game code, assets or ROM are included.** You need your own ROM.

## Requirements

- Python 3.11+ with `pip install spimdisasm rabbitizer pycparser`
- m2c: `git clone https://github.com/matt-kempster/m2c tools/vendor/m2c`
- CMake 3.20+ and a C++20 compiler

## Setup

1. Put your ROM at `rom/roadrash64.us.z64`. It must be big-endian, with
   SHA-1 `87727a298f583ec8325f5655088ff21e37b335b2`.
2. `python tools/disasm.py` writes one `.s` file per function to `asm/funcs/`.
3. `python tools/m2c_all.py` writes draft C to `build/m2c/`. You can also pass
   function names to process only those.

`rom/`, `asm/` and `build/` are git-ignored, because they are derived from the ROM.

### Day-to-day: `tools/rr.py`

```
python tools/rr.py next                             what to look at next
python tools/rr.py show func_80021B0C               draft C, callers, callees
python tools/rr.py name func_80021B0C intro_render "boot logos"   name it everywhere
python tools/rr.py test                             build the game with our C++ swapped in, and start it
python tools/rr.py test --original                  same build with no swaps, to compare
```

### Testing in the game (hybrid build)

Translated C++ is tested inside [RoadRash64Recompiled](https://github.com/linkssy2/RoadRash64Recompiled),
cloned into `RoadRash64Recompiled/`. [hybrid/swaps.cpp](hybrid/swaps.cpp) lists the functions that
run our C++ instead of the recompiled original. To swap a newly translated function, add an entry
there; to rule one out while hunting a bug, comment its entry out. Everything not swapped keeps
running as recompiled code, and C++ calls it through `call(address, args...)`.

Game code reads and writes the game's RAM at the original addresses through `Var`/`Array`
([include/rr64/mem.hpp](include/rr64/mem.hpp)). That's what lets C++ and recompiled code share
state. Build requirements: Visual Studio 2022 Build Tools (MSVC), LLVM clang-cl in
`C:\Program Files\LLVM`, and RoadRash64Recompiled's dependencies (`python scripts/setup_dependencies.py`
inside the clone). [tools/vsenv.cmd](tools/vsenv.cmd) sets up that environment.

`python tools/progress.py` shows how many functions are translated, library, named and unnamed.
`--list unnamed` lists the functions in one of those groups.

## Docs

- [Boot, threads and the main loop](docs/main-loop.md): startup, the 30 fps frame and the 58-state game state machine.
- [Text and fonts](docs/text-and-fonts.md): the text queue, the three fonts, box/shadow/tab, and what a sharper font must keep.

## Layout

| Path | What |
| --- | --- |
| `symbols/roadrash64.us.syms.toml` | Function boundaries (from RoadRash64Recompiled, GPLv3) |
| `symbols/names.txt` | Names we assign: `name = 0x80012345;`. They replace `func_XXXXXXXX` in the asm |
| `symbols/not_c.txt` | Entries that aren't C (data between functions, hand-written libultra asm). m2c skips them |
| `include/rr64/` | Shared types and portable helpers (endianness, etc.) |
| `include/m2c_context.h` | Known structs and globals in plain C. m2c uses them for cleaner drafts |
| `hybrid/` | Glue for testing inside RoadRash64Recompiled; `swaps.cpp` lists what's swapped |
| `src/game/` | Hand-written C++ game code, grouped by subsystem |
| `src/port/` | (later) platform layer: window, input, audio, renderer |
| `tools/` | Disassembly and draft-generation scripts |

## Memory map (main segment)

| ROM | VRAM | Contents |
| --- | --- | --- |
| `0x001000` | `0x80000400` | Entry: clears `.bss`, calls `0x80009F60` |
| `0x009230–0x07E888` | `0x80008630` | `main_text_0`: game code + libultra |
| `0x080950–0x09D740` | `0x8007FD50` | `main_text_1`: music player (`Mus*`), audio, libultra |
| `0x09D740–0x0AA4C0` | `0x8009CB40` | `.data` / `.rodata` |
| — | `0x800A98C0–0x800E8D00` | `.bss` |

## Workflow per function

1. Read `asm/funcs/<func>.s` and its m2c draft `build/m2c/<func>.c`.
2. Work out what it does. Name it and its data in `symbols/names.txt`.
3. Write the C++ in `src/game/<subsystem>/` with an `// orig: 0xADDR name` comment above the function (the progress tracker counts these).
   - Real types and structs instead of raw offsets.
   - No pointer casts over ROM data: use `rr64::read_be32` and similar.
   - No libultra or hardware access in game code: that goes behind `src/port/`.
4. Check behavior against the original. A practical way: build
   RoadRash64Recompiled with that one function swapped for the C++ version.

## Suggested order

1. libultra / OS and the `Mus*` music player. These map to known SDK code, so
   they mostly get *replaced* by the port layer, not translated.
2. Boot and main loop (`0x80009F60`, `game_thread_entry_8005AC00`) to find the
   top-level state machine.
3. Leaf utilities (math, memory, decompression) bottom-up.
4. Game systems: race loop, riders/physics, AI, traffic, menus, HUD.

## License

The symbol map is derived from RoadRash64Recompiled (GPLv3), so this project
should be distributed under GPLv3-compatible terms.
