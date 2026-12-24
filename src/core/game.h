#ifndef GAME_H
#define GAME_H

// The game's frame (game.c).
#include "common.h"

extern u16 g_paused;            // the clocks stand still
extern s32 g_controller_mask;   // the controllers that are read, a bit each
extern f32 g_frame_time;

void RR_gameFrame(void);

#endif
