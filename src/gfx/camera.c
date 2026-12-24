// The race cameras, one per view, and the instances placed relative to them (0x8005C010 - 0x8005F414).
#include "common.h"
#include "ultra.h"
#include "core/atan.h"
#include "core/game.h"
#include "core/game_thread.h"
#include "core/pad.h"
#include "core/quat.h"
#include "core/state.h"
#include "core/util.h"
#include "core/vec.h"
#include "gfx/camera.h"
#include "gfx/inst.h"
#include "gfx/sprite.h"
#include "gfx/video.h"
#include "gfx/view.h"
#include "race/race_frame.h"
#include "race/race_load.h"
#include "world/decal.h"
#include "world/obj.h"
#include "world/spawn.h"
#include "world/world.h"

#define DEGREES_PER_RADIAN 57.2957802f

#define SKY_STRIP_COUNT 16              // pictures of the sky, all the way round
#define SKY_STRIP_WIDTH 80.0f           // as drawn on a screen 320 wide

// Squared distances in the scene (scaled by g_view_far_scales) up to which things are drawn: nearly 16384 squared.
#define SCENE_MAX_DIST_SQ 268400000.0f
#define SCENE_MAX_DIST_SQ_RACERS 268435008.0f

// Works out where the camera is and where it looks from the bike, as Euler angles: y pitch, z heading; x is not set.
typedef void (*CameraMode)(s32 view, Bike *bike, Vec3f *look_angles, Vec3f *eye_angles);

void RR_cameraSetupSingle(void);
void RR_cameraSetupPlayers(void);
void RR_cameraSetupClose(void);
void RR_cameraModeFollow(s32 view, Bike *bike, Vec3f *look_angles, Vec3f *eye_angles);
void RR_cameraModeAuto(s32 view, Bike *bike, Vec3f *look_angles, Vec3f *eye_angles);
void RR_cameraModeNearest(s32 view, Bike *bike, Vec3f *look_angles, Vec3f *eye_angles);
void RR_cameraModePoint(s32 view, Bike *bike, Vec3f *look_angles, Vec3f *eye_angles);
void RR_cameraModeOrbit(s32 view, Bike *bike, Vec3f *look_angles, Vec3f *eye_angles);
void RR_cameraModeOrbitSlow(s32 view, Bike *bike, Vec3f *look_angles, Vec3f *eye_angles);
void RR_cameraModeBikeToRider(s32 view, Bike *bike, Vec3f *look_angles, Vec3f *eye_angles);
void RR_cameraModeRiderToBike(s32 view, Bike *bike, Vec3f *look_angles, Vec3f *eye_angles);
void RR_cameraModeOrbitFast(s32 view, Bike *bike, Vec3f *look_angles, Vec3f *eye_angles);

// By view.
s32 g_camera_mode[MAX_PLAYERS] = {CAMERA_MODE_FOLLOW, CAMERA_MODE_FOLLOW, CAMERA_MODE_FOLLOW, CAMERA_MODE_FOLLOW};

Vec3f g_pack_center = {0.0f, 0.0f, 0.0f};       // middle of the racers
f32 g_pack_center_weight = 0.0f;                // weight of g_pack_center so far
s32 g_attract_camera = -1;                      // index in g_attract_camera_modes, -1: not the attract mode's cameras
s32 g_attract_camera_modes[2] = {CAMERA_MODE_AUTO, CAMERA_MODE_POINT};
static f32 s_camera_aspect = 1.4f;
static Vec3f s_world_up = {0.0f, 0.0f, 1.0f};
Vec3f g_scene_origin = {0.0f, 0.0f, 0.0f};      // origin the scene is drawn from: the middle of the camera's track cell
f32 g_draw_distance_min = 450.0f;
f32 g_draw_distance = 700.0f;

// Sets up the cameras when a state starts; by GAME_STATE_.
void (*g_state_camera_setups[GAME_STATE_COUNT])(void) = {
    NULL,                      // 0
    RR_cameraSetupClose,       // GAME_STATE_TITLE
    RR_cameraSetupSingle,      // 2
    RR_cameraSetupSingle,      // 3
    RR_cameraSetupSingle,      // 4
    RR_cameraSetupSingle,      // 5
    RR_cameraSetupSingle,      // 6
    RR_cameraSetupSingle,      // 7
    RR_cameraSetupClose,       // GAME_STATE_ATTRACT_LOAD
    RR_stateNop,               // GAME_STATE_ATTRACT_RACE
    RR_cameraSetupSingle,      // GAME_STATE_ATTRACT_COUNTDOWN
    RR_cameraSetupSingle,      // GAME_STATE_ATTRACT_FINISH
    RR_cameraSetupClose,       // 12
    RR_stateNop,               // 13
    RR_cameraSetupSingle,      // 14
    RR_cameraSetupSingle,      // 15
    RR_cameraSetupSingle,      // 16
    RR_cameraSetupClose,       // GAME_STATE_SINGLE_LOAD
    RR_stateNop,               // GAME_STATE_SINGLE_RACE
    RR_cameraSetupSingle,      // GAME_STATE_SINGLE_COUNTDOWN
    RR_cameraSetupSingle,      // GAME_STATE_SINGLE_FINISH
    RR_cameraSetupSingle,      // GAME_STATE_SINGLE_STATS
    RR_cameraSetupClose,       // GAME_STATE_LEVEL_LOAD
    RR_stateNop,               // GAME_STATE_LEVEL_RACE
    RR_cameraSetupSingle,      // GAME_STATE_LEVEL_COUNTDOWN
    RR_cameraSetupSingle,      // GAME_STATE_LEVEL_FINISH
    RR_cameraSetupSingle,      // GAME_STATE_LEVEL_STATS
    RR_cameraSetupClose,       // GAME_STATE_MULTI_LOAD
    RR_stateNop,               // GAME_STATE_MULTI_RACE
    RR_cameraSetupPlayers,     // GAME_STATE_MULTI_COUNTDOWN
    RR_cameraSetupPlayers,     // GAME_STATE_MULTI_FINISH
    RR_cameraSetupSingle,      // GAME_STATE_MULTI_STATS
    RR_cameraSetupClose,       // GAME_STATE_MAIN_MENU
    RR_cameraSetupClose,       // GAME_STATE_RACE_SETUP
    RR_cameraSetupClose,       // GAME_STATE_GAME_SELECT
    RR_cameraSetupClose,       // GAME_STATE_MULTI_SETUP
    RR_cameraSetupClose,       // 36
    RR_cameraSetupSingle,      // 37
    RR_cameraSetupSingle,      // 38
    RR_cameraSetupSingle,      // 39
    RR_cameraSetupClose,       // 40
    RR_cameraSetupClose,       // 41
    RR_cameraSetupClose,       // 42
    RR_cameraSetupClose,       // 43
    RR_cameraSetupClose,       // GAME_STATE_NAME_ENTRY
    RR_cameraSetupClose,       // GAME_STATE_GANG_SHOP
    RR_cameraSetupClose,       // GAME_STATE_BIKE_SHOP
    RR_cameraSetupClose,       // GAME_STATE_RACE_SELECT
    RR_cameraSetupClose,       // GAME_STATE_WRECKED_BILL
    RR_cameraSetupClose,       // GAME_STATE_WRECKED_CARD
    RR_cameraSetupClose,       // GAME_STATE_BUSTED_FINE
    RR_cameraSetupClose,       // GAME_STATE_BUSTED_CARD
    RR_cameraSetupClose,       // GAME_STATE_NOT_QUALIFIED
    RR_cameraSetupClose,       // GAME_STATE_QUALIFIED
    RR_cameraSetupClose,       // GAME_STATE_GAME_OVER
    RR_cameraSetupClose,       // GAME_STATE_LEVEL_WELCOME
    RR_cameraSetupClose,       // GAME_STATE_CODE_REWARD
    RR_cameraSetupClose,       // GAME_STATE_TRANSITION
};

