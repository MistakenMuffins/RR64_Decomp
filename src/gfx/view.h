#ifndef VIEW_H
#define VIEW_H

// Split-screen views (view.c).
#include "common.h"
#include "gfx.h"

#define VIEW_BASIS_COUNT 3

// Where a view's camera is in one of the bases (VIEW_BASIS_), each with a scale of its own.
typedef struct ViewBasis {
    Vec3f v[3];             // eye, look-at point, up
    Vec3f offset;           // UNUSED: only written: from the track's origin to this basis's
    u16 enabled;
} ViewBasis; // 0x34

// A box on the ground.
typedef struct CullBox {
    f32 max_x;
    f32 min_y;
    f32 min_x;
    f32 max_y;
} CullBox; // 0x10

extern s32 g_view_layout;           // SPLIT_SCREEN_ number; two views are two rows
extern s32 g_view_count;
extern s32 g_view_cols[3];          // columns per layout
extern s32 g_view_rows[3];          // rows per layout
extern s32 g_view_current;
extern s32 g_view_camera;
extern f32 g_view_fov;              // field of view (degrees)
extern f32 g_view_far_scales[VIEW_BASIS_COUNT];     // by basis: the scale it is drawn in

// Matrices: by view, basis and frame buffer.
extern ViewBasis g_view_bases[MAX_PLAYERS][VIEW_BASIS_COUNT];
extern Mtx g_view_proj_mtxs[MAX_PLAYERS][VIEW_BASIS_COUNT][2];
extern Mtx g_view_look_mtxs[MAX_PLAYERS][VIEW_BASIS_COUNT][2];
extern u16 g_persp_norms[MAX_PLAYERS][VIEW_BASIS_COUNT][2];  // perspective normalisation
extern s32 g_view_mtx_buffer;       // frame buffer the matrices were built for
extern s32 g_view_basis_loaded;     // basis whose matrices are loaded
extern Mtx *g_mtx_pool[2];          // matrix pool per frame buffer

void RR_viewSetLayout(s32 layout);
void RR_viewSelect(s32 view, s32 border, u16 clear);
void RR_viewUseCamera(s32 view);
void RR_viewCameraSet(Vec3f *eye, Vec3f *at, Vec3f *up, s32 view);
void RR_viewBasisFromCamera(s32 view);
void RR_viewSetFov(f32 fov);
void RR_viewSetAspect(f32 aspect);
f32 RR_viewGetAspect(void);
void RR_viewSetNear(f32 near);
void RR_viewSetFar(f32 far);
f32 RR_viewGetFarScaled(s32 basis);
void RR_viewBuildMatrices(void);
void RR_viewLoadMatrices(s32 basis);
void RR_mtxLoad(Mtx *m);
void RR_mtxMulQuat(Vec4f *q, Vec3f *pos);

#endif
