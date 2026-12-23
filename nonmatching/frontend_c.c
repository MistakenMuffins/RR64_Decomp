// Best attempts for the asm functions in src/frontend_c.c.
//
// func_80024B9C (0x80024B9C): 2 of 199 instructions differ. Only the first branch: after
// the load, the ROM's "bnez a" goes to the second "beqz a" (delay slot nop); ours jumps
// past it and fills the slot from the target. Tried: early return, goto-free variants,
// testing the global, (u32) casts, nesting the second test; all the same.
//
// func_80024EB8 (0x80024EB8): the ROM starts with "mtc1 $a2, $fs0" (a copy of the third,
// float, argument) although the argument is never used and fs0 is then set to 100.0f in
// the loop's preheader; ours drops the copy, so everything after is one instruction off
// (95 of 294 by sncmp; the rest besides the prologue is the jump-table cases' load order
// and which of the two D_8009F6B4 addresses the loop keeps in a register). Needs a C
// switch, which tools/lnk2elf.py can't take yet: SN writes the jump table's words as
// patch type 0x08 (add PATCH_TYPES[0x08] = R_MIPS_32 to try it).
//
// RR_bikeStatsDraw (0x80025350): 9 of 220 differ. Computing sy first gives the ROM's
// register choice (sx $f20, y $f22, h $f24, bx $f26, sy $f28, w $f30) but loads the
// height before the width; computing sx first loads them in the ROM's order but moves
// sx to $f26. The last bar's width also goes to $f20 (sx's) in the ROM, $f30 in ours.

#include "common.h"

typedef struct {
    Vec3f pos;
    f32 rot[4];
} Xform;

typedef struct {
    u8 pad[0xC];
    Xform *xform;
} Model;

typedef struct {
    u8 pad[0xC];
    s32 unk_C;
} ActorInfo;

typedef struct Actor {
    u8 pad[4];
    ActorInfo *info;
    u8 pad8[0x20];
    Model *model;
    u8 pad2[0x10];
    struct Actor *next;
    s32 bike;
} Actor;

typedef struct {
    f32 radius;
    f32 unk_4;
    f32 height;
    u8 pad[0x80];
} BikeInfo;

extern Actor *D_800A1450;
extern Actor *D_800A1454;
extern BikeInfo D_8009F6B4[];
extern f32 D_8009EB24;
extern u32 g_frame_count;
void func_8000FF64(Model *m, s32 b);

extern Actor *D_800A1460;
extern f32 D_800A1818;

void func_80047BC0(void);
void func_80047C94(void);
void RR_envColorWhite(void);
void RR_viewSetLayout(s32 layout);
void func_80015CFC(s32 i, s32 border, u16 clear);
void func_80016374(s32 i);
void RR_viewSetFov(f32 fov);
void RR_viewSetFar(f32 far);
void RR_viewSetAspect(f32 aspect);
void RR_viewCameraSet(Vec3f *eye, Vec3f *at, Vec3f *up, s32 i);
void RR_viewBasisFromCamera(s32 i);
void RR_viewBuildMatrices(void);
void RR_eulerToQuat(Vec3f *e, f32 *q);
void RR_vec3Copy(Vec3f *src, Vec3f *dst);
void func_8000F9E8(Model *m, s32 b);
typedef struct SpriteBank SpriteBank;
extern s32 g_screen_width;
extern s32 g_screen_height;
extern SpriteBank *g_ui_sprites;
extern u16 D_8009E224;
extern u16 D_8009EB36;
extern u16 D_8009EB28;
extern f32 D_8009EB2C;
extern f32 D_8009EB30;
extern f32 D_800A4EF8;
extern f32 D_800A4EFC;
void RR_spriteDraw(SpriteBank *bank, u16 id, f32 x, f32 y, f32 z, s16 arg5, s16 arg6, f32 arg7,
                   f32 arg8, f32 arg9, f32 arg10, f32 arg11, f32 arg12, f32 arg13, f32 arg14,
                   f32 arg15, u16 arg16, u16 arg17);
void func_8002FAB8(f32 x, f32 y, f32 w, f32 h, f32 *rgba);
void func_80047A9C(void);
void func_800599B0(void);
void RR_vec3Zero(Vec3f *v);
f32 RR_angleDiff(f32 a, f32 b);
void func_80059DEC(Vec3f *v, f32 *q);

extern f32 g_legal_bg_color[4];

