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

// Alpha of a new message; it fades out in 4 seconds and is drawn while it is above a third.
#define MESSAGE_ALPHA 255.0f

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

// Turns a racer's messages off: both lines invisible (alpha 0) and their places 0. The texts stay but aren't drawn.
void RR_eventMessageClear(EventMessage *msg) {
    msg->is_on = 0;
    msg->top_x = 0;
    msg->top_y = 0;
    msg->bottom_x = 0;
    msg->bottom_y = 0;
    msg->top_alpha = 0.0f;
    msg->bottom_alpha = 0.0f;
}

// Turns a player's messages on and sets where his two lines go, on a 320 x 240 screen: for the upper (0) or lower (1)
// view. Other views get no places, as four views show no messages.
void RR_eventMessageOn(RacerEvents *events, s32 view) {
    EventMessage *msg = &events->msg;

    msg->is_on = 1;
    if (view == 0) {
        msg->top_x = 20;
        msg->top_y = 50;
        msg->bottom_x = 20;
        msg->bottom_y = 82;
    } else if (view == 1) {
        msg->top_x = 20;
        msg->top_y = 166;
        msg->bottom_x = 20;
        msg->bottom_y = 194;
    }
}

// Sets all of a racer's event counts to 0 and turns his messages off, before a race.
void RR_racerEventsClear(RacerEvents *events) {
    s32 i;

    for (i = 0; i < RACER_EVENT_COUNT; i++) {
        events->count[i] = 0;
    }
    RR_eventMessageClear(&events->msg);
}

// Nobody is to blame any more: clears who hit last, who started the chain, its length and the time left.
void RR_hitInfoClear(HitInfo *blame) {
    blame->last_hitter = NULL;
    blame->racer = NULL;
    blame->time = 0.0f;
    blame->chain = 0;
}

// Counts down the time for which somebody is to blame for a hit, by a frame. When it runs out the blame is cleared. A
// time of 0 doesn't run out, so blame set without a time stays.
void RR_hitInfoTick(HitInfo *blame) {
    if (blame->time > 0.0f) {
        blame->time -= g_frame_dt;
        if (blame->time < 0.0f) {
            blame->last_hitter = NULL;
            blame->racer = NULL;
            blame->chain = 0;
            blame->time = 0.0f;
        }
    }
}

