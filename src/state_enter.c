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
extern s32 D_8009EF5C;          // players
extern Vec3f D_800A50E4;
extern Vec3f D_800A50F0[];
extern Vec3f D_800A5120[];
extern f32 D_800A5150;
extern f32 D_800A5154;
extern f32 D_800A5158[4];
extern f32 D_800A5168[4];
extern f32 D_800A5178[4];
extern f32 D_800A5188[4];
extern Vec4f D_800A5198[];
extern Vec4f D_800A51D8[];
extern f32 D_800A5228[];
extern f32 D_800A5258[];
extern s32 D_800A657C[];        // racer shown in each view
extern s32 D_800A6684;
extern s32 D_800A74C0[4];
extern s32 D_800A74E0[4];
extern u16 D_800A7520[4];
extern Racer D_800D8570[];

void RR_randSeed(u32 seed);
f32 RR_angleWrap(f32 a);
void RR_eulerToQuat(Vec3f *e, Vec4f *q);
void RR_quatSlerp(f32 t, Vec4f *a, Vec4f *b, Vec4f *out);
void RR_quatRotate(Vec4f *q, Vec3f *v, Vec3f *out);
void RR_frontendRender(void);
void RR_spriteRenderQueue(void);
void RR_stateRequest(s32 state);
void func_80058C78(void);

// A camera mode with its height and distance swinging, and the C buttons moving D_800A50E4. Nothing calls it.
void func_800721D0(s32 view) {
    Vec3f eye;
    Vec3f at;
    Vec3f eye_dir;
    Vec3f at_dir;
    Vec4f at_q;
    Vec4f eye_q;
    f32 *height;
    f32 *dist;
    Rider *r = D_800D8570[D_800A657C[view]].rider;

    if (g_controller_buttons[0] & 1) {
        D_800A50E4.z -= 0.036f;
    } else if (g_controller_buttons[0] & 2) {
        D_800A50E4.z += 0.036f;
    }
    if (g_controller_buttons[0] & 8) {
        D_800A50E4.y -= 0.036f;
    } else if (g_controller_buttons[0] & 4) {
        D_800A50E4.y += 0.036f;
    }
    height = &D_800A5178[view];
    dist = &D_800A5158[view];
    *height = D_800A5178[0];
    *dist = D_800A5158[0];
    D_800A5188[view] = D_800A5178[view];
    D_800A5168[view] = D_800A5158[view];
    D_800A5258[view] = 0.1f;
    eye_dir.x = 1.0f;
    eye_dir.y = 0.0f;
    eye_dir.z = 0.0f;
    at_dir.x = 1.0f;
    at_dir.y = 0.0f;
    at_dir.z = 0.0f;
    eye.y = -RR_angleWrap(r->unk4AC * D_800A5154 + D_800A5228[view]);
    at.y = RR_angleWrap(r->unk4AC * D_800A5154);
    eye.z = RR_angleWrap(D_800A1818 + PI - r->body.euler.x * D_800A5150);
    at.z = RR_angleWrap(D_800A1818 - r->body.euler.x * D_800A5150);
    D_800A5188[view] = D_800A5178[view] * (__sinf(D_800A1818 * 0.1f) * 0.5f + 1.0f);
    D_800A5168[view] = D_800A5158[view] * (__cosf(D_800A1818 * 0.125f) * 0.5f + 1.0f);
    eye.x = 0.0f;
    at.x = 0.0f;
    RR_eulerToQuat(&eye, &eye_q);
    RR_quatSlerp(D_800A5258[view], &D_800A5198[view], &eye_q, &D_800A5198[view]);
    RR_eulerToQuat(&at, &at_q);
    RR_quatSlerp(D_800A5258[view], &D_800A51D8[view], &at_q, &D_800A51D8[view]);
    RR_quatRotate(&D_800A5198[view], &eye_dir, &D_800A50F0[view]);
    RR_quatRotate(&D_800A51D8[view], &at_dir, &D_800A5120[view]);
}

void RR_titleEnter(void) {
    RR_screenReset();
    D_800D7620.unk0 = NULL;
    func_80079130();
    D_800A658C = RR_eventListInit();
    g_title_frames = 0;
}

void RR_statsEnter(void) {
    RR_screenReset();
    RR_statLinesReset();
    if (g_state == 31) {
        D_800A666C = 0.8f;
    } else {
        D_800A666C = 0.9f;
    }
}

void RR_mainMenuEnter(void) {
    RR_screenReset();
    RR_randSeed(g_frame_count);
    func_80058C78();
    D_800A65A8 = 1;
}

void func_800725EC(void) {
    RR_screenReset();
    D_800A66B4 = -1;
    D_800A6684 = -1;
    D_800A65A8 = 1;
}

void func_80072628(void) {
    s32 i;

    RR_screenReset();
    D_800A74C0[0] = -1;
    D_800A74C0[1] = -1;
    D_800A74C0[2] = -1;
    D_800A74C0[3] = -1;
    D_800A6684 = -1;
    for (i = 0; i < 4; i++) {
        if (i < D_8009EF5C) {
            D_800A74E0[i] = 1;
            D_800A7520[i] = 1;
        } else {
            D_800A74E0[i] = 0;
            D_800A7520[i] = 0;
        }
    }
    D_800A65A8 = 1;
}

void RR_introTick(void) {
    if (g_intro_skip == 0) {
        D_800A658C = func_800792C4(D_800A1818, D_800A658C);
    }
}

void RR_menuTick(void) {
    D_800A658C = func_800792C4(D_800A1818, D_800A658C);
}

void RR_menuRender(void) {
    RR_frontendRender();
    RR_spriteRenderQueue();
    RR_boxQueueFlush();
    RR_fontLoadSmall();
    RR_textQueueDraw();
}

void func_80072778(void) {
}

void func_80072780(void) {
    RR_stateRequest(1);
}
