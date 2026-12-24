// Pausing the race (0x80074200 - 0x800743B4).
#include "common.h"
#include "bike.h"
#include "pad.h"
#include "state.h"

extern u16 g_paused;          // the clocks stand still
extern s32 g_pause_player;
extern u16 g_pause_resume;          // carry on
extern u16 g_pause_quit;          // quit the race
extern u16 g_state_back_request;
extern s32 g_menu_input[4];
extern Racer g_racers[];

void RR_menuInputStartOnly(void);
void RR_menuInputUpdate(void);
void RR_pauseMenuRender(void);
void RR_stateRequest(s32 state);
s32 RR_soundStopEffects(s32 speed);

// Looks for a player pressing Start, or runs the pause menu. Returns whether the race is paused.
u16 RR_pauseUpdate(void) {
    s32 i;
    Racer *r = g_racers;

    if (g_menu_up == 0) {
        RR_menuInputStartOnly();
        for (i = 0; i < 4; i++) {
            if (r[i].active != 0 && r[i].is_cpu == 0 && (g_menu_input[i] & MENU_INPUT_START)) {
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

void RR_raceLoadRequest(void) {
    RR_stateRequest(GAME_STATE_SINGLE_LOAD);
}

void RR_raceSetupPost(void) {
}
