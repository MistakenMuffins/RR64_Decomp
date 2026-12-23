// The game frame (0x8004E830 - 0x8004EAC8): RR_gameFrame runs one 30 fps frame. It times the
// CPU work between laps of RR_profileLap (game logic, the wait for the graphics task, the
// render hooks), ticks the state machine, hands the frame to the graphics thread through
// D_800B07B8 / D_800B07F0, runs the current state's render, update and post hooks, and keeps
// a running frames-per-second figure in D_800A1828.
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

typedef struct {
    void (*enter)(void);
    void (*exit)(void);
    void (*tick)(void);
    void (*render)(void);
    void (*update)(void);
    void (*post)(void);
} StateDef;

extern s32 g_state;
extern f32 g_clock;
extern f32 D_800A1824;
extern f32 D_800A1828;
extern u32 g_state_frames;
extern u32 g_frame_count;
extern StateDef g_state_table[58];
extern u16 D_800A2190;
extern s32 D_800A2194;
extern f32 D_800A2198;
extern f32 D_800A219C;
extern f32 D_800A21A0;
extern f32 D_800A21A4;
extern s32 D_800A4834;
extern f32 g_frame_dt;
extern f32 g_frame_dt_sq;
extern f32 D_8009CBB0;
extern f32 g_frame_rate;
extern OSMesgQueue D_800B07B8;
extern OSMesgQueue D_800B07F0;

u32 RR_profileLap(void);
void func_8000B1DC(f32 t);
void func_8000B1C8(void);
void func_8000BF8C(s32 arg0);
s32 func_800589B4(f32 clock, s32 arg1);
void func_80058DBC(void);
void RR_gameStateTick(void);
s32 osRecvMesg(OSMesgQueue *mq, OSMesg *msg, s32 flag);
s32 osSendMesg(OSMesgQueue *mq, OSMesg msg, s32 flag);

void RR_gameFrame(void) {
    f32 t;

    D_800A2198 = RR_profileLap() * 0.0002133f;
    t = D_800A2198 + D_800A219C + D_800A21A0;
    D_800A21A4 = t;
    if (D_800A2190 != 0) {
        if (0.0f < t) {
            func_8000B1DC(t * 0.0001f);
        }
    } else {
        g_frame_dt = 1.0f / 30.0f;
        g_frame_rate = 30.0f;
        g_frame_dt_sq = 0.0011111112f; // (1/30)^2 rounded in float, one ulp above 1/900
        D_8009CBB0 = 2.0f;
    }
    RR_gameStateTick();
    osSendMesg(&D_800B07B8, NULL, 1);
    osRecvMesg(&D_800B07F0, NULL, 1);
    D_800A219C = RR_profileLap() * 0.0002133f;
    func_8000BF8C(D_800A2194);
    g_state_table[g_state].tick();
    g_state_table[g_state].update();
    g_state_table[g_state].post();
    D_800A4834 = func_800589B4(g_clock, D_800A4834);
    func_80058DBC();
    D_800A21A0 = RR_profileLap() * 0.0002133f;
    func_8000B1C8();
    g_state_frames++;
    g_frame_count++;
    D_800A1824 += g_frame_dt;
    D_800A1828 = g_state_frames / D_800A1824;
}
