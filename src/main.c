// Start-up (0x80009F60 - 0x8000A058): the entry point starts the idle thread, which sets up the
// PI manager, the scheduler, the ROM loader and the render thread, starts the game thread and
// then spins at the lowest priority.
#include "common.h"
#include "load.h"
#include "sched.h"
#include "video.h"

extern u64 g_idle_stack[0x200];
extern u64 g_game_stack[0x200];
extern OSThread g_idle_thread;
extern OSThread g_game_thread;
extern OSMesg g_pi_msgs[8];
extern OSMesgQueue g_pi_queue;  // PI manager's queue
extern Sched g_sched;

void osInitialize(void);
void osCreatePiManager(s32 pri, OSMesgQueue *mq, OSMesg *msg, s32 count);
void osCreateThread(OSThread *t, s32 id, void (*entry)(void *), void *arg, void *sp, s32 pri);
void osStartThread(OSThread *t);
void osSetThreadPri(OSThread *t, s32 pri);
s32 RR_schedInit(Sched *sc, s32 unused, u16 numGfxMsgs);
void RR_gameThreadEntry(void *arg);
void RR_idleThread(void *arg);

void RR_bootMain(void) {
    osInitialize();
    osCreateThread(&g_idle_thread, 1, RR_idleThread, NULL, &g_idle_stack[0x200], 8);
    osStartThread(&g_idle_thread);
}

void RR_idleThread(void *arg) {
    osCreatePiManager(0x96, &g_pi_queue, g_pi_msgs, 8);
    RR_schedInit(&g_sched, 2, 1);
    RR_loadInit();
    RR_renderThreadStart();
    osCreateThread(&g_game_thread, 3, RR_gameThreadEntry, arg, &g_game_stack[0x200], 10);
    osStartThread(&g_game_thread);
    osSetThreadPri(NULL, 0);
    for (;;) {
    }
}
