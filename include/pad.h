#ifndef PAD_H
#define PAD_H

// Controllers, Rumble Paks and Controller Paks (pad.c), with the libultra types they use.
#include "common.h"
#include "sched.h"

// One controller's state as osContInit reports it.
typedef struct OSContStatus {
    u16 type;               // 4: standard controller
    u8 status;              // 1: something is in the pak slot
    u8 errno;
} OSContStatus; // 0x4

typedef struct OSContPad {
    u16 button;
    s8 stick_x;
    s8 stick_y;
    u8 errno;               // not 0: no answer from the controller
} OSContPad; // 0x6

// A Controller Pak or Rumble Pak (libultra's layout).
typedef struct OSPfs {
    s32 status;
    OSMesgQueue *queue;
    s32 channel;
    u8 id[32];
    u8 label[32];
    s32 version;
    s32 dir_size;
    s32 inode_table;
    s32 minode_table;
    s32 dir_table;
    s32 inode_start_page;
    u8 banks;
    u8 activebank;
} OSPfs; // 0x68

// One file on a Controller Pak (libultra's OSPfsState).
typedef struct PfsState {
    u32 file_size;
    u32 game_code;
    u16 company_code;
    u8 ext_name[4];
    u8 game_name[16];
} PfsState; // 0x20

extern u16 g_controller_buttons[4]; // held now
extern u16 g_controller_pressed[4]; // changed since the last frame
extern u16 g_menu_buttons[4];       // changed and held: just pressed
extern s8 g_stick_x[4];
extern s8 g_stick_y[4];
extern u8 g_cont_pattern;           // osContInit's bit pattern (bit n: controller n+1 present)
extern u16 g_has_controller_pak[4];           // 1: Controller Pak in the slot
extern s16 g_rumble[4];           // frames left to rumble
extern s32 g_pak_error[4];          // osPfsInitPak's result

void RR_rumbleStopAll(void);
void RR_padInit(void);
void RR_pakDetect(void);
void RR_padUpdate(u32 mask);
void RR_pakNameToAscii(u8 *src, u8 *dst, s32 n);
void RR_pakNameFromAscii(u8 *src, u8 *dst, s32 n);
s32 RR_pakNumFiles(s32 chan, s32 *max_files, s32 *files_used);
s32 RR_pakFreeBytes(s32 chan, s32 *free_bytes);
s32 RR_pakFileRead(s32 chan, u8 *game_name, u8 *ext_name, s32 size, void *buf);
s32 RR_pakFileWrite(s32 chan, u8 *game_name, u8 *ext_name, s32 size, void *buf);
s32 RR_pakFileDelete(s32 chan, u16 company, u32 game, u8 *game_name, u8 *ext_name);
s32 RR_pakFileStates(s32 chan, PfsState *states, s32 *errs, s32 count);
s32 RR_pakRepairId(s32 chan);

// This game's files on a Controller Pak.
#define COMPANY_CODE 0x3738         // "78"
#define GAME_CODE 0x4E524F45        // "NROE"

#endif
