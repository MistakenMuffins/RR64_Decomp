#ifndef STATE_H
#define STATE_H

// The game state machine (state.c) and the frame clocks.
#include "common.h"

// One state's hooks.
typedef struct {
    void (*enter)(void);
    void (*exit)(void);
    void (*tick)(void);
    void (*render)(void);
    void (*update)(void);
    void (*post)(void);
} StateDef;

// Where each state goes next (RR_stateAdvance and friends).
typedef struct {
    s32 back;
    s32 next;
    s32 alt;
} StateLinks;

extern s32 g_state;
extern StateDef g_state_table[58];
extern StateLinks g_state_links[58];
extern f32 g_clock;
extern f32 D_800A1818;
extern f32 D_800A1824;     // seconds since the state changed
extern f32 D_800A1828;     // average frames per second since then (20 at the change)
extern u32 g_state_frames;
extern u32 g_frame_count;
extern u16 D_800A65A8;     // a menu is up (the pause)

void RR_stateSetNext(s32 state);

#endif
