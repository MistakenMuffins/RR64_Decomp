// Split-screen views and their cameras (0x80015C10 - 0x80017050).
#include "common.h"
#include "ultra.h"
#include "core/game_thread.h"
#include "core/main.h"
#include "core/quat.h"
#include "core/state.h"
#include "core/vec.h"
#include "gfx/video.h"
#include "gfx/view.h"

typedef struct ViewCamera {
    Vec3f eye;
    Vec3f at;
    Vec3f up;
} ViewCamera; // 0x24

s32 g_view_layout = -1;                 // SPLIT_SCREEN_ number; two views are two rows
s32 g_view_current = -1;
s32 g_view_count = -1;
s32 g_view_cols[3] = {1, 1, 2};         // by layout
s32 g_view_rows[3] = {1, 2, 2};
static u16 s_view_dirty = 1;            // set to force a re-layout
s32 g_view_camera = 0;                  // view whose camera is being set up or culled against

// By basis: VIEW_BASIS_TRACK, NEAR, FAR.
f32 g_view_far_scales[VIEW_BASIS_COUNT] = {4.0f, 100.0f, 10.0f};                    // the scale it is drawn in
static f32 s_view_far_scales_inverse[VIEW_BASIS_COUNT] = {0.25f, 0.01f, 0.1f};      // 1 / that; unused

f32 g_view_fov = 70.0f;                 // field of view (degrees)
static f32 s_view_near = 1.0f;
static f32 s_view_far = 500.0f;
static f32 s_view_aspect = 4.0f / 3.0f;
s32 g_view_mtx_buffer = 0;              // frame buffer the matrices were built for
static f32 s_view_fov_scales[VIEW_BASIS_COUNT] = {1.0f, 1.0f, 1.0f};       // by basis
static f32 s_persp_norm_scale = 1.0f;
static u32 s_mtx_count_max = 0;         // most matrices used in any frame
s32 g_view_basis_loaded = -1;           // basis whose matrices are loaded, -1: none

Mtx *g_mtx_pool[2];                     // matrix pool per frame buffer

// Matrices: by view, basis and frame buffer.
Mtx g_view_proj_mtxs[MAX_PLAYERS][VIEW_BASIS_COUNT][2];
Mtx g_view_look_mtxs[MAX_PLAYERS][VIEW_BASIS_COUNT][2];
u16 g_persp_norms[MAX_PLAYERS][VIEW_BASIS_COUNT][2];        // perspective normalisation

ViewBasis g_view_bases[MAX_PLAYERS][VIEW_BASIS_COUNT];      // by view and basis
static ViewCamera s_view_cameras[MAX_PLAYERS];
static s32 s_view_width;                // of every view
static s32 s_view_height;

// The current view.
static f32 s_view_scale_x;              // 1 / columns
static f32 s_view_scale_y;
static s32 s_view_x;                    // its edges
static s32 s_view_y;
static s32 s_view_right;
static s32 s_view_bottom;

static u16 s_in_look_at;                // 1 during guLookAt; never read
static u16 s_in_perspective;            // 1 during guPerspective; never read

// Splits the screen: layout is a SPLIT_SCREEN_ number. RR_viewSelect has to follow.
void RR_viewSetLayout(s32 layout) {
    s32 width;
    s32 height;

    if (layout == g_view_layout && s_view_dirty == 0) {
        return;
    }
    width = g_screen_width / g_view_cols[layout];
    height = g_screen_height / g_view_rows[layout];
    g_view_layout = layout;
    g_view_current = -1;
    s_view_dirty = 0;
    g_view_count = g_view_cols[layout] * g_view_rows[layout];
    s_view_width = width;
    s_view_height = height;
}

