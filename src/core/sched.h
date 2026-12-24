#ifndef SCHED_H
#define SCHED_H

// The scheduler: hands the graphics and audio tasks to the RSP (sched.c).
#include "common.h"
#include "ultra.h"

typedef struct SchedTask {
    s32 unused;             // always 0, never read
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

s32 RR_schedInit(Sched *sc, s32 unused, u16 numGfxMsgs);
void RR_schedAddClient(Sched *sc, SchedClient *c, OSMesgQueue *mq);
OSMesgQueue *RR_schedGetAudioQ(Sched *sc);
OSMesgQueue *RR_schedGetGfxQ(Sched *sc);

#endif
