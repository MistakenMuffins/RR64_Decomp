// After a race (0x800727A0 - 0x80073928): wrecked, busted, not qualified and qualified, with the
// prize money, and the hooks of a few other states around it.
#include "common.h"
#include "bike.h"
#include "race.h"
#include "sfx.h"
#include "state.h"
#include "pad.h"
#include "event.h"
#include "text.h"
#include "view.h"

extern Racer D_800D8570[];
extern s32 D_800A668C;          // letter being entered
extern u8 D_800A98B0;           // and the letter itself
extern s32 D_800A68A0[];        // repair cost per level
extern s32 D_800A68B4[];        // fine per level
extern s32 D_8009F05C;          // which cop picture (1 or 2), 0 = pick one
extern f32 D_800A6698;          // time between two lines of the screen
extern s32 D_800A6680;          // race, index in the level's list
extern s32 D_800A6684;
extern s32 D_800A66A0;          // prize money of the last race
extern s32 D_800A669C;          // consolation prize
extern char *D_800A52E0[];      // the prizes' names
extern u8 D_8009E208[4];
extern u8 D_8009E1EC[4];
extern u8 D_8009E1F8[4];
extern f32 D_8009E1AC[4];       // panel colour
extern s32 D_800A73F8[];        // races per level
extern s32 D_800A6620[][2];
extern s32 D_8009E128;          // options cursor
extern s32 D_800A66A4;          // the sound has been started
extern s32 g_screen_width;
extern s32 g_screen_height;
extern s32 D_800A2194;
extern s32 D_800A6410;          // things to pick up on the road at the start
extern f32 D_800A65F8;
extern f32 D_800A66A8;          // the least and the most it can be
extern f32 D_800A66AC;
extern u32 D_800A6570;          // cops
extern s32 D_800A6418;          // speed class

s32 func_800585D4(s32 speed);
void func_80057F88(void);
void func_80057FC0(void);
void func_80057FF8(void);
void func_800580C4(void);
void func_80058CF0(void);
void func_80058D2C(void);
void func_8005F420(s32 id, u16 below);  // sets unlock flag id (D_800A5334); below: and all under it
void RR_statsSoloDraw(f32 *x, f32 *y, s32 *line);  // draw the results, line by line
void RR_statsAwardsDraw(f32 *x, f32 *y, s32 *line);
void RR_textQueueReset(void);
void RR_buttonHintsDraw(char *a, char *b, char *c);
void RR_boxQueue(f32 x, f32 y, f32 w, f32 h, f32 *rgba);
void RR_stateRequest(s32 state);
void RR_stateAdvance(void);
f32 RR_clampF(f32 x, f32 min, f32 max);
s32 RR_randI(s32 n);
s32 RR_strCopy(char *dst, char *src);
s32 sprintf(char *buf, const char *fmt, ...);

// The bonus for what the racer did to the others.
s16 RR_combatBonus(Racer *r) {
    s16 n;

    n = r->events.count[35] * 10;
    n += r->events.count[32] * 20;
    n += r->events.count[23];
    n += r->events.count[24];
    return n;
}

s32 func_800727F4(void) {
    return 1;
}

void func_800727FC(void) {
}

void func_80072804(void) {
}

void RR_nameEntryEnter(void) {
    s32 i;

    RR_screenReset();
    D_800A668C = 0;
    D_800A98B0 = 'M';
    for (i = 0; i < 11; i++) {
        D_800D6A40.name[i] = '_';
    }
    D_800D6A40.name[i] = 0;
}

void func_80072870(void) {
}

void func_80072878(void) {
}

// What every screen starts with: no events, no text, no engines.
void RR_screenReset(void) {
    func_80079130();
    D_800A658C = RR_eventListInit();
    RR_textQueueReset();
    func_800585D4(0);
}

void RR_wreckedEnter(void) {
    RR_screenReset();
    func_80058084();
    D_800D6A40.unk30++;
    D_800D6A40.money -= D_800A68A0[D_800D6A40.level];
    D_800D6A40.unk34 += D_800D8570[0].unk28;
}