typedef struct {
    s32 unk_0;
    s32 bike;
} Unk800D8510;

extern Unk800D8510 D_800D8510;
extern char *D_8009DEB0[];
extern u8 D_8009E1F8[4];
extern u8 D_8009E208[4];
extern f32 D_8009E18C[4];
extern s8 D_8009DE30[][3];

void RR_textDraw(char *str, f32 x, f32 y, u8 *rgba, s32 mode, f32 scale);

void func_80024B9C(void) {
    Actor *a = D_800A1460;
    Actor *b;
    Actor *c;
    Actor *d;
    Vec3f pos;
    Vec3f euler;
    Vec3f at;
    Vec3f eye;
    Vec3f up;
    f32 ang;
    f32 zero;
    f32 r0;
    f32 a1;
    f32 a2;

    if (a == NULL) {
        func_80047BC0();
        func_80047C94();
        func_80047C94();
        func_80047C94();
        a = D_800A1460;
    }
    if (a != NULL) {
        b = a->next;
        zero = 0.0f;
        ang = D_800A1818 * 0.9f;
        c = b->next;
        d = c->next;
        pos.z = zero;
        pos.y = zero;
        pos.x = zero;
        up.x = zero;
        up.y = zero;
        up.z = 1.0f;
        at.x = zero;
        at.y = zero;
        at.z = zero;
        eye.y = zero;
        eye.z = 2.0f;
        RR_envColorWhite();
        RR_viewSetLayout(0);
        eye.x = 5.0f;
        func_80015CFC(0, 0, 0);
        func_80016374(0);
        RR_viewSetFov(40.0f);
        RR_viewSetFar(300.0f);
        RR_viewSetAspect(1.333f);
        RR_viewCameraSet(&eye, &at, &up, 0);
        RR_viewBasisFromCamera(0);
        RR_viewBuildMatrices();
        euler.x = zero;
        euler.y = zero;
        euler.z = -ang;
        RR_eulerToQuat(&euler, a->model->xform->rot);
        euler.z = ang + 1.5707964f;
        RR_eulerToQuat(&euler, b->model->xform->rot);
        euler.z = ang + 1.5707964f + 2.0941856f;
        RR_eulerToQuat(&euler, c->model->xform->rot);
        euler.z = ang + 1.5707964f + 4.18878f;
        RR_eulerToQuat(&euler, d->model->xform->rot);
        pos.x = zero;
        pos.y = zero;
        pos.z = -70.0f;
        RR_vec3Copy(&pos, &a->model->xform->pos);
        r0 = 90.0f;
        pos.x = __cosf(ang) * r0;
        pos.y = __sinf(ang) * r0;
        pos.z = -80.0f;
        RR_vec3Copy(&pos, &b->model->xform->pos);
        a1 = ang + 2.0941856f;
        pos.x = __cosf(a1) * r0;
        pos.y = __sinf(a1) * r0;
        pos.z = -80.0f;
        RR_vec3Copy(&pos, &c->model->xform->pos);
        a2 = ang + 4.18878f;
        pos.x = __cosf(a2) * r0;
        pos.y = __sinf(a2) * r0;
        pos.z = -80.0f;
        RR_vec3Copy(&pos, &d->model->xform->pos);
        func_8000F9E8(a->model, 0);
        func_8000F9E8(b->model, 0);
        func_8000F9E8(c->model, 0);
        func_8000F9E8(d->model, 0);
    }
}

