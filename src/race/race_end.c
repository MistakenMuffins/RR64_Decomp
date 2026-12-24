// After a race (0x800727A0 - 0x80073928): wrecked, busted, not qualified and qualified, with the
// prize money, and the hooks of a few other states around it.
#include "common.h"
#include "ultra.h"
#include "ai/route.h"
#include "audio/sfx.h"
#include "audio/sound.h"
#include "core/game.h"
#include "core/pad.h"
#include "core/state.h"
#include "core/util.h"
#include "gfx/camera.h"
#include "gfx/video.h"
#include "menu/menu.h"
#include "menu/player.h"
#include "menu/text.h"
#include "race/event.h"
#include "race/race_end.h"
#include "race/race_frame.h"
#include "race/race_load.h"
#include "race/race_setup.h"
#include "race/race_tables.h"

s32 g_race_index = 0;
s32 g_race_shown = -1;
f32 g_track_length = 0.0f;
s32 g_name_index = 0;
s32 g_cur_level = LEVEL_1;
s32 g_grid_columns = 3;
static f32 s_end_line_time = 0.8f;          // time between two lines of the screen
static s32 s_consolation_prize = 0;
static s32 s_prize_money = 0;               // prize money of the last race
static s32 s_game_over_sounded = 0;         // the sound has been started
static f32 s_opponent_skill_min = 0.3f;     // the least and the most it can be
static f32 s_opponent_skill_max = 0.7f;
static u8 s_name_letter = 0;                // UNUSED: set to 'M', never read; first letter offered

// Returns the bonus for what the racer did to the others, before it is multiplied by the level: 10 for each racer of
// another gang he brought down, 20 for each cop he knocked out, 1 for each pedestrian hit or run over.
s16 RR_combatBonus(Racer *racer) {
    s16 bonus;

    bonus = racer->events.count[RACER_EVENT_DOWNED_OTHER_GANG] * 10;
    bonus += racer->events.count[RACER_EVENT_KO_COP] * 20;
    bonus += racer->events.count[RACER_EVENT_PED_HIT];
    bonus += racer->events.count[RACER_EVENT_PED_RUN_OVER];
    return bonus;
}

// A leftover: always returns 1.
// UNUSED: only RR_raceEndTrueCall calls it, which nothing calls.
s32 RR_raceEndTrue(void) {
    return 1;
}

// Does nothing: the state table needs an enter hook for GAME_STATE_GAME_SELECT.
void RR_gameSelectEnter(void) {
}

// Does nothing: the state table needs a post hook for GAME_STATE_GAME_SELECT.
void RR_gameSelectPost(void) {
}

// Starts entering a name for a new game: clears the screen's leftovers, goes to the first letter and fills the name
// with eleven "_" and the end mark.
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

// Does nothing: the state table needs a post hook for GAME_STATE_NAME_ENTRY.
void RR_nameEntryPost(void) {
}

// Does nothing: the state table needs a post hook for GAME_STATE_RACE_SELECT.
void RR_raceSelectPost(void) {
}

// What most screens start with: frees all timed events, empties the text queue and stops the sound effects.
void RR_screenReset(void) {
    RR_eventPoolReset();
    g_time_events = RR_eventListInit();
    RR_textQueueReset();
    RR_soundStopEffects(0);
}

// The bike was wrecked in a race of the Big Game: plays the sound, takes the repair bill of the level off the player's
// money and adds the race to his totals. The money may go below 0. Enter hook of GAME_STATE_WRECKED_BILL.
void RR_wreckedEnter(void) {
    RR_screenReset();
    RR_sfxWrecked();
    g_player_info.times_wrecked++;
    g_player_info.money -= g_repair_costs[g_player_info.level];
    g_player_info.race_time += g_racers[0].race_time;
}

// Does nothing: the state table needs a post hook for GAME_STATE_WRECKED_BILL.
void RR_wreckedPost(void) {
}

// A cop caught the player in a race of the Big Game: picks a cop's picture by chance if it isn't known who did it,
// plays the sound, takes the fine of the level off the player's money and adds the race to his totals. Enter hook of
// GAME_STATE_BUSTED_FINE.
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

// Does nothing: the state table needs a post hook for GAME_STATE_BUSTED_FINE.
void RR_bustedPost(void) {
}

// Returns 1 until it is the line's turn to appear: line 0 comes after 0.8 seconds on the screen, each next one 0.8
// seconds later.
s32 RR_lineWaiting(s32 line) {
    if ((line + 1) * s_end_line_time < g_state_time) {
        return 0;
    }
    return 1;
}

