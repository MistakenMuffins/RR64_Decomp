// The race cameras, one per view, and the instances placed relative to them (0x8005C010 - 0x8005F414).
#include "common.h"
#include "bike.h"
#include "pad.h"
#include "race.h"
#include "road.h"
#include "link.h"
#include "model.h"
#include "sprite.h"
#include "state.h"
#include "view.h"
#include "world.h"

f32 RR_vec3LengthSq(Vec3f *v);
void RR_vec3RotateAxis(Vec3f *v, Vec3f *out, Vec3f *axis, f32 angle);
void RR_vec4Copy(Vec4f *src, Vec4f *dst);
void RR_quatRotate(Vec4f *q, Vec3f *v, Vec3f *out);
void RR_quatSlerp(f32 t, Vec4f *a, Vec4f *b, Vec4f *out);
void RR_quatFromAxisAngle(Vec3f *axis, f32 angle, Vec4f *q);
void RR_quatFromDir2(f32 x, f32 y, Vec4f *q);
void RR_eulerToQuat(Vec3f *e, Vec4f *q);
f32 RR_angleWrap(f32 a);
f32 RR_atan2Fast(f32 y, f32 x);
f32 RR_clampF(f32 x, f32 lo, f32 hi);
f32 RR_maxF(f32 a, f32 b);
void RR_objInit(Obj *o);
void RR_instUpdateLod(Inst *p);
void RR_viewUseCamera(s32 i);
void RR_viewSetFov(f32 fov);
void RR_viewSetNear(f32 near);
void RR_viewSetFar(f32 far);
void RR_viewSetAspect(f32 aspect);
void RR_viewCameraSet(Vec3f *eye, Vec3f *at, Vec3f *up, s32 i);
void RR_viewBasisFromCamera(s32 i);
void RR_spriteDraw(SpriteBank *bank, u16 id, f32 x, f32 y, f32 z, s16 arg5, s16 arg6, f32 arg7,
                   f32 arg8, f32 arg9, f32 arg10, f32 arg11, f32 arg12, f32 arg13, f32 arg14,
                   f32 arg15, u16 arg16, u16 arg17);

extern u16 g_low_memory;
extern s32 g_screen_width;
extern s32 g_screen_height;
extern s32 g_view_layout;
extern s32 g_view_current;
extern s32 g_view_cols[3];
extern s32 g_view_rows[3];
extern f32 g_view_far_scales[];
extern SpriteBank *g_ui_sprites;
extern u16 g_screen_full_height;
extern s32 g_screen_mode;
extern u32 g_resolution;
extern u16 g_paused;
extern f32 g_frame_time;
extern s32 g_view_racer[];        // racer shown in each view
extern Racer g_racers[];
extern Node *g_bike_shadows[];
extern Node *g_rider_shadows[];

typedef void (*CameraMode)(s32 view, Bike *k, Vec3f *at, Vec3f *eye);

extern s32 g_split_screen;          // view layout (SPLIT_SCREEN_...)
extern s32 g_camera_mode[];        // camera mode per view (index in s_camera_modes)
extern Vec3f g_pack_center;
extern s32 g_attract_camera;
extern f32 s_camera_aspect;
extern Vec3f s_world_up;
extern Vec3f g_scene_origin;        // origin the scene is drawn from
extern f32 g_draw_distance_min;
extern f32 g_draw_distance;
extern f32 s_camera_fov;
extern f32 s_camera_near;
extern f32 s_camera_far;
extern Vec3f g_camera_turn;
extern Vec3f g_camera_eye_dirs[];      // per view: direction to the eye
extern Vec3f g_camera_look_dirs[];      // per view: direction looked in
extern f32 g_camera_yaw_per_lean;
extern f32 g_camera_pitch_per_slope;
extern f32 g_camera_back_normal[4];       // distance behind: normal
extern f32 g_camera_back[4];       // and now
extern f32 g_camera_ahead_normal[4];       // how far ahead of the bike the camera looks: normal
extern f32 g_camera_ahead[4];       // and now
extern Vec4f g_camera_eye_rots[];
extern Vec4f g_camera_look_rots[];
extern f32 s_camera_pitch_changes[];        // pitch, from the normal one
extern f32 g_camera_pitches[];
extern f32 s_camera_pitches_normal[];
extern f32 s_camera_zooms[];
extern f32 g_camera_follow_rates[];        // how fast the camera follows (0 - 1)
extern u16 g_camera_adjusted[];
extern CameraMode s_camera_modes[];
extern f32 s_sky_y_per_pitch;
extern f32 s_sky_y;
extern f32 s_sky_z;
extern f32 g_camera_raise[4];       // per view: raised to clear the ground
extern f32 g_camera_back_scales[4];       // per view: pulled in to clear the ground (1: not)
extern f32 s_camera_back_scale_min;
extern f32 s_camera_pull_in_step;
extern f32 s_camera_let_out_step;
extern Vec3f s_bike_scene_pos[];
extern Vec3f s_rider_scene_pos[];
extern Vec3f s_camera_dir;        // at - eye
extern Vec3f g_camera_at;        // looked at
extern Vec3f s_camera_up_leaning;
extern Vec3f s_camera_up;
extern Vec3f s_camera_eye;

