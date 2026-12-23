#ifndef VIEW_H
#define VIEW_H

// Split-screen views (view.c).
#include "common.h"

typedef struct ViewBasis {
    Vec3f v[3];             // eye, look-at point, up
    Vec3f unk24;
    u16 enabled;
} ViewBasis; // 0x34

extern s32 D_8009DBA8;
extern f32 g_view_fov;     // field of view (degrees)
extern ViewBasis g_view_bases[][3];

f32 RR_viewGetFarScaled(s32 i);
f32 RR_viewGetAspect(void);

#endif
