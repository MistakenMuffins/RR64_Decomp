#ifndef SAVE_H
#define SAVE_H

// Saved games on the Controller Pak (save.c).
#include "common.h"
#include "race/race.h"

#define SAVE_SLOT_COUNT 6

extern s32 g_pak_error[4];      // PAK_ number per controller, from osPfsInitPak and the calls after it
extern u16 g_pak_pages_full;    // no free pages on the pak

s32 RR_pakScan(void);           // reads the pak's files if that is still to do; returns a PAK_ number
void RR_pakReinit(void);        // tries to repair a corrupted pak
void RR_pakStateReset(void);    // the next RR_pakScan reads the pak again
void RR_pakMenuRender(void);

// The slots, 0 to SAVE_SLOT_COUNT - 1.
s32 RR_saveSlotInfo(s32 slot, char *name, s32 *level, s32 *money);  // returns SAVE_SLOT_; sets the rest if used
// Both return 1 when done, else a PAK_ERROR_ number, or -1 for SAVE_SLOT_NO_ROOM.
s32 RR_saveRead(s32 slot, PlayerInfo *data);
s32 RR_saveWrite(s32 slot, PlayerInfo *data);

#endif