void RR_cameraResetZoom(s32 i) {
    s32 view = g_racers[i].view;
    f32 *zoom = &s_camera_zooms[view];
    f32 *pitch = &g_camera_pitches[view];

    *zoom = 1.0f;
    *pitch = s_camera_pitches_normal[view];
}

void RR_cameraButtons(void) {
    s32 i;

    if (g_controller_buttons[0] & CONTROLLER_BUTTON_R) {
        return;
    }
    for (i = 0; i < 4; i++) {
        if (g_racers[i].active && g_racers[i].view >= 0) {
            if (g_menu_buttons[g_racers[i].port] & CONTROLLER_BUTTON_C_UP) {
                g_camera_pitches[g_racers[i].view] += 0.04f;
                if (g_camera_pitches[g_racers[i].view] > 0.64f) {
                    g_camera_pitches[g_racers[i].view] = 0.64f;
                }
                s_camera_pitch_changes[g_racers[i].view] = g_camera_pitches[g_racers[i].view] - s_camera_pitches_normal[g_racers[i].view];
                g_camera_adjusted[g_racers[i].view] = 1;
            }
            if (g_menu_buttons[g_racers[i].port] & CONTROLLER_BUTTON_C_DOWN) {
                g_camera_pitches[g_racers[i].view] -= 0.04f;
                if (g_camera_pitches[g_racers[i].view] < 0.04f) {
                    g_camera_pitches[g_racers[i].view] = 0.04f;
                }
                s_camera_pitch_changes[g_racers[i].view] = g_camera_pitches[g_racers[i].view] - s_camera_pitches_normal[g_racers[i].view];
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

void RR_cameraModeNearest(s32 view, Bike *k, Vec3f *at, Vec3f *eye) {
    f32 dx = k->racer->info->nearest->rider->body.pos.x - k->wheel[WHEEL_REAR].pos.x;
    f32 dy = k->racer->info->nearest->rider->body.pos.y - k->wheel[WHEEL_REAR].pos.y;

    at->y = RR_angleWrap(k->terrain_pitch * g_camera_pitch_per_slope + s_camera_pitch_changes[view]);
    eye->y = -RR_angleWrap(k->terrain_pitch * g_camera_pitch_per_slope + g_camera_pitches[view]);
    at->z = RR_angleWrap(RR_atan2Fast(dy, dx));
    eye->z = RR_angleWrap(at->z + PI);
}

void RR_cameraModePoint(s32 view, Bike *k, Vec3f *at, Vec3f *eye) {
    f32 dx = g_pack_center.x - k->wheel[WHEEL_REAR].pos.x;
    f32 dy = g_pack_center.y - k->wheel[WHEEL_REAR].pos.y;

    at->y = RR_angleWrap(k->terrain_pitch * g_camera_pitch_per_slope + s_camera_pitch_changes[view]);
    eye->y = -RR_angleWrap(k->terrain_pitch * g_camera_pitch_per_slope + g_camera_pitches[view]);
    at->z = RR_angleWrap(RR_atan2Fast(dy, dx));
    eye->z = RR_angleWrap(at->z + PI);
}

void RR_cameraModeOrbit(s32 view, Bike *k, Vec3f *at, Vec3f *eye) {
    {
        f32 *now = g_camera_ahead;
        f32 *a = &now[view];
        f32 *b = &g_camera_ahead_normal[view];

        *a = *b * (__sinf(g_state_time * 0.05f) * 0.5f + 1.0f);
        now[view] += 4.0f;
    }
    {
        f32 *now = g_camera_back;
        f32 *a = &now[view];
        f32 *b = &g_camera_back_normal[view];

        *a = *b * (__cosf(g_state_time * 0.08f) * 0.5f + 1.0f);
        now[view] += 4.0f;
    }
    at->y = RR_angleWrap(k->terrain_pitch * g_camera_pitch_per_slope + s_camera_pitch_changes[view]);
    eye->y = -RR_angleWrap(k->terrain_pitch * g_camera_pitch_per_slope + g_camera_pitches[view]);
    at->z = RR_angleWrap(g_state_time * 0.3f);
    eye->z = RR_angleWrap(at->z + PI);
}

void RR_cameraModeOrbitSlow(s32 view, Bike *k, Vec3f *at, Vec3f *eye) {
    {
        f32 *now = g_camera_ahead;
        f32 *a = &now[view];
        f32 *b = &g_camera_ahead_normal[view];

        *a = *b * (__sinf(g_state_time * 0.045f) * 0.45f + 1.25f);
        now[view] += 4.0f;
    }
    {
        f32 *now = g_camera_back;
        f32 *a = &now[view];
        f32 *b = &g_camera_back_normal[view];

        *a = *b * (__cosf(g_state_time * 0.0685f) * 0.45f + 1.25f);
        now[view] += 4.0f;
    }
    at->y = 0.0f;
    eye->y = -RR_angleWrap(g_camera_pitches[view]);
    at->z = RR_angleWrap(g_state_time * 0.25f);
    eye->z = RR_angleWrap(at->z + PI);
}

void RR_cameraModeOrbitFast(s32 view, Bike *k, Vec3f *at, Vec3f *eye) {
    {
        f32 *now = g_camera_ahead;
        f32 *a = &now[view];
        f32 *b = &g_camera_ahead_normal[view];

        *a = *b * (__sinf(g_state_time * 0.045f) * 0.45f + 1.25f);
        now[view] += 4.0f;
    }
    {
        f32 *now = g_camera_back;
        f32 *a = &now[view];
        f32 *b = &g_camera_back_normal[view];

        *a = *b * (__cosf(g_state_time * 0.0685f) * 0.45f + 1.25f);
        now[view] += 4.0f;
    }
    at->y = 0.0f;
    eye->y = -RR_angleWrap(g_camera_pitches[view]);
    at->z = RR_angleWrap(g_state_time * 0.55f);
    eye->z = RR_angleWrap(at->z + PI);
}

void RR_cameraModeFollow(s32 view, Bike *k, Vec3f *at, Vec3f *eye) {
    eye->y = -RR_angleWrap(k->terrain_pitch * g_camera_pitch_per_slope + g_camera_pitches[view]);
    at->y = RR_angleWrap(k->terrain_pitch * g_camera_pitch_per_slope + s_camera_pitch_changes[view]);
    if (k->body.speed > 5.0f) {
        at->z = RR_angleWrap(RR_atan2Fast(k->body.vel.y, k->body.vel.x) - k->body.euler.x * g_camera_yaw_per_lean);
    } else {
        at->z = RR_angleWrap(k->body.euler.z - k->body.euler.x * g_camera_yaw_per_lean);
    }
    eye->z = RR_angleWrap(at->z + PI);
}

void RR_cameraModeBikeToRider(s32 view, Bike *k, Vec3f *at, Vec3f *eye) {
    at->z = RR_angleWrap(RR_atan2Fast(k->rider->body.pos.y - k->wheel[WHEEL_REAR].pos.y,
                                      k->rider->body.pos.x - k->wheel[WHEEL_REAR].pos.x));
    eye->z = RR_angleWrap(at->z + PI);
    at->y = RR_angleWrap(k->terrain_pitch * g_camera_pitch_per_slope + s_camera_pitch_changes[view]);
    eye->y = -RR_angleWrap(k->terrain_pitch * g_camera_pitch_per_slope + g_camera_pitches[view]);
}

void RR_cameraModeRiderToBike(s32 view, Bike *k, Vec3f *at, Vec3f *eye) {
    at->z = RR_angleWrap(RR_atan2Fast(k->wheel[WHEEL_REAR].pos.y - k->rider->body.pos.y,
                                      k->wheel[WHEEL_REAR].pos.x - k->rider->body.pos.x));
    eye->z = RR_angleWrap(at->z + PI);
    at->y = RR_angleWrap(k->terrain_pitch * g_camera_pitch_per_slope + s_camera_pitch_changes[view]);
    eye->y = -RR_angleWrap(k->terrain_pitch * g_camera_pitch_per_slope + g_camera_pitches[view]);
}

void RR_cameraModeAuto(s32 view, Bike *k, Vec3f *at, Vec3f *eye) {
    g_camera_follow_rates[view] = 0.025f;
    if (fabsf(k->racer->info->nearest_gap) < 60.0f) {
        RR_cameraModeNearest(view, k, at, eye);
    } else {
        RR_cameraModeFollow(view, k, at, eye);
    }
}

void RR_cameraUpdateDirs(s32 view) {
    Vec3f eye;
    Vec3f at;
    Vec3f eye_dir;
    Vec3f at_dir;
    Vec4f at_q;
    Vec4f eye_q;
    f32 *ahead = &g_camera_ahead_normal[view];
    f32 *back = &g_camera_back_normal[view];
    Bike *k;

    *ahead = g_camera_ahead_normal[0];
    *back = g_camera_back_normal[0];
    g_screen_mode = g_resolution;
    k = g_racers[g_view_racer[view]].bike;
    if (k->tumbling == 0) {
        g_camera_ahead[view] = g_camera_ahead_normal[view];
        g_camera_back[view] = g_camera_back_normal[view];
    }
    g_camera_follow_rates[view] = 0.1f;
    eye_dir.x = 1.0f;
    eye_dir.y = 0.0f;
    eye_dir.z = 0.0f;
    at_dir.x = 1.0f;
    at_dir.y = 0.0f;
    at_dir.z = 0.0f;
    if (g_paused == 0 || g_camera_adjusted[view]) {
        s_camera_modes[g_camera_mode[view]](view, k, &at, &eye);
        eye.x = 0.0f;
        at.x = 0.0f;
        RR_eulerToQuat(&eye, &eye_q);
        RR_quatSlerp(g_camera_follow_rates[view], &g_camera_eye_rots[view], &eye_q, &g_camera_eye_rots[view]);
        RR_eulerToQuat(&at, &at_q);
        RR_quatSlerp(g_camera_follow_rates[view], &g_camera_look_rots[view], &at_q, &g_camera_look_rots[view]);
        RR_quatRotate(&g_camera_eye_rots[view], &eye_dir, &g_camera_eye_dirs[view]);
        RR_quatRotate(&g_camera_look_rots[view], &at_dir, &g_camera_look_dirs[view]);
    }
}

// Splits a heading into one of the 16 sky strips and how far past it (0 - 80) it is.
s32 RR_skyStep(f32 a, s32 *frac) {
    s32 n;

    a = (-a * 57.2957802f + 180.0f) * 0.0444444455f;
    n = a;
    a -= n;
    a *= 80.0f;
    *frac = a;
    n %= 16;
    if (n < 0) {
        n += 16;
    }
    return n;
}

#define DRAW_SKY(i, px, py, pz, h, arg)                                                   \
    RR_spriteDraw(g_ui_sprites, (i) + UI_SPRITE_SKY_FIRST, ((px) - frac) * sx, py, pz, 0, 0, sx * 2.0f, \
                  h, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_FARTHEST | SPRITE_FLAG_DEPTH, arg)

// Draws the sky panorama of a view.
void RR_skyDraw(s32 view) {
    Vec3f d;
    s32 frac;
    f32 sx;
    f32 sy;
    f32 len;
    f32 yaw;
    f32 pitch;
    f32 y;
    s32 n;
    s32 left;
    s32 right3;
    s32 right1;
    s32 right2;

    if (g_low_memory == 0) {
        s_sky_z = 0.0f;
        sx = g_screen_width / 320.0f;
        sy = g_screen_height / 240.0f;
        RR_vec3Sub(&s_camera_eye, &g_camera_at, &d);
        len = RR_vec3Normalize(&d);
        yaw = RR_angleWrap(RR_atan2Fast(g_camera_at.y - s_camera_eye.y, g_camera_at.x - s_camera_eye.x));
        pitch = RR_angleWrap(RR_atan2Fast(s_camera_eye.z - g_camera_at.z, len));
        n = RR_skyStep(yaw, &frac);
        left = (n + 15) % 16;
        right3 = (n + 3) % 16;
        right1 = (n + 1) % 16;
        right2 = (n + 2) % 16;
        y = s_sky_y - s_sky_y_per_pitch * __sinf(pitch);
        if (g_split_screen == SPLIT_SCREEN_1_VIEW) {
            DRAW_SKY(n, 120.0f, y * sy, s_sky_z, sy * 2.0f, SCREEN_PART_ALL);
            DRAW_SKY(left, 40.0f, y * sy, s_sky_z, sy * 2.0f, SCREEN_PART_ALL);
            DRAW_SKY(right3, 360.0f, y * sy, s_sky_z, sy * 2.0f, SCREEN_PART_ALL);
            DRAW_SKY(right1, 200.0f, y * sy, s_sky_z, sy * 2.0f, SCREEN_PART_ALL);
            DRAW_SKY(right2, 280.0f, y * sy, s_sky_z, sy * 2.0f, SCREEN_PART_ALL);
        } else {
            y *= 0.5f;
            if (view == 0) {
                DRAW_SKY(n, 120.0f, y * sy, s_sky_z * 0.666f, sy, SCREEN_PART_TOP);
                DRAW_SKY(left, 40.0f, y * sy, s_sky_z * 0.666f, sy, SCREEN_PART_TOP);
                DRAW_SKY(right3, 360.0f, y * sy, s_sky_z * 0.666f, sy, SCREEN_PART_TOP);
                DRAW_SKY(right1, 200.0f, y * sy, s_sky_z * 0.666f, sy, SCREEN_PART_TOP);
                DRAW_SKY(right2, 280.0f, y * sy, s_sky_z * 0.666f, sy, SCREEN_PART_TOP);
            } else {
                DRAW_SKY(n, 120.0f, (y + 120.0f) * sy, s_sky_z * 0.666f, sy, SCREEN_PART_BOTTOM);
                DRAW_SKY(left, 40.0f, (y + 120.0f) * sy, s_sky_z * 0.666f, sy, SCREEN_PART_BOTTOM);
                DRAW_SKY(right3, 360.0f, (y + 120.0f) * sy, s_sky_z * 0.666f, sy, SCREEN_PART_BOTTOM);
                DRAW_SKY(right1, 200.0f, (y + 120.0f) * sy, s_sky_z * 0.666f, sy, SCREEN_PART_BOTTOM);
                DRAW_SKY(right2, 280.0f, (y + 120.0f) * sy, s_sky_z * 0.666f, sy, SCREEN_PART_BOTTOM);
            }
        }
    }
}

// Puts the eye behind the point looked at, along the view's direction.
#define PLACE_EYE()                                                      \
    s_camera_eye.x = g_camera_at.x + eye.x * g_camera_back_scales[view] * dist; \
    s_camera_eye.y = g_camera_at.y + eye.y * g_camera_back_scales[view] * dist; \
    s_camera_eye.z = g_camera_at.z + eye.z * g_camera_back_scales[view] * dist
#define PULL_IN()                                                        \
    g_camera_back_scales[view] -= s_camera_pull_in_step * 0.5f;          \
    if (g_camera_back_scales[view] < s_camera_back_scale_min) {          \
        g_camera_back_scales[view] = s_camera_back_scale_min;            \
    }

void RR_cameraUpdate(s32 view) {
    Vec4f q;
    Obj o;
    Vec3f rot;
    Vec3f eye;
    Vec3f at;
    Vec3f axis = {0.0f, 1.0f, 0.0f};
    Racer *racers = g_racers;
    f32 zoom = s_camera_zooms[view];
    Bike *k;
    Rider *r;
    Inst *p;
    Inst *ri;
    f32 aspect;
    f32 dist;
    f32 ground;
    f32 s;
    s32 i;
    s32 n;

    if (g_camera_mode[view] == CAMERA_MODE_ORBIT_FAST) {
        i = 0;
        for (n = 0; n < g_racer_count; n++) {
            if (racers[n].info->racing || racers[n].info->finished) {
                i = n;
                break;
            }
        }
        k = racers[i].bike;
    } else {
        k = racers[g_view_racer[view]].bike;
    }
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
    RR_vec3Copy(&g_camera_turn, &rot);
    rot.y = 0.0f;
    RR_eulerToQuat(&rot, &q);
    RR_quatRotate(&q, &g_camera_eye_dirs[view], &eye);
    RR_quatRotate(&q, &g_camera_look_dirs[view], &at);
    RR_vec3Sub(&at, &eye, &s_camera_dir);
    RR_vec3Cross(&s_world_up, &s_camera_dir, &axis);
    RR_quatFromAxisAngle(&axis, g_camera_turn.y, &q);
    RR_quatRotate(&q, &eye, &eye);
    RR_quatRotate(&q, &at, &at);
    if (k->tumbling && g_camera_mode[view] == CAMERA_MODE_RIDER_TO_BIKE) {
        g_camera_at.x = k->rider->body.pos.x;
        g_camera_at.y = k->rider->body.pos.y;
        g_camera_at.z = k->rider->body.pos.z;
    } else {
        g_camera_at.x = k->draw_pos.x;
        g_camera_at.y = k->draw_pos.y;
        g_camera_at.z = k->draw_pos.z;
    }
    dist = g_camera_back[view] * zoom;
    if (dist > 9.0f) {
        dist = 9.0f;
    }
    PLACE_EYE();
    RR_objInit(&o);
    o.x = s_camera_eye.x * 4.0f;
    o.y = s_camera_eye.y * 4.0f;
    o.z = s_camera_eye.z * 4.0f;
    if (RR_objUpdateGround(&o)) {
        ground = o.z * 0.25f;
        if (s_camera_eye.z < ground) {
            if (s_camera_eye.z + 8.0f < ground) {
                PULL_IN();
                PLACE_EYE();
                RR_objInit(&o);
                o.x = s_camera_eye.x * 4.0f;
                o.y = s_camera_eye.y * 4.0f;
                o.z = s_camera_eye.z * 4.0f + 4.0f;
                if (RR_objUpdateGround(&o)) {
                    ground = o.z * 0.25f;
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
            RR_objInit(&o);
            o.x = s_camera_eye.x * 4.0f;
            o.y = s_camera_eye.y * 4.0f;
            o.z = (s_camera_eye.z + 1.0f) * 4.0f;
            if (RR_objUpdateGround(&o)) {
                ground = o.z * 0.25f;
            } else {
                ground = 3.4028235e38f;
            }
            if (s_camera_eye.z + 8.0f < ground) {
                g_camera_back_scales[view] -= s_camera_let_out_step;
                PLACE_EYE();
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
        RR_objInit(&o);
        o.x = s_camera_eye.x * 4.0f;
        o.y = s_camera_eye.y * 4.0f;
        o.z = s_camera_eye.z * 4.0f;
        if (RR_objUpdateGround(&o)) {
            ground = o.z * 0.25f;
        } else {
            ground = 3.4028235e38f;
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
    s_camera_eye.z += g_camera_raise[view];
    g_camera_at.x += at.x * RR_maxF(1.0f, g_camera_ahead[view] - g_camera_raise[view]) * zoom;
    g_camera_at.y += at.y * RR_maxF(1.0f, g_camera_ahead[view] - g_camera_raise[view]) * zoom;
    g_camera_at.z += at.z * RR_maxF(1.0f, g_camera_ahead[view] - g_camera_raise[view]) * zoom;
    s_camera_up.x = s_world_up.x;
    s_camera_up.y = s_world_up.y;
    s_camera_up.z = s_world_up.z;
    RR_vec3Sub(&g_camera_at, &s_camera_eye, &s_camera_dir);
    if (k->tumbling == 0) {
        RR_vec3RotateAxis(&s_camera_up, &s_camera_up_leaning, &s_camera_dir, k->body.euler.x * 0.1f);
    } else {
        RR_vec3Copy(&s_camera_up, &s_camera_up_leaning);
    }
    for (p = g_bike_insts; p != NULL; p = p->next) {
        if (!(p->model->flags & NODE_FLAG_HIDDEN)) {
            k = p->owner.bike;
            i = k->racer->id;
            r = k->racer->rider;
            ri = r->inst;
            RR_vec3Sub(&k->wheel[WHEEL_REAR].pos, &s_camera_eye, &s_bike_scene_pos[i]);
            p->lod_dist[g_view_current] = RR_vec3LengthSq(&s_bike_scene_pos[i]);
            RR_vec3Sub(&r->body.pos, &s_camera_eye, &s_rider_scene_pos[i]);
            ri->lod_dist[g_view_current] = RR_vec3LengthSq(&s_rider_scene_pos[i]);
            RR_instUpdateLod(p);
            RR_instUpdateLod(ri);
            s = g_view_far_scales[((N64Entity *)p->model->data)->basis];
            RR_vec3Sub(&k->draw_rear_pos, &g_camera_at, &s_bike_scene_pos[i]);
            RR_vec3Sub(&r->draw_pos, &g_camera_at, &s_rider_scene_pos[i]);
            RR_vec3Scale(&s_bike_scene_pos[i], &s_bike_scene_pos[i], s);
            RR_vec3Scale(&s_rider_scene_pos[i], &s_rider_scene_pos[i], 100.0f);
        }
    }
    RR_worldSetOrigin(&s_camera_eye, &g_camera_at, &g_scene_origin);
    RR_viewCameraSet(&s_camera_eye, &g_camera_at, &s_camera_up_leaning, g_view_current);
    RR_skyDraw(view);
}

void RR_cameraSet(Vec3f *eye, Vec3f *at, Vec3f *up) {
    RR_vec3Copy(eye, &s_camera_eye);
    RR_vec3Copy(at, &g_camera_at);
    RR_vec3Copy(up, &s_camera_up);
    RR_vec3Sub(&g_camera_at, &s_camera_eye, &s_camera_dir);
    RR_worldSetOrigin(&s_camera_eye, &g_camera_at, &g_scene_origin);
    RR_viewCameraSet(&s_camera_eye, &g_camera_at, &s_camera_up, g_view_current);
}

void RR_bikeScenePlace(Bike *k, Vec4f *rot, Vec3f *pos) {
    Vec3f e;

    RR_vec3Copy(&k->wheel[WHEEL_REAR].pos, pos);
    RR_vec3Sub(pos, &g_scene_origin, pos);
    pos->z = k->rear_ground_z;
    e.z = k->body.euler.z;
    e.y = k->terrain_pitch;
    e.x = k->bank_angle;
    RR_eulerToQuat(&e, rot);
}

void RR_riderScenePlace(Rider *r, Vec4f *rot, Vec3f *pos) {
    Bike *k = r->bike;

    RR_vec3Copy(&r->body.pos, pos);
    RR_vec3Sub(pos, &g_scene_origin, pos);
    if (r->on_bike) {
        pos->z = k->rear_ground_z;
    } else {
        pos->z = r->obj[0].z * 0.25f;
    }
}

void RR_bikesToScene(void) {
    Inst *p;
    Bike *k;
    Node *n;
    s32 i;
    u16 flags;

    p = g_bike_insts;
    while (p != NULL) {
        flags = p->model->flags;
        if (!(flags & NODE_FLAG_HIDDEN)) {
            k = p->owner.bike;
            i = k->racer->id;
            if (g_racers[i].active
                && g_view_far_scales[((N64Entity *)p->model->data)->basis] * g_view_far_scales[((N64Entity *)p->model->data)->basis]
                    * p->lod_dist[g_view_camera] < 268435008.0f) {
                p->model->flags = flags & ~NODE_FLAG_HIDDEN;
                RR_vec4Copy(&k->body.quat, &p->model->xform->rot);
                RR_vec3Copy(&s_bike_scene_pos[i], &p->model->xform->pos);
                n = g_bike_shadows[i];
                RR_bikeScenePlace(k, &n->xform->rot, &n->xform->pos);
                RR_vec3Sub(&n->xform->pos, &g_camera_at, &n->xform->pos);
                RR_vec3Scale(&n->xform->pos, &n->xform->pos, g_view_far_scales[VIEW_BASIS_NEAR]);
                n->xform->pos.z += 10.0f;
                if (n->xform->pos.z < -32000.0f) {
                    n->xform->pos.z = 0.0f;
                }
            } else {
                p->model->flags = flags | NODE_FLAG_HIDDEN;
            }
        }
        p = p->next;
    }
}

void RR_ridersToScene(void) {
    Inst *p;
    Rider *r;
    Node *n;
    s32 i;
    u16 flags;

    p = g_rider_insts;
    while (p != NULL) {
        flags = p->model->flags;
        if (!(flags & NODE_FLAG_HIDDEN)) {
            r = p->owner.rider;
            i = r->racer->id;
            if (g_racers[i].active
                && g_view_far_scales[((N64Entity *)p->model->data)->basis] * g_view_far_scales[((N64Entity *)p->model->data)->basis]
                    * p->lod_dist[g_view_camera] < 268435008.0f) {
                p->model->flags = flags & ~NODE_FLAG_HIDDEN;
                RR_vec4Copy(&r->body.quat, &p->model->xform->rot);
                RR_vec3Copy(&s_rider_scene_pos[i], &p->model->xform->pos);
                n = g_rider_shadows[i];
                RR_riderScenePlace(r, &n->xform->rot, &n->xform->pos);
                RR_vec4Copy(&n->xform->rot, &n->xform->rot);
                RR_vec3Sub(&n->xform->pos, &g_camera_at, &n->xform->pos);
                RR_vec3Scale(&n->xform->pos, &n->xform->pos, g_view_far_scales[VIEW_BASIS_NEAR]);
                n->xform->pos.z += 10.0f;
                if (n->xform->pos.z < -32000.0f) {
                    n->xform->pos.z = 0.0f;
                }
                if (r->weapon_node != NULL) {
                    r->weapon_posed = 1;
                    RR_vec3Copy(&p->model->xform->pos, &r->weapon_node->xform->pos);
                    RR_vec4Copy(&p->model->xform->rot, &r->weapon_node->xform->rot);
                }
            } else {
                p->model->flags = flags | NODE_FLAG_HIDDEN;
            }
        }
        p = p->next;
    }
}

void RR_propsToScene(void) {
    Inst *p;
    Prop *o;

    for (p = g_prop_insts; p != NULL; p = p->next) {
        o = p->owner.prop;
        if (o->can_be_hit) {
            p->model = p->lods[0];
            RR_vec4Copy(&o->body.quat, &p->model->xform->rot);
            RR_vec3Sub(&o->body.pos, &g_camera_at, &p->model->xform->pos);
            RR_vec3Sub(&p->model->xform->pos, &g_scene_origin, &p->model->xform->pos);
            RR_vec3Scale(&p->model->xform->pos, &p->model->xform->pos, 100.0f);
            if (RR_vec3LengthSq(&p->model->xform->pos) < 9000000.0f) {
                p->lod_dist[g_view_camera] = 0.0f;
                p->model->flags &= ~NODE_FLAG_HIDDEN;
                p->lod = 0;
            } else {
                p->lod_dist[g_view_camera] = 9000000.0f;
                p->lod = 1;
                p->model = p->lods[1];
                RR_vec4Copy(&o->body.quat, &p->model->xform->rot);
                RR_vec3Sub(&o->body.pos, &g_camera_at, &p->model->xform->pos);
                RR_vec3Sub(&p->model->xform->pos, &g_scene_origin, &p->model->xform->pos);
                RR_vec3Scale(&p->model->xform->pos, &p->model->xform->pos, 10.0f);
                if (RR_vec3LengthSq(&p->model->xform->pos) < 56250000.0f) {
                    p->model->flags &= ~NODE_FLAG_HIDDEN;
                } else {
                    p->lod_dist[g_view_camera] = 900000000.0f;
                    p->model->flags |= NODE_FLAG_HIDDEN;
                }
            }
        } else {
            p->model->flags |= NODE_FLAG_HIDDEN;
        }
    }
}

void RR_trafficToScene(void) {
    Inst *p;
    Traffic *t;

    for (p = g_traffic_insts; p != NULL; p = p->next) {
        t = p->owner.traffic;
        if (t->is_driving) {
            p->lod = 0;
            RR_vec4Copy(&t->body.quat, &p->model->xform->rot);
            RR_vec3Sub(&t->body.pos, &g_camera_at, &p->model->xform->pos);
            RR_vec3Sub(&p->model->xform->pos, &g_scene_origin, &p->model->xform->pos);
            RR_vec3Scale(&p->model->xform->pos, &p->model->xform->pos, 10.0f);
            if (RR_vec3LengthSq(&p->model->xform->pos) < 268400000.0f) {
                p->model->flags &= ~NODE_FLAG_HIDDEN;
            } else {
                p->model->flags |= NODE_FLAG_HIDDEN;
            }
        } else {
            p->model->flags |= NODE_FLAG_HIDDEN;
        }
    }
}

void RR_linksToScene(void) {
    Inst *p;
    Link *l;

    for (p = g_object_insts; p != NULL; p = p->next) {
        l = p->owner.link;
        RR_vec4Copy(&l->rot, &p->model->xform->rot);
        RR_vec3Sub(&l->pos, &g_camera_at, &p->model->xform->pos);
        RR_vec3Sub(&p->model->xform->pos, &g_scene_origin, &p->model->xform->pos);
        RR_vec3Scale(&p->model->xform->pos, &p->model->xform->pos, 10.0f);
        if (RR_vec3LengthSq(&p->model->xform->pos) < 268400000.0f) {
            p->model->flags &= ~NODE_FLAG_HIDDEN;
        } else {
            p->model->flags |= NODE_FLAG_HIDDEN;
        }
    }
}

// Places a node at pos, turned by rot; hides it when it is too far away.
void RR_nodeToScene(Node *n, Vec3f *pos, Vec4f *rot, s32 scale) {
    RR_vec4Copy(rot, &n->xform->rot);
    RR_vec3Sub(pos, &g_camera_at, &n->xform->pos);
    RR_vec3Sub(&n->xform->pos, &g_scene_origin, &n->xform->pos);
    RR_vec3Scale(&n->xform->pos, &n->xform->pos, g_view_far_scales[scale]);
    if (RR_vec3LengthSq(&n->xform->pos) < 268400000.0f) {
        n->flags &= ~NODE_FLAG_HIDDEN;
    } else {
        n->flags |= NODE_FLAG_HIDDEN;
    }
}

// The same, turned towards the eye.
void RR_nodeToSceneFacing(Node *n, Vec3f *pos, Vec4f *rot, s32 scale) {
    RR_vec3Sub(pos, &g_scene_origin, &n->xform->pos);
    RR_quatFromDir2(s_camera_eye.x - n->xform->pos.x, s_camera_eye.y - n->xform->pos.y, &n->xform->rot);
    RR_vec3Sub(&n->xform->pos, &g_camera_at, &n->xform->pos);
    RR_vec3Scale(&n->xform->pos, &n->xform->pos, g_view_far_scales[scale]);
    if (RR_vec3LengthSq(&n->xform->pos) < 268400000.0f) {
        n->flags &= ~NODE_FLAG_HIDDEN;
    } else {
        n->flags |= NODE_FLAG_HIDDEN;
    }
}

// Track position to scene position; false when it is too far away to draw.
s32 RR_posToScene(Vec3f *pos, Vec3f *out) {
    RR_vec3Sub(pos, &g_camera_at, out);
    RR_vec3Sub(out, &g_scene_origin, out);
    RR_vec3Scale(out, out, g_view_far_scales[VIEW_BASIS_FAR]);
    return RR_vec3LengthSq(out) < 268400000.0f;
}

void RR_instancesToScene(void) {
    RR_viewBasisFromCamera(g_view_current);
    RR_bikesToScene();
    RR_ridersToScene();
    RR_propsToScene();
    RR_trafficToScene();
    RR_linksToScene();
}

// Back to the normal camera in every view.
void RR_cameraResetModes(void) {
    s32 i;

    for (i = 0; i < g_racer_count; i++) {
        if (g_racers[i].view >= 0) {
            g_attract_camera = -1;
            g_camera_mode[g_racers[i].view] = CAMERA_MODE_FOLLOW;
        }
    }
}