void func_80072928(void) {
}

void RR_bustedEnter(void) {
    RR_screenReset();
    if (D_8009F05C == 0) {
        D_8009F05C = RR_randI(100) < 50 ? 1 : 2;
    }
    func_80058044(D_8009F05C);
    D_800D6A40.unk2C++;
    D_800D6A40.money -= D_800A68B4[D_800D6A40.level];
    D_800D6A40.unk34 += D_800D8570[0].unk28;
}

void func_800729D0(void) {
}

// Whether line n of the screen isn't due yet.
s32 RR_lineWaiting(s32 n) {
    if ((n + 1) * D_800A6698 < D_800A1818) {
        return 0;
    }
    return 1;
}

// Not in the first three.
void RR_raceEndEnter(void) {
    u32 n;
    Racer *r;

    RR_screenReset();
    n = ((u32)D_800D6A40.wins[D_800D6A40.level] >> (D_800A6680 * 4)) & 15;
    r = D_800D8570;
    D_800A66A0 = D_800D8520.unkC[r->info->place] / (n + 1);
    D_800D6A40.money += D_800A66A0;
    D_800D6A40.money += (D_800D6A40.level + 1) * RR_combatBonus(r);
    if (D_800A66A0 <= 0) {
        func_80057FF8();
        func_80058CF0();
    }
    D_800D6A40.unk28++;
    D_800D6A40.unk34 += r->unk28;
    D_800A669C = RR_randI(21);
    D_800D6A40.unk72[D_800A669C]++;
}

void RR_raceEndRender(void) {
    char buf[40];
    Racer *r = D_800D8570;
    s16 bonus = (D_800D6A40.level + 1) * RR_combatBonus(r);
    s32 last = 1;           // the last line shown

    if (!RR_lineWaiting(0)) {
        sprintf(buf, "You placed %s", D_800A6490[r->info->place]);
        RR_textDraw(buf, 44.0f, 64.0f, D_8009E208, 3, 1.0f);
    }
    if (D_800D8520.unkC[r->info->place] > 0) {
        if (!RR_lineWaiting(1)) {
            sprintf(buf, "You get $%ld", D_800A66A0);
            RR_textDraw(buf, 44.0f, 86.0f, D_8009E208, 3, 0.75f);
            if (bonus > 0) {
                sprintf(buf, "+ $%d combat bonus", bonus);
                RR_textDraw(buf, 161.0f, 86.0f, D_8009E208, 3, 0.75f);
            }
        }
    } else {
        if (!RR_lineWaiting(1)) {
            if (bonus > 0) {
                sprintf(buf, "You get $%d combat bonus", bonus);
                RR_textDraw(buf, 44.0f, 86.0f, D_8009E208, 3, 0.75f);
            } else {
                RR_textDraw("You get no money.", 44.0f, 86.0f, D_8009E208, 3, 0.75f);
            }
        }
        last = 2;
        if (!RR_lineWaiting(1)) {
            RR_textDraw("Received consolation prize:", 44.0f, 112.0f, D_8009E208, 3, 0.75f);
            RR_textDraw(D_800A52E0[D_800A669C], 44.0f, 128.0f, D_8009E1EC, 3, 1.0f);
        }
    }
    if (!RR_lineWaiting(last)) {
        sprintf(buf, "Your total funds are $%ld", D_800D6A40.money);
        RR_textDraw(buf, 44.0f, 162.0f, D_8009E208, 3, 0.75f);
    }
    RR_buttonHintsDraw(NULL, NULL, " CONTINUE");
    if (g_menu_buttons[0] & 0x9000) {
        func_80058D2C();
        RR_stateRequest(g_state_links[g_state].next);
    }
}

