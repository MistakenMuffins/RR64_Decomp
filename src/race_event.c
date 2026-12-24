// What the racers do to each other: event counts, the messages about them and the scores of the game modes.
// (0x800635B0 - 0x8006446C)
#include "common.h"
#include "body.h"
#include "bike.h"
#include "race.h"
#include "text.h"

extern Racer D_800D8570[];
extern char *D_800A5490[];          // what a weapon does ("Clubbed"), by weapon
extern s32 g_screen_width;
extern s32 g_screen_height;

s32 sprintf(char *buf, const char *fmt, ...);
s32 RR_strCopy(char *dst, char *src);

void RR_eventMessageClear(RacerUnk88 *p) {
    p->unk0 = 0;
    p->unk2 = 0;
    p->unk4 = 0;
    p->unk6 = 0;
    p->unk8 = 0;
    p->unk4C = 0.0f;
    p->unk50 = 0.0f;
}

// Turns the messages on, for the upper (0) or lower (1) view.
void func_800635D0(RacerEvents *e, s32 view) {
    RacerUnk88 *p = &e->msg;

    p->unk0 = 1;
    if (view == 0) {
        p->unk2 = 20;
        p->unk4 = 50;
        p->unk6 = 20;
        p->unk8 = 82;
    } else if (view == 1) {
        p->unk2 = 20;
        p->unk4 = 166;
        p->unk6 = 20;
        p->unk8 = 194;
    }
}

void func_8006361C(RacerEvents *e) {
    s32 i;

    for (i = 0; i < 45; i++) {
        e->count[i] = 0;
    }
    RR_eventMessageClear(&e->msg);
}

void func_80063654(HitInfo *p) {
    p->unk0 = NULL;
    p->racer = NULL;
    p->time = 0.0f;
    p->unkC = 0;
}

void func_80063668(HitInfo *p) {
    if (p->time > 0.0f) {
        p->time -= g_frame_dt;
        if (p->time < 0.0f) {
            p->unk0 = NULL;
            p->racer = NULL;
            p->unkC = 0;
            p->time = 0.0f;
        }
    }
}

// Writes the message for an event: name is the other racer's, n depends on the event (a weapon, an angle).
void RR_eventMessageSet(RacerEvents *e, s32 event, char *name, s32 n) {
    RacerUnk88 *p = &e->msg;

    if (p->unk0) {
        switch (event) {
        case 1:
            sprintf(p->unkA, "Hit %s!", name);
            p->unk4C = 255.0f;
            break;
        case 30:
            sprintf(p->unkA, "Hit %s!", name);
            p->unk4C = 255.0f;
            break;
        case 3:
            sprintf(p->unkA, "K.O.ed %s!", name);
            p->unk4C = 255.0f;
            break;
        case 32:
            sprintf(p->unkA, "K.O.ed %s!", name);
            p->unk4C = 255.0f;
            break;
        case 5:
            sprintf(p->unkA, "Crashed %s!", name);
            p->unk4C = 255.0f;
            break;
        case 33:
            sprintf(p->unkA, "Crashed %s!", name);
            p->unk4C = 255.0f;
            break;
        case 8:
            sprintf(p->unkA, "Tag-teamed %s.", name);
            p->unk4C = 255.0f;
            break;
        case 12:
            sprintf(p->unkA, "%s says ouch!", name);
            p->unk4C = 255.0f;
            break;
        case 13:
            sprintf(p->unkA, "%s went thud!", name);
            p->unk4C = 255.0f;
            break;
        case 2:
            sprintf(p->unk2A, "%s by %s", D_800A5490[n], name);
            p->unk50 = 255.0f;
            break;
        case 31:
            sprintf(p->unk2A, "%s by %s", D_800A5490[n], name);
            p->unk50 = 255.0f;
            break;
        case 36:
            sprintf(p->unk2A, "Stunned by %s", name);
            p->unk50 = 255.0f;
            break;
        case 37:
            sprintf(p->unk2A, "Blinded by %s", name);
            p->unk50 = 255.0f;
            break;
        case 4:
            sprintf(p->unk2A, "K.O.ed by %s", name);
            p->unk50 = 255.0f;
            break;
        case 6:
            sprintf(p->unk2A, "Crashed by %s", name);
            p->unk50 = 255.0f;
            break;
        case 7:
            sprintf(p->unk2A, "%s bit it.", name);
            p->unk50 = 255.0f;
            break;
        case 22:
            sprintf(p->unk2A, "Busted by %s", name);
            p->unk50 = 255.0f;
            break;
        case 14:
            RR_strCopy(p->unk2A, "Oh $/*+!");
            p->unk50 = 255.0f;
            break;
        case 15:
            RR_strCopy(p->unk2A, "Whew.");
            p->unk50 = 255.0f;
            break;
        case 28:
            RR_strCopy(p->unk2A, "You're roadkill!");
            p->unk50 = 255.0f;
            break;
        case 16:
            sprintf(p->unk2A, "%ld rotation!", (n + 45) / 90 * 90);
            p->unk50 = 255.0f;
            break;
        case 18:
            sprintf(p->unk2A, "%ld endo!", (n + 45) / 90 * 90);
            p->unk50 = 255.0f;
            break;
        case 20:
            sprintf(p->unk2A, "%ld barrel roll!", (n + 45) / 90 * 90);
            p->unk50 = 255.0f;
            break;
        case 11:
            sprintf(p->unk2A, "Cascade!");
            p->unk50 = 255.0f;
            break;
        case 25:
            sprintf(p->unkA, "Jammed %s!", name);
            p->unk4C = 255.0f;
            break;
        case 26:
            sprintf(p->unk2A, "Wrenched by %s!", name);
            p->unk50 = 255.0f;
            break;
        case 23:
            sprintf(p->unkA, "Splat!");
            p->unk4C = 255.0f;
            sprintf(p->unk2A, "Total: %d", e->count[23] + e->count[24]);
            p->unk50 = 255.0f;
            break;
        case 24:
            sprintf(p->unkA, "Bump.");
            p->unk4C = 255.0f;
            sprintf(p->unk2A, "Total: %d", e->count[23] + e->count[24]);
            p->unk50 = 255.0f;
            break;
        case 39:
            sprintf(p->unk2A, "Stole weapon from %s!", name);
            p->unk50 = 255.0f;
            break;
        case 40:
            sprintf(p->unk2A, "Weapon swiped by %s!", name);
            p->unk50 = 255.0f;
            break;
        case 41:
            sprintf(p->unk2A, "Cheat much?");
            p->unk50 = 255.0f;
            break;
        case 42:
            sprintf(p->unk2A, "Cheating is frowned upon.");
            p->unk50 = 255.0f;
            break;
        case 43:
            sprintf(p->unk2A, "Cheaters never prosper.");
            p->unk50 = 255.0f;
            break;
        case 44:
            sprintf(p->unk2A, "Dramatic finish!");
            p->unk50 = 255.0f;
            break;
        }
    }
}

