// What the racers do to each other: event counts, the messages about them and the scores of the game modes.
// (0x800635B0 - 0x8006446C)
#include "common.h"
#include "ultra.h"
#include "ai/route.h"
#include "core/util.h"
#include "gfx/video.h"
#include "menu/text.h"
#include "race/race_event.h"
#include "race/race_load.h"

// What a weapon does, by weapon.
static char *s_weapon_hit_words[WEAPON_COUNT] = {
    "WT_NULL",     // none
    "Hit",         // hands
    "Nailed",      // spiked club
    "Bonked",      // lead pipe
    "Beaten",      // baseball bat
    "Clubbed",     // baton
    "Pounded",     // hammer
    "Racked",      // pool cue
    "Clocked",     // pipe wrench
    "Embarrassed", // banana
    "Prodded",     // cattle prod
    "Zapped",      // tazer
    "Maced",       // mace spray
    "Whacked",     // nunchaku
    "Cracked",     // chain
};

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
        case RACER_EVENT_HIT:
            sprintf(p->top_text, "Hit %s!", name);
            p->top_alpha = 255.0f;
            break;
        case RACER_EVENT_HIT_COP:
            sprintf(p->top_text, "Hit %s!", name);
            p->top_alpha = 255.0f;
            break;
        case RACER_EVENT_KO:
            sprintf(p->top_text, "K.O.ed %s!", name);
            p->top_alpha = 255.0f;
            break;
        case RACER_EVENT_KO_COP:
            sprintf(p->top_text, "K.O.ed %s!", name);
            p->top_alpha = 255.0f;
            break;
        case RACER_EVENT_CRASHED_OTHER:
            sprintf(p->top_text, "Crashed %s!", name);
            p->top_alpha = 255.0f;
            break;
        case RACER_EVENT_CRASHED_COP:
            sprintf(p->top_text, "Crashed %s!", name);
            p->top_alpha = 255.0f;
            break;
        case RACER_EVENT_TAG_TEAM:
            sprintf(p->top_text, "Tag-teamed %s.", name);
            p->top_alpha = 255.0f;
            break;
        case RACER_EVENT_OUCH:
            sprintf(p->top_text, "%s says ouch!", name);
            p->top_alpha = 255.0f;
            break;
        case RACER_EVENT_THUD:
            sprintf(p->top_text, "%s went thud!", name);
            p->top_alpha = 255.0f;
            break;
        case RACER_EVENT_WAS_HIT:
            sprintf(p->bottom_text, "%s by %s", s_weapon_hit_words[n], name);
            p->bottom_alpha = 255.0f;
            break;
        case RACER_EVENT_HIT_BY_COP:
            sprintf(p->bottom_text, "%s by %s", s_weapon_hit_words[n], name);
            p->bottom_alpha = 255.0f;
            break;
        case RACER_EVENT_STUNNED:
            sprintf(p->bottom_text, "Stunned by %s", name);
            p->bottom_alpha = 255.0f;
            break;
        case RACER_EVENT_BLINDED:
            sprintf(p->bottom_text, "Blinded by %s", name);
            p->bottom_alpha = 255.0f;
            break;
        case RACER_EVENT_WAS_KO:
            sprintf(p->bottom_text, "K.O.ed by %s", name);
            p->bottom_alpha = 255.0f;
            break;
        case RACER_EVENT_WAS_CRASHED:
            sprintf(p->bottom_text, "Crashed by %s", name);
            p->bottom_alpha = 255.0f;
            break;
        case RACER_EVENT_BIT_IT:
            sprintf(p->bottom_text, "%s bit it.", name);
            p->bottom_alpha = 255.0f;
            break;
        case RACER_EVENT_BUSTED:
            sprintf(p->bottom_text, "Busted by %s", name);
            p->bottom_alpha = 255.0f;
            break;
        case RACER_EVENT_SLIDE_START:
            RR_strCopy(p->bottom_text, "Oh $/*+!");
            p->bottom_alpha = 255.0f;
            break;
        case RACER_EVENT_SLIDE_SAVED:
            RR_strCopy(p->bottom_text, "Whew.");
            p->bottom_alpha = 255.0f;
            break;
        case RACER_EVENT_ROADKILL:
            RR_strCopy(p->bottom_text, "You're roadkill!");
            p->bottom_alpha = 255.0f;
            break;
        case RACER_EVENT_ROTATION:
            sprintf(p->bottom_text, "%ld rotation!", (n + 45) / 90 * 90);
            p->bottom_alpha = 255.0f;
            break;
        case RACER_EVENT_ENDO:
            sprintf(p->bottom_text, "%ld endo!", (n + 45) / 90 * 90);
            p->bottom_alpha = 255.0f;
            break;
        case RACER_EVENT_BARREL_ROLL:
            sprintf(p->bottom_text, "%ld barrel roll!", (n + 45) / 90 * 90);
            p->bottom_alpha = 255.0f;
            break;
        case RACER_EVENT_CASCADE:
            sprintf(p->bottom_text, "Cascade!");
            p->bottom_alpha = 255.0f;
            break;
        case RACER_EVENT_JAMMED:
            sprintf(p->top_text, "Jammed %s!", name);
            p->top_alpha = 255.0f;
            break;
        case RACER_EVENT_WAS_JAMMED:
            sprintf(p->bottom_text, "Wrenched by %s!", name);
            p->bottom_alpha = 255.0f;
            break;
        case RACER_EVENT_PED_HIT:
            sprintf(p->top_text, "Splat!");
            p->top_alpha = 255.0f;
            sprintf(p->bottom_text, "Total: %d", e->count[RACER_EVENT_PED_HIT] + e->count[RACER_EVENT_PED_RUN_OVER]);
            p->bottom_alpha = 255.0f;
            break;
        case RACER_EVENT_PED_RUN_OVER:
            sprintf(p->top_text, "Bump.");
            p->top_alpha = 255.0f;
            sprintf(p->bottom_text, "Total: %d", e->count[RACER_EVENT_PED_HIT] + e->count[RACER_EVENT_PED_RUN_OVER]);
            p->bottom_alpha = 255.0f;
            break;
        case RACER_EVENT_STOLE_WEAPON:
            sprintf(p->bottom_text, "Stole weapon from %s!", name);
            p->bottom_alpha = 255.0f;
            break;
        case RACER_EVENT_LOST_WEAPON:
            sprintf(p->bottom_text, "Weapon swiped by %s!", name);
            p->bottom_alpha = 255.0f;
            break;
        case RACER_EVENT_SHORTCUT_SMALL:
            sprintf(p->bottom_text, "Cheat much?");
            p->bottom_alpha = 255.0f;
            break;
        case RACER_EVENT_SHORTCUT_MEDIUM:
            sprintf(p->bottom_text, "Cheating is frowned upon.");
            p->bottom_alpha = 255.0f;
            break;
        case RACER_EVENT_SHORTCUT_LARGE:
            sprintf(p->bottom_text, "Cheaters never prosper.");
            p->bottom_alpha = 255.0f;
            break;
        case RACER_EVENT_DRAMATIC_FINISH:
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
                    RR_racerEventAdd(&bk->blame.last_hitter->events, RACER_EVENT_CRASHED_OTHER, r->name, 0);
                    RR_scoreCrash(bk->blame.last_hitter, r);
                } else {
                    RR_racerEventAdd(&bk->blame.racer->events, RACER_EVENT_CRASHED_OTHER, r->name, 0);
                    RR_scoreCrash(bk->blame.racer, r);
                    RR_racerEventAdd(&bk->blame.last_hitter->events, RACER_EVENT_THUD, r->name, 0);
                }
                if (r->gang == GANG_COPS) {
                    RR_racerEventAdd(&bk->blame.last_hitter->events, RACER_EVENT_CRASHED_COP, r->name, 0);
                } else if (r->gang == bk->blame.last_hitter->gang) {
                    RR_racerEventAdd(&bk->blame.last_hitter->events, RACER_EVENT_DOWNED_OWN_GANG, r->name, 0);
                } else {
                    RR_racerEventAdd(&bk->blame.last_hitter->events, RACER_EVENT_DOWNED_OTHER_GANG, r->name, 0);
                }
                RR_racerEventAdd(&bk->blame.racer->events, RACER_EVENT_CHAIN_CRASH, r->name, 0);
                RR_racerEventRaise(&bk->blame.racer->events, RACER_EVENT_CASCADE, bk->blame.chain);
                if (bk->blame.racer == r) {
                    RR_racerEventAdd(&r->events, RACER_EVENT_WAS_CRASHED, r->name, 0);
                    RR_racerEventAdd(&r->events, RACER_EVENT_BIT_IT, r->name, 0);
                } else {
                    RR_racerEventAdd(&r->events, RACER_EVENT_WAS_CRASHED, bk->blame.racer->name, 0);
                }
            } else {
                RR_racerEventAdd(&bk->blame.last_hitter->events, RACER_EVENT_CRASHED_OTHER, r->name, 0);
                RR_scoreCrash(bk->blame.last_hitter, r);
                if (r->gang == GANG_COPS) {
                    RR_racerEventAdd(&bk->blame.last_hitter->events, RACER_EVENT_CRASHED_COP, r->name, 0);
                } else if (r->gang == bk->blame.last_hitter->gang) {
                    RR_racerEventAdd(&bk->blame.last_hitter->events, RACER_EVENT_DOWNED_OWN_GANG, r->name, 0);
                } else {
                    RR_racerEventAdd(&bk->blame.last_hitter->events, RACER_EVENT_DOWNED_OTHER_GANG, r->name, 0);
                }
                RR_racerEventAdd(&r->events, RACER_EVENT_WAS_CRASHED, bk->blame.last_hitter->name, 0);
                bk->blame.racer = bk->blame.last_hitter;
                bk->blame.chain = 0;
                rd->blame.racer = bk->blame.last_hitter;
                rd->blame.chain = 0;
            }
        } else {
            RR_racerEventAdd(&bk->blame.last_hitter->events, RACER_EVENT_CRASHED_OTHER, r->name, 0);
            RR_scoreCrash(bk->blame.last_hitter, r);
            if (r->gang == GANG_COPS) {
                RR_racerEventAdd(&bk->blame.last_hitter->events, RACER_EVENT_CRASHED_COP, r->name, 0);
            } else if (r->gang == bk->blame.last_hitter->gang) {
                RR_racerEventAdd(&bk->blame.last_hitter->events, RACER_EVENT_DOWNED_OWN_GANG, r->name, 0);
            } else {
                RR_racerEventAdd(&bk->blame.last_hitter->events, RACER_EVENT_DOWNED_OTHER_GANG, r->name, 0);
            }
            RR_racerEventAdd(&r->events, RACER_EVENT_WAS_CRASHED, bk->blame.last_hitter->name, 0);
            bk->blame.racer = bk->blame.last_hitter;
            bk->blame.chain = 0;
            rd->blame.racer = bk->blame.last_hitter;
            rd->blame.chain = 0;
        }
    } else {
        RR_racerEventAdd(&r->events, RACER_EVENT_WAS_CRASHED, r->name, 0);
        RR_racerEventAdd(&r->events, RACER_EVENT_BIT_IT, r->name, 0);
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
                          255, 255, 255, p->top_alpha, 0, 255, 0, (u8)p->top_alpha / 2,
                          FONT_SMALL_2, 1, 1, 0.75f);
        }
        if (p->bottom_alpha > 84.15f) {
            RR_textDrawEx(p->bottom_text, p->bottom_x * g_screen_width / 320.0f, p->bottom_y * g_screen_height / 240.0f,
                          255, 255, 255, p->bottom_alpha, 255, 0, 0, (u8)p->bottom_alpha / 2,
                          FONT_SMALL_2, 1, 1, 0.75f);
        }
        p->top_alpha -= g_frame_dt * 63.75f;
        p->bottom_alpha -= g_frame_dt * 63.75f;
    }
}

