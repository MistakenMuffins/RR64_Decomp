#ifndef PAD_H
#define PAD_H

// Controllers, Rumble Paks and Controller Paks (pad.c).
#include "common.h"
#include "ultra.h"

// This game's files on a Controller Pak.
#define COMPANY_CODE 0x3738         // "78"
#define GAME_CODE 0x4E524F45        // "NROE"

extern u16 g_controller_buttons[MAX_PLAYERS];     // held now
extern u16 g_controller_changed[MAX_PLAYERS];     // changed since the last frame
extern u16 g_menu_buttons[MAX_PLAYERS];           // changed and held: just pressed
extern s8 g_stick_x[MAX_PLAYERS];
extern s8 g_stick_y[MAX_PLAYERS];
extern u8 g_cont_pattern;               // osContInit's bit pattern (bit n: controller n+1 present)
extern s16 g_rumble[MAX_PLAYERS];                 // frames left to rumble
extern u16 g_has_controller_pak[MAX_PLAYERS];     // 1: Controller Pak in the slot

void RR_padInit(void);
void RR_padUpdate(u32 mask);
void RR_rumbleDetect(void);
void RR_rumbleUpdate(void);
void RR_rumbleStopAll(void);

// Controller Paks. chan: the controller.
void RR_pakDetect(void);
void RR_pakNameToAscii(u8 *src, u8 *dst, s32 n);
void RR_pakNameFromAscii(u8 *src, u8 *dst, s32 n);
s32 RR_pakNumFiles(s32 chan, s32 *max_files, s32 *files_used);
s32 RR_pakFreeBytes(s32 chan, s32 *free_bytes);
s32 RR_pakFileRead(s32 chan, u8 *game_name, u8 *ext_name, s32 size, void *buf);
s32 RR_pakFileWrite(s32 chan, u8 *game_name, u8 *ext_name, s32 size, void *buf);
s32 RR_pakFileDelete(s32 chan, u16 company, u32 game, u8 *game_name, u8 *ext_name);
s32 RR_pakFileStates(s32 chan, PfsState *states, s32 *errs, s32 count);
s32 RR_pakRepairId(s32 chan);

#endif
