// The front end (0x80021500 - 0x800301FC): every menu and screen outside the race.
// - A pulsing colour and the menu input: RR_menuInputUpdate turns each controller's buttons
//   (g_menu_buttons, with the stick folded into the d-pad bits by RR_menuStickToDpad) into menu
//   events in g_menu_input, repeating every 0.3 s while held.
// - The boot intro, the menu backdrop, the "Welcome to Level" screen and the per-state backdrops.
// - The screens: code reward, options, race setup, game select, multiplayer setup, the menu between
//   races, name entry, end of race, the bike shops and the pause menu.
// - RR_frontendRender, which draws the screen of the current state.
// - The button hints at the bottom of the menus, the box queue, RR_rectFill and the button-glyph
//   string drawer.
#include "common.h"
#include "ultra.h"
#include "ai/route.h"
#include "audio/sfx.h"
#include "audio/sound.h"
#include "core/game_thread.h"
#include "core/mem_layout.h"
#include "core/pad.h"
#include "core/quat.h"
#include "core/state.h"
#include "core/state_hooks.h"
#include "core/util.h"
#include "core/vec.h"
#include "gfx/camera.h"
#include "gfx/color.h"
#include "gfx/inst.h"
#include "gfx/model.h"
#include "gfx/sprite.h"
#include "gfx/video.h"
#include "gfx/view.h"
#include "menu/cheat.h"
#include "menu/menu.h"
#include "menu/player.h"
#include "menu/save.h"
#include "menu/shop_enter.h"
#include "menu/text.h"
#include "physics/bike.h"
#include "physics/rider.h"
#include "race/density.h"
#include "race/pause.h"
#include "race/race_end.h"
#include "race/race_frame.h"
#include "race/race_load.h"
#include "race/race_setup.h"
#include "race/race_over.h"
#include "race/race_tables.h"
#include "race/track_map.h"
#include "world/link.h"
#include "world/spawn.h"

// A line of the scrolling credits (s_credits; text NULL ends the table).
typedef struct {
    char *text;             // left column
    char *text2;            // right column
    u16 font;
    u8 big;                 // left column at full size
    s8 gap;                 // extra space below, in 1/127 of a line
} CreditLine;

// A filled box waiting in the box queue (RR_boxQueue).
typedef struct {
    f32 x, y, w, h;
    f32 rgba[4];
} BoxCmd;


// Per bike: acceleration, handling, durability, in percent.
static s8 s_bike_stats[BIKE_KIND_COUNT][3] = {
    {3, 20, 40},            // DuMoto 500
    {3, 15, 50},            // Firecracker 400
    {25, 40, 50},           // Firecracker 650
    {25, 35, 60},           // DuMoto 600
    {45, 60, 60},           // Firecracker 700
    {45, 55, 70},           // DuMoto 750
    {65, 80, 70},           // Firecracker 900
    {65, 75, 80},           // DuMoto 959
    {85, 100, 80},          // Firecracker 1300
    {85, 95, 90},           // DuMoto 1100
    {3, 33, 5},             // Unused
    {3, 33, 35},            // Unused
    {15, 8, 40},            // Rattler 600
    {20, 3, 50},            // Razorback 650
    {35, 25, 50},           // Rattler 800
    {40, 20, 60},           // Razorback 750
    {55, 45, 60},           // Rattler 950
    {60, 40, 70},           // Razorback 900
    {75, 65, 70},           // Rattler 1100
    {80, 60, 80},           // Razorback 1200
    {95, 85, 80},           // Rattler 1500
    {100, 80, 90},          // Razorback 1600
    {30, 33, 35},           // Unused
    {3, 40, 40},            // Scootster 125
    {30, 33, 35},           // DMG 750
    {100, 100, 100},        // Executioner
    {100, 100, 100},        // Hammerhead
    {10, 10, 10},           // Police
    {30, 30, 30},           // Police
    {50, 50, 50},           // Police
    {70, 70, 70},           // Police
    {90, 90, 10},           // Police
};

// The rider who comes with each bike until another skin is picked.
static u8 s_default_skins[BIKE_KIND_COUNT] = {
    SKIN_SPORT_MALE_FIRST + 1,          // DuMoto 500
    SKIN_SPORT_FEMALE_FIRST,            // Firecracker 400
    SKIN_SPORT_MALE_FIRST + 2,          // Firecracker 650
    SKIN_SPORT_FEMALE_FIRST + 2,        // DuMoto 600
    SKIN_SPORT_MALE_FIRST + 3,          // Firecracker 700
    SKIN_SPORT_FEMALE_FIRST + 3,        // DuMoto 750
    SKIN_SPORT_MALE_FIRST + 4,          // Firecracker 900
    SKIN_SPORT_FEMALE_FIRST + 5,        // DuMoto 959
    SKIN_SPORT_MALE_FIRST + 5,          // Firecracker 1300
    SKIN_SPORT_FEMALE_FIRST + 9,        // DuMoto 1100
    SKIN_SPORT_MALE_FIRST + 6,          // Unused
    SKIN_SPORT_FEMALE_FIRST + 9,        // Unused
    SKIN_CRUISER_MALE_FIRST,            // Rattler 600
    SKIN_CRUISER_FEMALE_FIRST + 1,      // Razorback 650
    SKIN_CRUISER_MALE_FIRST + 2,        // Rattler 800
    SKIN_CRUISER_FEMALE_FIRST + 3,      // Razorback 750
    SKIN_CRUISER_MALE_FIRST + 3,        // Rattler 950
    SKIN_CRUISER_FEMALE_FIRST + 4,      // Razorback 900
    SKIN_CRUISER_MALE_FIRST + 4,        // Rattler 1100
    SKIN_CRUISER_FEMALE_FIRST + 7,      // Razorback 1200
    SKIN_CRUISER_MALE_FIRST + 6,        // Rattler 1500
    SKIN_CRUISER_FEMALE_FIRST + 8,      // Razorback 1600
    SKIN_CRUISER_MALE_FIRST + 8,        // Unused
    SKIN_CRUISER_FEMALE_FIRST + 9,      // Scootster 125
    SKIN_CRUISER_MALE_FIRST,            // DMG 750
    SKIN_SPORT_MALE_FIRST + 3,          // Executioner
    SKIN_SPORT_MALE_FIRST + 4,          // Hammerhead
    SKIN_COP_FIRST,                     // Police
    SKIN_COP_FIRST + 1,                 // Police
    SKIN_COP_FEMALE_FIRST,              // Police
    SKIN_COP_FEMALE_FIRST + 1,          // Police
    SKIN_COP_FEMALE_FIRST + 2,          // Police
};

static char *s_bike_names[BIKE_KIND_COUNT] = {
    "DuMoto 500",
    "Firecracker 400",
    "Firecracker 650",
    "DuMoto 600",
    "Firecracker 700",
    "DuMoto 750",
    "Firecracker 900",
    "DuMoto 959",
    "Firecracker 1300",
    "DuMoto 1100",
    "Unused",
    "Unused",
    "Rattler 600",
    "Razorback 650",
    "Rattler 800",
    "Razorback 750",
    "Rattler 950",
    "Razorback 900",
    "Rattler 1100",
    "Razorback 1200",
    "Rattler 1500",
    "Razorback 1600",
    "Unused",
    "Scootster 125",
    "DMG 750",
    "Executioner",
    "Hammerhead",
    "Police",
    "Police",
    "Police",
    "Police",
    "Police",
};

// "Welcome to Level" and "Congratulations!": 24 copies of the words circle around the middle. Speeds and angles (for x, y)
// are drawn by lot when the screen starts.
static u8 s_welcome_colors[24][3] = {
    {255, 0, 0},
    {255, 128, 0},
    {255, 0, 0},
    {255, 192, 0},
    {255, 0, 0},
    {255, 216, 0},
    {255, 0, 0},
    {255, 255, 0},
    {255, 0, 0},
    {255, 64, 0},
    {255, 0, 0},
    {255, 128, 0},
    {255, 0, 0},
    {255, 192, 0},
    {255, 0, 0},
    {255, 216, 0},
    {255, 0, 0},
    {255, 64, 0},
    {255, 0, 0},
    {255, 255, 0},
    {255, 0, 0},
    {255, 128, 0},
    {255, 0, 0},
    {255, 128, 0},
};
static u8 s_welcome_color[4] = {0, 0, 0, 0};    // the copy in the middle
static f32 s_welcome_speed[24][2] = {
    {0.754f, 1.85f},
    {2.495f, 0.5903f},
    {1.234f, 3.5204f},
    {0.45f, 1.847f},
    {1.342f, 1.232f},
    {2.52f, 3.01f},
    {0.754f, 1.85f},
    {2.495f, 0.5903f},
    {1.234f, 3.5204f},
    {0.45f, 1.847f},
    {1.342f, 1.232f},
    {2.52f, 3.01f},
    {0.754f, 1.85f},
    {2.495f, 0.5903f},
    {1.234f, 3.5204f},
    {0.45f, 1.847f},
    {1.342f, 1.232f},
    {2.52f, 3.01f},
    {0.754f, 1.85f},
    {2.495f, 0.5903f},
    {1.234f, 3.5204f},
    {0.45f, 1.847f},
    {1.342f, 1.232f},
    {2.52f, 3.01f},
};
static f32 s_welcome_angle[24][2] = {
    {0.0f, 0.0f},
    {0.0f, 0.0f},
    {0.0f, 0.0f},
    {0.0f, 0.0f},
    {0.0f, 0.0f},
    {0.0f, 0.0f},
    {2.0f, 6.0f},
    {1.0f, 5.0f},
    {4.0f, 4.0f},
    {3.0f, 3.0f},
    {5.0f, 2.0f},
    {2.0f, 1.0f},
};
static f32 s_welcome_radius = 40.0f;
static f32 s_welcome_spin = 0.04f;
static f32 s_welcome_alpha = 1.0f;
static Vec2f s_welcome_pos[24];

// The picture of whoever speaks (cop, mechanic, gang) and the panel with the words.
static Vec2f s_talk_picture_pos = {76.0f, 112.0f};
static Vec2f s_talk_panel_pos = {39.0f, 75.0f};
static Vec2f s_talk_panel_size = {243.0f, 74.0f};
static Vec2f s_talk_text_pos = {116.0f, 81.0f};

Bike *g_bikes;
Rider *g_riders;

s32 g_menu_cursor = 0;

// Colours, r g b a.
f32 g_legal_bg_color[4] = {0.0f, 0.0f, 0.0f, 1.0f};
f32 g_pulse_yellow[4] = {1.0f, 1.0f, 0.0f, 1.0f};
f32 g_pulse_grey[4] = {0.7f, 0.7f, 0.7f, 1.0f};
static f32 s_hint_plus_color[4] = {0.6f, 0.0f, 0.0f, 1.0f};
static f32 s_hint_b_color[4] = {0.1f, 0.8f, 0.1f, 1.0f};
static f32 s_hint_a_color[4] = {0.3f, 0.3f, 1.0f, 1.0f};
static f32 s_bike_stat_color[4] = {0.8f, 0.7f, 0.2f, 1.0f};
static f32 s_unused_dark_grey[4] = {0.6f, 0.6f, 0.6f, 1.0f};
f32 g_panel_color[4] = {0.0f, 0.0f, 0.0f, 0.3f};
static f32 s_name_cursor_color[4] = {0.0f, 0.0f, 0.0f, 0.4f};
static f32 s_unused_grey[4] = {0.7f, 0.7f, 0.7f, 1.0f};
static f32 s_pulse_color_f[4] = {1.0f, 1.0f, 1.0f, 1.0f};
u8 g_money_color[4] = {0, 255, 0, 255};
static u8 s_alert_color[4] = {255, 38, 38, 255};
static u8 s_disabled_color[4] = {178, 178, 178, 127};
u8 g_highlight_color[4] = {127, 255, 127, 255};
static u8 s_intro_text_color[4] = {255, 255, 255, 255};
static u8 s_hint_text_color[4] = {153, 153, 153, 255};
static u8 s_message_box_color[4] = {0, 0, 0, 76};
u8 g_menu_text_color[4] = {178, 178, 178, 255};
u8 g_pulse_color[4] = {255, 255, 255, 255};

static f32 s_menu_slide = 1.0f;             // slide of the lower menu lines, 1 to 0
static f32 s_menu_slide_rate = 0.2f;
static f32 s_menu_slide_x_max = -120.0f;    // how far; RR_multiSetupRender only matches with this name (docs/compiler.md)
static f32 s_menu_slide_min_step = 0.005f;
static f32 s_menu_slide_max_step = 10.0f;
static u16 s_preview_track_map = 1;         // the preview is the track's map, else an arena's picture

static s32 s_unused_8009E228[4] = {0, 0, 0, 0};
s32 g_menu_input[4] = {0, 0, 0, 0};
static f32 s_stick_repeat_time[4] = {0.0f, 0.0f, 0.0f, 0.0f};
static f32 s_menu_repeat_time[4] = {0.0f, 0.0f, 0.0f, 0.0f};

void RR_rectFill(f32 x, f32 y, f32 w, f32 h, f32 *rgba);
void RR_buttonGlyphsDraw(u8 *str, f32 x, f32 y);
void RR_rewardSceneDraw(void);
void RR_menuSlideUpdate(void);
void RR_menuSlideStart(void);

void RR_colorCopy(u8 *dst, u8 *src) {
    dst[0] = src[0];
    dst[1] = src[1];
    dst[2] = src[2];
    dst[3] = src[3];
}

// Blends colours a and b (f32 rgba) by a cosine of the clock, into s_pulse_color_f and
// g_pulse_color (u8 rgba).
void RR_colorPulse(f32 *a, f32 *b) {
    f32 t = __cosf(g_clock * 10.0f) * 0.5f + 0.5f;
    f32 u = 1.0f - t;

    s_pulse_color_f[0] = a[0] * t + b[0] * u;
    g_pulse_color[0] = s_pulse_color_f[0] * 255.0f;
    s_pulse_color_f[1] = a[1] * t + b[1] * u;
    g_pulse_color[1] = s_pulse_color_f[1] * 255.0f;
    s_pulse_color_f[2] = a[2] * t + b[2] * u;
    g_pulse_color[2] = s_pulse_color_f[2] * 255.0f;
    s_pulse_color_f[3] = a[3] * t + b[3] * u;
    g_pulse_color[3] = s_pulse_color_f[3] * 255.0f;
}

// Sets the d-pad bits for a pushed stick, at most every 0.05 s.
void RR_menuStickToDpad(void) {
    s32 i;

    for (i = 0; i < 4; i++) {
        if (s_stick_repeat_time[i] < g_clock || g_clock + 10000.0f < s_stick_repeat_time[i]) {
            if (g_stick_x[i] > 60) {
                g_menu_buttons[i] |= CONTROLLER_BUTTON_D_RIGHT;
                s_stick_repeat_time[i] = g_clock + 0.05f;
            }
            if (g_stick_x[i] < -60) {
                g_menu_buttons[i] |= CONTROLLER_BUTTON_D_LEFT;
                s_stick_repeat_time[i] = g_clock + 0.05f;
            }
            if (g_stick_y[i] > 40) {
                g_menu_buttons[i] |= CONTROLLER_BUTTON_D_UP;
                s_stick_repeat_time[i] = g_clock + 0.05f;
            }
            if (g_stick_y[i] < -40) {
                g_menu_buttons[i] |= CONTROLLER_BUTTON_D_DOWN;
                s_stick_repeat_time[i] = g_clock + 0.05f;
            }
        }
    }
}

// Turns the buttons into menu events, at most one every 0.3 s; C-left and C-right count as left and right.
// None in a state's first 20 frames.
void RR_menuInputUpdate(void) {
    s32 i;
    f32 now;

    if (g_state_frames < 20) {
        for (i = 0; i < 4; i++) {
            g_menu_input[i] = 0;
        }
        return;
    }
    RR_menuStickToDpad();
    now = g_clock;
    for (i = 0; i < 4; i++) {
        g_menu_input[i] = 0;
        if (s_menu_repeat_time[i] < now || now + 10000.0f < s_menu_repeat_time[i]) {
            if (g_menu_buttons[i] & CONTROLLER_BUTTON_START) {
                g_menu_input[i] = MENU_INPUT_START;
                s_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & CONTROLLER_BUTTON_A) {
                g_menu_input[i] = MENU_INPUT_A;
                s_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & CONTROLLER_BUTTON_B) {
                g_menu_input[i] = MENU_INPUT_B;
                s_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & CONTROLLER_BUTTON_D_RIGHT) {
                g_menu_input[i] = MENU_INPUT_RIGHT;
                s_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & CONTROLLER_BUTTON_D_LEFT) {
                g_menu_input[i] = MENU_INPUT_LEFT;
                s_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & CONTROLLER_BUTTON_D_UP) {
                g_menu_input[i] = MENU_INPUT_UP;
                s_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & CONTROLLER_BUTTON_D_DOWN) {
                g_menu_input[i] = MENU_INPUT_DOWN;
                s_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & CONTROLLER_BUTTON_C_RIGHT) {
                g_menu_input[i] = MENU_INPUT_RIGHT;
                s_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & CONTROLLER_BUTTON_C_LEFT) {
                g_menu_input[i] = MENU_INPUT_LEFT;
                s_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & CONTROLLER_BUTTON_C_UP) {
                g_menu_input[i] |= MENU_INPUT_C_UP;
                s_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & CONTROLLER_BUTTON_C_DOWN) {
                g_menu_input[i] |= MENU_INPUT_C_DOWN;
                s_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & CONTROLLER_BUTTON_R) {
                g_menu_input[i] |= MENU_INPUT_R;
                s_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & CONTROLLER_BUTTON_Z) {
                g_menu_input[i] |= MENU_INPUT_Z;
                s_menu_repeat_time[i] = now + 0.3f;
            }
        }
    }
}

// RR_menuInputUpdate for Start only.
void RR_menuInputStartOnly(void) {
    s32 i;
    f32 now;

    if (g_state_frames < 20) {
        for (i = 0; i < 4; i++) {
            g_menu_input[i] = 0;
        }
        return;
    }
    now = g_clock;
    for (i = 0; i < 4; i++) {
        g_menu_input[i] = 0;
        if (s_menu_repeat_time[i] < now || now + 10000.0f < s_menu_repeat_time[i]) {
            if (g_menu_buttons[i] & CONTROLLER_BUTTON_START) {
                g_menu_input[i] = MENU_INPUT_START;
                s_menu_repeat_time[i] = now + 0.3f;
            }
        }
    }
}

static char *s_legal_text[] = {
    "Road Rash (c) 1998, 1999 Electronic Arts.",
    "All rights reserved. Road Rash is a",
    "trademark or registered trademark",
    "of Electronic Arts in the U.S.",
    "and/or other countries.",
    "Road Rash 64 is published and distributed",
    "by THQ Inc. under exclusive license",
    "by Electronic Arts. THQ and the THQ logo",
    "are trademarks of THQ Inc.",
    "Pacific Coast Power & Light Co. Logo",
    "TM THQ Inc. All rights reserved.",
    "Nintendo, The Official Seal, Nintendo 64",
    "and the 3-D \"N\" logo are trademarks",
    "and registered trademarks of",
    "Nintendo of America Inc.",
    "Licensed by Nintendo",
    NULL,
};

static char *s_pak_none_text = "NO CONTROLLER PAK DETECTED";
static char *s_pak_cannot_save_text = "GAME CANNOT BE SAVED";
static char *s_unused_pak_invalid_text = "Controller PAK File Invalid";
static char *s_pak_corrupted_text = "Corrupted Controller Pak Found";
static char *s_pak_new_text = "New Controller PAK Inserted";

s32 g_title_frames = 0;
static s32 s_options_page = OPTIONS_PAGE_MAIN;

// GAME_STATE_TITLE: three logos, the legal text, the Expansion Pak note, then the title page.
void RR_introRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    s32 i;
    f32 y;

    if (g_frame_count < 20) {
        if (g_controller_buttons[0] & CONTROLLER_BUTTON_START) {
            RR_pakStateReset();
            g_intro_skip = 1;
        }
    } else if (g_frame_count < 200) {
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_LOGO_NINTENDO, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    } else if (g_frame_count < 300) {
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_LOGO_THQ, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    } else if (g_frame_count < 400) {
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_LOGO_PCPL, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    } else if (g_frame_count < 500) {
        RR_rectFill(0.0f, 0.0f, sx * 320.0f, sy * 240.0f, g_legal_bg_color);
        for (i = 0, y = 30.0f; s_legal_text[i] != NULL; i++, y += 12.0f) {
            RR_textDraw(s_legal_text[i], 40.0f, y, s_intro_text_color, FONT_LARGE, 0.6f);
        }
    } else if (g_frame_count < 600) {
        if (g_low_memory) {
            RR_textDraw("Expansion Pak Supported", 40.0f, 100.0f, s_intro_text_color, FONT_LARGE, 0.6f);
            RR_textDraw("Expansion Pak Not Detected", 40.0f, 120.0f, s_intro_text_color, FONT_LARGE, 0.6f);
        } else {
            RR_textDraw("Expansion Pak Enhanced", 40.0f, 100.0f, s_intro_text_color, FONT_LARGE, 0.6f);
        }
    } else {
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_TITLE, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f,
                      SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_FARTHEST | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
        if (g_title_frames > 300) {
            RR_stateAdvance();
        }
        g_title_frames++;
    }
}

// The menu background and logo.
void RR_menuBackdropDraw(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_HEADING, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
}

// "Welcome to Level n": 24 coloured copies of the text circle around it and fade with
// distance; A or Start goes on to the race selection.
void RR_levelWelcomeRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    s32 i;
    s32 j;
    f32 alpha;
    u8 tmp[16];
    char buf[40];

    RR_colorPulse(g_pulse_yellow, g_pulse_grey);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_HEADING, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    if (g_state_frames < 3) {
        for (i = 0; i < 24; i++) {
            s_welcome_speed[i][0] = RR_randF(6.0f) - 3.0f;
            s_welcome_speed[i][1] = RR_randF(6.0f) - 3.0f;
            s_welcome_angle[i][0] = RR_randF(6.0f) - 3.0f;
            s_welcome_angle[i][1] = RR_randF(6.0f) - 3.0f;
        }
    }
    sprintf(buf, "Welcome to Level %d", g_player_info.level + 1);
    RR_cheatCodeToText(g_cheat_codes[g_player_info.level + 1], tmp);
    RR_buttonGlyphsDraw(tmp, 40.0f, 196.0f);
    for (i = 0; i < 24; i++) {
        j = i % 24;
        s_welcome_angle[i][0] += s_welcome_speed[i][0] * s_welcome_spin;
        s_welcome_angle[i][1] += s_welcome_speed[i][1] * s_welcome_spin;
        s_welcome_pos[i].x = s_welcome_radius * __cosf(s_welcome_angle[i][0]);
        s_welcome_pos[i].y = s_welcome_radius * __sinf(s_welcome_angle[i][1]);
        alpha = RR_clampF(s_welcome_alpha * 255.0f * (s_welcome_radius - RR_vec2Length(&s_welcome_pos[i])) / s_welcome_radius,
                          0.0f, 255.0f);
        RR_textDrawEx(buf, s_welcome_pos[i].x + 80.0f, s_welcome_pos[i].y + 118.0f, s_welcome_colors[j][0],
                      s_welcome_colors[j][1], s_welcome_colors[j][2], alpha,
                      0, 0, 0, 0, FONT_LARGE, 0, 0, 1.0f);
    }
    RR_textDrawEx(buf, 80.0f, 118.0f, s_welcome_color[0], s_welcome_color[1], s_welcome_color[2], 255, 0, 0, 0, 0,
                  FONT_LARGE, 0, 0, 1.0f);
    RR_buttonHintsDraw(0, 0, " CONTINUE");
    if (g_menu_buttons[0] & MENU_BUTTONS_CONTINUE) {
        RR_stateRequest(GAME_STATE_RACE_SELECT);
    }
}

// Menu background only.
void RR_menuBackgroundDraw(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
}