static f32 s_camera_fov = 40.0f;                // degrees
static f32 s_camera_near = 3.0f;
static f32 s_camera_far = 700.0f;       // moves between g_draw_distance_min and g_draw_distance with the frame time
Vec3f g_camera_turn = {0.0f, 0.0f, 0.0f};       // extra angles for all views: y pitch, z yaw

// The chase camera, by view: directions from the bike to the eye, and looked in.
Vec3f g_camera_eye_dirs[MAX_PLAYERS] = {
    {-0.65f, 0.0f, 0.65f},
    {-0.65f, 0.0f, 0.65f},
    {-0.65f, 0.0f, 0.65f},
    {-0.65f, 0.0f, 0.65f},
};
Vec3f g_camera_look_dirs[MAX_PLAYERS] = {
    {1.0f, 0.0f, 0.0f},
    {1.0f, 0.0f, 0.0f},
    {1.0f, 0.0f, 0.0f},
    {1.0f, 0.0f, 0.0f},
};
f32 g_camera_yaw_per_lean = 0.2f;
f32 g_camera_pitch_per_slope = 0.15f;

// By view: how far behind the bike the eye is and how far ahead it looks: normally, and now.
f32 g_camera_back_normal[MAX_PLAYERS] = {9.0f, 9.0f, 9.0f, 9.0f};
f32 g_camera_back[MAX_PLAYERS] = {9.0f, 9.0f, 9.0f, 9.0f};
f32 g_camera_ahead_normal[MAX_PLAYERS] = {9.0f, 9.0f, 9.0f, 9.0f};
f32 g_camera_ahead[MAX_PLAYERS] = {9.0f, 9.0f, 9.0f, 9.0f};

// By view: the two directions as quaternions, smoothed.
Vec4f g_camera_eye_rots[MAX_PLAYERS] = {
    {0.0f, 0.616f, 0.16f, 0.595f},
    {0.0f, 0.616f, 0.16f, 0.595f},
    {0.0f, 0.616f, 0.16f, 0.595f},
    {0.0f, 0.616f, 0.16f, 0.595f},
};
Vec4f g_camera_look_rots[MAX_PLAYERS] = {
    {0.0f, 0.0f, 0.0f, 1.0f},
    {0.0f, 0.0f, 0.0f, 1.0f},
    {0.0f, 0.0f, 0.0f, 1.0f},
    {0.0f, 0.0f, 0.0f, 1.0f},
};

// By view: set with the C buttons.
static f32 s_camera_pitch_changes[MAX_PLAYERS] = {0.0f, 0.0f, 0.0f, 0.0f};      // pitch, from the normal one
f32 g_camera_pitches[MAX_PLAYERS] = {0.3f, 0.3f, 0.3f, 0.3f};                   // of the eye above the bike
static f32 s_camera_pitches_normal[MAX_PLAYERS] = {0.3f, 0.3f, 0.3f, 0.3f};
static f32 s_camera_zooms[MAX_PLAYERS] = {1.0f, 1.0f, 1.0f, 1.0f};              // 0.5 - 1.5
f32 g_camera_follow_rates[MAX_PLAYERS] = {0.1f, 0.1f, 0.1f, 0.1f};              // how fast it follows (0 - 1)
u16 g_camera_adjusted[MAX_PLAYERS] = {0, 0, 0, 0};        // being tilted in the pause menu, so it moves although paused

static CameraMode s_camera_modes[10] = {
    NULL,                       // CAMERA_MODE_NONE
    RR_cameraModeFollow,        // CAMERA_MODE_FOLLOW
    RR_cameraModeAuto,          // CAMERA_MODE_AUTO
    RR_cameraModeNearest,       // CAMERA_MODE_NEAREST
    RR_cameraModePoint,         // CAMERA_MODE_POINT
    RR_cameraModeOrbit,         // CAMERA_MODE_ORBIT
    RR_cameraModeOrbitSlow,     // CAMERA_MODE_ORBIT_SLOW
    RR_cameraModeBikeToRider,   // CAMERA_MODE_BIKE_TO_RIDER
    RR_cameraModeRiderToBike,   // CAMERA_MODE_RIDER_TO_BIKE
    RR_cameraModeOrbitFast,     // CAMERA_MODE_ORBIT_FAST
};

static f32 s_sky_y_per_pitch = 200.0f;
static f32 s_sky_y = 20.0f;
static f32 s_sky_z = 2799.0f;
static s32 s_unused_800A52A4 = 0;       // UNUSED: never read

// Keeping the eye above the ground, by view.
f32 g_camera_raise[MAX_PLAYERS] = {0.0f, 0.0f, 0.0f, 0.0f};             // raised to clear it
f32 g_camera_back_scales[MAX_PLAYERS] = {1.0f, 1.0f, 1.0f, 1.0f};       // pulled in to clear it (1: not)
static f32 s_camera_back_scale_min = 0.5f;
static f32 s_camera_pull_in_step = 0.02f;                               // half of it a time
static f32 s_camera_let_out_step = 0.01f;

// By racer: from the point looked at, scaled.
static Vec3f s_bike_scene_pos[MAX_RACERS];
static s32 s_unused_800D6928[6];        // UNUSED: never read
static Vec3f s_rider_scene_pos[MAX_RACERS];

static Vec3f s_camera_dir;              // at - eye
Vec3f g_camera_at;                      // looked at
static Vec3f s_camera_up_leaning;       // up, leaning a little with the bike
static Vec3f s_camera_up;
static Vec3f s_camera_eye;

// Puts back what the C buttons changed in a racer's view, when Z is pressed in the pause menu's camera page: no zoom,
// and the normal pitch of the eye above the bike. See ORIGINAL BUG below.
void RR_cameraResetZoom(s32 racer) {
    s32 view = g_racers[racer].view;
    f32 *zoom = &s_camera_zooms[view];
    f32 *pitch = &g_camera_pitches[view];

    *zoom = 1.0f;
    // ORIGINAL BUG: s_camera_pitch_changes is not put back. The eye goes back to its height, but the direction looked
    // in stays tilted until C up or down is pressed again, in later races too. s_camera_pitch_changes[view] = 0 is
    // missing.
    *pitch = s_camera_pitches_normal[view];
}

// Lets the players set their cameras in the pause menu. For each: C up and down tilt his camera by 0.04 radians a time
// (0.04 to 0.64), C left and right move it away and closer by a tenth (half to one and a half times the distance). A
// tilt is noted twice, as the pitch and as its difference from the normal one, and marks the camera so that it moves
// although the game is paused. Not while player 1 holds R.
void RR_cameraButtons(void) {
    s32 i;

    if (g_controller_buttons[0] & CONTROLLER_BUTTON_R) {
        return;
    }
    for (i = 0; i < MAX_PLAYERS; i++) {
        if (g_racers[i].active && g_racers[i].view >= 0) {
            if (g_menu_buttons[g_racers[i].port] & CONTROLLER_BUTTON_C_UP) {
                g_camera_pitches[g_racers[i].view] += 0.04f;
                if (g_camera_pitches[g_racers[i].view] > 0.64f) {
                    g_camera_pitches[g_racers[i].view] = 0.64f;
                }
                s_camera_pitch_changes[g_racers[i].view] =
                    g_camera_pitches[g_racers[i].view] - s_camera_pitches_normal[g_racers[i].view];
                g_camera_adjusted[g_racers[i].view] = 1;
            }
            if (g_menu_buttons[g_racers[i].port] & CONTROLLER_BUTTON_C_DOWN) {
                g_camera_pitches[g_racers[i].view] -= 0.04f;
                if (g_camera_pitches[g_racers[i].view] < 0.04f) {
                    g_camera_pitches[g_racers[i].view] = 0.04f;
                }
                s_camera_pitch_changes[g_racers[i].view] =
                    g_camera_pitches[g_racers[i].view] - s_camera_pitches_normal[g_racers[i].view];
                g_camera_adjusted[g_racers[i].view] = 1;
            }
            if (g_menu_buttons[g_racers[i].port] & CONTROLLER_BUTTON_C_LEFT) {
                s_camera_zooms[g_racers[i].view] += 0.1f;
                if (s_camera_zooms[g_racers[i].view] > 1.5f) {
                    s_camera_zooms[g_racers[i].view] = 1.5f;
                }
            }
            if (g_menu_buttons[g_racers[i].port] & CONTROLLER_BUTTON_C_RIGHT) {
                s_camera_zooms[g_racers[i].view] -= 0.1f;
                if (s_camera_zooms[g_racers[i].view] < 0.5f) {
                    s_camera_zooms[g_racers[i].view] = 0.5f;
                }
            }
        }
    }
}

