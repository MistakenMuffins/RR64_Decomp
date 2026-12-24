// Whether the race is over (0x800740A0 - 0x800741FC).
#include "common.h"
#include "bike.h"
#include "race.h"
#include "state.h"

extern Racer D_800D8570[];
extern u16 D_800A2192;          // the clocks stand still

s32 func_800740A0(void) {
    s32 over = 0;

    switch (D_800D8520.mode) {
    case 8:
        if (D_800D7620.perps == 0 || D_800D7620.unk3C > 0 || D_800D8570[0].rider->unk4F8 <= 0.0f) {
            over = 1;
        }
        break;
    case 6:
        if (D_800D7730[0].score == 7) {
            over = 1;
        }
        break;
    case 7:
        if (D_800D7730[0].score == 3) {
            over = 1;
        }
        break;
    case 5:
        if (D_800D7620.unk3C > 0) {
            over = 1;
        }
        break;
    case 1:
    case 2:
    case 3:
    case 4:
    default:
        if (D_800D7620.perps == 0) {
            over = 1;
        } else if (D_800A6578 >= 2) {
            if (D_800D7620.unk28 == 0) {
                over = 1;
            }
        } else if (D_800D7620.unk28 == 0 && D_800A65F4 > 0.0f && D_800A65F4 + 5.0f < g_clock) {
            over = 1;
        }
        break;
    }
    return over;
}

void func_800741E0(void) {
    D_800A2192 = 0;
    D_800A65A8 = 0;
}

void func_800741F4(void) {
}
