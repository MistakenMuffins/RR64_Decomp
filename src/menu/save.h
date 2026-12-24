#ifndef SAVE_H
#define SAVE_H

// Saved games on the Controller Pak (save.c).
#include "common.h"
#include "race/race.h"

extern s32 g_pak_error[4];      // osPfsInitPak's result
extern u16 g_pak_pages_full;    // no free pages on the pak

s32 RR_pakScan(void);
void RR_pakReinit(void);
void RR_pakStateReset(void);
void RR_pakMenuRender(void);
s32 RR_saveSlotInfo(s32 slot, char *name, s32 *a, s32 *b);
s32 RR_saveRead(s32 slot, PlayerInfo *data);
s32 RR_saveWrite(s32 slot, PlayerInfo *data);

#endif