// Camera set-up for one view, for most states of a race. All set-ups are in g_state_camera_setups and run when a state
// starts: they set the split of the screen, the field of view, the near and far distances and how far behind the bike
// the eye is and how far ahead it looks.
void RR_cameraSetupSingle(void) {
    RR_vec3Zero(&g_camera_turn);
    g_split_screen = SPLIT_SCREEN_1_VIEW;
    s_camera_fov = 40.0f;
    s_camera_near = 1.0f;
    s_camera_far = 700.0f;
    g_camera_ahead_normal[0] = 5.8f;
    g_camera_ahead[0] = 5.8f;
    g_camera_back_normal[0] = 6.2f;
    g_camera_back[0] = 6.2f;
}

// Camera set-up for the races of several players: a view for each, two or four on the screen, with the cameras closer
// to the bikes as the views are small. With one player the same as RR_cameraSetupSingle.
void RR_cameraSetupPlayers(void) {
    RR_vec3Zero(&g_camera_turn);
    s_camera_fov = 40.0f;
    s_camera_near = 1.0f;
    s_camera_far = 700.0f;
    if (g_player_count == 1) {
        RR_cameraSetupSingle();
    } else {
        g_camera_ahead_normal[0] = 4.0f;
        g_camera_ahead[0] = 4.0f;
        g_camera_back_normal[0] = 5.5f;
        g_camera_back[0] = 5.5f;
        g_camera_ahead_normal[1] = 4.0f;
        g_camera_ahead[1] = 4.0f;
        g_camera_back_normal[1] = 5.5f;
        g_camera_back[1] = 5.5f;
        g_camera_ahead_normal[2] = 4.0f;
        g_camera_ahead[2] = 4.0f;
        g_camera_back_normal[2] = 5.5f;
        g_camera_back[2] = 5.5f;
        g_camera_ahead_normal[3] = 4.0f;
        g_camera_ahead[3] = 4.0f;
        g_camera_back_normal[3] = 5.5f;
        g_camera_back[3] = 5.5f;
        if (g_player_count >= 3) {
            g_split_screen = SPLIT_SCREEN_4_VIEWS;
        } else {
            g_split_screen = SPLIT_SCREEN_2_VIEWS;
        }
    }
}

// Camera set-up for the menus and for loading: one view, close up (4.4 m behind and ahead).
void RR_cameraSetupClose(void) {
    RR_vec3Zero(&g_camera_turn);
    g_split_screen = SPLIT_SCREEN_1_VIEW;
    s_camera_fov = 40.0f;
    s_camera_near = 3.0f;
    s_camera_far = 700.0f;
    g_camera_ahead_normal[0] = 4.4f;
    g_camera_ahead[0] = 4.4f;
    g_camera_back_normal[0] = 4.4f;
    g_camera_back[0] = 4.4f;
}

// Camera modes (s_camera_modes): each works out two directions as angles, the one looked in and the one from the bike
// to the eye; RR_cameraUpdateDirs turns the camera towards them. The eye is always on the opposite side of the bike. In
// most modes both pitches follow the slope of the ground a little (g_camera_pitch_per_slope) and what the C buttons
// set.
// This one looks from the bike towards the nearest other racer.
void RR_cameraModeNearest(s32 view, Bike *bike, Vec3f *look_angles, Vec3f *eye_angles) {
    f32 dx = bike->racer->info->nearest->rider->body.pos.x - bike->wheel[WHEEL_REAR].pos.x;
    f32 dy = bike->racer->info->nearest->rider->body.pos.y - bike->wheel[WHEEL_REAR].pos.y;

    look_angles->y = RR_angleWrap(bike->terrain_pitch * g_camera_pitch_per_slope + s_camera_pitch_changes[view]);
    eye_angles->y = -RR_angleWrap(bike->terrain_pitch * g_camera_pitch_per_slope + g_camera_pitches[view]);
    look_angles->z = RR_angleWrap(RR_atan2Fast(dy, dx));
    eye_angles->z = RR_angleWrap(look_angles->z + PI);
}

// Camera mode: looks from the bike towards the middle of the racers (g_pack_center). Pitches as in
// RR_cameraModeNearest.
void RR_cameraModePoint(s32 view, Bike *bike, Vec3f *look_angles, Vec3f *eye_angles) {
    f32 dx = g_pack_center.x - bike->wheel[WHEEL_REAR].pos.x;
    f32 dy = g_pack_center.y - bike->wheel[WHEEL_REAR].pos.y;

    look_angles->y = RR_angleWrap(bike->terrain_pitch * g_camera_pitch_per_slope + s_camera_pitch_changes[view]);
    eye_angles->y = -RR_angleWrap(bike->terrain_pitch * g_camera_pitch_per_slope + g_camera_pitches[view]);
    look_angles->z = RR_angleWrap(RR_atan2Fast(dy, dx));
    eye_angles->z = RR_angleWrap(look_angles->z + PI);
}

// Camera mode after the finish: goes round the bike at 0.3 radians a second, now closer and now farther away. The
// distances behind and ahead swing by half with a cosine and a sine of the state's time, plus 4 m. Pitches as in
// RR_cameraModeNearest.
void RR_cameraModeOrbit(s32 view, Bike *bike, Vec3f *look_angles, Vec3f *eye_angles) {
    {
        f32 *now = g_camera_ahead;
        f32 *dist_now = &now[view];
        f32 *dist_normal = &g_camera_ahead_normal[view];

        *dist_now = *dist_normal * (__sinf(g_state_time * 0.05f) * 0.5f + 1.0f);
        now[view] += 4.0f;
    }
    {
        f32 *now = g_camera_back;
        f32 *dist_now = &now[view];
        f32 *dist_normal = &g_camera_back_normal[view];

        *dist_now = *dist_normal * (__cosf(g_state_time * 0.08f) * 0.5f + 1.0f);
        now[view] += 4.0f;
    }
    look_angles->y = RR_angleWrap(bike->terrain_pitch * g_camera_pitch_per_slope + s_camera_pitch_changes[view]);
    eye_angles->y = -RR_angleWrap(bike->terrain_pitch * g_camera_pitch_per_slope + g_camera_pitches[view]);
    look_angles->z = RR_angleWrap(g_state_time * 0.3f);
    eye_angles->z = RR_angleWrap(look_angles->z + PI);
}