// Not in the first three: works out the money and the consolation prize. Enter hook of GAME_STATE_NOT_QUALIFIED.
// The prize money goes by the place and is divided by one more than how often the race has been qualified for before;
// the combat bonus is multiplied by the level. Without prize money the music gives way to the sound for losing. A
// consolation prize is picked by chance and counted every time, but RR_raceEndRender only shows it if there is no
// prize money.
void RR_raceEndEnter(void) {
    u32 times_qualified;
    Racer *racer;

    RR_screenReset();
    times_qualified = ((u32)g_player_info.wins[g_player_info.level] >> (g_race_index * WINS_BITS)) & WINS_MASK;
    racer = g_racers;
    // ORIGINAL BUG (likely): from 9th place on this reads past the end of prize (RACE_PRIZES), here and in
    // RR_raceEndRender. No effect: the unused bytes that follow are 0, which means no prize.
    s_prize_money = g_race_setup.prize[racer->info->place] / (times_qualified + 1);
    g_player_info.money += s_prize_money;
    g_player_info.money += (g_player_info.level + 1) * RR_combatBonus(racer);
    if (s_prize_money <= 0) {
        RR_sfxRaceLost();
        RR_musicFadeOut();
    }
    g_player_info.races_finished++;
    g_player_info.race_time += racer->race_time;
    s_consolation_prize = RR_randI(CONSOLATION_PRIZE_COUNT);
    g_player_info.consolation_prizes[s_consolation_prize]++;
}