// Makes this view current: its scale, offset and edges (shrunk by border), the viewport and the
// scissor. With clear, also fills the view's part of the z buffer and the frame buffer.
void RR_viewSelect(s32 view, s32 border, u16 clear) {
    Gfx *gfx = g_gfx_head;
    s32 row;
    s32 col;
    f32 sx;
    f32 sy;
    ViewportList *lists;

    if (view != g_view_current || s_view_dirty) {
        row = view / g_view_cols[g_view_layout];
        col = view - row * g_view_cols[g_view_layout];
        g_view_current = view;
        s_view_dirty = 0;
        s_view_scale_x = 1.0f / g_view_cols[g_view_layout];
        s_view_scale_y = 1.0f / g_view_rows[g_view_layout];
        s_view_x = col * s_view_width;
        s_view_y = row * s_view_height;
        s_view_right = s_view_x + s_view_width;
        s_view_bottom = s_view_y + s_view_height;
        if (border) {
            s_view_x += border;
            s_view_y += border;
            s_view_right -= border;
            s_view_bottom -= border;
        }
    } else {
        row = view / g_view_cols[g_view_layout];
        col = view - row * g_view_cols[g_view_layout];
    }
    sx = g_screen_width * 2 * s_view_scale_x;
    sy = g_screen_height * 2 * s_view_scale_y;
    lists = g_frame_gfx;
    lists->vp[g_view_current].vp.vscale[0] = sx;
    lists->vp[g_view_current].vp.vscale[1] = sy;
    lists->vp[g_view_current].vp.vscale[2] = 0x1FF;
    lists->vp[g_view_current].vp.vscale[3] = 0;
    lists->vp[g_view_current].vp.vtrans[0] = sx + g_screen_width * col * 4 * s_view_scale_x;
    lists->vp[g_view_current].vp.vtrans[1] = sy + g_screen_height * row * 4 * s_view_scale_y;
    lists->vp[g_view_current].vp.vtrans[2] = 0x1FF;
    lists->vp[g_view_current].vp.vtrans[3] = 0;
    gSPViewport(gfx++, &g_frame_gfx->vp[g_view_current]);
    gDPSetScissor(gfx++, 0, 0, g_screen_width, g_screen_height);
    if (clear) {
        gDPSetScissor(gfx++, 0, 0, g_screen_width, g_screen_height);
        gDPSetRenderMode(gfx++, G_RM_OPA_SURF, G_RM_OPA_SURF2);
        gDPSetCycleType(gfx++, G_CYC_FILL);
        gDPSetColorImage(gfx++, g_screen_width, g_z_buffer);
        gDPSetFillColor(gfx++, FILL_DEPTH_FAR);
        gDPFillRectangle(gfx++, s_view_x - border, s_view_y - border, s_view_right + border,
                         s_view_bottom + border);
        gDPSetColorImage(gfx++, g_screen_width, g_frame_buffers[g_gfx_buffer]);
        gDPSetFillColor(gfx++, FILL_GREY);
        gDPFillRectangle(gfx++, s_view_x - border, s_view_y - border, s_view_right + border,
                         s_view_bottom + border);
        gDPSetCycleType(gfx++, G_CYC_1CYCLE);
    }
    gDPSetScissor(gfx++, s_view_x, s_view_y, s_view_right, s_view_bottom);
    g_gfx_head = gfx;
}

// Full-screen x to the current view's x; the next one the same for y.
f32 RR_viewMapX(f32 x) {
    return x * s_view_scale_x + s_view_x;
}

f32 RR_viewMapY(f32 y) {
    return y * s_view_scale_y + s_view_y;
}

// Where the camera of a view is, what it looks at and which way is up. The next three set one of these.
void RR_viewCameraSet(Vec3f *eye, Vec3f *at, Vec3f *up, s32 view) {
    RR_vec3Copy(eye, &s_view_cameras[view].eye);
    RR_vec3Copy(at, &s_view_cameras[view].at);
    RR_vec3Copy(up, &s_view_cameras[view].up);
}

void RR_viewCameraSetEye(Vec3f *eye, s32 view) {
    RR_vec3Copy(eye, &s_view_cameras[view].eye);
}

void RR_viewCameraSetAt(Vec3f *at, s32 view) {
    RR_vec3Copy(at, &s_view_cameras[view].at);
}

void RR_viewCameraSetUp(Vec3f *up, s32 view) {
    RR_vec3Copy(up, &s_view_cameras[view].up);
}

// Chooses the view whose camera is set up and culled against from now on.
void RR_viewUseCamera(s32 view) {
    g_view_camera = view;
}

// Stores v (eye, look-at point, up) as a basis of the current view, scaled but for the up vector.
void RR_viewBasisSet(Vec3f *v, s32 basis, f32 scale) {
    RR_vec3Scale(&v[0], &g_view_bases[g_view_current][basis].v[0], scale);
    RR_vec3Scale(&v[1], &g_view_bases[g_view_current][basis].v[1], scale);
    RR_vec3Scale(&v[2], &g_view_bases[g_view_current][basis].v[2], 1.0f);
}

