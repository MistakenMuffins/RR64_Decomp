// The player's progress (0x8005F420 - 0x8005F570). Its rodata is only names of things for .data tables.
#include "common.h"
#include "race.h"

extern u16 g_levels_unlocked[15];      // set: can be chosen

// Unlocks entry n of g_levels_unlocked, or all up to n, and the matching ones in the second half.
void RR_levelUnlock(s32 n, u16 all) {
    s32 i = n;
    s32 first = n;

    if (all) {
        first = 0;
    }
    do {
        g_levels_unlocked[i] = 1;
        if (i + 8 < 15) {
            g_levels_unlocked[i + 8] = 1;
        }
        i--;
    } while (i >= first);
}

void RR_playerInfoReset(PlayerInfo *p) {
    s32 i;
    s32 j;

    p->name[0] = 0;
    p->bike = 0;
    p->skin = 0;
    p->gang = 0;
    p->first_gang = 0;
    p->weapon = 1;
    p->money = 0;
    p->level = 0;
    p->races_finished = 0;
    p->times_wrecked = 0;
    p->times_busted = 0;
    for (i = 0; i < 5; i++) {
        p->wins[i] = 0;
        for (j = 0; j < 45; j++) {
            p->events[j] = 0;
        }
    }
    for (i = 0; i < 21; i++) {
        p->consolation_prizes[i] = 0;
    }
    for (i = 0; i < 15; i++) {
        p->weapon_count[i] = 0;
    }
}

void RR_playerInfoCopy(PlayerInfo *src, PlayerInfo *dst) {
    *dst = *src;
}