// Raises an event's count to n.
void func_80063B14(RacerEvents *e, s32 event, s32 n) {
    if (e->count[event] < n) {
        e->count[event] = n;
        RR_eventMessageSet(e, event, NULL, 0);
    }
}

// Counts an event.
void func_80063B50(RacerEvents *e, s32 event, char *name, s32 n) {
    e->count[event]++;
    RR_eventMessageSet(e, event, name, n);
}

void func_80064168(Racer *a, Racer *b);

// A racer has crashed: counts it for whoever hit it first and last, and for the racer itself.
void func_80063B7C(Racer *r) {
    Bike *bk = r->bike;
    Rider *rd = r->rider;

    if (bk->unkA8.unk0 != NULL) {
        if (bk->unkA8.racer != NULL) {
            if (bk->unkA8.racer != bk->unkA8.unk0) {
                if (bk->unkA8.racer == r) {
                    func_80063B50(&bk->unkA8.unk0->events, 5, r->name, 0);
                    func_80064168(bk->unkA8.unk0, r);
                } else {
                    func_80063B50(&bk->unkA8.racer->events, 5, r->name, 0);
                    func_80064168(bk->unkA8.racer, r);
                    func_80063B50(&bk->unkA8.unk0->events, 13, r->name, 0);
                }
                if (r->unk20 == 7) {
                    func_80063B50(&bk->unkA8.unk0->events, 33, r->name, 0);
                } else if (r->unk20 == bk->unkA8.unk0->unk20) {
                    func_80063B50(&bk->unkA8.unk0->events, 34, r->name, 0);
                } else {
                    func_80063B50(&bk->unkA8.unk0->events, 35, r->name, 0);
                }
                func_80063B50(&bk->unkA8.racer->events, 10, r->name, 0);
                func_80063B14(&bk->unkA8.racer->events, 11, bk->unkA8.unkC);
                if (bk->unkA8.racer == r) {
                    func_80063B50(&r->events, 6, r->name, 0);
                    func_80063B50(&r->events, 7, r->name, 0);
                } else {
                    func_80063B50(&r->events, 6, bk->unkA8.racer->name, 0);
                }
            } else {
                func_80063B50(&bk->unkA8.unk0->events, 5, r->name, 0);
                func_80064168(bk->unkA8.unk0, r);
                if (r->unk20 == 7) {
                    func_80063B50(&bk->unkA8.unk0->events, 33, r->name, 0);
                } else if (r->unk20 == bk->unkA8.unk0->unk20) {
                    func_80063B50(&bk->unkA8.unk0->events, 34, r->name, 0);
                } else {
                    func_80063B50(&bk->unkA8.unk0->events, 35, r->name, 0);
                }
                func_80063B50(&r->events, 6, bk->unkA8.unk0->name, 0);
                bk->unkA8.racer = bk->unkA8.unk0;
                bk->unkA8.unkC = 0;
                rd->unk10.racer = bk->unkA8.unk0;
                rd->unk10.unkC = 0;
            }
        } else {
            func_80063B50(&bk->unkA8.unk0->events, 5, r->name, 0);
            func_80064168(bk->unkA8.unk0, r);
            if (r->unk20 == 7) {
                func_80063B50(&bk->unkA8.unk0->events, 33, r->name, 0);
            } else if (r->unk20 == bk->unkA8.unk0->unk20) {
                func_80063B50(&bk->unkA8.unk0->events, 34, r->name, 0);
            } else {
                func_80063B50(&bk->unkA8.unk0->events, 35, r->name, 0);
            }
            func_80063B50(&r->events, 6, bk->unkA8.unk0->name, 0);
            bk->unkA8.racer = bk->unkA8.unk0;
            bk->unkA8.unkC = 0;
            rd->unk10.racer = bk->unkA8.unk0;
            rd->unk10.unkC = 0;
        }
    } else {
        func_80063B50(&r->events, 6, r->name, 0);
        func_80063B50(&r->events, 7, r->name, 0);
        func_80064168(r, r);
        bk->unkA8.racer = r;
        bk->unkA8.unkC = 0;
        rd->unk10.racer = r;
        rd->unk10.unkC = 0;
    }
}