// Camera mode, one of those for a fall: goes round the bike at 0.25 radians a second, a little slower than
// RR_cameraModeOrbit, and always looks level. The distances swing in the same way, a little less but from farther away.
// UNUSED: bike (never read).
void RR_cameraModeOrbitSlow(s32 view, Bike *bike, Vec3f *look_angles, Vec3f *eye_angles) {
    {
        f32 *now = g_camera_ahead;
        f32 *dist_now = &now[view];
        f32 *dist_normal = &g_camera_ahead_normal[view];

        *dist_now = *dist_normal * (__sinf(g_state_time * 0.045f) * 0.45f + 1.25f);
        now[view] += 4.0f;
    }
    {
        f32 *now = g_camera_back;
        f32 *dist_now = &now[view];
        f32 *dist_normal = &g_camera_back_normal[view];

        *dist_now = *dist_normal * (__cosf(g_state_time * 0.0685f) * 0.45f + 1.25f);
        now[view] += 4.0f;
    }
    look_angles->y = 0.0f;
    eye_angles->y = -RR_angleWrap(g_camera_pitches[view]);
    look_angles->z = RR_angleWrap(g_state_time * 0.25f);
    eye_angles->z = RR_angleWrap(look_angles->z + PI);
}

// Camera mode for a racer who is out of the race: RR_cameraModeOrbitSlow at 0.55 radians a second. RR_cameraUpdate puts
// it round the first racer who is still racing or has finished.
// UNUSED: bike (never read).
void RR_cameraModeOrbitFast(s32 view, Bike *bike, Vec3f *look_angles, Vec3f *eye_angles) {
    {
        f32 *now = g_camera_ahead;
        f32 *dist_now = &now[view];
        f32 *dist_normal = &g_camera_ahead_normal[view];

        *dist_now = *dist_normal * (__sinf(g_state_time * 0.045f) * 0.45f + 1.25f);
        now[view] += 4.0f;
    }
    {
        f32 *now = g_camera_back;
        f32 *dist_now = &now[view];
        f32 *dist_normal = &g_camera_back_normal[view];

        *dist_now = *dist_normal * (__cosf(g_state_time * 0.0685f) * 0.45f + 1.25f);
        now[view] += 4.0f;
    }
    look_angles->y = 0.0f;
    eye_angles->y = -RR_angleWrap(g_camera_pitches[view]);
    look_angles->z = RR_angleWrap(g_state_time * 0.55f);
    eye_angles->z = RR_angleWrap(look_angles->z + PI);
}

// Camera mode, the normal one: looks where the bike is going, or below 5 m/s where it points, turned a little with its
// lean (g_camera_yaw_per_lean). Pitches as in RR_cameraModeNearest.
void RR_cameraModeFollow(s32 view, Bike *bike, Vec3f *look_angles, Vec3f *eye_angles) {
    eye_angles->y = -RR_angleWrap(bike->terrain_pitch * g_camera_pitch_per_slope + g_camera_pitches[view]);
    look_angles->y = RR_angleWrap(bike->terrain_pitch * g_camera_pitch_per_slope + s_camera_pitch_changes[view]);
    if (bike->body.speed > 5.0f) {
        look_angles->z = RR_angleWrap(RR_atan2Fast(bike->body.vel.y, bike->body.vel.x) -
                                      bike->body.euler.x * g_camera_yaw_per_lean);
    } else {
        look_angles->z = RR_angleWrap(bike->body.euler.z - bike->body.euler.x * g_camera_yaw_per_lean);
    }
    eye_angles->z = RR_angleWrap(look_angles->z + PI);
}

// Camera mode for a fall: looks from the bike to the rider who fell off. Pitches as in RR_cameraModeNearest.
void RR_cameraModeBikeToRider(s32 view, Bike *bike, Vec3f *look_angles, Vec3f *eye_angles) {
    look_angles->z = RR_angleWrap(RR_atan2Fast(bike->rider->body.pos.y - bike->wheel[WHEEL_REAR].pos.y,
                                               bike->rider->body.pos.x - bike->wheel[WHEEL_REAR].pos.x));
    eye_angles->z = RR_angleWrap(look_angles->z + PI);
    look_angles->y = RR_angleWrap(bike->terrain_pitch * g_camera_pitch_per_slope + s_camera_pitch_changes[view]);
    eye_angles->y = -RR_angleWrap(bike->terrain_pitch * g_camera_pitch_per_slope + g_camera_pitches[view]);
}

// Camera mode for a fall: looks from the rider who fell off to his bike. RR_cameraUpdate then looks at the rider
// instead of the bike. Pitches as in RR_cameraModeNearest.
void RR_cameraModeRiderToBike(s32 view, Bike *bike, Vec3f *look_angles, Vec3f *eye_angles) {
    look_angles->z = RR_angleWrap(RR_atan2Fast(bike->wheel[WHEEL_REAR].pos.y - bike->rider->body.pos.y,
                                               bike->wheel[WHEEL_REAR].pos.x - bike->rider->body.pos.x));
    eye_angles->z = RR_angleWrap(look_angles->z + PI);
    look_angles->y = RR_angleWrap(bike->terrain_pitch * g_camera_pitch_per_slope + s_camera_pitch_changes[view]);
    eye_angles->y = -RR_angleWrap(bike->terrain_pitch * g_camera_pitch_per_slope + g_camera_pitches[view]);
}

// Camera mode for the attract mode: looks towards the nearest racer while he is less than 60 m ahead or behind, else
// ahead as RR_cameraModeFollow. Follows only a quarter as fast as the others, so that it swings over gently.
void RR_cameraModeAuto(s32 view, Bike *bike, Vec3f *look_angles, Vec3f *eye_angles) {
    g_camera_follow_rates[view] = 0.025f;
    if (fabsf(bike->racer->info->nearest_gap) < 60.0f) {
        RR_cameraModeNearest(view, bike, look_angles, eye_angles);
    } else {
        RR_cameraModeFollow(view, bike, look_angles, eye_angles);
    }
}

// Turns the directions of a view's camera a little towards those of its mode, first thing in a frame. Takes the
// distances of view 0 for all views, asks the mode for its angles, turns them into rotations and goes a part of the way
// (g_camera_follow_rates, a tenth) from the old ones with a slerp; g_camera_eye_dirs and g_camera_look_dirs are the
// results. Not in the pause menu, unless the camera is being tilted there.
void RR_cameraUpdateDirs(s32 view) {
    Vec3f eye_angles;
    Vec3f look_angles;
    Vec3f eye_forward;
    Vec3f look_forward;
    Vec4f look_rot;
    Vec4f eye_rot;
    f32 *ahead_normal = &g_camera_ahead_normal[view];
    f32 *back_normal = &g_camera_back_normal[view];
    Bike *bike;

    *ahead_normal = g_camera_ahead_normal[0];
    *back_normal = g_camera_back_normal[0];
    g_screen_mode = g_resolution;
    bike = g_racers[g_view_racer[view]].bike;
    if (bike->tumbling == 0) {
        g_camera_ahead[view] = g_camera_ahead_normal[view];
        g_camera_back[view] = g_camera_back_normal[view];
    }
    g_camera_follow_rates[view] = 0.1f;
    eye_forward.x = 1.0f;
    eye_forward.y = 0.0f;
    eye_forward.z = 0.0f;
    look_forward.x = 1.0f;
    look_forward.y = 0.0f;
    look_forward.z = 0.0f;
    if (g_paused == 0 || g_camera_adjusted[view]) {
        s_camera_modes[g_camera_mode[view]](view, bike, &look_angles, &eye_angles);
        eye_angles.x = 0.0f;
        look_angles.x = 0.0f;
        RR_eulerToQuat(&eye_angles, &eye_rot);
        RR_quatSlerp(g_camera_follow_rates[view], &g_camera_eye_rots[view], &eye_rot, &g_camera_eye_rots[view]);
        RR_eulerToQuat(&look_angles, &look_rot);
        RR_quatSlerp(g_camera_follow_rates[view], &g_camera_look_rots[view], &look_rot, &g_camera_look_rots[view]);
        RR_quatRotate(&g_camera_eye_rots[view], &eye_forward, &g_camera_eye_dirs[view]);
        RR_quatRotate(&g_camera_look_rots[view], &look_forward, &g_camera_look_dirs[view]);
    }
}

