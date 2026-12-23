// The race cameras, one per view, and the instances placed relative to them (0x8005C010 - 0x8005F414).
#include "common.h"
#include "bike.h"
#include "race.h"
#include "road.h"
#include "link.h"
#include "model.h"
#include "sprite.h"
#include "state.h"
#include "view.h"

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
void func_80016374(s32 i);
void RR_viewSetFov(f32 fov);
void RR_viewSetNear(f32 near);
void RR_viewSetFar(f32 far);
void RR_viewSetAspect(f32 aspect);
void RR_viewCameraSet(Vec3f *eye, Vec3f *at, Vec3f *up, s32 i);
void RR_viewBasisFromCamera(s32 i);
void func_8007B50C(Vec3f *eye, Vec3f *at, Vec3f *out);
void RR_spriteDraw(SpriteBank *bank, u16 id, f32 x, f32 y, f32 z, s16 arg5, s16 arg6, f32 arg7,
                   f32 arg8, f32 arg9, f32 arg10, f32 arg11, f32 arg12, f32 arg13, f32 arg14,
                   f32 arg15, u16 arg16, u16 arg17);

extern u16 g_controller_buttons[4];
extern u16 g_menu_buttons[4];
extern u16 g_low_memory;
extern s32 g_screen_width;
extern s32 g_screen_height;
extern s32 g_view_layout;
extern s32 g_view_current;
extern s32 g_view_cols[3];
extern s32 g_view_rows[3];
extern f32 g_view_far_scales[];
extern SpriteBank *g_ui_sprites;
extern u16 D_8009CC3C;
extern s32 D_8009CC50;
extern u32 D_8009CC54;
extern u16 D_800A2192;
extern f32 D_800A21A4;
extern u32 D_800A656C;          // racer count
extern u32 D_800A6578;          // players
extern s32 D_800A657C[];        // racer shown in each view
extern Racer D_800D8570[];
extern Node *D_800DAC50[];
extern Node *D_800DAC88[];

typedef void (*CameraMode)(s32 view, Rider *r, Vec3f *at, Vec3f *eye);

extern s32 D_800A4F24;          // view layout (0: one view, 1: two, 2: four)
extern s32 D_800A4FA0[];        // camera mode per view (index in D_800A5270)
extern Vec3f D_800A4FB0;
extern s32 D_800A4FC0;
extern f32 D_800A4FCC;          // aspect ratio
extern Vec3f D_800A4FD0;        // up
extern Vec3f D_800A4FDC;        // origin the scene is drawn from
extern f32 D_800A4FE8;          // least draw distance
extern f32 g_draw_distance;
extern f32 D_800A50D8;          // field of view
extern f32 D_800A50DC;          // near
extern f32 D_800A50E0;          // far
extern Vec3f D_800A50E4;
extern Vec3f D_800A50F0[];      // per view: direction to the eye
extern Vec3f D_800A5120[];      // per view: direction looked in
extern f32 D_800A5150;
extern f32 D_800A5154;
extern f32 D_800A5158[4];       // distance behind: normal
extern f32 D_800A5168[4];       // and now
extern f32 D_800A5178[4];       // height: normal
extern f32 D_800A5188[4];       // and now
extern Vec4f D_800A5198[];
extern Vec4f D_800A51D8[];
extern f32 D_800A5218[];        // pitch, from the normal one
extern f32 D_800A5228[];        // pitch
extern f32 D_800A5238[];        // normal pitch
extern f32 D_800A5248[];        // zoom
extern f32 D_800A5258[];        // how fast the camera follows (0 - 1)
extern u16 D_800A5268[];
extern CameraMode D_800A5270[];
extern f32 D_800A5298;
extern f32 D_800A529C;
extern f32 D_800A52A0;
extern f32 D_800A52A8[4];       // per view: raised to clear the ground
extern f32 D_800A52B8[4];       // per view: pulled in to clear the ground (1: not)
extern f32 D_800A52C8;
extern f32 D_800A52CC;
extern f32 D_800A52D0;
extern Vec3f D_800D6880[];
extern Vec3f D_800D6940[];
extern Vec3f D_800D69E8;        // at - eye
extern Vec3f D_800D69F8;        // looked at
extern Vec3f D_800D6A08;        // up, leaning
extern Vec3f D_800D6A18;        // up
extern Vec3f D_800D6A28;        // eye

void RR_cameraResetZoom(s32 i) {
    s32 view = D_800D8570[i].unk8;
    f32 *zoom = &D_800A5248[view];
    f32 *pitch = &D_800A5228[view];

    *zoom = 1.0f;
    *pitch = D_800A5238[view];
}

