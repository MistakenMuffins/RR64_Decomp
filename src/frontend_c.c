// Bike screens (0x800247C4 - 0x800256C0), the third piece of the original front-end file:
// the bike preview (picture or turning 3D model), the model line-ups and the stats panel.
// Split off from frontend_b.c because RR_codeRewardRender and RR_optionsMenuRender (asm) and their
// rodata sit in between. The original file goes on past 0x800256C0 (asm).
#include "common.h"
#include "model.h"
#include "sprite.h"
#include "include_asm.h"

// The last constant of RR_optionsMenuRender (asm, before this piece). Defined here so this
// file's rodata starts 8-aligned and its double lands where the ROM has it.
const f32 D_80002718 = 98.0f;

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
void RR_eulerToQuat(Vec3f *e, Vec4f *q);
void RR_vec3Copy(Vec3f *src, Vec3f *dst);
void func_8000F9E8(Node *m, s32 b);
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
void RR_boxQueue(f32 x, f32 y, f32 w, f32 h, f32 *rgba);
void func_80047A9C(void);
void func_800599B0(void);
void RR_vec3Zero(Vec3f *v);
f32 RR_angleDiff(f32 a, f32 b);
void func_80059DEC(Vec3f *v, Vec4f *q);

// The bike preview: with D_8009E224 == 0 the bike's picture (sprite D_8009EB36) on two
// shadow bars; otherwise the 3D model on the menu background, turning towards
// D_800A4EF8. Loads the model first if D_800A1460 is still empty.
void RR_bikePreviewDraw(void) {
    f32 sx = 320.0f / g_screen_width;
    f32 sy = 240.0f / g_screen_height;
    f32 w;
    f32 h;
    f32 x;
    f32 y;
    f32 bw;
    f32 bh;
    Inst *a;
    Xform *xf;
    Vec3f pos[4]; // only pos[0] is used; the ROM's frame has room for four
    Vec3f rot;
    Vec3f at;
    Vec3f eye;
    Vec3f up;
    f32 rgba[4];

    if (D_8009E224 == 0) {
        w = sx * 120.0f;
        h = sy * 86.0f;
        x = sx * 190.0f;
        y = sy * 125.0f;
        bh = sy * 5.0f;
        bw = sx * 5.0f;
        rgba[0] = 0.0f;
        rgba[1] = 0.0f;
        rgba[2] = 0.0f;
        rgba[3] = 0.5f;
        RR_boxQueue(x + w * 0.5, y - h * 0.5 + bh, bw, h, rgba);
        RR_boxQueue(x - w * 0.5 + bw, y + h * 0.5, w - bw, bh, rgba);
        RR_spriteDraw(g_ui_sprites, D_8009EB36, x, y, 0.0f, 0, 0, 1.0f, 1.0f, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
        return;
    }
    a = D_800A1460;
    if (a == NULL) {
        func_80047A9C();
        a = D_800A1460;
        if (a == NULL) {
            return;
        }
    }
    if (D_8009E224 == 0) {
        RR_spriteDraw(g_ui_sprites, 0x23, sx * 220.0f, sy * 130.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
        return;
    }
    if (D_8009EB28) {
        func_800599B0();
        a = D_800A1460;
        D_8009EB28 = 0;
    }
    up.x = 0.0f;
    up.y = 0.0f;
    at.x = 0.0f;
    at.y = 0.0f;
    at.z = 0.0f;
    eye.y = 0.0f;
    up.z = 1.0f;
    eye.z = D_8009EB30;
    RR_envColorWhite();
    RR_viewSetLayout(0);
    pos[0].x = 0.0f;
    eye.x = D_8009EB2C;
    pos[0].y = 50.0f;
    pos[0].z = -100.0f;
    func_80015CFC(0, 0, 0);
    func_80016374(0);
    RR_viewSetFov(40.0f);
    RR_viewSetFar(300.0f);
    RR_viewSetAspect(1.333f);
    RR_viewCameraSet(&eye, &at, &up, 0);
    RR_viewBasisFromCamera(0);
    RR_viewBuildMatrices();
    rot.x = 0.0f;
    rot.y = 0.0f;
    rot.z = D_800A4EFC + RR_angleDiff(D_800A4EF8, D_800A4EFC) * 0.05f;
    xf = a->model->xform;
    D_800A4EFC = rot.z;
    RR_eulerToQuat(&rot, &xf->rot);
    RR_vec3Zero(&pos[0]);
    RR_vec3Copy(&pos[0], &a->model->xform->pos);
    func_8000F9E8(a->model, 0);
    func_80059DEC(&pos[0], &a->model->xform->rot);
}

// The four models of the D_800A1460 list, loaded first if it is still empty: the first in the
// middle, the other three on a circle around it, all turning with D_800A1818.
void func_80024B9C(void) {
    Inst *a;
    Inst *b;
    Inst *c;
    Inst *d;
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

    if (D_800A1460 == NULL) {
        func_80047BC0();
        func_80047C94();
        func_80047C94();
        func_80047C94();
    }
    a = D_800A1460;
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
        RR_eulerToQuat(&euler, &a->model->xform->rot);
        euler.z = ang + 1.5707964f;
        RR_eulerToQuat(&euler, &b->model->xform->rot);
        euler.z = ang + 1.5707964f + 2.0941856f;
        RR_eulerToQuat(&euler, &c->model->xform->rot);
        euler.z = ang + 1.5707964f + 4.18878f;
        RR_eulerToQuat(&euler, &d->model->xform->rot);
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

// Split-screen line-up of n bikes, each with a second model beside it (n = -1: one 2:1 view).
// Not matched: the ROM keeps the third (float) argument in $f20 for no visible use; see
// nonmatching/frontend_c.c.
INCLUDE_ASM("asm/nonmatchings/frontend_c", func_80024EB8);

// Name, then Acceleration / Handling / Durability bars of bike D_800D8510.bike at (x, y).
// Not matched: two float registers swapped; see nonmatching/frontend_c.c.
INCLUDE_ASM("asm/nonmatchings/frontend_c", RR_bikeStatsDraw);
