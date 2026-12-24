#ifndef PLAYER_H
#define PLAYER_H

// The player's progress (player.c).
#include "common.h"
#include "race/race.h"


extern PlayerInfo g_player_info;
extern u16 g_levels_unlocked[LEVEL_COUNT];  // by LEVEL_ number, the arenas too
extern char *g_consolation_prizes[];  // their names, index as in PlayerInfo.consolation_prizes

void RR_playerInfoReset(PlayerInfo *info);
void RR_levelUnlock(s32 level, u16 all);    // all: those below it too

#endif