// Draws the two message lines, each while its brightness (255 falling by 63.75 a second) is above a third.
void func_80063E88(RacerUnk88 *p) {
    if (p->unk0) {
        if (p->unk4C > 84.15f) {
            RR_textDrawEx(p->unkA, p->unk2 * g_screen_width / 320.0f, p->unk4 * g_screen_height / 240.0f,
                          255, 255, 255, p->unk4C, 0, 255, 0, (u8)p->unk4C / 2, 2, 1, 1, 0.75f);
        }
        if (p->unk50 > 84.15f) {
            RR_textDrawEx(p->unk2A, p->unk6 * g_screen_width / 320.0f, p->unk8 * g_screen_height / 240.0f,
                          255, 255, 255, p->unk50, 255, 0, 0, (u8)p->unk50 / 2, 2, 1, 1, 0.75f);
        }
        p->unk4C -= g_frame_dt * 63.75f;
        p->unk50 -= g_frame_dt * 63.75f;
    }
}

// a has made b crash: scores it in the game modes that count that.
void func_80064168(Racer *a, Racer *b) {
    if (D_800D7620.unk58 == 0 && a != b) {
        if (D_800D8520.mode == 6) {
            a->info->score++;
        } else if (D_800D8520.mode == 8) {
            if (b != &D_800D8570[0] && a == &D_800D8570[0] && b->info->unk48) {
                a->info->score++;
                b->info->unk4C = 1;
                b->info->unk48 = 0;
                b->unk28 += (u32)(D_800D7620.unk50 * 100.0f);
                D_800D7620.perps--;
                D_800D7620.unk34++;
            }
        } else if (D_800D8520.mode == 7) {
            if (b->info->unk54) {
                a->info->score++;
            } else if (a->info->unk54) {
                b->info->unk54 = 1;
                a->info->unk54 = 0;
            }
        }
    }
}

// The same for knocking b out.
void func_800642A8(Racer *a, Racer *b) {
    if (D_800D7620.unk58 == 0 && a != b) {
        if (D_800D8520.mode == 6) {
            a->info->score++;
        } else if (D_800D8520.mode == 8) {
            if (b != &D_800D8570[0] && a == &D_800D8570[0] && b->info->unk48) {
                a->info->score++;
                b->info->unk4C = 1;
                b->info->unk48 = 0;
                b->unk28 += (u32)(D_800D7620.unk50 * 100.0f);
                D_800D7620.perps--;
                D_800D7620.unk34++;
            }
        } else if (D_800D8520.mode == 7) {
            if (b->info->unk54) {
                a->info->score++;
            } else if (a->info->unk54) {
                b->info->unk54 = 1;
                a->info->unk54 = 0;
            }
        }
    }
}

// Tag mode: a passes "it" on to b.
void func_800643E8(Racer *a, Racer *b) {
    if (D_800D7620.unk58 == 0 && D_800D8520.mode == 7 && a->info->unk54) {
        a->info->unk54 = 0;
        b->info->unk54 = 1;
    }
}

void func_80064430(Racer *r) {
    if (D_800D7620.unk58 == 0 && D_800D8520.mode == 5) {
        r->info->score++;
    }
}
