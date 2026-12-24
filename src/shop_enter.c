// Going into the bike shop (0x80073930 - 0x80073A6C): states 45 and 46.
#include "common.h"
#include "race.h"
#include "event.h"
#include "state.h"

extern s32 D_800A66B0;          // bike shown, index in the level's list
extern Unk800D8510 *D_800A6854[];   // the bikes for sale, per level
extern u16 D_8009EAE8[4];       // the skin was picked by hand
extern s32 D_8009F400[];
extern u32 D_8009F670[];        // skin per player
extern s32 D_8009F660[];
extern s32 D_8009F5D8[];


void func_80073930(void) {
}

void func_80073938(void) {
}

// The next level's bikes, with the player's own skin.
void func_80073940(void) {
    s32 on;

    RR_screenReset();
    on = 1;
    D_800A66B0 = 0;
    D_800A66B4 = 0;
    D_800A65A8 = on;
    D_800D8510 = *D_800A6854[D_800D6A40.level + 1];
    D_8009EAE8[0] = on;
    D_8009F400[0] = D_8009F670[0] = D_800D6A40.skin;
    D_8009F5D8[0] = D_8009F660[0] = D_800D8510.bike;
}

void func_800739E8(void) {
    RR_screenReset();
    D_800A66B0 = 0;
    D_800A66B4 = 0;
    D_800A65A8 = 1;
    D_800D8510 = *D_800A6854[D_800D6A40.level];
    D_8009F5D8[0] = D_8009F660[0] = D_800D8510.bike;
}
