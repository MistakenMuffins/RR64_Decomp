#ifndef VIEW_H
#define VIEW_H

// Split-screen views (view.c).
#include "common.h"

typedef struct ViewBasis {
    Vec3f v[3];             // eye, look-at point, up
    Vec3f unk24;
    u16 enabled;
} ViewBasis; // 0x34

// A box on the ground.
typedef struct CullBox {
    f32 max_x;
    f32 min_y;
    f32 min_x;
    f32 max_y;
} CullBox; // 0x10

extern s32 g_view_camera;
extern f32 g_view_fov;     // field of view (degrees)
extern ViewBasis g_view_bases[][3];

f32 RR_viewGetFarScaled(s32 i);
f32 RR_viewGetAspect(void);
s32 RR_cullBoxVisible(CullBox *box);
s32 RR_cullPointVisible(Vec3f *pos);
void RR_cameraResetModes(void);

#endif
