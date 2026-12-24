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
    CHEAT_SHOW_POSITION = 0,    // shows the first racer's position
    CHEAT_ALL_LEVELS = 1,
    CHEAT_LEVEL_2 = 2,          // 2 - 5: the levels up to LEVEL_2 ... LEVEL_5
    CHEAT_LEVEL_3 = 3,
    CHEAT_LEVEL_4 = 4,
    CHEAT_LEVEL_5 = 5,
    CHEAT_SCOOTER = 6,          // levels up to LEVEL_SCOOTER
    CHEAT_INSANITY = 7,         // levels up to LEVEL_5, and LEVEL_INSANITY
    CHEAT_COP_MODE = 8,         // levels up to LEVEL_5, and LEVEL_COP_MODE; also more skins to choose from
    CHEAT_ALL_WEAPONS = 9,      // one of each at the start of a race (state 24: of those the player has)
    CHEAT_DOUBLE_DAMAGE = 10,   // for everybody; no double damage pickups then
    CHEAT_QUAD_DAMAGE = 11,     // the same, four times; neither damage pickup then
    CHEAT_MOSTLY_COPS = 12,     // two racers at most, the rest are cops
    CHEAT_DEBUG_BARS = 13,      // draws the profile graph and the debug bars
    CHEAT_NO_PRESS_START = 14,  // the attract mode doesn't show "Press Start"
    CHEAT_COUNT = 15
};

extern u16 g_cheats[CHEAT_COUNT];     // 1: on

typedef char MenuLine_size_check[(sizeof(MenuLine) == 0x24) ? 1 : -1];

#endif
