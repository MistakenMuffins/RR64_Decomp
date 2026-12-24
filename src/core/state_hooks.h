#ifndef STATE_HOOKS_H
#define STATE_HOOKS_H

// The multiplayer set-up (state_hooks.c).
#include "common.h"

extern u16 g_pad_playing[4];        // per controller: takes part
extern s32 g_multi_playing[4];      // the same; never read
extern s32 g_multi_bikes_shown[4];  // per player, -1: none; never read (inferred, like g_race_shown)
extern char g_player_names[][12];   // "Player 1" ...

// Called through g_state_table (core/state.c).
void RR_multiSetupPost(void);

#endif
