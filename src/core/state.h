#ifndef STATE_H
#define STATE_H

// The game state machine and the clocks (state.c).
#include "common.h"

// One state's hooks. The last four are called every frame: render by the render thread, the others after it by the
// game thread, in the order tick, update, post.
typedef struct {
    void (*enter)(void);
    void (*exit)(void);
    void (*tick)(void);
    void (*render)(void);
    void (*update)(void);
    void (*post)(void);
} StateDef;

// Where each state goes next: GAME_STATE_ numbers.
typedef struct {
    s32 back;               // RR_stateBack, g_state_back_request
    s32 next;               // RR_stateAdvance
    s32 alt;                // RR_stateAlt
} StateLinks;

extern s32 g_state;     // GAME_STATE_ number
extern StateDef g_state_table[GAME_STATE_COUNT];
extern StateLinks g_state_links[GAME_STATE_COUNT];
extern u16 g_state_back_request;    // set: go to the state's back link

// Clocks, in seconds; the last two count frames.
extern f32 g_clock;
extern f32 g_state_time;
extern f32 g_state_run_time;    // since the state changed
extern f32 g_average_fps;       // UNUSED: frames per second since then (20 at the change), never read
extern u32 g_state_frames;
extern u32 g_frame_count;

void RR_gameStateTick(void);
void RR_stateRequest(s32 state);    // and back to the normal resolution
void RR_stateSetNext(s32 state);
void RR_stateAdvance(void);

// Called through g_state_table (core/state.c).
void RR_stateTransitionPost(void);

#endif
