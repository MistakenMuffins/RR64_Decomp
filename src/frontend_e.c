// The front-end state dispatcher (0x8002F050 - 0x8002F364), the fifth piece of the original
// front-end file: the "No Controller" screen and the per-state switch that draws every menu
// screen. Split off from frontend_d.c because three big asm screens (RR_bikeShopRender,
// RR_gangShopRender, RR_screenAdjustRender) and their rodata sit in between. The original file
// goes on past 0x8002F364 (text and box helpers, asm).
#include "common.h"

extern s32 g_screen_width;
extern s32 g_screen_height;
extern s32 g_state;
extern u32 g_frame_count;
extern u16 g_intro_skip;
// osContInit's bit pattern (g_cont_pattern, bit n: controller n+1 present). Read through a
// fixed address: with the symbol egcs puts the %hi part in another register than the ROM does.
#define CONT_PATTERN (*(u8 *)0x800A98A0)
extern u8 D_8009E1F8[4];

void func_8002FAB8(f32 x, f32 y, f32 w, f32 h, f32 *rgba);
void RR_textDraw(char *str, f32 x, f32 y, u8 *rgba, s32 mode, f32 scale);
void RR_menuInputUpdate(void);
void func_8000B8BC(void);
void func_80058B14(void);
void func_80058CBC(void);
void func_8001F9F4(void);
void RR_introRender(void);
void RR_menuBackdropDraw(void);
void RR_levelWelcomeRender(void);
void RR_codeRewardRender(void);
void RR_optionsMenuRender(void);
void func_80022584(void);
void func_800226C8(void);
void func_80022780(void);
void func_800228C4(void);
void func_80022A08(void);
void func_80022B4C(void);
void RR_raceSetupRender(void);
void RR_gameSelectRender(void);
void RR_multiSetupRender(void);
void RR_levelMenuRender(void);
void RR_nameEntryRender(void);
void RR_bustedFineRender(void);
void RR_repairBillRender(void);
void RR_bustedCardRender(void);
void RR_wreckedCardRender(void);
void RR_gameOverRender(void);
void RR_bikeShopRender(void);
void RR_gangShopRender(void);

// The last constant of RR_screenAdjustRender (asm, before this piece). Defined here so this
// file's rodata (with the jump table) starts 8-aligned.
const f32 D_80003A38 = 0.82f;

// Black screen: "No Controller", "Please Power Off and Attach Controller".
void RR_noControllerRender(void) {
    f32 rgba[4];

    rgba[0] = rgba[1] = rgba[2] = 0.0f;
    rgba[3] = 1.0f;
    func_8002FAB8(0.0f, 0.0f, g_screen_width / 320.0f * 320.0f, g_screen_height / 240.0f * 240.0f,
                  rgba);
    RR_textDraw("No Controller", 60.0f, 80.0f, D_8009E1F8, 3, 1.0f);
    RR_textDraw("Please Power Off and Attach Controller", 60.0f, 120.0f, D_8009E1F8, 3, 0.65f);
}

// Reads the menu input, then draws the screen of the current state (the menu backdrop for
// states without one). State 1 is the boot intro, or "No Controller".
void RR_frontendRender(void) {
    RR_menuInputUpdate();
    switch (g_state) {
    case 1:
        if (!(CONT_PATTERN & 1)) {
            RR_noControllerRender();
            func_8000B8BC();
        } else {
            func_80058B14();
            if (g_intro_skip == 0) {
                RR_introRender();
                return;
            }
            func_80058CBC();
            func_8001F9F4();
        }
        g_frame_count = 21;
        break;
    case 8:
    case 17:
        func_80022584();
        break;
    case 27:
        func_800226C8();
        break;
    case 22:
        func_80022780();
        break;
    case 21:
    case 26:
    case 31:
        func_800228C4();
        break;
    case 32:
        RR_optionsMenuRender();
        break;
    case 33:
        RR_raceSetupRender();
        break;
    case 34:
        RR_gameSelectRender();
        break;
    case 35:
        RR_multiSetupRender();
        break;
    case 44:
        RR_nameEntryRender();
        break;
    case 45:
        RR_gangShopRender();
        break;
    case 46:
        RR_bikeShopRender();
        break;
    case 47:
        RR_levelMenuRender();
        break;
    case 48:
        RR_repairBillRender();
        break;
    case 49:
        RR_wreckedCardRender();
        break;
    case 50:
        RR_bustedFineRender();
        break;
    case 51:
        RR_bustedCardRender();
        break;
    case 52:
        func_80022B4C();
        break;
    case 53:
        func_80022A08();
        break;
    case 54:
        RR_gameOverRender();
        break;
    case 55:
        RR_levelWelcomeRender();
        break;
    case 56:
        RR_codeRewardRender();
        break;
    default:
        RR_menuBackdropDraw();
        break;
    }
}
