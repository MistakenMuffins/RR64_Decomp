// Button codes (0x8007D8D0 - 0x8007DC90). func_8007D970 follows the buttons the first controller presses in
// the menus and switches on the cheat whose code they complete; func_8007DB5C turns a code into text for the
// front end's button-glyph drawer. func_8007D8D0 loads the file of how each kind of roadside object collides
// and lists its records.
#include "common.h"
#include "cheat.h"
#include "load.h"
#include "pad.h"
#include "road.h"
#include "sound.h"

extern u8 D_B1303200;
extern u8 D_B1304DC0;
extern u8 D_800A77E8[8];    // the last buttons, as code bits
extern s32 D_800A77F0;      // number of buttons so far

void func_8007D8D0(void) {
    s32 i;
    DfEnt *ent;

    func_8000CD34(&D_800DF6C0, 0, &D_B1304DC0 - &D_B1303200, (u32)&D_B1303200);
    ent = &D_800DF6C0->first;
    D_800A7730 = D_800DF6C0->count;
    for (i = 0; i < D_800A7730; i++) {
        D_800DF210[i] = ent;
        ent = (DfEnt *)((DfPart *)(&ent->sub + ent->num_subs) + ent->num_parts);
    }
}

void func_8007D970(void) {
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
        D_800A77E8[D_800A77F0 % 8] = code;
        D_800A77F0++;
    }
    for (i = 0; i < CHEAT_COUNT; i++) {
        if (D_800A77C8[i] == 0) {
            for (j = 0; j < 8; j++) {
                // the codes may start anywhere in the ring
                same = 1;
                for (k = 0; k < 8; k++) {
                    n = (j + k) % 8;
                    hit = same && (D_800A77E8[n] & D_800A7750[i][k]);
                    same = hit;
                }
                if (hit) {
                    D_800A77C8[i] = hit;
                    D_800A77F0 = 0;
                    D_800A77E8[7] = 0x80;
                    D_800A77E8[6] = 0x80;
                    D_800A77E8[5] = 0x80;
                    D_800A77E8[4] = 0x80;
                    D_800A77E8[3] = 0x80;
                    D_800A77E8[2] = 0x80;
                    D_800A77E8[1] = 0x80;
                    D_800A77E8[0] = 0x80;
                    func_800561D0();
                    break;
                }
            }
        }
    }
}

void func_8007DB5C(u8 *code, u8 *text) {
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
