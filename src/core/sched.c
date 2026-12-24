// Scheduler (0x8001C1C0 - 0x8001C844), after Nintendo's sample sched.c: a retrace thread
// that wakes clients each vblank, an audio thread that yields the running gfx task, and a
// gfx thread that runs gfx tasks, swaps the framebuffer and waits for the next retrace.
#include "common.h"
#include "ultra.h"
#include "audio/sound.h"
#include "core/pad.h"
#include "core/sched.h"
#include "gfx/video.h"

// Messages of the scheduler's own queues, with the names of Nintendo's sched.c.
#define VIDEO_MSG 0x4004        // a retrace
#define RSP_DONE_MSG 0x4001
#define RDP_DONE_MSG 0x4002
#define PRE_NMI_MSG 4           // the reset button was pressed

// libultra's numbers of the events and of the video mode (320 wide, smooth edges).
#define OS_EVENT_SP 4
#define OS_EVENT_DP 9
#define OS_EVENT_PRENMI 14
#define OS_VI_NTSC_LAN1 2

// What the graphics task was doing when an audio task came in.
enum {
    GFX_NOT_RUNNING = 0,
    GFX_YIELDED = 1,            // stopped half way: goes on after the audio task
    GFX_FINISHED = 2            // was done before it could stop: its message has to be sent again
};

static s32 s_retrace_count;

void RR_schedRetraceThread(void *arg);
void RR_schedAudioThread(void *arg);
void RR_schedGfxThread(void *arg);
void RR_schedNotifyClients(Sched *sc);

// Sets up the queues and the video, and starts the three threads. Returns 0.
s32 RR_schedInit(Sched *sc, s32 unused, u16 numGfxMsgs) {
    sc->curGfx = NULL;
    sc->curAudio = NULL;
    sc->clients = NULL;
    sc->black = 1;
    sc->gfxWaiting = NULL;
    sc->retraceMsg.type = OS_SC_RETRACE_MSG;
    sc->prenmiMsg.type = OS_SC_PRE_NMI_MSG;
    osCreateMesgQueue(&sc->retraceQ, sc->retraceBuf, 4);
    osCreateMesgQueue(&sc->spQ, sc->spBuf, 4);
    osCreateMesgQueue(&sc->dpQ, sc->dpBuf, 4);
    osCreateMesgQueue(&sc->gfxQ, sc->gfxBuf, numGfxMsgs);
    osCreateMesgQueue(&sc->audioQ, sc->audioBuf, 4);
    osCreateMesgQueue(&sc->audioDoneQ, sc->audioDoneBuf, 1);
    osCreateMesgQueue(&sc->vsyncQ, sc->vsyncBuf, 1);
    osCreateViManager(0xFE);
    osViSetMode(&osViModeTable[OS_VI_NTSC_LAN1]);
    osViBlack(1);
    osViSetEvent(&sc->retraceQ, (OSMesg)VIDEO_MSG, 1);
    osSetEventMesg(OS_EVENT_SP, &sc->spQ, (OSMesg)RSP_DONE_MSG);
    osSetEventMesg(OS_EVENT_DP, &sc->dpQ, (OSMesg)RDP_DONE_MSG);
    osSetEventMesg(OS_EVENT_PRENMI, &sc->retraceQ, (OSMesg)PRE_NMI_MSG);
    osCreateThread(&sc->retraceThread, 0x13, RR_schedRetraceThread, sc, &sc->stack[0][0x100], 0x78);
    osStartThread(&sc->retraceThread);
    osCreateThread(&sc->audioThread, 0x12, RR_schedAudioThread, sc, &sc->stack[1][0x100], 0x55);
    osStartThread(&sc->audioThread);
    osCreateThread(&sc->gfxThread, 0x11, RR_schedGfxThread, sc, &sc->stack[2][0x100], 0x50);
    osStartThread(&sc->gfxThread);
    return 0;
}

// Waits for retraces and wakes the clients; on pre-NMI blanks the screen and shuts down.
void RR_schedRetraceThread(void *arg) {
    OSMesg msg = 0;
    Sched *sc = arg;

    osRecvMesg(&sc->retraceQ, &msg, OS_MESG_BLOCK);
    s_retrace_count = 0;
    for (;;) {
        osRecvMesg(&sc->retraceQ, &msg, OS_MESG_BLOCK);
        switch ((s32)msg) {
            case VIDEO_MSG:
                s_retrace_count++;
                RR_schedNotifyClients(sc);
                break;
            case PRE_NMI_MSG:
                osViBlack(1);
                RR_musicStop();
                g_screen_mode = RESOLUTION_NORMAL;
                RR_rumbleStopAll();
                for (;;) {
                }
        }
    }
}

