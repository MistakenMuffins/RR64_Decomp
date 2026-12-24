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

extern Racer g_racers[];
extern s32 g_name_index;          // letter being entered
extern u8 s_name_letter;           // first letter offered; never read
extern s32 g_repair_costs[];
extern s32 g_busted_fines[];        // fine per level
extern s32 g_cop_picture;          // COP_PICTURE_; NONE: pick one
extern f32 s_end_line_time;          // time between two lines of the screen
extern s32 g_race_index;          // race, index in the level's list
extern s32 g_race_shown;
extern s32 s_prize_money;          // prize money of the last race
extern s32 s_consolation_prize;
extern char *s_consolation_prizes[];
extern u8 g_menu_text_color[4];
extern u8 g_money_color[4];
extern u8 g_highlight_color[4];
extern f32 g_panel_color[4];
extern s32 g_career_race_counts[];        // per level
extern s32 g_level_weapon[][2];
extern s32 g_menu_cursor;
extern s32 s_game_over_sounded;          // the sound has been started
extern s32 g_screen_width;
extern s32 g_screen_height;
extern s32 g_controller_mask;
extern s32 g_pickup_max;          // most pickups on the road at once
extern f32 g_opponent_skill;
extern f32 s_opponent_skill_min;          // the least and the most it can be
extern f32 s_opponent_skill_max;
extern u32 g_cop_count;
extern s32 g_speed_class;

s32 RR_soundStopEffects(s32 speed);
void RR_sfxRaceWon(void);
void RR_sfxRaceQualified(void);
void RR_sfxRaceLost(void);
void RR_sfxGameOver(void);
void RR_musicFadeOut(void);
void RR_musicFadeIn(void);
void RR_levelUnlock(s32 id, u16 below);  // sets unlock flag id (g_levels_unlocked); below: and all under it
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

    n = r->events.count[RACER_EVENT_DOWNED_OTHER_GANG] * 10;
    n += r->events.count[RACER_EVENT_KO_COP] * 20;
    n += r->events.count[RACER_EVENT_PED_HIT];
    n += r->events.count[RACER_EVENT_PED_RUN_OVER];
    return n;
}

s32 func_800727F4(void) {
    return 1;
}

void RR_gameSelectEnter(void) {
}

void RR_gameSelectPost(void) {
}

void RR_nameEntryEnter(void) {
    s32 i;

    RR_screenReset();
    g_name_index = 0;
    s_name_letter = 'M';
    for (i = 0; i < 11; i++) {
        g_player_info.name[i] = '_';
    }
    g_player_info.name[i] = 0;
}

void RR_nameEntryPost(void) {
}

void RR_raceSelectPost(void) {
}

// What every screen starts with: no events, no text, no sound effects.
void RR_screenReset(void) {
    RR_eventPoolReset();
    g_time_events = RR_eventListInit();
    RR_textQueueReset();
    RR_soundStopEffects(0);
}

void RR_wreckedEnter(void) {
    RR_screenReset();
    RR_sfxWrecked();
    g_player_info.times_wrecked++;
    g_player_info.money -= g_repair_costs[g_player_info.level];
    g_player_info.race_time += g_racers[0].race_time;
}

void RR_wreckedPost(void) {
}

void RR_bustedEnter(void) {
    RR_screenReset();
    if (g_cop_picture == COP_PICTURE_NONE) {
        g_cop_picture = RR_randI(100) < 50 ? COP_PICTURE_MALE : COP_PICTURE_FEMALE;
    }
    RR_sfxBusted(g_cop_picture);
    g_player_info.times_busted++;
    g_player_info.money -= g_busted_fines[g_player_info.level];
    g_player_info.race_time += g_racers[0].race_time;
}

void RR_bustedPost(void) {
}

// Whether line n of the screen isn't due yet.
s32 RR_lineWaiting(s32 n) {
    if ((n + 1) * s_end_line_time < g_state_time) {
        return 0;
    }
    return 1;
}

