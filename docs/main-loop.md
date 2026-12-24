# Boot, threads and the main loop

How Road Rash 64 starts up and runs a frame. The names are in
`symbols/names.txt` and the types are in the headers in `src/`.

## Boot

```
entrypoint 0x80000400      clear .bss 0x800A98C0..0x800E8D00, sp = 0x803FFFF0
└─ RR_bootMain               osInitialize; start RR_idleThread (pri 8)
   └─ RR_idleThread          osCreatePiManager (pri 0x96)
      ├─ RR_schedInit        VI manager (0xFE) + 3 scheduler threads (0x78, 0x55, 0x50)
      ├─ RR_loadInit         the loader: RR_loadThread (pri 0x2A)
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

3. `g_draw_distance` is 499 with 4 MB and 900 with 8 MB (`g_draw_distance_min` is 450 with both).
4. Sets up the other parts (video, world, controllers, routes, pools, sound, music) and loads the start-up
   files. `RR_spriteBankLoad` gets the UI sprite bank's cartridge addresses (`s_ui_sprites_rom`).
5. Loops `RR_gameFrame()` forever.

## One frame (`RR_gameFrame`, 30 fps)

```
RR_gameFrame
├─ RR_gameStateTick           clocks; idle → attract after 45 s; apply s_state_next
├─ signal RR_renderThread ───► RR_renderThread: RR_frameBegin (begin frame)
│                                           g_state_table[g_state].render()
│                                           RR_frameEnd (end/submit frame)
├─ wait for RR_renderThread ◄─┘
├─ g_state_table[g_state].tick()
├─ g_state_table[g_state].update()
├─ g_state_table[g_state].post()
└─ frame timing stats (CPU count via RR_profileLap)
```

Each frame renders the state left by the previous frame's logic, then runs this
frame's logic. In the port, the render thread can become an ordinary function call.

## State machine

`g_state_table` is `StateDef[58]`, `{enter, exit, tick, render, update, post}`.

`RR_gameStateChange(from, to)` does the following, in order:
1. Calls `from.exit()`.
2. Resets the state timers.
3. Sets `g_state = to`.
4. Calls `s_state_camera_setups[to]()`.
5. Calls `to.enter()`.

A state asks for a change by writing `s_state_next`. Some targets detour through
**state 57**. It blanks the screen for about 11 frames, then moves on to
`s_state_after_transition`.

After 45 s with no input, `RR_gameStateTick` sends the game to **state 1**, except
when it's already in state 1 (the title) or 8-11 (the attract mode's race).

### States by the hooks they share

| Kind | Shared hooks | States |
| --- | --- | --- |
| Screen | tick `RR_introTick`, render `RR_menuRender`, update empty | 1, 21, 26, 31, 44, 48-56 |
| Menu | exit `RR_menuExit`, tick `RR_menuTick`, render `RR_menuRender` | 32-35, 45-47 |
| Loading | exit `RR_raceLoadExit`, update `RR_raceLoadUpdate`, post `RR_raceLoadRender` | 8, 17, 22, 27 |
| Race and countdown | tick `RR_raceTick`, render `RR_raceRender`, update `RR_raceUpdate` | 9, 10, 18, 19, 23, 24, 28, 29 |
| After the finish | tick `RR_raceEventsRun`, render `RR_raceRender`, update `RR_raceUpdate` | 11, 20, 25, 30 |
| Transition | enter `RR_screenReset`, post `RR_stateTransitionPost` | 57 |
| Unused | - | 0, 2-7, 12-16, 36-43 |

A race goes through five states (the countdown comes before the race although its number is higher):

| Race | Loading | Countdown | Race | After the finish | Statistics |
| --- | --- | --- | --- | --- | --- |
| Attract mode | 8 | 10 | 9 | 11 | - |
| Single race | 17 | 19 | 18 | 20 | 21 |
| Level race | 22 | 24 | 23 | 25 | 26 |
| Several players | 27 | 29 | 28 | 30 | 31 |

The screens and menus: 1 title, 32 main menu, 33 race setup, 34 game select, 35 multiplayer setup, 44 name entry,
45 gang bike shop, 46 bike shop, 47 race select, 48 and 49 wrecked (the bill, the card), 50 and 51 busted (the fine,
the card), 52 not qualified, 53 qualified, 54 game over, 55 level welcome, 56 cheat code reward.

Every race state draws with `RR_raceRender` and moves everything with `RR_raceUpdate`. Those two are the core of the
game.

### Camera set-up (`s_state_camera_setups`)

| Function | States |
| --- | --- |
| `RR_cameraSetupClose` | loading, title, menus and screens (1, 8, 12, 17, 22, 27, 32-36, 40-57) |
| `RR_cameraSetupSingle` | races with one view (10, 11, 19, 20, 24, 25), statistics (21, 26, 31) and unused states |
| `RR_cameraSetupPlayers` | 29, 30 |
| empty | 9, 13, 18, 23, 28 |

## The heaps

| id | Holds |
| --- | --- |
| 0 | everything else: pools, frame buffers, sprites, bikes, riders |
| 1 | the track cells, the instances' display lists and matrices |
| 2 | the track cells' display lists |
| 3 | textures and the road network |
| 4 | the cells' scenery |
| 5 | the models of roadside objects and vehicles |