// Writes the message for an event, if the racer's messages are on: what he did goes to the upper line, what was done
// to him or how he rode to the lower one, and that line gets its full alpha again. Events without a case have no
// message.
// name is the other racer's; value is the weapon (WAS_HIT, HIT_BY_COP) or the angle in degrees (ROTATION, ENDO,
// BARREL_ROLL), which is rounded to quarter turns. The pedestrian events also show their total.
void RR_eventMessageSet(RacerEvents *events, s32 event, char *name, s32 value) {
    EventMessage *msg = &events->msg;

    if (msg->is_on) {
        switch (event) {
        // What the player did to somebody: the top line.
        case RACER_EVENT_HIT:
            sprintf(msg->top_text, "Hit %s!", name);
            msg->top_alpha = MESSAGE_ALPHA;
            break;
        case RACER_EVENT_HIT_COP:
            sprintf(msg->top_text, "Hit %s!", name);
            msg->top_alpha = MESSAGE_ALPHA;
            break;
        case RACER_EVENT_KO:
            sprintf(msg->top_text, "K.O.ed %s!", name);
            msg->top_alpha = MESSAGE_ALPHA;
            break;
        case RACER_EVENT_KO_COP:
            sprintf(msg->top_text, "K.O.ed %s!", name);
            msg->top_alpha = MESSAGE_ALPHA;
            break;
        case RACER_EVENT_CRASHED_OTHER:
            sprintf(msg->top_text, "Crashed %s!", name);
            msg->top_alpha = MESSAGE_ALPHA;
            break;
        case RACER_EVENT_CRASHED_COP:
            sprintf(msg->top_text, "Crashed %s!", name);
            msg->top_alpha = MESSAGE_ALPHA;
            break;
        case RACER_EVENT_TAG_TEAM:
            sprintf(msg->top_text, "Tag-teamed %s.", name);
            msg->top_alpha = MESSAGE_ALPHA;
            break;
        case RACER_EVENT_OUCH:
            sprintf(msg->top_text, "%s says ouch!", name);
            msg->top_alpha = MESSAGE_ALPHA;
            break;
        case RACER_EVENT_THUD:
            sprintf(msg->top_text, "%s went thud!", name);
            msg->top_alpha = MESSAGE_ALPHA;
            break;
        // What happened to the player: the bottom line.
        case RACER_EVENT_WAS_HIT:
            sprintf(msg->bottom_text, "%s by %s", s_weapon_hit_words[value], name);
            msg->bottom_alpha = MESSAGE_ALPHA;
            break;
        case RACER_EVENT_HIT_BY_COP:
            sprintf(msg->bottom_text, "%s by %s", s_weapon_hit_words[value], name);
            msg->bottom_alpha = MESSAGE_ALPHA;
            break;
        case RACER_EVENT_STUNNED:
            sprintf(msg->bottom_text, "Stunned by %s", name);
            msg->bottom_alpha = MESSAGE_ALPHA;
            break;
        case RACER_EVENT_BLINDED:
            sprintf(msg->bottom_text, "Blinded by %s", name);
            msg->bottom_alpha = MESSAGE_ALPHA;
            break;
        case RACER_EVENT_WAS_KO:
            sprintf(msg->bottom_text, "K.O.ed by %s", name);
            msg->bottom_alpha = MESSAGE_ALPHA;
            break;
        case RACER_EVENT_WAS_CRASHED:
            sprintf(msg->bottom_text, "Crashed by %s", name);
            msg->bottom_alpha = MESSAGE_ALPHA;
            break;
        case RACER_EVENT_BIT_IT:
            sprintf(msg->bottom_text, "%s bit it.", name);
            msg->bottom_alpha = MESSAGE_ALPHA;
            break;
        case RACER_EVENT_BUSTED:
            sprintf(msg->bottom_text, "Busted by %s", name);
            msg->bottom_alpha = MESSAGE_ALPHA;
            break;
        case RACER_EVENT_SLIDE_START:
            RR_strCopy(msg->bottom_text, "Oh $/*+!");
            msg->bottom_alpha = MESSAGE_ALPHA;
            break;
        case RACER_EVENT_SLIDE_SAVED:
            RR_strCopy(msg->bottom_text, "Whew.");
            msg->bottom_alpha = MESSAGE_ALPHA;
            break;
        case RACER_EVENT_ROADKILL:
            RR_strCopy(msg->bottom_text, "You're roadkill!");
            msg->bottom_alpha = MESSAGE_ALPHA;
            break;
        // Stunts; value is the angle, rounded to a quarter turn.
        case RACER_EVENT_ROTATION:
            sprintf(msg->bottom_text, "%ld rotation!", (value + 45) / 90 * 90);
            msg->bottom_alpha = MESSAGE_ALPHA;
            break;
        case RACER_EVENT_ENDO:
            sprintf(msg->bottom_text, "%ld endo!", (value + 45) / 90 * 90);
            msg->bottom_alpha = MESSAGE_ALPHA;
            break;
        case RACER_EVENT_BARREL_ROLL:
            sprintf(msg->bottom_text, "%ld barrel roll!", (value + 45) / 90 * 90);
            msg->bottom_alpha = MESSAGE_ALPHA;
            break;
        case RACER_EVENT_CASCADE:
            sprintf(msg->bottom_text, "Cascade!");
            msg->bottom_alpha = MESSAGE_ALPHA;
            break;
        // A weapon in the wheel: whoever did it, and whoever it was done to.
        case RACER_EVENT_JAMMED:
            sprintf(msg->top_text, "Jammed %s!", name);
            msg->top_alpha = MESSAGE_ALPHA;
            break;
        case RACER_EVENT_WAS_JAMMED:
            sprintf(msg->bottom_text, "Wrenched by %s!", name);
            msg->bottom_alpha = MESSAGE_ALPHA;
            break;
        // Pedestrians: both lines, the bottom one with the total of both kinds.
        case RACER_EVENT_PED_HIT:
            sprintf(msg->top_text, "Splat!");
            msg->top_alpha = MESSAGE_ALPHA;
            sprintf(msg->bottom_text, "Total: %d",
                    events->count[RACER_EVENT_PED_HIT] + events->count[RACER_EVENT_PED_RUN_OVER]);
            msg->bottom_alpha = MESSAGE_ALPHA;
            break;
        case RACER_EVENT_PED_RUN_OVER:
            sprintf(msg->top_text, "Bump.");
            msg->top_alpha = MESSAGE_ALPHA;
            sprintf(msg->bottom_text, "Total: %d",
                    events->count[RACER_EVENT_PED_HIT] + events->count[RACER_EVENT_PED_RUN_OVER]);
            msg->bottom_alpha = MESSAGE_ALPHA;
            break;
        // Weapons taken, shortcuts by length, and a close finish.
        case RACER_EVENT_STOLE_WEAPON:
            sprintf(msg->bottom_text, "Stole weapon from %s!", name);
            msg->bottom_alpha = MESSAGE_ALPHA;
            break;
        case RACER_EVENT_LOST_WEAPON:
            sprintf(msg->bottom_text, "Weapon swiped by %s!", name);
            msg->bottom_alpha = MESSAGE_ALPHA;
            break;
        case RACER_EVENT_SHORTCUT_SMALL:
            sprintf(msg->bottom_text, "Cheat much?");
            msg->bottom_alpha = MESSAGE_ALPHA;
            break;
        case RACER_EVENT_SHORTCUT_MEDIUM:
            sprintf(msg->bottom_text, "Cheating is frowned upon.");
            msg->bottom_alpha = MESSAGE_ALPHA;
            break;
        case RACER_EVENT_SHORTCUT_LARGE:
            sprintf(msg->bottom_text, "Cheaters never prosper.");
            msg->bottom_alpha = MESSAGE_ALPHA;
            break;
        case RACER_EVENT_DRAMATIC_FINISH:
            sprintf(msg->bottom_text, "Dramatic finish!");
            msg->bottom_alpha = MESSAGE_ALPHA;
            break;
        }
    }
}

