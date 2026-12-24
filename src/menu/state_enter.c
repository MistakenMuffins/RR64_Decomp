// State hooks: entering the title, the statistics and the menus; the menu's tick and render.
// (0x800721D0 - 0x8007279C)
#include "common.h"
#include "bike.h"
#include "event.h"
#include "font.h"
#include "menu.h"
#include "pad.h"
#include "race.h"
#include "state.h"
#include "text.h"

extern u16 g_intro_skip;
extern s32 g_title_frames;
extern s32 g_multi_players;
extern Vec3f g_camera_turn;
extern Vec3f g_camera_eye_dirs[];
extern Vec3f g_camera_look_dirs[];
extern f32 g_camera_yaw_per_lean;
extern f32 g_camera_pitch_per_slope;
extern f32 g_camera_back_normal[4];
extern f32 g_camera_back[4];
extern f32 g_camera_ahead_normal[4];
extern f32 g_camera_ahead[4];
extern Vec4f g_camera_eye_rots[];
extern Vec4f g_camera_look_rots[];
extern f32 g_camera_pitches[];
extern f32 g_camera_follow_rates[];
extern s32 g_view_racer[];        // racer shown in each view
extern s32 g_race_shown;
extern s32 D_800A74C0[4];
extern s32 D_800A74E0[4];
extern u16 g_pad_playing[4];
extern Racer g_racers[];

void RR_randSeed(u32 seed);
f32 RR_angleWrap(f32 a);
void RR_eulerToQuat(Vec3f *e, Vec4f *q);
void RR_quatSlerp(f32 t, Vec4f *a, Vec4f *b, Vec4f *out);
void RR_quatRotate(Vec4f *q, Vec3f *v, Vec3f *out);
void RR_frontendRender(void);
void RR_spriteRenderQueue(void);
void RR_stateRequest(s32 state);
void RR_musicShuffleOnce(void);

// A camera mode with its distances ahead and behind swinging, and the C buttons moving g_camera_turn. Nothing calls it.
void RR_cameraSwingUnused(s32 view) {
    Vec3f eye;
    Vec3f at;
    Vec3f eye_dir;
    Vec3f at_dir;
    Vec4f at_q;
    Vec4f eye_q;
    f32 *ahead;
    f32 *back;
    Bike *k = g_racers[g_view_racer[view]].bike;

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
    eye.y = -RR_angleWrap(k->terrain_pitch * g_camera_pitch_per_slope + g_camera_pitches[view]);
    at.y = RR_angleWrap(k->terrain_pitch * g_camera_pitch_per_slope);
    eye.z = RR_angleWrap(g_state_time + PI - k->body.euler.x * g_camera_yaw_per_lean);
    at.z = RR_angleWrap(g_state_time - k->body.euler.x * g_camera_yaw_per_lean);
    g_camera_ahead[view] = g_camera_ahead_normal[view] * (__sinf(g_state_time * 0.1f) * 0.5f + 1.0f);
    g_camera_back[view] = g_camera_back_normal[view] * (__cosf(g_state_time * 0.125f) * 0.5f + 1.0f);
    eye.x = 0.0f;
    at.x = 0.0f;
    RR_eulerToQuat(&eye, &eye_q);
    RR_quatSlerp(g_camera_follow_rates[view], &g_camera_eye_rots[view], &eye_q, &g_camera_eye_rots[view]);
    RR_eulerToQuat(&at, &at_q);
    RR_quatSlerp(g_camera_follow_rates[view], &g_camera_look_rots[view], &at_q, &g_camera_look_rots[view]);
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
    D_800A66B4 = -1;
    g_race_shown = -1;
    g_menu_up = 1;
}

void RR_multiSetupEnter(void) {
    s32 i;

    RR_screenReset();
    D_800A74C0[0] = -1;
    D_800A74C0[1] = -1;
    D_800A74C0[2] = -1;
    D_800A74C0[3] = -1;
    g_race_shown = -1;
    for (i = 0; i < 4; i++) {
        if (i < g_multi_players) {
            D_800A74E0[i] = 1;
            g_pad_playing[i] = 1;
        } else {
            D_800A74E0[i] = 0;
            g_pad_playing[i] = 0;
        }
    }
    g_menu_up = 1;
}

void RR_introTick(void) {
    if (g_intro_skip == 0) {
        g_time_events = RR_eventsRun(g_state_time, g_time_events);
    }
}

void RR_menuTick(void) {
    g_time_events = RR_eventsRun(g_state_time, g_time_events);
}

void RR_menuRender(void) {
    RR_frontendRender();
    RR_spriteRenderQueue();
    RR_boxQueueFlush();
    RR_fontLoadSmall();
    RR_textQueueDraw();
}

void RR_menuUpdate(void) {
}

void RR_titleRequest(void) {
    RR_stateRequest(GAME_STATE_TITLE);
}
