// What the racers do to each other: event counts, the messages about them and the scores of the game modes.
// (0x800635B0 - 0x8006446C)
#include "common.h"
#include "body.h"
#include "bike.h"
#include "race.h"
#include "text.h"

extern Racer g_racers[];
extern char *s_weapon_hit_words[];          // what a weapon does ("Clubbed"), by weapon
extern s32 g_screen_width;
extern s32 g_screen_height;

s32 sprintf(char *buf, const char *fmt, ...);
s32 RR_strCopy(char *dst, char *src);

void RR_eventMessageClear(EventMessage *p) {
    p->is_on = 0;
    p->top_x = 0;
    p->top_y = 0;
    p->bottom_x = 0;
    p->bottom_y = 0;
    p->top_alpha = 0.0f;
    p->bottom_alpha = 0.0f;
}

// Turns the messages on, for the upper (0) or lower (1) view.
void RR_eventMessageOn(RacerEvents *e, s32 view) {
    EventMessage *p = &e->msg;

    p->is_on = 1;
    if (view == 0) {
        p->top_x = 20;
        p->top_y = 50;
        p->bottom_x = 20;
        p->bottom_y = 82;
    } else if (view == 1) {
        p->top_x = 20;
        p->top_y = 166;
        p->bottom_x = 20;
        p->bottom_y = 194;
    }
}

void RR_racerEventsClear(RacerEvents *e) {
    s32 i;

    for (i = 0; i < 45; i++) {
        e->count[i] = 0;
    }
    RR_eventMessageClear(&e->msg);
}

void RR_hitInfoClear(HitInfo *p) {
    p->last_hitter = NULL;
    p->racer = NULL;
    p->time = 0.0f;
    p->chain = 0;
}

void RR_hitInfoTick(HitInfo *p) {
    if (p->time > 0.0f) {
        p->time -= g_frame_dt;
        if (p->time < 0.0f) {
            p->last_hitter = NULL;
            p->racer = NULL;
            p->chain = 0;
            p->time = 0.0f;
        }
    }
}

// Writes the message for an event: name is the other racer's, n depends on the event (a weapon, an angle).
void RR_eventMessageSet(RacerEvents *e, s32 event, char *name, s32 n) {
    EventMessage *p = &e->msg;

    if (p->is_on) {
        switch (event) {
        case 1:
            sprintf(p->top_text, "Hit %s!", name);
            p->top_alpha = 255.0f;
            break;
        case 30:
            sprintf(p->top_text, "Hit %s!", name);
            p->top_alpha = 255.0f;
            break;
        case 3:
            sprintf(p->top_text, "K.O.ed %s!", name);
            p->top_alpha = 255.0f;
            break;
        case 32:
            sprintf(p->top_text, "K.O.ed %s!", name);
            p->top_alpha = 255.0f;
            break;
        case 5:
            sprintf(p->top_text, "Crashed %s!", name);
            p->top_alpha = 255.0f;
            break;
        case 33:
            sprintf(p->top_text, "Crashed %s!", name);
            p->top_alpha = 255.0f;
            break;
        case 8:
            sprintf(p->top_text, "Tag-teamed %s.", name);
            p->top_alpha = 255.0f;
            break;
        case 12:
            sprintf(p->top_text, "%s says ouch!", name);
            p->top_alpha = 255.0f;
            break;
        case 13:
            sprintf(p->top_text, "%s went thud!", name);
            p->top_alpha = 255.0f;
            break;
        case 2:
            sprintf(p->bottom_text, "%s by %s", s_weapon_hit_words[n], name);
            p->bottom_alpha = 255.0f;
            break;
        case 31:
            sprintf(p->bottom_text, "%s by %s", s_weapon_hit_words[n], name);
            p->bottom_alpha = 255.0f;
            break;
        case 36:
            sprintf(p->bottom_text, "Stunned by %s", name);
            p->bottom_alpha = 255.0f;
            break;
        case 37:
            sprintf(p->bottom_text, "Blinded by %s", name);
            p->bottom_alpha = 255.0f;
            break;
        case 4:
            sprintf(p->bottom_text, "K.O.ed by %s", name);
            p->bottom_alpha = 255.0f;
            break;
        case 6:
            sprintf(p->bottom_text, "Crashed by %s", name);
            p->bottom_alpha = 255.0f;
            break;
        case 7:
            sprintf(p->bottom_text, "%s bit it.", name);
            p->bottom_alpha = 255.0f;
            break;
        case 22:
            sprintf(p->bottom_text, "Busted by %s", name);
            p->bottom_alpha = 255.0f;
            break;
        case 14:
            RR_strCopy(p->bottom_text, "Oh $/*+!");
            p->bottom_alpha = 255.0f;
            break;
        case 15:
            RR_strCopy(p->bottom_text, "Whew.");
            p->bottom_alpha = 255.0f;
            break;
        case 28:
            RR_strCopy(p->bottom_text, "You're roadkill!");
            p->bottom_alpha = 255.0f;
            break;
        case 16:
            sprintf(p->bottom_text, "%ld rotation!", (n + 45) / 90 * 90);
            p->bottom_alpha = 255.0f;
            break;
        case 18:
            sprintf(p->bottom_text, "%ld endo!", (n + 45) / 90 * 90);
            p->bottom_alpha = 255.0f;
            break;
        case 20:
            sprintf(p->bottom_text, "%ld barrel roll!", (n + 45) / 90 * 90);
            p->bottom_alpha = 255.0f;
            break;
        case 11:
            sprintf(p->bottom_text, "Cascade!");
            p->bottom_alpha = 255.0f;
            break;
        case 25:
            sprintf(p->top_text, "Jammed %s!", name);
            p->top_alpha = 255.0f;
            break;
        case 26:
            sprintf(p->bottom_text, "Wrenched by %s!", name);
            p->bottom_alpha = 255.0f;
            break;
        case 23:
            sprintf(p->top_text, "Splat!");
            p->top_alpha = 255.0f;
            sprintf(p->bottom_text, "Total: %d", e->count[23] + e->count[24]);
            p->bottom_alpha = 255.0f;
            break;
        case 24:
            sprintf(p->top_text, "Bump.");
            p->top_alpha = 255.0f;
            sprintf(p->bottom_text, "Total: %d", e->count[23] + e->count[24]);
            p->bottom_alpha = 255.0f;
            break;
        case 39:
            sprintf(p->bottom_text, "Stole weapon from %s!", name);
            p->bottom_alpha = 255.0f;
            break;
        case 40:
            sprintf(p->bottom_text, "Weapon swiped by %s!", name);
            p->bottom_alpha = 255.0f;
            break;
        case 41:
            sprintf(p->bottom_text, "Cheat much?");
            p->bottom_alpha = 255.0f;
            break;
        case 42:
            sprintf(p->bottom_text, "Cheating is frowned upon.");
            p->bottom_alpha = 255.0f;
            break;
        case 43:
            sprintf(p->bottom_text, "Cheaters never prosper.");
            p->bottom_alpha = 255.0f;
            break;
        case 44:
            sprintf(p->bottom_text, "Dramatic finish!");
            p->bottom_alpha = 255.0f;
            break;
        }
    }
}