// State screen backdrop with the "Thrash" heading.
void RR_raceLoadBackdropDraw(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    RR_spriteDraw(g_ui_sprites, UI_SPRITE_THRASH_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_THRASH_HEADING, sx * 229.0f, sy * 35.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
}

// State screen backdrop of the races with several players.
void RR_multiLoadBackdropDraw(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    RR_spriteDraw(g_ui_sprites, UI_SPRITE_MULTI_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
}

// The same as RR_menuBackdropDraw.
void RR_levelRaceBackdropDraw(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_HEADING, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
}

// State screen backdrop with the rap sheet heading.
void RR_statsBackdropDraw(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    RR_spriteDraw(g_ui_sprites, UI_SPRITE_THRASH_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_THRASH_RAP_SHEET_HEADING, sx * 229.0f, sy * 35.0f, 0.0f, 0, 0, sx, sy, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
}

// Menu background with the winner heading.
void RR_qualifiedBackdropDraw(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_WINNER_HEADING, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
}

// Menu background with the loser heading.
void RR_raceEndBackdropDraw(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_LOSER_HEADING, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
}

// The credits.
static CreditLine s_credits[] = {
    // left column, right column, font, big, gap
    {"    The Road Rash 64 Team", " ", FONT_LARGE, 1, 0},
    {"", "", FONT_SMALL_2, 0, 0},
    {"Project Lead", "Cory Ondrejka", FONT_LARGE, 0, -30},
    {"Lead Programmer", "", FONT_LARGE, 0, 35},
    {"Lead Artist", "Dane Shears", FONT_LARGE, 0, 35},
    {"Programmers", "Leif Terry", FONT_LARGE, 0, 0},
    {" ", "John Grigsby", FONT_LARGE, 0, 35},
    {"Artists", "Ben Ridgway", FONT_LARGE, 0, 0},
    {" ", "Chris Adams", FONT_LARGE, 0, 0},
    {" ", "Brian Walker", FONT_LARGE, 0, 35},
    {"Game Designer", "Richard McGovern", FONT_LARGE, 0, 35},
    {"Audio", "Steve Kirk", FONT_LARGE, 0, 0},
    {"", "", FONT_SMALL_2, 0, 0},
    {"          Assisted by", "", FONT_SMALL_2, 1, 0},
    {"Additional Sound FX", "John Grigsby", FONT_SMALL_2, 0, -40},
    {"and Music Editing", "", FONT_SMALL_2, 0, 0},
    {"VRML2PSX", "Eu-Ming Lee", FONT_SMALL_2, 0, 0},
    {"Threading and Sprites", "Paul Hellier", FONT_SMALL_2, 0, 0},
    {"Animations", "Kyle Council", FONT_SMALL_2, 0, 0},
    {"Voices", "Nils Frykdahl", FONT_SMALL_2, 0, 0},
    {" ", "Carla Kihlstedt", FONT_SMALL_2, 0, 0},
    {" ", "Nina Rolle", FONT_SMALL_2, 0, 0},
    {" ", "Ken Weller", FONT_SMALL_2, 0, 0},
    {"Executive Producer", "Don Traeger", FONT_SMALL_2, 0, 0},
    {"Net and Office Admin", "Sarah Smith", FONT_SMALL_2, 0, 0},
    {"Testing", "Chris Thornton", FONT_SMALL_2, 0, 0},
    {"", "Jeff Homan", FONT_SMALL_2, 0, 0},
    {"", "", FONT_LARGE, 0, 0},
    {"Pacific Coast Power and Light", "", FONT_LARGE, 1, 0},
    {"", "", FONT_SMALL_2, 0, 0},
    {"President and CEO", "Don Traeger", FONT_SMALL_2, 0, 0},
    {"VP of Development", "Dennis Harper", FONT_SMALL_2, 0, 0},
    {"Art Director", "Jenifer Bacon", FONT_SMALL_2, 0, 0},
    {"", "", FONT_LARGE, 0, 0},
    {"           THQ, Inc.", "", FONT_LARGE, 1, 0},
    {"", "", FONT_SMALL_2, 0, 0},
    {"VP Product Development", "Mike Rubinelli", FONT_SMALL_2, 0, 0},
    {"Executive Producer", "Scott Krager", FONT_SMALL_2, 0, 0},
    {"Producer", "Gabriel Jones", FONT_SMALL_2, 0, 0},
    {"Associate Producer", "Andrew Brown", FONT_SMALL_2, 0, 0},
    {"Director of QA", "Donn W. Nauert", FONT_SMALL_2, 0, 64},
    {"Lead Tester", "Erik van Rooy", FONT_SMALL_2, 0, 0},
    {"            QA Testers", "", FONT_SMALL_2, 1, 0},
    {"Mike Sparks", "Greg Manley", FONT_SMALL_2, 1, 0},
    {"Sean Vahle", "Carlos Ramirez", FONT_SMALL_2, 1, 0},
    {"Josh Austin", "Bobby Silver", FONT_SMALL_2, 1, 0},
    {"Lee Hernandez", "James Ritchie", FONT_SMALL_2, 1, 0},
    {"Ryan Kull", "Jason Pislaan", FONT_SMALL_2, 1, 0},
    {"Jason Lewis", "Tom Anderson", FONT_SMALL_2, 1, 0},
    {"David Arranaga", "Victor Biron", FONT_SMALL_2, 1, 0},
    {"Eric Feldman", "Jason De Heras", FONT_SMALL_2, 1, 0},
    {"Jason Predmore", "Scott Mainster", FONT_SMALL_2, 1, 64},
    {"Product Manager", "Mike Murray", FONT_SMALL_2, 0, 0},
    {"Asst. Product Manager", "Greg Donovan", FONT_SMALL_2, 0, 0},
    {"", "", FONT_LARGE, 0, 0},
    {"           Thanks To", "", FONT_LARGE, 1, 0},
    {"", "", FONT_SMALL_2, 0, 0},
    {"Brian Farrell", "Steve Ryno", FONT_SMALL_2, 1, 0},
    {"Carolina Beroza", "David Hoffman", FONT_SMALL_2, 1, 0},
    {"Jon Osborn", "Robert Baumsteiger", FONT_SMALL_2, 1, 0},
    {"Leland Mah", "Ed Ramiro", FONT_SMALL_2, 1, 0},
    {"Scott Travis", "Raelea Apolito", FONT_SMALL_2, 1, 0},
    {"", "", FONT_LARGE, 0, 0},
    {"       The Team Thanks", "", FONT_LARGE, 1, 0},
    {"", "", FONT_SMALL_2, 0, 0},
    {"Jessica Barnett, ", "", FONT_SMALL_2, 1, 0},
    {"Nicole Shears, Casey,", "", FONT_SMALL_2, 1, 0},
    {"Dave Anderson, James Cook,", "", FONT_SMALL_2, 1, 0},
    {"Charlotte, Katie, Prairie,", "", FONT_SMALL_2, 1, 0},
    {"Chris, Deb, Ryk, Chris, Dave, Dave,", "", FONT_SMALL_2, 1, 0},
    {"all who had faith,", "", FONT_SMALL_2, 1, 0},
    {"Felicia Walker, Paisley,", "", FONT_SMALL_2, 1, 0},
    {"Elicia, NAM, Karen, Robyn, Renee,", "", FONT_SMALL_2, 1, 0},
    {"Bob, Seanbaby, Tim, Steve,", "", FONT_SMALL_2, 1, 0},
    {"", "", FONT_SMALL_2, 0, 0},
    {"and all our friends and families who", "", FONT_SMALL_2, 1, 0},
    {"supported us through the long year.", "", FONT_SMALL_2, 1, 0},
    {"", "", FONT_SMALL_2, 0, 0},
    {"The Calculus (5th Ed.)", "", FONT_SMALL_2, 1, 0},
    {"Richard Dawkins, Daniel Dennett,", "", FONT_SMALL_2, 1, 0},
    {"Dennis Lehane, Octavia Butler, ", "", FONT_SMALL_2, 1, 0},
    {"Raoul Vaneigem, Bob Black", "", FONT_SMALL_2, 1, 0},
    {"Genesis, RUSH, Berlin,", "", FONT_SMALL_2, 1, 0},
    {"Garbage, Night Ranger, Seal,", "", FONT_SMALL_2, 1, 0},
    {"292 hours of Hole and counting . . .", "", FONT_SMALL_2, 1, 0},
    {"Nick Cave, Leonard Cohen,", "", FONT_SMALL_2, 1, 0},
    {"Jawbox, Helmet, Kyuss, DJ Hak", "", FONT_SMALL_2, 1, 0},
    {"Old Man Murray", "", FONT_SMALL_2, 1, 0},
    {"Rob's Cycle Shop, San Jose, CA", "", FONT_SMALL_2, 1, 0},
    {"", "", FONT_LARGE, 0, 0},
    {"      Special Thanks To", "", FONT_LARGE, 1, 0},
    {"", "", FONT_SMALL_2, 0, 0},
    {"SN Systems", "Premia Corp.", FONT_SMALL_2, 1, 0},
    {"Intersolv, Inc.", "Software Creations", FONT_SMALL_2, 1, 0},
    {"Scandisk", "", FONT_SMALL_2, 1, 64},
    {"      Road Rash 64 Music", "", FONT_LARGE, 1, 0},
    {"", "", FONT_SMALL_2, 0, 0},
    {"CIV", "", FONT_SMALL_2, 1, 0},
    {"Livin' Life", "Not Your Fault", FONT_SMALL_2, 1, 0},
    {"(C) 1998 Sunday Matinee Music (ASCAP),", "", FONT_SMALL_2, 0, -40},
    {"All Rights Reserved.", "", FONT_SMALL_2, 0, -40},
    {"(P) 1998 Atlantic Recording Corporation for the", "", FONT_SMALL_2, 0, -40},
    {"United States and WEA International, Inc. for the", "", FONT_SMALL_2, 0, -40},
    {"World outside of the United States", "", FONT_SMALL_2, 0, 0},
    {"", "", FONT_SMALL_2, 0, 35},
    {"FULL ON THE MOUTH", "", FONT_SMALL_2, 1, 0},
    {"Another", "", FONT_SMALL_2, 1, 0},
    {"(C) 1998 Whigville Music Publishing (ASCAP),", "", FONT_SMALL_2, 0, -40},
    {"All Rights Reserved.", "", FONT_SMALL_2, 0, -40},
    {"(P) 1998 Pioneer Music Group.  Manufactured and", "", FONT_SMALL_2, 0, -40},
    {"Distributed by Atlantic Recording Corporation.", "", FONT_SMALL_2, 0, 0},
    {"", "", FONT_SMALL_2, 0, 35},
    {"The Mermen", "", FONT_SMALL_2, 1, 0},
    {"Miki's Lush Beehive", "Sponge Cookie", FONT_SMALL_2, 1, 0},
    {"(C) 1998 Kelptone Publishing (ASCAP),", "", FONT_SMALL_2, 0, -40},
    {"All Rights Reserved.", "", FONT_SMALL_2, 0, -40},
    {"(P) 1997 Mesa/Bluemoon Recordings, Inc./", "", FONT_SMALL_2, 0, -40},
    {"(P) 1998 Atlantic Recording Corporation for the", "", FONT_SMALL_2, 0, -40},
    {"United States and WEA International, Inc. for the", "", FONT_SMALL_2, 0, -40},
    {"World outside of the United States", "", FONT_SMALL_2, 0, 0},
    {"", "", FONT_SMALL_2, 0, 35},
    {"Sugar Ray", "", FONT_SMALL_2, 1, 0},
    {"Mean Machine", "", FONT_SMALL_2, 1, 0},
    {"(C) 1995 Warner-Tamerlane Publishing Corp. (BMI)/", "", FONT_SMALL_2, 0, -40},
    {"Acuff-Rose Music, Inc. (BMI)", "", FONT_SMALL_2, 0, -40},
    {"All Rights Reserved.", "", FONT_SMALL_2, 0, -40},
    {"(P) 1995 Atlantic Recording Corporation for the", "", FONT_SMALL_2, 0, -40},
    {"United States and WEA International, Inc. for the", "", FONT_SMALL_2, 0, -40},
    {"World outside of the United States", "", FONT_SMALL_2, 0, 0},
    {"", "", FONT_SMALL_2, 0, 35},
    {"The Club", "", FONT_SMALL_2, 1, 0},
    {"(C) 1998 Warner-Tamerlane Publishing Corp. (BMI)", "", FONT_SMALL_2, 0, -40},
    {"All Rights Reserved.", "", FONT_SMALL_2, 0, -40},
    {"(P) 1998 Atlantic Recording Corporation for the", "", FONT_SMALL_2, 0, -40},
    {"United States and WEA International, Inc. for the", "", FONT_SMALL_2, 0, -40},
    {"World outside of the United States", "", FONT_SMALL_2, 0, 0},
    {"", "", FONT_SMALL_2, 0, 100},
    {"LTIG", "", FONT_SMALL_2, 1, 0},
    {NULL, NULL, FONT_SMALL_2, 0, 0},
};

static s32 s_reward_page = REWARD_PAGE_WORDS;
static f32 s_credits_y = 240.0f;

// The reward for finishing a level: "Congratulations!" circling over the turning bikes, then a
// cheat code to try (which one depends on g_player_info.first_gang), then the scrolling credits.
void RR_codeRewardRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    s32 i;
    s32 j;
    u8 col[4];
    char buf[40];
    u8 tmp[16];
    char msg[40];
    f32 alpha, c;
    f32 x, y, h, s, v, scale;
    u8 a;

    switch (s_reward_page) {
    case REWARD_PAGE_WORDS:
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_WINNER_HEADING, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                      SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_FARTHEST | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                      SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_FARTHEST | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
        RR_rewardSceneDraw();
        if (g_state_frames < 3) {
            for (i = 0; i < 24; i++) {
                s_welcome_speed[i][0] = RR_randF(6.0f) - 3.0f;
                s_welcome_speed[i][1] = RR_randF(6.0f) - 3.0f;
                s_welcome_angle[i][0] = RR_randF(6.0f) - 3.0f;
                s_welcome_angle[i][1] = RR_randF(6.0f) - 3.0f;
            }
        }
        alpha = RR_clampF(1.0f - (g_state_time - 5.0f) * 0.18f, 0.0f, 1.0f);
        if (alpha > 0.0f) {
            sprintf(buf, "Congratulations!");
            for (i = 0; i < 24; i++) {
                j = i % 24;
                s_welcome_angle[i][0] += s_welcome_speed[i][0] * s_welcome_spin;
                s_welcome_angle[i][1] += s_welcome_speed[i][1] * s_welcome_spin;
                s_welcome_pos[i].x = s_welcome_radius * __cosf(s_welcome_angle[i][0]);
                s_welcome_pos[i].y = s_welcome_radius * __sinf(s_welcome_angle[i][1]);
                c = RR_clampF(s_welcome_alpha * 255.0f * (s_welcome_radius - RR_vec2Length(&s_welcome_pos[i])) / s_welcome_radius,
                              0.0f, 255.0f);
                RR_textDrawEx(buf, s_welcome_pos[i].x + 95.0f, s_welcome_pos[i].y + 118.0f, s_welcome_colors[j][0],
                              s_welcome_colors[j][1], s_welcome_colors[j][2], (u8)c * alpha,
                              0, 0, 0, 0, FONT_LARGE, 0, 0, 1.0f);
            }
            RR_textDrawEx(buf, 95.0f, 118.0f, s_welcome_color[0], s_welcome_color[1], s_welcome_color[2],
                          alpha * 255.0f, 0, 0, 0, 0, FONT_LARGE, 0, 0, 1.0f);
        }
        RR_buttonHintsDraw(0, 0, " CONTINUE");
        if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
            s_reward_page = REWARD_PAGE_CODE;
        }
        break;
    case REWARD_PAGE_CODE:
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_WINNER_HEADING, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                      SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_FARTHEST | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                      SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_FARTHEST | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
        RR_colorCopy(col, g_menu_text_color);
        RR_textDraw("Try this code:", 40.0f, 60.0f, col, FONT_LARGE, 1.0f);
        y = 90.0f;
        if (g_player_info.first_gang == GANG_THRASHERS || g_player_info.first_gang == GANG_THRASHERS_2) {
            RR_cheatCodeToText(g_cheat_codes[CHEAT_INSANITY], tmp);
            RR_strCopy(msg, "Unlock insanely fast bikes.");
            RR_levelUnlock(LEVEL_5, 1);
            RR_levelUnlock(LEVEL_INSANITY, 0);
        } else if (g_player_info.first_gang == GANG_RUMBLERS || g_player_info.first_gang == GANG_RUMBLERS_2) {
            RR_cheatCodeToText(g_cheat_codes[CHEAT_SCOOTER], tmp);
            RR_strCopy(msg, "Unlock scooters.");
            RR_levelUnlock(LEVEL_5, 1);
            RR_levelUnlock(LEVEL_SCOOTER, 0);
        } else {
            RR_cheatCodeToText(g_cheat_codes[CHEAT_COP_MODE], tmp);
            RR_strCopy(msg, "Be the cop.");
            RR_levelUnlock(LEVEL_5, 1);
            RR_levelUnlock(LEVEL_COP_MODE, 0);
        }
        x = 40.0f;
        RR_buttonGlyphsDraw(tmp, x, y);
        y += 30.0f;
        RR_textDraw(msg, x, y, col, FONT_LARGE, 1.0f);
        RR_buttonHintsDraw(0, 0, " CONTINUE");
        if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
            s_reward_page = REWARD_PAGE_CREDITS;
        }
        break;
    case REWARD_PAGE_CREDITS:
        RR_rectFill(0.0f, 0.0f, sx * 320.0f, sy * 240.0f, g_legal_bg_color);
        y = s_credits_y;
        for (i = 0; s_credits[i].text != NULL && y <= 240.0f; i++) {
            if (y > -16.0f) {
                if (y < 29.0f) {
                    a = (y - -16.0f) * 255.0f / 45.0f;
                } else if (y > 195.0f) {
                    a = (240.0f - y) * 255.0f / 45.0f;
                } else {
                    a = 255;
                }
                if (s_credits[i].big) {
                    scale = 1.0f;
                    h = 0.0f;
                } else {
                    scale = 0.8f;
                    h = 2.0f;
                }
                RR_textDrawEx(s_credits[i].text, 30.0f, y + h, g_menu_text_color[0], g_menu_text_color[1],
                              g_menu_text_color[2], a, 0, 0, 0, 0, s_credits[i].font, 0, 0, scale);
                RR_textDrawEx(s_credits[i].text2, 155.0f, y, g_menu_text_color[0], g_menu_text_color[1],
                              g_menu_text_color[2], a, 0, 0, 0, 0, s_credits[i].font, 0, 0, 1.0f);
            }
            h = s_credits[i].font == FONT_LARGE ? 24.0f : 18.0f;
            h += h * s_credits[i].gap / 127.0f;
            y += h;
        }
        s = g_stick_y[g_racers[0].id];
        if (s > 5.0f) {
            v = s - 5.0f;
        } else if (s < -5.0f) {
            v = s + 5.0f;
        } else {
            v = 0.0f;
        }
        v = RR_clampF(v, -50.0f, 50.0f);
        if (y > -16.0f) {
            s_credits_y -= 0.3f;
        }
        if (s_credits_y < 195.0f) {
            s_credits_y += v / 10.0f;
        }
        if (y <= 74.0f) {
            RR_buttonHintsDraw(0, 0, " CONTINUE");
        }
        if (((g_menu_input[0] & MENU_INPUT_A) && y <= -16.0f) || (g_menu_input[0] & MENU_INPUT_START)) {
            s_reward_page = REWARD_PAGE_WORDS;
            s_credits_y = 240.0f;
            RR_stateRequest(GAME_STATE_TITLE);
        }
        break;
    }
}

// The options pages' lines: text, x, y, value_x, value_y, color, cursor_color, scale, font
static MenuLine s_options_lines[] = {
    {"Game Resolution:", 50.0f, 60.0f, -140.0f, 0.0f, g_menu_text_color, g_pulse_color, 1.0f, FONT_LARGE},
    {"Music Volume", 0.0f, -24.0f, -104.0f, 0.0f, g_menu_text_color, g_pulse_color, 1.0f, FONT_LARGE},
    {"  In Game:", 0.0f, -24.0f, -88.0f, 0.0f, g_menu_text_color, g_pulse_color, 0.83f, FONT_LARGE},
    {"  Elsewhere:", 0.0f, -20.0f, -88.0f, 0.0f, g_menu_text_color, g_pulse_color, 0.83f, FONT_LARGE},
    {"Show Team Credits", 0.0f, -24.0f, -8.0f, 0.0f, g_menu_text_color, g_pulse_color, 1.0f, FONT_LARGE},
    {"Control Setup", 0.0f, -24.0f, -8.0f, 0.0f, g_menu_text_color, g_pulse_color, 1.0f, FONT_LARGE},
    {NULL, 0.0f, 0.0f, 0.0f, 0.0f, g_menu_text_color, g_pulse_color, 0.83f, FONT_LARGE},
};

// What each control does, and its buttons as RR_buttonGlyphsDraw takes them.
static char *s_control_names[] = {
    "  Steer with Control Stick",
    "Accelerate",
    "      Brake",
    "Wheelie",
    "",
    "Taunt",
    "Steal Weapon (Tap",
    "while fist selected)",
    "Punch",
    "Backhand",
    "Kick",
    "Weapon Select",
    "      Wheel Jam",
    NULL,
};
static u8 *s_control_buttons[] = {
    "",
    "Z",
    "R|B",
    "A",
    "",
    "L",
    ">",
    "",
    ">",
    "v",
    "<",
    "^",
    "v&>",
};

// The settings of a race against the computer, then of a race of several players.
static u32 s_setup_skill = SETUP_SKILL_AVERAGE;         // the opponents' skill
static s32 s_setup_opponents = SETUP_OPPONENTS_LOTS;
static s32 s_setup_traffic = SETUP_AMOUNT_FEW;
static s32 s_setup_cops = SETUP_AMOUNT_FEW;
static s32 s_setup_peds = SETUP_AMOUNT_FEW;             // pedestrians
static s32 s_multi_skill = SETUP_SKILL_AVERAGE;
static s32 s_multi_opponents = 2;                       // 0 none, 1 some
static s32 s_multi_traffic = 1;                         // the same
static s32 s_multi_cops = SETUP_AMOUNT_FEW;             // never shown
static s32 s_multi_peds = SETUP_AMOUNT_FEW;
s32 g_game_mode = GAME_MODE_THRASH;
u16 g_skin_picked[4] = {0, 0, 0, 0};

static s32 s_unused_8009EAF0[3] = {0, 0, 0};
static f32 s_unused_8009EAFC[10] = {                    // places on the screen, by their values
    90.0f, 97.0f, 98.0f, 77.0f, 50.0f, 150.0f, 85.0f, 235.0f, 95.0f, 205.0f,
};
static f32 s_preview_rider_z = 20.0f;                   // added to the rider's height
static u16 s_track_map_stale = 1;                       // build it again
static f32 s_track_map_eye_x = 11.0f;
static f32 s_track_map_eye_z = 6.0f;
static s32 s_preview_sprite = 0;                        // the picture shown in the map's place
static s32 s_arena_sprites[] = {
    UI_SPRITE_ARENA_FIRST + 1,
    UI_SPRITE_ARENA_FIRST + 2,
    UI_SPRITE_ARENA_FIRST + 4,
    UI_SPRITE_ARENA_FIRST,
    UI_SPRITE_ARENA_FIRST + 3,
};

