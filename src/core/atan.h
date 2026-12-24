#ifndef ATAN_H
#define ATAN_H

// Table-based atan2 and a guarded square root (atan.c).
#include "common.h"

void RR_atanTableInit(void);
f32 RR_atan2Fast(f32 y, f32 x);     // 0 .. 2 PI
f32 RR_sqrtfSafe(f32 x);

#endif