// Raises an event's count to n.
void RR_racerEventRaise(RacerEvents *e, s32 event, s32 n) {
    if (e->count[event] < n) {
        e->count[event] = n;
        RR_eventMessageSet(e, event, NULL, 0);
    }
}

// Counts an event.
void RR_racerEventAdd(RacerEvents *e, s32 event, char *name, s32 n) {
    e->count[event]++;
    RR_eventMessageSet(e, event, name, n);
}

void RR_scoreCrash(Racer *a, Racer *b);

// A racer has crashed: counts it for whoever hit it first and last, and for the racer itself.
void RR_racerCrashCount(Racer *r) {
    Bike *bk = r->bike;
    Rider *rd = r->rider;

    if (bk->blame.last_hitter != NULL) {
        if (bk->blame.racer != NULL) {
            if (bk->blame.racer != bk->blame.last_hitter) {
                if (bk->blame.racer == r) {
                    RR_racerEventAdd(&bk->blame.last_hitter->events, 5, r->name, 0);
                    RR_scoreCrash(bk->blame.last_hitter, r);
                } else {
                    RR_racerEventAdd(&bk->blame.racer->events, 5, r->name, 0);
                    RR_scoreCrash(bk->blame.racer, r);
                    RR_racerEventAdd(&bk->blame.last_hitter->events, 13, r->name, 0);
                }
                if (r->gang == 7) {
                    RR_racerEventAdd(&bk->blame.last_hitter->events, 33, r->name, 0);
                } else if (r->gang == bk->blame.last_hitter->gang) {
                    RR_racerEventAdd(&bk->blame.last_hitter->events, 34, r->name, 0);
                } else {
                    RR_racerEventAdd(&bk->blame.last_hitter->events, 35, r->name, 0);
                }
                RR_racerEventAdd(&bk->blame.racer->events, 10, r->name, 0);
                RR_racerEventRaise(&bk->blame.racer->events, 11, bk->blame.chain);
                if (bk->blame.racer == r) {
                    RR_racerEventAdd(&r->events, 6, r->name, 0);
                    RR_racerEventAdd(&r->events, 7, r->name, 0);
                } else {
                    RR_racerEventAdd(&r->events, 6, bk->blame.racer->name, 0);
                }
            } else {
                RR_racerEventAdd(&bk->blame.last_hitter->events, 5, r->name, 0);
                RR_scoreCrash(bk->blame.last_hitter, r);
                if (r->gang == 7) {
                    RR_racerEventAdd(&bk->blame.last_hitter->events, 33, r->name, 0);
                } else if (r->gang == bk->blame.last_hitter->gang) {
                    RR_racerEventAdd(&bk->blame.last_hitter->events, 34, r->name, 0);
                } else {
                    RR_racerEventAdd(&bk->blame.last_hitter->events, 35, r->name, 0);
                }
                RR_racerEventAdd(&r->events, 6, bk->blame.last_hitter->name, 0);
                bk->blame.racer = bk->blame.last_hitter;
                bk->blame.chain = 0;
                rd->blame.racer = bk->blame.last_hitter;
                rd->blame.chain = 0;
            }
        } else {
            RR_racerEventAdd(&bk->blame.last_hitter->events, 5, r->name, 0);
            RR_scoreCrash(bk->blame.last_hitter, r);
            if (r->gang == 7) {
                RR_racerEventAdd(&bk->blame.last_hitter->events, 33, r->name, 0);
            } else if (r->gang == bk->blame.last_hitter->gang) {
                RR_racerEventAdd(&bk->blame.last_hitter->events, 34, r->name, 0);
            } else {
                RR_racerEventAdd(&bk->blame.last_hitter->events, 35, r->name, 0);
            }
            RR_racerEventAdd(&r->events, 6, bk->blame.last_hitter->name, 0);
            bk->blame.racer = bk->blame.last_hitter;
            bk->blame.chain = 0;
            rd->blame.racer = bk->blame.last_hitter;
            rd->blame.chain = 0;
        }
    } else {
        RR_racerEventAdd(&r->events, 6, r->name, 0);
        RR_racerEventAdd(&r->events, 7, r->name, 0);
        RR_scoreCrash(r, r);
        bk->blame.racer = r;
        bk->blame.chain = 0;
        rd->blame.racer = r;
        rd->blame.chain = 0;
    }
}

