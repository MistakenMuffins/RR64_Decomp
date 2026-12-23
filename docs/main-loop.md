# Boot, threads and the main loop

How Road Rash 64 starts up and runs a frame. The names are in
`symbols/names.txt` and the types are in `include/m2c_context.h`.
"Probable" marks a guess that hasn't been confirmed yet.

## Boot

```
entrypoint 0x80000400      clear .bss 0x800A98C0..0x800E8D00, sp = 0x803FFFF0
└─ RR_bootMain               osInitialize; start RR_idleThread (pri 8)
   └─ RR_idleThread          osCreatePiManager (pri 0x96)
      ├─ RR_schedInit        VI manager (0xFE) + 3 scheduler threads (0x78, 0x55, 0x50)
      ├─ func_8000CAC4     thread func_8000C7D0 (pri 0x2A), 2 queues of 8, probable audio
      ├─ RR_renderThreadStart → RR_renderThread (pri 0x14)
      ├─ start RR_gameThreadEntry (pri 0x0A)
      └─ drop to pri 0 and spin (idle)
```

## RR_gameThreadEntry

1. Detects the Expansion Pak (`osMemSize > 4 MB`) and sets `g_low_memory`.
2. Sets up six heaps with `RR_heapInit(id, base, size, align)`:

   | id | 4 MB base / size | 8 MB base / size | align |
   | --- | --- | --- | --- |
   | 0 | 0x800EA000 / 0x1E8000 | 0x80100000 / 0x460000 | 0x40 |
   | 5 | 0x802D2000 / 0x52000 | 0x80560000 / 0xB0000 | 0x40 |
   | 1 | 0x80324000 / 0x86000 | 0x80610000 / 0x100000 | 8 |
   | 2 | 0x803AA000 / 0x18000 | 0x80710000 / 0x20000 | 8 |
   | 3 | 0x803C2000 / 0x34000 | 0x80730000 / 0xB0000 | 0x40 |
   | 4 | 0x803F6000 / 0xA000 | 0x807E0000 / 0x20000 | 8 |

3. `g_draw_distance` is 499 with 4 MB and 900 with 8 MB (probable: it's the far value of a 450/x pair).
4. Calls about 15 subsystem inits, not yet identified. One of them, `func_8001EDF0`, gets
   ROM-space addresses (`0xB1E08690`, `0xB1E0A7B0`, `0xB1F662B0`): probable asset archive setup.
5. Loops `RR_gameFrame()` forever.

## One frame (`RR_gameFrame`, 30 fps)

```
RR_gameFrame
├─ RR_gameStateTick           clocks; idle → attract after 45 s; apply g_state_next
├─ signal RR_renderThread ───► RR_renderThread: func_8000A550 (begin frame)
│                                           g_state_table[g_state].render()
│                                           func_8000B00C (end/submit frame)
├─ wait for RR_renderThread ◄─┘
├─ g_state_table[g_state].tick()
├─ g_state_table[g_state].update()
├─ g_state_table[g_state].post()
└─ frame timing stats (CPU count via func_80012110)
```

Each frame renders the state left by the previous frame's logic, then runs this
frame's logic. In the port, the render thread can become an ordinary function call.

## State machine

`g_state_table` is `StateDef[58]`, `{enter, exit, tick, render, update, post}`.

`RR_gameStateChange(from, to)` does the following, in order:
1. Calls `from.exit()`.
2. Resets the state timers.
3. Sets `g_state = to`.
4. Calls `g_state_loaders[to]()`.
5. Calls `to.enter()`.

A state asks for a change by writing `g_state_next`. Some targets detour through
**state 57**. It blanks the screen for about 11 frames, then moves on to
`g_state_after_transition`.

After 45 s with no input, `RR_gameStateTick` sends the game to **state 1**, except
when it's already in states 1 or 8–11. So those are the title/attract states.

### States by the hooks they share

| Kind | Shared hooks | States |
| --- | --- | --- |
| Frontend screen | tick 0x800726C4, render 0x8007273C, update empty | 1, 21, 26, 31, 44, 48–56 |
| Frontend screen B | exit 0x800741E0, tick 0x80072704, render 0x8007273C | 32–35, 45–47 |
| Intro / track select (probable) | exit 0x80073FF4, render 0x80073A70, update 0x80073AEC | 8, 17, 22, 27 |
| 3D world, pre-race | tick 0x8006E5E0, render 0x8006A638, update 0x8006AFFC | 9, 10, 18, 19, 23, 24, 28, 29 |
| **Race** | tick 0x8006A600, render 0x8006A638, update 0x8006AFFC, enter 0x8006E25C | 11, 20, 25, 30 |
| Transition | enter 0x80072880, post `RR_stateTransitionPost` | 57 |
| Unused | — | 0, 2–7, 12–16, 36–43 |

The 3D world states repeat in a five-state sequence:

| Sequence | Intro | Load | Pre-race | Race | Results |
| --- | --- | --- | --- | --- | --- |
| 8–11 (attract demo) | 8 | 9 | 10 | 11 | — |
| 17–21 | 17 | 18 | 19 | 20 | 21 |
| 22–26 | 22 | 23 | 24 | 25 | 26 |
| 27–31 | 27 | 28 | 29 | 30 | 31 |

The three full sequences are probably the game modes, but which mode is which is still unknown.
Every race state shares one render function (`0x8006A638`) and one logic function
(`0x8006AFFC`). Those two are the gameplay core and the next big thing to map.

### Loaders (`g_state_loaders`)

| Loader | States |
| --- | --- |
| 0x8005C420 | frontend-type states (1, 8, 17, 22, 27, 32–57) |
| 0x8005C298 | world states and unused slots |
| 0x8005C320 | 29, 30 only |
| empty | 9, 13, 18, 23, 28 |

## Open questions

- Which game mode each five-state sequence is, and what the frontend states 44–56 are.
  Reading each `enter` function and its strings should answer both.
- What `g_state_table[].tick` does: in most states it only advances one timer (`func_800792C4`).
- The six heaps' purposes.
