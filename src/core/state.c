// The game state machine (0x80048400 - 0x800489BC): the 58 states (boot, menus, race...), each
// with enter/exit/tick/render hooks in g_state_table and a camera set-up in g_state_camera_setups.
// RR_gameStateTick runs once a frame: clocks, the idle-to-attract timer, then applies a state
// requested with RR_stateRequest, going through GAME_STATE_TRANSITION (a black screen) when the
// new state needs one.
#include "common.h"
#include "ultra.h"
#include "core/game.h"
#include "core/pad.h"
#include "core/state.h"
#include "core/state_hooks.h"
#include "gfx/anim.h"
#include "gfx/camera.h"
#include "gfx/sprite.h"
#include "gfx/video.h"
#include "menu/save.h"
#include "menu/shop_enter.h"
#include "menu/state_enter.h"
#include "race/pause.h"
#include "race/race_end.h"
#include "race/race_frame.h"
#include "race/race_load.h"
#include "race/race_over.h"
#include "race/race_setup.h"
#include "world/link.h"
#include "world/pool.h"
#include "world/spawn.h"
#include "world/world.h"

s32 g_state = 0;
static s32 s_state_next = 1;
f32 g_state_time = 0.0f;
static f32 s_state_time_2 = 0.0f;
f32 g_clock = 0.0f;
f32 g_state_run_time = 0.0f; // seconds since the state changed
f32 g_average_fps = 20.0f; // average frames per second since then (20 at the change)
u32 g_state_frames = 0;
u32 g_frame_count = 0;
static f32 s_last_input_time = 0.0f;
static u16 s_attract_when_idle = 0;
u16 g_state_back_request = 0;
static u16 s_state_fade[58] = {
    0, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 1, 1, 0, 0, 0, 1, 1, 0, 0, 0, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0,
};
static u16 s_state_fade_keep[58] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
StateLinks g_state_links[58] = {
    {0, 0, 0},
    {GAME_STATE_TITLE, GAME_STATE_ATTRACT_LOAD, GAME_STATE_TITLE},
    {2, 2, 2},
    {3, 3, 3},
    {4, 4, 4},
    {5, 4, 4},
    {6, 6, 6},
    {7, 7, 7},
    {GAME_STATE_ATTRACT_LOAD, GAME_STATE_ATTRACT_COUNTDOWN, GAME_STATE_MAIN_MENU},
    {GAME_STATE_ATTRACT_LOAD, GAME_STATE_ATTRACT_FINISH, GAME_STATE_TITLE},
    {GAME_STATE_ATTRACT_LOAD, GAME_STATE_ATTRACT_RACE, GAME_STATE_TITLE},
    {GAME_STATE_ATTRACT_LOAD, GAME_STATE_TITLE, GAME_STATE_TITLE},
    {12, 14, GAME_STATE_MAIN_MENU},
    {12, 15, GAME_STATE_MAIN_MENU},
    {12, 13, GAME_STATE_MAIN_MENU},
    {12, 16, GAME_STATE_MAIN_MENU},
    {12, GAME_STATE_MAIN_MENU, GAME_STATE_MAIN_MENU},
    {GAME_STATE_SINGLE_LOAD, GAME_STATE_SINGLE_COUNTDOWN, GAME_STATE_RACE_SETUP},
    {GAME_STATE_SINGLE_LOAD, GAME_STATE_SINGLE_FINISH, GAME_STATE_RACE_SETUP},
    {GAME_STATE_SINGLE_LOAD, GAME_STATE_SINGLE_RACE, GAME_STATE_RACE_SETUP},
    {GAME_STATE_SINGLE_LOAD, GAME_STATE_SINGLE_STATS, GAME_STATE_RACE_SETUP},
    {GAME_STATE_SINGLE_LOAD, GAME_STATE_RACE_SETUP, GAME_STATE_RACE_SETUP},
    {GAME_STATE_LEVEL_LOAD, GAME_STATE_LEVEL_COUNTDOWN, GAME_STATE_RACE_SELECT},
    {GAME_STATE_LEVEL_LOAD, GAME_STATE_LEVEL_FINISH, GAME_STATE_WRECKED_BILL},
    {GAME_STATE_LEVEL_LOAD, GAME_STATE_LEVEL_RACE, GAME_STATE_RACE_SELECT},
    {GAME_STATE_LEVEL_LOAD, GAME_STATE_LEVEL_STATS, GAME_STATE_NOT_QUALIFIED},
    {GAME_STATE_LEVEL_LOAD, GAME_STATE_QUALIFIED, GAME_STATE_NOT_QUALIFIED},
    {GAME_STATE_MULTI_LOAD, GAME_STATE_MULTI_COUNTDOWN, GAME_STATE_MULTI_SETUP},
    {GAME_STATE_MULTI_LOAD, GAME_STATE_MULTI_FINISH, GAME_STATE_MULTI_SETUP},
    {GAME_STATE_MULTI_LOAD, GAME_STATE_MULTI_RACE, GAME_STATE_MULTI_SETUP},
    {GAME_STATE_MULTI_LOAD, GAME_STATE_MULTI_STATS, GAME_STATE_MULTI_SETUP},
    {GAME_STATE_MULTI_LOAD, GAME_STATE_MULTI_SETUP, GAME_STATE_MULTI_SETUP},
    {GAME_STATE_MAIN_MENU, GAME_STATE_MAIN_MENU, GAME_STATE_TITLE},
    {GAME_STATE_RACE_SETUP, GAME_STATE_SINGLE_LOAD, GAME_STATE_MAIN_MENU},
    {GAME_STATE_GAME_SELECT, GAME_STATE_RACE_SELECT, GAME_STATE_MAIN_MENU},
    {GAME_STATE_MULTI_SETUP, GAME_STATE_MULTI_LOAD, GAME_STATE_MAIN_MENU},
    {36, 36, GAME_STATE_MAIN_MENU},
    {37, 36, 36},
    {38, 36, 36},
    {39, 36, 36},
    {40, 36, 36},
    {41, 36, 36},
    {42, 36, 36},
    {43, 43, GAME_STATE_MAIN_MENU},
    {GAME_STATE_NAME_ENTRY, GAME_STATE_GANG_SHOP, GAME_STATE_GAME_SELECT},
    {GAME_STATE_GANG_SHOP, GAME_STATE_RACE_SELECT, GAME_STATE_MAIN_MENU},
    {GAME_STATE_BIKE_SHOP, GAME_STATE_RACE_SELECT, GAME_STATE_RACE_SELECT},
    {GAME_STATE_RACE_SELECT, GAME_STATE_LEVEL_LOAD, GAME_STATE_GAME_SELECT},
    {GAME_STATE_WRECKED_BILL, GAME_STATE_RACE_SELECT, GAME_STATE_GAME_OVER},
    {GAME_STATE_WRECKED_CARD, GAME_STATE_RACE_SETUP, GAME_STATE_RACE_SETUP},
    {GAME_STATE_BUSTED_FINE, GAME_STATE_RACE_SELECT, GAME_STATE_GAME_OVER},
    {GAME_STATE_BUSTED_CARD, GAME_STATE_RACE_SETUP, GAME_STATE_RACE_SETUP},
    {GAME_STATE_NOT_QUALIFIED, GAME_STATE_RACE_SELECT, GAME_STATE_RACE_SELECT},
    {GAME_STATE_QUALIFIED, GAME_STATE_RACE_SELECT, GAME_STATE_RACE_SELECT},
    {GAME_STATE_GAME_SELECT, GAME_STATE_GAME_SELECT, GAME_STATE_MAIN_MENU},
    {GAME_STATE_LEVEL_WELCOME, GAME_STATE_BIKE_SHOP, GAME_STATE_RACE_SELECT},
    {GAME_STATE_CODE_REWARD, GAME_STATE_TITLE, GAME_STATE_TITLE},
    {0, 0, 0},
};
StateDef g_state_table[58] = {
    {NULL, RR_stateNop, NULL, NULL, NULL, NULL},
    {RR_titleEnter, RR_stateNop, RR_introTick, RR_menuRender, RR_menuUpdate, RR_titlePost},
    {NULL, RR_stateNop, NULL, NULL, NULL, NULL},
    {NULL, RR_stateNop, NULL, NULL, NULL, NULL},
    {NULL, RR_stateNop, NULL, NULL, NULL, NULL},
    {NULL, RR_stateNop, NULL, NULL, NULL, NULL},
    {NULL, RR_stateNop, NULL, NULL, NULL, NULL},
    {NULL, RR_stateNop, NULL, NULL, NULL, NULL},
    {
        RR_attractLoadEnter, RR_raceLoadExit, RR_introTick, RR_menuRender, RR_raceLoadUpdate,
        RR_raceLoadRender,
    },
    {RR_raceStart, RR_stateNop, RR_raceTick, RR_raceRender, RR_raceUpdate, RR_attractRacePost},
    {RR_attractRaceEnter, RR_stateNop, RR_raceTick, RR_raceRender, RR_raceUpdate, RR_titlePost},
    {
        RR_attractFinishEnter, RR_attractFinishExit, RR_raceEventsRun, RR_raceRender,
        RR_raceUpdate, RR_titlePost,
    },
    {NULL, RR_stateNop, NULL, NULL, NULL, NULL},
    {NULL, RR_stateNop, NULL, NULL, NULL, NULL},
    {NULL, RR_stateNop, NULL, NULL, NULL, NULL},
    {NULL, RR_stateNop, NULL, NULL, NULL, NULL},
    {NULL, RR_stateNop, NULL, NULL, NULL, NULL},
    {
        RR_raceLoadEnter, RR_raceLoadExit, RR_introTick, RR_menuRender, RR_raceLoadUpdate,
        RR_raceLoadRender,
    },
    {RR_raceStart, RR_stateNop, RR_raceTick, RR_raceRender, RR_raceUpdate, RR_racePost},
    {RR_raceSetupSingle, RR_stateNop, RR_raceTick, RR_raceRender, RR_raceUpdate, RR_raceIntroPost},
    {RR_raceFinish, RR_stateNop, RR_raceEventsRun, RR_raceRender, RR_raceUpdate, RR_raceResultsPost},
    {RR_statsEnter, RR_stateNop, RR_introTick, RR_menuRender, RR_menuUpdate, RR_statsPost},
    {
        RR_raceLoadEnter, RR_raceLoadExit, RR_introTick, RR_menuRender, RR_raceLoadUpdate,
        RR_raceLoadRender,
    },
    {RR_raceStart, RR_raceKeepWeapons, RR_raceTick, RR_raceRender, RR_raceUpdate, RR_racePost},
    {RR_levelRaceEnter, RR_stateNop, RR_raceTick, RR_raceRender, RR_raceUpdate, RR_raceIntroPost},
    {RR_raceFinish, RR_stateNop, RR_raceEventsRun, RR_raceRender, RR_raceUpdate, RR_raceResultsPost},
    {RR_statsEnter, RR_stateNop, RR_introTick, RR_menuRender, RR_menuUpdate, RR_levelStatsPost},
    {
        RR_raceLoadEnter, RR_raceLoadExit, RR_introTick, RR_menuRender, RR_raceLoadUpdate,
        RR_raceLoadRender,
    },
    {RR_raceStart, RR_stateNop, RR_raceTick, RR_raceRender, RR_raceUpdate, RR_racePost},
    {RR_raceSetupMulti, RR_stateNop, RR_raceTick, RR_raceRender, RR_raceUpdate, RR_raceIntroPost},
    {RR_raceFinish, RR_stateNop, RR_raceEventsRun, RR_raceRender, RR_raceUpdate, RR_raceResultsPost},
    {RR_statsEnter, RR_stateNop, RR_introTick, RR_menuRender, RR_menuUpdate, RR_statsPost},
    {RR_mainMenuEnter, RR_menuExit, RR_menuTick, RR_menuRender, RR_menuUpdate, RR_mainMenuPost},
    {RR_raceSetupEnter, RR_menuExit, RR_menuTick, RR_menuRender, RR_menuUpdate, RR_raceSetupPost},
    {RR_gameSelectEnter, RR_menuExit, RR_menuTick, RR_menuRender, RR_menuUpdate, RR_gameSelectPost},
    {RR_stateNop, RR_menuExit, RR_menuTick, RR_menuRender, RR_menuUpdate, RR_multiSetupPost},
    {NULL, RR_stateNop, NULL, NULL, NULL, NULL},
    {NULL, RR_stateNop, NULL, NULL, NULL, NULL},
    {NULL, RR_stateNop, NULL, NULL, NULL, NULL},
    {NULL, RR_stateNop, NULL, NULL, NULL, NULL},
    {NULL, RR_stateNop, NULL, NULL, NULL, NULL},
    {NULL, RR_stateNop, NULL, NULL, NULL, NULL},
    {NULL, RR_stateNop, NULL, NULL, NULL, NULL},
    {NULL, RR_stateNop, NULL, NULL, NULL, NULL},
    {RR_nameEntryEnter, RR_stateNop, RR_introTick, RR_menuRender, RR_menuUpdate, RR_nameEntryPost},
    {RR_gangShopEnter, RR_menuExit, RR_menuTick, RR_menuRender, RR_menuUpdate, RR_gangShopPost},
    {RR_bikeShopEnter, RR_menuExit, RR_menuTick, RR_menuRender, RR_menuUpdate, RR_bikeShopPost},
    {RR_raceSelectEnter, RR_menuExit, RR_menuTick, RR_menuRender, RR_menuUpdate, RR_raceSelectPost},
    {RR_wreckedEnter, RR_stateNop, RR_introTick, RR_menuRender, RR_menuUpdate, RR_wreckedPost},
    {
        RR_wreckedCardEnter, RR_stateNop, RR_introTick, RR_menuRender, RR_menuUpdate,
        RR_wreckedCardPost,
    },
    {RR_bustedEnter, RR_stateNop, RR_introTick, RR_menuRender, RR_menuUpdate, RR_bustedPost},
    {RR_bustedCardEnter, RR_stateNop, RR_introTick, RR_menuRender, RR_menuUpdate, RR_bustedCardPost},
    {RR_raceEndEnter, RR_stateNop, RR_introTick, RR_menuRender, RR_menuUpdate, RR_raceEndRender},
    {
        RR_qualifiedEnter, RR_qualifiedExit, RR_introTick, RR_menuRender, RR_menuUpdate,
        RR_qualifiedRender,
    },
    {RR_screenReset, RR_stateNop, RR_introTick, RR_menuRender, RR_menuUpdate, RR_gameOverPost},
    {RR_screenReset, RR_stateNop, RR_introTick, RR_menuRender, RR_menuUpdate, RR_levelWelcomePost},
    {RR_screenReset, RR_stateNop, RR_introTick, RR_menuRender, RR_menuUpdate, RR_codeRewardPost},
    {RR_screenReset, RR_stateNop, RR_stateNop, RR_stateNop, RR_stateNop, RR_stateTransitionPost},
};
static s32 s_state_after_transition = 0;
static s32 s_unblank_frames = 0;
static u16 s_transition_keep = 0;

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
    s_state_time_2 = 0.0f;
    g_state_frames = 0;
    g_state_run_time = 0.0f;
    g_state = new;
    g_average_fps = 20.0f;
    g_state_camera_setups[new]();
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
        s_state_time_2 += g_frame_dt;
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