// Raises an event's count to count and shows its message, if it was lower: for records such as the longest chain of
// crashes. The message gets no name.
void RR_racerEventRaise(RacerEvents *events, s32 event, s32 count) {
    if (events->count[event] < count) {
        events->count[event] = count;
        RR_eventMessageSet(events, event, NULL, 0);
    }
}

// Counts an event for a racer and shows its message. The counts are used by the statistics, the bonus and some rules.
// name and value: see RR_eventMessageSet.
void RR_racerEventAdd(RacerEvents *events, s32 event, char *name, s32 value) {
    events->count[event]++;
    RR_eventMessageSet(events, event, name, value);
}

void RR_scoreCrash(Racer *hitter, Racer *victim);

// A racer has crashed: counts it for whoever is to blame, scores it (RR_scoreCrash), and counts it for the racer
// itself. blame.last_hitter hit him last; blame.racer, if there is one, started the chain of crashes.
// Two different ones: the starter gets the crash (the last hitter, if the racer himself started it) and the chain's
// length, the last hitter the event for a cop, his own gang or another. Only the last hitter: he gets it all and
// starts a new chain. Nobody: the racer's own fault. A new chain is noted in the bike's and the rider's blame, so that
// those they knock over count for it.
void RR_racerCrashCount(Racer *racer) {
    Bike *bike = racer->bike;
    Rider *rider = racer->rider;

    if (bike->blame.last_hitter != NULL) {
        if (bike->blame.racer != NULL) {
            if (bike->blame.racer != bike->blame.last_hitter) {
                if (bike->blame.racer == racer) {
                    RR_racerEventAdd(&bike->blame.last_hitter->events, RACER_EVENT_CRASHED_OTHER, racer->name, 0);
                    RR_scoreCrash(bike->blame.last_hitter, racer);
                } else {
                    RR_racerEventAdd(&bike->blame.racer->events, RACER_EVENT_CRASHED_OTHER, racer->name, 0);
                    RR_scoreCrash(bike->blame.racer, racer);
                    RR_racerEventAdd(&bike->blame.last_hitter->events, RACER_EVENT_THUD, racer->name, 0);
                }
                if (racer->gang == GANG_COPS) {
                    RR_racerEventAdd(&bike->blame.last_hitter->events, RACER_EVENT_CRASHED_COP, racer->name, 0);
                } else if (racer->gang == bike->blame.last_hitter->gang) {
                    RR_racerEventAdd(&bike->blame.last_hitter->events, RACER_EVENT_DOWNED_OWN_GANG, racer->name, 0);
                } else {
                    RR_racerEventAdd(&bike->blame.last_hitter->events, RACER_EVENT_DOWNED_OTHER_GANG, racer->name, 0);
                }
                RR_racerEventAdd(&bike->blame.racer->events, RACER_EVENT_CHAIN_CRASH, racer->name, 0);
                RR_racerEventRaise(&bike->blame.racer->events, RACER_EVENT_CASCADE, bike->blame.chain);
                if (bike->blame.racer == racer) {
                    RR_racerEventAdd(&racer->events, RACER_EVENT_WAS_CRASHED, racer->name, 0);
                    RR_racerEventAdd(&racer->events, RACER_EVENT_BIT_IT, racer->name, 0);
                } else {
                    RR_racerEventAdd(&racer->events, RACER_EVENT_WAS_CRASHED, bike->blame.racer->name, 0);
                }
            } else {
                RR_racerEventAdd(&bike->blame.last_hitter->events, RACER_EVENT_CRASHED_OTHER, racer->name, 0);
                RR_scoreCrash(bike->blame.last_hitter, racer);
                if (racer->gang == GANG_COPS) {
                    RR_racerEventAdd(&bike->blame.last_hitter->events, RACER_EVENT_CRASHED_COP, racer->name, 0);
                } else if (racer->gang == bike->blame.last_hitter->gang) {
                    RR_racerEventAdd(&bike->blame.last_hitter->events, RACER_EVENT_DOWNED_OWN_GANG, racer->name, 0);
                } else {
                    RR_racerEventAdd(&bike->blame.last_hitter->events, RACER_EVENT_DOWNED_OTHER_GANG, racer->name, 0);
                }
                RR_racerEventAdd(&racer->events, RACER_EVENT_WAS_CRASHED, bike->blame.last_hitter->name, 0);
                bike->blame.racer = bike->blame.last_hitter;
                bike->blame.chain = 0;
                rider->blame.racer = bike->blame.last_hitter;
                rider->blame.chain = 0;
            }
        } else {
            RR_racerEventAdd(&bike->blame.last_hitter->events, RACER_EVENT_CRASHED_OTHER, racer->name, 0);
            RR_scoreCrash(bike->blame.last_hitter, racer);
            if (racer->gang == GANG_COPS) {
                RR_racerEventAdd(&bike->blame.last_hitter->events, RACER_EVENT_CRASHED_COP, racer->name, 0);
            } else if (racer->gang == bike->blame.last_hitter->gang) {
                RR_racerEventAdd(&bike->blame.last_hitter->events, RACER_EVENT_DOWNED_OWN_GANG, racer->name, 0);
            } else {
                RR_racerEventAdd(&bike->blame.last_hitter->events, RACER_EVENT_DOWNED_OTHER_GANG, racer->name, 0);
            }
            RR_racerEventAdd(&racer->events, RACER_EVENT_WAS_CRASHED, bike->blame.last_hitter->name, 0);
            bike->blame.racer = bike->blame.last_hitter;
            bike->blame.chain = 0;
            rider->blame.racer = bike->blame.last_hitter;
            rider->blame.chain = 0;
        }
    } else {
        RR_racerEventAdd(&racer->events, RACER_EVENT_WAS_CRASHED, racer->name, 0);
        RR_racerEventAdd(&racer->events, RACER_EVENT_BIT_IT, racer->name, 0);
        RR_scoreCrash(racer, racer);
        bike->blame.racer = racer;
        bike->blame.chain = 0;
        rider->blame.racer = racer;
        rider->blame.chain = 0;
    }
}