// The options: the main menu itself, music volume and resolution, the credits and the list of controls.
void RR_optionsMenuRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    f32 x = 0.0f;
    f32 y = 0.0f;
    s32 i;
    char **name;
    u8 **glyphs;
    u8 col[4];
    u8 buf[40];
    f32 pos, h, s, scale, vx, vy;
    u8 a;

    s_preview_track_map = 1;
    g_noncop_count = 11;
    RR_colorPulse(g_pulse_yellow, g_pulse_grey);
    switch (s_options_page) {
    case OPTIONS_PAGE_MAIN:
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_MAIN_MENU, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
        if (g_menu_cursor == 0) {
            RR_spriteDraw(g_ui_sprites, UI_SPRITE_MENU_THRASH, sx * 156.0f, sy * 99.5f, 0.0f, 0, 0, sx, sy,
                          s_pulse_color_f[0], 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                          SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
        }
        if (g_menu_cursor == 1) {
            RR_spriteDraw(g_ui_sprites, UI_SPRITE_MENU_MULTIPLAYER, sx * 178.0f, sy * 124.5f, 0.0f, 0, 0, sx, sy,
                          s_pulse_color_f[0], 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                          SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
        }
        if (g_menu_cursor == 2) {
            RR_spriteDraw(g_ui_sprites, UI_SPRITE_MENU_BIG_GAME, sx * 162.0f, sy * 148.5f, 0.0f, 0, 0, sx, sy,
                          s_pulse_color_f[0], 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                          SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
        }
        if (g_menu_cursor == 3) {
            RR_spriteDraw(g_ui_sprites, UI_SPRITE_MENU_OPTIONS, sx * 157.0f, sy * 172.0f, 0.0f, 0, 0, sx, sy,
                          s_pulse_color_f[0], 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                          SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
        }
        if (g_menu_input[0] & MENU_INPUT_A) {
            if (g_menu_cursor == 0) {
                RR_stateRequest(GAME_STATE_RACE_SETUP);
            } else if (g_menu_cursor == 1) {
                RR_stateRequest(GAME_STATE_MULTI_SETUP);
            } else if (g_menu_cursor == 2) {
                g_race_index = 0;
                g_race_shown = -1;
                RR_stateRequest(GAME_STATE_GAME_SELECT);
            } else if (g_menu_cursor == 3) {
                s_options_page = OPTIONS_PAGE_SETTINGS;
                g_menu_cursor = 0;
            } else if (g_menu_cursor == 5) {
                RR_stateRequest(0x24);
            }
            g_menu_cursor = 0;
        } else if (g_menu_input[0] & MENU_INPUT_B) {
            RR_stateRequest(g_state_links[GAME_STATE_MAIN_MENU].alt);
            g_menu_cursor = 0;
        } else if (g_menu_input[0] & MENU_INPUT_START) {
            if (g_menu_cursor == 0) {
                RR_stateRequest(GAME_STATE_RACE_SETUP);
            } else if (g_menu_cursor == 1) {
                RR_stateRequest(GAME_STATE_MULTI_SETUP);
            } else if (g_menu_cursor == 2) {
                g_race_index = 0;
                g_race_shown = -1;
                RR_stateRequest(GAME_STATE_GAME_SELECT);
            } else if (g_menu_cursor == 3) {
                s_options_page = OPTIONS_PAGE_SETTINGS;
                g_menu_cursor = 0;
            }
            g_menu_cursor = 0;
        }
        if (g_menu_input[0] & MENU_INPUT_UP) {
            g_menu_cursor--;
        } else if (g_menu_input[0] & MENU_INPUT_DOWN) {
            g_menu_cursor++;
        }
        if (g_menu_cursor < 0) {
            g_menu_cursor = 3;
        } else if (g_menu_cursor > 3) {
            g_menu_cursor = 0;
        }
        break;
    case OPTIONS_PAGE_SETTINGS:
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_OPTIONS_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
        if (g_menu_input[0] & MENU_INPUT_UP) {
            g_menu_cursor--;
            if (g_menu_cursor == 1) {
                g_menu_cursor = 0;
            }
        } else if (g_menu_input[0] & MENU_INPUT_DOWN) {
            g_menu_cursor++;
            if (g_menu_cursor == 1) {
                g_menu_cursor = 2;
            }
        }
        g_menu_cursor = RR_wrapI(g_menu_cursor, 0, 5);
        if (g_menu_input[0] & MENU_INPUT_LEFT) {
            switch (g_menu_cursor) {
            case 0:
                if (g_low_memory == 0 && g_resize_clear_frames == 0) {
                    g_resolution--;
                }
                break;
            case 2:
                g_music_volume_race--;
                break;
            case 3:
                g_music_volume_menu--;
                break;
            }
            g_resolution = RR_wrapI(g_resolution, RESOLUTION_NORMAL, RESOLUTION_HIGH);
            g_music_volume_race = RR_wrapI(g_music_volume_race, 0, 10);
            g_music_volume_menu = RR_wrapI(g_music_volume_menu, 0, 10);
        } else if (g_menu_input[0] & MENU_INPUT_RIGHT) {
            switch (g_menu_cursor) {
            case 0:
                if (g_low_memory == 0 && g_resize_clear_frames == 0) {
                    g_resolution++;
                }
                break;
            case 2:
                g_music_volume_race++;
                break;
            case 3:
                g_music_volume_menu++;
                break;
            }
            g_resolution = RR_wrapI(g_resolution, RESOLUTION_NORMAL, RESOLUTION_HIGH);
            g_music_volume_race = RR_wrapI(g_music_volume_race, 0, 10);
            g_music_volume_menu = RR_wrapI(g_music_volume_menu, 0, 10);
        }
        for (i = 0; s_options_lines[i].text != NULL; i++) {
            MenuLine *o = &s_options_lines[i];

            if (o->x > 0.0f) {
                x = o->x;
            } else {
                x -= o->x;
            }
            if (o->y > 0.0f) {
                y = o->y;
            } else {
                y -= o->y;
            }
            buf[0] = 0;
            switch (i) {
            case 0:
                switch (g_resolution) {
                case RESOLUTION_NORMAL:
                default:
                    sprintf(buf, "Normal");
                    break;
                case RESOLUTION_WIDE:
                    sprintf(buf, "Wide");
                    break;
                case RESOLUTION_LETTERBOX:
                    sprintf(buf, "Letterbox");
                    break;
                case RESOLUTION_HIGH:
                    sprintf(buf, "High Res");
                    break;
                }
                break;
            case 2:
                sprintf(buf, "%d", g_music_volume_race);
                break;
            case 3:
                sprintf(buf, "%d", g_music_volume_menu);
                break;
            }
            RR_colorCopy(col, i != g_menu_cursor ? o->color : o->cursor_color);
            if (o->text[0]) {
                RR_textDraw(o->text, x, y, col, o->font, o->scale);
            }
            if (buf[0]) {
                vx = o->value_x > 0.0f ? o->value_x : x - o->value_x;
                vy = o->value_y > 0.0f ? o->value_y : y - o->value_y;
                RR_textDraw(buf, vx, vy, col, o->font, o->scale);
            }
        }
        RR_buttonHintsDraw(0, " BACK", 0);
        if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_B)) {
            s_options_page = OPTIONS_PAGE_MAIN;
            g_menu_cursor = 0;
        } else if (g_menu_input[0] & MENU_INPUT_A) {
            if (g_menu_cursor == 4) {
                s_options_page = OPTIONS_PAGE_CREDITS;
                g_menu_cursor = 0;
            } else if (g_menu_cursor == 5) {
                s_options_page = OPTIONS_PAGE_CONTROLS;
                g_menu_cursor = 0;
            }
        }
        break;
    case OPTIONS_PAGE_CREDITS:
        RR_rectFill(0.0f, 0.0f, sx * 320.0f, sy * 240.0f, g_legal_bg_color);
        pos = s_credits_y;
        for (i = 0; s_credits[i].text != NULL && pos <= 240.0f; i++) {
            if (pos > -16.0f) {
                if (pos < 29.0f) {
                    a = (pos - -16.0f) * 255.0f / 45.0f;
                } else if (pos > 195.0f) {
                    a = (240.0f - pos) * 255.0f / 45.0f;
                } else {
                    a = 255;
                }
                if (s_credits[i].big) {
                    scale = 1.0f;
                    h = 0.0f;
                } else {
                    scale = 0.8f;
                    h = 2.0f;
                }
                RR_textDrawEx(s_credits[i].text, 30.0f, pos + h, g_menu_text_color[0], g_menu_text_color[1],
                              g_menu_text_color[2], a, 0, 0, 0, 0, s_credits[i].font, 0, 0, scale);
                RR_textDrawEx(s_credits[i].text2, 155.0f, pos, g_menu_text_color[0], g_menu_text_color[1],
                              g_menu_text_color[2], a, 0, 0, 0, 0, s_credits[i].font, 0, 0, 1.0f);
            }
            h = s_credits[i].font == FONT_LARGE ? 24.0f : 18.0f;
            h += h * s_credits[i].gap / 127.0f;
            pos += h;
        }
        // y is reused for the stick from here (the ROM keeps both in one register).
        s = g_stick_y[g_racers[0].id];
        if (s > 5.0f) {
            y = s - 5.0f;
        } else if (s < -5.0f) {
            y = s + 5.0f;
        } else {
            y = 0.0f;
        }
        y = RR_clampF(y, -50.0f, 50.0f);
        if (pos > -16.0f) {
            s_credits_y -= 0.3f;
        }
        if (s_credits_y < 195.0f) {
            s_credits_y += y / 10.0f;
        }
        if (pos <= 74.0f) {
            RR_buttonHintsDraw(0, 0, " CONTINUE");
        }
        if (g_menu_input[0] & (MENU_INPUT_B | MENU_INPUT_A)) {
            s_options_page = OPTIONS_PAGE_SETTINGS;
            g_menu_cursor = 0;
            s_credits_y = 240.0f;
        } else if (g_menu_input[0] & MENU_INPUT_START) {
            s_options_page = OPTIONS_PAGE_MAIN;
            g_menu_cursor = 0;
            s_credits_y = 240.0f;
        }
        break;
    case OPTIONS_PAGE_CONTROLS:
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_OPTIONS_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
        RR_strCopy(buf, "Controls");
        glyphs = s_control_buttons;
        RR_textDraw(buf, 40.0f, 58.0f, g_pulse_color, FONT_LARGE, 0.95f);
        x = 40.0f;
        y = 80.0f;
        for (i = 0, name = s_control_names; *name != NULL; name++, i++) {
            RR_buttonGlyphsDraw(glyphs[i], x, y);
            RR_textDraw(*name, x + 20.0f, y + 2.0f, g_menu_text_color, FONT_SMALL_2, 1.0f);
            y += 18.0f;
            if (i == 6) {
                y -= 3.0f;
            } else if (i == 7) {
                x = 160.0f;
                y = 98.0f;
            }
        }
        RR_buttonHintsDraw(0, 0, " DONE");
        if (g_menu_input[0] & (MENU_INPUT_B | MENU_INPUT_A)) {
            s_options_page = OPTIONS_PAGE_SETTINGS;
            g_menu_cursor = 0;
        } else if (g_menu_input[0] & MENU_INPUT_START) {
            s_options_page = OPTIONS_PAGE_MAIN;
            g_menu_cursor = 0;
        }
        break;
    }
    RR_cheatInput();
}

// The track preview: with s_preview_track_map == 0 the arena's picture (sprite s_preview_sprite) on two
// shadow bars; otherwise the 3D track map on the menu background, turning towards
// g_track_map_angle_goal. Loads the model first if g_object_insts is still empty.
void RR_trackPreviewDraw(void) {
    f32 sx = 320.0f / g_screen_width;
    f32 sy = 240.0f / g_screen_height;
    f32 w;
    f32 h;
    f32 x;
    f32 y;
    f32 bw;
    f32 bh;
    Inst *a;
    Xform *xf;
    Vec3f pos[4]; // only pos[0] is used; the ROM's frame has room for four
    Vec3f rot;
    Vec3f at;
    Vec3f eye;
    Vec3f up;
    f32 rgba[4];

    if (s_preview_track_map == 0) {
        w = sx * 120.0f;
        h = sy * 86.0f;
        x = sx * 190.0f;
        y = sy * 125.0f;
        bh = sy * 5.0f;
        bw = sx * 5.0f;
        rgba[0] = 0.0f;
        rgba[1] = 0.0f;
        rgba[2] = 0.0f;
        rgba[3] = 0.5f;
        RR_boxQueue(x + w * 0.5, y - h * 0.5 + bh, bw, h, rgba);
        RR_boxQueue(x - w * 0.5 + bw, y + h * 0.5, w - bw, bh, rgba);
        RR_spriteDraw(g_ui_sprites, s_preview_sprite, x, y, 0.0f, 0, 0, 1.0f, 1.0f, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
        return;
    }
    a = g_object_insts;
    if (a == NULL) {
        RR_instAddMenuMap();
        a = g_object_insts;
        if (a == NULL) {
            return;
        }
    }
    if (s_preview_track_map == 0) {
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_BACKDROP, sx * 220.0f, sy * 130.0f, 0.0f, 0, 0, sx, sy, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
        return;
    }
    if (s_track_map_stale) {
        RR_trackMapBuild();
        a = g_object_insts;
        s_track_map_stale = 0;
    }
    up.x = 0.0f;
    up.y = 0.0f;
    at.x = 0.0f;
    at.y = 0.0f;
    at.z = 0.0f;
    eye.y = 0.0f;
    up.z = 1.0f;
    eye.z = s_track_map_eye_z;
    RR_envColorWhite();
    RR_viewSetLayout(SPLIT_SCREEN_1_VIEW);
    pos[0].x = 0.0f;
    eye.x = s_track_map_eye_x;
    pos[0].y = 50.0f;
    pos[0].z = -100.0f;
    RR_viewSelect(0, 0, 0);
    RR_viewUseCamera(0);
    RR_viewSetFov(40.0f);
    RR_viewSetFar(300.0f);
    RR_viewSetAspect(1.333f);
    RR_viewCameraSet(&eye, &at, &up, 0);
    RR_viewBasisFromCamera(0);
    RR_viewBuildMatrices();
    rot.x = 0.0f;
    rot.y = 0.0f;
    rot.z = g_track_map_angle + RR_angleDiff(g_track_map_angle_goal, g_track_map_angle) * 0.05f;
    xf = a->model->xform;
    g_track_map_angle = rot.z;
    RR_eulerToQuat(&rot, &xf->rot);
    RR_vec3Zero(&pos[0]);
    RR_vec3Copy(&pos[0], &a->model->xform->pos);
    RR_modelDraw(a->model, 0);
    RR_trackMapDraw(&pos[0], &a->model->xform->rot);
}

// The four models of the g_object_insts list, loaded first if it is still empty: the first in the
// middle, the other three on a circle around it, all turning with g_state_time.
void RR_rewardSceneDraw(void) {
    Inst *a;
    Inst *b;
    Inst *c;
    Inst *d;
    Vec3f pos;
    Vec3f euler;
    Vec3f at;
    Vec3f eye;
    Vec3f up;
    f32 ang;
    f32 zero;
    f32 r0;
    f32 a1;
    f32 a2;

    if (g_object_insts == NULL) {
        RR_instAddTrophy();
        RR_instAddMoney();
        RR_instAddMoney();
        RR_instAddMoney();
    }
    a = g_object_insts;
    if (a != NULL) {
        b = a->next;
        zero = 0.0f;
        ang = g_state_time * 0.9f;
        c = b->next;
        d = c->next;
        pos.z = zero;
        pos.y = zero;
        pos.x = zero;
        up.x = zero;
        up.y = zero;
        up.z = 1.0f;
        at.x = zero;
        at.y = zero;
        at.z = zero;
        eye.y = zero;
        eye.z = 2.0f;
        RR_envColorWhite();
        RR_viewSetLayout(SPLIT_SCREEN_1_VIEW);
        eye.x = 5.0f;
        RR_viewSelect(0, 0, 0);
        RR_viewUseCamera(0);
        RR_viewSetFov(40.0f);
        RR_viewSetFar(300.0f);
        RR_viewSetAspect(1.333f);
        RR_viewCameraSet(&eye, &at, &up, 0);
        RR_viewBasisFromCamera(0);
        RR_viewBuildMatrices();
        euler.x = zero;
        euler.y = zero;
        euler.z = -ang;
        RR_eulerToQuat(&euler, &a->model->xform->rot);
        euler.z = ang + 1.5707964f;
        RR_eulerToQuat(&euler, &b->model->xform->rot);
        euler.z = ang + 1.5707964f + 2.0941856f;
        RR_eulerToQuat(&euler, &c->model->xform->rot);
        euler.z = ang + 1.5707964f + 4.18878f;
        RR_eulerToQuat(&euler, &d->model->xform->rot);
        pos.x = zero;
        pos.y = zero;
        pos.z = -70.0f;
        RR_vec3Copy(&pos, &a->model->xform->pos);
        r0 = 90.0f;
        pos.x = __cosf(ang) * r0;
        pos.y = __sinf(ang) * r0;
        pos.z = -80.0f;
        RR_vec3Copy(&pos, &b->model->xform->pos);
        a1 = ang + 2.0941856f;
        pos.x = __cosf(a1) * r0;
        pos.y = __sinf(a1) * r0;
        pos.z = -80.0f;
        RR_vec3Copy(&pos, &c->model->xform->pos);
        a2 = ang + 4.18878f;
        pos.x = __cosf(a2) * r0;
        pos.y = __sinf(a2) * r0;
        pos.z = -80.0f;
        RR_vec3Copy(&pos, &d->model->xform->pos);
        RR_modelDraw(a->model, 0);
        RR_modelDraw(b->model, 0);
        RR_modelDraw(c->model, 0);
        RR_modelDraw(d->model, 0);
    }
}

// Split-screen line-up of n bikes, each with its rider (n = -1: one 2:1 view).
// The bikes come from g_bike_insts and the riders from g_rider_insts; each pair turns with
// g_frame_count, the rider kept in place by the bike's seat.
void RR_bikeLineupDraw(s32 n, Vec3f *unused, f32 dist) {
    Vec3f offs[4];
    Vec3f rot;
    Vec3f at;
    Vec3f eye;
    Vec3f up;
    f32 aspect = 1.333f;
    Inst *bike;
    Inst *rider;
    s32 i;
    Xform *bike_xform;
    Xform *rider_xform;

    up.x = 0.0f;
    up.y = 0.0f;
    at.x = 0.0f;
    at.y = 0.0f;
    at.z = 0.0f;
    eye.y = 0.0f;
    eye.z = 0.0f;
    up.z = 1.0f;
    RR_envColorWhite();
    switch (n) {
        case -1:
            RR_viewSetLayout(SPLIT_SCREEN_2_VIEWS);
            aspect = 2.6666f;
            eye.x = 5.0f;
            offs[0].x = 0.0f;
            offs[0].y = 0.0f;
            offs[0].z = -100.0f;
            n = 1;
            break;
        case 1:
            RR_viewSetLayout(SPLIT_SCREEN_1_VIEW);
            eye.x = 5.0f;
            offs[0].x = 0.0f;
            offs[0].y = 50.0f;
            offs[0].z = -100.0f;
            // Dead: dist isn't read again, and the test leaves no code. Inferred from the ROM keeping
            // dist in $f20 and loading 1.333f late; the exact condition and body are guesses.
            if (dist == 0.0f) {
                dist = 100.0f;
            }
            aspect = 1.333f;
            break;
        case 2:
            RR_viewSetLayout(SPLIT_SCREEN_2_VIEWS);
            aspect = 2.6666f;
            eye.x = 4.0f;
            offs[0].x = 0.0f;
            offs[0].y = 0.0f;
            offs[0].z = -80.0f;
            offs[1].x = 0.0f;
            offs[1].y = 0.0f;
            offs[1].z = -40.0f;
            break;
        case 3:
        case 4:
            RR_viewSetLayout(SPLIT_SCREEN_4_VIEWS);
            aspect = 1.3333f;
            eye.x = 5.0f;
            offs[0].x = 0.0f;
            offs[0].y = 20.0f;
            offs[0].z = -120.0f;
            offs[1].x = 0.0f;
            offs[1].y = -20.0f;
            offs[1].z = -120.0f;
            offs[2].x = 0.0f;
            offs[2].y = 20.0f;
            offs[2].z = -60.0f;
            offs[3].x = 0.0f;
            offs[3].y = -20.0f;
            offs[3].z = -60.0f;
            break;
    }
    bike = g_bike_insts;
    rider = g_rider_insts;
    for (i = 0; i < n; i++) {
        RR_viewSelect(i, 0, 0);
        RR_viewUseCamera(i);
        RR_viewSetFov(40.0f);
        RR_viewSetFar(8.0f);
        RR_viewSetAspect(aspect);
        RR_viewCameraSet(&eye, &at, &up, i);
        RR_viewBasisFromCamera(i);
        RR_viewBuildMatrices();
        rot.x = 0.0f;
        rot.y = 0.0f;
        rot.z = g_frame_count * 0.01;
        RR_eulerToQuat(&rot, &bike->model->xform->rot);
        RR_eulerToQuat(&rot, &rider->model->xform->rot);
        RR_vec3Copy(&offs[i], &bike->model->xform->pos);
        rider_xform = rider->model->xform;
        bike_xform = bike->model->xform;
        rider_xform->pos.x = bike_xform->pos.x + __cosf(rot.z) * g_bike_param_table[bike->index].rider_x * 100.0f;
        rider_xform = rider->model->xform;
        bike_xform = bike->model->xform;
        rider_xform->pos.y = bike_xform->pos.y + __sinf(rot.z) * g_bike_param_table[bike->index].rider_x * 100.0f;
        if (rider->owner.rider->kind == RIDER_KIND_SPORT) {
            rider->model->xform->pos.z = bike->model->xform->pos.z + g_bike_param_table[bike->index].rider_height * 100.0f + s_preview_rider_z - 6.0f;
        } else {
            rider->model->xform->pos.z = bike->model->xform->pos.z + g_bike_param_table[bike->index].rider_height * 100.0f + s_preview_rider_z + 3.0f;
        }
        RR_modelDraw(bike->model, 0);
        RR_modelDrawSkin(rider->model, 0);
        bike = bike->next;
        rider = rider->next;
    }
}

// The lines without a text show a setting only.
static MenuLine s_setup_lines[] = {
    {"Level:", 40.0f, 54.0f, -64.0f, 0.0f, g_menu_text_color, g_pulse_color, 1.0f, FONT_LARGE},
    {"Race:", 0.0f, -24.0f, -64.0f, 0.0f, g_menu_text_color, g_pulse_color, 1.0f, FONT_LARGE},
    {"Options", 0.0f, -24.0f, -64.0f, 0.0f, g_menu_text_color, g_pulse_color, 1.0f, FONT_LARGE},
    {"", 0.0f, -24.0f, -8.0f, 0.0f, g_menu_text_color, g_pulse_color, 0.75f, FONT_LARGE},
    {"", 0.0f, -16.0f, -8.0f, 0.0f, g_menu_text_color, g_pulse_color, 0.75f, FONT_LARGE},
    {"", 0.0f, -16.0f, -8.0f, 0.0f, g_menu_text_color, g_pulse_color, 0.75f, FONT_LARGE},
    {"", 0.0f, -16.0f, -8.0f, 0.0f, g_menu_text_color, g_pulse_color, 0.75f, FONT_LARGE},
    {"", 0.0f, -16.0f, -8.0f, 0.0f, g_menu_text_color, g_pulse_color, 0.75f, FONT_LARGE},
    {NULL, 0.0f, 0.0f, 0.0f, 0.0f, g_menu_text_color, g_pulse_color, 0.83f, FONT_LARGE},
};

static Vec3f s_setup_preview_pos = {240.0f, 250.0f, 0.0f};
static f32 s_setup_preview_dist = 0.7f;
static s32 s_setup_page = SETUP_PAGE_OPTIONS;
static s32 s_setup_changed = SETUP_CHANGED_CLAMP;
static f32 s_setup_slide = 1.0f;            // slide of the setup lines, 0 to 1
static f32 s_setup_slide_rate = 0.2f;
static f32 s_setup_slide_x = -120.0f;       // how far
static f32 s_backdrop_z = 32000.0f;

static LevelChoice s_level_choices[8] = {
    {LEVEL_1, GAME_MODE_THRASH, "1"},
    {LEVEL_2, GAME_MODE_THRASH, "2"},
    {LEVEL_3, GAME_MODE_THRASH, "3"},
    {LEVEL_4, GAME_MODE_THRASH, "4"},
    {LEVEL_5, GAME_MODE_THRASH, "5"},
    {LEVEL_SCOOTER, GAME_MODE_THRASH, "Scooter"},
    {LEVEL_INSANITY, GAME_MODE_THRASH, "Insanity"},
    {LEVEL_COP_MODE, GAME_MODE_COP, "Cop Mode"},
};
static s32 s_level_choice = 0;              // index in s_level_choices

static u32 s_pak_repair = 0;                // Controller Pak repair: 0 none, 1 failed or done, above that frames left of trying
static s32 s_pak_error_shown = -1;          // the pak error on screen
static s32 s_pak_error_delay = 0;           // frames until its message shows

// Name, then Acceleration / Handling / Durability bars of bike g_shop_bike.bike at (x, y).
void RR_bikeStatsDraw(f32 x, f32 y) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    f32 w;

    RR_textDraw(s_bike_names[g_shop_bike.bike], x - 5.0f, y - 24.0f, g_highlight_color, FONT_LARGE, 0.9f);

    RR_textDraw("Acceleration", x, y, g_menu_text_color, FONT_SMALL_2, 1.0f);
    w = s_bike_stats[g_shop_bike.bike][0] * 0.7f * sx;
    RR_boxQueue(x * sx, (y + 16.0f) * sy, w * sx, 6.0f * sy, s_bike_stat_color);
    RR_boxQueue((x + 2.0f) * sx, (y + 18.0f) * sy, w * sx, 6.0f * sy, g_legal_bg_color);

    RR_textDraw("Handling", x, y + 26.0f, g_menu_text_color, FONT_SMALL_2, 1.0f);
    w = s_bike_stats[g_shop_bike.bike][1] * 0.7f * sx;
    RR_boxQueue(x * sx, (y + 42.0f) * sy, w * sx, 6.0f * sy, s_bike_stat_color);
    RR_boxQueue((x + 2.0f) * sx, (y + 44.0f) * sy, w * sx, 6.0f * sy, g_legal_bg_color);

    RR_textDraw("Durability", x, y + 52.0f, g_menu_text_color, FONT_SMALL_2, 1.0f);
    w = s_bike_stats[g_shop_bike.bike][2] * 0.7f * sx;
    RR_boxQueue(x * sx, (y + 68.0f) * sy, w * sx, 6.0f * sy, s_bike_stat_color);
    RR_boxQueue((x + 2.0f) * sx, (y + 70.0f) * sy, w * sx, 6.0f * sy, g_legal_bg_color);
}

// GAME_STATE_RACE_SETUP: the race's setup (level, race, opponents, cops, traffic, pedestrians) beside a
// preview of the bike, then the bike and skin to race with; " RACE" starts it.
void RR_raceSetupRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    u8 color[4];
    u8 buf[32];
    s32 dir = 1;
    s32 i;
    f32 x;
    f32 y;
    f32 lx;
    f32 top;
    f32 vx;
    f32 vy;
    MenuLine *p;

    RR_cheatInput();
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_THRASH_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                  SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_FARTHEST | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_THRASH_HEADING, sx * 229.0f, sy * 35.0f, s_backdrop_z, 0, 0, sx, sy, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
    RR_colorPulse(g_pulse_yellow, g_pulse_grey);
    if (g_cheats[CHEAT_ALL_LEVELS]) {
        for (i = 0; i < 15; i++) {
            g_levels_unlocked[i] = 1;
        }
        g_cheats[CHEAT_COP_MODE] = 1;
    } else if (g_cheats[CHEAT_COP_MODE]) {
        RR_levelUnlock(LEVEL_COP_MODE, 0);
        RR_levelUnlock(LEVEL_5, 1);
    } else if (g_cheats[CHEAT_INSANITY]) {
        RR_levelUnlock(LEVEL_INSANITY, 0);
        RR_levelUnlock(LEVEL_5, 1);
    } else if (g_cheats[CHEAT_SCOOTER]) {
        RR_levelUnlock(LEVEL_SCOOTER, 1);
    } else if (g_cheats[CHEAT_LEVEL_5]) {
        RR_levelUnlock(LEVEL_5, 1);
    } else if (g_cheats[CHEAT_LEVEL_4]) {
        RR_levelUnlock(LEVEL_4, 1);
    } else if (g_cheats[CHEAT_LEVEL_3]) {
        RR_levelUnlock(LEVEL_3, 1);
    } else if (g_cheats[CHEAT_LEVEL_2]) {
        RR_levelUnlock(LEVEL_2, 1);
    }
    switch (s_setup_page) {
    case SETUP_PAGE_OPTIONS:
        switch (g_menu_cursor) {
        case 0:
            if (g_menu_input[0] & MENU_INPUT_RIGHT) {
                s_level_choice++;
                dir = 1;
                s_setup_changed = SETUP_CHANGED_CLAMP;
            } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
                s_level_choice--;
                dir = -1;
                s_setup_changed = SETUP_CHANGED_CLAMP;
            }
            break;
        case 1:
            if (g_menu_input[0] & MENU_INPUT_RIGHT) {
                s_setup_changed = SETUP_CHANGED_WRAP;
                g_race_index++;
            } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
                s_setup_changed = SETUP_CHANGED_WRAP;
                g_race_index--;
            }
            break;
        case 2:
            break;
        case 3:
            if (g_menu_input[0] & MENU_INPUT_RIGHT) {
                s_setup_changed = SETUP_CHANGED_CLAMP;
                s_setup_skill++;
            } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
                s_setup_changed = SETUP_CHANGED_CLAMP;
                s_setup_skill--;
            }
            break;
        case 4:
            if (g_menu_input[0] & MENU_INPUT_RIGHT) {
                s_setup_opponents++;
                s_setup_changed = SETUP_CHANGED_CLAMP;
            } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
                s_setup_opponents--;
                s_setup_changed = SETUP_CHANGED_CLAMP;
            }
            if (s_setup_opponents == SETUP_OPPONENTS_LOTS && s_setup_cops == SETUP_AMOUNT_LOTS) {
                s_setup_cops = SETUP_AMOUNT_SOME;
            }
            break;
        case 5:
            if (g_menu_input[0] & MENU_INPUT_RIGHT) {
                s_setup_changed = SETUP_CHANGED_CLAMP;
                s_setup_cops++;
            } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
                s_setup_changed = SETUP_CHANGED_CLAMP;
                s_setup_cops--;
            }
            if (s_setup_opponents == SETUP_OPPONENTS_LOTS && s_setup_cops == SETUP_AMOUNT_LOTS) {
                s_setup_opponents = SETUP_OPPONENTS_SOME;
            }
            break;
        case 6:
            if (g_menu_input[0] & MENU_INPUT_RIGHT) {
                s_setup_traffic++;
                s_setup_changed = SETUP_CHANGED_CLAMP;
            } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
                s_setup_traffic--;
                s_setup_changed = SETUP_CHANGED_CLAMP;
            }
            if (s_setup_traffic == SETUP_AMOUNT_LOTS && s_setup_peds == SETUP_AMOUNT_LOTS) {
                s_setup_peds = SETUP_AMOUNT_SOME;
            }
            break;
        case 7:
            if (g_menu_input[0] & MENU_INPUT_RIGHT) {
                s_setup_peds++;
                s_setup_changed = SETUP_CHANGED_CLAMP;
            } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
                s_setup_peds--;
                s_setup_changed = SETUP_CHANGED_CLAMP;
            }
            if (s_setup_peds == SETUP_AMOUNT_LOTS && s_setup_traffic == SETUP_AMOUNT_LOTS) {
                s_setup_traffic = SETUP_AMOUNT_SOME;
            }
            break;
        }
        if (s_setup_changed != SETUP_CHANGED_NO) {
            if (s_setup_changed == SETUP_CHANGED_CLAMP) {
                s_level_choice = RR_clampI(s_level_choice, 0, 7);
                while (g_levels_unlocked[s_level_choices[s_level_choice].level] == 0) {
                    s_level_choice += dir;
                    s_level_choice = RR_wrapI(s_level_choice, 0, 7);
                }
                g_cur_level = s_level_choices[s_level_choice].level;
                g_game_mode = s_level_choices[s_level_choice].mode;
                g_race_index = RR_clampI(g_race_index, 0, g_level_race_counts[g_cur_level] - 1);
                s_setup_skill = RR_clampI(s_setup_skill, SETUP_SKILL_EASIEST, SETUP_SKILL_TOUGHEST);
                if (s_level_choices[s_level_choice].level == LEVEL_INSANITY) {
                    s_setup_opponents = RR_clampI(s_setup_opponents, SETUP_OPPONENTS_FEW, SETUP_OPPONENTS_SOME);
                } else if (s_level_choices[s_level_choice].level == LEVEL_SCOOTER) {
                    s_setup_opponents = RR_clampI(s_setup_opponents, SETUP_OPPONENTS_FEW, SETUP_OPPONENTS_SOME);
                } else {
                    s_setup_opponents = RR_clampI(s_setup_opponents, SETUP_OPPONENTS_FEW, SETUP_OPPONENTS_LOTS);
                }
                s_setup_cops = RR_clampI(s_setup_cops, SETUP_AMOUNT_NONE, SETUP_AMOUNT_LOTS);
                s_setup_traffic = RR_clampI(s_setup_traffic, SETUP_AMOUNT_NONE, SETUP_AMOUNT_LOTS);
                s_setup_peds = RR_clampI(s_setup_peds, SETUP_AMOUNT_NONE, SETUP_AMOUNT_LOTS);
            } else {
                s_level_choice = RR_wrapI(s_level_choice, 0, 7);
                while (g_levels_unlocked[s_level_choices[s_level_choice].level] == 0) {
                    s_level_choice += dir;
                    s_level_choice = RR_wrapI(s_level_choice, 0, 7);
                }
                g_cur_level = s_level_choices[s_level_choice].level;
                g_game_mode = s_level_choices[s_level_choice].mode;
                g_race_index = RR_wrapI(g_race_index, 0, g_level_race_counts[g_cur_level] - 1);
                s_setup_skill = RR_wrapI(s_setup_skill, SETUP_SKILL_EASIEST, SETUP_SKILL_TOUGHEST);
                if (s_level_choices[s_level_choice].level == LEVEL_INSANITY) {
                    s_setup_opponents = RR_clampI(s_setup_opponents, SETUP_OPPONENTS_FEW, SETUP_OPPONENTS_SOME);
                } else if (s_level_choices[s_level_choice].level == LEVEL_SCOOTER) {
                    s_setup_opponents = RR_clampI(s_setup_opponents, SETUP_OPPONENTS_FEW, SETUP_OPPONENTS_SOME);
                } else {
                    s_setup_opponents = RR_clampI(s_setup_opponents, SETUP_OPPONENTS_FEW, SETUP_OPPONENTS_LOTS);
                }
                s_setup_cops = RR_wrapI(s_setup_cops, SETUP_AMOUNT_NONE, SETUP_AMOUNT_LOTS);
                s_setup_traffic = RR_wrapI(s_setup_traffic, SETUP_AMOUNT_NONE, SETUP_AMOUNT_LOTS);
                s_setup_peds = RR_clampI(s_setup_peds, SETUP_AMOUNT_NONE, SETUP_AMOUNT_LOTS);
            }
            switch (s_setup_skill) {
            case SETUP_SKILL_EASIEST:
                g_opponent_skill = 0.0f;
                break;
            case SETUP_SKILL_EASY:
                g_opponent_skill = 0.25f;
                break;
            case SETUP_SKILL_TOUGHER:
                g_opponent_skill = 0.75f;
                break;
            case SETUP_SKILL_TOUGHEST:
                g_opponent_skill = 1.0f;
                break;
            case SETUP_SKILL_AVERAGE:
            default:
                g_opponent_skill = 0.5f;
                break;
            }
            switch (s_setup_opponents) {
            case SETUP_OPPONENTS_FEW:
                g_noncop_count = 5;
                break;
            case SETUP_OPPONENTS_SOME:
                g_noncop_count = 8;
                break;
            case SETUP_OPPONENTS_LOTS:
                if (g_low_memory) {
                    g_noncop_count = 10;
                } else {
                    g_noncop_count = 11;
                }
                break;
            case 3:
                if (g_bike_pool_size > 12) {
                    g_noncop_count = 12;
                } else {
                    s_setup_opponents = SETUP_OPPONENTS_LOTS;
                    g_noncop_count = 2;
                }
                break;
            }
            switch (s_setup_cops) {
            case SETUP_AMOUNT_NONE:
                g_cop_count = 0;
                g_cops_per_km = 0.0f;
                break;
            case SETUP_AMOUNT_FEW:
                g_cop_count = 1;
                g_cops_per_km = 0.2f;
                break;
            case SETUP_AMOUNT_SOME:
                g_cop_count = 2;
                g_cops_per_km = 0.25f;
                break;
            case SETUP_AMOUNT_LOTS:
                g_cop_count = 3;
                g_cops_per_km = 1.0f;
                break;
            }
            if (g_noncop_count + g_cop_count > g_bike_pool_size) {
                g_cop_count = g_bike_pool_size - g_noncop_count;
            }
            switch (s_setup_peds) {
            case SETUP_AMOUNT_NONE:
                g_peds_per_km = 0.0f;
                break;
            case SETUP_AMOUNT_FEW:
                g_peds_per_km = 1.0f;
                break;
            case SETUP_AMOUNT_SOME:
                g_peds_per_km = !g_low_memory ? 2.5f : 1.5f;
                break;
            case SETUP_AMOUNT_LOTS:
                if (g_low_memory) {
                    g_peds_per_km = 2.25f;
                } else {
                    g_peds_per_km = 3.0f;
                }
                break;
            }
            switch (s_setup_traffic) {
            case SETUP_AMOUNT_NONE:
                g_traffic_per_km = 0.0f;
                break;
            case SETUP_AMOUNT_FEW:
                g_traffic_per_km = 1.5f;
                break;
            case SETUP_AMOUNT_SOME:
                g_traffic_per_km = !g_low_memory ? 5.0f : 2.5f;
                break;
            case SETUP_AMOUNT_LOTS:
                if (g_low_memory) {
                    g_traffic_per_km = 4.0f;
                } else {
                    g_traffic_per_km = 9.0f;
                }
                break;
            }
            if (g_cur_level >= LEVEL_SCOOTER) {
                if (g_cur_level == LEVEL_SCOOTER) {
                    g_race_setup.type = PROFILE_TYPE_SCOOTER;
                    g_race_setup.level = g_cur_level;
                    g_race_setup.mode = GAME_MODE_THRASH;
                    g_race_setup.track = g_scooter_tracks[g_race_index];
                } else if (g_cur_level == LEVEL_INSANITY) {
                    g_race_setup.type = PROFILE_TYPE_INSANITY;
                    g_race_setup.level = g_cur_level;
                    g_race_setup.mode = GAME_MODE_THRASH;
                    g_race_setup.track = g_insanity_tracks[g_race_index];
                } else if (g_cur_level == LEVEL_COP_MODE) {
                    g_race_setup.type = PROFILE_TYPE_LEVEL_5;
                    g_race_setup.level = g_cur_level;
                    g_race_setup.mode = GAME_MODE_COP;
                    g_race_setup.track = g_cop_mode_tracks[g_race_index];
                }
            } else {
                g_race_setup = g_level_races[g_cur_level][g_race_index];
            }
            g_track_index = g_race_track = g_race_setup.track;
            g_track_length = RR_routeLength(&g_routes[g_track_index]);
            RR_strCopyN(g_track_name, g_routes[g_track_index].name, 0x18);
            s_track_map_stale = 1;
            s_setup_changed = SETUP_CHANGED_NO;
            g_race_shown = g_race_index;
            g_race_setup.traffic_per_km = g_traffic_per_km;
            g_race_setup.peds_per_km = g_peds_per_km;
            g_race_setup.cops_per_km = g_cops_per_km;
        }
        if (g_menu_input[0] & MENU_INPUT_UP) {
            g_menu_cursor--;
        } else if (g_menu_input[0] & MENU_INPUT_DOWN) {
            g_menu_cursor++;
        }
        g_menu_cursor = RR_wrapI(g_menu_cursor, 0, 7);
        RR_menuSlideUpdate();
        if (g_menu_cursor >= 2) {
            s_setup_slide -= s_setup_slide * s_setup_slide_rate;
            if (s_setup_slide < 0.001f) {
                s_setup_slide = 0.0f;
            }
        } else {
            s_setup_slide += s_setup_slide_rate;
            if (s_setup_slide > 1.0f) {
                s_setup_slide = 1.0f;
            }
        }
        x = y = top = 0.0f;
        for (i = 0; g_menu_cursor < 2 ? i < 3 : s_setup_lines[i].text != NULL; i++) {
            p = &s_setup_lines[i];
            if (p->x > 0.0f) {
                x = p->x;
            } else {
                x -= p->x;
            }
            if (p->y > 0.0f) {
                y = p->y;
            } else {
                y -= p->y;
            }
            if (i >= 3) {
                lx = x + s_setup_slide_x * s_setup_slide;
            } else {
                lx = x + s_menu_slide_x_max * s_menu_slide;
            }
            buf[0] = 0;
            switch (i) {
            case 0:
                sprintf(buf, "%s", s_level_choices[s_level_choice].name);
                break;
            case 1:
                sprintf(buf, "%d", g_race_index + 1);
                break;
            case 2:
                break;
            case 3:
                switch (s_setup_skill) {
                case SETUP_SKILL_EASIEST:
                    RR_strCopy(buf, "Easiest Opponents");
                    break;
                case SETUP_SKILL_EASY:
                    RR_strCopy(buf, "Easy Opponents");
                    break;
                case SETUP_SKILL_AVERAGE:
                    RR_strCopy(buf, "Average Opponents");
                    break;
                case SETUP_SKILL_TOUGHER:
                    RR_strCopy(buf, "Tougher Opponents");
                    break;
                case SETUP_SKILL_TOUGHEST:
                    RR_strCopy(buf, "Toughest Opponents");
                    break;
                }
                break;
            case 4:
                switch (s_setup_opponents) {
                case SETUP_OPPONENTS_FEW:
                    RR_strCopy(buf, "A Few Opponents");
                    break;
                case SETUP_OPPONENTS_SOME:
                    RR_strCopy(buf, "Some Opponents");
                    break;
                case SETUP_OPPONENTS_LOTS:
                    RR_strCopy(buf, "Lots of Opponents");
                    break;
                }
                break;
            case 5:
                switch (s_setup_cops) {
                case SETUP_AMOUNT_NONE:
                    RR_strCopy(buf, "No Cops");
                    break;
                case SETUP_AMOUNT_FEW:
                    RR_strCopy(buf, "A Few Cops");
                    break;
                case SETUP_AMOUNT_SOME:
                    RR_strCopy(buf, "Some Cops");
                    break;
                case SETUP_AMOUNT_LOTS:
                    RR_strCopy(buf, "Too Many Cops");
                    break;
                }
                break;
            case 6:
                switch (s_setup_traffic) {
                case SETUP_AMOUNT_NONE:
                    RR_strCopy(buf, "No Traffic");
                    break;
                case SETUP_AMOUNT_FEW:
                    RR_strCopy(buf, "Light Traffic");
                    break;
                case SETUP_AMOUNT_SOME:
                    RR_strCopy(buf, "Normal Traffic");
                    break;
                case SETUP_AMOUNT_LOTS:
                    RR_strCopy(buf, "Heavy Traffic");
                    break;
                }
                break;
            case 7:
                switch (s_setup_peds) {
                case SETUP_AMOUNT_NONE:
                    RR_strCopy(buf, "No Pedestrians");
                    break;
                case SETUP_AMOUNT_FEW:
                    RR_strCopy(buf, "A Few Pedestrians");
                    break;
                case SETUP_AMOUNT_SOME:
                    RR_strCopy(buf, "Some Pedestrians");
                    break;
                case SETUP_AMOUNT_LOTS:
                    RR_strCopy(buf, "Lots of Pedestrians");
                    break;
                }
                break;
            }
            if (i != g_menu_cursor) {
                RR_colorCopy(color, p->color);
            } else {
                RR_colorCopy(color, p->cursor_color);
            }
            if (p->text[0]) {
                RR_textDraw(p->text, lx, y, color, p->font, p->scale);
            }
            if (buf[0]) {
                vx = p->value_x > 0.0f ? p->value_x : lx - p->value_x;
                vy = p->value_y > 0.0f ? p->value_y : y - p->value_y;
                RR_textDraw(buf, vx, vy, color, p->font, p->scale);
            }
        }
        if (g_menu_cursor < 2) {
            y = 178.0f;
            RR_textDraw(g_track_name, 44.0f, y, g_menu_text_color, FONT_SMALL_2, 1.0f);
            top = y - 3.0f;
            y += 16.0f;
            sprintf(buf, "Race length: %.2f km", g_track_length * 0.001f);
            RR_textDraw(buf, 44.0f, y, g_menu_text_color, FONT_SMALL_2, 1.0f);
            y += 16.0f;
            RR_boxQueue(sx * 40.0f, sy * top, 148.0f, sy * (y - top + 3.0f), g_panel_color);
        }
        RR_trackPreviewDraw();
        RR_buttonHintsDraw(0, " BACK", " DONE");
        if (g_menu_input[0] & MENU_INPUT_B) {
            RR_menuMapFree();
            RR_stateRequest(g_state_links[GAME_STATE_RACE_SETUP].alt);
            g_menu_cursor = 0;
            s_setup_changed = SETUP_CHANGED_CLAMP;
            s_setup_slide = 1.0f;
            s_menu_slide = 1.0f;
        } else if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
            RR_menuMapFree();
            s_setup_page = SETUP_PAGE_BIKE;
            g_menu_cursor = 0;
            g_skin_picked[0] = 0;
            s_setup_changed = SETUP_CHANGED_CLAMP;
            s_setup_slide = 1.0f;
            s_menu_slide = 1.0f;
        }
        break;
    case SETUP_PAGE_BIKE:
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_THRASH_PANEL, sx * 195.0f, sy * 143.0f, s_backdrop_z, 0, 0, sx, sy, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                      SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
        if (g_menu_input[0] & MENU_INPUT_RIGHT) {
            s_setup_changed = SETUP_CHANGED_CLAMP;
            g_shop_cursor++;
        } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
            s_setup_changed = SETUP_CHANGED_CLAMP;
            g_shop_cursor--;
        }
        if (g_menu_input[0] & MENU_INPUT_UP) {
            g_skin_picked[0] = 1;
            s_setup_changed = SETUP_CHANGED_WRAP;
            g_picked_skins[0]++;
        } else if (g_menu_input[0] & MENU_INPUT_DOWN) {
            g_skin_picked[0] = 1;
            s_setup_changed = SETUP_CHANGED_WRAP;
            g_picked_skins[0]--;
        }
        if (s_setup_changed != SETUP_CHANGED_NO) {
            if (s_setup_changed == SETUP_CHANGED_CLAMP) {
                g_shop_cursor = RR_clampI(g_shop_cursor, 0, g_shop_bike_counts[g_cur_level] - 1);
                if (g_cheats[CHEAT_COP_MODE]) {
                    g_picked_skins[0] = RR_clampI(g_picked_skins[0], SKIN_SPORT_MALE_FIRST, SKIN_COP_LAST);
                } else {
                    g_picked_skins[0] = RR_clampI(g_picked_skins[0], SKIN_SPORT_MALE_FIRST, SKIN_COP_FIRST - 1);
                }
            } else {
                g_shop_cursor = RR_wrapI(g_shop_cursor, 0, g_shop_bike_counts[g_cur_level] - 1);
                if (g_cheats[CHEAT_COP_MODE]) {
                    g_picked_skins[0] = RR_wrapI(g_picked_skins[0], SKIN_SPORT_MALE_FIRST, SKIN_COP_LAST);
                } else {
                    g_picked_skins[0] = RR_wrapI(g_picked_skins[0], SKIN_SPORT_MALE_FIRST, SKIN_COP_FIRST - 1);
                }
            }
            g_shop_bike = g_shop_bikes[g_cur_level][g_shop_cursor];
            g_picked_bikes[0] = g_shop_bike.bike;
            g_racer_bikes[0] = g_shop_bike.bike;
            if (g_skin_picked[0] == 0) {
                g_picked_skins[0] = s_default_skins[g_shop_bike.bike];
            }
        }
        g_riders->weapon_node = NULL;
        g_racer_skins[0] = g_picked_skins[0];
        if (RR_menuMapFree()) {
            if (g_bike_insts != NULL) {
                RR_instListFree(g_bike_insts);
                g_bike_insts = NULL;
            }
            if (g_rider_insts != NULL) {
                RR_instListFree(g_rider_insts);
                g_rider_insts = NULL;
            }
            RR_instAddMenuRider(g_riders, 0, g_picked_skins[0], g_shop_bike.bike);
            if (RR_instAddMenuBike(g_bikes, 0, g_shop_bike.bike)) {
                RR_bikeLineupDraw(1, &s_setup_preview_pos, s_setup_preview_dist);
            }
        }
        RR_bikeStatsDraw(40.0f, 56.0f);
        RR_buttonHintsDraw(0, " BACK", " RACE");
        if (g_menu_input[0] & MENU_INPUT_B) {
            s_setup_page = SETUP_PAGE_OPTIONS;
            g_menu_cursor = 0;
            s_setup_changed = SETUP_CHANGED_CLAMP;
            RR_menuSlideStart();
        } else if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
            RR_instsFreeAll();
            s_setup_page = SETUP_PAGE_OPTIONS;
            RR_stateRequest(GAME_STATE_SINGLE_LOAD);
            g_menu_cursor = 0;
            s_setup_changed = SETUP_CHANGED_CLAMP;
            RR_menuSlideStart();
        }
        break;
    }
}