// a has made b crash: scores it in the game modes that count that.
void RR_scoreCrash(Racer *a, Racer *b) {
    if (g_race.is_over == 0 && a != b) {
        if (g_race_setup.mode == GAME_MODE_DEATHMATCH) {
            a->info->score++;
        } else if (g_race_setup.mode == GAME_MODE_COP) {
            if (b != &g_racers[0] && a == &g_racers[0] && b->info->racing) {
                a->info->score++;
                b->info->busted = 1;
                b->info->racing = 0;
                b->race_time += (u32)(g_race.time * 100.0f);
                g_race.racers_left--;
                g_race.busted++;
            }
        } else if (g_race_setup.mode == GAME_MODE_TAG) {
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
        if (g_race_setup.mode == GAME_MODE_DEATHMATCH) {
            a->info->score++;
        } else if (g_race_setup.mode == GAME_MODE_COP) {
            if (b != &g_racers[0] && a == &g_racers[0] && b->info->racing) {
                a->info->score++;
                b->info->busted = 1;
                b->info->racing = 0;
                b->race_time += (u32)(g_race.time * 100.0f);
                g_race.racers_left--;
                g_race.busted++;
            }
        } else if (g_race_setup.mode == GAME_MODE_TAG) {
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
    if (g_race.is_over == 0 && g_race_setup.mode == GAME_MODE_TAG && a->info->is_it) {
        a->info->is_it = 0;
        b->info->is_it = 1;
    }
}

void RR_scorePedHit(Racer *r) {
    if (g_race.is_over == 0 && g_race_setup.mode == GAME_MODE_PED_HUNT) {
        r->info->score++;
    }
}
