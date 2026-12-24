#ifndef GAME_THREAD_H
#define GAME_THREAD_H

// The game thread, which sets everything up, and the memory it hands out (game_thread.c).
#include "common.h"
#include "gfx/sprite.h"

extern u16 g_low_memory;    // no expansion pak
extern s32 g_split_screen;  // SPLIT_SCREEN_ number
extern SpriteBank *g_ui_sprites;

// Buffers for the screen and the graphics tasks (RR_memLayoutInit).
extern void *g_frame_buffers[2];
extern void *g_z_buffer;
extern void *g_rsp_stack;
extern u8 *g_rsp_output;
extern void *g_rsp_output_end;

void RR_gameThreadEntry(void *arg);

#endif