// Not in the first three.
void RR_raceEndEnter(void) {
    u32 n;
    Racer *r;

    RR_screenReset();
    n = ((u32)g_player_info.wins[g_player_info.level] >> (g_race_index * 4)) & 15;
    r = g_racers;
    s_prize_money = g_race_setup.prize[r->info->place] / (n + 1);
    g_player_info.money += s_prize_money;
    g_player_info.money += (g_player_info.level + 1) * RR_combatBonus(r);
    if (s_prize_money <= 0) {
        RR_sfxRaceLost();
        RR_musicFadeOut();
    }
    g_player_info.races_finished++;
    g_player_info.race_time += r->race_time;
    s_consolation_prize = RR_randI(21);
    g_player_info.consolation_prizes[s_consolation_prize]++;
}

void RR_raceEndRender(void) {
    char buf[40];
    Racer *r = g_racers;
    s16 bonus = (g_player_info.level + 1) * RR_combatBonus(r);
    s32 last = 1;           // the last line shown

    if (!RR_lineWaiting(0)) {
        sprintf(buf, "You placed %s", g_place_names[r->info->place]);
        RR_textDraw(buf, 44.0f, 64.0f, g_menu_text_color, FONT_LARGE, 1.0f);
    }
    if (g_race_setup.prize[r->info->place] > 0) {
        if (!RR_lineWaiting(1)) {
            sprintf(buf, "You get $%ld", s_prize_money);
            RR_textDraw(buf, 44.0f, 86.0f, g_menu_text_color, FONT_LARGE, 0.75f);
            if (bonus > 0) {
                sprintf(buf, "+ $%d combat bonus", bonus);
                RR_textDraw(buf, 161.0f, 86.0f, g_menu_text_color, FONT_LARGE, 0.75f);
            }
        }
    } else {
        if (!RR_lineWaiting(1)) {
            if (bonus > 0) {
                sprintf(buf, "You get $%d combat bonus", bonus);
                RR_textDraw(buf, 44.0f, 86.0f, g_menu_text_color, FONT_LARGE, 0.75f);
            } else {
                RR_textDraw("You get no money.", 44.0f, 86.0f, g_menu_text_color, FONT_LARGE, 0.75f);
            }
        }
        last = 2;
        if (!RR_lineWaiting(1)) {
            RR_textDraw("Received consolation prize:", 44.0f, 112.0f, g_menu_text_color, FONT_LARGE, 0.75f);
            RR_textDraw(s_consolation_prizes[s_consolation_prize], 44.0f, 128.0f, g_money_color, FONT_LARGE, 1.0f);
        }
    }
    if (!RR_lineWaiting(last)) {
        sprintf(buf, "Your total funds are $%ld", g_player_info.money);
        RR_textDraw(buf, 44.0f, 162.0f, g_menu_text_color, FONT_LARGE, 0.75f);
    }
    RR_buttonHintsDraw(NULL, NULL, " CONTINUE");
    if (g_menu_buttons[0] & MENU_BUTTONS_CONTINUE) {
        RR_musicFadeIn();
        RR_stateRequest(g_state_links[g_state].next);
    }
}

void RR_qualifiedEnter(void) {
    u32 n;
    Racer *r;
    s32 place;

    RR_screenReset();
    n = ((u32)g_player_info.wins[g_player_info.level] >> (g_race_index * 4)) & 15;
    r = g_racers;
    s_prize_money = g_race_setup.prize[r->info->place] / (n + 1);
    g_player_info.money += s_prize_money;
    g_player_info.money += (g_player_info.level + 1) * RR_combatBonus(r);
    g_player_info.races_finished++;
    g_player_info.race_time += r->race_time;
    place = r->info->place;
    if (place < 3) {
        if (n < 15) {
            n++;
        }
        g_player_info.wins[g_player_info.level] &= ~(15 << (g_race_index * 4));
        n <<= g_race_index * 4;
        g_player_info.wins[g_player_info.level] |= n;
        if (place <= 0) {
            RR_sfxRaceWon();
        } else {
            RR_sfxRaceQualified();
        }
    }
}

