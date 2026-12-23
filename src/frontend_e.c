// The front-end state dispatcher (0x8002F050 - 0x8002F364), the fifth piece of the original
// front-end file: the "No Controller" screen and the per-state switch that draws every menu
// screen. Split off from frontend_d.c because three big asm screens (RR_bikeShopRender,
// RR_gangShopRender, RR_screenAdjustRender) and their rodata sit in between. Then the end of the
// original file (0x8002F364 - 0x800301FC): the button hints at the bottom of the menus, the box
// queue, RR_rectFill and the button-glyph string drawer.
#include "common.h"
#include "gfx.h"
#include "sprite.h"

// A filled box waiting in the box queue (RR_boxQueue).
typedef struct {
    f32 x, y, w, h;
    f32 rgba[4];
} BoxCmd;

extern s32 D_800B1A20;
extern s32 D_8009DB2C;
extern s32 g_screen_width;
extern s32 g_screen_height;
extern s32 g_state;
extern u32 g_frame_count;
extern u16 g_intro_skip;
extern u8 g_cont_pattern;    // osContInit's bit pattern (bit n: controller n+1 present)
extern u8 D_8009E1F8[4];
extern SpriteBank *g_ui_sprites;
extern BoxCmd *g_box_queue_top;
extern BoxCmd g_box_queue[];
extern f32 D_8009E15C[4];
extern f32 D_8009E16C[4];
extern f32 D_8009E17C[4];
extern u8 D_8009E200[4];
extern u8 D_8009E208[4];
extern f32 D_8009E210;
extern f32 D_8009E214;
extern f32 D_8009E21C;
extern f32 D_8009E220;
extern char D_800025F8[]; // "A" (in an earlier piece's rodata)

u32 strlen(const char *s);
void RR_boxQueue(f32 x, f32 y, f32 w, f32 h, f32 *rgba);
void RR_rectFill(f32 x, f32 y, f32 w, f32 h, f32 *rgba);
f32 RR_clampF(f32 x, f32 min, f32 max);
void RR_spriteDraw(SpriteBank *bank, u16 id, f32 x, f32 y, f32 z, s16 arg5, s16 arg6, f32 arg7,
                   f32 arg8, f32 arg9, f32 arg10, f32 arg11, f32 arg12, f32 arg13, f32 arg14,
                   f32 arg15, u16 arg16, u16 arg17);
void RR_textDrawEx(char *str, f32 x, f32 y, u8 r, u8 g, u8 b, u8 a, u8 r2, u8 g2, u8 b2, u8 a2,
                   s32 mode, s32 unk_56, s32 unk_57, f32 scale);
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
