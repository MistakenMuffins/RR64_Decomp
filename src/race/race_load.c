// Loading a race (0x80073A70 - 0x80074098): the "Get Ready..." screen and its hooks.
#include "common.h"
#include "ai/path.h"
#include "ai/route.h"
#include "ai/track_roads.h"
#include "core/heap.h"
#include "core/pad.h"
#include "core/state.h"
#include "gfx/video.h"
#include "menu/menu.h"
#include "menu/text.h"
#include "physics/attack.h"
#include "race/race_frame.h"
#include "race/race_load.h"
#include "race/track_map.h"
#include "world/world.h"

static u16 s_race_loaded = 0;       // all steps of RR_raceLoadUpdate are done
RaceSetup g_race_setup;

// Loads the race in three steps, one in each of the state's frames 7, 8 and 9, so that the screen is shown first: the
// path, then obstacles and things to pick up, then the turns for the arrows. After the last one s_race_loaded lets the
// player go on.
void RR_raceLoadUpdate(void) {
    if (g_state_frames == 9) {
        RR_routeTurnsBuild(g_race.route);
        s_race_loaded = 1;
    } else if (g_state_frames == 7) {
        RR_pathNodesBuild();
        RR_pathBuild();
    } else if (g_state_frames == 8) {
        RR_obstaclesBuild();
        RR_pickupsPlace();
    }
}

// Draws the "Get Ready..." screen with its hint about the Rumble Pak (the attract mode has a plain ground instead).
// Goes on to the next state once the race is loaded: in the attract mode at once, else when A or Start is pressed;
// then it also looks for Rumble Paks, as one may just have been plugged in.
void RR_raceLoadRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    f32 x;
    f32 y;

    if (g_state != GAME_STATE_ATTRACT_LOAD) {
        x = 48.0f;
        y = 104.0f;
        RR_textDrawEx("If you wish to use the Rumble Pak", sx * x, sy * y, g_menu_text_color[0], g_menu_text_color[1],
                      g_menu_text_color[2], g_menu_text_color[3], 0, 0, 0, 0, FONT_SMALL_2, 0, 1, 1.0f);
        y += 16.0f;
        RR_textDrawEx("insert it into the Controller now.", sx * x, sy * y, g_menu_text_color[0], g_menu_text_color[1],
                      g_menu_text_color[2], g_menu_text_color[3], 0, 0, 0, 0, FONT_SMALL_2, 0, 1, 1.0f);
        RR_boxQueue(sx * 45.0f, sy * 100.0f, sx * 230.0f, sy * 38.0f, g_panel_color);
    } else {
        RR_boxQueue(sx * 0.0f, sy * 0.0f, sx * 320.0f, sy * 240.0f, g_legal_bg_color);
    }
    if (s_race_loaded == 0) {
        RR_textDrawEx("Get Ready...", sx * 215.0f, sy * 206.0f, g_menu_text_color[0], g_menu_text_color[1],
                      g_menu_text_color[2], g_menu_text_color[3], 0, 0, 0, 0, FONT_SMALL_2, 0, 1, 1.0f);
    } else {
        RR_buttonHintsDraw(NULL, NULL, " START RACE");
    }
    if (g_state != GAME_STATE_ATTRACT_LOAD) {
        if (s_race_loaded != 0 && (g_menu_buttons[0] & MENU_BUTTONS_CONTINUE)) {
            RR_stateAdvance();
            RR_rumbleDetect();
            RR_rumbleUpdate();
            RR_rumbleDetect();
        }
    } else if (s_race_loaded != 0) {
        RR_stateAdvance();
    }
}

// Begins to load a race (g_race_track, g_game_mode): sets the race's buttons, loads the road network, finds the finish
// on it and clears the race's standing (g_race). The game mode decides whether it goes in rounds, whether there are
// scores and places, and whether there is a finish. Last it measures the route. The rest is loaded by
// RR_raceLoadUpdate.
void RR_raceLoadEnter(void) {
    s32 unused[4];              // UNUSED: inferred, the ROM's stack frame has 16 bytes that nothing uses

    g_buttons_next_weapon = RACE_BUTTON_NEXT_WEAPON;
    g_buttons_brake = RACE_BUTTONS_BRAKE;
    g_buttons_special = RACE_BUTTONS_WHEEL_JAM;
    RR_trackRoadsLoad();
    s_race_loaded = 0;
    g_track_index = g_race_track;
    g_race_route = g_routes[g_race_track];
    g_race.route = &g_race_route;
    g_race.reverse = 0;
    g_race.end = RR_roadNodeNearest(&g_race_route.finish, &g_race.finish_dir);
    g_race.finish_t = RR_roadNodeT(&g_race.route->finish, g_race.end, g_race.finish_dir);
    g_race.time = 0.0f;
    g_race.over_time = 0.0f;
    g_race.front = 0;
    g_race.leader = 0;
    g_race.mean_player = 0;
    g_race.racers_left = 0;
    g_race.players_left = 0;
    g_race.finished = 0;
    g_race.cops_finished = 0;
    g_race.cops = 0;
    g_race.busted = 0;
    g_race.wrecked = 0;
    g_race.path_length = 0.0f;
    g_race.unused_1 = 0;
    g_race.unused_2 = 0;
    g_race.is_over = 0;
    g_race_setup.mode = g_game_mode;
    switch (g_race_setup.mode) {
    case GAME_MODE_TAG:
        g_race.is_circuit = 1;
        g_race.shows_place = 0;
        g_race.has_score = 1;
        g_race.has_finish = 0;
        break;
    case GAME_MODE_DEATHMATCH:
        g_race.is_circuit = 1;
        g_race.shows_place = 1;
        g_race.has_score = 1;
        g_race.has_finish = 0;
        break;
    case GAME_MODE_PED_HUNT:
    case GAME_MODE_COP:
        g_race.is_circuit = 0;
        g_race.shows_place = 1;
        g_race.has_score = 1;
        g_race.has_finish = 1;
        break;
    case GAME_MODE_1_LAP:
    case GAME_MODE_3_LAPS:
    case GAME_MODE_7_LAPS:
        g_race.is_circuit = 1;
        g_race.shows_place = 1;
        g_race.has_score = 0;
        g_race.has_finish = 1;
        break;
    case GAME_MODE_THRASH:
    default:
        g_race.is_circuit = 0;
        g_race.shows_place = 1;
        g_race.has_score = 0;
        g_race.has_finish = 1;
        break;
    }
    g_race.path_length = RR_routeLength(g_race.route);
}

// Leaves the loading screen: frees the menu's track map and the road network, empties the world and loads the track
// around the start (the route's finish if it is ridden backwards).
void RR_raceLoadExit(void) {
    if (g_map_dots != NULL) {
        RR_heapFree(HEAP_GENERAL, g_map_dots);
        g_map_dots = NULL;
    }
    RR_trackRoadsFree();
    RR_worldReset(0);
    if (g_race.reverse) {
        RR_worldLoadAround(0, g_race.route->finish.x, g_race.route->finish.y, 1, 1);
    } else {
        RR_worldLoadAround(0, g_race.route->start.x, g_race.route->start.y, 1, 1);
    }
    g_scene_ready = 0;
    g_frame_count++;
}