void RR_cameraButtons(void) {
    s32 i;

    if (g_controller_buttons[0] & 0x10) {
        return;
    }
    for (i = 0; i < 4; i++) {
        if (D_800D8570[i].unk24 && D_800D8570[i].unk8 >= 0) {
            if (g_menu_buttons[D_800D8570[i].port] & 8) {
                D_800A5228[D_800D8570[i].unk8] += 0.04f;
                if (D_800A5228[D_800D8570[i].unk8] > 0.64f) {
                    D_800A5228[D_800D8570[i].unk8] = 0.64f;
                }
                D_800A5218[D_800D8570[i].unk8] = D_800A5228[D_800D8570[i].unk8] - D_800A5238[D_800D8570[i].unk8];
                D_800A5268[D_800D8570[i].unk8] = 1;
            }
            if (g_menu_buttons[D_800D8570[i].port] & 4) {
                D_800A5228[D_800D8570[i].unk8] -= 0.04f;
                if (D_800A5228[D_800D8570[i].unk8] < 0.04f) {
                    D_800A5228[D_800D8570[i].unk8] = 0.04f;
                }
                D_800A5218[D_800D8570[i].unk8] = D_800A5228[D_800D8570[i].unk8] - D_800A5238[D_800D8570[i].unk8];
                D_800A5268[D_800D8570[i].unk8] = 1;
            }
            if (g_menu_buttons[D_800D8570[i].port] & 2) {
                D_800A5248[D_800D8570[i].unk8] += 0.1f;
                if (D_800A5248[D_800D8570[i].unk8] > 1.5f) {
                    D_800A5248[D_800D8570[i].unk8] = 1.5f;
                }
            }
            if (g_menu_buttons[D_800D8570[i].port] & 1) {
                D_800A5248[D_800D8570[i].unk8] -= 0.1f;
                if (D_800A5248[D_800D8570[i].unk8] < 0.5f) {
                    D_800A5248[D_800D8570[i].unk8] = 0.5f;
                }
            }
        }
    }
}

void RR_cameraSetupSingle(void) {
    RR_vec3Zero(&D_800A50E4);
    D_800A4F24 = 0;
    D_800A50D8 = 40.0f;
    D_800A50DC = 1.0f;
    D_800A50E0 = 700.0f;
    D_800A5178[0] = 5.8f;
    D_800A5188[0] = 5.8f;
    D_800A5158[0] = 6.2f;
    D_800A5168[0] = 6.2f;
}

void RR_cameraSetupPlayers(void) {
    RR_vec3Zero(&D_800A50E4);
    D_800A50D8 = 40.0f;
    D_800A50DC = 1.0f;
    D_800A50E0 = 700.0f;
    if (D_800A6578 == 1) {
        RR_cameraSetupSingle();
    } else {
        D_800A5178[0] = 4.0f;
        D_800A5188[0] = 4.0f;
        D_800A5158[0] = 5.5f;
        D_800A5168[0] = 5.5f;
        D_800A5178[1] = 4.0f;
        D_800A5188[1] = 4.0f;
        D_800A5158[1] = 5.5f;
        D_800A5168[1] = 5.5f;
        D_800A5178[2] = 4.0f;
        D_800A5188[2] = 4.0f;
        D_800A5158[2] = 5.5f;
        D_800A5168[2] = 5.5f;
        D_800A5178[3] = 4.0f;
        D_800A5188[3] = 4.0f;
        D_800A5158[3] = 5.5f;
        D_800A5168[3] = 5.5f;
        if (D_800A6578 >= 3) {
            D_800A4F24 = 2;
        } else {
            D_800A4F24 = 1;
        }
    }
}

void RR_cameraSetupClose(void) {
    RR_vec3Zero(&D_800A50E4);
    D_800A4F24 = 0;
    D_800A50D8 = 40.0f;
    D_800A50DC = 3.0f;
    D_800A50E0 = 700.0f;
    D_800A5178[0] = 4.4f;
    D_800A5188[0] = 4.4f;
    D_800A5158[0] = 4.4f;
    D_800A5168[0] = 4.4f;
}

void RR_cameraModeNearest(s32 view, Rider *r, Vec3f *at, Vec3f *eye) {
    f32 dx = r->racer->info->nearest->bike->body.pos.x - r->point[1].unk40.x;
    f32 dy = r->racer->info->nearest->bike->body.pos.y - r->point[1].unk40.y;

    at->y = RR_angleWrap(r->unk4AC * D_800A5154 + D_800A5218[view]);
    eye->y = -RR_angleWrap(r->unk4AC * D_800A5154 + D_800A5228[view]);
    at->z = RR_angleWrap(RR_atan2Fast(dy, dx));
    eye->z = RR_angleWrap(at->z + PI);
}

void RR_cameraModePoint(s32 view, Rider *r, Vec3f *at, Vec3f *eye) {
    f32 dx = D_800A4FB0.x - r->point[1].unk40.x;
    f32 dy = D_800A4FB0.y - r->point[1].unk40.y;

    at->y = RR_angleWrap(r->unk4AC * D_800A5154 + D_800A5218[view]);
    eye->y = -RR_angleWrap(r->unk4AC * D_800A5154 + D_800A5228[view]);
    at->z = RR_angleWrap(RR_atan2Fast(dy, dx));
    eye->z = RR_angleWrap(at->z + PI);
}

