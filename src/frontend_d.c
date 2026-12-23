// End-of-race screens (0x8002C13C - 0x8002CD60), the fourth piece of the original front-end
// file: the busted fine, the repair bill, the "Busted" / "Wrecked" / "Game Over" cards, and
// the two gang bike-range tests. Split off from frontend_c.c because five big asm screens
// (RR_raceSetupRender .. RR_nameEntryRender) and their rodata sit in between.
#include "common.h"

typedef struct SpriteBank SpriteBank;

typedef struct {
    u8 pad[0x38];
    s32 money;
    s32 level;
} PlayerInfo;

extern s32 g_screen_width;
extern s32 g_screen_height;
extern SpriteBank *g_ui_sprites;
extern s32 g_menu_input[4];
extern PlayerInfo D_800D6A40;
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

void RR_spriteDraw(SpriteBank *bank, u16 id, f32 x, f32 y, f32 z, s16 arg5, s16 arg6, f32 arg7,
                   f32 arg8, f32 arg9, f32 arg10, f32 arg11, f32 arg12, f32 arg13, f32 arg14,
                   f32 arg15, u16 arg16, u16 arg17);
void RR_textDraw(char *str, f32 x, f32 y, u8 *rgba, s32 mode, f32 scale);
void RR_boxQueue(f32 x, f32 y, f32 w, f32 h, f32 *rgba);
void RR_buttonHintsDraw(char *a, char *b, char *c);
void RR_stateAdvance(void);
void RR_stateRequest(s32 state);
s32 RR_randI(s32 n);
s32 sprintf(char *buf, const char *fmt, ...);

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