// Draws the two message lines, each while its brightness (255 falling by 63.75 a second) is above a third.
void RR_eventMessageDraw(EventMessage *p) {
    if (p->is_on) {
        if (p->top_alpha > 84.15f) {
            RR_textDrawEx(p->top_text, p->top_x * g_screen_width / 320.0f, p->top_y * g_screen_height / 240.0f,
                          255, 255, 255, p->top_alpha, 0, 255, 0, (u8)p->top_alpha / 2, 2, 1, 1, 0.75f);
        }
        if (p->bottom_alpha > 84.15f) {
            RR_textDrawEx(p->bottom_text, p->bottom_x * g_screen_width / 320.0f, p->bottom_y * g_screen_height / 240.0f,
                          255, 255, 255, p->bottom_alpha, 255, 0, 0, (u8)p->bottom_alpha / 2, 2, 1, 1, 0.75f);
        }
        p->top_alpha -= g_frame_dt * 63.75f;
        p->bottom_alpha -= g_frame_dt * 63.75f;
    }
}

// a has made b crash: scores it in the game modes that count that.
void RR_scoreCrash(Racer *a, Racer *b) {
    if (g_race.is_over == 0 && a != b) {
        if (g_race_setup.mode == 6) {
            a->info->score++;
        } else if (g_race_setup.mode == 8) {
            if (b != &g_racers[0] && a == &g_racers[0] && b->info->racing) {
                a->info->score++;
                b->info->busted = 1;
                b->info->racing = 0;
                b->race_time += (u32)(g_race.time * 100.0f);
                g_race.racers_left--;
                g_race.busted++;
            }
        } else if (g_race_setup.mode == 7) {
            if (b->info->is_it) {
                a->info->score++;
            } else if (a->info->is_it) {
                b->info->is_it = 1;
                a->info->is_it = 0;
            }
        }
    }
}

// The same for knocking b out.
void RR_scoreKnockout(Racer *a, Racer *b) {
    if (g_race.is_over == 0 && a != b) {
        if (g_race_setup.mode == 6) {
            a->info->score++;
        } else if (g_race_setup.mode == 8) {
            if (b != &g_racers[0] && a == &g_racers[0] && b->info->racing) {
                a->info->score++;
                b->info->busted = 1;
                b->info->racing = 0;
                b->race_time += (u32)(g_race.time * 100.0f);
                g_race.racers_left--;
                g_race.busted++;
            }
        } else if (g_race_setup.mode == 7) {
            if (b->info->is_it) {
                a->info->score++;
            } else if (a->info->is_it) {
                b->info->is_it = 1;
                a->info->is_it = 0;
            }
        }
    }
}

// Tag mode: a passes "it" on to b.
void RR_tagPass(Racer *a, Racer *b) {
    if (g_race.is_over == 0 && g_race_setup.mode == 7 && a->info->is_it) {
        a->info->is_it = 0;
        b->info->is_it = 1;
    }
}

void RR_scorePedHit(Racer *r) {
    if (g_race.is_over == 0 && g_race_setup.mode == 5) {
        r->info->score++;
    }
}