// Draws GAME_STATE_NOT_QUALIFIED's screen, line by line as time goes on (RR_lineWaiting): the place, the money or the
// lack of it with the combat bonus, the consolation prize if there was no prize money, and what the player has now. A
// or Start brings the music back and goes on, without waiting for the lines.
void RR_raceEndRender(void) {
    char buf[40];
    Racer *racer = g_racers;
    s16 bonus = (g_player_info.level + 1) * RR_combatBonus(racer);
    s32 last = 1;           // the last line shown

    if (!RR_lineWaiting(0)) {
        sprintf(buf, "You placed %s", g_place_names[racer->info->place]);
        RR_textDraw(buf, 44.0f, 64.0f, g_menu_text_color, FONT_LARGE, 1.0f);
    }
    if (g_race_setup.prize[racer->info->place] > 0) {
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
            RR_textDraw(g_consolation_prizes[s_consolation_prize], 44.0f, 128.0f, g_money_color, FONT_LARGE, 1.0f);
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

// In the first three: works out the money as in RR_raceEndEnter and counts the race as qualified for. The count is the
// race's 4 bits in the level's wins, and stops at 15. Plays the sound for winning or for qualifying. Enter hook of
// GAME_STATE_QUALIFIED.
void RR_qualifiedEnter(void) {
    u32 times_qualified;
    Racer *racer;
    s32 place;

    RR_screenReset();
    times_qualified = ((u32)g_player_info.wins[g_player_info.level] >> (g_race_index * WINS_BITS)) & WINS_MASK;
    racer = g_racers;
    s_prize_money = g_race_setup.prize[racer->info->place] / (times_qualified + 1);
    g_player_info.money += s_prize_money;
    g_player_info.money += (g_player_info.level + 1) * RR_combatBonus(racer);
    g_player_info.races_finished++;
    g_player_info.race_time += racer->race_time;
    place = racer->info->place;
    if (place < QUALIFY_PLACES) {
        if (times_qualified < WINS_MASK) {
            times_qualified++;
        }
        g_player_info.wins[g_player_info.level] &= ~(WINS_MASK << (g_race_index * WINS_BITS));
        times_qualified <<= g_race_index * WINS_BITS;
        g_player_info.wins[g_player_info.level] |= times_qualified;
        if (place <= 0) {
            RR_sfxRaceWon();
        } else {
            RR_sfxRaceQualified();
        }
    }
}

// Does nothing: the state table needs an exit hook for GAME_STATE_QUALIFIED.
void RR_qualifiedExit(void) {
}

// Returns the level whose shop sells the bike (BIKE_KIND_ number), from a fixed list. Special and unknown bikes count
// as LEVEL_5, police bikes go up a level each. RR_qualifiedRender uses it to see if the player may advance.
s32 RR_bikeLevel(u32 bike) {
    switch (bike) {
        case BIKE_KIND_DUMOTO_500:
        case BIKE_KIND_FIRECRACKER_400:
        case BIKE_KIND_RATTLER_600:
        case BIKE_KIND_RAZORBACK_650:
        case BIKE_KIND_POLICE_FIRST:
            return LEVEL_1;
        case BIKE_KIND_FIRECRACKER_650:
        case BIKE_KIND_DUMOTO_600:
        case 10:                            // "Unused", as 11 and 22
        case BIKE_KIND_RATTLER_800:
        case BIKE_KIND_RAZORBACK_750:
        case BIKE_KIND_POLICE_FIRST + 1:
            return LEVEL_2;
        case BIKE_KIND_FIRECRACKER_700:
        case BIKE_KIND_DUMOTO_750:
        case 11:
        case BIKE_KIND_RATTLER_950:
        case BIKE_KIND_RAZORBACK_900:
        case BIKE_KIND_POLICE_FIRST + 2:
            return LEVEL_3;
        case BIKE_KIND_FIRECRACKER_900:
        case BIKE_KIND_DUMOTO_959:
        case BIKE_KIND_RATTLER_1100:
        case BIKE_KIND_RAZORBACK_1200:
        case BIKE_KIND_POLICE_FIRST + 3:
            return LEVEL_4;
        case BIKE_KIND_FIRECRACKER_1300:
        case BIKE_KIND_DUMOTO_1100:
        case BIKE_KIND_RATTLER_1500:
        case BIKE_KIND_RAZORBACK_1600:
        case 22:
        case BIKE_KIND_SCOOTSTER_125:
        case BIKE_KIND_DMG_750:
        case BIKE_KIND_EXECUTIONER:
        case BIKE_KIND_HAMMERHEAD:
        case BIKE_KIND_POLICE_LAST:
            return LEVEL_5;
        case BIKE_KIND_COUNT:
        default:
            return LEVEL_5;
    }
}

// Draws GAME_STATE_QUALIFIED's screen: place, prize money, combat bonus, what the player has now. Then sees if all
// races of the level have been qualified for.
// If not, A or Start goes on to the list of races. If so, it leads to the reward after the last level; to the next
// level if the bike is from that level's shop, which unlocks the level, gives one of its weapons (up to the most he
// can carry) and puts it in his hand; otherwise to the list of races, on the line for the bike shop.
void RR_qualifiedRender(void) {
    char buf[40];
    s32 all_qualified = 1;
    Racer *racer = g_racers;
    s16 bonus = (g_player_info.level + 1) * RR_combatBonus(racer);
    f32 y;
    f32 box_top;
    s32 i;
    s32 bike_level;
    s32 weapon;

    sprintf(buf, "You placed %s", g_place_names[racer->info->place]);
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
    if (racer->info->place < QUALIFY_PLACES) {
        RR_textDraw("Qualified on this race", 44.0f, y, g_highlight_color, FONT_LARGE, 1.0f);
    }
    RR_buttonHintsDraw(NULL, NULL, " CONTINUE");
    y = 156.0f;
    for (i = 0; i < g_career_race_counts[g_player_info.level]; i++) {
        if (!((WINS_MASK << (i * WINS_BITS)) & g_player_info.wins[g_player_info.level])) {
            all_qualified = 0;
        }
    }
    y += 8.0f;
    if (all_qualified) {
        RR_textDraw("All races qualified on this level!", 47.0f, y, g_highlight_color, FONT_SMALL_2, 1.0f);
        box_top = y;
        y += 18.0f;
        if (RR_bikeLevel(g_player_info.bike) != g_player_info.level + 1 && g_player_info.level != LEVEL_5) {
            RR_textDraw("Buy a new bike to advance", 47.0f, y, g_highlight_color, FONT_SMALL_2, 1.0f);
            y += 16.0f;
        }
        RR_boxQueue(44.0f, box_top - 3.0f, 230.0f, y - box_top + 3.0f, g_panel_color);
        if (g_menu_buttons[0] & MENU_BUTTONS_CONTINUE) {
            if (g_player_info.level == LEVEL_5) {
                RR_stateRequest(GAME_STATE_CODE_REWARD);
            } else {
                bike_level = RR_bikeLevel(g_player_info.bike);
                if (bike_level == g_player_info.level + 1) {
                    g_player_info.level = bike_level;
                    RR_levelUnlock(bike_level, 1);
                    g_race_index = 0;
                    if (g_player_info.bike < BIKE_KIND_SPORT_END) {
                        weapon = g_level_weapon[g_player_info.level][RIDER_KIND_SPORT];
                    } else {
                        weapon = g_level_weapon[g_player_info.level][RIDER_KIND_CRUISER];
                    }
                    if (g_player_info.weapon_count[weapon] < WEAPON_MAX_CARRIED) {
                        g_player_info.weapon_count[weapon]++;
                    }
                    g_player_info.weapon = weapon;
                    RR_stateRequest(GAME_STATE_LEVEL_WELCOME);
                } else {
                    g_menu_cursor = LEVEL_MENU_LINE_BIKE_SHOP;
                    RR_stateRequest(GAME_STATE_RACE_SELECT);
                }
            }
        }
    } else if (g_menu_buttons[0] & MENU_BUTTONS_CONTINUE) {
        RR_stateAdvance();
    }
}

// Runs the "game over" screen: plays the sound once (s_game_over_sounded) and goes on when A or Start is pressed.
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

// A leftover: returns RR_raceEndTrue's 1.
// UNUSED: nothing calls it.
s32 RR_raceEndTrueCall(void) {
    return RR_raceEndTrue();
}

// Does nothing: the state table needs a post hook for GAME_STATE_LEVEL_WELCOME.
void RR_levelWelcomePost(void) {
}

// Does nothing: the state table needs a post hook for GAME_STATE_CODE_REWARD.
void RR_codeRewardPost(void) {
}

// Draws the statistics after a race of the Big Game: what the player did, then the awards he got, line after line. A
// or Start leads to the screen for the first three or the one for the others, by his place. Post hook of
// GAME_STATE_LEVEL_STATS.
void RR_levelStatsPost(void) {
    f32 x;
    f32 y;
    s32 line;
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    __sinf(g_clock);    // UNUSED: the result is thrown away, here and below
    x = sx * 40.0f;
    y = sy * 50.0f;
    __sinf(g_clock);
    line = 0;
    RR_statsSoloDraw(&x, &y, &line);
    RR_statsAwardsDraw(&x, &y, &line);
    RR_buttonHintsDraw(NULL, NULL, " CONTINUE");
    if (g_menu_buttons[0] & MENU_BUTTONS_CONTINUE) {
        RR_stateRequest(g_racers[0].info->place < QUALIFY_PLACES ? GAME_STATE_QUALIFIED : GAME_STATE_NOT_QUALIFIED);
    }
}

// Opens the list of races: if the race picked last has been qualified for, goes to the first of the level that hasn't,
// or to the first of all if there is none. g_race_shown -1 has the race's map and text set up anew.
void RR_raceSelectEnter(void) {
    s32 i;

    RR_screenReset();
    g_menu_up = 1;
    if (g_player_info.wins[g_player_info.level] & (WINS_MASK << (g_race_index * WINS_BITS))) {
        for (i = 0; i < g_career_race_counts[g_player_info.level]; i++) {
            if (!(g_player_info.wins[g_player_info.level] & (WINS_MASK << (i * WINS_BITS)))) {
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

// Sets up a race of the Big Game and its countdown. The opponents' skill goes from 0.3 to 0.7 with the number of races
// of the level already qualified for. The race's table says how many racers of each gang and how many cops there are.
// Then takes the racers, gives the first one the player's bike, outfit, gang and name, and puts them on the grid.
void RR_levelRaceEnter(void) {
    s32 qualified = 0;
    s32 i;
    f32 skill_step;

    g_pickup_extra = 0;
    g_controller_mask = CONTROLLERS_ALL;
    g_pickup_max += g_pickup_extra;   // inferred: the ROM loads g_pickup_max here and does nothing with it
    g_player_count = 1;
    for (i = 0; i < g_career_race_counts[g_player_info.level]; i++) {
        if (g_player_info.wins[g_player_info.level] & (WINS_MASK << (i * WINS_BITS))) {
            qualified++;
        }
    }
    if (g_career_race_counts[g_player_info.level] < 2) {
        g_opponent_skill = 0.5f;
    } else {
        skill_step = (s_opponent_skill_max - s_opponent_skill_min) / (g_career_race_counts[g_player_info.level] - 1);
        g_opponent_skill = RR_clampF(s_opponent_skill_min + qualified * skill_step, 0.01f, 0.99f);
    }
    g_racer_count = g_race_setup.count[0] < 2 ? 1 : g_race_setup.count[0];
    g_cop_count = g_race_setup.count[RACE_GROUP_COPS];
    for (i = 1; i < RACE_GROUPS; i++) {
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

// Would open a menu screen: clears the last screen's leftovers and says that a menu is up.
// UNUSED: nothing calls it.
void RR_menuScreenEnter(void) {
    RR_screenReset();
    g_menu_up = 1;
}
