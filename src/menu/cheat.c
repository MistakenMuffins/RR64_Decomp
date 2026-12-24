// Button codes (0x8007D8D0 - 0x8007DC90). RR_cheatInput follows the buttons the first controller presses in
// the menus and switches on the cheat whose code they complete; RR_cheatCodeToText turns a code into text for the
// front end's button-glyph drawer. RR_roadObjectDefsLoad loads the file of how each kind of roadside object collides
// and lists its records.
#include "common.h"
#include "cheat.h"
#include "load.h"
#include "pad.h"
#include "road.h"
#include "sound.h"

extern u8 s_road_object_file_rom;
extern u8 g_spawn_points_rom;
extern u8 s_cheat_buttons[8];    // the last buttons, as code bits
extern s32 s_cheat_button_count;      // number of buttons so far

void RR_roadObjectDefsLoad(void) {
    s32 i;
    DfEnt *ent;

    RR_loadAlloc(&s_road_object_file, 0, &g_spawn_points_rom - &s_road_object_file_rom, (u32)&s_road_object_file_rom);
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
    if (buttons & 1) {
        code = 8;
    } else if (buttons & 2) {
        code = 4;
    } else if (buttons & 8) {
        code = 1;
    } else if (buttons & 4) {
        code = 2;
    } else if (buttons & 0x10) {
        code = 0x20;
    } else if (buttons & 0x20) {
        code = 0x10;
    } else if (buttons & 0x2000) {
        code = 0x40;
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
                    s_cheat_buttons[7] = 0x80;
                    s_cheat_buttons[6] = 0x80;
                    s_cheat_buttons[5] = 0x80;
                    s_cheat_buttons[4] = 0x80;
                    s_cheat_buttons[3] = 0x80;
                    s_cheat_buttons[2] = 0x80;
                    s_cheat_buttons[1] = 0x80;
                    s_cheat_buttons[0] = 0x80;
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
            case 0xFF:
                text[i] = 0;
                return;
            case 0x40:
                text[i] = 0x5A;
                break;
            case 0x10:
                text[i] = 0x4C;
                break;
            case 0x20:
                text[i] = 0x52;
                break;
            case 1:
                text[i] = 0x5E;
                break;
            case 4:
                text[i] = 0x3C;
                break;
            case 8:
                text[i] = 0x3E;
                break;
            case 2:
                text[i] = 0x76;
                break;
        }
    }
    text[i] = 0;
}