void RR_qualifiedExit(void) {
}

// The level whose shop sells the bike.
s32 RR_bikeLevel(u32 bike) {
    switch (bike) {
    case 0:
    case 1:
    case 12:
    case 13:
    case 27:
        return LEVEL_1;
    case 2:
    case 3:
    case 10:
    case 14:
    case 15:
    case 28:
        return LEVEL_2;
    case 4:
    case 5:
    case 11:
    case 16:
    case 17:
    case 29:
        return LEVEL_3;
    case 6:
    case 7:
    case 18:
    case 19:
    case 30:
        return LEVEL_4;
    case 8:
    case 9:
    case 20:
    case 21:
    case 22:
    case BIKE_KIND_SCOOTSTER_125:
    case BIKE_KIND_DMG_750:
    case BIKE_KIND_EXECUTIONER:
    case BIKE_KIND_HAMMERHEAD:
    case 31:
        return LEVEL_5;
    case BIKE_KIND_COUNT:
    default:
        return LEVEL_5;
    }
}

void RR_qualifiedRender(void) {
    char buf[40];
    s32 all = 1;
    Racer *r = g_racers;
    s16 bonus = (g_player_info.level + 1) * RR_combatBonus(r);
    f32 y;
    f32 top;
    s32 i;
    s32 n;
    s32 step;

    sprintf(buf, "You placed %s", g_place_names[r->info->place]);
    RR_textDraw(buf, 44.0f, 60.0f, g_menu_text_color, FONT_LARGE, 1.0f);
    sprintf(buf, "You get $%ld", s_prize_money);
    RR_textDraw(buf, 44.0f, 88.0f, g_money_color, FONT_LARGE, 1.0f);
    if (bonus > 0) {
        sprintf(buf, "+ $%d combat bonus", bonus);
        RR_textDraw(buf, 159.0f, 93.0f, g_menu_text_color, FONT_LARGE, 0.75f);
    }
    sprintf(buf, "Your total funds are $%ld", g_player_info.money);
    RR_textDraw(buf, 44.0f, 112.0f, g_menu_text_color, FONT_SMALL_2, 1.0f);
    y = 132.0f;
    if (r->info->place < 3) {
        RR_textDraw("Qualified on this race", 44.0f, y, g_highlight_color, FONT_LARGE, 1.0f);
    }
    RR_buttonHintsDraw(NULL, NULL, " CONTINUE");
    y = 156.0f;
    for (i = 0; i < g_career_race_counts[g_player_info.level]; i++) {
        if (!((15 << (i * 4)) & g_player_info.wins[g_player_info.level])) {
            all = 0;
        }
    }
    y += 8.0f;
    if (all) {
        RR_textDraw("All races qualified on this level!", 47.0f, y, g_highlight_color, FONT_SMALL_2, 1.0f);
        top = y;
        y += 18.0f;
        if (RR_bikeLevel(g_player_info.bike) != g_player_info.level + 1 && g_player_info.level != LEVEL_5) {
            RR_textDraw("Buy a new bike to advance", 47.0f, y, g_highlight_color, FONT_SMALL_2, 1.0f);
            y += 16.0f;
        }
        RR_boxQueue(44.0f, top - 3.0f, 230.0f, y - top + 3.0f, g_panel_color);
        if (g_menu_buttons[0] & MENU_BUTTONS_CONTINUE) {
            if (g_player_info.level == LEVEL_5) {
                RR_stateRequest(GAME_STATE_CODE_REWARD);
            } else {
                n = RR_bikeLevel(g_player_info.bike);
                if (n == g_player_info.level + 1) {
                    g_player_info.level = n;
                    RR_levelUnlock(n, 1);
                    g_race_index = 0;
                    if (g_player_info.bike < BIKE_KIND_SPORT_END) {
                        step = g_level_weapon[g_player_info.level][RIDER_KIND_SPORT];
                    } else {
                        step = g_level_weapon[g_player_info.level][RIDER_KIND_CRUISER];
                    }
                    if (g_player_info.weapon_count[step] < WEAPON_MAX_CARRIED) {
                        g_player_info.weapon_count[step]++;
                    }
                    g_player_info.weapon = step;
                    RR_stateRequest(GAME_STATE_LEVEL_WELCOME);
                } else {
                    g_menu_cursor = 2;
                    RR_stateRequest(GAME_STATE_RACE_SELECT);
                }
            }
        }
    } else if (g_menu_buttons[0] & MENU_BUTTONS_CONTINUE) {
        RR_stateAdvance();
    }
}