void func_80024EB8(s32 n, s32 unused, f32 dist) {
    Vec3f offs[4];
    Vec3f rot;
    Vec3f at;
    Vec3f eye;
    Vec3f up;
    f32 aspect = 1.333f;
    Actor *a;
    Actor *b;
    s32 i;
    Xform *xa;
    Xform *xb;

    up.x = 0.0f;
    up.y = 0.0f;
    at.x = 0.0f;
    at.y = 0.0f;
    at.z = 0.0f;
    eye.y = 0.0f;
    eye.z = 0.0f;
    up.z = 1.0f;
    RR_envColorWhite();
    switch (n) {
        case -1:
            RR_viewSetLayout(1);
            aspect = 2.6666f;
            eye.x = 5.0f;
            offs[0].x = 0.0f;
            offs[0].y = 0.0f;
            offs[0].z = -100.0f;
            n = 1;
            break;
        case 1:
            RR_viewSetLayout(0);
            eye.x = 5.0f;
            offs[0].x = 0.0f;
            offs[0].y = 50.0f;
            offs[0].z = -100.0f;
            aspect = 1.333f;
            break;
        case 2:
            RR_viewSetLayout(1);
            aspect = 2.6666f;
            eye.x = 4.0f;
            offs[0].x = 0.0f;
            offs[0].y = 0.0f;
            offs[0].z = -80.0f;
            offs[1].x = 0.0f;
            offs[1].y = 0.0f;
            offs[1].z = -40.0f;
            break;
        case 3:
        case 4:
            RR_viewSetLayout(2);
            aspect = 1.3333f;
            eye.x = 5.0f;
            offs[0].x = 0.0f;
            offs[0].y = 20.0f;
            offs[0].z = -120.0f;
            offs[1].x = 0.0f;
            offs[1].y = -20.0f;
            offs[1].z = -120.0f;
            offs[2].x = 0.0f;
            offs[2].y = 20.0f;
            offs[2].z = -60.0f;
            offs[3].x = 0.0f;
            offs[3].y = -20.0f;
            offs[3].z = -60.0f;
            break;
    }
    a = D_800A1450;
    b = D_800A1454;
    for (i = 0; i < n; i++) {
        dist = 100.0f;
        func_80015CFC(i, 0, 0);
        func_80016374(i);
        RR_viewSetFov(40.0f);
        RR_viewSetFar(8.0f);
        RR_viewSetAspect(aspect);
        RR_viewCameraSet(&eye, &at, &up, i);
        RR_viewBasisFromCamera(i);
        RR_viewBuildMatrices();
        rot.x = 0.0f;
        rot.y = 0.0f;
        rot.z = g_frame_count * 0.01;
        RR_eulerToQuat(&rot, a->model->xform->rot);
        RR_eulerToQuat(&rot, b->model->xform->rot);
        RR_vec3Copy(&offs[i], &a->model->xform->pos);
        xb = b->model->xform;
        xa = a->model->xform;
        xb->pos.x = xa->pos.x + __cosf(rot.z) * D_8009F6B4[a->bike].radius * dist;
        xb = b->model->xform;
        xa = a->model->xform;
        xb->pos.y = xa->pos.y + __sinf(rot.z) * D_8009F6B4[a->bike].radius * dist;
        if (b->info->unk_C == 0) {
            b->model->xform->pos.z = a->model->xform->pos.z + D_8009F6B4[a->bike].height * dist + D_8009EB24 - 6.0f;
        } else {
            b->model->xform->pos.z = a->model->xform->pos.z + D_8009F6B4[a->bike].height * dist + D_8009EB24 + 3.0f;
        }
        func_8000F9E8(a->model, 0);
        func_8000FF64(b->model, 0);
        a = a->next;
        b = b->next;
    }
}

void RR_bikeStatsDraw(f32 x, f32 y) {
    f32 w;
    f32 bx;
    f32 h;
    f32 sy = g_screen_height / 240.0f;
    f32 sx = g_screen_width / 320.0f;
    RR_textDraw(D_8009DEB0[D_800D8510.bike], x - 5.0f, y - 24.0f, D_8009E1F8, 3, 0.9f);
    RR_textDraw("Acceleration", x, y, D_8009E208, 2, 1.0f);
    h = sy * 6.0f;
    w = D_8009DE30[D_800D8510.bike][0] * 0.7f * sx * sx;
    func_8002FAB8(x * sx, (y + 16.0f) * sy, w, h, D_8009E18C);
    bx = (x + 2.0f) * sx;
    func_8002FAB8(bx, (y + 18.0f) * sy, w, h, g_legal_bg_color);
    RR_textDraw("Handling", x, y + 26.0f, D_8009E208, 2, 1.0f);
    w = D_8009DE30[D_800D8510.bike][1] * 0.7f * sx * sx;
    func_8002FAB8(x * sx, (y + 42.0f) * sy, w, h, D_8009E18C);
    func_8002FAB8(bx, (y + 44.0f) * sy, w, h, g_legal_bg_color);
    RR_textDraw("Durability", x, y + 52.0f, D_8009E208, 2, 1.0f);
    w = D_8009DE30[D_800D8510.bike][2] * 0.7f * sx * sx;
    func_8002FAB8(x * sx, (y + 68.0f) * sy, w, h, D_8009E18C);
    func_8002FAB8(bx, (y + 70.0f) * sy, w, h, g_legal_bg_color);
}
