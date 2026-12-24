// Pausing the race (0x80074200 - 0x800743B4).
#include "common.h"
#include "bike.h"
#include "pad.h"
#include "state.h"

extern u16 D_800A2192;          // the clocks stand still
extern s32 D_800A74A4;          // the player who paused
extern u16 D_800A74A0;          // carry on
extern u16 D_800A7490;          // quit the race
extern u16 g_state_back_request;
extern s32 g_menu_input[4];
extern Racer D_800D8570[];

void RR_menuInputStartOnly(void);
void RR_menuInputUpdate(void);
void RR_screenAdjustRender(void);
void RR_stateRequest(s32 state);
s32 func_800585D4(s32 speed);

// Looks for a player pressing Start, or runs the pause menu. Returns whether the race is paused.
u16 func_80074200(void) {
    s32 i;
    Racer *r = D_800D8570;

    if (D_800A65A8 == 0) {
        RR_menuInputStartOnly();
        for (i = 0; i < 4; i++) {
            if (r[i].unk24 != 0 && r[i].unk26 == 0 && (g_menu_input[i] & 1)) {
                func_800585D4(0);
                func_8000B2D0();
                D_800A74A4 = i;
                D_800A65A8 = 1;
                D_800A2192 = 1;
                D_800A7490 = 0;
                g_state_back_request = 0;
                D_800A74A0 = 0;
                return D_800A65A8;
            }
        }
    } else {
        RR_menuInputUpdate();
        RR_screenAdjustRender();
    }
    D_800A2192 = D_800A65A8;
    if (g_state_back_request != 0) {
        D_800A65A8 = 0;
        D_800A2192 = 0;
    } else if (D_800A7490 != 0) {
        D_800A7490 = 0;
        D_800A65A8 = 0;
        g_state_back_request = 1;
        D_800A2192 = 0;
        RR_stateRequest(g_state_links[g_state].alt);
    } else if (D_800A74A0 != 0) {
        D_800A65A8 = 0;
        D_800A74A0 = 0;
        D_800A2192 = 0;
    }
    return D_800A65A8;
}

void func_80074390(void) {
    RR_stateRequest(17);
}

void func_800743AC(void) {
}
