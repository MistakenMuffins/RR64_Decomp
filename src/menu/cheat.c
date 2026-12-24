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

u8 g_cheat_codes[CHEAT_COUNT][CHEAT_CODE_LENGTH] = {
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

// The last buttons, a ring.
static u8 s_cheat_buttons[CHEAT_CODE_LENGTH] = {
    CHEAT_BUTTON_NONE, CHEAT_BUTTON_NONE, CHEAT_BUTTON_NONE, CHEAT_BUTTON_NONE,
    CHEAT_BUTTON_NONE, CHEAT_BUTTON_NONE, CHEAT_BUTTON_NONE, CHEAT_BUTTON_NONE,
};
static s32 s_cheat_button_count = 0;    // number of buttons so far

// Follows the first controller's buttons for the cheat codes and switches on a cheat whose code is complete.
// Takes one new button a frame (if several: the C buttons first, then R, L, Z) into a ring of the last 8, then
// compares the ring, from each of its 8 places on, with the code of every cheat that is still off. A hit sets
// the cheat's g_cheats entry to 1, empties the ring and plays a sound. A cheat can't be switched off again here.
// Called from the main menu and the race setup. See ORIGINAL BUG below.
void RR_cheatInput(void) {
    s32 cheat, start, press, slot;
    s32 same;
    s32 hit;
    u16 buttons;
    u8 pressed;

    buttons = g_menu_buttons[0];
    pressed = 0;
    if (buttons & CONTROLLER_BUTTON_C_RIGHT) {
        pressed = CHEAT_BUTTON_C_RIGHT;
    } else if (buttons & CONTROLLER_BUTTON_C_LEFT) {
        pressed = CHEAT_BUTTON_C_LEFT;
    } else if (buttons & CONTROLLER_BUTTON_C_UP) {
        pressed = CHEAT_BUTTON_C_UP;
    } else if (buttons & CONTROLLER_BUTTON_C_DOWN) {
        pressed = CHEAT_BUTTON_C_DOWN;
    } else if (buttons & CONTROLLER_BUTTON_R) {
        pressed = CHEAT_BUTTON_R;
    } else if (buttons & CONTROLLER_BUTTON_L) {
        pressed = CHEAT_BUTTON_L;
    } else if (buttons & CONTROLLER_BUTTON_Z) {
        pressed = CHEAT_BUTTON_Z;
    }
    // Into the ring.
    if (pressed != 0) {
        s_cheat_buttons[s_cheat_button_count % CHEAT_CODE_LENGTH] = pressed;
        s_cheat_button_count++;
    }
    // Does the ring hold the code of a cheat that is still off?
    for (cheat = 0; cheat < CHEAT_COUNT; cheat++) {
        if (g_cheats[cheat] == 0) {
            for (start = 0; start < CHEAT_CODE_LENGTH; start++) {
                // ORIGINAL BUG (likely): this should start at the ring's oldest button only, not at every place.
                // In the game a code also works from its middle on (its last buttons, then its first ones).
                // the code may start anywhere in the ring
                same = 1;
                for (press = 0; press < CHEAT_CODE_LENGTH; press++) {
                    slot = (start + press) % CHEAT_CODE_LENGTH;
                    hit = same && (s_cheat_buttons[slot] & g_cheat_codes[cheat][press]);
                    same = hit;
                }
                if (hit) {
                    g_cheats[cheat] = hit;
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

// Turns a code (CHEAT_CODE_LENGTH buttons) into the text RR_buttonGlyphsDraw takes, one character a button: Z, L, R,
// ^ < > v for the C buttons. CHEAT_BUTTON_END ends the text early; a 0 is always put at its end, so text needs
// CHEAT_CODE_LENGTH + 1 bytes. An unknown button leaves its place in text as it was.
void RR_cheatCodeToText(u8 *code, u8 *text) {
    s32 i;

    for (i = 0; i < CHEAT_CODE_LENGTH; i++) {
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