// Sends every client a message. It is sc itself, whose first member is retraceMsg.
void RR_schedNotifyClients(Sched *sc) {
    SchedClient *client;

    for (client = sc->clients; client != NULL; client = client->next) {
        osSendMesg(client->mq, sc, OS_MESG_NOBLOCK);
    }
}

// From now on mq gets a message each retrace. client is linked in, so it must stay in memory.
void RR_schedAddClient(Sched *sc, SchedClient *client, OSMesgQueue *mq) {
    u32 mask = osSetIntMask(1);

    client->mq = mq;
    client->next = sc->clients;
    sc->clients = client;
    osSetIntMask(mask);
}

// No more messages for client.
void RR_schedRemoveClient(Sched *sc, SchedClient *client) {
    SchedClient *cur = sc->clients;
    SchedClient *prev = NULL;
    u32 mask = osSetIntMask(1);

    while (cur != NULL) {
        if (cur == client) {
            if (prev != NULL) {
                prev->next = client->next;
            } else {
                sc->clients = client->next;
            }
            break;
        }
        prev = cur;
        cur = cur->next;
    }
    osSetIntMask(mask);
}

OSMesgQueue *RR_schedGetAudioQ(Sched *sc) {
    return &sc->audioQ;
}

OSMesgQueue *RR_schedGetGfxQ(Sched *sc) {
    return &sc->gfxQ;
}

// Runs the audio tasks. They go first: a graphics task that is running has to stop and goes on afterwards.
void RR_schedAudioThread(void *arg) {
    Sched *sc = arg;
    SchedTask *task;
    OSMesg done = 0;
    s32 gfx_state;

    for (;;) {
        osRecvMesg(&sc->audioQ, (OSMesg *)&task, OS_MESG_BLOCK);
        osWritebackDCacheAll();
        gfx_state = GFX_NOT_RUNNING;
        if (sc->curGfx != NULL) {
            osSpTaskYield();
            gfx_state = GFX_FINISHED;
            osRecvMesg(&sc->spQ, NULL, OS_MESG_BLOCK);
            if (osSpTaskYielded(sc->curGfx->task)) {
                gfx_state = GFX_YIELDED;
            }
        }
        sc->curAudio = task;
        osSpTaskLoad(task->task);
        osSpTaskStartGo(task->task);
        osRecvMesg(&sc->spQ, NULL, OS_MESG_BLOCK);
        sc->curAudio = NULL;
        osSendMesg(task->msgQ, task->msg, OS_MESG_BLOCK);
        if (sc->gfxWaiting != NULL) {
            osSendMesg(&sc->audioDoneQ, &done, OS_MESG_BLOCK);
        }
        if (gfx_state == GFX_YIELDED) {
            osSpTaskLoad(sc->curGfx->task);
            osSpTaskStartGo(sc->curGfx->task);
        } else if (gfx_state == GFX_FINISHED) {
            osSendMesg(&sc->spQ, &done, OS_MESG_BLOCK);
        }
    }
}

// Runs the graphics tasks: waits for a running audio task, then for the RSP, the RDP and the next retrace as the flags
// say.
void RR_schedGfxThread(void *arg) {
    Sched *sc = arg;
    SchedClient client;
    SchedTask *task;

    for (;;) {
        osRecvMesg(&sc->gfxQ, (OSMesg *)&task, OS_MESG_BLOCK);
        if (sc->curAudio != NULL) {
            sc->gfxWaiting = task;
            osRecvMesg(&sc->audioDoneQ, NULL, OS_MESG_BLOCK);
            sc->gfxWaiting = NULL;
        }
        sc->curGfx = task;
        osSpTaskLoad(task->task);
        osSpTaskStartGo(task->task);
        osRecvMesg(&sc->spQ, NULL, OS_MESG_BLOCK);
        sc->curGfx = NULL;
        if (task->flags & SCHED_TASK_MSG_AFTER_RSP) {
            osSendMesg(task->msgQ, task->msg, OS_MESG_NOBLOCK);
        }
        if (!(task->flags & SCHED_TASK_WAIT_RDP)) {
            continue;
        }
        osRecvMesg(&sc->dpQ, NULL, OS_MESG_BLOCK);
        if (task->flags & SCHED_TASK_MSG_AFTER_RDP) {
            osSendMesg(task->msgQ, task->msg, OS_MESG_NOBLOCK);
        }
        if (!(task->flags & SCHED_TASK_SWAP)) {
            continue;
        }
        osViSwapBuffer(task->fb);
        if (task->flags & SCHED_TASK_MSG_AFTER_SWAP) {
            osSendMesg(task->msgQ, task->msg, OS_MESG_NOBLOCK);
        }
        if (sc->black) {
            sc->black = 0;
            osViBlack(0);
        }
        RR_schedAddClient(sc, &client, &sc->vsyncQ);
        osRecvMesg(&sc->vsyncQ, NULL, OS_MESG_BLOCK);
        RR_schedRemoveClient(sc, &client);
    }
}