// Sets up the current view's three bases from the camera of view; the near and far ones are
// only enabled while they stay within 16384.
void RR_viewBasisFromCamera(s32 view) {
    Vec3f minus_at;
    Vec3f eye_from_at;
    Vec3f from_at[3];

    RR_vec3Negate(&s_view_cameras[view].at, &minus_at);
    RR_vec3Add(&s_view_cameras[view].eye, &minus_at, &eye_from_at);
    RR_vec3Copy(&eye_from_at, &from_at[0]);
    RR_vec3Copy(&s_view_cameras[view].up, &from_at[2]);
    RR_vec3Zero(&from_at[1]);
    RR_viewBasisSet(&s_view_cameras[view].eye, VIEW_BASIS_TRACK, 4.0f);
    RR_vec3Zero(&g_view_bases[g_view_current][VIEW_BASIS_TRACK].offset);
    g_view_bases[g_view_current][VIEW_BASIS_TRACK].enabled = 1;
    RR_viewBasisSet(from_at, VIEW_BASIS_NEAR, 100.0f);
    RR_vec3Copy(&minus_at, &g_view_bases[g_view_current][VIEW_BASIS_NEAR].offset);
    g_view_bases[g_view_current][VIEW_BASIS_NEAR].enabled =
        RR_vec3Length(g_view_bases[g_view_current][VIEW_BASIS_NEAR].v) < 16384.0f;
    RR_viewBasisSet(from_at, VIEW_BASIS_FAR, 10.0f);
    RR_vec3Copy(&minus_at, &g_view_bases[g_view_current][VIEW_BASIS_FAR].offset);
    g_view_bases[g_view_current][VIEW_BASIS_FAR].enabled =
        RR_vec3Length(g_view_bases[g_view_current][VIEW_BASIS_FAR].v) < 16384.0f;
}

// 1 if the basis can be used: the near and far ones not when the eye is too far from the point looked at.
u16 RR_viewBasisEnabled(s32 basis) {
    return g_view_bases[g_view_current][basis].enabled;
}

// Field of view, in degrees.
void RR_viewSetFov(f32 fov) {
    if (fov < 360.0f) {
        g_view_fov = fov;
    }
}

// Distance from which on things are drawn: less than the far one and at most 1000.
void RR_viewSetNear(f32 near) {
    if (0.0f < near && near < s_view_far) {
        s_view_near = near;
    }
    if (s_view_near > 1000.0f) {
        s_view_near = 1000.0f;
    }
}

// Distance up to which things are drawn: more than the near one, less than 16384.
void RR_viewSetFar(f32 far) {
    if (far < 16384.0f && s_view_near < far) {
        s_view_far = far;
    }
}

// The far distance in the scale of a basis.
f32 RR_viewGetFarScaled(s32 basis) {
    return s_view_far * g_view_far_scales[basis];
}

void RR_viewSetAspect(f32 aspect) {
    s_view_aspect = aspect;
}

f32 RR_viewGetAspect(void) {
    return s_view_aspect;
}

// Builds the current view's matrices for each basis that can be used.
void RR_viewBuildMatrices(void) {
    s32 buf;
    s32 basis;
    f32 far;
    f32 near;

    buf = g_frame_count & 1;
    for (basis = 0; basis < VIEW_BASIS_COUNT; basis++) {
        if (g_view_bases[g_view_current][basis].enabled) {
            near = s_view_near * g_view_far_scales[basis];
            far = s_view_far * g_view_far_scales[basis];
            if (far > 32767.0f) {
                far = 32767.0f;
            }
            s_in_perspective = 1;
            guPerspective(&g_view_proj_mtxs[g_view_current][basis][buf], &g_persp_norms[g_view_current][basis][buf],
                          g_view_fov * s_view_fov_scales[basis], s_view_aspect, near, far, 1.0f);
            s_in_perspective = 0;
            s_in_look_at = 1;
            guLookAt(&g_view_look_mtxs[g_view_current][basis][buf],
                     g_view_bases[g_view_current][basis].v[0].x, g_view_bases[g_view_current][basis].v[0].y,
                     g_view_bases[g_view_current][basis].v[0].z, g_view_bases[g_view_current][basis].v[1].x,
                     g_view_bases[g_view_current][basis].v[1].y, g_view_bases[g_view_current][basis].v[1].z,
                     g_view_bases[g_view_current][basis].v[2].x, g_view_bases[g_view_current][basis].v[2].y,
                     g_view_bases[g_view_current][basis].v[2].z);
            s_in_look_at = 0;
        }
    }
    g_view_mtx_buffer = buf;
}

// Loads the matrices of a basis (this frame's buffer) into the display list.
void RR_viewLoadMatrices(s32 basis) {
    Gfx *gfx = g_gfx_head;

    if (basis != g_view_basis_loaded) {
        g_view_basis_loaded = basis;
        gSPPerspNormalize(gfx++, (u32)(g_persp_norms[g_view_current][basis][g_view_mtx_buffer] * s_persp_norm_scale));
        gSPMatrix(gfx++, &g_view_proj_mtxs[g_view_current][basis][g_view_mtx_buffer],
                  G_MTX_PROJECTION | G_MTX_LOAD | G_MTX_NOPUSH);
        gSPMatrix(gfx++, &g_view_look_mtxs[g_view_current][basis][g_view_mtx_buffer],
                  G_MTX_PROJECTION | G_MTX_MUL | G_MTX_NOPUSH);
        g_gfx_head = gfx;
        if (g_mtx_count > s_mtx_count_max) {
            s_mtx_count_max = g_mtx_count;
        }
    }
}

