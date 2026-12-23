// Front-end screens (0x8002C13C - 0x800301FC), the last piece of the original front-end file:
// the end-of-race screens (busted fine, repair bill, "Busted" / "Wrecked" / "Game Over"), the gang
// bike-range tests, the bike shops, the pause menu, the "No Controller" screen and the per-state
// switch that draws every menu screen. Then the button hints at the bottom of the menus, the box
// queue, RR_rectFill and the button-glyph string drawer. Split off from frontend_c.c because three
// big asm screens (RR_multiSetupRender .. RR_nameEntryRender) and their rodata sit in between.
#include "common.h"
#include "frontend.h"
#include "gfx.h"
#include "menu.h"
#include "model.h"
#include "race.h"
#include "sound.h"
#include "sprite.h"
#include "state.h"
#include "text.h"

// A filled box waiting in the box queue (RR_boxQueue).
typedef struct {
    f32 x, y, w, h;
    f32 rgba[4];
} BoxCmd;

extern s32 g_screen_width;
extern s32 g_screen_height;
extern SpriteBank *g_ui_sprites;
extern s32 g_menu_input[4];
extern s32 D_800A68A0[]; // repair cost per level
extern s32 D_800A68B4[]; // fine per level
extern s32 D_8009F05C;   // which cop picture (1 or 2), 0 = pick one
extern Vec2f D_8009E108; // cop picture position
extern Vec2f D_8009E110; // panel position
extern Vec2f D_8009E118; // panel size
extern Vec2f D_8009E120; // text position
extern f32 D_8009E1AC[4]; // panel colour
extern u8 D_8009E1EC[4];
extern u8 D_8009E1F8[4];
extern u8 D_8009E208[4];
extern char D_800016FC[]; // " CONTINUE" (frontend_b.c)
extern char D_800031D4[]; // " EXIT"
extern char D_80002384[]; // " "
extern f32 D_8009ECB4;
extern s32 D_8009F070;          // shop page: 0 = the bikes, 1 = the gang's words
extern s32 D_800A66B0;          // bike shown, index in the level's list
extern s32 D_800A66B8[];        // bikes for sale per level
extern Unk800D8510 *D_800A6854[]; // the lists
extern s32 D_8009F400[];
extern u32 D_8009F670[];        // skin per player
extern s32 D_8009F660[];
extern s32 D_8009F5D8[];
extern u16 D_8009EAE8;          // the skin was picked by hand
extern u8 D_8009DE90[];         // default skin per bike
extern Bike *D_800D13C8;
extern Rider *D_800D1300;
extern Vec3f D_8009F060;
extern f32 D_8009F06C;
extern s32 D_8009E128;          // menu cursor
extern CheatFlags D_800A77C8;
extern s32 D_800A6620[][2];
extern s32 D_800A6680;
extern s32 D_800A73F8[];        // races per level
extern s32 D_800A17F4;
extern u8 g_pulse_color[4];
extern u8 D_8009E1F4[4];
extern f32 D_8009E13C[4];
extern f32 D_8009E14C[4];
extern char D_80002620[]; // "High Res"
extern char D_8000262C[]; // "%d"
extern s32 D_8009F24C;          // pause menu page
extern u16 D_8009F248;          // the page adjusts the camera with the C buttons
extern MenuLine D_8009F074[];
extern MenuLine D_8009F104[];
extern MenuLine D_8009F194[];
extern s32 D_800A74A4;          // the player who paused
extern u16 D_800A74A0;
extern u16 D_800A7490;
extern s32 D_8009CC4C;
extern s32 D_8009CCB4;
extern u32 D_8009CC54;          // resolution: 0 normal, 1 wide, 2 letterbox, 3 high
extern s32 D_8009CC58;          // brightness
extern s32 D_8009CD6C;
extern s32 D_800D5C6C;          // music volume, 0 - 10
extern s32 D_800A4F24;
extern u16 g_low_memory;
extern s32 D_800B1A20;
extern s32 D_8009DB2C;
extern u16 g_intro_skip;
extern u8 g_cont_pattern;    // osContInit's bit pattern (bit n: controller n+1 present)
extern BoxCmd *g_box_queue_top;
extern BoxCmd g_box_queue[];
extern f32 D_8009E15C[4];
extern f32 D_8009E16C[4];
extern f32 D_8009E17C[4];
extern u8 D_8009E200[4];
extern f32 D_8009E210;
extern f32 D_8009E214;
extern f32 D_8009E21C;
extern f32 D_8009E220;
extern char D_800025F8[]; // "A" (in an earlier piece's rodata)

void RR_spriteDraw(SpriteBank *bank, u16 id, f32 x, f32 y, f32 z, s16 arg5, s16 arg6, f32 arg7,
                   f32 arg8, f32 arg9, f32 arg10, f32 arg11, f32 arg12, f32 arg13, f32 arg14,
                   f32 arg15, u16 arg16, u16 arg17);
void RR_boxQueue(f32 x, f32 y, f32 w, f32 h, f32 *rgba);
void RR_buttonHintsDraw(char *a, char *b, char *c);
void RR_stateAdvance(void);
void RR_stateRequest(s32 state);
s32 RR_randI(s32 n);
s32 sprintf(char *buf, const char *fmt, ...);
s32 RR_wrapI(s32 x, s32 lo, s32 hi);
void RR_colorCopy(u8 *dst, u8 *src);
void RR_colorPulse(f32 *a, f32 *b);
void RR_bikeStatsDraw(f32 x, f32 y);
void RR_instListFree(Inst *list);
void func_800470F0(Bike *o, s32 arg1, s32 skin, u32 kind);
s32 func_80046F68(Rider *o, s32 arg1, u32 kind);
void func_8005F420(s32 level, u16 arg1);
s32 RR_bikeIsThrasher(u32 bike);
s32 RR_bikeIsRumbler(u32 bike);
void func_80058D0C(void);
void func_80058D2C(void);
void RR_cameraResetZoom(s32 player);
u32 strlen(const char *s);
void RR_rectFill(f32 x, f32 y, f32 w, f32 h, f32 *rgba);
f32 RR_clampF(f32 x, f32 min, f32 max);
void RR_menuInputUpdate(void);
void func_8000B8BC(void);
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