// Draws a player's two message lines, white on green for the upper and on red for the lower one, and lets them fade in
// 4 seconds. A line is drawn while its alpha is above a third. Called by the HUD once a frame.
void RR_eventMessageDraw(EventMessage *msg) {
    if (msg->is_on) {
        if (msg->top_alpha > 84.15f) {
            RR_textDrawEx(msg->top_text, msg->top_x * g_screen_width / 320.0f, msg->top_y * g_screen_height / 240.0f,
                          255, 255, 255, msg->top_alpha, 0, 255, 0, (u8)msg->top_alpha / 2,
                          FONT_SMALL_2, 1, 1, 0.75f);
        }
        if (msg->bottom_alpha > 84.15f) {
            RR_textDrawEx(msg->bottom_text, msg->bottom_x * g_screen_width / 320.0f,
                          msg->bottom_y * g_screen_height / 240.0f, 255, 255, 255, msg->bottom_alpha, 255, 0, 0,
                          (u8)msg->bottom_alpha / 2, FONT_SMALL_2, 1, 1, 0.75f);
        }
        msg->top_alpha -= g_frame_dt * 63.75f;
        msg->bottom_alpha -= g_frame_dt * 63.75f;
    }
}

// hitter has made victim crash: scores it in the game modes that count that, unless the race is over or it was his own
// fault.
// Deathmatch: a point. Cop mode: if the player did it to a perp still in the race, a point, and the perp is busted and
// out. Tag: a point if the victim is "it"; if the hitter is, he passes it on.
void RR_scoreCrash(Racer *hitter, Racer *victim) {
    if (g_race.is_over == 0 && hitter != victim) {
        if (g_race_setup.mode == GAME_MODE_DEATHMATCH) {
            hitter->info->score++;
        } else if (g_race_setup.mode == GAME_MODE_COP) {
            if (victim != &g_racers[0] && hitter == &g_racers[0] && victim->info->racing) {
                hitter->info->score++;
                victim->info->busted = 1;
                victim->info->racing = 0;
                victim->race_time += (u32)(g_race.time * 100.0f);
                g_race.racers_left--;
                g_race.busted++;
            }
        } else if (g_race_setup.mode == GAME_MODE_TAG) {
            if (victim->info->is_it) {
                hitter->info->score++;
            } else if (hitter->info->is_it) {
                victim->info->is_it = 1;
                hitter->info->is_it = 0;
            }
        }
    }
}

