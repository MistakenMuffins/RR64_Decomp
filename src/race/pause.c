// Pausing the race (0x80074200 - 0x800743B4).
#include "common.h"
#include "audio/sfx.h"
#include "core/game.h"
#include "core/pad.h"
#include "core/state.h"
#include "menu/menu.h"
#include "race/pause.h"
#include "race/race_frame.h"
#include "race/race_load.h"
#include "race/race_over.h"

u16 g_pause_resume = 0;
s32 g_pause_player = 0;

// Pauses the race and lets it go on; called every frame of a race and its countdown. Returns whether the menu is up.
// Not paused: looks for a player pressing Start, who then has the menu to himself (g_pause_player); effects and rumble
// stop. The racer's number serves as the controller's, which is the same for players. Paused: reads the buttons and
// runs RR_pauseMenuRender, which draws the menu and sets g_pause_resume, or g_pause_quit to leave the race by the
// state's alt link. g_state_back_request then says that quitting is under way.
u16 RR_pauseUpdate(void) {
    s32 i;
    Racer *racers = g_racers;

    if (g_menu_up == 0) {
        RR_menuInputStartOnly();
        for (i = 0; i < MAX_PLAYERS; i++) {
            if (racers[i].active != 0 && racers[i].is_cpu == 0 && (g_menu_input[i] & MENU_INPUT_START)) {
                RR_soundStopEffects(0);
                RR_rumbleStopAll();
                g_pause_player = i;
                g_menu_up = 1;
                g_paused = 1;
                g_pause_quit = 0;
                g_state_back_request = 0;
                g_pause_resume = 0;
                return g_menu_up;
            }
        }
    } else {
        RR_menuInputUpdate();
        RR_pauseMenuRender();
    }
    g_paused = g_menu_up;
    if (g_state_back_request != 0) {
        g_menu_up = 0;
        g_paused = 0;
    } else if (g_pause_quit != 0) {
        g_pause_quit = 0;
        g_menu_up = 0;
        g_state_back_request = 1;
        g_paused = 0;
        RR_stateRequest(g_state_links[g_state].alt);
    } else if (g_pause_resume != 0) {
        g_menu_up = 0;
        g_pause_resume = 0;
        g_paused = 0;
    }
    return g_menu_up;
}

// Starts loading a single race, by asking for its loading state.
// UNUSED: nothing calls it.
void RR_raceLoadRequest(void) {
    RR_stateRequest(GAME_STATE_SINGLE_LOAD);
}

// Does nothing: the state table needs a post hook for GAME_STATE_RACE_SETUP.
void RR_raceSetupPost(void) {
}
