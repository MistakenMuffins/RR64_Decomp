// Bike shops (0x8002CD60 - 0x8002E5CC), more of the original front-end file: buying a bike, and
// what the gangs say afterwards. The pause menu (RR_screenAdjustRender, still asm) follows.
#include "common.h"
#include "frontend.h"
#include "menu.h"
#include "sprite.h"
#include "race.h"
#include "model.h"
#include "state.h"
#include "text.h"

extern s32 g_screen_width;
extern s32 g_screen_height;
extern SpriteBank *g_ui_sprites;
extern s32 g_menu_input[4];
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

void RR_spriteDraw(SpriteBank *bank, u16 id, f32 x, f32 y, f32 z, s16 arg5, s16 arg6, f32 arg7,
                   f32 arg8, f32 arg9, f32 arg10, f32 arg11, f32 arg12, f32 arg13, f32 arg14,
                   f32 arg15, u16 arg16, u16 arg17);
void RR_boxQueue(f32 x, f32 y, f32 w, f32 h, f32 *rgba);
void RR_buttonHintsDraw(char *a, char *b, char *c);
void RR_stateAdvance(void);
void RR_stateRequest(s32 state);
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