// hitter has knocked victim out: scores it by the same rules as RR_scoreCrash. A point in deathmatch, a perp busted in
// cop mode, and in tag a point for getting the one who is "it", or passing it on.
void RR_scoreKnockout(Racer *hitter, Racer *victim) {
    if (g_race.is_over == 0 && hitter != victim) {
        if (g_race_setup.mode == GAME_MODE_DEATHMATCH) {
            hitter->info->score++;
        } else if (g_race_setup.mode == GAME_MODE_COP) {
            if (victim != &g_racers[0] && hitter == &g_racers[0] && victim->info->racing) {
                hitter->info->score++;
                victim->info->busted = 1;
                victim->info->racing = 0;
                victim->race_time += (u32)(g_race.time * 100.0f);
                g_race.racers_left--;
                g_race.busted++;
            }
        } else if (g_race_setup.mode == GAME_MODE_TAG) {
            if (victim->info->is_it) {
                hitter->info->score++;
            } else if (hitter->info->is_it) {
                victim->info->is_it = 1;
                hitter->info->is_it = 0;
            }
        }
    }
}

// Tag mode: from passes "it" on to to, if he has it and the race isn't over. Called when from's bike runs into to, who
// is off his bike.
void RR_tagPass(Racer *from, Racer *to) {
    if (g_race.is_over == 0 && g_race_setup.mode == GAME_MODE_TAG && from->info->is_it) {
        from->info->is_it = 0;
        to->info->is_it = 1;
    }
}

// A racer has hit or run over a pedestrian: a point in Ped Hunt, nothing in the other modes or once the race is over.
void RR_scorePedHit(Racer *racer) {
    if (g_race.is_over == 0 && g_race_setup.mode == GAME_MODE_PED_HUNT) {
        racer->info->score++;
    }
}