void RR_qualifiedEnter(void) {
    u32 n;
    Racer *r;
    s32 place;

    RR_screenReset();
    n = ((u32)D_800D6A40.wins[D_800D6A40.level] >> (D_800A6680 * 4)) & 15;
    r = D_800D8570;
    D_800A66A0 = D_800D8520.unkC[r->info->place] / (n + 1);
    D_800D6A40.money += D_800A66A0;
    D_800D6A40.money += (D_800D6A40.level + 1) * RR_combatBonus(r);
    D_800D6A40.unk28++;
    D_800D6A40.unk34 += r->unk28;
    place = r->info->place;
    if (place < 3) {
        if (n < 15) {
            n++;
        }
        D_800D6A40.wins[D_800D6A40.level] &= ~(15 << (D_800A6680 * 4));
        n <<= D_800A6680 * 4;
        D_800D6A40.wins[D_800D6A40.level] |= n;
        if (place <= 0) {
            func_80057F88();
        } else {
            func_80057FC0();
        }
    }
}

void func_80072FF8(void) {
}

// The level whose shop sells the bike.
s32 RR_bikeLevel(u32 bike) {
    switch (bike) {
    case 0:
    case 1:
    case 12:
    case 13:
    case 27:
        return 0;
    case 2:
    case 3:
    case 10:
    case 14:
    case 15:
    case 28:
        return 1;
    case 4:
    case 5:
    case 11:
    case 16:
    case 17:
    case 29:
        return 2;
    case 6:
    case 7:
    case 18:
    case 19:
    case 30:
        return 3;
    case 8:
    case 9:
    case 20:
    case 21:
    case 22:
    case 23:
    case 24:
    case 25:
    case 26:
    case 31:
        return 4;
    case 32:
    default:
        return 4;
    }
}

void RR_qualifiedRender(void) {
    char buf[40];
    s32 all = 1;
    Racer *r = D_800D8570;
    s16 bonus = (D_800D6A40.level + 1) * RR_combatBonus(r);
    f32 y;
    f32 top;
    s32 i;
    s32 n;
    s32 step;

    sprintf(buf, "You placed %s", D_800A6490[r->info->place]);
    RR_textDraw(buf, 44.0f, 60.0f, D_8009E208, 3, 1.0f);
    sprintf(buf, "You get $%ld", D_800A66A0);
    RR_textDraw(buf, 44.0f, 88.0f, D_8009E1EC, 3, 1.0f);
    if (bonus > 0) {
        sprintf(buf, "+ $%d combat bonus", bonus);
        RR_textDraw(buf, 159.0f, 93.0f, D_8009E208, 3, 0.75f);
    }
    sprintf(buf, "Your total funds are $%ld", D_800D6A40.money);
    RR_textDraw(buf, 44.0f, 112.0f, D_8009E208, 2, 1.0f);
    y = 132.0f;
    if (r->info->place < 3) {
        RR_textDraw("Qualified on this race", 44.0f, y, D_8009E1F8, 3, 1.0f);
    }
    RR_buttonHintsDraw(NULL, NULL, " CONTINUE");
    y = 156.0f;
    for (i = 0; i < D_800A73F8[D_800D6A40.level]; i++) {
        if (!((15 << (i * 4)) & D_800D6A40.wins[D_800D6A40.level])) {
            all = 0;
        }
    }
    y += 8.0f;
    if (all) {
        RR_textDraw("All races qualified on this level!", 47.0f, y, D_8009E1F8, 2, 1.0f);
        top = y;
        y += 18.0f;
        if (RR_bikeLevel(D_800D6A40.bike) != D_800D6A40.level + 1 && D_800D6A40.level != 4) {
            RR_textDraw("Buy a new bike to advance", 47.0f, y, D_8009E1F8, 2, 1.0f);
            y += 16.0f;
        }
        RR_boxQueue(44.0f, top - 3.0f, 230.0f, y - top + 3.0f, D_8009E1AC);
        if (g_menu_buttons[0] & 0x9000) {
            if (D_800D6A40.level == 4) {
                RR_stateRequest(56);
            } else {
                n = RR_bikeLevel(D_800D6A40.bike);
                if (n == D_800D6A40.level + 1) {
                    D_800D6A40.level = n;
                    func_8005F420(n, 1);
                    D_800A6680 = 0;
                    if (D_800D6A40.bike < 12) {
                        step = D_800A6620[D_800D6A40.level][0];
                    } else {
                        step = D_800A6620[D_800D6A40.level][1];
                    }
                    if (D_800D6A40.unk54[step] < 4) {
                        D_800D6A40.unk54[step]++;
                    }
                    D_800D6A40.unk24 = step;
                    RR_stateRequest(55);
                } else {
                    D_8009E128 = 2;
                    RR_stateRequest(47);
                }
            }
        }
    } else if (g_menu_buttons[0] & 0x9000) {
        RR_stateAdvance();
    }
}