void RR_cameraModeOrbit(s32 view, Rider *r, Vec3f *at, Vec3f *eye) {
    {
        f32 *now = D_800A5188;
        f32 *a = &now[view];
        f32 *b = &D_800A5178[view];

        *a = *b * (__sinf(D_800A1818 * 0.05f) * 0.5f + 1.0f);
        now[view] += 4.0f;
    }
    {
        f32 *now = D_800A5168;
        f32 *a = &now[view];
        f32 *b = &D_800A5158[view];

        *a = *b * (__cosf(D_800A1818 * 0.08f) * 0.5f + 1.0f);
        now[view] += 4.0f;
    }
    at->y = RR_angleWrap(r->unk4AC * D_800A5154 + D_800A5218[view]);
    eye->y = -RR_angleWrap(r->unk4AC * D_800A5154 + D_800A5228[view]);
    at->z = RR_angleWrap(D_800A1818 * 0.3f);
    eye->z = RR_angleWrap(at->z + PI);
}

void RR_cameraModeOrbitSlow(s32 view, Rider *r, Vec3f *at, Vec3f *eye) {
    {
        f32 *now = D_800A5188;
        f32 *a = &now[view];
        f32 *b = &D_800A5178[view];

        *a = *b * (__sinf(D_800A1818 * 0.045f) * 0.45f + 1.25f);
        now[view] += 4.0f;
    }
    {
        f32 *now = D_800A5168;
        f32 *a = &now[view];
        f32 *b = &D_800A5158[view];

        *a = *b * (__cosf(D_800A1818 * 0.0685f) * 0.45f + 1.25f);
        now[view] += 4.0f;
    }
    at->y = 0.0f;
    eye->y = -RR_angleWrap(D_800A5228[view]);
    at->z = RR_angleWrap(D_800A1818 * 0.25f);
    eye->z = RR_angleWrap(at->z + PI);
}

void RR_cameraModeOrbitFast(s32 view, Rider *r, Vec3f *at, Vec3f *eye) {
    {
        f32 *now = D_800A5188;
        f32 *a = &now[view];
        f32 *b = &D_800A5178[view];

        *a = *b * (__sinf(D_800A1818 * 0.045f) * 0.45f + 1.25f);
        now[view] += 4.0f;
    }
    {
        f32 *now = D_800A5168;
        f32 *a = &now[view];
        f32 *b = &D_800A5158[view];

        *a = *b * (__cosf(D_800A1818 * 0.0685f) * 0.45f + 1.25f);
        now[view] += 4.0f;
    }
    at->y = 0.0f;
    eye->y = -RR_angleWrap(D_800A5228[view]);
    at->z = RR_angleWrap(D_800A1818 * 0.55f);
    eye->z = RR_angleWrap(at->z + PI);
}

void RR_cameraModeFollow(s32 view, Rider *r, Vec3f *at, Vec3f *eye) {
    eye->y = -RR_angleWrap(r->unk4AC * D_800A5154 + D_800A5228[view]);
    at->y = RR_angleWrap(r->unk4AC * D_800A5154 + D_800A5218[view]);
    if (r->body.speed > 5.0f) {
        at->z = RR_angleWrap(RR_atan2Fast(r->body.vel.y, r->body.vel.x) - r->body.euler.x * D_800A5150);
    } else {
        at->z = RR_angleWrap(r->body.euler.z - r->body.euler.x * D_800A5150);
    }
    eye->z = RR_angleWrap(at->z + PI);
}

void RR_cameraModeRiderToBike(s32 view, Rider *r, Vec3f *at, Vec3f *eye) {
    at->z = RR_angleWrap(RR_atan2Fast(r->bike->body.pos.y - r->point[1].unk40.y,
                                      r->bike->body.pos.x - r->point[1].unk40.x));
    eye->z = RR_angleWrap(at->z + PI);
    at->y = RR_angleWrap(r->unk4AC * D_800A5154 + D_800A5218[view]);
    eye->y = -RR_angleWrap(r->unk4AC * D_800A5154 + D_800A5228[view]);
}

void RR_cameraModeBikeToRider(s32 view, Rider *r, Vec3f *at, Vec3f *eye) {
    at->z = RR_angleWrap(RR_atan2Fast(r->point[1].unk40.y - r->bike->body.pos.y,
                                      r->point[1].unk40.x - r->bike->body.pos.x));
    eye->z = RR_angleWrap(at->z + PI);
    at->y = RR_angleWrap(r->unk4AC * D_800A5154 + D_800A5218[view]);
    eye->y = -RR_angleWrap(r->unk4AC * D_800A5154 + D_800A5228[view]);
}

void RR_cameraModeAuto(s32 view, Rider *r, Vec3f *at, Vec3f *eye) {
    D_800A5258[view] = 0.025f;
    if (fabsf(r->racer->info->nearest_gap) < 60.0f) {
        RR_cameraModeNearest(view, r, at, eye);
    } else {
        RR_cameraModeFollow(view, r, at, eye);
    }
}

