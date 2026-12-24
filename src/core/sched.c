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

static s32 s_retrace_count;     // UNUSED: counted, never read

void RR_schedRetraceThread(void *arg);
void RR_schedAudioThread(void *arg);
void RR_schedGfxThread(void *arg);
void RR_schedNotifyClients(Sched *sc);

// Sets up the scheduler, once at start-up: empties its state, makes the message queues, sets the video mode with a
// black screen, has the hardware's events (retrace, RSP done, RDP done, reset button) send messages to those queues,
// and starts the three threads. numGfxMsgs: how many graphics tasks can wait (at most 16). Returns 0.
// UNUSED: unused (never read; main.c passes 2)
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

// The thread that waits for retraces (60 a second on NTSC) and tells the clients of each. The first message is passed
// over. When the reset button is pressed: blanks the screen, stops the music and the rumble motors, and waits in an
// endless loop for the reset, which comes about half a second later.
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

// Sends every client in the list a message, without waiting if its queue is full. The message is sc itself, whose first
// member is retraceMsg, so that the receiver can read the type.
void RR_schedNotifyClients(Sched *sc) {
    SchedClient *client;

    for (client = sc->clients; client != NULL; client = client->next) {
        osSendMesg(client->mq, sc, OS_MESG_NOBLOCK);
    }
}

// From now on mq gets a message at each retrace. Puts client, which has to stay in memory, at the front of the list of
// clients, with interrupts off.
void RR_schedAddClient(Sched *sc, SchedClient *client, OSMesgQueue *mq) {
    u32 mask = osSetIntMask(1);

    client->mq = mq;
    client->next = sc->clients;
    sc->clients = client;
    osSetIntMask(mask);
}

// No more messages for client: looks for it in the list and takes it out, with interrupts off. Does nothing if it isn't
// there.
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

// The queue to send audio tasks (SchedTask) to.
OSMesgQueue *RR_schedGetAudioQ(Sched *sc) {
    return &sc->audioQ;
}

// The queue to send graphics tasks (SchedTask) to.
OSMesgQueue *RR_schedGetGfxQ(Sched *sc) {
    return &sc->gfxQ;
}

// The thread that runs the audio tasks on the RSP, one at a time. They go first, or the sound would stutter: if a
// graphics task is running it is asked to stop. Then it runs the audio task, waits for its end and sends the task's
// message. After that it lets a graphics task go on that was waiting to start (audioDoneQ), and continues the stopped
// one; if that had been done before it could stop, it sends the "RSP done" message again that it took from the graphics
// thread.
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

// The thread that runs the graphics tasks, one at a time. Waits for an audio task that is running, starts the task and
// waits until the RSP is done. As the task's flags say it then also waits for the RDP, shows the new picture (and ends
// the black screen after the first one) and waits for the next retrace, so that the old frame buffer is free. The
// task's message is sent after the step that the flags name.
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
