#ifndef STATE_H
#define STATE_H

// The game state machine and the clocks (state.c).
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

extern s32 g_state;     // GAME_STATE_ number
extern StateDef g_state_table[58];
extern StateLinks g_state_links[58];
extern u16 g_state_back_request;

// Clocks, in seconds; the last two count frames.
extern f32 g_clock;
extern f32 g_state_time;
extern f32 g_state_run_time;    // since the state changed
extern f32 g_average_fps;       // frames per second since then (20 at the change)
extern u32 g_state_frames;
extern u32 g_frame_count;

void RR_gameStateTick(void);
void RR_stateRequest(s32 state);
void RR_stateSetNext(s32 state);
void RR_stateAdvance(void);

// Called through g_state_table (core/state.c).
void RR_stateTransitionPost(void);

#endif