// GAME_STATE_GAME_SELECT: "New Game" and "Load Game" with the six save slots, or what is wrong with the
// Controller Pak (missing, changed, or corrupted: A repairs it).
void RR_gameSelectRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    f32 y = 54.0f;
    s32 err;
    s32 i;
    f32 top;
    u8 color[4];
    char buf[40];
    s32 level;
    s32 money;

    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_HEADING, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_colorPulse(g_pulse_yellow, g_pulse_grey);
    if (g_menu_cursor == 0) {
        RR_colorCopy(color, g_pulse_color);
    } else {
        RR_colorCopy(color, g_menu_text_color);
    }
    RR_textDraw("New Game", 40.0f, y, color, FONT_LARGE, 1.0f);
    y += 24.0f;
    err = RR_pakScan();
    if (err == PAK_OK) {
        s32 full = 1;

        if (s_pak_repair != 0) {
            y += 8.0f;
            RR_textDraw("Repair Successful!", 43.0f, y, g_highlight_color, FONT_SMALL_2, 1.0f);
            y += 16.0f;
            RR_textDraw("A-Button to Continue", 43.0f, y, g_highlight_color, FONT_LARGE, 1.0f);
        } else {
            s_pak_repair = 0;
            RR_colorCopy(color, g_menu_text_color);
            RR_textDraw("Load Game", 40.0f, y, color, FONT_LARGE, 1.0f);
            y += 24.0f;
            for (i = 0; i < 6; i++) {
                u32 state = RR_saveSlotInfo(i, buf, &level, &money);

                switch (state) {
                case SAVE_SLOT_NO_ROOM:
                    break;
                case SAVE_SLOT_FREE:
                    sprintf(buf, "--- Empty ---");
                    full = 0;
                    break;
                case SAVE_SLOT_USED:
                    full = 0;
                    break;
                }
                if (i == g_menu_cursor - 1) {
                    RR_colorCopy(color, g_pulse_color);
                } else {
                    RR_colorCopy(color, g_menu_text_color);
                }
                if (state != SAVE_SLOT_NO_ROOM) {
                    RR_textDraw(buf, 48.0f, y, color, FONT_SMALL_2, 1.0f);
                }
                if (state == SAVE_SLOT_USED) {
                    sprintf(buf, "Level %d", level + 1);
                    RR_levelUnlock(level, 1);
                    RR_textDraw(buf, 150.0f, y, color, FONT_SMALL_2, 1.0f);
                    sprintf(buf, "$%d", money);
                    RR_textDraw(buf, 220.0f, y, color, FONT_SMALL_2, 1.0f);
                    y += 16.0f;
                }
                if (state == SAVE_SLOT_FREE) {
                    y += 16.0f;
                }
            }
            if (full) {
                sprintf(buf, "CONTROLLER PAK FULL");
                RR_textDraw(buf, 48.0f, y, g_highlight_color, FONT_SMALL_2, 1.0f);
                y += 16.0f;
                sprintf(buf, "GAME CANNOT BE SAVED");
                RR_textDraw(buf, 48.0f, y, g_highlight_color, FONT_SMALL_2, 1.0f);
                y += 16.0f;
                if (g_pak_pages_full) {
                    sprintf(buf, "1 PAGE NEEDED TO SAVE");
                } else {
                    sprintf(buf, "1 NOTE NEEDED TO SAVE");
                }
                RR_textDraw(buf, 48.0f, y, g_highlight_color, FONT_SMALL_2, 1.0f);
            }
            RR_buttonHintsDraw(0, " BACK", " DONE");
        }
    } else {
        if (s_pak_error_delay) {
            s_pak_error_delay--;
        }
        if (g_pak_error[0] != s_pak_error_shown) {
            s_pak_error_delay = 30;
            s_pak_error_shown = g_pak_error[0];
        }
        RR_colorCopy(color, s_disabled_color);
        RR_textDraw("Load Game", 40.0f, y, color, FONT_LARGE, 1.0f);
        y += 32.0f;
        RR_colorCopy(color, g_highlight_color);
        top = y;
        if (s_pak_error_delay == 0) {
            switch (err) {
            case -1:
            case PAK_ERROR_NO_PAK:
                RR_textDraw(s_pak_none_text, 43.0f, y, color, FONT_SMALL_2, 1.0f);
                y += 16.0f;
                RR_textDraw(s_pak_cannot_save_text, 43.0f, y, color, FONT_SMALL_2, 1.0f);
                y += 16.0f;
                RR_textDraw("To Save Insert Controller Pak Now", 43.0f, y, color, FONT_SMALL_2, 1.0f);
                y += 16.0f;
                s_pak_repair = 0;
                break;
            case PAK_ERROR_NEW_PAK:
                RR_textDraw(s_pak_new_text, 43.0f, y, color, FONT_SMALL_2, 1.0f);
                y += 16.0f;
                RR_textDraw("A-Button to Continue", 43.0f, y, color, FONT_SMALL_2, 1.0f);
                y += 16.0f;
                s_pak_repair = 0;
                break;
            case PAK_ERROR_INVALID:
            case PAK_ERROR_ID_BROKEN:
            default:
                RR_textDraw(s_pak_corrupted_text, 43.0f, y, color, FONT_SMALL_2, 1.0f);
                y += 16.0f;
                if (s_pak_repair == 0) {
                    RR_textDraw("A-Button Repairs", 43.0f, y, color, FONT_SMALL_2, 1.0f);
                    y += 16.0f;
                    RR_textDraw("(Saved Data May Be Lost!)", 43.0f, y, color, FONT_SMALL_2, 1.0f);
                    y += 16.0f;
                    RR_textDraw("B-Button to Continue", 43.0f, y, color, FONT_SMALL_2, 1.0f);
                    y += 16.0f;
                    RR_textDraw("without saving", 43.0f, y, color, FONT_SMALL_2, 1.0f);
                    y += 16.0f;
                } else if (s_pak_repair < 2) {
                    RR_textDraw("Repair Failed!", 43.0f, y, color, FONT_SMALL_2, 1.0f);
                    y += 16.0f;
                    RR_textDraw("B-Button to Continue", 43.0f, y, color, FONT_SMALL_2, 1.0f);
                    y += 16.0f;
                    RR_textDraw("without saving", 43.0f, y, color, FONT_SMALL_2, 1.0f);
                    y += 16.0f;
                } else {
                    RR_textDraw("Attempting Repair", 43.0f, y, color, FONT_SMALL_2, 1.0f);
                    y += 16.0f;
                }
                break;
            }
            RR_boxQueue(40.0f, top - 3.0f, 233.0f, y - top + 3.0f, g_panel_color);
            if (err != PAK_ERROR_ID_BROKEN && err != PAK_ERROR_INVALID) {
                RR_buttonHintsDraw(0, " BACK", " FWD");
            }
        }
    }
    if (s_pak_repair > 1) {
        s_pak_repair--;
    }
    if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
        if (err == PAK_ERROR_NO_PAK) {
            s_pak_repair = 0;
            RR_playerInfoReset(&g_player_info);
            RR_strCopy(g_player_info.name, "Player 1");
            g_player_info.money = 2000;
            g_player_info.gang = GANG_NONE;
            RR_stateRequest(GAME_STATE_NAME_ENTRY);
        } else if (err == PAK_ERROR_ID_BROKEN || err == PAK_ERROR_INVALID) {
            if (s_pak_repair == 0) {
                s_pak_repair = 15;
                RR_sfxNotice();
                RR_pakReinit();
            }
        } else if (err == PAK_OK) {
            if (s_pak_repair != 0) {
                s_pak_repair = 0;
            } else if (g_menu_cursor == 0) {
                RR_playerInfoReset(&g_player_info);
                RR_strCopy(g_player_info.name, "Player 1");
                g_player_info.money = 2000;
                g_player_info.gang = GANG_NONE;
                RR_stateRequest(GAME_STATE_NAME_ENTRY);
            } else if (g_menu_cursor > 0 && g_has_controller_pak[0]) {
                RR_saveRead(g_menu_cursor - 1, &g_player_info);
                RR_stateRequest(GAME_STATE_RACE_SELECT);
            }
        } else {
            RR_pakDetect();
        }
        g_menu_cursor = 0;
    } else if (g_menu_input[0] & MENU_INPUT_B) {
        if (err == PAK_ERROR_ID_BROKEN || err == PAK_ERROR_INVALID) {
            s_pak_repair = 0;
            RR_playerInfoReset(&g_player_info);
            RR_strCopy(g_player_info.name, "Player 1");
            g_player_info.money = 2000;
            g_player_info.gang = GANG_NONE;
            RR_stateRequest(GAME_STATE_NAME_ENTRY);
        } else {
            RR_stateRequest(g_state_links[GAME_STATE_GAME_SELECT].alt);
            g_menu_cursor = 0;
        }
    }
    if (g_menu_input[0] & MENU_INPUT_UP) {
        g_menu_cursor--;
        g_menu_cursor = RR_wrapI(g_menu_cursor, 0, 6);
        if (g_menu_cursor > 0) {
            while (1) {
                if (RR_saveSlotInfo(g_menu_cursor - 1, buf, &level, &money) == SAVE_SLOT_USED) {
                    return;
                }
                g_menu_cursor--;
                g_menu_cursor = RR_wrapI(g_menu_cursor, 0, 6);
                if (g_menu_cursor <= 0) {
                    return;
                }
            }
        }
    } else if (g_menu_input[0] & MENU_INPUT_DOWN) {
        g_menu_cursor++;
        g_menu_cursor = RR_wrapI(g_menu_cursor, 0, 6);
        if (g_menu_cursor > 0) {
            while (1) {
                if (RR_saveSlotInfo(g_menu_cursor - 1, buf, &level, &money) == SAVE_SLOT_USED) {
                    return;
                }
                g_menu_cursor++;
                g_menu_cursor = RR_wrapI(g_menu_cursor, 0, 6);
                if (g_menu_cursor <= 0) {
                    return;
                }
            }
        }
    }
}

// The lines of MULTI_PAGE_GAME and MULTI_PAGE_RACE.
static MenuLine s_multi_game_lines[] = {
    {"Game Type:", 40.0f, 60.0f, -88.0f, 0.0f, g_menu_text_color, g_pulse_color, 1.0f, FONT_LARGE},
    {"Players:", 0.0f, -24.0f, -88.0f, 0.0f, g_menu_text_color, g_pulse_color, 1.0f, FONT_LARGE},
    {NULL, 0.0f, 0.0f, 0.0f, 0.0f, g_menu_text_color, g_pulse_color, 0.83f, FONT_LARGE},
};
static MenuLine s_multi_race_lines[] = {
    {"Level:", 40.0f, 60.0f, -64.0f, 0.0f, g_menu_text_color, g_pulse_color, 1.0f, FONT_LARGE},
    {"Race:", 0.0f, -24.0f, -64.0f, 0.0f, g_menu_text_color, g_pulse_color, 1.0f, FONT_LARGE},
    {"Options", 0.0f, -24.0f, -64.0f, 0.0f, g_menu_text_color, g_pulse_color, 1.0f, FONT_LARGE},
    {"", 0.0f, -24.0f, -8.0f, 0.0f, g_menu_text_color, g_pulse_color, 0.75f, FONT_LARGE},
    {"", 0.0f, -16.0f, -8.0f, 0.0f, g_menu_text_color, g_pulse_color, 0.75f, FONT_LARGE},
    {"", 0.0f, -16.0f, -8.0f, 0.0f, g_menu_text_color, g_pulse_color, 0.75f, FONT_LARGE},
    {"", 0.0f, -16.0f, -8.0f, 0.0f, g_menu_text_color, g_pulse_color, 0.75f, FONT_LARGE},
    {"", 0.0f, -16.0f, -8.0f, 0.0f, g_menu_text_color, g_pulse_color, 0.75f, FONT_LARGE},
    {NULL, 0.0f, 0.0f, 0.0f, 0.0f, g_menu_text_color, g_pulse_color, 0.83f, FONT_LARGE},
};

// What the kinds of game are about.
static char *s_help_thrash[] = {
    "Just like thrash mode. Finish first,",
    "by any means necessary.",
    NULL,
};
static char *s_help_laps[] = {
    "Special arena tracks,",
    "for more dangerous racing.",
    NULL,
};
static char *s_help_tag[] = {
    "First player to three points wins.",
    "Crash 'IT' for a point.",
    "If you are 'IT', crashing",
    "anyone else makes them 'IT'.",
    NULL,
};
static char *s_help_deathmatch[] = {
    "First player to seven points wins.",
    "Complete a lap for a point.",
    "Knock off other players to gain",
    "points.",
    NULL,
};
static char *s_help_ped_hunt[] = {
    "Run over pedestrians for points.",
    "When the first player finishes,",
    "the highest point total wins.",
    NULL,
};

s32 g_multi_page = MULTI_PAGE_GAME;
static s32 s_multi_player_state[4] = {MULTI_PLAYER_PICKING, MULTI_PLAYER_OUT, MULTI_PLAYER_OUT, MULTI_PLAYER_OUT};
static s32 s_multi_bike_cursor[4] = {0, 0, 0, 0};       // bike shown, index in the level's list
static s32 s_unused_8009EF4C[4] = {-1, -1, -1, -1};
s32 g_multi_players = 2;
static s8 s_multi_line_enabled[7] = {1, 1, 1, 1, 1, 1, 1};  // which of s_multi_race_lines from the third on can be changed

