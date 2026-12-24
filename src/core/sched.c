// Scheduler (0x8001C1C0 - 0x8001C844), after Nintendo's sample sched.c: a retrace thread
// that wakes clients each vblank, an audio thread that yields the running gfx task, and a
// gfx thread that runs gfx tasks, swaps the framebuffer and waits for the next retrace.
#include "common.h"
#include "pad.h"
#include "sched.h"
#include "video.h"

void osSetEventMesg(s32 event, OSMesgQueue *mq, OSMesg msg);
void osCreateViManager(s32 pri);
void osViBlack(s32 active);
void osViSetEvent(OSMesgQueue *mq, OSMesg msg, s32 retraceCount);
void osViSwapBuffer(void *fb);
void osCreateThread(OSThread *t, s32 id, void (*entry)(void *), void *arg, void *sp, s32 pri);
void osStartThread(OSThread *t);
void osSpTaskLoad(OSTask *task);
void osSpTaskStartGo(OSTask *task);
void osSpTaskYield(void);
s32 osSpTaskYielded(OSTask *task);
void RR_musicStop(void);

extern s32 s_retrace_count;
extern s32 g_screen_mode;

void RR_schedRetraceThread(void *arg);
void RR_schedAudioThread(void *arg);
void RR_schedGfxThread(void *arg);
void RR_schedNotifyClients(Sched *sc);

s32 RR_schedInit(Sched *sc, s32 unused, u16 numGfxMsgs) {
    sc->curGfx = NULL;
    sc->curAudio = NULL;
    sc->clients = NULL;
    sc->black = 1;
    sc->gfxWaiting = NULL;
    sc->retraceMsg.type = 1;
    sc->prenmiMsg.type = 4;
    osCreateMesgQueue(&sc->retraceQ, sc->retraceBuf, 4);
    osCreateMesgQueue(&sc->spQ, sc->spBuf, 4);
    osCreateMesgQueue(&sc->dpQ, sc->dpBuf, 4);
    osCreateMesgQueue(&sc->gfxQ, sc->gfxBuf, numGfxMsgs);
    osCreateMesgQueue(&sc->audioQ, sc->audioBuf, 4);
    osCreateMesgQueue(&sc->audioDoneQ, sc->audioDoneBuf, 1);
    osCreateMesgQueue(&sc->vsyncQ, sc->vsyncBuf, 1);
    osCreateViManager(0xFE);
    osViSetMode(&osViModeTable[2]);
    osViBlack(1);
    osViSetEvent(&sc->retraceQ, (OSMesg)0x4004, 1);
    osSetEventMesg(4, &sc->spQ, (OSMesg)0x4001);
    osSetEventMesg(9, &sc->dpQ, (OSMesg)0x4002);
    osSetEventMesg(14, &sc->retraceQ, (OSMesg)4);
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
            case 0x4004:
                s_retrace_count++;
                RR_schedNotifyClients(sc);
                break;
            case 4:
                osViBlack(1);
                RR_musicStop();
                g_screen_mode = 0;
                RR_rumbleStopAll();
                for (;;) {
                }
        }
    }
}

void RR_schedNotifyClients(Sched *sc) {
    SchedClient *c;

    for (c = sc->clients; c != NULL; c = c->next) {
        osSendMesg(c->mq, sc, OS_MESG_NOBLOCK);
    }
}

void RR_schedAddClient(Sched *sc, SchedClient *c, OSMesgQueue *mq) {
    u32 mask = osSetIntMask(1);

    c->mq = mq;
    c->next = sc->clients;
    sc->clients = c;
    osSetIntMask(mask);
}

void RR_schedRemoveClient(Sched *sc, SchedClient *c) {
    SchedClient *client = sc->clients;
    SchedClient *prev = NULL;
    u32 mask = osSetIntMask(1);

    while (client != NULL) {
        if (client == c) {
            if (prev != NULL) {
                prev->next = c->next;
            } else {
                sc->clients = c->next;
            }
            break;
        }
        prev = client;
        client = client->next;
    }
    osSetIntMask(mask);
}

OSMesgQueue *RR_schedGetAudioQ(Sched *sc) {
    return &sc->audioQ;
}

OSMesgQueue *RR_schedGetGfxQ(Sched *sc) {
    return &sc->gfxQ;
}

void RR_schedAudioThread(void *arg) {
    Sched *sc = arg;
    SchedTask *t;
    OSMesg done = 0;
    s32 state;

    for (;;) {
        osRecvMesg(&sc->audioQ, (OSMesg *)&t, OS_MESG_BLOCK);
        osWritebackDCacheAll();
        state = 0;
        if (sc->curGfx != NULL) {
            osSpTaskYield();
            state = 2;
            osRecvMesg(&sc->spQ, NULL, OS_MESG_BLOCK);
            if (osSpTaskYielded(sc->curGfx->task)) {
                state = 1;
            }
        }
        sc->curAudio = t;
        osSpTaskLoad(t->task);
        osSpTaskStartGo(t->task);
        osRecvMesg(&sc->spQ, NULL, OS_MESG_BLOCK);
        sc->curAudio = NULL;
        osSendMesg(t->msgQ, t->msg, OS_MESG_BLOCK);
        if (sc->gfxWaiting != NULL) {
            osSendMesg(&sc->audioDoneQ, &done, OS_MESG_BLOCK);
        }
        if (state == 1) {
            osSpTaskLoad(sc->curGfx->task);
            osSpTaskStartGo(sc->curGfx->task);
        } else if (state == 2) {
            osSendMesg(&sc->spQ, &done, OS_MESG_BLOCK);
        }
    }
}

void RR_schedGfxThread(void *arg) {
    Sched *sc = arg;
    SchedClient client;
    SchedTask *t;

    for (;;) {
        osRecvMesg(&sc->gfxQ, (OSMesg *)&t, OS_MESG_BLOCK);
        if (sc->curAudio != NULL) {
            sc->gfxWaiting = t;
            osRecvMesg(&sc->audioDoneQ, NULL, OS_MESG_BLOCK);
            sc->gfxWaiting = NULL;
        }
        sc->curGfx = t;
        osSpTaskLoad(t->task);
        osSpTaskStartGo(t->task);
        osRecvMesg(&sc->spQ, NULL, OS_MESG_BLOCK);
        sc->curGfx = NULL;
        if (t->flags & 1) {
            osSendMesg(t->msgQ, t->msg, OS_MESG_NOBLOCK);
        }
        if (!(t->flags & 0x10)) {
            continue;
        }
        osRecvMesg(&sc->dpQ, NULL, OS_MESG_BLOCK);
        if (t->flags & 2) {
            osSendMesg(t->msgQ, t->msg, OS_MESG_NOBLOCK);
        }
        if (!(t->flags & 8)) {
            continue;
        }
        osViSwapBuffer(t->fb);
        if (t->flags & 4) {
            osSendMesg(t->msgQ, t->msg, OS_MESG_NOBLOCK);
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
