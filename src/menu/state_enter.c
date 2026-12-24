// State hooks: entering the title, the statistics and the menus; the menu's tick and render.
// (0x800721D0 - 0x8007279C)
#include "common.h"
#include "ultra.h"
#include "ai/route.h"
#include "audio/sound.h"
#include "core/pad.h"
#include "core/quat.h"
#include "core/state.h"
#include "core/state_hooks.h"
#include "core/util.h"
#include "core/vec.h"
#include "gfx/camera.h"
#include "gfx/sprite.h"
#include "menu/font.h"
#include "menu/menu.h"
#include "menu/shop_enter.h"
#include "menu/text.h"
#include "race/event.h"
#include "race/race_end.h"
#include "race/race_frame.h"
#include "race/race_load.h"
#include "race/race_setup.h"

// A camera mode with its distances ahead and behind swinging, and the C buttons moving g_camera_turn. Nothing calls it.
void RR_cameraSwingUnused(s32 view) {
    Vec3f eye;
    Vec3f at;
    Vec3f eye_dir;
    Vec3f at_dir;
    Vec4f look_rot;
    Vec4f eye_rot;
    f32 *ahead;
    f32 *back;
    Bike *bike = g_racers[g_view_racer[view]].bike;

    if (g_controller_buttons[0] & CONTROLLER_BUTTON_C_RIGHT) {
        g_camera_turn.z -= 0.036f;
    } else if (g_controller_buttons[0] & CONTROLLER_BUTTON_C_LEFT) {
        g_camera_turn.z += 0.036f;
    }
    if (g_controller_buttons[0] & CONTROLLER_BUTTON_C_UP) {
        g_camera_turn.y -= 0.036f;
    } else if (g_controller_buttons[0] & CONTROLLER_BUTTON_C_DOWN) {
        g_camera_turn.y += 0.036f;
    }
    ahead = &g_camera_ahead_normal[view];
    back = &g_camera_back_normal[view];
    *ahead = g_camera_ahead_normal[0];
    *back = g_camera_back_normal[0];
    g_camera_ahead[view] = g_camera_ahead_normal[view];
    g_camera_back[view] = g_camera_back_normal[view];
    g_camera_follow_rates[view] = 0.1f;
    eye_dir.x = 1.0f;
    eye_dir.y = 0.0f;
    eye_dir.z = 0.0f;
    at_dir.x = 1.0f;
    at_dir.y = 0.0f;
    at_dir.z = 0.0f;
    eye.y = -RR_angleWrap(bike->terrain_pitch * g_camera_pitch_per_slope + g_camera_pitches[view]);
    at.y = RR_angleWrap(bike->terrain_pitch * g_camera_pitch_per_slope);
    eye.z = RR_angleWrap(g_state_time + PI - bike->body.euler.x * g_camera_yaw_per_lean);
    at.z = RR_angleWrap(g_state_time - bike->body.euler.x * g_camera_yaw_per_lean);
    g_camera_ahead[view] = g_camera_ahead_normal[view] * (__sinf(g_state_time * 0.1f) * 0.5f + 1.0f);
    g_camera_back[view] = g_camera_back_normal[view] * (__cosf(g_state_time * 0.125f) * 0.5f + 1.0f);
    eye.x = 0.0f;
    at.x = 0.0f;
    RR_eulerToQuat(&eye, &eye_rot);
    RR_quatSlerp(g_camera_follow_rates[view], &g_camera_eye_rots[view], &eye_rot, &g_camera_eye_rots[view]);
    RR_eulerToQuat(&at, &look_rot);
    RR_quatSlerp(g_camera_follow_rates[view], &g_camera_look_rots[view], &look_rot, &g_camera_look_rots[view]);
    RR_quatRotate(&g_camera_eye_rots[view], &eye_dir, &g_camera_eye_dirs[view]);
    RR_quatRotate(&g_camera_look_rots[view], &at_dir, &g_camera_look_dirs[view]);
}

void RR_titleEnter(void) {
    RR_screenReset();
    g_race.route = NULL;
    RR_eventPoolReset();
    g_time_events = RR_eventListInit();
    g_title_frames = 0;
}

// The statistics after a race; smaller text for several players.
void RR_statsEnter(void) {
    RR_screenReset();
    RR_statLinesReset();
    if (g_state == GAME_STATE_MULTI_STATS) {
        g_stat_text_scale = 0.8f;
    } else {
        g_stat_text_scale = 0.9f;
    }
}

void RR_mainMenuEnter(void) {
    RR_screenReset();
    RR_randSeed(g_frame_count);
    RR_musicShuffleOnce();
    g_menu_up = 1;
}

void RR_raceSetupEnter(void) {
    RR_screenReset();
    g_shop_bike_shown = -1;
    g_race_shown = -1;
    g_menu_up = 1;
}

// Nothing calls it: g_state_table has RR_stateNop for GAME_STATE_MULTI_SETUP.
void RR_multiSetupEnter(void) {
    s32 i;

    RR_screenReset();
    g_multi_bikes_shown[0] = -1;
    g_multi_bikes_shown[1] = -1;
    g_multi_bikes_shown[2] = -1;
    g_multi_bikes_shown[3] = -1;
    g_race_shown = -1;
    for (i = 0; i < MAX_PLAYERS; i++) {
        if (i < g_multi_players) {
            g_multi_playing[i] = 1;
            g_pad_playing[i] = 1;
        } else {
            g_multi_playing[i] = 0;
            g_pad_playing[i] = 0;
        }
    }
    g_menu_up = 1;
}

// Runs the timed events, not while the Controller Pak menu is up at the start (g_intro_skip).
void RR_introTick(void) {
    if (g_intro_skip == 0) {
        g_time_events = RR_eventsRun(g_state_time, g_time_events);
    }
}

void RR_menuTick(void) {
    g_time_events = RR_eventsRun(g_state_time, g_time_events);
}

// A menu's frame: the screen's function queues, then all is drawn from back to front: pictures, boxes, text.
void RR_menuRender(void) {
    RR_frontendRender();
    RR_spriteRenderQueue();
    RR_boxQueueFlush();
    RR_fontLoadSmall();
    RR_textQueueDraw();
}

void RR_menuUpdate(void) {
}

// Nothing calls it.
void RR_titleRequest(void) {
    RR_stateRequest(GAME_STATE_TITLE);
}
