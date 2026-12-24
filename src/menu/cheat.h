#ifndef CHEAT_H
#define CHEAT_H

// The cheats and their button codes (cheat.c).
#include "common.h"
#include "world/road.h"

// The cheats, in the order of their codes.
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

#define CHEAT_CODE_LENGTH 8

extern u16 g_cheats[CHEAT_COUNT];           // 1: on
extern u8 g_cheat_codes[CHEAT_COUNT][CHEAT_CODE_LENGTH];    // CHEAT_BUTTON_ numbers

void RR_cheatInput(void);                       // each frame in the menus that take the codes
void RR_cheatCodeToText(u8 *code, u8 *text);    // text: room for CHEAT_CODE_LENGTH + 1

#endif
