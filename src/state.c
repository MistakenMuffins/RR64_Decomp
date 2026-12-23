// The game state machine (0x80048400 - 0x800489BC): the 58 states (boot, menus, race...), each
// with enter/exit/tick/render hooks in g_state_table and an asset loader in g_state_loaders.
// RR_gameStateTick runs once a frame: clocks, the idle-to-attract timer, then applies a state
// requested with RR_stateRequest, going through state 57 (a black transition screen) when the
// new state needs one.
#include "common.h"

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

#define STATE_TRANSITION 57

extern s32 g_state;
extern s32 g_state_next;
extern f32 D_800A1818;
extern f32 D_800A181C;
extern f32 g_clock;
extern s32 D_800A1824;
extern f32 D_800A1828;
extern u32 g_state_frames;
extern u32 g_frame_count;
extern f32 g_last_input_time;
extern u16 D_800A1838;
extern u16 g_state_back_request;
extern u16 g_state_fade[58];
extern u16 g_state_fade_keep[58];
extern StateLinks g_state_links[58];
extern StateDef g_state_table[58];
extern s32 g_state_after_transition;
extern s32 D_800A2150;
extern u16 D_800A2154;
extern u16 D_800A2192;
extern void (*g_state_loaders[58])(void);
extern f32 g_frame_dt;
extern u16 g_controller_buttons[4];
extern s32 D_8009CC4C;
extern s32 D_8009CC50;
extern s32 D_8009CD70;

void osViBlack(s32 active);
void RR_spriteRenderQueue(void);
void func_80048034(void);
void func_8007AB74(s32 arg0);
void func_8000B2D0(void);
void RR_pakStateReset(void);
void func_800461B0(void);
void func_80046270(void);
void func_80046330(void);
void func_80046400(void);
void func_8001802C(void);
void RR_linkPoolInit(void);
void RR_stateRequest(s32 state);
void RR_gameStateChange(s32 old, s32 new);
void RR_poolsInit(void);

void RR_stateTransitionPost(void) {
    osViBlack(1);
    RR_spriteRenderQueue();
    if (g_state_frames > 10) {
        RR_stateRequest(g_state_after_transition);
        if (D_800A2154 == 0) {
            func_80048034();
            func_8007AB74(1);
            RR_poolsInit();
        }
        D_800A2154 = 0;
        D_800A2150 = 6;
    }
}

void RR_gameStateChange(s32 old, s32 new) {
    g_state_table[old].exit();
    D_800A1818 = 0.0f;
    D_800A181C = 0.0f;
    g_state_frames = 0;
    D_800A1824 = 0;
    g_state = new;
    D_800A1828 = 20.0f;
    g_state_loaders[new]();
    g_state_table[g_state].enter();
}

void RR_stateRequest(s32 state) {
    g_state_next = state;
    D_8009CC50 = 0;
}

void RR_stateSetNext(s32 state) {
    g_state_next = state;
}

void RR_gameStateTick(void) {
    s32 next;

    if (D_800A2192 == 0) {
        D_800A1818 += g_frame_dt;
        D_800A181C += g_frame_dt;
    }
    g_clock += g_frame_dt;
    if (g_clock > 86400.0f) {
        g_clock = 0.0f;
        g_last_input_time = 0.0f;
    }
    if (g_controller_buttons[0] != 0 || g_controller_buttons[1] != 0 || g_controller_buttons[2] != 0
        || g_controller_buttons[3] != 0) {
        g_last_input_time = g_clock;
    }
    if (g_state == 20 || g_state == 25 || g_state == 30) {
        if (g_frame_count % 90 == 20) {
            func_8000B2D0();
        }
    } else if ((u32)(g_state - 18) >= 2 && g_state != 23 && g_state != 24 && g_state != 28
               && g_state != 29) {
        if (g_frame_count % 120 == 20) {
            func_8000B2D0();
        }
    }
    if (D_800A1838 != 0 && g_last_input_time + 45.0f < g_clock) {
        if (g_state != 1 && g_state != 10 && g_state != 11 && g_state != 8 && g_state != 9) {
            g_state_next = 1;
            g_last_input_time = g_clock;
        }
    }
    if (D_800A2150 != 0) {
        if (--D_800A2150 == 0 && D_8009CD70 == 0) {
            osViBlack(0);
        }
    }
    if (g_state_next != g_state) {
        RR_pakStateReset();
        if (g_state != STATE_TRANSITION) {
            next = g_state_next;
            if (g_state_fade[next] != 0) {
                D_8009CC4C = 3;
                g_state_after_transition = next;
                g_state_next = STATE_TRANSITION;
            } else if (g_state_fade_keep[next] != 0) {
                D_8009CC4C = 3;
                g_state_after_transition = next;
                g_state_next = STATE_TRANSITION;
                D_800A2154 = 1;
            }
        }
        RR_gameStateChange(g_state, g_state_next);
        g_state_back_request = 0;
    }
    if (g_state_back_request != 0) {
        next = g_state_links[g_state].back;
        g_state_next = next;
        if (g_state != STATE_TRANSITION && g_state_fade[next] != 0) {
            g_state_after_transition = next;
            g_state_next = STATE_TRANSITION;
        }
        RR_gameStateChange(g_state, g_state_next);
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
    func_800461B0();
    func_80046270();
    func_80046330();
    func_80046400();
    func_8001802C();
    RR_linkPoolInit();
}
