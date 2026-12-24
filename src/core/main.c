// Start-up (0x80009F60 - 0x8000A058): the entry point starts the idle thread, which sets up the
// PI manager, the scheduler, the ROM loader and the render thread, starts the game thread and
// then spins at the lowest priority.
#include "common.h"
#include "ultra.h"
#include "core/game_thread.h"
#include "core/load.h"
#include "core/main.h"
#include "core/sched.h"
#include "gfx/video.h"

ViewportList *g_frame_gfx = NULL;

static OSThread s_idle_thread;
static u64 s_idle_stack[0x200];
static OSThread s_game_thread;
static u64 s_game_stack[0x200];
static OSMesg s_pi_msgs[8];
static OSMesgQueue s_pi_queue;  // PI manager's queue

void RR_idleThread(void *arg);

// The first C function, called by the entry point (assembly): sets up libultra and starts the idle thread, which does
// the rest.
void RR_bootMain(void) {
    osInitialize();
    osCreateThread(&s_idle_thread, 1, RR_idleThread, NULL, &s_idle_stack[0x200], 8);
    osStartThread(&s_idle_thread);
}

// Starts everything else: the cartridge manager, the scheduler, the ROM loader, the render thread and the game thread.
// Then takes the lowest priority and does nothing for ever: the N64 needs a thread that can run when all others wait.
void RR_idleThread(void *arg) {
    osCreatePiManager(0x96, &s_pi_queue, s_pi_msgs, 8);
    RR_schedInit(&g_sched, 2, 1);
    RR_loadInit();
    RR_renderThreadStart();
    osCreateThread(&s_game_thread, 3, RR_gameThreadEntry, arg, &s_game_stack[0x200], 10);
    osStartThread(&s_game_thread);
    osSetThreadPri(NULL, 0);
    for (;;) {
    }
}