// Vs. mode setup: the type of game and the number of players, the race's options, and each player's
// bike and skin.
void RR_multiSetupRender(void) {
    s32 dir = -1;
    s32 all_loaded = 1;
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    f32 x = 0.0f;
    f32 y = 0.0f;
    u8 color[4];
    u8 buf[24];
    Vec3f pos;
    s32 i;
    s32 j;
    f32 line_x;
    f32 value_x;
    f32 value_y;
    f32 top;
    char **help;
    MenuLine *line;

    if (g_cheats[CHEAT_ALL_LEVELS]) {
        for (i = 0; i < 15; i++) {
            g_levels_unlocked[i] = 1;
        }
        g_cheats[CHEAT_COP_MODE] = 1;
    } else if (g_cheats[CHEAT_COP_MODE]) {
        RR_levelUnlock(LEVEL_COP_MODE, 0);
        RR_levelUnlock(LEVEL_5, 1);
    } else if (g_cheats[CHEAT_INSANITY]) {
        RR_levelUnlock(LEVEL_INSANITY, 0);
        RR_levelUnlock(LEVEL_5, 1);
    } else if (g_cheats[CHEAT_SCOOTER]) {
        RR_levelUnlock(LEVEL_SCOOTER, 1);
    } else if (g_cheats[CHEAT_LEVEL_5]) {
        RR_levelUnlock(LEVEL_5, 1);
    } else if (g_cheats[CHEAT_LEVEL_4]) {
        RR_levelUnlock(LEVEL_4, 1);
    } else if (g_cheats[CHEAT_LEVEL_3]) {
        RR_levelUnlock(LEVEL_3, 1);
    } else if (g_cheats[CHEAT_LEVEL_2]) {
        RR_levelUnlock(LEVEL_2, 1);
    }
    pos.x = 0.0f;
    pos.y = 0.0f;
    pos.z = 0.0f;
    RR_colorPulse(g_pulse_yellow, g_pulse_grey);
    switch (g_multi_page) {
    case MULTI_PAGE_GAME:
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_MULTI_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                      SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_FARTHEST | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
        switch (g_menu_cursor) {
        case 0:
            if (g_menu_input[0] & MENU_INPUT_RIGHT) {
                g_game_mode++;
                s_setup_changed = SETUP_CHANGED_CLAMP;
            } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
                g_game_mode--;
                s_setup_changed = SETUP_CHANGED_CLAMP;
            }
            break;
        case 1:
            if (g_menu_input[0] & MENU_INPUT_RIGHT) {
                s_setup_changed = SETUP_CHANGED_CLAMP;
                g_multi_players++;
            } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
                s_setup_changed = SETUP_CHANGED_CLAMP;
                g_multi_players--;
            }
            break;
        }
        if (!(g_cont_pattern & 2)) {
            g_multi_players = RR_clampI(g_multi_players, 1, 1);
        }
        if (!(g_cont_pattern & 4)) {
            g_multi_players = RR_clampI(g_multi_players, 1, 2);
        }
        if (!(g_cont_pattern & 8)) {
            g_multi_players = RR_clampI(g_multi_players, 1, 3);
        }
        if (s_setup_changed != SETUP_CHANGED_NO) {
            if (s_setup_changed == SETUP_CHANGED_CLAMP) {
                g_game_mode = RR_clampI(g_game_mode, GAME_MODE_THRASH, GAME_MODE_TAG);
                if (g_game_mode != GAME_MODE_PED_HUNT) {
                    g_multi_players = RR_clampI(g_multi_players, 1, MAX_PLAYERS);
                } else {
                    g_multi_players = RR_clampI(g_multi_players, 1, 2);
                }
            } else {
                g_game_mode = RR_wrapI(g_game_mode, GAME_MODE_THRASH, GAME_MODE_TAG);
                if (g_game_mode != GAME_MODE_PED_HUNT) {
                    g_multi_players = RR_clampI(g_multi_players, 1, MAX_PLAYERS);
                } else {
                    g_multi_players = RR_clampI(g_multi_players, 1, 2);
                }
            }
            if (!(g_cont_pattern & 2)) {
                g_multi_players = RR_clampI(g_multi_players, 1, 1);
            }
            if (!(g_cont_pattern & 4)) {
                g_multi_players = RR_clampI(g_multi_players, 1, 2);
            }
            if (!(g_cont_pattern & 8)) {
                g_multi_players = RR_clampI(g_multi_players, 1, 3);
            }
            for (i = 0; i < 6; i++) {
                s_multi_line_enabled[i] = 1;
            }
            switch (g_game_mode) {
            case GAME_MODE_THRASH:
                s_preview_track_map = 1;
                s_multi_skill = SETUP_SKILL_AVERAGE;
                s_multi_opponents = 1;
                s_multi_cops = SETUP_AMOUNT_NONE;
                s_multi_line_enabled[3] = 0;
                s_multi_traffic = 1;
                s_multi_peds = SETUP_AMOUNT_NONE;
                s_multi_line_enabled[5] = 0;
                break;
            case GAME_MODE_1_LAP:
                s_preview_track_map = 0;
                s_multi_skill = SETUP_SKILL_AVERAGE;
                s_multi_opponents = 1;
                s_multi_cops = SETUP_AMOUNT_NONE;
                s_multi_line_enabled[3] = 0;
                s_multi_traffic = 0;
                s_multi_line_enabled[4] = 0;
                s_multi_peds = SETUP_AMOUNT_NONE;
                s_multi_line_enabled[5] = 0;
                break;
            case GAME_MODE_3_LAPS:
                s_preview_track_map = 0;
                s_multi_skill = SETUP_SKILL_AVERAGE;
                s_multi_opponents = 1;
                s_multi_cops = SETUP_AMOUNT_NONE;
                s_multi_line_enabled[3] = 0;
                s_multi_traffic = 0;
                s_multi_line_enabled[4] = 0;
                s_multi_peds = SETUP_AMOUNT_NONE;
                s_multi_line_enabled[5] = 0;
                break;
            case GAME_MODE_7_LAPS:
                s_preview_track_map = 0;
                s_multi_skill = SETUP_SKILL_AVERAGE;
                s_multi_opponents = 1;
                s_multi_cops = SETUP_AMOUNT_NONE;
                s_multi_line_enabled[3] = 0;
                s_multi_traffic = 0;
                s_multi_line_enabled[4] = 0;
                s_multi_peds = SETUP_AMOUNT_NONE;
                s_multi_line_enabled[5] = 0;
                break;
            case GAME_MODE_TAG:
                s_preview_track_map = 0;
                s_multi_skill = SETUP_SKILL_AVERAGE;
                if (g_multi_players == 1) {
                    s_multi_opponents = 1;
                    s_multi_line_enabled[2] = 0;
                } else {
                    s_multi_opponents = 0;
                }
                s_multi_cops = SETUP_AMOUNT_NONE;
                s_multi_line_enabled[3] = 0;
                s_multi_traffic = 0;
                s_multi_line_enabled[4] = 0;
                s_multi_peds = SETUP_AMOUNT_NONE;
                s_multi_line_enabled[5] = 0;
                break;
            case GAME_MODE_PED_HUNT:
                s_preview_track_map = 1;
                s_multi_skill = SETUP_SKILL_AVERAGE;
                s_multi_opponents = 1;
                s_multi_cops = SETUP_AMOUNT_NONE;
                s_multi_line_enabled[3] = 0;
                s_multi_traffic = 0;
                s_multi_line_enabled[4] = 0;
                s_multi_peds = SETUP_AMOUNT_LOTS;
                s_multi_line_enabled[5] = 0;
                break;
            case GAME_MODE_DEATHMATCH:
                s_preview_track_map = 0;
                s_multi_skill = SETUP_SKILL_AVERAGE;
                if (g_multi_players == 1) {
                    s_multi_opponents = 1;
                    s_multi_line_enabled[2] = 0;
                } else {
                    s_multi_opponents = 0;
                }
                s_multi_cops = SETUP_AMOUNT_NONE;
                s_multi_line_enabled[3] = 0;
                s_multi_traffic = 0;
                s_multi_line_enabled[4] = 0;
                s_multi_peds = SETUP_AMOUNT_NONE;
                s_multi_line_enabled[5] = 0;
                break;
            }
            s_setup_changed = SETUP_CHANGED_NO;
        }
        if (g_menu_input[0] & MENU_INPUT_UP) {
            g_menu_cursor--;
        } else if (g_menu_input[0] & MENU_INPUT_DOWN) {
            g_menu_cursor++;
        }
        g_menu_cursor = RR_wrapI(g_menu_cursor, 0, 1);
        RR_menuSlideUpdate();
        for (i = 0; s_multi_game_lines[i].text != NULL; i++) {
            line = &s_multi_game_lines[i];
            if (line->x > 0.0f) {
                x = line->x;
            } else {
                x -= line->x;
            }
            if (line->y > 0.0f) {
                y = line->y;
            } else {
                y -= line->y;
            }
            line_x = x + s_menu_slide_x_max * s_menu_slide;
            buf[0] = 0;
            switch (i) {
            case 0:
                sprintf(buf, g_mode_names[g_game_mode]);
                break;
            case 1:
                sprintf(buf, "%d", g_multi_players);
                break;
            }
            if (i != g_menu_cursor) {
                RR_colorCopy(color, line->color);
            } else {
                RR_colorCopy(color, line->cursor_color);
            }
            if (line->text[0]) {
                RR_textDraw(line->text, line_x, y, color, line->font, line->scale);
            }
            if (buf[0]) {
                value_x = line->value_x > 0.0f ? line->value_x + s_menu_slide_x_max * s_menu_slide : line_x - line->value_x;
                value_y = line->value_y > 0.0f ? line->value_y : y - line->value_y;
                RR_textDraw(buf, value_x, value_y, color, line->font, line->scale);
            }
        }
        switch (g_game_mode) {
        case GAME_MODE_1_LAP:
        case GAME_MODE_3_LAPS:
        case GAME_MODE_7_LAPS:
            help = s_help_laps;
            break;
        case GAME_MODE_TAG:
            help = s_help_tag;
            break;
        case GAME_MODE_PED_HUNT:
            help = s_help_ped_hunt;
            break;
        case GAME_MODE_DEATHMATCH:
            help = s_help_deathmatch;
            break;
        case GAME_MODE_THRASH:
        default:
            help = s_help_thrash;
            break;
        }
        x = 44.0f;
        y = 126.0f;
        top = y;
        for (i = 0; help[i] != NULL; i++) {
            RR_textDrawEx(help[i], x * sx, top * sy, g_menu_text_color[0], g_menu_text_color[1], g_menu_text_color[2],
                          g_menu_text_color[3], 0, 0, 0, 0, FONT_SMALL_2, 0, 1, 1.0f);
            top += 14.0f;
        }
        RR_boxQueue(x - 4.0f, y - 4.0f, 241.0f, top - y + 9.0f, g_panel_color);
        RR_buttonHintsDraw(0, " BACK", " DONE");
        if (g_menu_input[0] & MENU_INPUT_B) {
            RR_stateRequest(g_state_links[GAME_STATE_MULTI_SETUP].alt);
            g_menu_cursor = 1;
            s_setup_changed = SETUP_CHANGED_CLAMP;
            RR_menuSlideStart();
        } else if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
            g_multi_page = MULTI_PAGE_RACE;
            g_menu_cursor = 0;
            s_setup_changed = SETUP_CHANGED_CLAMP;
            RR_menuSlideStart();
        }
        break;
    case MULTI_PAGE_RACE:
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_MULTI_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                      SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_FARTHEST | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
        switch (g_menu_cursor) {
        case 0:
            if (g_menu_input[0] & MENU_INPUT_RIGHT) {
                g_cur_level++;
                dir = 1;
                s_setup_changed = SETUP_CHANGED_CLAMP;
            } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
                g_cur_level--;
                dir = -1;
                s_setup_changed = SETUP_CHANGED_CLAMP;
            }
            break;
        case 1:
            if (g_menu_input[0] & MENU_INPUT_RIGHT) {
                s_setup_changed = SETUP_CHANGED_WRAP;
                g_race_index++;
            } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
                s_setup_changed = SETUP_CHANGED_WRAP;
                g_race_index--;
            }
            break;
        case 2:
            break;
        case 3:
            if (g_menu_input[0] & MENU_INPUT_RIGHT) {
                s_setup_changed = SETUP_CHANGED_CLAMP;
                s_multi_skill++;
            } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
                s_setup_changed = SETUP_CHANGED_CLAMP;
                s_multi_skill--;
            }
            break;
        case 4:
            if (g_menu_input[0] & MENU_INPUT_RIGHT) {
                s_setup_changed = SETUP_CHANGED_CLAMP;
                s_multi_opponents++;
            } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
                s_setup_changed = SETUP_CHANGED_CLAMP;
                s_multi_opponents--;
            }
            break;
        case 5:
            if (g_menu_input[0] & MENU_INPUT_RIGHT) {
                s_setup_changed = SETUP_CHANGED_CLAMP;
                s_multi_cops++;
            } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
                s_setup_changed = SETUP_CHANGED_CLAMP;
                s_multi_cops--;
            }
            break;
        case 6:
            if (g_menu_input[0] & MENU_INPUT_RIGHT) {
                s_setup_changed = SETUP_CHANGED_CLAMP;
                s_multi_traffic++;
            } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
                s_setup_changed = SETUP_CHANGED_CLAMP;
                s_multi_traffic--;
            }
            break;
        case 7:
            if (g_menu_input[0] & MENU_INPUT_RIGHT) {
                s_setup_changed = SETUP_CHANGED_CLAMP;
                s_multi_peds++;
            } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
                s_setup_changed = SETUP_CHANGED_CLAMP;
                s_multi_peds--;
            }
            break;
        }
        if (s_setup_changed != SETUP_CHANGED_NO) {
            if (s_setup_changed == SETUP_CHANGED_CLAMP) {
                if (g_game_mode == GAME_MODE_THRASH || g_game_mode == GAME_MODE_PED_HUNT) {
                    g_cur_level = RR_clampI(g_cur_level, LEVEL_1, LEVEL_INSANITY);
                    while (g_levels_unlocked[g_cur_level] == 0) {
                        g_cur_level += dir;
                        g_cur_level = RR_wrapI(g_cur_level, LEVEL_1, LEVEL_INSANITY);
                    }
                } else {
                    g_cur_level = RR_clampI(g_cur_level, LEVEL_ARENA_1, LEVEL_ARENA_LAST);
                    while (g_levels_unlocked[g_cur_level] == 0) {
                        g_cur_level += dir;
                        g_cur_level = RR_wrapI(g_cur_level, LEVEL_ARENA_1, LEVEL_ARENA_LAST);
                    }
                }
                g_race_index = RR_clampI(g_race_index, 0, g_level_race_counts[g_cur_level] - 1);
                s_multi_skill = RR_clampI(s_multi_skill, SETUP_SKILL_EASIEST, SETUP_SKILL_TOUGHEST);
                s_multi_opponents = RR_clampI(s_multi_opponents, 0, 1);
                s_multi_cops = RR_clampI(s_multi_cops, SETUP_AMOUNT_NONE, SETUP_AMOUNT_LOTS);
                s_multi_traffic = RR_clampI(s_multi_traffic, 0, 1);
                s_multi_peds = RR_clampI(s_multi_peds, SETUP_AMOUNT_NONE, SETUP_AMOUNT_LOTS);
            } else {
                if (g_game_mode == GAME_MODE_THRASH || g_game_mode == GAME_MODE_PED_HUNT) {
                    g_cur_level = RR_wrapI(g_cur_level, LEVEL_1, LEVEL_INSANITY);
                } else {
                    g_cur_level = RR_wrapI(g_cur_level, LEVEL_ARENA_1, LEVEL_ARENA_LAST);
                }
                g_race_index = RR_wrapI(g_race_index, 0, g_level_race_counts[g_cur_level] - 1);
                s_multi_skill = RR_wrapI(s_multi_skill, SETUP_SKILL_EASIEST, SETUP_SKILL_TOUGHEST);
                s_multi_opponents = RR_wrapI(s_multi_opponents, 0, 1);
                s_multi_cops = RR_wrapI(s_multi_cops, SETUP_AMOUNT_NONE, SETUP_AMOUNT_LOTS);
                s_multi_traffic = RR_wrapI(s_multi_traffic, 0, 1);
                s_multi_peds = RR_clampI(s_multi_peds, SETUP_AMOUNT_NONE, SETUP_AMOUNT_LOTS);
            }
            if (s_preview_track_map == 0) {
                s_preview_sprite = s_arena_sprites[g_race_index];
            }
            switch (s_multi_skill) {
            case SETUP_SKILL_EASIEST:
                g_opponent_skill = 0.0f;
                break;
            case SETUP_SKILL_EASY:
                g_opponent_skill = 0.25f;
                break;
            case SETUP_SKILL_TOUGHER:
                g_opponent_skill = 0.75f;
                break;
            case SETUP_SKILL_TOUGHEST:
                g_opponent_skill = 1.0f;
                break;
            case SETUP_SKILL_AVERAGE:
            default:
                g_opponent_skill = 0.5f;
                break;
            }
            g_player_count = g_multi_players;
            switch (s_multi_opponents) {
            case 0:
                g_noncop_count = g_multi_players;
                break;
            case 1:
                switch (g_multi_players) {
                case 0:
                case 1:
                    g_noncop_count = 9;
                    break;
                case 2:
                    g_noncop_count = 6;
                    break;
                case 3:
                case 4:
                default:
                    g_noncop_count = 4;
                    break;
                }
                if (g_noncop_count < g_player_count) {
                    g_noncop_count = g_player_count;
                }
                break;
            }
            g_cop_count = 0;
            g_cops_per_km = 0.0f;
            switch (s_multi_peds) {
            case SETUP_AMOUNT_NONE:
                g_peds_per_km = 0.0f;
                break;
            case SETUP_AMOUNT_FEW:
                g_peds_per_km = 1.0f;
                break;
            case SETUP_AMOUNT_SOME:
                if (g_bike_pool_size >= 14) {
                    g_peds_per_km = 3.0f;
                } else {
                    g_peds_per_km = 1.5f;
                }
                break;
            case SETUP_AMOUNT_LOTS:
                if (g_bike_pool_size >= 14) {
                    g_peds_per_km = 6.0f;
                } else {
                    g_peds_per_km = 2.0f;
                }
                break;
            }
            switch (s_multi_traffic) {
            case 0:
                g_traffic_per_km = 0.0f;
                break;
            case 1:
                if (g_player_count == 2) {
                    g_traffic_per_km = 2.0f;
                } else {
                    g_traffic_per_km = 1.0f;
                }
                break;
            }
            if (g_cur_level >= LEVEL_SCOOTER) {
                if (g_cur_level == LEVEL_SCOOTER) {
                    g_race_setup.type = PROFILE_TYPE_SCOOTER;
                    g_race_setup.level = g_cur_level;
                    g_race_setup.mode = GAME_MODE_THRASH;
                    g_race_setup.track = g_scooter_tracks[g_race_index];
                } else if (g_cur_level == LEVEL_INSANITY) {
                    g_race_setup.type = PROFILE_TYPE_INSANITY;
                    g_race_setup.level = g_cur_level;
                    g_race_setup.mode = GAME_MODE_THRASH;
                    g_race_setup.track = g_insanity_tracks[g_race_index];
                } else if (g_cur_level == LEVEL_COP_MODE) {
                    g_race_setup.type = PROFILE_TYPE_LEVEL_5;
                    g_race_setup.level = g_cur_level;
                    g_race_setup.mode = GAME_MODE_COP;
                    g_race_setup.track = g_cop_mode_tracks[g_race_index];
                } else if (g_cur_level >= LEVEL_ARENA_1) {
                    g_race_setup.type = PROFILE_TYPE_LEVEL_1;
                    g_race_setup.track = g_arena_tracks[g_race_index];
                }
            } else {
                g_race_setup = g_level_races[g_cur_level][g_race_index];
            }
            g_track_index = g_race_track = g_race_setup.track;
            g_track_length = RR_routeLength(&g_routes[g_track_index]);
            RR_strCopyN(g_track_name, g_routes[g_track_index].name, 0x18);
            s_track_map_stale = 1;
            s_setup_changed = SETUP_CHANGED_NO;
            g_race_shown = g_race_index;
            g_race_setup.traffic_per_km = g_traffic_per_km;
            g_race_setup.peds_per_km = g_peds_per_km;
            g_race_setup.cops_per_km = g_cops_per_km;
        }
        if (g_menu_input[0] & MENU_INPUT_UP) {
            g_menu_cursor--;
            g_menu_cursor = RR_wrapI(g_menu_cursor, 0, 7);
            while (g_menu_cursor >= 2 && !s_multi_line_enabled[g_menu_cursor - 2]) {
                g_menu_cursor--;
            }
        } else if (g_menu_input[0] & MENU_INPUT_DOWN) {
            g_menu_cursor++;
            g_menu_cursor = RR_wrapI(g_menu_cursor, 0, 7);
            while (g_menu_cursor >= 2 && g_menu_cursor < 8 && !s_multi_line_enabled[g_menu_cursor - 2]) {
                g_menu_cursor++;
                g_menu_cursor = RR_wrapI(g_menu_cursor, 0, 7);
            }
        }
        g_menu_cursor = RR_wrapI(g_menu_cursor, 0, 7);
        RR_menuSlideUpdate();
        for (i = 0; s_multi_race_lines[i].text != NULL; i++) {
            if (i == 2 && !s_multi_line_enabled[0]) {
                break;
            }
            if (i >= 3 && g_menu_cursor < 2) {
                break;
            }
            if (i >= 2 && !s_multi_line_enabled[i - 2]) {
                continue;
            }
            line = &s_multi_race_lines[i];
            if (line->x > 0.0f) {
                x = line->x;
            } else {
                x -= line->x;
            }
            if (line->y > 0.0f) {
                y = line->y;
            } else {
                y -= line->y;
            }
            line_x = x + s_menu_slide_x_max * s_menu_slide;
            buf[0] = 0;
            switch (i) {
            case 0:
                if (g_cur_level < LEVEL_ARENA_1) {
                    sprintf(buf, "%s", s_level_choices[g_cur_level].name);
                } else {
                    sprintf(buf, "%s", s_level_choices[g_cur_level - LEVEL_ARENA_1].name);
                }
                break;
            case 1:
                sprintf(buf, "%ld", g_race_index + 1);
                break;
            case 2:
                break;
            case 3:
                switch (s_multi_skill) {
                case SETUP_SKILL_EASIEST:
                    RR_strCopy(buf, "Easiest Opponents");
                    break;
                case SETUP_SKILL_EASY:
                    RR_strCopy(buf, "Easy Opponents");
                    break;
                case SETUP_SKILL_AVERAGE:
                    RR_strCopy(buf, "Average Opponents");
                    break;
                case SETUP_SKILL_TOUGHER:
                    RR_strCopy(buf, "Tougher Opponents");
                    break;
                case SETUP_SKILL_TOUGHEST:
                    RR_strCopy(buf, "Toughest Opponents");
                    break;
                }
                break;
            case 4:
                switch (s_multi_opponents) {
                case 0:
                    RR_strCopy(buf, "No CPU Opponents");
                    break;
                case 1:
                    RR_strCopy(buf, "CPU Opponents");
                    break;
                }
                break;
            case 5:
                break;
            case 6:
                switch (s_multi_traffic) {
                case 0:
                    RR_strCopy(buf, "No Traffic");
                    break;
                case 1:
                    RR_strCopy(buf, "Traffic");
                    break;
                }
                break;
            case 7:
                switch (s_multi_peds) {
                case SETUP_AMOUNT_NONE:
                    RR_strCopy(buf, "No Pedestrians");
                    break;
                case SETUP_AMOUNT_FEW:
                    RR_strCopy(buf, "A Few Pedestrians");
                    break;
                case SETUP_AMOUNT_SOME:
                    RR_strCopy(buf, "Some Pedestrians");
                    break;
                case SETUP_AMOUNT_LOTS:
                    RR_strCopy(buf, "Lots of Pedestrians");
                    break;
                }
                break;
            }
            if (i != g_menu_cursor) {
                RR_colorCopy(color, line->color);
            } else {
                RR_colorCopy(color, line->cursor_color);
            }
            if (line->text[0]) {
                RR_textDraw(line->text, line_x, y, color, line->font, line->scale);
            }
            if (buf[0]) {
                value_x = line->value_x > 0.0f ? line->value_x + s_menu_slide_x_max * s_menu_slide : line_x - line->value_x;
                value_y = line->value_y > 0.0f ? line->value_y : y - line->value_y;
                RR_textDraw(buf, value_x, value_y, color, line->font, line->scale);
            }
        }
        RR_trackPreviewDraw();
        RR_buttonHintsDraw(0, " BACK", " DONE");
        if (g_menu_input[0] & MENU_INPUT_B) {
            RR_menuMapFree();
            g_multi_page = MULTI_PAGE_GAME;
            g_menu_cursor = 0;
            s_setup_changed = SETUP_CHANGED_CLAMP;
            RR_menuSlideStart();
        } else if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
            RR_menuMapFree();
            g_multi_page = MULTI_PAGE_BIKES;
            g_menu_cursor = 0;
            s_setup_changed = SETUP_CHANGED_CLAMP;
            RR_menuSlideStart();
            for (j = 0; j < 4; j++) {
                if (j < g_multi_players) {
                    s_multi_player_state[j] = MULTI_PLAYER_PICKING;
                    g_pad_playing[j] = 1;
                } else {
                    s_multi_player_state[j] = MULTI_PLAYER_OUT;
                    g_pad_playing[j] = 0;
                }
                g_skin_picked[j] = 0;
            }
        }
        break;
    case MULTI_PAGE_BIKES:
        switch (g_multi_players) {
        case 4:
            RR_textDraw("Player 4", 172.0f, 126.0f, g_menu_text_color, FONT_LARGE, 0.8f);
        case 3:
            RR_textDraw("Player 3", 39.0f, 126.0f, g_menu_text_color, FONT_LARGE, 0.8f);
            RR_textDraw("Player 2", 172.0f, 24.0f, g_menu_text_color, FONT_LARGE, 0.8f);
            RR_textDraw("Player 1", 39.0f, 24.0f, g_menu_text_color, FONT_LARGE, 0.8f);
            break;
        case 2:
            RR_textDraw("Player 2", 39.0f, 126.0f, g_menu_text_color, FONT_LARGE, 0.8f);
        case 1:
            RR_textDraw("Player 1", 39.0f, 24.0f, g_menu_text_color, FONT_LARGE, 0.8f);
            break;
        }
        if (g_multi_players < 3) {
            RR_spriteDraw(g_ui_sprites, UI_SPRITE_MULTI_2_BACKDROP, sx * 160.0f, sy * 120.0f, 1.0f, 0, 0, sx, sy, 1.0f,
                          1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                          SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_FARTHEST | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
        } else {
            RR_spriteDraw(g_ui_sprites, UI_SPRITE_MULTI_4_BACKDROP, sx * 160.0f, sy * 120.0f, 1.0f, 0, 0, sx, sy, 1.0f,
                          1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                          SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_FARTHEST | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
        }
        for (i = 0; i < g_multi_players; i++) {
            if (s_multi_player_state[i] == MULTI_PLAYER_PICKING) {
                if (g_menu_input[i] & MENU_INPUT_RIGHT) {
                    s_setup_changed = SETUP_CHANGED_CLAMP;
                    s_multi_bike_cursor[i]++;
                } else if (g_menu_input[i] & MENU_INPUT_LEFT) {
                    s_setup_changed = SETUP_CHANGED_CLAMP;
                    s_multi_bike_cursor[i]--;
                }
                if (g_menu_input[i] & MENU_INPUT_UP) {
                    g_skin_picked[i] = 1;
                    s_setup_changed = SETUP_CHANGED_WRAP;
                    g_picked_skins[i]++;
                } else if (g_menu_input[i] & MENU_INPUT_DOWN) {
                    g_skin_picked[i] = 1;
                    s_setup_changed = SETUP_CHANGED_WRAP;
                    g_picked_skins[i]--;
                }
            }
            if (s_setup_changed != SETUP_CHANGED_NO) {
                if (s_setup_changed == SETUP_CHANGED_CLAMP) {
                    s_multi_bike_cursor[i] = RR_clampI(s_multi_bike_cursor[i], 0, g_shop_bike_counts[g_cur_level] - 1);
                    if (g_cheats[CHEAT_COP_MODE]) {
                        g_picked_skins[i] = RR_clampI(g_picked_skins[i], SKIN_SPORT_MALE_FIRST, SKIN_COP_LAST);
                    } else {
                        g_picked_skins[i] = RR_clampI(g_picked_skins[i], SKIN_SPORT_MALE_FIRST, SKIN_COP_FIRST - 1);
                    }
                } else {
                    s_multi_bike_cursor[i] = RR_wrapI(s_multi_bike_cursor[i], 0, g_shop_bike_counts[g_cur_level] - 1);
                    if (g_cheats[CHEAT_COP_MODE]) {
                        g_picked_skins[i] = RR_wrapI(g_picked_skins[i], SKIN_SPORT_MALE_FIRST, SKIN_COP_LAST);
                    } else {
                        g_picked_skins[i] = RR_wrapI(g_picked_skins[i], SKIN_SPORT_MALE_FIRST, SKIN_COP_FIRST - 1);
                    }
                }
                g_racer_bikes[i] = g_picked_bikes[i] = g_shop_bikes[g_cur_level][s_multi_bike_cursor[i]].bike;
                if (g_skin_picked[i] == 0) {
                    g_picked_skins[i] = s_default_skins[g_racer_bikes[i]];
                }
                g_racer_skins[i] = g_picked_skins[i];
            }
        }
        for (i = 0; i < g_multi_players; i++) {
            if (g_multi_players < 3) {
                if (i == 0) {
                    x = 120.0f;
                    y = 103.0f;
                } else {
                    x = 120.0f;
                    y = 201.0f;
                }
            } else {
                switch (i) {
                case 0:
                    x = 59.0f;
                    y = 105.0f;
                    break;
                case 1:
                    x = 194.0f;
                    y = 105.0f;
                    break;
                case 2:
                    x = 59.0f;
                    y = 204.0f;
                    break;
                case 3:
                    x = 194.0f;
                    y = 204.0f;
                    break;
                }
            }
            if (s_multi_player_state[i] == MULTI_PLAYER_PICKING) {
                RR_textDraw("Select Bike", x, y, g_menu_text_color, FONT_SMALL_2, 1.0f);
            } else {
                RR_textDraw("Get Ready", x, y, g_menu_text_color, FONT_SMALL_2, 1.0f);
            }
        }
        for (i = 0; i < g_multi_players; i++) {
            g_riders[i].weapon_node = NULL;
        }
        if (RR_menuMapFree()) {
            if (g_bike_insts != NULL) {
                RR_instListFree(g_bike_insts);
                g_bike_insts = NULL;
            }
            if (g_rider_insts != NULL) {
                RR_instListFree(g_rider_insts);
                g_rider_insts = NULL;
            }
            for (i = 0; i < g_multi_players; i++) {
                RR_instAddMenuRider(&g_riders[i], i, g_picked_skins[i], g_racer_bikes[i]);
                all_loaded &= RR_instAddMenuBike(&g_bikes[i], 3, g_racer_bikes[i]);
            }
            if (all_loaded) {
                s32 views = g_multi_players;

                if (views < 2) {
                    views = -1;
                }
                RR_bikeLineupDraw(views, &pos, 0.0f);
            }
        }
        for (i = 0; i < g_multi_players; i++) {
            if (g_menu_input[i] & MENU_INPUT_B) {
                if (s_multi_player_state[i] == MULTI_PLAYER_READY) {
                    s_multi_player_state[i] = MULTI_PLAYER_PICKING;
                } else if (i == 0) {
                    g_multi_page = MULTI_PAGE_RACE;
                    g_menu_cursor = 0;
                    s_setup_changed = SETUP_CHANGED_CLAMP;
                }
            } else if ((g_menu_input[i] & MENU_INPUT_START) || (g_menu_input[i] & MENU_INPUT_A)) {
                if (s_multi_player_state[i] == MULTI_PLAYER_OUT) {
                    s_multi_player_state[i] = MULTI_PLAYER_PICKING;
                } else if (s_multi_player_state[i] == MULTI_PLAYER_PICKING) {
                    s_multi_player_state[i] = MULTI_PLAYER_READY;
                    g_pad_playing[i] = 1;
                }
            }
        }
        for (i = 0; i < g_multi_players; i++) {
            if (s_multi_player_state[i] != MULTI_PLAYER_READY) {
                break;
            }
        }
        if (i == g_multi_players) {
            g_menu_cursor = 0;
            g_multi_page = MULTI_PAGE_GAME;
            s_setup_changed = SETUP_CHANGED_CLAMP;
            RR_stateRequest(GAME_STATE_MULTI_LOAD);
        }
        break;
    }
}

