#ifndef PLAYER_H
#define PLAYER_H

// The player's progress (player.c).
#include "common.h"
#include "race/race.h"

extern PlayerInfo g_player_info;
extern u16 g_levels_unlocked[15];   // by level, then the extra race lists
extern char *g_consolation_prizes[];  // their names, index as in PlayerInfo.consolation_prizes

void RR_playerInfoReset(PlayerInfo *p);
void RR_levelUnlock(s32 n, u16 all);    // all: those below n too

#endif
