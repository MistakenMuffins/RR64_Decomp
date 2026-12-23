// Scheduler (0x8001C1C0 - 0x8001C844), after Nintendo's sample sched.c: a retrace thread
// that wakes clients each vblank, an audio thread that yields the running gfx task, and a
// gfx thread that runs gfx tasks, swaps the framebuffer and waits for the next retrace.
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

typedef struct OSThread {
    u8 data[0x1B0];
} OSThread;

typedef struct OSTask OSTask;

typedef struct SchedTask {
    u8 unk0[4];
    u16 flags;          // 1: done msg after RSP, 0x10: wait for RDP, 2: done msg after RDP,
                        // 8: swap to fb, 4: done msg after swap
    u8 unk6[2];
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
void osSetEventMesg(s32 event, OSMesgQueue *mq, OSMesg msg);
void osCreateViManager(s32 pri);
void osViSetMode(void *mode);
void osViBlack(s32 active);
void osViSetEvent(OSMesgQueue *mq, OSMesg msg, s32 retraceCount);
void osViSwapBuffer(void *fb);
void osCreateThread(OSThread *t, s32 id, void (*entry)(void *), void *arg, void *sp, s32 pri);
void osStartThread(OSThread *t);
u32 osSetIntMask(u32 mask);
void osWritebackDCacheAll(void);
void osSpTaskLoad(OSTask *task);
void osSpTaskStartGo(OSTask *task);
void osSpTaskYield(void);
s32 osSpTaskYielded(OSTask *task);
void func_80058CBC(void);
void func_8000B2D0(void);

extern u8 D_800A8920[];     // VI mode
extern s32 D_800BBD80;      // retrace count
extern s32 D_8009CC50;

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
    osViSetMode(D_800A8920);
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

    osRecvMesg(&sc->retraceQ, &msg, 1);
    D_800BBD80 = 0;
    for (;;) {
        osRecvMesg(&sc->retraceQ, &msg, 1);
        switch ((s32)msg) {
            case 0x4004:
                D_800BBD80++;
                RR_schedNotifyClients(sc);
                break;
            case 4:
                osViBlack(1);
                func_80058CBC();
                D_8009CC50 = 0;
                func_8000B2D0();
                for (;;) {
                }
        }
    }
}

void RR_schedNotifyClients(Sched *sc) {
    SchedClient *c;

    for (c = sc->clients; c != NULL; c = c->next) {
        osSendMesg(c->mq, sc, 0);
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
        osRecvMesg(&sc->audioQ, (OSMesg *)&t, 1);
        osWritebackDCacheAll();
        state = 0;
        if (sc->curGfx != NULL) {
            osSpTaskYield();
            state = 2;
            osRecvMesg(&sc->spQ, NULL, 1);
            if (osSpTaskYielded(sc->curGfx->task)) {
                state = 1;
            }
        }
        sc->curAudio = t;
        osSpTaskLoad(t->task);
        osSpTaskStartGo(t->task);
        osRecvMesg(&sc->spQ, NULL, 1);
        sc->curAudio = NULL;
        osSendMesg(t->msgQ, t->msg, 1);
        if (sc->gfxWaiting != NULL) {
            osSendMesg(&sc->audioDoneQ, &done, 1);
        }
        if (state == 1) {
            osSpTaskLoad(sc->curGfx->task);
            osSpTaskStartGo(sc->curGfx->task);
        } else if (state == 2) {
            osSendMesg(&sc->spQ, &done, 1);
        }
    }
}

void RR_schedGfxThread(void *arg) {
    Sched *sc = arg;
    SchedClient client;
    SchedTask *t;

    for (;;) {
        osRecvMesg(&sc->gfxQ, (OSMesg *)&t, 1);
        if (sc->curAudio != NULL) {
            sc->gfxWaiting = t;
            osRecvMesg(&sc->audioDoneQ, NULL, 1);
            sc->gfxWaiting = NULL;
        }
        sc->curGfx = t;
        osSpTaskLoad(t->task);
        osSpTaskStartGo(t->task);
        osRecvMesg(&sc->spQ, NULL, 1);
        sc->curGfx = NULL;
        if (t->flags & 1) {
            osSendMesg(t->msgQ, t->msg, 0);
        }
        if (!(t->flags & 0x10)) {
            continue;
        }
        osRecvMesg(&sc->dpQ, NULL, 1);
        if (t->flags & 2) {
            osSendMesg(t->msgQ, t->msg, 0);
        }
        if (!(t->flags & 8)) {
            continue;
        }
        osViSwapBuffer(t->fb);
        if (t->flags & 4) {
            osSendMesg(t->msgQ, t->msg, 0);
        }
        if (sc->black) {
            sc->black = 0;
            osViBlack(0);
        }
        RR_schedAddClient(sc, &client, &sc->vsyncQ);
        osRecvMesg(&sc->vsyncQ, NULL, 1);
        RR_schedRemoveClient(sc, &client);
    }
}
