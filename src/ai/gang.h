#ifndef GANG_H
#define GANG_H

// Tables about the gangs and the kinds of race (gang.c).
#include "common.h"

extern s32 g_attract_race_type;     // PROFILE_TYPE_...
extern s32 g_gang_order[][8];       // by the player's gang: which gangs RaceSetup.count is for
extern s32 g_gang_relation[][9];    // by two gangs

#endif
