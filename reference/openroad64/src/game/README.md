Hand-written C++ translations of the original game code live here,
grouped by subsystem (e.g. `audio/`, `race/`, `ui/`, `world/`).

Each translated function keeps a comment with its original address, e.g.
`// orig: 0x80008794 func_80008794`, so it can be traced back to `asm/funcs/`
and counted by `tools/progress.py`.

## Naming

| What | Style | Example |
| --- | --- | --- |
| Translated game functions | the game's name, snake_case | `intro_render`, `sprite_draw` |
| Our own additions (not in the original) | plain camelCase | `screenFade(amount)`, `pageFade(...)` |
| Game variables (at their original address) | `g_` + snake_case | `g_state`, `g_frame_count` |
| Constants and enum values | ALL_CAPS with a group prefix | `CONTROLLER_BUTTON_START`, `GAME_STATE_TITLE`, `FADE_FRAMES` |
| Not yet understood | address-based | `func_8001F9BC`, `unk_8009CC50`, `GAME_STATE_17` |

Enums: `GameState` ([state_machine.hpp](../../include/rr64/game/state_machine.hpp)) and
`ControllerButton` ([buttons.hpp](../../include/rr64/game/buttons.hpp)). They are plain enums with a
fixed size (`: s32`, `: u16`) so they compare and assign directly against game memory.
