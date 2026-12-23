// Start-up (0x80009F60 - 0x8000A058): the entry point starts the idle thread, which sets up the
// PI manager, the scheduler, the ROM loader and the render thread, starts the game thread and
// then spins at the lowest priority.
#include "common.h"
#include "sched.h"

extern u64 g_idle_stack[0x200];
extern u64 g_game_stack[0x200];
extern OSThread D_800AA270;     // idle thread
extern OSThread D_800AB420;     // game thread
extern OSMesg D_800AC5D0[8];
extern OSMesgQueue D_800AC5F0;  // PI manager's queue
extern Sched D_800AC798;

void osInitialize(void);
void osCreatePiManager(s32 pri, OSMesgQueue *mq, OSMesg *msg, s32 count);
void osCreateThread(OSThread *t, s32 id, void (*entry)(void *), void *arg, void *sp, s32 pri);
void osStartThread(OSThread *t);
void osSetThreadPri(OSThread *t, s32 pri);
s32 RR_schedInit(Sched *sc, s32 unused, u16 numGfxMsgs);
void func_8000CAC4(void);
void RR_renderThreadStart(void);
void RR_gameThreadEntry(void *arg);
void RR_idleThread(void *arg);

void RR_bootMain(void) {
    osInitialize();
    osCreateThread(&D_800AA270, 1, RR_idleThread, NULL, &g_idle_stack[0x200], 8);
    osStartThread(&D_800AA270);
}

void RR_idleThread(void *arg) {
    osCreatePiManager(0x96, &D_800AC5F0, D_800AC5D0, 8);
    RR_schedInit(&D_800AC798, 2, 1);
    func_8000CAC4();
    RR_renderThreadStart();
    osCreateThread(&D_800AB420, 3, RR_gameThreadEntry, arg, &g_game_stack[0x200], 10);
    osStartThread(&D_800AB420);
    osSetThreadPri(NULL, 0);
    for (;;) {
    }
}