void RR_gameOverPost(void) {
    if (s_game_over_sounded == 0) {
        RR_sfxGameOver();
        s_game_over_sounded++;
    }
    if (g_menu_buttons[0] & MENU_BUTTONS_CONTINUE) {
        RR_stateRequest(g_state_links[g_state].next);
        s_game_over_sounded = 0;
    }
}

s32 func_80073514(void) {
    return func_800727F4();
}

void RR_levelWelcomePost(void) {
}

void RR_codeRewardPost(void) {
}

// The results: GAME_STATE_LEVEL_STATS' post hook.
void RR_levelStatsPost(void) {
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
    if (g_menu_buttons[0] & MENU_BUTTONS_CONTINUE) {
        RR_stateRequest(g_racers[0].info->place < 3 ? GAME_STATE_QUALIFIED : GAME_STATE_NOT_QUALIFIED);
    }
}

void RR_raceSelectEnter(void) {
    s32 i;

    RR_screenReset();
    g_menu_up = 1;
    if (g_player_info.wins[g_player_info.level] & (15 << (g_race_index * 4))) {
        for (i = 0; i < g_career_race_counts[g_player_info.level]; i++) {
            if (!(g_player_info.wins[g_player_info.level] & (15 << (i * 4)))) {
                break;
            }
        }
        if (i < g_career_race_counts[g_player_info.level]) {
            g_race_index = i;
        } else {
            g_race_index = 0;
        }
    }
    g_race_shown = -1;
}

void RR_levelRaceEnter(void) {
    s32 won = 0;
    s32 i;
    f32 step;

    g_pickup_extra = 0;
    g_controller_mask = 15;
    g_pickup_max += g_pickup_extra;   // inferred: the ROM loads g_pickup_max here and does nothing with it
    g_player_count = 1;
    for (i = 0; i < g_career_race_counts[g_player_info.level]; i++) {
        if (g_player_info.wins[g_player_info.level] & (15 << (i * 4))) {
            won++;
        }
    }
    if (g_career_race_counts[g_player_info.level] < 2) {
        g_opponent_skill = 0.5f;
    } else {
        step = (s_opponent_skill_max - s_opponent_skill_min) / (g_career_race_counts[g_player_info.level] - 1);
        g_opponent_skill = RR_clampF(s_opponent_skill_min + won * step, 0.01f, 0.99f);
    }
    g_racer_count = g_race_setup.count[0] < 2 ? 1 : g_race_setup.count[0];
    g_cop_count = g_race_setup.count[6];
    for (i = 1; i < 8; i++) {
        g_racer_count += g_race_setup.count[i];
    }
    g_speed_class = g_race_setup.level;
    RR_raceTakeRacers();
    RR_cameraResetModes();
    g_racers[0].bike_kind = g_player_info.bike;
    g_racers[0].skin = g_player_info.skin;
    g_racers[0].gang = g_player_info.gang;
    RR_strCopy(g_racers[0].name, g_player_info.name);
    RR_raceGridSetup();
}

void RR_menuScreenEnter(void) {
    RR_screenReset();
    g_menu_up = 1;
}