// Busted: one of two cop pictures, the fine for this level and what's left; A or Start goes
// on, or to state 0x36 when the money ran out.
void RR_bustedFineRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    char line1[40];
    char line2[40];
    char line3[40];

    RR_spriteDraw(g_ui_sprites, 0x23, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    RR_spriteDraw(g_ui_sprites, 0x2A, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    RR_boxQueue(D_8009E110.x, D_8009E110.y, D_8009E118.x, D_8009E118.y, D_8009E1AC);
    if (D_8009F05C == 0) {
        s32 roll = RR_randI(100);
        s32 pic = 2;
        if (roll < 50) {
            pic = 1;
        }
        D_8009F05C = pic;
    }
    if (D_8009F05C == 1) {
        RR_spriteDraw(g_ui_sprites, 0x20, D_8009E108.x * sx, D_8009E108.y * sy, 0.0f, 0, 0, sx,
                      sy, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    } else if (D_8009F05C == 2) {
        RR_spriteDraw(g_ui_sprites, 0x21, D_8009E108.x * sx, D_8009E108.y * sy, 0.0f, 0, 0, sx,
                      sy, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    }
    sprintf(line1, "You're busted!");
    sprintf(line2, "Fine: $%ld", D_800A68B4[D_800D6A40.level]);
    if (D_800D6A40.money >= 0) {
        sprintf(line3, "You have $%ld left", D_800D6A40.money);
    } else {
        sprintf(line3, "Too bad you can't pay it!");
    }
    RR_textDraw(line1, D_8009E120.x, D_8009E120.y, D_8009E208, 2, 1.0f);
    RR_textDraw(line2, D_8009E120.x, D_8009E120.y + 21.0f, D_8009E1EC, 3, 1.0f);
    RR_textDraw(line3, D_8009E120.x, D_8009E120.y + 48.0f, D_8009E208, 2, 1.0f);
    RR_buttonHintsDraw(0, 0, D_800016FC);
    if (g_menu_input[0] & 5) {
        if (D_800D6A40.money >= 0) {
            RR_stateAdvance();
        } else {
            RR_stateRequest(0x36);
        }
    }
}

// Wrecked: the mechanic (sprite 0x22) and the repair bill for this level; A or Start goes
// on, or to state 0x36 when the money ran out.
void RR_repairBillRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    char line1[40];
    char line2[40];
    char line3[40];

    RR_spriteDraw(g_ui_sprites, 0x23, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    RR_spriteDraw(g_ui_sprites, 0x2B, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    RR_boxQueue(D_8009E110.x, D_8009E110.y, D_8009E118.x, D_8009E118.y, D_8009E1AC);
    RR_spriteDraw(g_ui_sprites, 0x22, D_8009E108.x * sx, D_8009E108.y * sy, 0.0f, 0, 0, sx, sy,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    sprintf(line1, "I can fix anything!");
    sprintf(line2, "Parts and Labor: $%ld", D_800A68A0[D_800D6A40.level]);
    if (D_800D6A40.money >= 0) {
        sprintf(line3, "You have $%ld left", D_800D6A40.money);
    } else {
        sprintf(line3, "Too bad you can't pay!");
    }
    RR_textDraw(line1, D_8009E120.x, D_8009E120.y, D_8009E208, 2, 1.0f);
    RR_textDraw(line2, D_8009E120.x, D_8009E120.y + 21.0f, D_8009E1EC, 3, 0.9f);
    RR_textDraw(line3, D_8009E120.x, D_8009E120.y + 48.0f, D_8009E208, 2, 1.0f);
    RR_buttonHintsDraw(0, 0, D_800016FC);
    if (g_menu_input[0] & 5) {
        if (D_800D6A40.money >= 0) {
            RR_stateAdvance();
        } else {
            RR_stateRequest(0x36);
        }
    }
}

// "Busted" card over the menu frame (sprites 0x12/0x13); A or Start goes on.
void RR_bustedCardRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    if (g_menu_input[0] & 5) {
        RR_stateAdvance();
    }
    RR_textDraw("Busted", 108.0f, 106.0f, D_8009E1F8, 3, 1.5f);
    RR_buttonHintsDraw(0, 0, D_800016FC);
    RR_spriteDraw(g_ui_sprites, 0x12, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    RR_spriteDraw(g_ui_sprites, 0x13, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
}

// "Wrecked" card, the same as RR_bustedCardRender.
void RR_wreckedCardRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    if (g_menu_input[0] & 5) {
        RR_stateAdvance();
    }
    RR_textDraw("Wrecked", 104.0f, 106.0f, D_8009E1F8, 3, 1.5f);
    RR_buttonHintsDraw(0, 0, D_800016FC);
    RR_spriteDraw(g_ui_sprites, 0x12, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    RR_spriteDraw(g_ui_sprites, 0x13, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
}

// "Game Over" on the menu backdrop (0x23/0x24) with " BUMMER" below; A or Start goes on.
void RR_gameOverRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    RR_spriteDraw(g_ui_sprites, 0x23, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    RR_spriteDraw(g_ui_sprites, 0x24, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    RR_textDraw("Game Over", 100.0f, 106.0f, D_8009E1F8, 3, 1.5f);
    RR_buttonHintsDraw(0, 0, " BUMMER");
    if (g_menu_input[0] & 5) {
        RR_stateAdvance();
    }
}

// Bikes 0-11: the ones the Thrashers offer to sponsor (see RR_bikeShopRender).
s32 RR_bikeIsThrasher(u32 bike) {
    return bike < 12;
}

// Bikes 12-23: the Rumblers' range.
s32 RR_bikeIsRumbler(u32 bike) {
    return bike - 12 < 12;
}

// The bike shop: turn through the level's bikes and outfits, buy one with A or Start, B leaves.
// Then the gang of the new bike's range asks the player to join, rejoin or switch, for dues.
// The two labels it picks for the choice are never shown: it always draws "Join" / "Go Solo".
void RR_bikeShopRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    char cost[16];
    char money[24];
    u8 color1[4];
    u8 color2[4];
    char line1[40];
    char line2[40];
    char line3[40];
    char line4[40];
    char yes[16];
    char no[16];
    s32 unlocked = 1;
    s32 level;
    s32 i;
    s32 pic;
    s32 gang;
    s32 dues;
    s32 type;

    RR_spriteDraw(g_ui_sprites, 0x23, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0xC10, 0);
    RR_spriteDraw(g_ui_sprites, 0x26, sx * 227.5f, sy * 37.0f, D_8009ECB4, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x410, 0);
    if (D_8009F070 == 0) {
        RR_spriteDraw(g_ui_sprites, 0x25, sx * 195.0f, sy * 143.0f, D_8009ECB4, 0, 0, sx, sy, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x410, 0);
        level = D_800D6A40.level + 1;
        if (level == 5) {
            level = 6;
        }
        if (D_800A66B0 < 0) {
            D_800A66B0 = D_800A66B8[level] - 1;
        } else if (D_800A66B0 >= D_800A66B8[level]) {
            D_800A66B0 = 0;
        }
        D_800D8510 = D_800A6854[level][D_800A66B0];
        D_8009F400[0] = D_8009F670[0];
        D_8009F660[0] = D_800D8510.bike;
        D_8009F5D8[0] = D_800D8510.bike;
        if (D_8009EAE8 == 0) {
            D_8009F670[0] = D_8009DE90[D_800D8510.bike];
        }
        D_800D13C8->unk5BC = NULL;
        if (D_800A1450 != NULL) {
            RR_instListFree(D_800A1450);
            D_800A1450 = NULL;
        }
        if (D_800A1454 != NULL) {
            RR_instListFree(D_800A1454);
            D_800A1454 = NULL;
        }
        func_800470F0(D_800D13C8, 0, D_8009F670[0], D_800D8510.bike);
        if (func_80046F68(D_800D1300, 0, D_800D8510.bike)) {
            func_80024EB8(1, &D_8009F060, D_8009F06C);
        }
        sprintf(cost, "$%ld", D_800D8510.price);
        sprintf(money, "$%ld", D_800D6A40.money);
        RR_textDrawEx("Cost", sx * 185.0f, sy * 70.0f, D_8009E208[0], D_8009E208[1], D_8009E208[2],
                      D_8009E208[3], 0, 0, 0, 255, 2, 1, 1, 1.0f);
        RR_textDraw(cost, 210.0f, 82.0f, D_8009E1EC, 3, 1.0f);
        RR_textDrawEx("You have", sx * 45.0f, sy * 156.0f, D_8009E208[0], D_8009E208[1],
                      D_8009E208[2], D_8009E208[3], 0, 0, 0, 255, 2, 1, 1, 1.0f);
        RR_textDraw(money, 50.0f, 176.0f, D_8009E1EC, 3, 1.0f);
        RR_bikeStatsDraw(40.0f, 56.0f);
        for (i = 0; i < D_800A66B8[level]; i++) {
            if (D_800D6A40.money >= D_800A6854[level][i].price) {
                break;
            }
        }
        if (i == D_800A66B8[level]) {
            RR_textDraw("You need more money!", 128.0f, 114.0f, D_8009E1F8, 2, 1.0f);
            RR_textDraw("Go back and win", 128.0f, 128.0f, D_8009E1F8, 2, 1.0f);
            RR_textDraw("more races to", 128.0f, 142.0f, D_8009E1F8, 2, 1.0f);
            RR_textDraw("upgrade your bike.", 128.0f, 156.0f, D_8009E1F8, 2, 1.0f);
            RR_boxQueue(126.0f, 112.0f, 141.0f, 60.0f, D_8009E1AC);
        }
        RR_buttonHintsDraw(NULL, D_800031D4, " BUY");
        if (g_menu_input[0] & 2) {
            RR_stateRequest(0x2F);
            D_8009E128 = 0;
            D_8009EAE8 = 0;
        } else if (g_menu_input[0] & 5) {
            if (D_800D6A40.money >= D_800D8510.price) {
                D_800D6A40.money -= D_800D8510.price;
                D_800D6A40.bike = D_800D8510.bike;
                D_800D6A40.skin = D_8009F670[0];
                if (D_800D6A40.gang == 8 || D_800D6A40.gang == 5 || D_800D6A40.gang == 6) {
                    if (D_800D6A40.bike < 12) {
                        D_800D6A40.gang = 5;
                    } else if (D_800D6A40.bike - 12 < 12) {
                        D_800D6A40.gang = 6;
                    }
                }
                D_8009F070 = 1;
            }
            D_8009E128 = 0;
        } else if (g_menu_input[0] & 0x40) {
            D_800A66B0++;
        } else if (g_menu_input[0] & 0x20) {
            D_800A66B0--;
        }
        if (g_menu_input[0] & 8) {
            D_8009EAE8 = 1;
            if (D_800A77C8.unk10) {
                D_8009F670[0] = RR_wrapI(D_8009F670[0] + 1, 0, 0x2C);
            } else {
                D_8009F670[0] = RR_wrapI(D_8009F670[0] + 1, 0, 0x27);
            }
        } else if (g_menu_input[0] & 0x10) {
            D_8009EAE8 = 1;
            if (D_800A77C8.unk10) {
                D_8009F670[0] = RR_wrapI(D_8009F670[0] - 1, 0, 0x2C);
            } else {
                D_8009F670[0] = RR_wrapI(D_8009F670[0] - 1, 0, 0x27);
            }
        }
        if (D_8009F670[0] > D_800A17F4 - 1) {
            D_8009F670[0] = 0;
        }
        D_8009E128 = 0;
    } else {
        dues = 0;
        gang = 0;
        pic = 0;
        switch (D_800D6A40.gang) {
        case 5:
        case 6:
        case 8:
            dues = 100;
            if (RR_bikeIsThrasher(D_800D6A40.bike)) {
                pic = 0x1C;
                gang = 1;
                sprintf(line1, "\"We've got your back");
                sprintf(line2, "if you join up.\"");
                sprintf(line3, "Join the Thrashers?");
            } else {
                pic = 0x1D;
                gang = 3;
                sprintf(line1, "\"You're either with us,");
                sprintf(line2, "or you're against us.");
                sprintf(line3, "Join the Rumblers?");
            }
            sprintf(line4, "Dues: $%d (You have $%d)", dues, D_800D6A40.money);
            sprintf(yes, "Join");
            sprintf(no, "Go Solo");
            break;
        case 1:
        case 2:
            if (RR_bikeIsThrasher(D_800D6A40.bike)) {
                pic = 0x1C;
                gang = 1;
                dues = 80;
                sprintf(line1, "\"Stay with us: The crew's");
                sprintf(line2, "got to stick together!\"");
                sprintf(line3, "Rejoin the Thrashers?");
                sprintf(line4, "Dues: $%d (You have $%d)", dues, D_800D6A40.money);
                sprintf(yes, "Rejoin");
                sprintf(no, "Go Solo");
            } else {
                pic = 0x1D;
                gang = 3;
                dues = 120;
                sprintf(line1, "\"Who needs those punks when");
                sprintf(line2, "you can ride with us?\"");
                sprintf(line3, "Join the Rumblers?");
                sprintf(line4, "Dues: $%d (You have $%d)", dues, D_800D6A40.money);
                sprintf(yes, "Switch");
                sprintf(no, "Go Solo");
            }
            break;
        case 3:
        case 4:
            if (RR_bikeIsRumbler(D_800D6A40.bike)) {
                pic = 0x1D;
                gang = 3;
                dues = 80;
                sprintf(line1, "\"You're welcome to keep");
                sprintf(line2, "riding with us.\"");
                sprintf(line3, "Rejoin the Rumblers?");
                sprintf(line4, "Dues: $%d (You have $%d)", dues, D_800D6A40.money);
                sprintf(yes, "Rejoin");
                sprintf(no, "Go Solo");
            } else {
                pic = 0x1C;
                gang = 1;
                dues = 120;
                sprintf(line1, "\"Better ditch those fools");
                sprintf(line2, "and come over to our crew.\"");
                sprintf(line3, "Join the Thrashers?");
                sprintf(line4, "Dues: $%d (You have $%d)", dues, D_800D6A40.money);
                sprintf(yes, "Switch");
                sprintf(no, "Go Solo");
            }
            break;
        }
        RR_boxQueue(D_8009E110.x, D_8009E110.y, D_8009E118.x, D_8009E118.y, D_8009E1AC);
        RR_spriteDraw(g_ui_sprites, pic, D_8009E108.x * sx, D_8009E108.y * sy, 0.0f, 0, 0, sx, sy,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
        RR_textDraw(line1, D_8009E120.x, D_8009E120.y, D_8009E208, 2, 0.9f);
        RR_textDraw(line2, D_8009E120.x, D_8009E120.y + 16.0f, D_8009E208, 2, 0.9f);
        RR_textDraw(line3, D_8009E120.x, D_8009E120.y + 32.0f, D_8009E208, 2, 1.0f);
        RR_textDraw(line4, D_8009E120.x, D_8009E120.y + 49.0f, D_8009E208, 2, 0.85f);
        if (g_menu_input[0] & 0x18) {
            D_8009E128 ^= 1;
        }
        if (D_8009E128 == 0) {
            if (D_800D6A40.money >= dues) {
                RR_colorCopy(color1, g_pulse_color);
                RR_colorCopy(color2, D_8009E208);
            } else {
                RR_colorCopy(color1, D_8009E1F4);
                RR_colorCopy(color2, D_8009E208);
                D_8009E128 = 1;
            }
        } else {
            RR_colorCopy(color1, D_8009E208);
            RR_colorCopy(color2, g_pulse_color);
        }
        RR_colorPulse(D_8009E13C, D_8009E14C);
        RR_textDraw("Join", 100.0f, 154.0f, color1, 3, 1.0f);
        RR_textDraw("Go Solo", 100.0f, 178.0f, color2, 3, 1.0f);
        RR_buttonHintsDraw(NULL, NULL, " CHOOSE");
        if (g_menu_input[0] & 2) {
        } else if (g_menu_input[0] & 5) {
            if (D_8009E128 == 0) {
                D_800D6A40.gang = gang;
                D_800D6A40.money -= dues;
                if (D_800D6A40.first_gang == 0) {
                    D_800D6A40.first_gang = gang;
                }
            } else {
                D_800D6A40.gang = RR_bikeIsThrasher(D_800D6A40.bike) ? 5 : 6;
            }
            D_8009F070 = 0;
            D_8009E128 = 0;
            for (i = 0; i < D_800A73F8[D_800D6A40.level]; i++) {
                if (!((0xF << (i * 4)) & D_800D6A40.wins[D_800D6A40.level])) {
                    unlocked = 0;
                }
            }
            if (unlocked) {
                D_800D6A40.level++;
                func_8005F420(D_800D6A40.level, 1);
                D_800A6680 = 0;
                if (D_800D6A40.bike < 12) {
                    type = D_800A6620[D_800D6A40.level][0];
                } else {
                    type = D_800A6620[D_800D6A40.level][1];
                }
                if (D_800D6A40.unk54[type] < 4) {
                    D_800D6A40.unk54[type]++;
                }
                D_800D6A40.unk24 = type;
                RR_stateRequest(0x37);
            } else {
                RR_stateRequest(0x2F);
            }
        }
    }
}

// State 45, the gang bike shop: the same first page as RR_bikeShopRender; then the gang turns the
// player down ("Win some races and maybe we'll let you join ...!"), and A or Start goes on.
void RR_gangShopRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    char cost[16];
    char money[24];
    char line1[40];
    char line2[40];
    char line3[40];
    char line4[40];
    s32 pic;
    s32 type;

    RR_spriteDraw(g_ui_sprites, 0x23, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0xC10, 0);
    RR_spriteDraw(g_ui_sprites, 0x26, sx * 227.5f, sy * 37.0f, D_8009ECB4, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x410, 0);
    if (D_8009F070 == 0) {
        RR_spriteDraw(g_ui_sprites, 0x25, sx * 195.0f, sy * 143.0f, D_8009ECB4, 0, 0, sx, sy, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x410, 0);
        if (D_800A66B0 < 0) {
            D_800A66B0 = D_800A66B8[D_800D6A40.level] - 1;
        } else if (D_800A66B0 >= D_800A66B8[D_800D6A40.level]) {
            D_800A66B0 = 0;
        }
        D_800D8510 = D_800A6854[D_800D6A40.level][D_800A66B0];
        D_8009F400[0] = D_8009F670[0];
        D_8009F660[0] = D_800D8510.bike;
        D_8009F5D8[0] = D_800D8510.bike;
        if (D_8009EAE8 == 0) {
            D_8009F670[0] = D_8009DE90[D_800D8510.bike];
        }
        D_800D13C8->unk5BC = NULL;
        if (D_800A1450 != NULL) {
            RR_instListFree(D_800A1450);
            D_800A1450 = NULL;
        }
        if (D_800A1454 != NULL) {
            RR_instListFree(D_800A1454);
            D_800A1454 = NULL;
        }
        func_800470F0(D_800D13C8, 0, D_8009F670[0], D_800D8510.bike);
        if (func_80046F68(D_800D1300, 0, D_800D8510.bike)) {
            func_80024EB8(1, &D_8009F060, D_8009F06C);
        }
        sprintf(cost, "$%ld", D_800D8510.price);
        sprintf(money, "$%ld", D_800D6A40.money);
        RR_textDrawEx("Cost", sx * 185.0f, sy * 70.0f, D_8009E208[0], D_8009E208[1], D_8009E208[2],
                      D_8009E208[3], 0, 0, 0, 255, 2, 1, 1, 1.0f);
        RR_textDraw(cost, 210.0f, 82.0f, D_8009E1EC, 3, 1.0f);
        RR_textDrawEx("You have", sx * 45.0f, sy * 156.0f, D_8009E208[0], D_8009E208[1],
                      D_8009E208[2], D_8009E208[3], 0, 0, 0, 255, 2, 1, 1, 1.0f);
        RR_textDraw(money, 50.0f, 176.0f, D_8009E1EC, 3, 1.0f);
        RR_bikeStatsDraw(40.0f, 56.0f);
        RR_buttonHintsDraw(NULL, D_800031D4, " BUY");
        if (g_menu_input[0] & 2) {
            RR_stateRequest(g_state_links[g_state].alt);
            D_8009E128 = 0;
            D_8009EAE8 = 0;
        } else if (g_menu_input[0] & 5) {
            if (D_800D6A40.money >= D_800D8510.price) {
                D_800D6A40.money -= D_800D8510.price;
                D_800D6A40.bike = D_800D8510.bike;
                D_800D6A40.skin = D_8009F670[0];
                if (RR_bikeIsThrasher(D_800D6A40.bike)) {
                    D_800D6A40.gang = 5;
                } else if (RR_bikeIsRumbler(D_800D6A40.bike)) {
                    D_800D6A40.gang = 6;
                }
                D_8009F070 = 1;
            }
            D_8009E128 = 0;
        } else if (g_menu_input[0] & 0x40) {
            D_800A66B0++;
        } else if (g_menu_input[0] & 0x20) {
            D_800A66B0--;
        }
        if (g_menu_input[0] & 8) {
            D_8009EAE8 = 1;
            D_8009F670[0]++;
            if (D_800A77C8.unk10) {
                D_8009F670[0] = RR_wrapI(D_8009F670[0], 0, 0x2C);
            } else {
                D_8009F670[0] = RR_wrapI(D_8009F670[0], 0, 0x27);
            }
        } else if (g_menu_input[0] & 0x10) {
            D_8009EAE8 = 1;
            D_8009F670[0]--;
            if (D_800A77C8.unk10) {
                D_8009F670[0] = RR_wrapI(D_8009F670[0], 0, 0x2C);
            } else {
                D_8009F670[0] = RR_wrapI(D_8009F670[0], 0, 0x27);
            }
        }
        D_8009E128 = 0;
    } else {
        pic = 0;
        switch (D_800D6A40.gang) {
        case 5:
        case 6:
        case 8:
            if (RR_bikeIsThrasher(D_800D6A40.bike)) {
                pic = 0x1C;
                sprintf(line1, "Win some races and");
                sprintf(line2, "maybe we'll let you");
                sprintf(line3, "join the Thrashers!");
                sprintf(line4, D_80002384);
            } else {
                pic = 0x1D;
                sprintf(line1, "Win some races and");
                sprintf(line2, "maybe we'll let you");
                sprintf(line3, "join the Rumblers!");
                sprintf(line4, D_80002384);
            }
            break;
        }
        RR_boxQueue(D_8009E110.x, D_8009E110.y, D_8009E118.x, D_8009E118.y, D_8009E1AC);
        RR_spriteDraw(g_ui_sprites, pic, D_8009E108.x * sx, D_8009E108.y * sy, 0.0f, 0, 0, sx, sy,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
        RR_textDraw(line1, D_8009E120.x, D_8009E120.y, D_8009E208, 2, 1.0f);
        RR_textDraw(line2, D_8009E120.x, D_8009E120.y + 16.0f, D_8009E208, 2, 1.0f);
        RR_textDraw(line3, D_8009E120.x, D_8009E120.y + 32.0f, D_8009E208, 2, 1.0f);
        RR_textDraw(line4, D_8009E120.x, D_8009E120.y + 48.0f, D_8009E208, 2, 1.0f);
        RR_buttonHintsDraw(NULL, NULL, D_800016FC);
        if (g_menu_input[0] & 2) {
        } else if (g_menu_input[0] & 5) {
            D_8009F070 = 0;
            D_8009E128 = 0;
            RR_stateAdvance();
            if (D_800D6A40.bike < 12) {
                type = D_800A6620[D_800D6A40.level][0];
            } else {
                type = D_800A6620[D_800D6A40.level][1];
            }
            if (D_800D6A40.unk54[type] < 4) {
                D_800D6A40.unk54[type]++;
            }
            D_800D6A40.unk24 = type;
        }
    }
}

// The pause menu's labels, used only from .data (its line tables, still asm).
const char D_80003988[] = "Quit";
const char D_80003990[] = "Resume";
const char D_80003998[] = "Quit Race?";
const char D_800039A4[] = "Adjust Camera";
const char D_800039B4[] = "Brightness:";
const char D_800039C0[] = "Music Volume:";

// The pause menu (D_8009F24C is the page): 0 = the main one, 1 = "Quit Race?", 2 = the options
// (music volume, resolution, brightness), 3 = adjusting the camera with the C buttons (Z resets it).
void RR_screenAdjustRender(void) {
    f32 x;
    f32 y;
    s32 i;
    f32 vx, vy;
    u8 rgba[4];
    u8 buf[24];

    func_80058D0C();
    RR_colorPulse(D_8009E13C, D_8009E14C);
    x = y = 0.0f;
    switch (D_8009F24C) {
    case 0:
        D_8009F248 = 0;
        if (g_menu_input[D_800A74A4] & 8) {
            D_8009E128--;
        } else if (g_menu_input[D_800A74A4] & 0x10) {
            D_8009E128++;
        }
        D_8009E128 = RR_wrapI(D_8009E128, 0, 2);
        for (i = 0; (D_8009F074 + i)->text != NULL; i++) {
            if ((D_8009F074 + i)->x > 0.0f) {
                x = (D_8009F074 + i)->x;
            } else {
                x -= (D_8009F074 + i)->x;
            }
            if ((D_8009F074 + i)->y > 0.0f) {
                y = (D_8009F074 + i)->y;
            } else {
                y -= (D_8009F074 + i)->y;
            }
            RR_colorCopy(rgba, i != D_8009E128 ? (D_8009F074 + i)->color : (D_8009F074 + i)->cursor_color);
            if ((D_8009F074 + i)->text[0]) {
                RR_textDraw((D_8009F074 + i)->text, x, y, rgba, (D_8009F074 + i)->font, (D_8009F074 + i)->scale);
            }
        }
        if ((g_menu_input[D_800A74A4] & 2) || (g_menu_input[D_800A74A4] & 1)) {
            D_800A74A0 = 1;
            D_8009E128 = 0;
            func_80058D2C();
        } else if (g_menu_input[D_800A74A4] & 4) {
            if (D_8009E128 == 0) {
                D_800A74A0 = 1;
                D_8009E128 = 0;
                func_80058D2C();
            } else if (D_8009E128 == 1) {
                if (g_state == 0x17 || g_state == 0x18) {
                    D_8009F24C = 1;
                    D_8009E128 = 2;
                } else {
                    D_8009F24C = 0;
                    D_8009E128 = 0;
                    D_8009CCB4 = 5;
                    D_8009CC4C = 5;
                    D_800A7490 = 1;
                    func_80058D2C();
                }
            } else if (D_8009E128 == 2) {
                D_8009F24C = 2;
                D_8009E128 = 0;
            }
        }
        break;
    case 1:
        D_8009F248 = 0;
        if (g_menu_input[D_800A74A4] & 8) {
            D_8009E128--;
        } else if (g_menu_input[D_800A74A4] & 0x10) {
            D_8009E128++;
        }
        D_8009E128 = RR_wrapI(D_8009E128, 1, 2);
        for (i = 0; (D_8009F104 + i)->text != NULL; i++) {
            if ((D_8009F104 + i)->x > 0.0f) {
                x = (D_8009F104 + i)->x;
            } else {
                x -= (D_8009F104 + i)->x;
            }
            if ((D_8009F104 + i)->y > 0.0f) {
                y = (D_8009F104 + i)->y;
            } else {
                y -= (D_8009F104 + i)->y;
            }
            RR_colorCopy(rgba, i != D_8009E128 ? (D_8009F104 + i)->color : (D_8009F104 + i)->cursor_color);
            if ((D_8009F104 + i)->text[0]) {
                RR_textDraw((D_8009F104 + i)->text, x, y, rgba, (D_8009F104 + i)->font, (D_8009F104 + i)->scale);
            }
        }
        if (g_menu_input[D_800A74A4] & 2) {
            D_8009F24C = 0;
            D_8009E128 = 0;
        } else if (g_menu_input[D_800A74A4] & 1) {
            D_800A74A0 = 1;
            D_8009F24C = 0;
            D_8009E128 = 0;
            func_80058D2C();
        } else if (g_menu_input[D_800A74A4] & 4) {
            if (D_8009E128 == 1) {
                D_8009F24C = 0;
                D_8009E128 = 0;
                D_8009CCB4 = 5;
                D_8009CC4C = 5;
                D_800A7490 = 1;
                func_80058D2C();
            } else {
                D_8009F24C = 0;
                D_8009E128 = 0;
            }
        }
        break;
    case 2:
        if (g_menu_input[D_800A74A4] & 8) {
            D_8009E128--;
        } else if (g_menu_input[D_800A74A4] & 0x10) {
            D_8009E128++;
        }
        D_8009E128 = RR_wrapI(D_8009E128, 0, 3);
        if (g_menu_input[D_800A74A4] & 0x20) {
            switch (D_8009E128) {
            case 0:
                D_800D5C6C--;
                break;
            case 1:
                if (!g_low_memory && D_800A4F24 == 0 && D_8009CD6C == 0) {
                    D_8009CC54--;
                }
                break;
            case 2:
                D_8009CC58 -= 2;
                break;
            }
            D_800D5C6C = RR_wrapI(D_800D5C6C, 0, 10);
            D_8009CC54 = RR_wrapI(D_8009CC54, 0, 3);
            D_8009CC58 = RR_wrapI(D_8009CC58, 1, 21);
        } else if (g_menu_input[D_800A74A4] & 0x40) {
            switch (D_8009E128) {
            case 0:
                D_800D5C6C++;
                break;
            case 1:
                if (!g_low_memory && D_800A4F24 == 0 && D_8009CD6C == 0) {
                    D_8009CC54++;
                }
                break;
            case 2:
                D_8009CC58 += 2;
                break;
            }
            D_800D5C6C = RR_wrapI(D_800D5C6C, 0, 10);
            D_8009CC54 = RR_wrapI(D_8009CC54, 0, 3);
            D_8009CC58 = RR_wrapI(D_8009CC58, 1, 21);
        }
        D_8009F248 = D_8009E128 == 3;
        for (i = 0; D_8009F194[i].text != NULL; i++) {
            MenuLine *o = &D_8009F194[i];

            if (o->x > 0.0f) {
                x = o->x;
            } else {
                x -= o->x;
            }
            if (o->y > 0.0f) {
                y = o->y;
            } else {
                y -= o->y;
            }
            buf[0] = 0;
            switch (i) {
            case 0:
                sprintf(buf, D_8000262C, D_800D5C6C);
                break;
            case 1:
                switch (D_8009CC54) {
                case 0:
                default:
                    sprintf(buf, "Normal Res");
                    break;
                case 1:
                    sprintf(buf, "Wide Res");
                    break;
                case 2:
                    sprintf(buf, "Letterbox Res");
                    break;
                case 3:
                    sprintf(buf, D_80002620);
                    break;
                }
                break;
            case 2:
                sprintf(buf, D_8000262C, D_8009CC58);
                break;
            }
            RR_colorCopy(rgba, i != D_8009E128 ? o->color : o->cursor_color);
            if ((D_8009F194 + i)->text[0]) {
                RR_textDraw((D_8009F194 + i)->text, x, y, rgba, (D_8009F194 + i)->font, (D_8009F194 + i)->scale);
            }
            if (buf[0]) {
                vx = o->value_x > 0.0f ? o->value_x : x - o->value_x;
                vy = o->value_y > 0.0f ? o->value_y : y - o->value_y;
                RR_textDraw(buf, vx, vy, rgba, o->font, o->scale);
            }
        }
        if (g_menu_input[D_800A74A4] & 2) {
            D_8009F248 = 0;
            D_8009F24C = 0;
            D_8009E128 = 0;
        } else if (g_menu_input[D_800A74A4] & 1) {
            D_800A74A0 = 1;
            D_8009F248 = 0;
            D_8009F24C = 0;
            D_8009E128 = 0;
            func_80058D2C();
        } else if (g_menu_input[D_800A74A4] & 4) {
            if (D_8009E128 == 3) {
                D_8009F24C = 3;
                D_8009E128 = 0;
            }
        }
        break;
    case 3:
        RR_textDraw("Adjust: C-Buttons Back: A-Button", 100.0f, 150.0f, g_pulse_color, 2, 0.82f);
        RR_textDraw("Restore Default: Z-Button", 120.0f, 190.0f, g_pulse_color, 2, 0.82f);
        D_8009F248 = 1;
        if ((g_menu_input[D_800A74A4] & 2) || (g_menu_input[D_800A74A4] & 4)) {
            D_8009F24C = 2;
            D_8009E128 = 0;
            D_8009F248 = 0;
        } else if (g_menu_input[D_800A74A4] & 1) {
            D_800A74A0 = 1;
            D_8009F248 = 0;
            D_8009F24C = 0;
            D_8009E128 = 0;
        }
        if (g_menu_input[D_800A74A4] & 0x100) {
            RR_cameraResetZoom(D_800A74A4);
        }
        break;
    }
}

// Black screen: "No Controller", "Please Power Off and Attach Controller".
void RR_noControllerRender(void) {
    f32 rgba[4];

    rgba[0] = rgba[1] = rgba[2] = 0.0f;
    rgba[3] = 1.0f;
    RR_boxQueue(0.0f, 0.0f, g_screen_width / 320.0f * 320.0f, g_screen_height / 240.0f * 240.0f,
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
        if (!(g_cont_pattern & 1)) {
            RR_noControllerRender();
            func_8000B8BC();
        } else {
            RR_musicPlay();
            if (g_intro_skip == 0) {
                RR_introRender();
                return;
            }
            RR_musicStop();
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

// The button hints along the bottom of the menu screens: up to three "<glyph> <text>" pairs
// ("+", "B" and "A" glyphs in their own colours), centred as a group. NULL skips a pair.
void RR_buttonHintsDraw(char *a, char *b, char *c) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    f32 wa, wb, wc, x;

    if (a) {
        wa = (strlen(a) + 2) * 5.0f + 6.0f;
    } else {
        wa = 0.0f;
    }
    if (b) {
        wb = (strlen(b) + 2) * 5.0f + 6.0f;
    } else {
        wb = 0.0f;
    }
    if (c) {
        wc = (strlen(c) + 2) * 5.0f + 6.0f;
    } else {
        wc = 0.0f;
    }
    x = (88.0f - wa - wb - wc) * 0.5f;
    x += 211.0f;
    if (a) {
        RR_textDrawEx("+", x * sx, sy * 206.0f, D_8009E15C[0] * 255.0f, D_8009E15C[1] * 255.0f,
                      D_8009E15C[2] * 255.0f, D_8009E15C[3] * 255.0f, 0, 0, 0, 0, 2, 0, 1, 1.0f);
        RR_textDraw(a, x + 6.0f, 207.0f, D_8009E200, 2, 0.82f);
    }
    x += wa;
    if (b) {
        RR_textDrawEx("B", x * sx, sy * 206.0f, D_8009E16C[0] * 255.0f, D_8009E16C[1] * 255.0f,
                      D_8009E16C[2] * 255.0f, D_8009E16C[3] * 255.0f, 0, 0, 0, 0, 2, 0, 1, 1.0f);
        RR_textDraw(b, x + 6.0f, 207.0f, D_8009E200, 2, 0.82f);
    }
    x += wb;
    if (c) {
        RR_textDrawEx(D_800025F8, x * sx, sy * 206.0f, D_8009E17C[0] * 255.0f,
                      D_8009E17C[1] * 255.0f, D_8009E17C[2] * 255.0f, D_8009E17C[3] * 255.0f, 0, 0,
                      0, 0, 2, 0, 1, 1.0f);
        RR_textDraw(c, x + 6.0f, 207.0f, D_8009E200, 2, 0.82f);
    }
}

// Queues a filled box; RR_boxQueueFlush draws the queue.
void RR_boxQueue(f32 x, f32 y, f32 w, f32 h, f32 *rgba) {
    BoxCmd *b = g_box_queue_top;

    b->x = x;
    b->y = y;
    b->w = w;
    b->h = h;
    b->rgba[0] = rgba[0];
    b->rgba[1] = rgba[1];
    b->rgba[2] = rgba[2];
    b->rgba[3] = rgba[3];
    g_box_queue_top = b + 1;
}

// Draws the queued boxes, last queued first, and empties the queue.
void RR_boxQueueFlush(void) {
    for (g_box_queue_top--; g_box_queue_top >= g_box_queue; g_box_queue_top--) {
        RR_rectFill(g_box_queue_top->x, g_box_queue_top->y, g_box_queue_top->w,
                    g_box_queue_top->h, g_box_queue_top->rgba);
    }
    g_box_queue_top = g_box_queue;
}

// Draws a filled rectangle: sets the 2D render state and the primitive colour, then an
// untextured, scissored texture rectangle (clamped to 0 on the left and top).
void RR_rectFill(f32 x, f32 y, f32 w, f32 h, f32 *rgba) {
    D_800B1A20 = 0;
    D_8009DB2C = 0;
    gCmd(g_gfx_head++, 0xE7000000, 0);
    gCmd(g_gfx_head++, 0xE3000A01, 0);
    gCmd(g_gfx_head++, 0xE3000C00, 0);
    gCmd(g_gfx_head++, 0xE3001001, 0);
    gCmd(g_gfx_head++, 0xE3000F00, 0);
    gCmd(g_gfx_head++, 0xE2001E01, 1);
    gCmd(g_gfx_head++, 0xE3001201, 0x2000);
    gCmd(g_gfx_head++, 0xE200001C, 0x504240);
    gCmd(g_gfx_head++, 0xE7000000, 0);
    gCmd(g_gfx_head++, 0xFA000000,
         SHIFTL(rgba[0] * 255.0f, 24, 8) | SHIFTL(rgba[1] * 255.0f, 16, 8) |
             SHIFTL(rgba[2] * 255.0f, 8, 8) | SHIFTL(rgba[3] * 255.0f, 0, 8));
    gCmd(g_gfx_head++, 0xFCFFFFFF, 0xFFFDF6FB);
    gCmd(g_gfx_head++, 0xD7000000, 0x80008000);
    gCmd(g_gfx_head++,
         0xE4000000 | SHIFTL(MAX((s16)((x + w) * 4.0f), 0), 12, 12) |
             SHIFTL(MAX((s16)((y + h) * 4.0f), 0), 0, 12),
         SHIFTL(MAX((s16)(x * 4.0f), 0), 12, 12) | SHIFTL(MAX((s16)(y * 4.0f), 0), 0, 12));
    gCmd(g_gfx_head++, 0xE1000000, 0);
    gCmd(g_gfx_head++, 0xF1000000, 0);
}

// Moves D_8009E210 towards 0 by a clamped fraction of itself; snaps to 0 below 0.001.
void func_8002FF54(void) {
    D_8009E210 -= RR_clampF(D_8009E210 * D_8009E214, D_8009E21C, D_8009E220);
    if (D_8009E210 < 0.001f) {
        D_8009E210 = 0.0f;
    }
}

void func_8002FFC0(void) {
    D_8009E210 = 1.0f;
}

// Draws a string of button codes as glyph sprites, 18 apart: A B Z L R S (Start), ^ < > v
// (D-pad), u l d r (C buttons); '&' and '|' draw the words "and" / "or". Stops at any other
// character.
void RR_buttonGlyphsDraw(u8 *str, f32 x, f32 y) {
    s32 i;
    s32 id;

    x += 8.0f;
    y += 8.0f;
    for (i = 0; str[i] != 0; i++) {
        switch (str[i]) {
        case 'A':
            id = 0xCA;
            break;
        case 'B':
            id = 0xCB;
            break;
        case 'Z':
            id = 0xCE;
            break;
        case 'L':
            id = 0xCC;
            break;
        case 'R':
            id = 0xCD;
            break;
        case 'S':
            id = 0xCF;
            break;
        case '^':
            id = 0xD1;
            break;
        case '<':
            id = 0xD2;
            break;
        case '>':
            id = 0xD3;
            break;
        case 'v':
            id = 0xD0;
            break;
        case 'u':
            id = 0xD5;
            break;
        case 'l':
            id = 0xD6;
            break;
        case 'd':
            id = 0xD7;
            break;
        case 'r':
            id = 0xD4;
            break;
        case '&':
            RR_textDraw("and", x - 8.0f, y - 6.0f, D_8009E208, 2, 0.82f);
            x += 2.0f;
            id = 0;
            break;
        case '|':
            RR_textDraw("or", x - 8.0f, y - 6.0f, D_8009E208, 2, 0.82f);
            x -= 2.0f;
            id = 0;
            break;
        default:
            return;
        }
        if (id) {
            RR_spriteDraw(g_ui_sprites, id, x, y, 0.0f, 0, 0, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                          1.0f, 1.0f, 1.0f, 0x400, 0);
        }
        x += 18.0f;
    }
}