// Returns which of the 16 sky strips is in a direction (heading in radians); *frac is how far into it that is, 0 to
// SKY_STRIP_WIDTH.
s32 RR_skyStep(f32 heading, s32 *frac) {
    s32 strip;

    heading = (-heading * DEGREES_PER_RADIAN + 180.0f) * 0.0444444455f;    // 16 / 360
    strip = heading;
    heading -= strip;
    heading *= SKY_STRIP_WIDTH;
    *frac = heading;
    strip %= SKY_STRIP_COUNT;
    if (strip < 0) {
        strip += SKY_STRIP_COUNT;
    }
    return strip;
}

// Draws a strip at px, py (px for a screen 320 wide), h times as high as its picture, in part arg of the screen.
#define DRAW_SKY(i, px, py, pz, h, arg)                                                                       \
    RR_spriteDraw(g_ui_sprites, (i) + UI_SPRITE_SKY_FIRST, ((px) - frac) * sx, py, pz, 0, 0, sx * 2.0f,       \
                  h, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_FARTHEST | SPRITE_FLAG_DEPTH, arg)

// Draws the sky of a view behind everything: five strips of the panorama side by side, as sprites, from the one left of
// the direction looked in on. They move sideways with the heading and up and down with the sine of the camera's pitch.
// With several views they are half as high. Not without the expansion pak. See ORIGINAL BUG twice below.
void RR_skyDraw(s32 view) {
    Vec3f dir;
    s32 frac;
    f32 sx;
    f32 sy;
    f32 len;
    f32 yaw;
    f32 pitch;
    f32 y;
    s32 strip;
    s32 left;
    s32 right3;
    s32 right1;
    s32 right2;

    if (g_low_memory == 0) {
        s_sky_z = 0.0f;
        sx = g_screen_width / 320.0f;
        sy = g_screen_height / 240.0f;
        RR_vec3Sub(&s_camera_eye, &g_camera_at, &dir);
        // ORIGINAL BUG (likely): the length of the whole direction, not of its part along the ground, so the pitch
        // comes out too small when the camera looks steeply up or down and the sky moves a little too little. The
        // distance in x and y was probably meant.
        len = RR_vec3Normalize(&dir);
        yaw = RR_angleWrap(RR_atan2Fast(g_camera_at.y - s_camera_eye.y, g_camera_at.x - s_camera_eye.x));
        pitch = RR_angleWrap(RR_atan2Fast(s_camera_eye.z - g_camera_at.z, len));
        strip = RR_skyStep(yaw, &frac);
        left = (strip + SKY_STRIP_COUNT - 1) % SKY_STRIP_COUNT;
        right3 = (strip + 3) % SKY_STRIP_COUNT;
        right1 = (strip + 1) % SKY_STRIP_COUNT;
        right2 = (strip + 2) % SKY_STRIP_COUNT;
        y = s_sky_y - s_sky_y_per_pitch * __sinf(pitch);
        if (g_split_screen == SPLIT_SCREEN_1_VIEW) {
            DRAW_SKY(strip, 120.0f, y * sy, s_sky_z, sy * 2.0f, SCREEN_PART_ALL);
            DRAW_SKY(left, 40.0f, y * sy, s_sky_z, sy * 2.0f, SCREEN_PART_ALL);
            DRAW_SKY(right3, 360.0f, y * sy, s_sky_z, sy * 2.0f, SCREEN_PART_ALL);
            DRAW_SKY(right1, 200.0f, y * sy, s_sky_z, sy * 2.0f, SCREEN_PART_ALL);
            DRAW_SKY(right2, 280.0f, y * sy, s_sky_z, sy * 2.0f, SCREEN_PART_ALL);
        } else {
            y *= 0.5f;
            if (view == 0) {
                DRAW_SKY(strip, 120.0f, y * sy, s_sky_z * 0.666f, sy, SCREEN_PART_TOP);
                DRAW_SKY(left, 40.0f, y * sy, s_sky_z * 0.666f, sy, SCREEN_PART_TOP);
                DRAW_SKY(right3, 360.0f, y * sy, s_sky_z * 0.666f, sy, SCREEN_PART_TOP);
                DRAW_SKY(right1, 200.0f, y * sy, s_sky_z * 0.666f, sy, SCREEN_PART_TOP);
                DRAW_SKY(right2, 280.0f, y * sy, s_sky_z * 0.666f, sy, SCREEN_PART_TOP);
            } else {
                // ORIGINAL BUG: with four views, 1 to 3 all come here. The top right one gets no sky of its own but the
                // right half of view 0's, and the bottom half gets three skies over each other, as wide as the screen.
                // Each view's quarter of the screen (SCREEN_PART_TOP_LEFT and so on) was needed.
                DRAW_SKY(strip, 120.0f, (y + 120.0f) * sy, s_sky_z * 0.666f, sy, SCREEN_PART_BOTTOM);
                DRAW_SKY(left, 40.0f, (y + 120.0f) * sy, s_sky_z * 0.666f, sy, SCREEN_PART_BOTTOM);
                DRAW_SKY(right3, 360.0f, (y + 120.0f) * sy, s_sky_z * 0.666f, sy, SCREEN_PART_BOTTOM);
                DRAW_SKY(right1, 200.0f, (y + 120.0f) * sy, s_sky_z * 0.666f, sy, SCREEN_PART_BOTTOM);
                DRAW_SKY(right2, 280.0f, (y + 120.0f) * sy, s_sky_z * 0.666f, sy, SCREEN_PART_BOTTOM);
            }
        }
    }
}

// Puts the eye behind the point looked at, along the view's direction.
#define PLACE_EYE()                                                                 \
    s_camera_eye.x = g_camera_at.x + eye_dir.x * g_camera_back_scales[view] * dist; \
    s_camera_eye.y = g_camera_at.y + eye_dir.y * g_camera_back_scales[view] * dist; \
    s_camera_eye.z = g_camera_at.z + eye_dir.z * g_camera_back_scales[view] * dist
// Moves the eye closer to the point looked at.
#define PULL_IN()                                               \
    g_camera_back_scales[view] -= s_camera_pull_in_step * 0.5f; \
    if (g_camera_back_scales[view] < s_camera_back_scale_min) { \
        g_camera_back_scales[view] = s_camera_back_scale_min;   \
    }

