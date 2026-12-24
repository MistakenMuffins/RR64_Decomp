// Button codes (0x8007D8D0 - 0x8007DC90). RR_cheatInput follows the buttons the first controller presses in
// the menus and switches on the cheat whose code they complete; RR_cheatCodeToText turns a code into text for the
// front end's button-glyph drawer. RR_roadObjectDefsLoad loads the file of how each kind of roadside object collides
// and lists its records.
#include "common.h"
#include "audio/sfx.h"
#include "core/load.h"
#include "core/pad.h"
#include "menu/cheat.h"

extern u8 s_road_object_file_rom;
extern u8 s_cheat_buttons[8];       // the last buttons, as code bits
extern s32 s_cheat_button_count;    // number of buttons so far
extern DfFile *s_road_object_file;
extern s32 s_road_object_def_count;

void RR_roadObjectDefsLoad(void) {
    s32 i;
    DfEnt *ent;

    RR_loadAlloc(&s_road_object_file, HEAP_GENERAL, &g_spawn_points_rom - &s_road_object_file_rom,
                 (u32)&s_road_object_file_rom);
    ent = &s_road_object_file->first;
    s_road_object_def_count = s_road_object_file->count;
    for (i = 0; i < s_road_object_def_count; i++) {
        g_road_object_defs[i] = ent;
        ent = (DfEnt *)((DfPart *)(&ent->sub + ent->num_subs) + ent->num_parts);
    }
}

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
