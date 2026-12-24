#ifndef MENU_H
#define MENU_H

// Types of the menu screens (frontend.c).
#include "common.h"

// One line of an options menu; text NULL ends the list. Positions above 0 are places on the
// screen; the others are steps on: x and y from the line before, value_x and value_y from x and y.
typedef struct MenuLine {
    char *text;
    f32 x;
    f32 y;
    f32 value_x;            // the setting shown beside it
    f32 value_y;
    u8 *color;
    u8 *cursor_color;       // while the cursor is on it
    f32 scale;
    u16 font;
} MenuLine;

// One choice of the race level line (s_level_choices): the levels, then the extra race lists.
typedef struct LevelChoice {
    s32 level;              // also the index in the unlock flags
    s32 mode;               // RaceSetup.mode
    char *name;
} LevelChoice;

// The cheats, in the order of their codes (cheat.c).
enum {
    CHEAT_0,                // shows the first racer's position
    CHEAT_ALL_LEVELS,
    CHEAT_2,                // 2 to 6: levels up to 1, 2, 3, 4 and 5
    CHEAT_3,
    CHEAT_4,
    CHEAT_5,
    CHEAT_6,
    CHEAT_7,                // levels up to 4, and 6
    CHEAT_8,                // levels up to 4, and 7; also more skins to choose from
    CHEAT_9,                // one of each weapon at the start of a race (state 24: of those the player has)
    CHEAT_10,               // 10, 11: leave out some of the things to pick up on the road
    CHEAT_11,
    CHEAT_12,               // two racers at most, the rest are cops
    CHEAT_13,               // draws the profile graph and the debug bars
    CHEAT_14,               // the attract mode doesn't show "Press Start"
    CHEAT_COUNT
};

extern u16 g_cheats[CHEAT_COUNT];     // 1: on

typedef char MenuLine_size_check[(sizeof(MenuLine) == 0x24) ? 1 : -1];

#endif