// Works out where the camera of a view is, sets the view up for it and draws the sky; also gives the bikes and riders
// their distances and places relative to it. Called for each view, after RR_cameraUpdateDirs.
// In order: the bike to show; the far distance, 5 m less each frame that took over 35 ms, else 5 m more; field of view
// and aspect ratio; the eye behind the bike along the eye's direction; keeping the eye above the ground, by raising it
// smoothly or pulling it in; the point looked at, ahead of the bike; the up vector, which leans a tenth as much as the
// bike; the bikes and riders. RR_worldSetOrigin then makes all of it count from the middle of the camera's track cell.
// See ORIGINAL BUG twice below.
void RR_cameraUpdate(s32 view) {
    Vec4f turn_rot;
    Obj probe;
    Vec3f turn;
    Vec3f eye_dir;
    Vec3f look_dir;
    Vec3f axis = {0.0f, 1.0f, 0.0f};
    Racer *racers = g_racers;
    f32 zoom = s_camera_zooms[view];
    Bike *bike;
    Rider *rider;
    Inst *inst;
    Inst *rider_inst;
    f32 aspect;
    f32 dist;
    f32 ground;
    f32 scale;
    s32 id;
    s32 racer;

    if (g_camera_mode[view] == CAMERA_MODE_ORBIT_FAST) {
        id = 0;
        for (racer = 0; racer < g_racer_count; racer++) {
            if (racers[racer].info->racing || racers[racer].info->finished) {
                id = racer;
                break;
            }
        }
        bike = racers[id].bike;
    } else {
        bike = racers[g_view_racer[view]].bike;
    }
    // See less far when the frames take too long (over 35 ms), farther again when they don't.
    s_camera_far = RR_clampF(s_camera_far, g_draw_distance_min, g_draw_distance);
    if (g_frame_time > 350.0f) {
        if (s_camera_far > g_draw_distance_min) {
            s_camera_far -= 5.0f;
        }
    } else {
        if (s_camera_far < g_draw_distance) {
            s_camera_far += 5.0f;
        }
    }
    // The view.
    RR_viewUseCamera(view);
    RR_viewSetFov(s_camera_fov);
    if (g_split_screen == SPLIT_SCREEN_1_VIEW) {
        RR_viewSetFar(s_camera_far);
    } else if (g_split_screen != SPLIT_SCREEN_4_VIEWS) {
        RR_viewSetFar(s_camera_far * 0.666f);
    } else {
        RR_viewSetFar(s_camera_far * 0.5f);
    }
    RR_viewSetNear(s_camera_near);
    aspect = s_camera_aspect * g_view_rows[g_view_layout] / g_view_cols[g_view_layout];
    if (g_screen_full_height == 0) {
        aspect *= 240.0f / g_screen_height;
    }
    RR_viewSetAspect(aspect);
    // The directions, turned by g_camera_turn.
    RR_vec3Copy(&g_camera_turn, &turn);
    turn.y = 0.0f;
    RR_eulerToQuat(&turn, &turn_rot);
    RR_quatRotate(&turn_rot, &g_camera_eye_dirs[view], &eye_dir);
    RR_quatRotate(&turn_rot, &g_camera_look_dirs[view], &look_dir);
    RR_vec3Sub(&look_dir, &eye_dir, &s_camera_dir);
    RR_vec3Cross(&s_world_up, &s_camera_dir, &axis);
    // ORIGINAL BUG: axis should be a unit vector and isn't, so the result would not be a pure rotation. No effect:
    // g_camera_turn is always 0, as only RR_cameraSwingUnused changes it. RR_vec3Normalize(&axis) is missing.
    RR_quatFromAxisAngle(&axis, g_camera_turn.y, &turn_rot);
    RR_quatRotate(&turn_rot, &eye_dir, &eye_dir);
    RR_quatRotate(&turn_rot, &look_dir, &look_dir);
    // The point looked at is the bike for now, and the eye behind it.
    if (bike->tumbling && g_camera_mode[view] == CAMERA_MODE_RIDER_TO_BIKE) {
        g_camera_at.x = bike->rider->body.pos.x;
        g_camera_at.y = bike->rider->body.pos.y;
        g_camera_at.z = bike->rider->body.pos.z;
    } else {
        g_camera_at.x = bike->draw_pos.x;
        g_camera_at.y = bike->draw_pos.y;
        g_camera_at.z = bike->draw_pos.z;
    }
    dist = g_camera_back[view] * zoom;
    if (dist > 9.0f) {
        dist = 9.0f;
    }
    PLACE_EYE();

    // Keep the eye above the ground: raise it, or pull it in when that isn't enough (more than 8 below), and let it out
    // again when there is room. probe is in the track's units, 4 to one of the camera's.
    RR_objInit(&probe);
    probe.x = s_camera_eye.x * 4.0f;
    probe.y = s_camera_eye.y * 4.0f;
    probe.z = s_camera_eye.z * 4.0f;
    if (RR_objUpdateGround(&probe)) {
        ground = probe.z * 0.25f;
        if (s_camera_eye.z < ground) {
            if (s_camera_eye.z + 8.0f < ground) {
                PULL_IN();
                PLACE_EYE();
                RR_objInit(&probe);
                probe.x = s_camera_eye.x * 4.0f;
                probe.y = s_camera_eye.y * 4.0f;
                probe.z = s_camera_eye.z * 4.0f + 4.0f;
                if (RR_objUpdateGround(&probe)) {
                    ground = probe.z * 0.25f;
                }
                if (s_camera_eye.z + 8.0f < ground) {
                    PULL_IN();
                    PLACE_EYE();
                } else if (s_camera_eye.z < ground) {
                    g_camera_raise[view] = (ground + 0.25f - s_camera_eye.z) * 0.25f + g_camera_raise[view] * 0.75f;
                } else {
                    g_camera_raise[view] *= 0.75f;
                }
            } else {
                g_camera_raise[view] = (ground + 0.25f - s_camera_eye.z) * 0.25f + g_camera_raise[view] * 0.75f;
            }
        } else if (g_camera_back_scales[view] < 1.0f) {
            g_camera_back_scales[view] += s_camera_let_out_step;
            if (g_camera_back_scales[view] > 1.0f) {
                g_camera_back_scales[view] = 1.0f;
            }
            PLACE_EYE();
            RR_objInit(&probe);
            probe.x = s_camera_eye.x * 4.0f;
            probe.y = s_camera_eye.y * 4.0f;
            probe.z = (s_camera_eye.z + 1.0f) * 4.0f;
            if (RR_objUpdateGround(&probe)) {
                ground = probe.z * 0.25f;
            } else {
                ground = FLT_MAX;           // there is none
            }
            if (s_camera_eye.z + 8.0f < ground) {
                g_camera_back_scales[view] -= s_camera_let_out_step;
                PLACE_EYE();
                // ORIGINAL BUG (likely): the same is added again below, where all cases meet. The eye is twice as far
                // up as it should be for a frame, whenever there is no room to let it out again. This line was probably
                // not meant to be here.
                s_camera_eye.z += g_camera_raise[view];
            } else if (s_camera_eye.z < ground) {
                g_camera_raise[view] = (ground + 0.25f - s_camera_eye.z) * 0.25f + g_camera_raise[view] * 0.75;
            } else {
                g_camera_raise[view] *= 0.75f;
            }
        } else {
            g_camera_raise[view] *= 0.75f;
        }
    } else {
        PULL_IN();
        PLACE_EYE();
        RR_objInit(&probe);
        probe.x = s_camera_eye.x * 4.0f;
        probe.y = s_camera_eye.y * 4.0f;
        probe.z = s_camera_eye.z * 4.0f;
        if (RR_objUpdateGround(&probe)) {
            ground = probe.z * 0.25f;
        } else {
            ground = FLT_MAX;
        }
        if (s_camera_eye.z + 8.0f < ground) {
            PULL_IN();
            PLACE_EYE();
        } else if (s_camera_eye.z < ground) {
            g_camera_raise[view] = (ground + 0.25f - s_camera_eye.z) * 0.25f + g_camera_raise[view] * 0.75f;
        } else {
            g_camera_raise[view] *= 0.75f;
        }
    }

    // Look ahead of the bike, less far the more the eye was raised.
    s_camera_eye.z += g_camera_raise[view];
    g_camera_at.x += look_dir.x * RR_maxF(1.0f, g_camera_ahead[view] - g_camera_raise[view]) * zoom;
    g_camera_at.y += look_dir.y * RR_maxF(1.0f, g_camera_ahead[view] - g_camera_raise[view]) * zoom;
    g_camera_at.z += look_dir.z * RR_maxF(1.0f, g_camera_ahead[view] - g_camera_raise[view]) * zoom;
    s_camera_up.x = s_world_up.x;
    s_camera_up.y = s_world_up.y;
    s_camera_up.z = s_world_up.z;
    RR_vec3Sub(&g_camera_at, &s_camera_eye, &s_camera_dir);
    if (bike->tumbling == 0) {
        RR_vec3RotateAxis(&s_camera_up, &s_camera_up_leaning, &s_camera_dir, bike->body.euler.x * 0.1f);
    } else {
        RR_vec3Copy(&s_camera_up, &s_camera_up_leaning);
    }
    // Every bike and rider: the distance from the eye picks the level of detail, the place in the scene is scaled.
    for (inst = g_bike_insts; inst != NULL; inst = inst->next) {
        if (!(inst->model->flags & NODE_FLAG_HIDDEN)) {
            bike = inst->owner.bike;
            id = bike->racer->id;
            rider = bike->racer->rider;
            rider_inst = rider->inst;
            RR_vec3Sub(&bike->wheel[WHEEL_REAR].pos, &s_camera_eye, &s_bike_scene_pos[id]);
            inst->lod_dist[g_view_current] = RR_vec3LengthSq(&s_bike_scene_pos[id]);
            RR_vec3Sub(&rider->body.pos, &s_camera_eye, &s_rider_scene_pos[id]);
            rider_inst->lod_dist[g_view_current] = RR_vec3LengthSq(&s_rider_scene_pos[id]);
            RR_instUpdateLod(inst);
            RR_instUpdateLod(rider_inst);
            scale = g_view_far_scales[((N64Entity *)inst->model->data)->basis];
            RR_vec3Sub(&bike->draw_rear_pos, &g_camera_at, &s_bike_scene_pos[id]);
            RR_vec3Sub(&rider->draw_pos, &g_camera_at, &s_rider_scene_pos[id]);
            RR_vec3Scale(&s_bike_scene_pos[id], &s_bike_scene_pos[id], scale);
            RR_vec3Scale(&s_rider_scene_pos[id], &s_rider_scene_pos[id], 100.0f);
        }
    }
    RR_worldSetOrigin(&s_camera_eye, &g_camera_at, &g_scene_origin);
    RR_viewCameraSet(&s_camera_eye, &g_camera_at, &s_camera_up_leaning, g_view_current);
    RR_skyDraw(view);
}

