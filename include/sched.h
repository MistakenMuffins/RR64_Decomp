#ifndef SCHED_H
#define SCHED_H

// The scheduler (sched.c) and the libultra message, thread and task types it uses.
#include "common.h"

typedef void *OSMesg;

typedef struct OSMesgQueue {
    void *mtqueue;
    void *fullqueue;
    s32 validCount;
    s32 first;
    s32 msgCount;
    OSMesg *msg;
} OSMesgQueue;

// A request to read from a cartridge (0x18 bytes).
typedef struct OSIoMesg {
    u16 type;
    u8 pri;
    u8 status;
    OSMesgQueue *ret_queue;
    void *dram_addr;
    u32 dev_addr;
    u32 size;
    struct OSPiHandle *pi_handle;
} OSIoMesg;

typedef struct OSThread {
    u8 data[0x1B0];
} OSThread;

typedef struct OSTask {
    u32 type;
    u32 flags;
    void *ucode_boot;
    u32 ucode_boot_size;
    void *ucode;
    u32 ucode_size;
    void *ucode_data;
    u32 ucode_data_size;
    void *dram_stack;
    u32 dram_stack_size;
    void *output_buff;
    void *output_buff_size;
    void *data_ptr;
    u32 data_size;
    void *yield_data_ptr;
    u32 yield_data_size;
} OSTask; // 0x40

typedef struct SchedTask {
    s32 unk0;
    u16 flags;          // 1: done msg after RSP, 0x10: wait for RDP, 2: done msg after RDP,
                        // 8: swap to fb, 4: done msg after swap
    void *fb;
    OSTask *task;
    OSMesgQueue *msgQ;
    OSMesg msg;
} SchedTask;

typedef struct SchedClient {
    struct SchedClient *next;
    OSMesgQueue *mq;
} SchedClient;

typedef struct SchedMsg {
    s16 type;
    u8 pad[6];
} SchedMsg;

typedef struct Sched {
    SchedMsg retraceMsg;        // 0x00, type 1
    SchedMsg prenmiMsg;         // 0x08, type 4
    SchedTask *curGfx;          // 0x10
    SchedTask *curAudio;        // 0x14
    SchedTask *gfxWaiting;      // 0x18: gfx task waiting for the audio task to finish
    SchedClient *clients;       // 0x1C
    u16 black;                  // 0x20: turn osViBlack off after the next swap
    OSMesgQueue retraceQ;       // 0x24
    OSMesg retraceBuf[4];
    OSMesgQueue spQ;            // 0x4C
    OSMesg spBuf[4];
    OSMesgQueue dpQ;            // 0x74
    OSMesg dpBuf[4];
    OSMesgQueue gfxQ;           // 0x9C
    OSMesg gfxBuf[16];
    OSMesgQueue audioQ;         // 0xF4
    OSMesg audioBuf[4];
    OSMesgQueue audioDoneQ;     // 0x11C
    OSMesg audioDoneBuf[1];
    OSMesgQueue vsyncQ;         // 0x138
    OSMesg vsyncBuf[1];
    u64 stack[3][0x100];        // 0x158
    OSThread retraceThread;     // 0x1958
    OSThread audioThread;       // 0x1B08
    OSThread gfxThread;         // 0x1CB8
} Sched;

void osCreateMesgQueue(OSMesgQueue *mq, OSMesg *msg, s32 count);
s32 osRecvMesg(OSMesgQueue *mq, OSMesg *msg, s32 flag);
s32 osSendMesg(OSMesgQueue *mq, OSMesg msg, s32 flag);

u32 osSetIntMask(u32 mask);
void osWritebackDCacheAll(void);

extern u32 osTvType;        // 0: PAL, 1: NTSC

extern u8 rspbootTextStart[];     // rspboot, the RSP's boot code
extern u8 gspF3DEX2_NoN_fifoTextStart[];     // the graphics microcode; rspboot ends where it starts

#endif
