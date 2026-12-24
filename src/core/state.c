// The game state machine (0x80048400 - 0x800489BC): the 58 states (boot, menus, race...), each
// with enter/exit/tick/render hooks in g_state_table and a camera set-up in s_state_camera_setups.
// RR_gameStateTick runs once a frame: clocks, the idle-to-attract timer, then applies a state
// requested with RR_stateRequest, going through GAME_STATE_TRANSITION (a black screen) when the
// new state needs one.
#include "common.h"
#include "pad.h"
#include "state.h"
#include "world.h"

extern s32 s_state_next;
extern f32 D_800A181C;
extern f32 s_last_input_time;
extern u16 s_attract_when_idle;
extern u16 g_state_back_request;
extern u16 s_state_fade[58];
extern u16 s_state_fade_keep[58];
extern s32 s_state_after_transition;
extern s32 s_unblank_frames;
extern u16 s_transition_keep;
extern u16 g_paused;
extern void (*s_state_camera_setups[58])(void);
extern f32 g_frame_dt;
extern s32 g_frames_to_skip;
extern s32 g_screen_mode;
extern s32 g_black_frames;

void osViBlack(s32 active);
void RR_spriteRenderQueue(void);
void RR_instsFreeAll(void);
void RR_pakStateReset(void);
void RR_bikePoolInit(void);
void RR_riderPoolInit(void);
void RR_propPoolInit(void);
void RR_trafficPoolInit(void);
void RR_animCursorsReset(void);
void RR_linkPoolInit(void);
void RR_stateRequest(s32 state);
void RR_gameStateChange(s32 old, s32 new);
void RR_poolsInit(void);

void RR_stateTransitionPost(void) {
    osViBlack(1);
    RR_spriteRenderQueue();
    if (g_state_frames > 10) {
        RR_stateRequest(s_state_after_transition);
        if (s_transition_keep == 0) {
            RR_instsFreeAll();
            RR_worldReset(1);
            RR_poolsInit();
        }
        s_transition_keep = 0;
        s_unblank_frames = 6;
    }
}

void RR_gameStateChange(s32 old, s32 new) {
    g_state_table[old].exit();
    g_state_time = 0.0f;
    D_800A181C = 0.0f;
    g_state_frames = 0;
    g_state_run_time = 0.0f;
    g_state = new;
    g_average_fps = 20.0f;
    s_state_camera_setups[new]();
    g_state_table[g_state].enter();
}

void RR_stateRequest(s32 state) {
    s_state_next = state;
    g_screen_mode = RESOLUTION_NORMAL;
}

void RR_stateSetNext(s32 state) {
    s_state_next = state;
}

void RR_gameStateTick(void) {
    s32 next;

    if (g_paused == 0) {
        g_state_time += g_frame_dt;
        D_800A181C += g_frame_dt;
    }
    g_clock += g_frame_dt;
    if (g_clock > 86400.0f) {
        g_clock = 0.0f;
        s_last_input_time = 0.0f;
    }
    if (g_controller_buttons[0] != 0 || g_controller_buttons[1] != 0 || g_controller_buttons[2] != 0
        || g_controller_buttons[3] != 0) {
        s_last_input_time = g_clock;
    }
    if (g_state == GAME_STATE_SINGLE_FINISH || g_state == GAME_STATE_LEVEL_FINISH
        || g_state == GAME_STATE_MULTI_FINISH) {
        if (g_frame_count % 90 == 20) {
            RR_rumbleStopAll();
        }
    } else if ((u32)(g_state - GAME_STATE_SINGLE_RACE) >= 2 && g_state != GAME_STATE_LEVEL_RACE
               && g_state != GAME_STATE_LEVEL_COUNTDOWN && g_state != GAME_STATE_MULTI_RACE
               && g_state != GAME_STATE_MULTI_COUNTDOWN) {
        if (g_frame_count % 120 == 20) {
            RR_rumbleStopAll();
        }
    }
    if (s_attract_when_idle != 0 && s_last_input_time + 45.0f < g_clock) {
        if (g_state != GAME_STATE_TITLE && g_state != GAME_STATE_ATTRACT_COUNTDOWN
            && g_state != GAME_STATE_ATTRACT_FINISH && g_state != GAME_STATE_ATTRACT_LOAD
            && g_state != GAME_STATE_ATTRACT_RACE) {
            s_state_next = GAME_STATE_TITLE;
            s_last_input_time = g_clock;
        }
    }
    if (s_unblank_frames != 0) {
        if (--s_unblank_frames == 0 && g_black_frames == 0) {
            osViBlack(0);
        }
    }
    if (s_state_next != g_state) {
        RR_pakStateReset();
        if (g_state != GAME_STATE_TRANSITION) {
            next = s_state_next;
            if (s_state_fade[next] != 0) {
                g_frames_to_skip = 3;
                s_state_after_transition = next;
                s_state_next = GAME_STATE_TRANSITION;
            } else if (s_state_fade_keep[next] != 0) {
                g_frames_to_skip = 3;
                s_state_after_transition = next;
                s_state_next = GAME_STATE_TRANSITION;
                s_transition_keep = 1;
            }
        }
        RR_gameStateChange(g_state, s_state_next);
        g_state_back_request = 0;
    }
    if (g_state_back_request != 0) {
        next = g_state_links[g_state].back;
        s_state_next = next;
        if (g_state != GAME_STATE_TRANSITION && s_state_fade[next] != 0) {
            s_state_after_transition = next;
            s_state_next = GAME_STATE_TRANSITION;
        }
        RR_gameStateChange(g_state, s_state_next);
        g_state_back_request = 0;
    }
}

void RR_stateAdvance(void) {
    RR_stateRequest(g_state_links[g_state].next);
}

void RR_stateBack(void) {
    RR_stateRequest(g_state_links[g_state].back);
}

void RR_stateAlt(void) {
    RR_stateRequest(g_state_links[g_state].alt);
}

void RR_poolsInit(void) {
    RR_bikePoolInit();
    RR_riderPoolInit();
    RR_propPoolInit();
    RR_trafficPoolInit();
    RR_animCursorsReset();
    RR_linkPoolInit();
}