static s32 s_level_menu_page = LEVEL_MENU_PAGE_MAIN;
static s32 s_overwrite_slot = 0;
static f32 s_save_message_until = 0.0f;     // when the message in s_save_message goes away
static char s_save_message[40] = "";

// The menu between races: Race n (left and right pick it), Go Race!, Bike Shop, Save Game and Quit
// Game, with the level, money, gang and the race's prize; the Controller Pak's six slots; "Overwrite?" and
// "Quit Game?".
void RR_levelMenuRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    RaceState race;
    char buf[40];
    u8 col[4];
    s32 level;
    s32 money;
    s32 i;
    s32 err;
    u32 slot_state;
    s32 pak_full = 1;
    s32 slots_shown;
    s32 all_qualified;
    u32 times_qualified;
    f32 x;
    f32 y;

    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_HEADING, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                  SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_FARTHEST | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                  SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_FARTHEST | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
    RR_colorPulse(g_pulse_yellow, g_pulse_grey);
    switch (s_level_menu_page) {
    case LEVEL_MENU_PAGE_MAIN:
        g_cur_level = g_player_info.level;
        if (g_race_index >= g_career_race_counts[g_player_info.level]) {
            g_race_index = 0;
        }
        if (g_race_index < 0) {
            g_race_index = g_career_race_counts[g_player_info.level] - 1;
        }
        if (g_race_index != g_race_shown) {
            g_race_setup = g_career_races[g_player_info.level][g_race_index];
            g_track_index = g_race_track = g_race_setup.track;
            race.route = &g_routes[g_career_races[g_player_info.level][g_race_index].track];
            g_track_length = RR_routeLength(race.route);
            RR_strCopyN(g_track_name, g_routes[g_track_index].name, 0x18);
            s_track_map_stale = 1;
            g_race_shown = g_race_index;
        }
        g_game_mode = g_race_setup.mode;
        RR_colorCopy(col, g_menu_text_color);
        sprintf(buf, "Level %d", g_cur_level + 1);
        RR_textDraw(buf, 230.0f, 64.0f, col, FONT_SMALL_2, 1.0f);
        sprintf(buf, "You Have:");
        RR_textDraw(buf, 230.0f, 76.0f, col, FONT_SMALL_2, 0.82f);
        sprintf(buf, "$%d", g_player_info.money);
        if (g_player_info.money < 100) {
            x = 11.0f;
        } else if (g_player_info.money < 1000) {
            x = 7.0f;
        } else if (g_player_info.money < 10000) {
            x = 3.0f;
        } else {
            x = 0.0f;
        }
        x += 230.0f;
        RR_textDraw(buf, x, 86.0f, g_money_color, FONT_LARGE, 0.82f);
        if (g_player_info.gang == GANG_THRASHERS) {
            RR_textDraw("Member:", 236.0f, 103.0f, col, FONT_SMALL_2, 0.82f);
            RR_textDraw("Thrashers", 230.0f, 115.0f, col, FONT_SMALL_2, 0.8f);
        } else if (g_player_info.gang == GANG_RUMBLERS) {
            RR_textDraw("Member:", 236.0f, 103.0f, col, FONT_SMALL_2, 0.82f);
            RR_textDraw("Rumblers", 230.0f, 114.0f, col, FONT_SMALL_2, 0.9f);
        } else {
            RR_textDraw("You ride:", 230.0f, 103.0f, col, FONT_SMALL_2, 0.82f);
            RR_textDraw("Solo", 239.0f, 113.0f, col, FONT_SMALL_2, 1.0f);
        }
        RR_boxQueue(sx * 227.0f, sy * 61.0f, sx * 57.0f, sy * 68.0f, g_panel_color);
        y = 46.0f;
        if (g_menu_cursor == 0) {
            RR_colorCopy(col, g_pulse_color);
        } else {
            RR_colorCopy(col, g_menu_text_color);
        }
        sprintf(buf, "Race: %d", g_race_index + 1);
        RR_textDraw(buf, 40.0f, y, col, FONT_LARGE, 1.0f);
        if (g_menu_cursor == 1) {
            RR_colorCopy(col, g_pulse_color);
        } else {
            RR_colorCopy(col, g_menu_text_color);
        }
        y += 24.0f;
        RR_textDraw("Go Race!", 40.0f, y, col, FONT_LARGE, 1.0f);
        all_qualified = 1;
        for (i = 0; i < g_career_race_counts[g_player_info.level]; i++) {
            if (!((15 << (i * 4)) & g_player_info.wins[g_player_info.level])) {
                all_qualified = 0;
            }
        }
        if (g_menu_cursor == 2) {
            RR_colorCopy(col, g_pulse_color);
        } else if (all_qualified) {
            if (g_clock - (s32)g_clock > 0.5f) {
                RR_colorCopy(col, g_menu_text_color);
            } else {
                RR_colorCopy(col, s_alert_color);
            }
        } else {
            RR_colorCopy(col, g_menu_text_color);
        }
        y += 24.0f;
        RR_textDraw("Bike Shop", 40.0f, y, col, FONT_SMALL_2, 1.0f);
        if (g_menu_cursor == 3) {
            RR_colorCopy(col, g_pulse_color);
        } else {
            RR_colorCopy(col, g_menu_text_color);
        }
        y += 16.0f;
        RR_textDraw("Save Game", 40.0f, y, col, FONT_SMALL_2, 1.0f);
        if (g_menu_cursor == 4) {
            RR_colorCopy(col, g_pulse_color);
        } else {
            RR_colorCopy(col, g_menu_text_color);
        }
        y += 16.0f;
        RR_textDraw("Quit Game", 40.0f, y, col, FONT_SMALL_2, 1.0f);
        y = 146.0f;
        times_qualified = ((u32)g_player_info.wins[g_player_info.level] >> (g_race_index * 4)) & 15;
        if (times_qualified) {
            x = 143.0f;
            RR_textDraw("Qualified", 44.0f, y, g_highlight_color, FONT_SMALL_2, 1.0f);
            y = 162.0f;
        } else {
            y = 162.0f;
            x = 159.0f;
        }
        RR_textDraw(g_track_name, 44.0f, y, g_menu_text_color, FONT_SMALL_2, 1.0f);
        y += 16.0f;
        sprintf(buf, "First prize: $%ld", g_race_setup.prize[0] / (times_qualified + 1));
        RR_textDraw(buf, 44.0f, y, g_menu_text_color, FONT_SMALL_2, 1.0f);
        y += 16.0f;
        sprintf(buf, "Race length: %.2f km", g_track_length * 0.001f);
        RR_textDraw(buf, 44.0f, y, g_menu_text_color, FONT_SMALL_2, 1.0f);
        y += 16.0f;
        RR_boxQueue(sx * 40.0f, x * sy, 148.0f, (y + 3.0f - x) * sy, g_panel_color);
        RR_trackPreviewDraw();
        RR_buttonHintsDraw(0, " EXIT", " DONE");
        if (g_menu_input[0] & MENU_INPUT_B) {
            RR_menuMapFree();
            s_level_menu_page = LEVEL_MENU_PAGE_QUIT;
            g_menu_cursor = 1;
        } else if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
            RR_menuMapFree();
            switch (g_menu_cursor) {
            case 0:
            case 1:
                RR_stateRequest(g_state_links[GAME_STATE_RACE_SELECT].next);
                g_menu_cursor = 0;
                break;
            case 2:
                RR_stateRequest(GAME_STATE_BIKE_SHOP);
                g_menu_cursor = 0;
                break;
            case 3:
                RR_pakStateReset();
                s_level_menu_page = LEVEL_MENU_PAGE_SAVE;
                g_menu_cursor = 0;
                break;
            case 4:
                s_level_menu_page = LEVEL_MENU_PAGE_QUIT;
                g_menu_cursor = 1;
                break;
            }
        }
        if (g_menu_cursor == 0) {
            if (g_menu_input[0] & MENU_INPUT_RIGHT) {
                g_race_index++;
            } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
                g_race_index--;
            }
        }
        if (g_menu_input[0] & MENU_INPUT_UP) {
            g_menu_cursor = RR_wrapI(g_menu_cursor - 1, 0, 4);
        } else if (g_menu_input[0] & MENU_INPUT_DOWN) {
            g_menu_cursor = RR_wrapI(g_menu_cursor + 1, 0, 4);
        }
        break;
    case LEVEL_MENU_PAGE_SAVE:
        slots_shown = 0;
        RR_textDraw("Save Game:", 40.0f, 50.0f, g_menu_text_color, FONT_LARGE, 1.0f);
        y = 74.0f;
        err = RR_pakScan();
        if (err == PAK_OK) {
            for (i = 0; i < 6; i++) {
                slot_state = RR_saveSlotInfo(i, buf, &level, &money);
                switch (slot_state) {
                case SAVE_SLOT_FREE:
                    sprintf(buf, "--- Empty ---");
                    pak_full = 0;
                    break;
                case SAVE_SLOT_NO_ROOM:
                    break;
                case SAVE_SLOT_USED:
                    pak_full = 0;
                    break;
                }
                if (i == g_menu_cursor) {
                    RR_colorCopy(col, g_pulse_color);
                } else {
                    RR_colorCopy(col, g_menu_text_color);
                }
                if (slot_state != SAVE_SLOT_NO_ROOM) {
                    slots_shown++;
                    RR_textDraw(buf, 48.0f, y, col, FONT_SMALL_2, 1.0f);
                }
                if (slot_state == SAVE_SLOT_USED) {
                    sprintf(buf, "Level %d", level + 1);
                    RR_levelUnlock(level, 1);
                    RR_textDraw(buf, 150.0f, y, col, FONT_SMALL_2, 1.0f);
                    sprintf(buf, "$%d", money);
                    RR_textDraw(buf, 220.0f, y, col, FONT_SMALL_2, 1.0f);
                    y += 16.0f;
                }
                if (slot_state == SAVE_SLOT_FREE) {
                    y += 16.0f;
                }
            }
            if (pak_full) {
                sprintf(buf, "CONTROLLER PAK FULL");
                RR_textDraw(buf, 48.0f, y, g_highlight_color, FONT_SMALL_2, 1.0f);
                y += 16.0f;
                sprintf(buf, "GAME CANNOT BE SAVED");
                RR_textDraw(buf, 48.0f, y, g_highlight_color, FONT_SMALL_2, 1.0f);
                y += 16.0f;
                if (g_pak_pages_full) {
                    sprintf(buf, "1 PAGE NEEDED TO SAVE");
                } else {
                    sprintf(buf, "1 NOTE NEEDED TO SAVE");
                }
                RR_textDraw(buf, 48.0f, y, g_highlight_color, FONT_SMALL_2, 1.0f);
            }
        } else {
            if (s_pak_error_delay != 0) {
                s_pak_error_delay--;
            }
            if (g_pak_error[0] != s_pak_error_shown) {
                s_pak_error_delay = 30;
                s_pak_error_shown = g_pak_error[0];
            }
            if (s_pak_error_delay == 0) {
                switch (err) {
                case -1:
                case PAK_ERROR_NO_PAK:
                    sprintf(s_save_message, "%s", s_pak_none_text);
                    s_save_message_until = g_clock + 2.5f;
                    break;
                case PAK_ERROR_NEW_PAK:
                    sprintf(s_save_message, "%s", s_pak_new_text);
                    s_save_message_until = g_clock + 2.5f;
                    break;
                case 3:
                case 4:
                case PAK_ERROR_INVALID:
                case 6:
                case PAK_ERROR_FULL:
                case 8:
                case 9:
                case PAK_ERROR_ID_BROKEN:
                default:
                    sprintf(s_save_message, "%s", s_pak_corrupted_text);
                    s_save_message_until = g_clock + 2.5f;
                    break;
                }
                y += 8.0f;
                if (s_save_message_until > g_clock && s_save_message_until - g_clock > 0.5f) {
                    RR_textDrawEx(s_save_message, sx * 56.0f, y * sy, g_highlight_color[0], g_highlight_color[1],
                                  g_highlight_color[2], g_highlight_color[3], s_message_box_color[0],
                                  s_message_box_color[1], s_message_box_color[2], s_message_box_color[3], FONT_SMALL_2,
                                  1, 1, 1.0f);
                    y += 30.0f;
                    if (err != PAK_ERROR_NEW_PAK) {
                        RR_textDrawEx("B-Button Continues Without Saving", sx * 56.0f, y * sy, g_highlight_color[0],
                                      g_highlight_color[1], g_highlight_color[2], g_highlight_color[3],
                                      s_message_box_color[0], s_message_box_color[1], s_message_box_color[2],
                                      s_message_box_color[3], FONT_SMALL_2, 1, 1, 1.0f);
                    } else {
                        RR_textDrawEx("A-Button Continues", sx * 56.0f, y * sy, g_highlight_color[0],
                                      g_highlight_color[1], g_highlight_color[2], g_highlight_color[3],
                                      s_message_box_color[0], s_message_box_color[1], s_message_box_color[2],
                                      s_message_box_color[3], FONT_SMALL_2, 1, 1, 1.0f);
                        y += 30.0f;
                        RR_textDrawEx("B-Button Continues Without Saving", sx * 56.0f, y * sy, g_highlight_color[0],
                                      g_highlight_color[1], g_highlight_color[2], g_highlight_color[3],
                                      s_message_box_color[0], s_message_box_color[1], s_message_box_color[2],
                                      s_message_box_color[3], FONT_SMALL_2, 1, 1, 1.0f);
                    }
                }
            }
        }
        if (g_menu_input[0] & MENU_INPUT_B) {
            s_save_message_until = 0.0f;
            s_level_menu_page = LEVEL_MENU_PAGE_MAIN;
            g_menu_cursor = 0;
            return;
        }
        if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
            if (err == PAK_OK) {
                slot_state = RR_saveSlotInfo(g_menu_cursor, buf, &level, &money);
                switch (slot_state) {
                case SAVE_SLOT_FREE:
                    RR_saveWrite(g_menu_cursor, &g_player_info);
                    sprintf(s_save_message, "Game Saved!");
                    s_save_message_until = g_clock + 2.0f;
                    break;
                case SAVE_SLOT_NO_ROOM:
                    break;
                case SAVE_SLOT_USED:
                    RR_pakDetect();
                    s_overwrite_slot = g_menu_cursor;
                    s_level_menu_page = LEVEL_MENU_PAGE_OVERWRITE;
                    g_menu_cursor = 1;
                    return;
                }
            } else {
                RR_pakDetect();
            }
        }
        if (g_menu_input[0] & MENU_INPUT_UP) {
            g_menu_cursor = RR_wrapI(g_menu_cursor - 1, 0, slots_shown - 1);
        } else if (g_menu_input[0] & MENU_INPUT_DOWN) {
            g_menu_cursor = RR_wrapI(g_menu_cursor + 1, 0, slots_shown - 1);
        }
        if (err == PAK_OK && !pak_full) {
            RR_buttonHintsDraw(0, " BACK", " SAVE");
        } else if (pak_full) {
            RR_buttonHintsDraw(0, " BACK", " CHECK");
        }
        break;
    case LEVEL_MENU_PAGE_OVERWRITE:
        y = 50.0f;
        err = RR_pakScan();
        if (err == PAK_OK) {
            RR_textDraw("Overwrite?", 40.0f, y, g_menu_text_color, FONT_LARGE, 1.0f);
            y = 74.0f;
            for (i = 0; i < 6; i++) {
                slot_state = RR_saveSlotInfo(i, buf, &level, &money);
                if (slot_state == SAVE_SLOT_FREE) {
                    sprintf(buf, "--- Empty ---");
                }
                if (s_overwrite_slot == i) {
                    RR_colorCopy(col, g_pulse_color);
                } else {
                    RR_colorCopy(col, g_menu_text_color);
                }
                if (slot_state != SAVE_SLOT_NO_ROOM) {
                    RR_textDraw(buf, 48.0f, y, col, FONT_SMALL_2, 1.0f);
                }
                if (slot_state == SAVE_SLOT_USED) {
                    sprintf(buf, "Level %d", level + 1);
                    RR_levelUnlock(level, 1);
                    RR_textDraw(buf, 150.0f, y, col, FONT_SMALL_2, 1.0f);
                    sprintf(buf, "$%d", money);
                    RR_textDraw(buf, 220.0f, y, col, FONT_SMALL_2, 1.0f);
                    y += 16.0f;
                }
                if (slot_state == SAVE_SLOT_FREE) {
                    y += 16.0f;
                }
            }
            if (g_menu_cursor == 0) {
                RR_colorCopy(col, g_pulse_color);
            } else {
                RR_colorCopy(col, g_menu_text_color);
            }
            RR_textDraw("Yes", 40.0f, y, col, FONT_LARGE, 1.0f);
            y += 24.0f;
            if (g_menu_cursor == 1) {
                RR_colorCopy(col, g_pulse_color);
            } else {
                RR_colorCopy(col, g_menu_text_color);
            }
            RR_textDraw("No", 40.0f, y, col, FONT_LARGE, 1.0f);
        } else {
            y = 74.0f;
            if (s_pak_error_delay != 0) {
                s_pak_error_delay--;
            }
            if (g_pak_error[0] != s_pak_error_shown) {
                s_pak_error_delay = 20;
                s_pak_error_shown = g_pak_error[0];
            }
            if (s_pak_error_delay == 0) {
                switch (err) {
                case -1:
                case PAK_ERROR_NO_PAK:
                    sprintf(s_save_message, "%s", s_pak_none_text);
                    s_save_message_until = g_clock + 2.5f;
                    break;
                case PAK_ERROR_NEW_PAK:
                    sprintf(s_save_message, "%s", s_pak_new_text);
                    s_save_message_until = g_clock + 2.5f;
                    break;
                case 3:
                case 4:
                case PAK_ERROR_INVALID:
                case 6:
                case PAK_ERROR_FULL:
                case 8:
                case 9:
                case PAK_ERROR_ID_BROKEN:
                default:
                    sprintf(s_save_message, "%s", s_pak_corrupted_text);
                    s_save_message_until = g_clock + 2.5f;
                    break;
                }
                y += 8.0f;
                if (s_save_message_until > g_clock && s_save_message_until - g_clock > 0.5f) {
                    RR_textDrawEx(s_save_message, sx * 56.0f, y * sy, g_highlight_color[0], g_highlight_color[1],
                                  g_highlight_color[2], g_highlight_color[3], s_message_box_color[0],
                                  s_message_box_color[1], s_message_box_color[2], s_message_box_color[3], FONT_SMALL_2,
                                  1, 1, 1.0f);
                    y += 30.0f;
                    if (err != PAK_ERROR_NEW_PAK) {
                        RR_textDrawEx("B-Button Continues Without Saving", sx * 56.0f, y * sy, g_highlight_color[0],
                                      g_highlight_color[1], g_highlight_color[2], g_highlight_color[3],
                                      s_message_box_color[0], s_message_box_color[1], s_message_box_color[2],
                                      s_message_box_color[3], FONT_SMALL_2, 1, 1, 1.0f);
                    } else {
                        RR_textDrawEx("A-Button Continues", sx * 56.0f, y * sy, g_highlight_color[0],
                                      g_highlight_color[1], g_highlight_color[2], g_highlight_color[3],
                                      s_message_box_color[0], s_message_box_color[1], s_message_box_color[2],
                                      s_message_box_color[3], FONT_SMALL_2, 1, 1, 1.0f);
                        y += 30.0f;
                        RR_textDrawEx("B-Button Continues Without Saving", sx * 56.0f, y * sy, g_highlight_color[0],
                                      g_highlight_color[1], g_highlight_color[2], g_highlight_color[3],
                                      s_message_box_color[0], s_message_box_color[1], s_message_box_color[2],
                                      s_message_box_color[3], FONT_SMALL_2, 1, 1, 1.0f);
                    }
                }
            }
        }
        if (g_menu_input[0] & MENU_INPUT_B) {
            s_level_menu_page = LEVEL_MENU_PAGE_SAVE;
            g_menu_cursor = 0;
            return;
        }
        if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
            if (err == PAK_OK) {
                switch (g_menu_cursor) {
                case 0:
                    RR_saveWrite(s_overwrite_slot, &g_player_info);
                    sprintf(s_save_message, "Game Saved!");
                    s_save_message_until = g_clock + 2.0f;
                    s_level_menu_page = LEVEL_MENU_PAGE_SAVE;
                    g_menu_cursor = 0;
                    return;
                case 1:
                    sprintf(s_save_message, "Save Cancelled");
                    s_save_message_until = g_clock + 2.0f;
                    s_level_menu_page = LEVEL_MENU_PAGE_SAVE;
                    g_menu_cursor = 0;
                    return;
                }
            } else {
                RR_pakDetect();
            }
        }
        if (g_menu_input[0] & MENU_INPUT_UP) {
            g_menu_cursor = RR_wrapI(g_menu_cursor - 1, 0, 1);
        } else if (g_menu_input[0] & MENU_INPUT_DOWN) {
            g_menu_cursor = RR_wrapI(g_menu_cursor + 1, 0, 1);
        }
        if (err == PAK_OK) {
            RR_buttonHintsDraw(0, " BACK", " SAVE");
        }
        break;
    case LEVEL_MENU_PAGE_QUIT:
        RR_textDraw("Quit Game?", 120.0f, 80.0f, g_menu_text_color, FONT_LARGE, 1.0f);
        y = 104.0f;
        if (g_menu_cursor == 0) {
            RR_colorCopy(col, g_pulse_color);
        } else {
            RR_colorCopy(col, g_menu_text_color);
        }
        RR_textDraw("Yes", 120.0f, y, col, FONT_LARGE, 1.0f);
        y += 24.0f;
        if (g_menu_cursor == 1) {
            RR_colorCopy(col, g_pulse_color);
        } else {
            RR_colorCopy(col, g_menu_text_color);
        }
        RR_textDraw("No", 120.0f, y, col, FONT_LARGE, 1.0f);
        if (g_menu_input[0] & MENU_INPUT_B) {
            s_level_menu_page = LEVEL_MENU_PAGE_MAIN;
            g_menu_cursor = 0;
            return;
        }
        if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
            switch (g_menu_cursor) {
            case 0:
                s_level_menu_page = LEVEL_MENU_PAGE_MAIN;
                g_menu_cursor = 0;
                RR_stateRequest(GAME_STATE_MAIN_MENU);
                return;
            case 1:
                s_level_menu_page = LEVEL_MENU_PAGE_MAIN;
                g_menu_cursor = 0;
                return;
            }
        }
        if (g_menu_input[0] & MENU_INPUT_UP) {
            g_menu_cursor = RR_wrapI(g_menu_cursor - 1, 0, 1);
        } else if (g_menu_input[0] & MENU_INPUT_DOWN) {
            g_menu_cursor = RR_wrapI(g_menu_cursor + 1, 0, 1);
        }
        RR_buttonHintsDraw(0, " BACK", " DONE");
        break;
    }
}

// The letter grid, an empty row ends it. The row of spaces is DONE.
static u8 s_name_grid[15][10] = {
    "ABCDEFGH",
    "IJKLMNOP",
    "QRSTUVWX",
    "YZ.!?$()",
    "        ",
};
static Vec2f s_name_grid_pos = {100.0f, 100.0f};
static Vec2f s_name_cell_size = {20.0f, 20.0f};
static Vec2f s_name_text_pos = {40.0f, 70.0f};
static Vec2f s_name_cursor = {5.0f, 5.0f};              // in pixels from the grid's corner
static Vec2f s_name_cursor_speed = {0.05f, 0.05f};