void RR_cameraUpdateDirs(s32 view) {
    Vec3f eye;
    Vec3f at;
    Vec3f eye_dir;
    Vec3f at_dir;
    Vec4f at_q;
    Vec4f eye_q;
    f32 *height = &D_800A5178[view];
    f32 *dist = &D_800A5158[view];
    Rider *r;

    *height = D_800A5178[0];
    *dist = D_800A5158[0];
    D_8009CC50 = D_8009CC54;
    r = D_800D8570[D_800A657C[view]].rider;
    if (r->unk7F6 == 0) {
        D_800A5188[view] = D_800A5178[view];
        D_800A5168[view] = D_800A5158[view];
    }
    D_800A5258[view] = 0.1f;
    eye_dir.x = 1.0f;
    eye_dir.y = 0.0f;
    eye_dir.z = 0.0f;
    at_dir.x = 1.0f;
    at_dir.y = 0.0f;
    at_dir.z = 0.0f;
    if (D_800A2192 == 0 || D_800A5268[view]) {
        D_800A5270[D_800A4FA0[view]](view, r, &at, &eye);
        eye.x = 0.0f;
        at.x = 0.0f;
        RR_eulerToQuat(&eye, &eye_q);
        RR_quatSlerp(D_800A5258[view], &D_800A5198[view], &eye_q, &D_800A5198[view]);
        RR_eulerToQuat(&at, &at_q);
        RR_quatSlerp(D_800A5258[view], &D_800A51D8[view], &at_q, &D_800A51D8[view]);
        RR_quatRotate(&D_800A5198[view], &eye_dir, &D_800A50F0[view]);
        RR_quatRotate(&D_800A51D8[view], &at_dir, &D_800A5120[view]);
    }
}

