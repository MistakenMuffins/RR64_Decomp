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

// One choice of the race level line (D_8009ECB8): the levels, then the extra race lists.
typedef struct LevelChoice {
    s32 level;              // also the index in the unlock flags
    s32 unk4;
    char *name;
} LevelChoice;

// Unlock flags from the cheat codes (D_800A77C8).
typedef struct CheatFlags {
    u16 unk0;
    u16 all_levels;
    u16 unk4;               // unk4 to unkC: levels up to 1, 2, 3, 4 and 5
    u16 unk6;
    u16 unk8;
    u16 unkA;
    u16 unkC;
    u16 unkE;               // levels up to 4, and 6
    u16 unk10;              // levels up to 4, and 7; also more skins to choose from
    u16 unk12;
    u16 unk14;              // 14, 16: leave out some of the things to pick up on the road
    u16 unk16;
    u16 unk18;
    u16 unk1A;              // draws the profile graph and the debug bars
} CheatFlags;

extern CheatFlags D_800A77C8;

typedef char MenuLine_size_check[(sizeof(MenuLine) == 0x24) ? 1 : -1];

#endif