// Puts a copy of m in the matrix pool and loads it instead of the current matrix.
void RR_mtxLoad(Mtx *m) {
    Gfx *gfx = g_gfx_head;

    _bcopy(m, g_mtx_pool[g_gfx_buffer] + g_mtx_count, sizeof(Mtx));
    gSPMatrix(gfx++, g_mtx_pool[g_gfx_buffer] + g_mtx_count++, G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_NOPUSH);
    g_gfx_head = gfx;
    if (s_mtx_count_max < g_mtx_count) {
        s_mtx_count_max = g_mtx_count;
    }
}

// The same with a matrix built from a quaternion and a position.
void RR_mtxLoadQuat(Vec4f *q, Vec3f *pos) {
    Gfx *gfx = g_gfx_head;
    f32 mf[4][4];
    Mtx *m = g_mtx_pool[g_gfx_buffer] + g_mtx_count;

    RR_quatToMatrix(q, pos, mf);
    guMtxF2L(mf, m);
    gSPMatrix(gfx++, m, G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_NOPUSH);
    g_gfx_head = gfx;
    g_mtx_count++;
    if (s_mtx_count_max < g_mtx_count) {
        s_mtx_count_max = g_mtx_count;
    }
}

// Puts a copy of m in the pool and multiplies the current matrix by it; gSPPopMatrix brings that back.
void RR_mtxMul(Mtx *m) {
    Gfx *gfx = g_gfx_head;

    _bcopy(m, g_mtx_pool[g_gfx_buffer] + g_mtx_count, sizeof(Mtx));
    gSPMatrix(gfx++, g_mtx_pool[g_gfx_buffer] + g_mtx_count++, G_MTX_MODELVIEW | G_MTX_MUL | G_MTX_PUSH);
    g_gfx_head = gfx;
    if (s_mtx_count_max < g_mtx_count) {
        s_mtx_count_max = g_mtx_count;
    }
}

// Multiplies the current matrix by one built from a quaternion and a position.
void RR_mtxMulQuat(Vec4f *q, Vec3f *pos) {
    Gfx *gfx = g_gfx_head;
    f32 mf[4][4];
    Mtx *m = g_mtx_pool[g_gfx_buffer] + g_mtx_count;

    RR_quatToMatrix(q, pos, mf);
    guMtxF2L(mf, m);
    gSPMatrix(gfx++, m, G_MTX_MODELVIEW | G_MTX_MUL | G_MTX_PUSH);
    g_gfx_head = gfx;
    g_mtx_count++;
    if (s_mtx_count_max < g_mtx_count) {
        s_mtx_count_max = g_mtx_count;
    }
}

// Copies m into the matrix pool without loading it.
void RR_mtxPoolAdd(Mtx *m) {
    _bcopy(m, g_mtx_pool[g_gfx_buffer] + g_mtx_count++, sizeof(Mtx));
}

// Loads matrix i of the pool.
void RR_mtxPoolLoad(s32 i) {
    Gfx *gfx = g_gfx_head;

    gSPMatrix(gfx++, g_mtx_pool[g_gfx_buffer] + i, G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_NOPUSH);
    g_gfx_head = gfx;
}

// Multiplies by matrix i of the pool.
void RR_mtxPoolMul(s32 i) {
    Gfx *gfx = g_gfx_head;

    gSPMatrix(gfx++, g_mtx_pool[g_gfx_buffer] + i, G_MTX_MODELVIEW | G_MTX_MUL | G_MTX_PUSH);
    g_gfx_head = gfx;
}

// One full-screen view with camera 0 looking from eye to at. near is unused.
void RR_viewInit(Vec3f *eye, Vec3f *at, Vec3f *up, f32 aspect, f32 near, f32 far, f32 fov) {
    RR_viewSetLayout(SPLIT_SCREEN_1_VIEW);
    RR_viewSelect(0, 0, 0);
    RR_viewUseCamera(0);
    RR_viewSetFov(fov);
    RR_viewSetFar(far);
    RR_viewSetAspect(aspect);
    RR_viewCameraSet(eye, at, up, 0);
    RR_viewBasisFromCamera(0);
    RR_viewBuildMatrices();
}