// Puts the camera of the current view at eye, looking at at: notes the three vectors, makes them count from the middle
// of the camera's track cell and passes them to the view.
// UNUSED: nothing calls it.
void RR_cameraSet(Vec3f *eye, Vec3f *at, Vec3f *up) {
    RR_vec3Copy(eye, &s_camera_eye);
    RR_vec3Copy(at, &g_camera_at);
    RR_vec3Copy(up, &s_camera_up);
    RR_vec3Sub(&g_camera_at, &s_camera_eye, &s_camera_dir);
    RR_worldSetOrigin(&s_camera_eye, &g_camera_at, &g_scene_origin);
    RR_viewCameraSet(&s_camera_eye, &g_camera_at, &s_camera_up, g_view_current);
}

// Where a bike's shadow is: pos is on the ground under the rear wheel, from the scene's origin; rot is the bike's
// heading with the slope and bank of the ground.
void RR_bikeScenePlace(Bike *bike, Vec4f *rot, Vec3f *pos) {
    Vec3f euler;

    RR_vec3Copy(&bike->wheel[WHEEL_REAR].pos, pos);
    RR_vec3Sub(pos, &g_scene_origin, pos);
    pos->z = bike->rear_ground_z;
    euler.z = bike->body.euler.z;
    euler.y = bike->terrain_pitch;
    euler.x = bike->bank_angle;
    RR_eulerToQuat(&euler, rot);
}

// Where a rider's shadow is: pos is under him, from the scene's origin, at the height of the ground under the bike's
// rear wheel, or under himself when he has fallen off (the track's units are 4 to a metre).
// ORIGINAL BUG (likely): rot is never set, unlike in RR_bikeScenePlace. The rider's shadow always lies the way its
// model does, however he is turned and on slopes too. A rotation like the bike's was probably meant.
// UNUSED: rot (never read or set).
void RR_riderScenePlace(Rider *rider, Vec4f *rot, Vec3f *pos) {
    Bike *bike = rider->bike;

    RR_vec3Copy(&rider->body.pos, pos);
    RR_vec3Sub(pos, &g_scene_origin, pos);
    if (rider->on_bike) {
        pos->z = bike->rear_ground_z;
    } else {
        pos->z = rider->obj[0].z * 0.25f;
    }
}

// Places the bikes shown and their shadows in the scene. RR_cameraUpdate has worked out the places; this copies them
// and the rotations to the models. A shadow goes on the ground, a little above it. Bikes of racers who are not in the
// race, and those too far away in the scale of their model, are hidden.
void RR_bikesToScene(void) {
    Inst *inst;
    Bike *bike;
    Node *shadow;
    s32 id;
    u16 flags;

    inst = g_bike_insts;
    while (inst != NULL) {
        flags = inst->model->flags;
        if (!(flags & NODE_FLAG_HIDDEN)) {
            bike = inst->owner.bike;
            id = bike->racer->id;
            if (g_racers[id].active
                && g_view_far_scales[((N64Entity *)inst->model->data)->basis]
                    * g_view_far_scales[((N64Entity *)inst->model->data)->basis]
                    * inst->lod_dist[g_view_camera] < SCENE_MAX_DIST_SQ_RACERS) {
                inst->model->flags = flags & ~NODE_FLAG_HIDDEN;
                RR_vec4Copy(&bike->body.quat, &inst->model->xform->rot);
                RR_vec3Copy(&s_bike_scene_pos[id], &inst->model->xform->pos);
                shadow = g_bike_shadows[id];
                RR_bikeScenePlace(bike, &shadow->xform->rot, &shadow->xform->pos);
                RR_vec3Sub(&shadow->xform->pos, &g_camera_at, &shadow->xform->pos);
                RR_vec3Scale(&shadow->xform->pos, &shadow->xform->pos, g_view_far_scales[VIEW_BASIS_NEAR]);
                shadow->xform->pos.z += 10.0f;
                if (shadow->xform->pos.z < -32000.0f) {
                    shadow->xform->pos.z = 0.0f;
                }
            } else {
                inst->model->flags = flags | NODE_FLAG_HIDDEN;
            }
        }
        inst = inst->next;
    }
}

// Places the riders shown and their shadows in the scene, as RR_bikesToScene does the bikes; a weapon goes to the same
// place as its rider, and weapon_posed says so.
void RR_ridersToScene(void) {
    Inst *inst;
    Rider *rider;
    Node *shadow;
    s32 id;
    u16 flags;

    inst = g_rider_insts;
    while (inst != NULL) {
        flags = inst->model->flags;
        if (!(flags & NODE_FLAG_HIDDEN)) {
            rider = inst->owner.rider;
            id = rider->racer->id;
            if (g_racers[id].active
                && g_view_far_scales[((N64Entity *)inst->model->data)->basis]
                    * g_view_far_scales[((N64Entity *)inst->model->data)->basis]
                    * inst->lod_dist[g_view_camera] < SCENE_MAX_DIST_SQ_RACERS) {
                inst->model->flags = flags & ~NODE_FLAG_HIDDEN;
                RR_vec4Copy(&rider->body.quat, &inst->model->xform->rot);
                RR_vec3Copy(&s_rider_scene_pos[id], &inst->model->xform->pos);
                shadow = g_rider_shadows[id];
                RR_riderScenePlace(rider, &shadow->xform->rot, &shadow->xform->pos);
                // ORIGINAL BUG (likely): copies the rotation to itself. No effect. See RR_riderScenePlace.
                RR_vec4Copy(&shadow->xform->rot, &shadow->xform->rot);
                RR_vec3Sub(&shadow->xform->pos, &g_camera_at, &shadow->xform->pos);
                RR_vec3Scale(&shadow->xform->pos, &shadow->xform->pos, g_view_far_scales[VIEW_BASIS_NEAR]);
                shadow->xform->pos.z += 10.0f;
                if (shadow->xform->pos.z < -32000.0f) {
                    shadow->xform->pos.z = 0.0f;
                }
                if (rider->weapon_node != NULL) {
                    rider->weapon_posed = 1;
                    RR_vec3Copy(&inst->model->xform->pos, &rider->weapon_node->xform->pos);
                    RR_vec4Copy(&inst->model->xform->rot, &rider->weapon_node->xform->rot);
                }
            } else {
                inst->model->flags = flags | NODE_FLAG_HIDDEN;
            }
        }
        inst = inst->next;
    }
}