void func_8007349C(void) {
    if (D_800A66A4 == 0) {
        func_800580C4();
        D_800A66A4++;
    }
    if (g_menu_buttons[0] & 0x9000) {
        RR_stateRequest(g_state_links[g_state].next);
        D_800A66A4 = 0;
    }
}

s32 func_80073514(void) {
    return func_800727F4();
}

void func_80073530(void) {
}

void func_80073538(void) {
}

// The results: state 26's post hook.
void func_80073540(void) {
    f32 x;
    f32 y;
    s32 line;
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    __sinf(g_clock);
    x = sx * 40.0f;
    y = sy * 50.0f;
    __sinf(g_clock);
    line = 0;
    RR_statsSoloDraw(&x, &y, &line);
    RR_statsAwardsDraw(&x, &y, &line);
    RR_buttonHintsDraw(NULL, NULL, " CONTINUE");
    if (g_menu_buttons[0] & 0x9000) {
        RR_stateRequest(D_800D8570[0].info->place < 3 ? 53 : 52);
    }
}

void RR_raceSelectEnter(void) {
    s32 i;

    RR_screenReset();
    D_800A65A8 = 1;
    if (D_800D6A40.wins[D_800D6A40.level] & (15 << (D_800A6680 * 4))) {
        for (i = 0; i < D_800A73F8[D_800D6A40.level]; i++) {
            if (!(D_800D6A40.wins[D_800D6A40.level] & (15 << (i * 4)))) {
                break;
            }
        }
        if (i < D_800A73F8[D_800D6A40.level]) {
            D_800A6680 = i;
        } else {
            D_800A6680 = 0;
        }
    }
    D_800A6684 = -1;
}

void RR_levelRaceEnter(void) {
    s32 won = 0;
    s32 i;
    f32 step;

    D_800A6414 = 0;
    D_800A2194 = 15;
    D_800A6410 += D_800A6414;   // inferred: the ROM loads D_800A6410 here and does nothing with it
    D_800A6578 = 1;
    for (i = 0; i < D_800A73F8[D_800D6A40.level]; i++) {
        if (D_800D6A40.wins[D_800D6A40.level] & (15 << (i * 4))) {
            won++;
        }
    }
    if (D_800A73F8[D_800D6A40.level] < 2) {
        D_800A65F8 = 0.5f;
    } else {
        step = (D_800A66AC - D_800A66A8) / (D_800A73F8[D_800D6A40.level] - 1);
        D_800A65F8 = RR_clampF(D_800A66A8 + won * step, 0.01f, 0.99f);
    }
    D_800A656C = D_800D8520.count[0] < 2 ? 1 : D_800D8520.count[0];
    D_800A6570 = D_800D8520.count[6];
    for (i = 1; i < 8; i++) {
        D_800A656C += D_800D8520.count[i];
    }
    D_800A6418 = D_800D8520.unk0;
    func_8006CB8C();
    RR_cameraResetModes();
    D_800D8570[0].unk18 = D_800D6A40.bike;
    D_800D8570[0].unk1C = D_800D6A40.skin;
    D_800D8570[0].unk20 = D_800D6A40.gang;
    RR_strCopy(D_800D8570[0].name, D_800D6A40.name);
    func_8006CF60();
}

void func_800738FC(void) {
    RR_screenReset();
    D_800A65A8 = 1;
}
