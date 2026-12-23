// 0x80018020 - ; first functions of a new file.
#include "common.h"
#include "include_asm.h"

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

// Clears four fields of every object in the current set.
void func_8001802C(void) {
    s32 i;
    s32 j;

    for (i = 0; i < D_8009DBF8; i++) {
        for (j = 0; j < 11; j++) {
            D_800B74B0[D_8009DC2C][i][j].obj->unk10 = 0;
            D_800B74B0[D_8009DC2C][i][j].obj->unk18 = 0;
            D_800B74B0[D_8009DC2C][i][j].obj->unk14 = 0;
            D_800B74B0[D_8009DC2C][i][j].obj->unk1C = 0;
        }
    }
}

void func_800180C4(f32 x) {
    if (x < 166.66666667) {
        D_8009DBF0 = x;
        D_8009DBF4 = D_8009DBF4 * 0.9f + x * 0.1f;
    }
}
