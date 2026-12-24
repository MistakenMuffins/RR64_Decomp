// Loading a race (0x80073A70 - 0x80074098): the "Get Ready..." screen and its hooks.
#include "common.h"
#include "path.h"
#include "race.h"
#include "state.h"
#include "pad.h"
#include "text.h"
#include "world.h"

extern u16 D_800A6890;          // loaded
extern s32 D_800A54D8;          // buttons that pick the next weapon
extern s32 D_800A54DC;
extern s32 D_800A54E0;          // buttons held together for a special move
extern s32 D_800A64D8;          // track
extern s32 D_800A64DC;
extern s32 D_8009EAE4;          // game mode from the menu
extern Route D_800D7690;        // the race's route
extern f32 (*D_800A4EB8)[3];    // the track map's dots
extern s32 g_screen_width;
extern s32 g_screen_height;
extern u8 D_8009E208[4];
extern f32 D_8009E1AC[4];       // panel colour
extern f32 g_legal_bg_color[4];

void func_80066040(void);
void RR_pathBuild(void);
void func_80068A98(Route *r);
void func_80069B6C(void);
void func_80069FE4(void);
f32 func_800696E0(Route *r);
void RR_boxQueue(f32 x, f32 y, f32 w, f32 h, f32 *rgba);
void RR_buttonHintsDraw(char *a, char *b, char *c);
void RR_stateAdvance(void);
void func_8000B4E0(void);
void func_8000BAE0(void);
void RR_trackRoadsLoad(void);
void RR_trackRoadsFree(void);
s32 RR_roadNodeNearest(Vec3f *p, s32 *dir);
f32 RR_roadNodeT(Vec3f *p, s32 node, s32 dir);
void RR_heapFree(s32 heap, void *p);

void RR_raceLoadUpdate(void) {
    if (g_state_frames == 9) {
        func_80068A98(D_800D7620.unk0);
        D_800A6890 = 1;
    } else if (g_state_frames == 7) {
        func_80066040();
        RR_pathBuild();
    } else if (g_state_frames == 8) {
        func_80069B6C();
        func_80069FE4();
    }
}

void RR_raceLoadRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    f32 x;
    f32 y;

    if (g_state != 8) {
        x = 48.0f;
        y = 104.0f;
        RR_textDrawEx("If you wish to use the Rumble Pak", sx * x, sy * y, D_8009E208[0], D_8009E208[1],
                      D_8009E208[2], D_8009E208[3], 0, 0, 0, 0, 2, 0, 1, 1.0f);
        y += 16.0f;
        RR_textDrawEx("insert it into the Controller now.", sx * x, sy * y, D_8009E208[0], D_8009E208[1],
                      D_8009E208[2], D_8009E208[3], 0, 0, 0, 0, 2, 0, 1, 1.0f);
        RR_boxQueue(sx * 45.0f, sy * 100.0f, sx * 230.0f, sy * 38.0f, D_8009E1AC);
    } else {
        RR_boxQueue(sx * 0.0f, sy * 0.0f, sx * 320.0f, sy * 240.0f, g_legal_bg_color);
    }
    if (D_800A6890 == 0) {
        RR_textDrawEx("Get Ready...", sx * 215.0f, sy * 206.0f, D_8009E208[0], D_8009E208[1], D_8009E208[2],
                      D_8009E208[3], 0, 0, 0, 0, 2, 0, 1, 1.0f);
    } else {
        RR_buttonHintsDraw(NULL, NULL, " START RACE");
    }
    if (g_state != 8) {
        if (D_800A6890 != 0 && (g_menu_buttons[0] & 0x9000)) {
            RR_stateAdvance();
            func_8000BAE0();
            func_8000B4E0();
            func_8000BAE0();
        }
    } else if (D_800A6890 != 0) {
        RR_stateAdvance();
    }
}

void RR_raceLoadEnter(void) {
    s32 unused[4];              // inferred: the ROM's stack frame has 16 bytes that nothing uses

    D_800A54D8 = 8;
    D_800A54DC = 0x4010;
    D_800A54E0 = 5;
    RR_trackRoadsLoad();
    D_800A6890 = 0;
    D_800A64D8 = D_800A64DC;
    D_800D7690 = D_800A6524[D_800A64DC];
    D_800D7620.unk0 = &D_800D7690;
    D_800D7620.reverse = 0;
    D_800D7620.end = RR_roadNodeNearest(&D_800D7690.finish, &D_800D7620.unk4);
    D_800D7620.unk18 = RR_roadNodeT(&D_800D7620.unk0->finish, D_800D7620.end, D_800D7620.unk4);
    D_800D7620.unk50 = 0.0f;
    D_800D7620.unk54 = 0.0f;
    D_800D7620.unk44 = 0;
    D_800D7620.leader = 0;
    D_800D7620.unk4C = 0;
    D_800D7620.perps = 0;
    D_800D7620.unk28 = 0;
    D_800D7620.unk3C = 0;
    D_800D7620.unk40 = 0;
    D_800D7620.unk30 = 0;
    D_800D7620.unk34 = 0;
    D_800D7620.unk38 = 0;
    D_800D7620.unkC = 0.0f;
    D_800D7620.unk64 = 0;
    D_800D7620.unk68 = 0;
    D_800D7620.unk58 = 0;
    D_800D8520.mode = D_8009EAE4;
    switch (D_800D8520.mode) {
    case 7:
        D_800D7620.unk5A = 1;
        D_800D7620.unk5E = 0;
        D_800D7620.unk5C = 1;
        D_800D7620.unk60 = 0;
        break;
    case 6:
        D_800D7620.unk5A = 1;
        D_800D7620.unk5E = 1;
        D_800D7620.unk5C = 1;
        D_800D7620.unk60 = 0;
        break;
    case 5:
    case 8:
        D_800D7620.unk5A = 0;
        D_800D7620.unk5E = 1;
        D_800D7620.unk5C = 1;
        D_800D7620.unk60 = 1;
        break;
    case 2:
    case 3:
    case 4:
        D_800D7620.unk5A = 1;
        D_800D7620.unk5E = 1;
        D_800D7620.unk5C = 0;
        D_800D7620.unk60 = 1;
        break;
    case 1:
    default:
        D_800D7620.unk5A = 0;
        D_800D7620.unk5E = 1;
        D_800D7620.unk5C = 0;
        D_800D7620.unk60 = 1;
        break;
    }
    D_800D7620.unkC = func_800696E0(D_800D7620.unk0);
}

void RR_raceLoadExit(void) {
    if (D_800A4EB8 != NULL) {
        RR_heapFree(0, D_800A4EB8);
        D_800A4EB8 = NULL;
    }
    RR_trackRoadsFree();
    func_8007AB74(0);
    if (D_800D7620.reverse) {
        func_8007C0F8(0, D_800D7620.unk0->finish.x, D_800D7620.unk0->finish.y, 1, 1);
    } else {
        func_8007C0F8(0, D_800D7620.unk0->start.x, D_800D7620.unk0->start.y, 1, 1);
    }
    D_800A65C2 = 0;
    g_frame_count++;
}
