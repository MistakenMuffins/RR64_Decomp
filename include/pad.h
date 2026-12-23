#ifndef PAD_H
#define PAD_H

// Controllers, Rumble Paks and Controller Paks (pad.c), with the libultra types they use.
#include "common.h"
#include "sched.h"

// One controller's state as osContInit reports it.
typedef struct OSContStatus {
    u16 type;       // 4: standard controller
    u8 status;      // 1: something is in the pak slot
    u8 errno;
} OSContStatus; // 0x4

typedef struct OSContPad {
    u16 button;
    s8 stick_x;
    s8 stick_y;
    u8 errno;       // not 0: no answer from the controller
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

#endif