// Places the pedestrians and other props that can still be hit: the better model in the near scale up to 30 m from the
// point looked at, the simple one in the far scale up to 750 m. All others are hidden. Sets lod_dist to fixed values
// that only say which of the three it is.
void RR_propsToScene(void) {
    Inst *inst;
    Prop *prop;

    for (inst = g_prop_insts; inst != NULL; inst = inst->next) {
        prop = inst->owner.prop;
        if (prop->can_be_hit) {
            inst->model = inst->lods[0];
            RR_vec4Copy(&prop->body.quat, &inst->model->xform->rot);
            RR_vec3Sub(&prop->body.pos, &g_camera_at, &inst->model->xform->pos);
            RR_vec3Sub(&inst->model->xform->pos, &g_scene_origin, &inst->model->xform->pos);
            RR_vec3Scale(&inst->model->xform->pos, &inst->model->xform->pos, 100.0f);
            if (RR_vec3LengthSq(&inst->model->xform->pos) < 9000000.0f) {
                inst->lod_dist[g_view_camera] = 0.0f;
                inst->model->flags &= ~NODE_FLAG_HIDDEN;
                inst->lod = 0;
            } else {
                inst->lod_dist[g_view_camera] = 9000000.0f;
                inst->lod = 1;
                inst->model = inst->lods[1];
                RR_vec4Copy(&prop->body.quat, &inst->model->xform->rot);
                RR_vec3Sub(&prop->body.pos, &g_camera_at, &inst->model->xform->pos);
                RR_vec3Sub(&inst->model->xform->pos, &g_scene_origin, &inst->model->xform->pos);
                RR_vec3Scale(&inst->model->xform->pos, &inst->model->xform->pos, 10.0f);
                if (RR_vec3LengthSq(&inst->model->xform->pos) < 56250000.0f) {
                    inst->model->flags &= ~NODE_FLAG_HIDDEN;
                } else {
                    inst->lod_dist[g_view_camera] = 900000000.0f;
                    inst->model->flags |= NODE_FLAG_HIDDEN;
                }
            }
        } else {
            inst->model->flags |= NODE_FLAG_HIDDEN;
        }
    }
}

// Places the vehicles that are driving: copies the rotation and puts the model at its place from the point looked at,
// times 10 (the far scale). Hides those that are too far away for the matrices (about 1600 m) or not driving.
void RR_trafficToScene(void) {
    Inst *inst;
    Traffic *traffic;

    for (inst = g_traffic_insts; inst != NULL; inst = inst->next) {
        traffic = inst->owner.traffic;
        if (traffic->is_driving) {
            inst->lod = 0;
            RR_vec4Copy(&traffic->body.quat, &inst->model->xform->rot);
            RR_vec3Sub(&traffic->body.pos, &g_camera_at, &inst->model->xform->pos);
            RR_vec3Sub(&inst->model->xform->pos, &g_scene_origin, &inst->model->xform->pos);
            RR_vec3Scale(&inst->model->xform->pos, &inst->model->xform->pos, 10.0f);
            if (RR_vec3LengthSq(&inst->model->xform->pos) < SCENE_MAX_DIST_SQ) {
                inst->model->flags &= ~NODE_FLAG_HIDDEN;
            } else {
                inst->model->flags |= NODE_FLAG_HIDDEN;
            }
        } else {
            inst->model->flags |= NODE_FLAG_HIDDEN;
        }
    }
}

// Places the objects of the race that stand still, like signs and pickups, whose owners are Links, as RR_trafficToScene
// does the vehicles. Hides those that are too far away.
void RR_linksToScene(void) {
    Inst *inst;
    Link *link;

    for (inst = g_object_insts; inst != NULL; inst = inst->next) {
        link = inst->owner.link;
        RR_vec4Copy(&link->rot, &inst->model->xform->rot);
        RR_vec3Sub(&link->pos, &g_camera_at, &inst->model->xform->pos);
        RR_vec3Sub(&inst->model->xform->pos, &g_scene_origin, &inst->model->xform->pos);
        RR_vec3Scale(&inst->model->xform->pos, &inst->model->xform->pos, 10.0f);
        if (RR_vec3LengthSq(&inst->model->xform->pos) < SCENE_MAX_DIST_SQ) {
            inst->model->flags &= ~NODE_FLAG_HIDDEN;
        } else {
            inst->model->flags |= NODE_FLAG_HIDDEN;
        }
    }
}

// Places a model at pos, turned by rot, for scenery without an instance of its own: from the point looked at, in the
// scale of basis. Hides it when it is too far away.
void RR_nodeToScene(Node *node, Vec3f *pos, Vec4f *rot, s32 basis) {
    RR_vec4Copy(rot, &node->xform->rot);
    RR_vec3Sub(pos, &g_camera_at, &node->xform->pos);
    RR_vec3Sub(&node->xform->pos, &g_scene_origin, &node->xform->pos);
    RR_vec3Scale(&node->xform->pos, &node->xform->pos, g_view_far_scales[basis]);
    if (RR_vec3LengthSq(&node->xform->pos) < SCENE_MAX_DIST_SQ) {
        node->flags &= ~NODE_FLAG_HIDDEN;
    } else {
        node->flags |= NODE_FLAG_HIDDEN;
    }
}

// Places a model at pos, turned towards the camera, for flat scenery like trees. As RR_nodeToScene, but its rotation
// comes from the direction to the eye, seen from above.
// UNUSED: rot (never read).
void RR_nodeToSceneFacing(Node *node, Vec3f *pos, Vec4f *rot, s32 basis) {
    RR_vec3Sub(pos, &g_scene_origin, &node->xform->pos);
    RR_quatFromDir2(s_camera_eye.x - node->xform->pos.x, s_camera_eye.y - node->xform->pos.y, &node->xform->rot);
    RR_vec3Sub(&node->xform->pos, &g_camera_at, &node->xform->pos);
    RR_vec3Scale(&node->xform->pos, &node->xform->pos, g_view_far_scales[basis]);
    if (RR_vec3LengthSq(&node->xform->pos) < SCENE_MAX_DIST_SQ) {
        node->flags &= ~NODE_FLAG_HIDDEN;
    } else {
        node->flags |= NODE_FLAG_HIDDEN;
    }
}

// Track position to scene position, for sprites: out is pos from the point looked at, in the far scale (times 10).
// Returns 0 when it is too far away to draw.
s32 RR_posToScene(Vec3f *pos, Vec3f *out) {
    RR_vec3Sub(pos, &g_camera_at, out);
    RR_vec3Sub(out, &g_scene_origin, out);
    RR_vec3Scale(out, out, g_view_far_scales[VIEW_BASIS_FAR]);
    return RR_vec3LengthSq(out) < SCENE_MAX_DIST_SQ;
}

// Places everything for the current view, once its camera is set: builds the view's bases, then the bikes, riders,
// props, vehicles and placed objects.
void RR_instancesToScene(void) {
    RR_viewBasisFromCamera(g_view_current);
    RR_bikesToScene();
    RR_ridersToScene();
    RR_propsToScene();
    RR_trafficToScene();
    RR_linksToScene();
}

// Goes back to the normal camera in the view of every racer who has one, and ends the attract mode's cameras.
void RR_cameraResetModes(void) {
    s32 i;

    for (i = 0; i < g_racer_count; i++) {
        if (g_racers[i].view >= 0) {
            g_attract_camera = -1;
            g_camera_mode[g_racers[i].view] = CAMERA_MODE_FOLLOW;
        }
    }
}
