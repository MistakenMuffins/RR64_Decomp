// Button codes (0x8007D970 - 0x8007DC90). RR_cheatInput follows the buttons the first controller presses in
// the menus and switches on the cheat whose code they complete; RR_cheatCodeToText turns a code into text for the
// front end's button-glyph drawer.
#include "common.h"
#include "audio/sfx.h"
#include "core/pad.h"
#include "menu/cheat.h"

// Short names for the code table.
#define C_UP CHEAT_BUTTON_C_UP
#define C_DOWN CHEAT_BUTTON_C_DOWN
#define C_LEFT CHEAT_BUTTON_C_LEFT
#define C_RIGHT CHEAT_BUTTON_C_RIGHT
#define L CHEAT_BUTTON_L
#define R CHEAT_BUTTON_R
#define Z CHEAT_BUTTON_Z

u8 g_cheat_codes[CHEAT_COUNT][8] = {
    {C_UP, C_DOWN, C_LEFT, C_RIGHT, Z, R, L, R},                     // CHEAT_SHOW_POSITION
    {C_UP, C_UP, L, C_DOWN, Z, L, Z, C_UP},                          // CHEAT_ALL_LEVELS
    {R, C_RIGHT, Z, R, L, C_UP, C_LEFT, C_UP},                       // CHEAT_LEVEL_2
    {R, C_RIGHT, C_RIGHT, C_RIGHT, R, C_LEFT, C_DOWN, Z},            // CHEAT_LEVEL_3
    {R, C_LEFT, C_RIGHT, C_DOWN, C_RIGHT, C_RIGHT, C_LEFT, C_LEFT},  // CHEAT_LEVEL_4
    {Z, C_RIGHT, C_DOWN, C_LEFT, C_RIGHT, C_RIGHT, Z, L},            // CHEAT_LEVEL_5
    {C_DOWN, C_RIGHT, C_UP, C_LEFT, Z, Z, L, C_LEFT},                // CHEAT_SCOOTER
    {C_UP, C_LEFT, C_LEFT, C_RIGHT, L, R, C_DOWN, Z},                // CHEAT_INSANITY
    {Z, C_LEFT, C_DOWN, C_LEFT, Z, L, R, C_DOWN},                    // CHEAT_COP_MODE
    {C_UP, C_UP, C_UP, C_UP, C_DOWN, L, C_LEFT, Z},                  // CHEAT_ALL_WEAPONS
    {L, L, L, L, R, R, R, R},                                        // CHEAT_DOUBLE_DAMAGE
    {L, L, R, R, L, C_UP, C_RIGHT, Z},                               // CHEAT_QUAD_DAMAGE
    {R, C_RIGHT, R, C_RIGHT, L, C_LEFT, L, C_LEFT},                  // CHEAT_MOSTLY_COPS
    {C_RIGHT, C_RIGHT, C_LEFT, C_LEFT, L, Z, C_LEFT, C_UP},          // CHEAT_DEBUG_BARS
    {Z, Z, L, L, L, L, Z, Z},                                        // CHEAT_NO_PRESS_START
};

u16 g_cheats[CHEAT_COUNT] = {0};

// The last buttons, as code bits.
static u8 s_cheat_buttons[8] = {
    CHEAT_BUTTON_NONE, CHEAT_BUTTON_NONE, CHEAT_BUTTON_NONE, CHEAT_BUTTON_NONE,
    CHEAT_BUTTON_NONE, CHEAT_BUTTON_NONE, CHEAT_BUTTON_NONE, CHEAT_BUTTON_NONE,
};
static s32 s_cheat_button_count = 0;    // number of buttons so far

void RR_cheatInput(void) {
    s32 i, j, k, n;
    s32 same;
    s32 hit;
    u16 buttons;
    u8 code;

    buttons = g_menu_buttons[0];
    code = 0;
    if (buttons & CONTROLLER_BUTTON_C_RIGHT) {
        code = CHEAT_BUTTON_C_RIGHT;
    } else if (buttons & CONTROLLER_BUTTON_C_LEFT) {
        code = CHEAT_BUTTON_C_LEFT;
    } else if (buttons & CONTROLLER_BUTTON_C_UP) {
        code = CHEAT_BUTTON_C_UP;
    } else if (buttons & CONTROLLER_BUTTON_C_DOWN) {
        code = CHEAT_BUTTON_C_DOWN;
    } else if (buttons & CONTROLLER_BUTTON_R) {
        code = CHEAT_BUTTON_R;
    } else if (buttons & CONTROLLER_BUTTON_L) {
        code = CHEAT_BUTTON_L;
    } else if (buttons & CONTROLLER_BUTTON_Z) {
        code = CHEAT_BUTTON_Z;
    }
    if (code != 0) {
        s_cheat_buttons[s_cheat_button_count % 8] = code;
        s_cheat_button_count++;
    }
    for (i = 0; i < CHEAT_COUNT; i++) {
        if (g_cheats[i] == 0) {
            for (j = 0; j < 8; j++) {
                // the codes may start anywhere in the ring
                same = 1;
                for (k = 0; k < 8; k++) {
                    n = (j + k) % 8;
                    hit = same && (s_cheat_buttons[n] & g_cheat_codes[i][k]);
                    same = hit;
                }
                if (hit) {
                    g_cheats[i] = hit;
                    s_cheat_button_count = 0;
                    s_cheat_buttons[7] = CHEAT_BUTTON_NONE;
                    s_cheat_buttons[6] = CHEAT_BUTTON_NONE;
                    s_cheat_buttons[5] = CHEAT_BUTTON_NONE;
                    s_cheat_buttons[4] = CHEAT_BUTTON_NONE;
                    s_cheat_buttons[3] = CHEAT_BUTTON_NONE;
                    s_cheat_buttons[2] = CHEAT_BUTTON_NONE;
                    s_cheat_buttons[1] = CHEAT_BUTTON_NONE;
                    s_cheat_buttons[0] = CHEAT_BUTTON_NONE;
                    RR_sfxNotice();
                    break;
                }
            }
        }
    }
}

void RR_cheatCodeToText(u8 *code, u8 *text) {
    s32 i;

    for (i = 0; i < 8; i++) {
        switch (code[i]) {
            case CHEAT_BUTTON_END:
                text[i] = 0;
                return;
            case CHEAT_BUTTON_Z:
                text[i] = 'Z';
                break;
            case CHEAT_BUTTON_L:
                text[i] = 'L';
                break;
            case CHEAT_BUTTON_R:
                text[i] = 'R';
                break;
            case CHEAT_BUTTON_C_UP:
                text[i] = '^';
                break;
            case CHEAT_BUTTON_C_LEFT:
                text[i] = '<';
                break;
            case CHEAT_BUTTON_C_RIGHT:
                text[i] = '>';
                break;
            case CHEAT_BUTTON_C_DOWN:
                text[i] = 'v';
                break;
        }
    }
    text[i] = 0;
}
