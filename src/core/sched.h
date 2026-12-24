#ifndef SCHED_H
#define SCHED_H

// The scheduler: hands the graphics and audio tasks to the RSP (sched.c).
#include "common.h"
#include "ultra.h"

// SchedTask.flags, for graphics tasks. MSG: when msg is sent to msgQ. The RSP works out the triangles, then the RDP
// draws them; without WAIT_RDP the scheduler looks at none of the flags below it here.
#define SCHED_TASK_MSG_AFTER_RSP 0x1
#define SCHED_TASK_WAIT_RDP 0x10            // wait until the picture is drawn
#define SCHED_TASK_MSG_AFTER_RDP 0x2
#define SCHED_TASK_SWAP 0x8                 // then show fb and wait for the next retrace
#define SCHED_TASK_MSG_AFTER_SWAP 0x4       // only with SWAP

// OSTask.type, with the names of Nintendo's sptask.h.
#define M_GFXTASK 1
#define M_AUDTASK 2

// SchedMsg.type, with the names of Nintendo's sched.h.
#define OS_SC_RETRACE_MSG 1
#define OS_SC_PRE_NMI_MSG 4                 // the reset button was pressed

typedef struct SchedTask {
    s32 unused;             // UNUSED: always 0, never read
    u16 flags;              // SCHED_TASK_ bits
    void *fb;               // the frame buffer it draws to
    OSTask *task;
    OSMesgQueue *msgQ;      // where to say that it is done
    OSMesg msg;             // and with which message
} SchedTask;

// Someone who gets a message each retrace.
typedef struct SchedClient {
    struct SchedClient *next;
    OSMesgQueue *mq;
} SchedClient;

typedef struct SchedMsg {
    s16 type;
    u8 pad[6];
} SchedMsg;

typedef struct Sched {
    SchedMsg retraceMsg;        // 0x00, OS_SC_RETRACE_MSG; clients get its address
    SchedMsg prenmiMsg;         // 0x08, UNUSED: OS_SC_PRE_NMI_MSG, never sent
    SchedTask *curGfx;          // 0x10
    SchedTask *curAudio;        // 0x14
    SchedTask *gfxWaiting;      // 0x18: gfx task waiting for the audio task to finish
    SchedClient *clients;       // 0x1C
    u16 black;                  // 0x20: turn osViBlack off after the next swap
    OSMesgQueue retraceQ;       // 0x24
    OSMesg retraceBuf[4];
    OSMesgQueue spQ;            // 0x4C: RSP done
    OSMesg spBuf[4];
    OSMesgQueue dpQ;            // 0x74: RDP done
    OSMesg dpBuf[4];
    OSMesgQueue gfxQ;           // 0x9C: SchedTasks to do
    OSMesg gfxBuf[16];
    OSMesgQueue audioQ;         // 0xF4: the same for audio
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
void RR_schedAddClient(Sched *sc, SchedClient *client, OSMesgQueue *mq);
OSMesgQueue *RR_schedGetAudioQ(Sched *sc);
OSMesgQueue *RR_schedGetGfxQ(Sched *sc);

#endif
