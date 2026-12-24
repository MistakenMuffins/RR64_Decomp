// Whether the race is over (0x800740A0 - 0x800741FC).
#include "common.h"
#include "ai/route.h"
#include "core/game.h"
#include "core/state.h"
#include "race/race_frame.h"
#include "race/race_load.h"
#include "race/race_over.h"
#include "race/race_setup.h"

// The score that ends the race.
#define DEATHMATCH_GOAL 7
#define TAG_GOAL 3

u16 g_pause_quit = 0;

// Returns 1 if the race is over, by the rules of its game mode. With one player the others get 5 more seconds after
// the last finish.
s32 RR_raceIsOver(void) {
    s32 over = 0;

    switch (g_race_setup.mode) {
    case GAME_MODE_COP:
        if (g_race.racers_left == 0 || g_race.finished > 0 || g_racers[0].bike->health <= 0.0f) {
            over = 1;
        }
        break;
    case GAME_MODE_DEATHMATCH:
        if (g_score_order[0].score == DEATHMATCH_GOAL) {
            over = 1;
        }
        break;
    case GAME_MODE_TAG:
        if (g_score_order[0].score == TAG_GOAL) {
            over = 1;
        }
        break;
    case GAME_MODE_PED_HUNT:
        if (g_race.finished > 0) {
            over = 1;
        }
        break;
    case GAME_MODE_THRASH:
    case GAME_MODE_1_LAP:
    case GAME_MODE_3_LAPS:
    case GAME_MODE_7_LAPS:
    default:
        if (g_race.racers_left == 0) {
            over = 1;
        } else if (g_player_count >= 2) {
            if (g_race.players_left == 0) {
                over = 1;
            }
        } else if (g_race.players_left == 0 && g_last_finish_time > 0.0f && g_last_finish_time + 5.0f < g_clock) {
            over = 1;
        }
        break;
    }
    return over;
}

// Exit hook of the menus.
void RR_menuExit(void) {
    g_paused = 0;
    g_menu_up = 0;
}

// Empty hook of GAME_STATE_MAIN_MENU.
void RR_mainMenuPost(void) {
}
