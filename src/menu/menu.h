#ifndef MENU_H
#define MENU_H

// The menus, and every other screen outside the race (frontend.c).
#include "common.h"
#include "physics/bike.h"

// One line of an options menu; text NULL ends the list. Positions above 0 are places on the
// screen; the others are steps on: x and y from the line before, value_x and value_y from x and y.
typedef struct MenuLine {
    char *text;
    f32 x;
    f32 y;
    f32 value_x;            // the setting shown beside it
    f32 value_y;
    u8 *color;
    u8 *cursor_color;       // while the cursor is on it
    f32 scale;
    u16 font;
} MenuLine;

// One choice of the race level line (s_level_choices): the levels, then the extra race lists.
typedef struct LevelChoice {
    s32 level;              // also the index in the unlock flags
    s32 mode;               // RaceSetup.mode
    char *name;
} LevelChoice;

typedef char MenuLine_size_check[(sizeof(MenuLine) == 0x24) ? 1 : -1];

// The bikes and riders shown in the menus.
extern Bike *g_bikes;
extern Rider *g_riders;

// What the menus are at.
extern s32 g_game_mode;             // GAME_MODE_ number
extern s32 g_menu_cursor;
extern s32 g_menu_input[4];         // per controller: MENU_INPUT_ bits
extern s32 g_multi_page;            // MULTI_PAGE_ number
extern s32 g_multi_players;
extern u16 g_skin_picked[4];        // the skin was picked by hand
extern s32 g_cop_picture;           // COP_PICTURE_ number
extern u16 g_pause_camera_adjust;   // the pause menu's page adjusts the camera with the C buttons
extern s32 g_title_frames;
extern u16 g_intro_skip;

// Colours, r g b a.
extern u8 g_menu_text_color[4];
extern u8 g_highlight_color[4];
extern u8 g_money_color[4];
extern f32 g_panel_color[4];
extern f32 g_legal_bg_color[4];
extern f32 g_pulse_yellow[4];
extern f32 g_pulse_grey[4];
extern u8 g_pulse_color[4];     // set by RR_colorPulse

void RR_menuInputUpdate(void);
void RR_menuInputStartOnly(void);
void RR_frontendRender(void);
void RR_pauseMenuRender(void);
void RR_buttonHintsDraw(char *plus_hint, char *b_hint, char *a_hint);   // NULL: no such hint
void RR_colorPulse(f32 *a, f32 *b);
void RR_boxQueue(f32 x, f32 y, f32 w, f32 h, f32 *rgba);
void RR_boxQueueFlush(void);

#endif
