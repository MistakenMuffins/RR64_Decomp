#ifndef VIDEO_H
#define VIDEO_H

// Video modes (video.c), with libultra's types.
#include "common.h"

typedef struct OSViCommonRegs {
    u32 ctrl;
    u32 width;
    u32 burst;
    u32 v_sync;
    u32 h_sync;
    u32 leap;
    u32 h_start;
    u32 x_scale;
    u32 v_current;
} OSViCommonRegs;

typedef struct OSViFieldRegs {
    u32 origin;
    u32 y_scale;
    u32 v_start;
    u32 v_burst;
    u32 v_intr;
} OSViFieldRegs;

typedef struct OSViMode {
    u8 type;
    OSViCommonRegs com;
    OSViFieldRegs fld[2];
} OSViMode; // 0x50

extern OSViMode osViModeTable[];       // libultra's table of video modes

void osViSetMode(OSViMode *mode);
void RR_videoInit(void);
void RR_gfxBufferSwap(void);
void RR_frameDtSmooth(f32 t);
void RR_renderThreadStart(void);

#endif