// Name entry: the stick moves a cursor over a grid of letters; A puts one in the name (or ends it on
// "DONE"), B deletes, Start ends it too.
void RR_nameEntryRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    u8 col[4];
    u8 buf[16];
    s32 max_row = 0;
    s32 max_col;
    s32 row;
    s32 i;
    f32 x;
    f32 y;
    u8 letter;

    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_HEADING, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_colorPulse(g_pulse_yellow, g_pulse_grey);
    RR_textDraw("Enter Name:", 40.0f, 46.0f, g_menu_text_color, FONT_SMALL_2, 1.0f);
    i = 0;
    max_col = 0;
    for (row = 0; s_name_grid[row][0]; row++) {
        if (row > max_row) {
            max_row = row;
        }
        for (i = 0; s_name_grid[row][i]; i++) {
            buf[0] = s_name_grid[row][i];
            buf[1] = 0;
            if (i > max_col) {
                max_col = i;
            }
            x = s_name_grid_pos.x + i * s_name_cell_size.x;
            y = s_name_grid_pos.y + row * s_name_cell_size.y;
            if (i == (s32)(s_name_cursor.x / s_name_cell_size.x) && row == (s32)(s_name_cursor.y / s_name_cell_size.y)) {
                if (buf[0] == ' ') {
                    x = s_name_grid_pos.x + max_col * 0.4f * s_name_cell_size.x;
                    y = s_name_grid_pos.y + max_row * s_name_cell_size.y;
                    RR_colorCopy(col, g_pulse_color);
                    RR_textDraw("[", x - 2.0f, y, g_highlight_color, FONT_LARGE, 1.0f);
                    RR_textDraw("]", x + 34.0f, y, g_highlight_color, FONT_LARGE, 1.0f);
                    RR_boxQueue(x, y + 2.0f, 41.0f, 17.0f, s_name_cursor_color);
                } else {
                    RR_colorCopy(col, g_pulse_color);
                    RR_textDraw("[", x - 10.0f, y + 1.0f, g_highlight_color, FONT_LARGE, 1.0f);
                    RR_textDraw("]", x + 8.0f, y + 1.0f, g_highlight_color, FONT_LARGE, 1.0f);
                    RR_boxQueue(x - 6.0f, y + 3.0f, 20.0f, 17.0f, s_name_cursor_color);
                }
            } else {
                RR_colorCopy(col, g_menu_text_color);
            }
            RR_textDraw(buf, x, y, col, FONT_LARGE, 1.0f);
        }
    }
    sprintf(buf, "DONE");
    x = s_name_grid_pos.x + i * 0.4f * s_name_cell_size.x;
    y = s_name_grid_pos.y + 1.0f + max_row * s_name_cell_size.y;
    i = s_name_cursor.x / s_name_cell_size.x;
    row = s_name_cursor.y / s_name_cell_size.y;
    letter = s_name_grid[row][i];
    if (letter == ' ') {
        RR_colorCopy(col, g_pulse_color);
    } else {
        RR_colorCopy(col, g_menu_text_color);
    }
    RR_textDraw(buf, x, y, col, FONT_LARGE, 0.82f);
    if (g_stick_x[0] >= 0) {
        s_name_cursor.x += s_name_cursor_speed.x * RR_clampF(g_stick_x[0] - 10.0f, 0.0f, 60.0f);
    } else {
        s_name_cursor.x += s_name_cursor_speed.x * RR_clampF(g_stick_x[0] + 10.0f, -60.0f, 0.0f);
    }
    if (g_stick_y[0] >= 0) {
        s_name_cursor.y -= s_name_cursor_speed.x * RR_clampF(g_stick_y[0] - 10.0f, 0.0f, 60.0f);
    } else {
        s_name_cursor.y -= s_name_cursor_speed.y * RR_clampF(g_stick_y[0] + 10.0f, -60.0f, 0.0f);
    }
    s_name_cursor.x = RR_clampF(s_name_cursor.x, 0.0f, (max_col + 1) * s_name_cell_size.x - 1.0f);
    s_name_cursor.y = RR_clampF(s_name_cursor.y, 0.0f, (max_row + 1) * s_name_cell_size.y - 1.0f);
    for (i = 0; g_player_info.name[i]; i++) {
        buf[0] = g_player_info.name[i];
        buf[1] = 0;
        if (i > max_col) {
            max_col = i;
        }
        x = s_name_text_pos.x + i * 12.0f;
        y = s_name_text_pos.y;
        if (i == g_name_index) {
            RR_colorCopy(col, g_pulse_color);
        } else {
            RR_colorCopy(col, g_menu_text_color);
        }
        RR_textDraw(buf, x, y, col, FONT_LARGE, 1.0f);
    }
    if ((g_menu_buttons[0] & CONTROLLER_BUTTON_A) && g_state_time > 0.5f) {
        i = s_name_cursor.x / s_name_cell_size.x;
        row = s_name_cursor.y / s_name_cell_size.y;
        letter = s_name_grid[row][i];
        if (letter == ' ') {
            for (i = g_name_index; i < 12; i++) {
                if (g_player_info.name[i] == '_') {
                    g_player_info.name[i] = 0;
                }
            }
            RR_stateRequest(g_state_links[g_state].next);
        } else {
            if (letter == '@') {
                letter = ' ';
            }
            g_player_info.name[g_name_index] = letter;
            g_name_index = RR_clampI(g_name_index + 1, 0, 10);
        }
    } else if ((g_menu_buttons[0] & CONTROLLER_BUTTON_B) && g_state_time > 0.5f) {
        if (g_player_info.name[g_name_index] == '_') {
            g_player_info.name[g_name_index] = '_';
            g_name_index = RR_clampI(g_name_index - 1, 0, 10);
        }
        g_player_info.name[g_name_index] = '_';
    } else if (g_menu_input[0] & MENU_INPUT_START) {
        for (i = g_name_index; i < 12; i++) {
            if (g_player_info.name[i] == '_') {
                g_player_info.name[i] = 0;
            }
        }
        RR_stateRequest(g_state_links[g_state].next);
    }
    RR_buttonHintsDraw(0, " DELETE", " SELECT");
}

s32 g_cop_picture = COP_PICTURE_NONE;

// Busted: one of two cop pictures, the fine for this level and what's left; A or Start goes
// on, or to the game over when the money ran out.
void RR_bustedFineRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    char line1[40];
    char line2[40];
    char line3[40];

    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BUSTED_HEADING, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_boxQueue(s_talk_panel_pos.x, s_talk_panel_pos.y, s_talk_panel_size.x, s_talk_panel_size.y, g_panel_color);
    if (g_cop_picture == COP_PICTURE_NONE) {
        s32 roll = RR_randI(100);
        s32 pic = COP_PICTURE_FEMALE;
        if (roll < 50) {
            pic = COP_PICTURE_MALE;
        }
        g_cop_picture = pic;
    }
    if (g_cop_picture == COP_PICTURE_MALE) {
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_COP_MALE, s_talk_picture_pos.x * sx, s_talk_picture_pos.y * sy, 0.0f, 0,
                      0, sx, sy, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    } else if (g_cop_picture == COP_PICTURE_FEMALE) {
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_COP_FEMALE, s_talk_picture_pos.x * sx, s_talk_picture_pos.y * sy, 0.0f,
                      0, 0, sx, sy, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                      SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    }
    sprintf(line1, "You're busted!");
    sprintf(line2, "Fine: $%ld", g_busted_fines[g_player_info.level]);
    if (g_player_info.money >= 0) {
        sprintf(line3, "You have $%ld left", g_player_info.money);
    } else {
        sprintf(line3, "Too bad you can't pay it!");
    }
    RR_textDraw(line1, s_talk_text_pos.x, s_talk_text_pos.y, g_menu_text_color, FONT_SMALL_2, 1.0f);
    RR_textDraw(line2, s_talk_text_pos.x, s_talk_text_pos.y + 21.0f, g_money_color, FONT_LARGE, 1.0f);
    RR_textDraw(line3, s_talk_text_pos.x, s_talk_text_pos.y + 48.0f, g_menu_text_color, FONT_SMALL_2, 1.0f);
    RR_buttonHintsDraw(0, 0, " CONTINUE");
    if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
        if (g_player_info.money >= 0) {
            RR_stateAdvance();
        } else {
            RR_stateRequest(GAME_STATE_GAME_OVER);
        }
    }
}

// Wrecked: the mechanic and the repair bill for this level; A or Start goes
// on, or to the game over when the money ran out.
void RR_repairBillRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    char line1[40];
    char line2[40];
    char line3[40];

    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_WRECKED_HEADING, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_boxQueue(s_talk_panel_pos.x, s_talk_panel_pos.y, s_talk_panel_size.x, s_talk_panel_size.y, g_panel_color);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_MECHANIC, s_talk_picture_pos.x * sx, s_talk_picture_pos.y * sy, 0.0f, 0, 0,
                  sx, sy, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    sprintf(line1, "I can fix anything!");
    sprintf(line2, "Parts and Labor: $%ld", g_repair_costs[g_player_info.level]);
    if (g_player_info.money >= 0) {
        sprintf(line3, "You have $%ld left", g_player_info.money);
    } else {
        sprintf(line3, "Too bad you can't pay!");
    }
    RR_textDraw(line1, s_talk_text_pos.x, s_talk_text_pos.y, g_menu_text_color, FONT_SMALL_2, 1.0f);
    RR_textDraw(line2, s_talk_text_pos.x, s_talk_text_pos.y + 21.0f, g_money_color, FONT_LARGE, 0.9f);
    RR_textDraw(line3, s_talk_text_pos.x, s_talk_text_pos.y + 48.0f, g_menu_text_color, FONT_SMALL_2, 1.0f);
    RR_buttonHintsDraw(0, 0, " CONTINUE");
    if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
        if (g_player_info.money >= 0) {
            RR_stateAdvance();
        } else {
            RR_stateRequest(GAME_STATE_GAME_OVER);
        }
    }
}

// "Busted" card over the menu frame; A or Start goes on.
void RR_bustedCardRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
        RR_stateAdvance();
    }
    RR_textDraw("Busted", 108.0f, 106.0f, g_highlight_color, FONT_LARGE, 1.5f);
    RR_buttonHintsDraw(0, 0, " CONTINUE");
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_THRASH_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_THRASH_HEADING, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
}

// "Wrecked" card, the same as RR_bustedCardRender.
void RR_wreckedCardRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
        RR_stateAdvance();
    }
    RR_textDraw("Wrecked", 104.0f, 106.0f, g_highlight_color, FONT_LARGE, 1.5f);
    RR_buttonHintsDraw(0, 0, " CONTINUE");
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_THRASH_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_THRASH_HEADING, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
}

// "Game Over" on the menu backdrop with " BUMMER" below; A or Start goes on.
void RR_gameOverRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_HEADING, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_textDraw("Game Over", 100.0f, 106.0f, g_highlight_color, FONT_LARGE, 1.5f);
    RR_buttonHintsDraw(0, 0, " BUMMER");
    if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
        RR_stateAdvance();
    }
}

// The bikes the Thrashers offer to sponsor (see RR_bikeShopRender).
s32 RR_bikeIsThrasher(u32 bike) {
    return bike < BIKE_KIND_SPORT_END;
}

// The Rumblers' range.
s32 RR_bikeIsRumbler(u32 bike) {
    return bike - BIKE_KIND_CRUISER_FIRST < BIKE_KIND_CRUISER_END - BIKE_KIND_CRUISER_FIRST;
}

static Vec3f s_shop_preview_pos = {180.0f, 270.0f, 0.0f};
static f32 s_shop_preview_dist = 0.7f;
static s32 s_shop_page = SHOP_PAGE_BIKES;

// The bike shop: turn through the level's bikes and outfits, buy one with A or Start, B leaves.
// Then the gang of the new bike's range asks the player to join, rejoin or switch, for dues.
// The two labels it picks for the choice are never shown: it always draws "Join" / "Go Solo".
void RR_bikeShopRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    char cost[16];
    char money[24];
    u8 join_color[4];
    u8 solo_color[4];
    char line1[40];
    char line2[40];
    char line3[40];
    char line4[40];
    char yes[16];
    char no[16];
    s32 all_qualified = 1;
    s32 level;
    s32 i;
    s32 sprite;
    s32 gang;
    s32 dues;
    s32 weapon;

    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                  SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_FARTHEST | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIKE_SHOP_HEADING, sx * 227.5f, sy * 37.0f, s_backdrop_z, 0, 0, sx, sy, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
    if (s_shop_page == SHOP_PAGE_BIKES) {
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_SHOP_PANEL, sx * 195.0f, sy * 143.0f, s_backdrop_z, 0, 0, sx, sy, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                      SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
        level = g_player_info.level + 1;
        if (level == LEVEL_SCOOTER) {
            level = LEVEL_INSANITY;
        }
        if (g_shop_cursor < 0) {
            g_shop_cursor = g_shop_bike_counts[level] - 1;
        } else if (g_shop_cursor >= g_shop_bike_counts[level]) {
            g_shop_cursor = 0;
        }
        g_shop_bike = g_shop_bikes[level][g_shop_cursor];
        g_racer_skins[0] = g_picked_skins[0];
        g_picked_bikes[0] = g_shop_bike.bike;
        g_racer_bikes[0] = g_shop_bike.bike;
        if (g_skin_picked[0] == 0) {
            g_picked_skins[0] = s_default_skins[g_shop_bike.bike];
        }
        g_riders->weapon_node = NULL;
        if (g_bike_insts != NULL) {
            RR_instListFree(g_bike_insts);
            g_bike_insts = NULL;
        }
        if (g_rider_insts != NULL) {
            RR_instListFree(g_rider_insts);
            g_rider_insts = NULL;
        }
        RR_instAddMenuRider(g_riders, 0, g_picked_skins[0], g_shop_bike.bike);
        if (RR_instAddMenuBike(g_bikes, 0, g_shop_bike.bike)) {
            RR_bikeLineupDraw(1, &s_shop_preview_pos, s_shop_preview_dist);
        }
        sprintf(cost, "$%ld", g_shop_bike.price);
        sprintf(money, "$%ld", g_player_info.money);
        RR_textDrawEx("Cost", sx * 185.0f, sy * 70.0f, g_menu_text_color[0], g_menu_text_color[1],
                      g_menu_text_color[2], g_menu_text_color[3], 0, 0, 0, 255, FONT_SMALL_2, 1, 1, 1.0f);
        RR_textDraw(cost, 210.0f, 82.0f, g_money_color, FONT_LARGE, 1.0f);
        RR_textDrawEx("You have", sx * 45.0f, sy * 156.0f, g_menu_text_color[0], g_menu_text_color[1],
                      g_menu_text_color[2], g_menu_text_color[3], 0, 0, 0, 255, FONT_SMALL_2, 1, 1, 1.0f);
        RR_textDraw(money, 50.0f, 176.0f, g_money_color, FONT_LARGE, 1.0f);
        RR_bikeStatsDraw(40.0f, 56.0f);
        for (i = 0; i < g_shop_bike_counts[level]; i++) {
            if (g_player_info.money >= g_shop_bikes[level][i].price) {
                break;
            }
        }
        if (i == g_shop_bike_counts[level]) {
            RR_textDraw("You need more money!", 128.0f, 114.0f, g_highlight_color, FONT_SMALL_2, 1.0f);
            RR_textDraw("Go back and win", 128.0f, 128.0f, g_highlight_color, FONT_SMALL_2, 1.0f);
            RR_textDraw("more races to", 128.0f, 142.0f, g_highlight_color, FONT_SMALL_2, 1.0f);
            RR_textDraw("upgrade your bike.", 128.0f, 156.0f, g_highlight_color, FONT_SMALL_2, 1.0f);
            RR_boxQueue(126.0f, 112.0f, 141.0f, 60.0f, g_panel_color);
        }
        RR_buttonHintsDraw(NULL, " EXIT", " BUY");
        if (g_menu_input[0] & MENU_INPUT_B) {
            RR_stateRequest(GAME_STATE_RACE_SELECT);
            g_menu_cursor = 0;
            g_skin_picked[0] = 0;
        } else if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
            if (g_player_info.money >= g_shop_bike.price) {
                g_player_info.money -= g_shop_bike.price;
                g_player_info.bike = g_shop_bike.bike;
                g_player_info.skin = g_picked_skins[0];
                if (g_player_info.gang == GANG_NONE || g_player_info.gang == GANG_SOLO_THRASHER_BIKE ||
                    g_player_info.gang == GANG_SOLO_RUMBLER_BIKE) {
                    if (g_player_info.bike < BIKE_KIND_SPORT_END) {
                        g_player_info.gang = GANG_SOLO_THRASHER_BIKE;
                    } else if (g_player_info.bike - BIKE_KIND_CRUISER_FIRST < BIKE_KIND_CRUISER_END - BIKE_KIND_CRUISER_FIRST) {
                        g_player_info.gang = GANG_SOLO_RUMBLER_BIKE;
                    }
                }
                s_shop_page = SHOP_PAGE_GANG;
            }
            g_menu_cursor = 0;
        } else if (g_menu_input[0] & MENU_INPUT_RIGHT) {
            g_shop_cursor++;
        } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
            g_shop_cursor--;
        }
        if (g_menu_input[0] & MENU_INPUT_UP) {
            g_skin_picked[0] = 1;
            if (g_cheats[CHEAT_COP_MODE]) {
                g_picked_skins[0] = RR_wrapI(g_picked_skins[0] + 1, SKIN_SPORT_MALE_FIRST, SKIN_COP_LAST);
            } else {
                g_picked_skins[0] = RR_wrapI(g_picked_skins[0] + 1, SKIN_SPORT_MALE_FIRST, SKIN_COP_FIRST - 1);
            }
        } else if (g_menu_input[0] & MENU_INPUT_DOWN) {
            g_skin_picked[0] = 1;
            if (g_cheats[CHEAT_COP_MODE]) {
                g_picked_skins[0] = RR_wrapI(g_picked_skins[0] - 1, SKIN_SPORT_MALE_FIRST, SKIN_COP_LAST);
            } else {
                g_picked_skins[0] = RR_wrapI(g_picked_skins[0] - 1, SKIN_SPORT_MALE_FIRST, SKIN_COP_FIRST - 1);
            }
        }
        if (g_picked_skins[0] > g_skin_count - 1) {
            g_picked_skins[0] = SKIN_SPORT_MALE_FIRST;
        }
        g_menu_cursor = 0;
    } else {
        dues = 0;
        gang = 0;
        sprite = 0;
        switch (g_player_info.gang) {
        case GANG_SOLO_THRASHER_BIKE:
        case GANG_SOLO_RUMBLER_BIKE:
        case GANG_NONE:
            dues = 100;
            if (RR_bikeIsThrasher(g_player_info.bike)) {
                sprite = UI_SPRITE_THRASHER;
                gang = GANG_THRASHERS;
                sprintf(line1, "\"We've got your back");
                sprintf(line2, "if you join up.\"");
                sprintf(line3, "Join the Thrashers?");
            } else {
                sprite = UI_SPRITE_RUMBLER;
                gang = GANG_RUMBLERS;
                sprintf(line1, "\"You're either with us,");
                sprintf(line2, "or you're against us.");
                sprintf(line3, "Join the Rumblers?");
            }
            sprintf(line4, "Dues: $%d (You have $%d)", dues, g_player_info.money);
            sprintf(yes, "Join");
            sprintf(no, "Go Solo");
            break;
        case GANG_THRASHERS:
        case GANG_THRASHERS_2:
            if (RR_bikeIsThrasher(g_player_info.bike)) {
                sprite = UI_SPRITE_THRASHER;
                gang = GANG_THRASHERS;
                dues = 80;
                sprintf(line1, "\"Stay with us: The crew's");
                sprintf(line2, "got to stick together!\"");
                sprintf(line3, "Rejoin the Thrashers?");
                sprintf(line4, "Dues: $%d (You have $%d)", dues, g_player_info.money);
                sprintf(yes, "Rejoin");
                sprintf(no, "Go Solo");
            } else {
                sprite = UI_SPRITE_RUMBLER;
                gang = GANG_RUMBLERS;
                dues = 120;
                sprintf(line1, "\"Who needs those punks when");
                sprintf(line2, "you can ride with us?\"");
                sprintf(line3, "Join the Rumblers?");
                sprintf(line4, "Dues: $%d (You have $%d)", dues, g_player_info.money);
                sprintf(yes, "Switch");
                sprintf(no, "Go Solo");
            }
            break;
        case GANG_RUMBLERS:
        case GANG_RUMBLERS_2:
            if (RR_bikeIsRumbler(g_player_info.bike)) {
                sprite = UI_SPRITE_RUMBLER;
                gang = GANG_RUMBLERS;
                dues = 80;
                sprintf(line1, "\"You're welcome to keep");
                sprintf(line2, "riding with us.\"");
                sprintf(line3, "Rejoin the Rumblers?");
                sprintf(line4, "Dues: $%d (You have $%d)", dues, g_player_info.money);
                sprintf(yes, "Rejoin");
                sprintf(no, "Go Solo");
            } else {
                sprite = UI_SPRITE_THRASHER;
                gang = GANG_THRASHERS;
                dues = 120;
                sprintf(line1, "\"Better ditch those fools");
                sprintf(line2, "and come over to our crew.\"");
                sprintf(line3, "Join the Thrashers?");
                sprintf(line4, "Dues: $%d (You have $%d)", dues, g_player_info.money);
                sprintf(yes, "Switch");
                sprintf(no, "Go Solo");
            }
            break;
        }
        RR_boxQueue(s_talk_panel_pos.x, s_talk_panel_pos.y, s_talk_panel_size.x, s_talk_panel_size.y, g_panel_color);
        RR_spriteDraw(g_ui_sprites, sprite, s_talk_picture_pos.x * sx, s_talk_picture_pos.y * sy, 0.0f, 0, 0, sx, sy,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
        RR_textDraw(line1, s_talk_text_pos.x, s_talk_text_pos.y, g_menu_text_color, FONT_SMALL_2, 0.9f);
        RR_textDraw(line2, s_talk_text_pos.x, s_talk_text_pos.y + 16.0f, g_menu_text_color, FONT_SMALL_2, 0.9f);
        RR_textDraw(line3, s_talk_text_pos.x, s_talk_text_pos.y + 32.0f, g_menu_text_color, FONT_SMALL_2, 1.0f);
        RR_textDraw(line4, s_talk_text_pos.x, s_talk_text_pos.y + 49.0f, g_menu_text_color, FONT_SMALL_2, 0.85f);
        if (g_menu_input[0] & (MENU_INPUT_UP | MENU_INPUT_DOWN)) {
            g_menu_cursor ^= 1;
        }
        if (g_menu_cursor == 0) {
            if (g_player_info.money >= dues) {
                RR_colorCopy(join_color, g_pulse_color);
                RR_colorCopy(solo_color, g_menu_text_color);
            } else {
                RR_colorCopy(join_color, s_disabled_color);
                RR_colorCopy(solo_color, g_menu_text_color);
                g_menu_cursor = 1;
            }
        } else {
            RR_colorCopy(join_color, g_menu_text_color);
            RR_colorCopy(solo_color, g_pulse_color);
        }
        RR_colorPulse(g_pulse_yellow, g_pulse_grey);
        RR_textDraw("Join", 100.0f, 154.0f, join_color, FONT_LARGE, 1.0f);
        RR_textDraw("Go Solo", 100.0f, 178.0f, solo_color, FONT_LARGE, 1.0f);
        RR_buttonHintsDraw(NULL, NULL, " CHOOSE");
        if (g_menu_input[0] & MENU_INPUT_B) {
        } else if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
            if (g_menu_cursor == 0) {
                g_player_info.gang = gang;
                g_player_info.money -= dues;
                if (g_player_info.first_gang == 0) {
                    g_player_info.first_gang = gang;
                }
            } else {
                g_player_info.gang = RR_bikeIsThrasher(g_player_info.bike) ? GANG_SOLO_THRASHER_BIKE
                                                                           : GANG_SOLO_RUMBLER_BIKE;
            }
            s_shop_page = SHOP_PAGE_BIKES;
            g_menu_cursor = 0;
            for (i = 0; i < g_career_race_counts[g_player_info.level]; i++) {
                if (!((0xF << (i * 4)) & g_player_info.wins[g_player_info.level])) {
                    all_qualified = 0;
                }
            }
            if (all_qualified) {
                g_player_info.level++;
                RR_levelUnlock(g_player_info.level, 1);
                g_race_index = 0;
                if (g_player_info.bike < BIKE_KIND_SPORT_END) {
                    weapon = g_level_weapon[g_player_info.level][0];
                } else {
                    weapon = g_level_weapon[g_player_info.level][1];
                }
                if (g_player_info.weapon_count[weapon] < WEAPON_MAX_CARRIED) {
                    g_player_info.weapon_count[weapon]++;
                }
                g_player_info.weapon = weapon;
                RR_stateRequest(GAME_STATE_LEVEL_WELCOME);
            } else {
                RR_stateRequest(GAME_STATE_RACE_SELECT);
            }
        }
    }
}

// GAME_STATE_GANG_SHOP, the gang bike shop: the same first page as RR_bikeShopRender; then the gang
// turns the player down ("Win some races and maybe we'll let you join ...!"), and A or Start goes on.
void RR_gangShopRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    char cost[16];
    char money[24];
    char line1[40];
    char line2[40];
    char line3[40];
    char line4[40];
    s32 sprite;
    s32 weapon;

    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                  SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_FARTHEST | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIKE_SHOP_HEADING, sx * 227.5f, sy * 37.0f, s_backdrop_z, 0, 0, sx, sy, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
    if (s_shop_page == SHOP_PAGE_BIKES) {
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_SHOP_PANEL, sx * 195.0f, sy * 143.0f, s_backdrop_z, 0, 0, sx, sy, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                      SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
        if (g_shop_cursor < 0) {
            g_shop_cursor = g_shop_bike_counts[g_player_info.level] - 1;
        } else if (g_shop_cursor >= g_shop_bike_counts[g_player_info.level]) {
            g_shop_cursor = 0;
        }
        g_shop_bike = g_shop_bikes[g_player_info.level][g_shop_cursor];
        g_racer_skins[0] = g_picked_skins[0];
        g_picked_bikes[0] = g_shop_bike.bike;
        g_racer_bikes[0] = g_shop_bike.bike;
        if (g_skin_picked[0] == 0) {
            g_picked_skins[0] = s_default_skins[g_shop_bike.bike];
        }
        g_riders->weapon_node = NULL;
        if (g_bike_insts != NULL) {
            RR_instListFree(g_bike_insts);
            g_bike_insts = NULL;
        }
        if (g_rider_insts != NULL) {
            RR_instListFree(g_rider_insts);
            g_rider_insts = NULL;
        }
        RR_instAddMenuRider(g_riders, 0, g_picked_skins[0], g_shop_bike.bike);
        if (RR_instAddMenuBike(g_bikes, 0, g_shop_bike.bike)) {
            RR_bikeLineupDraw(1, &s_shop_preview_pos, s_shop_preview_dist);
        }
        sprintf(cost, "$%ld", g_shop_bike.price);
        sprintf(money, "$%ld", g_player_info.money);
        RR_textDrawEx("Cost", sx * 185.0f, sy * 70.0f, g_menu_text_color[0], g_menu_text_color[1],
                      g_menu_text_color[2], g_menu_text_color[3], 0, 0, 0, 255, FONT_SMALL_2, 1, 1, 1.0f);
        RR_textDraw(cost, 210.0f, 82.0f, g_money_color, FONT_LARGE, 1.0f);
        RR_textDrawEx("You have", sx * 45.0f, sy * 156.0f, g_menu_text_color[0], g_menu_text_color[1],
                      g_menu_text_color[2], g_menu_text_color[3], 0, 0, 0, 255, FONT_SMALL_2, 1, 1, 1.0f);
        RR_textDraw(money, 50.0f, 176.0f, g_money_color, FONT_LARGE, 1.0f);
        RR_bikeStatsDraw(40.0f, 56.0f);
        RR_buttonHintsDraw(NULL, " EXIT", " BUY");
        if (g_menu_input[0] & MENU_INPUT_B) {
            RR_stateRequest(g_state_links[g_state].alt);
            g_menu_cursor = 0;
            g_skin_picked[0] = 0;
        } else if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
            if (g_player_info.money >= g_shop_bike.price) {
                g_player_info.money -= g_shop_bike.price;
                g_player_info.bike = g_shop_bike.bike;
                g_player_info.skin = g_picked_skins[0];
                if (RR_bikeIsThrasher(g_player_info.bike)) {
                    g_player_info.gang = GANG_SOLO_THRASHER_BIKE;
                } else if (RR_bikeIsRumbler(g_player_info.bike)) {
                    g_player_info.gang = GANG_SOLO_RUMBLER_BIKE;
                }
                s_shop_page = SHOP_PAGE_GANG;
            }
            g_menu_cursor = 0;
        } else if (g_menu_input[0] & MENU_INPUT_RIGHT) {
            g_shop_cursor++;
        } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
            g_shop_cursor--;
        }
        if (g_menu_input[0] & MENU_INPUT_UP) {
            g_skin_picked[0] = 1;
            g_picked_skins[0]++;
            if (g_cheats[CHEAT_COP_MODE]) {
                g_picked_skins[0] = RR_wrapI(g_picked_skins[0], SKIN_SPORT_MALE_FIRST, SKIN_COP_LAST);
            } else {
                g_picked_skins[0] = RR_wrapI(g_picked_skins[0], SKIN_SPORT_MALE_FIRST, SKIN_COP_FIRST - 1);
            }
        } else if (g_menu_input[0] & MENU_INPUT_DOWN) {
            g_skin_picked[0] = 1;
            g_picked_skins[0]--;
            if (g_cheats[CHEAT_COP_MODE]) {
                g_picked_skins[0] = RR_wrapI(g_picked_skins[0], SKIN_SPORT_MALE_FIRST, SKIN_COP_LAST);
            } else {
                g_picked_skins[0] = RR_wrapI(g_picked_skins[0], SKIN_SPORT_MALE_FIRST, SKIN_COP_FIRST - 1);
            }
        }
        g_menu_cursor = 0;
    } else {
        sprite = 0;
        switch (g_player_info.gang) {
        case GANG_SOLO_THRASHER_BIKE:
        case GANG_SOLO_RUMBLER_BIKE:
        case GANG_NONE:
            if (RR_bikeIsThrasher(g_player_info.bike)) {
                sprite = UI_SPRITE_THRASHER;
                sprintf(line1, "Win some races and");
                sprintf(line2, "maybe we'll let you");
                sprintf(line3, "join the Thrashers!");
                sprintf(line4, " ");
            } else {
                sprite = UI_SPRITE_RUMBLER;
                sprintf(line1, "Win some races and");
                sprintf(line2, "maybe we'll let you");
                sprintf(line3, "join the Rumblers!");
                sprintf(line4, " ");
            }
            break;
        }
        RR_boxQueue(s_talk_panel_pos.x, s_talk_panel_pos.y, s_talk_panel_size.x, s_talk_panel_size.y, g_panel_color);
        RR_spriteDraw(g_ui_sprites, sprite, s_talk_picture_pos.x * sx, s_talk_picture_pos.y * sy, 0.0f, 0, 0, sx, sy,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
        RR_textDraw(line1, s_talk_text_pos.x, s_talk_text_pos.y, g_menu_text_color, FONT_SMALL_2, 1.0f);
        RR_textDraw(line2, s_talk_text_pos.x, s_talk_text_pos.y + 16.0f, g_menu_text_color, FONT_SMALL_2, 1.0f);
        RR_textDraw(line3, s_talk_text_pos.x, s_talk_text_pos.y + 32.0f, g_menu_text_color, FONT_SMALL_2, 1.0f);
        RR_textDraw(line4, s_talk_text_pos.x, s_talk_text_pos.y + 48.0f, g_menu_text_color, FONT_SMALL_2, 1.0f);
        RR_buttonHintsDraw(NULL, NULL, " CONTINUE");
        if (g_menu_input[0] & MENU_INPUT_B) {
        } else if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
            s_shop_page = SHOP_PAGE_BIKES;
            g_menu_cursor = 0;
            RR_stateAdvance();
            if (g_player_info.bike < BIKE_KIND_SPORT_END) {
                weapon = g_level_weapon[g_player_info.level][0];
            } else {
                weapon = g_level_weapon[g_player_info.level][1];
            }
            if (g_player_info.weapon_count[weapon] < WEAPON_MAX_CARRIED) {
                g_player_info.weapon_count[weapon]++;
            }
            g_player_info.weapon = weapon;
        }
    }
}

