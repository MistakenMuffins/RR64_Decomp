// UPDATE 2026-12-23: tools/egcs_cc.sh now uses -fstructure-noalias, which fixes the load-ordering
// limitation described below. func_8001802C matches and is in src/; counts for the rest are out of date.
// func_8001802C: best attempt, 19 of 38 instructions differ. The ROM also hoists the
// loop-bound read (a register copy, $t1) and loads D_8009DC2C after the n <= 0 test.

#include "common.h"

typedef struct Unk74B0Obj {
    u8 pad0[0x10];
    s32 unk10;
    s32 unk14;
    s32 unk18;
    s32 unk1C;
} Unk74B0Obj;

typedef struct Unk74B0 {
    Unk74B0Obj *obj;
    s32 unk4;
    s32 unk8;
} Unk74B0;

extern s32 D_8009DBF8;
extern s32 D_8009DC2C;
extern Unk74B0 D_800B74B0[][85][11];
extern f32 D_8009DBF0;
extern f32 D_8009DBF4;

void func_80018020(s32 x) {
    D_8009DC2C = x;
}

void func_8001802C(void) {
    s32 n = D_8009DBF8;
    s32 k = D_8009DC2C;
    s32 i;
    s32 j;

    for (i = 0; i < n; i++) {
        for (j = 0; j < 11; j++) {
            D_800B74B0[k][i][j].obj->unk10 = 0;
            D_800B74B0[k][i][j].obj->unk18 = 0;
            D_800B74B0[k][i][j].obj->unk14 = 0;
            D_800B74B0[k][i][j].obj->unk1C = 0;
        }
    }
}

