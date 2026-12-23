// The player's progress (0x8005F420 - 0x8005F570). Its rodata is only names of things for .data tables.
#include "common.h"
#include "race.h"

extern u16 D_800A5334[15];      // set: can be chosen

// Unlocks entry n of D_800A5334, or all up to n, and the matching ones in the second half.
void func_8005F420(s32 n, u16 all) {
    s32 i = n;
    s32 first = n;

    if (all) {
        first = 0;
    }
    do {
        D_800A5334[i] = 1;
        if (i + 8 < 15) {
            D_800A5334[i + 8] = 1;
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
    p->unk24 = 1;
    p->money = 0;
    p->level = 0;
    p->unk28 = 0;
    p->unk30 = 0;
    p->unk2C = 0;
    for (i = 0; i < 5; i++) {
        p->wins[i] = 0;
        for (j = 0; j < 45; j++) {
            p->events[j] = 0;
        }
    }
    for (i = 0; i < 21; i++) {
        p->unk72[i] = 0;
    }
    for (i = 0; i < 15; i++) {
        p->unk54[i] = 0;
    }
}

void RR_playerInfoCopy(PlayerInfo *src, PlayerInfo *dst) {
    *dst = *src;
}