static MenuLine s_pause_lines[] = {
    {"Resume", 120.0f, 60.0f, -88.0f, 0.0f, g_menu_text_color, g_pulse_color, 0.9f, FONT_LARGE},
    {"Quit", 0.0f, -40.0f, -88.0f, 0.0f, g_menu_text_color, g_pulse_color, 0.9f, FONT_LARGE},
    {"Options", 0.0f, -40.0f, -88.0f, 0.0f, g_menu_text_color, g_pulse_color, 0.9f, FONT_LARGE},
    {NULL, 0.0f, 0.0f, 0.0f, 0.0f, g_menu_text_color, g_pulse_color, 0.83f, FONT_LARGE},
};
static MenuLine s_pause_quit_lines[] = {
    {"Quit Race?", 100.0f, 50.0f, 0.0f, 0.0f, g_menu_text_color, g_pulse_color, 0.83f, FONT_LARGE},
    {"Yes", 0.0f, -40.0f, 100.0f, 0.0f, g_menu_text_color, g_pulse_color, 0.83f, FONT_LARGE},
    {"No", 0.0f, -40.0f, 100.0f, 0.0f, g_menu_text_color, g_pulse_color, 0.83f, FONT_LARGE},
    {NULL, 0.0f, 0.0f, 0.0f, 0.0f, g_menu_text_color, g_pulse_color, 0.83f, FONT_LARGE},
};
static MenuLine s_pause_options_lines[] = {
    {"Music Volume:", 78.0f, 40.0f, -110.0f, 0.0f, g_menu_text_color, g_pulse_color, 0.9f, FONT_LARGE},
    {"", 0.0f, -40.0f, 0.0f, 0.0f, g_menu_text_color, g_pulse_color, 0.9f, FONT_LARGE},
    {"Brightness:", 0.0f, -40.0f, -110.0f, 0.0f, g_menu_text_color, g_pulse_color, 0.9f, FONT_LARGE},
    {"Adjust Camera", 0.0f, -40.0f, -88.0f, 0.0f, g_menu_text_color, g_pulse_color, 0.9f, FONT_LARGE},
    {NULL, 0.0f, 0.0f, 0.0f, 0.0f, g_menu_text_color, g_pulse_color, 0.83f, FONT_LARGE},
};

u16 g_pause_camera_adjust = 0;
static s32 s_pause_page = PAUSE_PAGE_MAIN;
u16 g_intro_skip = 0;

static BoxCmd s_box_queue[15];
static BoxCmd *s_box_queue_top = s_box_queue;

// The pause menu, by s_pause_page: the main one, "Quit Race?", the options (music volume, resolution,
// brightness), and adjusting the camera with the C buttons (Z resets it).
void RR_pauseMenuRender(void) {
    f32 x;
    f32 y;
    s32 i;
    f32 value_x, value_y;
    u8 rgba[4];
    u8 buf[24];

    RR_musicMute();
    RR_colorPulse(g_pulse_yellow, g_pulse_grey);
    x = y = 0.0f;
    switch (s_pause_page) {
    case PAUSE_PAGE_MAIN:
        g_pause_camera_adjust = 0;
        if (g_menu_input[g_pause_player] & MENU_INPUT_UP) {
            g_menu_cursor--;
        } else if (g_menu_input[g_pause_player] & MENU_INPUT_DOWN) {
            g_menu_cursor++;
        }
        g_menu_cursor = RR_wrapI(g_menu_cursor, 0, 2);
        for (i = 0; (s_pause_lines + i)->text != NULL; i++) {
            if ((s_pause_lines + i)->x > 0.0f) {
                x = (s_pause_lines + i)->x;
            } else {
                x -= (s_pause_lines + i)->x;
            }
            if ((s_pause_lines + i)->y > 0.0f) {
                y = (s_pause_lines + i)->y;
            } else {
                y -= (s_pause_lines + i)->y;
            }
            RR_colorCopy(rgba, i != g_menu_cursor ? (s_pause_lines + i)->color : (s_pause_lines + i)->cursor_color);
            if ((s_pause_lines + i)->text[0]) {
                RR_textDraw((s_pause_lines + i)->text, x, y, rgba, (s_pause_lines + i)->font, (s_pause_lines + i)->scale);
            }
        }
        if ((g_menu_input[g_pause_player] & MENU_INPUT_B) || (g_menu_input[g_pause_player] & MENU_INPUT_START)) {
            g_pause_resume = 1;
            g_menu_cursor = 0;
            RR_musicFadeIn();
        } else if (g_menu_input[g_pause_player] & MENU_INPUT_A) {
            if (g_menu_cursor == 0) {
                g_pause_resume = 1;
                g_menu_cursor = 0;
                RR_musicFadeIn();
            } else if (g_menu_cursor == 1) {
                if (g_state == GAME_STATE_LEVEL_RACE || g_state == GAME_STATE_LEVEL_COUNTDOWN) {
                    s_pause_page = PAUSE_PAGE_QUIT;
                    g_menu_cursor = 2;
                } else {
                    s_pause_page = PAUSE_PAGE_MAIN;
                    g_menu_cursor = 0;
                    g_screen_change_delay = 5;
                    g_frames_to_skip = 5;
                    g_pause_quit = 1;
                    RR_musicFadeIn();
                }
            } else if (g_menu_cursor == 2) {
                s_pause_page = PAUSE_PAGE_OPTIONS;
                g_menu_cursor = 0;
            }
        }
        break;
    case PAUSE_PAGE_QUIT:
        g_pause_camera_adjust = 0;
        if (g_menu_input[g_pause_player] & MENU_INPUT_UP) {
            g_menu_cursor--;
        } else if (g_menu_input[g_pause_player] & MENU_INPUT_DOWN) {
            g_menu_cursor++;
        }
        g_menu_cursor = RR_wrapI(g_menu_cursor, 1, 2);
        for (i = 0; (s_pause_quit_lines + i)->text != NULL; i++) {
            if ((s_pause_quit_lines + i)->x > 0.0f) {
                x = (s_pause_quit_lines + i)->x;
            } else {
                x -= (s_pause_quit_lines + i)->x;
            }
            if ((s_pause_quit_lines + i)->y > 0.0f) {
                y = (s_pause_quit_lines + i)->y;
            } else {
                y -= (s_pause_quit_lines + i)->y;
            }
            RR_colorCopy(rgba, i != g_menu_cursor ? (s_pause_quit_lines + i)->color : (s_pause_quit_lines + i)->cursor_color);
            if ((s_pause_quit_lines + i)->text[0]) {
                RR_textDraw((s_pause_quit_lines + i)->text, x, y, rgba, (s_pause_quit_lines + i)->font, (s_pause_quit_lines + i)->scale);
            }
        }
        if (g_menu_input[g_pause_player] & MENU_INPUT_B) {
            s_pause_page = PAUSE_PAGE_MAIN;
            g_menu_cursor = 0;
        } else if (g_menu_input[g_pause_player] & MENU_INPUT_START) {
            g_pause_resume = 1;
            s_pause_page = PAUSE_PAGE_MAIN;
            g_menu_cursor = 0;
            RR_musicFadeIn();
        } else if (g_menu_input[g_pause_player] & MENU_INPUT_A) {
            if (g_menu_cursor == 1) {
                s_pause_page = PAUSE_PAGE_MAIN;
                g_menu_cursor = 0;
                g_screen_change_delay = 5;
                g_frames_to_skip = 5;
                g_pause_quit = 1;
                RR_musicFadeIn();
            } else {
                s_pause_page = PAUSE_PAGE_MAIN;
                g_menu_cursor = 0;
            }
        }
        break;
    case PAUSE_PAGE_OPTIONS:
        if (g_menu_input[g_pause_player] & MENU_INPUT_UP) {
            g_menu_cursor--;
        } else if (g_menu_input[g_pause_player] & MENU_INPUT_DOWN) {
            g_menu_cursor++;
        }
        g_menu_cursor = RR_wrapI(g_menu_cursor, 0, 3);
        if (g_menu_input[g_pause_player] & MENU_INPUT_LEFT) {
            switch (g_menu_cursor) {
            case 0:
                g_music_volume_race--;
                break;
            case 1:
                if (!g_low_memory && g_split_screen == SPLIT_SCREEN_1_VIEW && g_resize_clear_frames == 0) {
                    g_resolution--;
                }
                break;
            case 2:
                g_brightness -= 2;
                break;
            }
            g_music_volume_race = RR_wrapI(g_music_volume_race, 0, 10);
            g_resolution = RR_wrapI(g_resolution, RESOLUTION_NORMAL, RESOLUTION_HIGH);
            g_brightness = RR_wrapI(g_brightness, 1, 21);
        } else if (g_menu_input[g_pause_player] & MENU_INPUT_RIGHT) {
            switch (g_menu_cursor) {
            case 0:
                g_music_volume_race++;
                break;
            case 1:
                if (!g_low_memory && g_split_screen == SPLIT_SCREEN_1_VIEW && g_resize_clear_frames == 0) {
                    g_resolution++;
                }
                break;
            case 2:
                g_brightness += 2;
                break;
            }
            g_music_volume_race = RR_wrapI(g_music_volume_race, 0, 10);
            g_resolution = RR_wrapI(g_resolution, RESOLUTION_NORMAL, RESOLUTION_HIGH);
            g_brightness = RR_wrapI(g_brightness, 1, 21);
        }
        g_pause_camera_adjust = g_menu_cursor == 3;
        for (i = 0; s_pause_options_lines[i].text != NULL; i++) {
            MenuLine *line = &s_pause_options_lines[i];

            if (line->x > 0.0f) {
                x = line->x;
            } else {
                x -= line->x;
            }
            if (line->y > 0.0f) {
                y = line->y;
            } else {
                y -= line->y;
            }
            buf[0] = 0;
            switch (i) {
            case 0:
                sprintf(buf, "%d", g_music_volume_race);
                break;
            case 1:
                switch (g_resolution) {
                case RESOLUTION_NORMAL:
                default:
                    sprintf(buf, "Normal Res");
                    break;
                case RESOLUTION_WIDE:
                    sprintf(buf, "Wide Res");
                    break;
                case RESOLUTION_LETTERBOX:
                    sprintf(buf, "Letterbox Res");
                    break;
                case RESOLUTION_HIGH:
                    sprintf(buf, "High Res");
                    break;
                }
                break;
            case 2:
                sprintf(buf, "%d", g_brightness);
                break;
            }
            RR_colorCopy(rgba, i != g_menu_cursor ? line->color : line->cursor_color);
            if ((s_pause_options_lines + i)->text[0]) {
                RR_textDraw((s_pause_options_lines + i)->text, x, y, rgba, (s_pause_options_lines + i)->font, (s_pause_options_lines + i)->scale);
            }
            if (buf[0]) {
                value_x = line->value_x > 0.0f ? line->value_x : x - line->value_x;
                value_y = line->value_y > 0.0f ? line->value_y : y - line->value_y;
                RR_textDraw(buf, value_x, value_y, rgba, line->font, line->scale);
            }
        }
        if (g_menu_input[g_pause_player] & MENU_INPUT_B) {
            g_pause_camera_adjust = 0;
            s_pause_page = PAUSE_PAGE_MAIN;
            g_menu_cursor = 0;
        } else if (g_menu_input[g_pause_player] & MENU_INPUT_START) {
            g_pause_resume = 1;
            g_pause_camera_adjust = 0;
            s_pause_page = PAUSE_PAGE_MAIN;
            g_menu_cursor = 0;
            RR_musicFadeIn();
        } else if (g_menu_input[g_pause_player] & MENU_INPUT_A) {
            if (g_menu_cursor == 3) {
                s_pause_page = PAUSE_PAGE_CAMERA;
                g_menu_cursor = 0;
            }
        }
        break;
    case PAUSE_PAGE_CAMERA:
        RR_textDraw("Adjust: C-Buttons Back: A-Button", 100.0f, 150.0f, g_pulse_color, FONT_SMALL_2, 0.82f);
        RR_textDraw("Restore Default: Z-Button", 120.0f, 190.0f, g_pulse_color, FONT_SMALL_2, 0.82f);
        g_pause_camera_adjust = 1;
        if ((g_menu_input[g_pause_player] & MENU_INPUT_B) || (g_menu_input[g_pause_player] & MENU_INPUT_A)) {
            s_pause_page = PAUSE_PAGE_OPTIONS;
            g_menu_cursor = 0;
            g_pause_camera_adjust = 0;
        } else if (g_menu_input[g_pause_player] & MENU_INPUT_START) {
            g_pause_resume = 1;
            g_pause_camera_adjust = 0;
            s_pause_page = PAUSE_PAGE_MAIN;
            g_menu_cursor = 0;
        }
        if (g_menu_input[g_pause_player] & MENU_INPUT_Z) {
            RR_cameraResetZoom(g_pause_player);
        }
        break;
    }
}

// Black screen: "No Controller", "Please Power Off and Attach Controller".
void RR_noControllerRender(void) {
    f32 rgba[4];

    rgba[0] = rgba[1] = rgba[2] = 0.0f;
    rgba[3] = 1.0f;
    RR_boxQueue(0.0f, 0.0f, g_screen_width / 320.0f * 320.0f, g_screen_height / 240.0f * 240.0f,
                  rgba);
    RR_textDraw("No Controller", 60.0f, 80.0f, g_highlight_color, FONT_LARGE, 1.0f);
    RR_textDraw("Please Power Off and Attach Controller", 60.0f, 120.0f, g_highlight_color, FONT_LARGE, 0.65f);
}

// Reads the menu input, then draws the screen of the current state (the menu backdrop for
// states without one). GAME_STATE_TITLE is the boot intro, or "No Controller".
void RR_frontendRender(void) {
    RR_menuInputUpdate();
    switch (g_state) {
    case GAME_STATE_TITLE:
        if (!(g_cont_pattern & 1)) {
            RR_noControllerRender();
            RR_pakDetect();
        } else {
            RR_musicPlay();
            if (g_intro_skip == 0) {
                RR_introRender();
                return;
            }
            RR_musicStop();
            RR_pakMenuRender();
        }
        g_frame_count = 21;
        break;
    case GAME_STATE_ATTRACT_LOAD:
    case GAME_STATE_SINGLE_LOAD:
        RR_raceLoadBackdropDraw();
        break;
    case GAME_STATE_MULTI_LOAD:
        RR_multiLoadBackdropDraw();
        break;
    case GAME_STATE_LEVEL_LOAD:
        RR_levelRaceBackdropDraw();
        break;
    case GAME_STATE_SINGLE_STATS:
    case GAME_STATE_LEVEL_STATS:
    case GAME_STATE_MULTI_STATS:
        RR_statsBackdropDraw();
        break;
    case GAME_STATE_MAIN_MENU:
        RR_optionsMenuRender();
        break;
    case GAME_STATE_RACE_SETUP:
        RR_raceSetupRender();
        break;
    case GAME_STATE_GAME_SELECT:
        RR_gameSelectRender();
        break;
    case GAME_STATE_MULTI_SETUP:
        RR_multiSetupRender();
        break;
    case GAME_STATE_NAME_ENTRY:
        RR_nameEntryRender();
        break;
    case GAME_STATE_GANG_SHOP:
        RR_gangShopRender();
        break;
    case GAME_STATE_BIKE_SHOP:
        RR_bikeShopRender();
        break;
    case GAME_STATE_RACE_SELECT:
        RR_levelMenuRender();
        break;
    case GAME_STATE_WRECKED_BILL:
        RR_repairBillRender();
        break;
    case GAME_STATE_WRECKED_CARD:
        RR_wreckedCardRender();
        break;
    case GAME_STATE_BUSTED_FINE:
        RR_bustedFineRender();
        break;
    case GAME_STATE_BUSTED_CARD:
        RR_bustedCardRender();
        break;
    case GAME_STATE_NOT_QUALIFIED:
        RR_raceEndBackdropDraw();
        break;
    case GAME_STATE_QUALIFIED:
        RR_qualifiedBackdropDraw();
        break;
    case GAME_STATE_GAME_OVER:
        RR_gameOverRender();
        break;
    case GAME_STATE_LEVEL_WELCOME:
        RR_levelWelcomeRender();
        break;
    case GAME_STATE_CODE_REWARD:
        RR_codeRewardRender();
        break;
    default:
        RR_menuBackdropDraw();
        break;
    }
}

// The button hints along the bottom of the menu screens: up to three "<glyph> <text>" pairs
// ("+", "B" and "A" glyphs in their own colours), centred as a group. NULL skips a pair.
void RR_buttonHintsDraw(char *plus_hint, char *b_hint, char *a_hint) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    f32 plus_width, b_width, a_width, x;

    if (plus_hint) {
        plus_width = (strlen(plus_hint) + 2) * 5.0f + 6.0f;
    } else {
        plus_width = 0.0f;
    }
    if (b_hint) {
        b_width = (strlen(b_hint) + 2) * 5.0f + 6.0f;
    } else {
        b_width = 0.0f;
    }
    if (a_hint) {
        a_width = (strlen(a_hint) + 2) * 5.0f + 6.0f;
    } else {
        a_width = 0.0f;
    }
    x = (88.0f - plus_width - b_width - a_width) * 0.5f;
    x += 211.0f;
    if (plus_hint) {
        RR_textDrawEx("+", x * sx, sy * 206.0f, s_hint_plus_color[0] * 255.0f, s_hint_plus_color[1] * 255.0f,
                      s_hint_plus_color[2] * 255.0f, s_hint_plus_color[3] * 255.0f, 0, 0, 0, 0, FONT_SMALL_2, 0, 1,
                      1.0f);
        RR_textDraw(plus_hint, x + 6.0f, 207.0f, s_hint_text_color, FONT_SMALL_2, 0.82f);
    }
    x += plus_width;
    if (b_hint) {
        RR_textDrawEx("B", x * sx, sy * 206.0f, s_hint_b_color[0] * 255.0f, s_hint_b_color[1] * 255.0f,
                      s_hint_b_color[2] * 255.0f, s_hint_b_color[3] * 255.0f, 0, 0, 0, 0, FONT_SMALL_2, 0, 1, 1.0f);
        RR_textDraw(b_hint, x + 6.0f, 207.0f, s_hint_text_color, FONT_SMALL_2, 0.82f);
    }
    x += b_width;
    if (a_hint) {
        RR_textDrawEx("A", x * sx, sy * 206.0f, s_hint_a_color[0] * 255.0f,
                      s_hint_a_color[1] * 255.0f, s_hint_a_color[2] * 255.0f, s_hint_a_color[3] * 255.0f, 0, 0,
                      0, 0, FONT_SMALL_2, 0, 1, 1.0f);
        RR_textDraw(a_hint, x + 6.0f, 207.0f, s_hint_text_color, FONT_SMALL_2, 0.82f);
    }
}

// Queues a filled box; RR_boxQueueFlush draws the queue.
void RR_boxQueue(f32 x, f32 y, f32 w, f32 h, f32 *rgba) {
    BoxCmd *b = s_box_queue_top;

    b->x = x;
    b->y = y;
    b->w = w;
    b->h = h;
    b->rgba[0] = rgba[0];
    b->rgba[1] = rgba[1];
    b->rgba[2] = rgba[2];
    b->rgba[3] = rgba[3];
    s_box_queue_top = b + 1;
}

// Draws the queued boxes, last queued first, and empties the queue.
void RR_boxQueueFlush(void) {
    for (s_box_queue_top--; s_box_queue_top >= s_box_queue; s_box_queue_top--) {
        RR_rectFill(s_box_queue_top->x, s_box_queue_top->y, s_box_queue_top->w,
                    s_box_queue_top->h, s_box_queue_top->rgba);
    }
    s_box_queue_top = s_box_queue;
}

// Draws a filled rectangle: sets the 2D render state and the primitive colour, then an
// untextured, scissored texture rectangle (clamped to 0 on the left and top).
void RR_rectFill(f32 x, f32 y, f32 w, f32 h, f32 *rgba) {
    g_combine_mode = 0;
    g_texture_loaded = NULL;
    gCmd(g_gfx_head++, 0xE7000000, 0);
    gCmd(g_gfx_head++, 0xE3000A01, 0);
    gCmd(g_gfx_head++, 0xE3000C00, 0);
    gCmd(g_gfx_head++, 0xE3001001, 0);
    gCmd(g_gfx_head++, 0xE3000F00, 0);
    gCmd(g_gfx_head++, 0xE2001E01, 1);
    gCmd(g_gfx_head++, 0xE3001201, 0x2000);
    gCmd(g_gfx_head++, 0xE200001C, 0x504240);
    gCmd(g_gfx_head++, 0xE7000000, 0);
    gCmd(g_gfx_head++, 0xFA000000,
         SHIFTL(rgba[0] * 255.0f, 24, 8) | SHIFTL(rgba[1] * 255.0f, 16, 8) |
             SHIFTL(rgba[2] * 255.0f, 8, 8) | SHIFTL(rgba[3] * 255.0f, 0, 8));
    gCmd(g_gfx_head++, 0xFCFFFFFF, 0xFFFDF6FB);
    gCmd(g_gfx_head++, 0xD7000000, 0x80008000);
    gCmd(g_gfx_head++,
         0xE4000000 | SHIFTL(MAX((s16)((x + w) * 4.0f), 0), 12, 12) |
             SHIFTL(MAX((s16)((y + h) * 4.0f), 0), 0, 12),
         SHIFTL(MAX((s16)(x * 4.0f), 0), 12, 12) | SHIFTL(MAX((s16)(y * 4.0f), 0), 0, 12));
    gCmd(g_gfx_head++, 0xE1000000, 0);
    gCmd(g_gfx_head++, 0xF1000000, 0);
}

// Moves s_menu_slide towards 0 by a clamped fraction of itself; snaps to 0 below 0.001.
void RR_menuSlideUpdate(void) {
    s_menu_slide -= RR_clampF(s_menu_slide * s_menu_slide_rate, s_menu_slide_min_step, s_menu_slide_max_step);
    if (s_menu_slide < 0.001f) {
        s_menu_slide = 0.0f;
    }
}

void RR_menuSlideStart(void) {
    s_menu_slide = 1.0f;
}

// Draws a string of button codes as glyph sprites, 18 apart: A B Z L R S (Start), ^ < > v (C buttons),
// u l d r (D-pad; d shows right and r down, nothing uses them); '&' and '|' draw the words "and" / "or".
// Stops at any other character.
void RR_buttonGlyphsDraw(u8 *str, f32 x, f32 y) {
    s32 i;
    s32 sprite;

    x += 8.0f;
    y += 8.0f;
    for (i = 0; str[i] != 0; i++) {
        switch (str[i]) {
        case 'A':
            sprite = UI_SPRITE_BUTTON_A;
            break;
        case 'B':
            sprite = UI_SPRITE_BUTTON_B;
            break;
        case 'Z':
            sprite = UI_SPRITE_BUTTON_Z;
            break;
        case 'L':
            sprite = UI_SPRITE_BUTTON_L;
            break;
        case 'R':
            sprite = UI_SPRITE_BUTTON_R;
            break;
        case 'S':
            sprite = UI_SPRITE_BUTTON_START;
            break;
        case '^':
            sprite = UI_SPRITE_BUTTON_C_UP;
            break;
        case '<':
            sprite = UI_SPRITE_BUTTON_C_LEFT;
            break;
        case '>':
            sprite = UI_SPRITE_BUTTON_C_RIGHT;
            break;
        case 'v':
            sprite = UI_SPRITE_BUTTON_C_DOWN;
            break;
        case 'u':
            sprite = UI_SPRITE_BUTTON_D_UP;
            break;
        case 'l':
            sprite = UI_SPRITE_BUTTON_D_LEFT;
            break;
        case 'd':
            sprite = UI_SPRITE_BUTTON_D_RIGHT;
            break;
        case 'r':
            sprite = UI_SPRITE_BUTTON_D_DOWN;
            break;
        case '&':
            RR_textDraw("and", x - 8.0f, y - 6.0f, g_menu_text_color, FONT_SMALL_2, 0.82f);
            x += 2.0f;
            sprite = 0;
            break;
        case '|':
            RR_textDraw("or", x - 8.0f, y - 6.0f, g_menu_text_color, FONT_SMALL_2, 0.82f);
            x -= 2.0f;
            sprite = 0;
            break;
        default:
            return;
        }
        if (sprite) {
            RR_spriteDraw(g_ui_sprites, sprite, x, y, 0.0f, 0, 0, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                          1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
        }
        x += 18.0f;
    }
}