// Splits a heading into one of 16 compass steps and how far past it (0 - 80) it is.
s32 RR_compassStep(f32 a, s32 *frac) {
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

#define DRAW_COMPASS(i, px, py, pz, h, arg)                                                    \
    RR_spriteDraw(g_ui_sprites, (i) + 45, ((px) - frac) * sx, py, pz, 0, 0, sx * 2.0f, h,      \
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x810, arg)

// Draws the compass strip of a view.
void RR_compassDraw(s32 view) {
    Vec3f d;
    s32 frac;
    f32 sx;
    f32 sy;
    f32 len;
    f32 yaw;
    f32 pitch;
    f32 y;
    s32 n;
    s32 a;
    s32 b;
    s32 c;
    s32 e;

    if (g_low_memory == 0) {
        D_800A52A0 = 0.0f;
        sx = g_screen_width / 320.0f;
        sy = g_screen_height / 240.0f;
        RR_vec3Sub(&D_800D6A28, &D_800D69F8, &d);
        len = RR_vec3Normalize(&d);
        yaw = RR_angleWrap(RR_atan2Fast(D_800D69F8.y - D_800D6A28.y, D_800D69F8.x - D_800D6A28.x));
        pitch = RR_angleWrap(RR_atan2Fast(D_800D6A28.z - D_800D69F8.z, len));
        n = RR_compassStep(yaw, &frac);
        a = (n + 15) % 16;
        b = (n + 3) % 16;
        c = (n + 1) % 16;
        e = (n + 2) % 16;
        y = D_800A529C - D_800A5298 * __sinf(pitch);
        if (D_800A4F24 == 0) {
            DRAW_COMPASS(n, 120.0f, y * sy, D_800A52A0, sy * 2.0f, 0);
            DRAW_COMPASS(a, 40.0f, y * sy, D_800A52A0, sy * 2.0f, 0);
            DRAW_COMPASS(b, 360.0f, y * sy, D_800A52A0, sy * 2.0f, 0);
            DRAW_COMPASS(c, 200.0f, y * sy, D_800A52A0, sy * 2.0f, 0);
            DRAW_COMPASS(e, 280.0f, y * sy, D_800A52A0, sy * 2.0f, 0);
        } else {
            y *= 0.5f;
            if (view == 0) {
                DRAW_COMPASS(n, 120.0f, y * sy, D_800A52A0 * 0.666f, sy, 1);
                DRAW_COMPASS(a, 40.0f, y * sy, D_800A52A0 * 0.666f, sy, 1);
                DRAW_COMPASS(b, 360.0f, y * sy, D_800A52A0 * 0.666f, sy, 1);
                DRAW_COMPASS(c, 200.0f, y * sy, D_800A52A0 * 0.666f, sy, 1);
                DRAW_COMPASS(e, 280.0f, y * sy, D_800A52A0 * 0.666f, sy, 1);
            } else {
                DRAW_COMPASS(n, 120.0f, (y + 120.0f) * sy, D_800A52A0 * 0.666f, sy, 2);
                DRAW_COMPASS(a, 40.0f, (y + 120.0f) * sy, D_800A52A0 * 0.666f, sy, 2);
                DRAW_COMPASS(b, 360.0f, (y + 120.0f) * sy, D_800A52A0 * 0.666f, sy, 2);
                DRAW_COMPASS(c, 200.0f, (y + 120.0f) * sy, D_800A52A0 * 0.666f, sy, 2);
                DRAW_COMPASS(e, 280.0f, (y + 120.0f) * sy, D_800A52A0 * 0.666f, sy, 2);
            }
        }
    }
}

// Puts the eye behind the point looked at, along the view's direction.
#define PLACE_EYE()                                                      \
    D_800D6A28.x = D_800D69F8.x + eye.x * D_800A52B8[view] * dist;       \
    D_800D6A28.y = D_800D69F8.y + eye.y * D_800A52B8[view] * dist;       \
    D_800D6A28.z = D_800D69F8.z + eye.z * D_800A52B8[view] * dist
#define PULL_IN()                                                        \
    D_800A52B8[view] -= D_800A52CC * 0.5f;                               \
    if (D_800A52B8[view] < D_800A52C8) {                                 \
        D_800A52B8[view] = D_800A52C8;                                   \
    }

void RR_cameraUpdate(s32 view) {
    Vec4f q;
    Obj o;
    Vec3f rot;
    Vec3f eye;
    Vec3f at;
    Vec3f axis = {0.0f, 1.0f, 0.0f};
    Racer *racers = D_800D8570;
    f32 zoom = D_800A5248[view];
    Rider *r;
    Bike *k;
    Inst *p;
    Inst *bi;
    f32 aspect;
    f32 dist;
    f32 ground;
    f32 s;
    s32 i;
    s32 n;

    if (D_800A4FA0[view] == 9) {
        i = 0;
        for (n = 0; n < D_800A656C; n++) {
            if (racers[n].info->unk48 || racers[n].info->unk50) {
                i = n;
                break;
            }
        }
        r = racers[i].rider;
    } else {
        r = racers[D_800A657C[view]].rider;
    }
    D_800A50E0 = RR_clampF(D_800A50E0, D_800A4FE8, g_draw_distance);
    if (D_800A21A4 > 350.0f) {
        if (D_800A50E0 > D_800A4FE8) {
            D_800A50E0 -= 5.0f;
        }
    } else {
        if (D_800A50E0 < g_draw_distance) {
            D_800A50E0 += 5.0f;
        }
    }
    func_80016374(view);
    RR_viewSetFov(D_800A50D8);
    if (D_800A4F24 == 0) {
        RR_viewSetFar(D_800A50E0);
    } else if (D_800A4F24 != 2) {
        RR_viewSetFar(D_800A50E0 * 0.666f);
    } else {
        RR_viewSetFar(D_800A50E0 * 0.5f);
    }
    RR_viewSetNear(D_800A50DC);
    aspect = D_800A4FCC * g_view_rows[g_view_layout] / g_view_cols[g_view_layout];
    if (D_8009CC3C == 0) {
        aspect *= 240.0f / g_screen_height;
    }
    RR_viewSetAspect(aspect);
    RR_vec3Copy(&D_800A50E4, &rot);
    rot.y = 0.0f;
    RR_eulerToQuat(&rot, &q);
    RR_quatRotate(&q, &D_800A50F0[view], &eye);
    RR_quatRotate(&q, &D_800A5120[view], &at);
    RR_vec3Sub(&at, &eye, &D_800D69E8);
    RR_vec3Cross(&D_800A4FD0, &D_800D69E8, &axis);
    RR_quatFromAxisAngle(&axis, D_800A50E4.y, &q);
    RR_quatRotate(&q, &eye, &eye);
    RR_quatRotate(&q, &at, &at);
    if (r->unk7F6 && D_800A4FA0[view] == 8) {
        D_800D69F8.x = r->bike->body.pos.x;
        D_800D69F8.y = r->bike->body.pos.y;
        D_800D69F8.z = r->bike->body.pos.z;
    } else {
        D_800D69F8.x = r->unk7DC.x;
        D_800D69F8.y = r->unk7DC.y;
        D_800D69F8.z = r->unk7DC.z;
    }
    dist = D_800A5168[view] * zoom;
    if (dist > 9.0f) {
        dist = 9.0f;
    }
    PLACE_EYE();
    RR_objInit(&o);
    o.x = D_800D6A28.x * 4.0f;
    o.y = D_800D6A28.y * 4.0f;
    o.z = D_800D6A28.z * 4.0f;
    if (RR_objUpdateGround(&o)) {
        ground = o.z * 0.25f;
        if (D_800D6A28.z < ground) {
            if (D_800D6A28.z + 8.0f < ground) {
                PULL_IN();
                PLACE_EYE();
                RR_objInit(&o);
                o.x = D_800D6A28.x * 4.0f;
                o.y = D_800D6A28.y * 4.0f;
                o.z = D_800D6A28.z * 4.0f + 4.0f;
                if (RR_objUpdateGround(&o)) {
                    ground = o.z * 0.25f;
                }
                if (D_800D6A28.z + 8.0f < ground) {
                    PULL_IN();
                    PLACE_EYE();
                } else if (D_800D6A28.z < ground) {
                    D_800A52A8[view] = (ground + 0.25f - D_800D6A28.z) * 0.25f + D_800A52A8[view] * 0.75f;
                } else {
                    D_800A52A8[view] *= 0.75f;
                }
            } else {
                D_800A52A8[view] = (ground + 0.25f - D_800D6A28.z) * 0.25f + D_800A52A8[view] * 0.75f;
            }
        } else if (D_800A52B8[view] < 1.0f) {
            D_800A52B8[view] += D_800A52D0;
            if (D_800A52B8[view] > 1.0f) {
                D_800A52B8[view] = 1.0f;
            }
            PLACE_EYE();
            RR_objInit(&o);
            o.x = D_800D6A28.x * 4.0f;
            o.y = D_800D6A28.y * 4.0f;
            o.z = (D_800D6A28.z + 1.0f) * 4.0f;
            if (RR_objUpdateGround(&o)) {
                ground = o.z * 0.25f;
            } else {
                ground = 3.4028235e38f;
            }
            if (D_800D6A28.z + 8.0f < ground) {
                D_800A52B8[view] -= D_800A52D0;
                PLACE_EYE();
                D_800D6A28.z += D_800A52A8[view];
            } else if (D_800D6A28.z < ground) {
                D_800A52A8[view] = (ground + 0.25f - D_800D6A28.z) * 0.25f + D_800A52A8[view] * 0.75;
            } else {
                D_800A52A8[view] *= 0.75f;
            }
        } else {
            D_800A52A8[view] *= 0.75f;
        }
    } else {
        PULL_IN();
        PLACE_EYE();
        RR_objInit(&o);
        o.x = D_800D6A28.x * 4.0f;
        o.y = D_800D6A28.y * 4.0f;
        o.z = D_800D6A28.z * 4.0f;
        if (RR_objUpdateGround(&o)) {
            ground = o.z * 0.25f;
        } else {
            ground = 3.4028235e38f;
        }
        if (D_800D6A28.z + 8.0f < ground) {
            PULL_IN();
            PLACE_EYE();
        } else if (D_800D6A28.z < ground) {
            D_800A52A8[view] = (ground + 0.25f - D_800D6A28.z) * 0.25f + D_800A52A8[view] * 0.75f;
        } else {
            D_800A52A8[view] *= 0.75f;
        }
    }
    D_800D6A28.z += D_800A52A8[view];
    D_800D69F8.x += at.x * RR_maxF(1.0f, D_800A5188[view] - D_800A52A8[view]) * zoom;
    D_800D69F8.y += at.y * RR_maxF(1.0f, D_800A5188[view] - D_800A52A8[view]) * zoom;
    D_800D69F8.z += at.z * RR_maxF(1.0f, D_800A5188[view] - D_800A52A8[view]) * zoom;
    D_800D6A18.x = D_800A4FD0.x;
    D_800D6A18.y = D_800A4FD0.y;
    D_800D6A18.z = D_800A4FD0.z;
    RR_vec3Sub(&D_800D69F8, &D_800D6A28, &D_800D69E8);
    if (r->unk7F6 == 0) {
        RR_vec3RotateAxis(&D_800D6A18, &D_800D6A08, &D_800D69E8, r->body.euler.x * 0.1f);
    } else {
        RR_vec3Copy(&D_800D6A18, &D_800D6A08);
    }
    for (p = D_800A1450; p != NULL; p = p->next) {
        if (!(p->model->flags & 1)) {
            r = p->owner.rider;
            i = r->racer->unk0;
            k = r->racer->bike;
            bi = k->inst;
            RR_vec3Sub(&r->point[1].unk40, &D_800D6A28, &D_800D6880[i]);
            p->lod_dist[g_view_current] = RR_vec3LengthSq(&D_800D6880[i]);
            RR_vec3Sub(&k->body.pos, &D_800D6A28, &D_800D6940[i]);
            bi->lod_dist[g_view_current] = RR_vec3LengthSq(&D_800D6940[i]);
            RR_instUpdateLod(p);
            RR_instUpdateLod(bi);
            s = g_view_far_scales[((Obj13 *)p->model->data)->unk12];
            RR_vec3Sub(&r->unk53C, &D_800D69F8, &D_800D6880[i]);
            RR_vec3Sub(&k->unk5DC, &D_800D69F8, &D_800D6940[i]);
            RR_vec3Scale(&D_800D6880[i], &D_800D6880[i], s);
            RR_vec3Scale(&D_800D6940[i], &D_800D6940[i], 100.0f);
        }
    }
    func_8007B50C(&D_800D6A28, &D_800D69F8, &D_800A4FDC);
    RR_viewCameraSet(&D_800D6A28, &D_800D69F8, &D_800D6A08, g_view_current);
    RR_compassDraw(view);
}

void RR_cameraSet(Vec3f *eye, Vec3f *at, Vec3f *up) {
    RR_vec3Copy(eye, &D_800D6A28);
    RR_vec3Copy(at, &D_800D69F8);
    RR_vec3Copy(up, &D_800D6A18);
    RR_vec3Sub(&D_800D69F8, &D_800D6A28, &D_800D69E8);
    func_8007B50C(&D_800D6A28, &D_800D69F8, &D_800A4FDC);
    RR_viewCameraSet(&D_800D6A28, &D_800D69F8, &D_800D6A18, g_view_current);
}

void RR_riderScenePlace(Rider *r, Vec4f *rot, Vec3f *pos) {
    Vec3f e;

    RR_vec3Copy(&r->point[1].unk40, pos);
    RR_vec3Sub(pos, &D_800A4FDC, pos);
    pos->z = r->unk550;
    e.z = r->body.euler.z;
    e.y = r->unk4AC;
    e.x = r->unk4B8;
    RR_eulerToQuat(&e, rot);
}

void RR_bikeScenePlace(Bike *k, Vec4f *rot, Vec3f *pos) {
    Rider *r = k->rider;

    RR_vec3Copy(&k->body.pos, pos);
    RR_vec3Sub(pos, &D_800A4FDC, pos);
    if (k->unk57C) {
        pos->z = r->unk550;
    } else {
        pos->z = k->wheel[0].z * 0.25f;
    }
}

void RR_ridersToScene(void) {
    Inst *p;
    Rider *r;
    Node *n;
    s32 i;
    u16 flags;

    p = D_800A1450;
    while (p != NULL) {
        flags = p->model->flags;
        if (!(flags & 1)) {
            r = p->owner.rider;
            i = r->racer->unk0;
            if (D_800D8570[i].unk24
                && g_view_far_scales[((Obj13 *)p->model->data)->unk12] * g_view_far_scales[((Obj13 *)p->model->data)->unk12]
                    * p->lod_dist[D_8009DBA8] < 268435008.0f) {
                p->model->flags = flags & ~1;
                RR_vec4Copy(&r->body.quat, &p->model->xform->rot);
                RR_vec3Copy(&D_800D6880[i], &p->model->xform->pos);
                n = D_800DAC50[i];
                RR_riderScenePlace(r, &n->xform->rot, &n->xform->pos);
                RR_vec3Sub(&n->xform->pos, &D_800D69F8, &n->xform->pos);
                RR_vec3Scale(&n->xform->pos, &n->xform->pos, g_view_far_scales[1]);
                n->xform->pos.z += 10.0f;
                if (n->xform->pos.z < -32000.0f) {
                    n->xform->pos.z = 0.0f;
                }
            } else {
                p->model->flags = flags | 1;
            }
        }
        p = p->next;
    }
}

void RR_bikesToScene(void) {
    Inst *p;
    Bike *k;
    Node *n;
    s32 i;
    u16 flags;

    p = D_800A1454;
    while (p != NULL) {
        flags = p->model->flags;
        if (!(flags & 1)) {
            k = p->owner.bike;
            i = k->racer->unk0;
            if (D_800D8570[i].unk24
                && g_view_far_scales[((Obj13 *)p->model->data)->unk12] * g_view_far_scales[((Obj13 *)p->model->data)->unk12]
                    * p->lod_dist[D_8009DBA8] < 268435008.0f) {
                p->model->flags = flags & ~1;
                RR_vec4Copy(&k->body.quat, &p->model->xform->rot);
                RR_vec3Copy(&D_800D6940[i], &p->model->xform->pos);
                n = D_800DAC88[i];
                RR_bikeScenePlace(k, &n->xform->rot, &n->xform->pos);
                RR_vec4Copy(&n->xform->rot, &n->xform->rot);
                RR_vec3Sub(&n->xform->pos, &D_800D69F8, &n->xform->pos);
                RR_vec3Scale(&n->xform->pos, &n->xform->pos, g_view_far_scales[1]);
                n->xform->pos.z += 10.0f;
                if (n->xform->pos.z < -32000.0f) {
                    n->xform->pos.z = 0.0f;
                }
                if (k->unk5BC != NULL) {
                    k->unk5B6 = 1;
                    RR_vec3Copy(&p->model->xform->pos, &k->unk5BC->xform->pos);
                    RR_vec4Copy(&p->model->xform->rot, &k->unk5BC->xform->rot);
                }
            } else {
                p->model->flags = flags | 1;
            }
        }
        p = p->next;
    }
}

void RR_propsToScene(void) {
    Inst *p;
    Prop *o;

    for (p = D_800A1458; p != NULL; p = p->next) {
        o = p->owner.prop;
        if (o->unk8) {
            p->model = p->lods[0];
            RR_vec4Copy(&o->body.quat, &p->model->xform->rot);
            RR_vec3Sub(&o->body.pos, &D_800D69F8, &p->model->xform->pos);
            RR_vec3Sub(&p->model->xform->pos, &D_800A4FDC, &p->model->xform->pos);
            RR_vec3Scale(&p->model->xform->pos, &p->model->xform->pos, 100.0f);
            if (RR_vec3LengthSq(&p->model->xform->pos) < 9000000.0f) {
                p->lod_dist[D_8009DBA8] = 0.0f;
                p->model->flags &= ~1;
                p->lod = 0;
            } else {
                p->lod_dist[D_8009DBA8] = 9000000.0f;
                p->lod = 1;
                p->model = p->lods[1];
                RR_vec4Copy(&o->body.quat, &p->model->xform->rot);
                RR_vec3Sub(&o->body.pos, &D_800D69F8, &p->model->xform->pos);
                RR_vec3Sub(&p->model->xform->pos, &D_800A4FDC, &p->model->xform->pos);
                RR_vec3Scale(&p->model->xform->pos, &p->model->xform->pos, 10.0f);
                if (RR_vec3LengthSq(&p->model->xform->pos) < 56250000.0f) {
                    p->model->flags &= ~1;
                } else {
                    p->lod_dist[D_8009DBA8] = 900000000.0f;
                    p->model->flags |= 1;
                }
            }
        } else {
            p->model->flags |= 1;
        }
    }
}

void RR_trafficToScene(void) {
    Inst *p;
    Traffic *t;

    for (p = D_800A145C; p != NULL; p = p->next) {
        t = p->owner.traffic;
        if (t->unk334) {
            p->lod = 0;
            RR_vec4Copy(&t->body.quat, &p->model->xform->rot);
            RR_vec3Sub(&t->body.pos, &D_800D69F8, &p->model->xform->pos);
            RR_vec3Sub(&p->model->xform->pos, &D_800A4FDC, &p->model->xform->pos);
            RR_vec3Scale(&p->model->xform->pos, &p->model->xform->pos, 10.0f);
            if (RR_vec3LengthSq(&p->model->xform->pos) < 268400000.0f) {
                p->model->flags &= ~1;
            } else {
                p->model->flags |= 1;
            }
        } else {
            p->model->flags |= 1;
        }
    }
}

void RR_linksToScene(void) {
    Inst *p;
    Link *l;

    for (p = D_800A1460; p != NULL; p = p->next) {
        l = p->owner.link;
        RR_vec4Copy(&l->rot, &p->model->xform->rot);
        RR_vec3Sub(&l->pos, &D_800D69F8, &p->model->xform->pos);
        RR_vec3Sub(&p->model->xform->pos, &D_800A4FDC, &p->model->xform->pos);
        RR_vec3Scale(&p->model->xform->pos, &p->model->xform->pos, 10.0f);
        if (RR_vec3LengthSq(&p->model->xform->pos) < 268400000.0f) {
            p->model->flags &= ~1;
        } else {
            p->model->flags |= 1;
        }
    }
}

// Places a node at pos, turned by rot; hides it when it is too far away.
void RR_nodeToScene(Node *n, Vec3f *pos, Vec4f *rot, s32 scale) {
    RR_vec4Copy(rot, &n->xform->rot);
    RR_vec3Sub(pos, &D_800D69F8, &n->xform->pos);
    RR_vec3Sub(&n->xform->pos, &D_800A4FDC, &n->xform->pos);
    RR_vec3Scale(&n->xform->pos, &n->xform->pos, g_view_far_scales[scale]);
    if (RR_vec3LengthSq(&n->xform->pos) < 268400000.0f) {
        n->flags &= ~1;
    } else {
        n->flags |= 1;
    }
}

// The same, turned towards the eye.
void RR_nodeToSceneFacing(Node *n, Vec3f *pos, Vec4f *rot, s32 scale) {
    RR_vec3Sub(pos, &D_800A4FDC, &n->xform->pos);
    RR_quatFromDir2(D_800D6A28.x - n->xform->pos.x, D_800D6A28.y - n->xform->pos.y, &n->xform->rot);
    RR_vec3Sub(&n->xform->pos, &D_800D69F8, &n->xform->pos);
    RR_vec3Scale(&n->xform->pos, &n->xform->pos, g_view_far_scales[scale]);
    if (RR_vec3LengthSq(&n->xform->pos) < 268400000.0f) {
        n->flags &= ~1;
    } else {
        n->flags |= 1;
    }
}

// Track position to scene position; false when it is too far away to draw.
s32 RR_posToScene(Vec3f *pos, Vec3f *out) {
    RR_vec3Sub(pos, &D_800D69F8, out);
    RR_vec3Sub(out, &D_800A4FDC, out);
    RR_vec3Scale(out, out, g_view_far_scales[2]);
    return RR_vec3LengthSq(out) < 268400000.0f;
}

void RR_instancesToScene(void) {
    RR_viewBasisFromCamera(g_view_current);
    RR_ridersToScene();
    RR_bikesToScene();
    RR_propsToScene();
    RR_trafficToScene();
    RR_linksToScene();
}

// Back to the normal camera in every view.
void RR_cameraResetModes(void) {
    s32 i;

    for (i = 0; i < D_800A656C; i++) {
        if (D_800D8570[i].unk8 >= 0) {
            D_800A4FC0 = -1;
            D_800A4FA0[D_800D8570[i].unk8] = 1;
        }
    }
}
