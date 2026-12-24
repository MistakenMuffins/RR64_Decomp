// Split-screen views and their cameras (0x80015C10 - 0x80017050).
#include "common.h"
#include "gfx.h"
#include "view.h"

typedef struct ViewCamera {
    Vec3f eye;
    Vec3f at;
    Vec3f up;
} ViewCamera; // 0x24

void RR_vec3Copy(Vec3f *src, Vec3f *dst);
void RR_vec3Scale(Vec3f *v, Vec3f *out, f32 s);
void RR_vec3Negate(Vec3f *v, Vec3f *out);
void RR_vec3Add(Vec3f *a, Vec3f *b, Vec3f *out);
void RR_vec3Zero(Vec3f *v);
f32 RR_vec3Length(Vec3f *v);
void RR_viewBasisSet(Vec3f *v, s32 i, f32 s);
void RR_viewSelect(s32 i, s32 border, u16 clear);
void RR_viewBuildMatrices(void);

extern s32 g_view_layout;    // SPLIT_SCREEN_...; two views are two rows
extern s32 g_view_current;
extern s32 g_view_count;
extern s32 g_view_cols[3]; // columns per layout
extern s32 g_view_rows[3]; // rows per layout
extern u16 s_view_dirty;    // set to force a re-layout
extern s32 s_view_width;
extern s32 s_view_height;
extern f32 s_view_scale_x;     // x scale of the current view
extern f32 s_view_scale_y;
extern s32 s_view_x;     // x offset
extern s32 s_view_y;     // y offset
extern s32 g_screen_width;
extern s32 g_screen_height;
extern f32 g_view_far_scales[];   // far-distance multipliers
extern f32 s_view_near;
extern f32 s_view_far;
extern f32 s_view_aspect;
extern ViewCamera s_view_cameras[];

extern s32 g_gfx_buffer;
extern s32 g_view_mtx_buffer;      // frame buffer the view matrices were built for
extern s32 g_view_basis_loaded;      // basis whose matrices are loaded
extern f32 s_persp_norm_scale;
extern u16 g_persp_norms[][3][2];     // perspective normalisation: view, basis, buffer
extern u32 g_mtx_count;      // matrices used this frame
extern u32 s_mtx_count_max;      // most matrices used in any frame

void _bcopy(void *src, void *dst, s32 size);
void guMtxF2L(f32 mf[4][4], Mtx *m);
void RR_quatToMatrix(Vec4f *q, Vec3f *pos, f32 m[4][4]);

extern u32 g_frame_count;
extern f32 s_view_fov_scales[];
extern u16 s_in_look_at;
extern u16 s_in_perspective;
extern s32 s_view_right;      // right edge of the current view
extern s32 s_view_bottom;
extern void *g_z_buffer;
extern void *g_frame_buffers[2];
void guPerspective(Mtx *m, u16 *norm, f32 fov, f32 aspect, f32 near, f32 far, f32 scale);
void guLookAt(Mtx *m, f32, f32, f32, f32, f32, f32, f32, f32, f32);

void RR_viewSetLayout(s32 layout) {
    s32 w;
    s32 h;

    if (layout == g_view_layout && s_view_dirty == 0) {
        return;
    }
    w = g_screen_width / g_view_cols[layout];
    h = g_screen_height / g_view_rows[layout];
    g_view_layout = layout;
    g_view_current = -1;
    s_view_dirty = 0;
    g_view_count = g_view_cols[layout] * g_view_rows[layout];
    s_view_width = w;
    s_view_height = h;
}

// Makes view i current: its scale, offset and edges (shrunk by border), the viewport and the
// scissor. With clear, also fills the view's part of the z buffer and the frame buffer.
void RR_viewSelect(s32 i, s32 border, u16 clear) {
    Gfx *gfx = g_gfx_head;
    s32 row;
    s32 col;
    f32 sx;
    f32 sy;
    ViewportList *l;

    if (i != g_view_current || s_view_dirty) {
        row = i / g_view_cols[g_view_layout];
        col = i - row * g_view_cols[g_view_layout];
        g_view_current = i;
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
        row = i / g_view_cols[g_view_layout];
        col = i - row * g_view_cols[g_view_layout];
    }
    sx = g_screen_width * 2 * s_view_scale_x;
    sy = g_screen_height * 2 * s_view_scale_y;
    l = g_frame_gfx;
    l->vp[g_view_current].vp.vscale[0] = sx;
    l->vp[g_view_current].vp.vscale[1] = sy;
    l->vp[g_view_current].vp.vscale[2] = 0x1FF;
    l->vp[g_view_current].vp.vscale[3] = 0;
    l->vp[g_view_current].vp.vtrans[0] = sx + g_screen_width * col * 4 * s_view_scale_x;
    l->vp[g_view_current].vp.vtrans[1] = sy + g_screen_height * row * 4 * s_view_scale_y;
    l->vp[g_view_current].vp.vtrans[2] = 0x1FF;
    l->vp[g_view_current].vp.vtrans[3] = 0;
    gSPViewport(gfx++, &g_frame_gfx->vp[g_view_current]);
    gDPSetScissor(gfx++, 0, 0, g_screen_width, g_screen_height);
    if (clear) {
        gDPSetScissor(gfx++, 0, 0, g_screen_width, g_screen_height);
        gCmd(gfx++, 0xE200001C, 0x0F0A4000);
        gCmd(gfx++, 0xE3000A01, 0x300000);
        gDPSetColorImage(gfx++, g_screen_width, g_z_buffer);
        gCmd(gfx++, 0xF7000000, 0xFFFCFFFC);
        gDPFillRectangle(gfx++, s_view_x - border, s_view_y - border, s_view_right + border,
                         s_view_bottom + border);
        gDPSetColorImage(gfx++, g_screen_width, g_frame_buffers[g_gfx_buffer]);
        gCmd(gfx++, 0xF7000000, 0x84218421);
        gDPFillRectangle(gfx++, s_view_x - border, s_view_y - border, s_view_right + border,
                         s_view_bottom + border);
        gCmd(gfx++, 0xE3000A01, 0);
    }
    gDPSetScissor(gfx++, s_view_x, s_view_y, s_view_right, s_view_bottom);
    g_gfx_head = gfx;
}

// Full-screen x to the current view's x.
f32 RR_viewMapX(f32 x) {
    return x * s_view_scale_x + s_view_x;
}

f32 RR_viewMapY(f32 y) {
    return y * s_view_scale_y + s_view_y;
}

void RR_viewCameraSet(Vec3f *eye, Vec3f *at, Vec3f *up, s32 i) {
    RR_vec3Copy(eye, &s_view_cameras[i].eye);
    RR_vec3Copy(at, &s_view_cameras[i].at);
    RR_vec3Copy(up, &s_view_cameras[i].up);
}

void RR_viewCameraSetEye(Vec3f *eye, s32 i) {
    RR_vec3Copy(eye, &s_view_cameras[i].eye);
}

void RR_viewCameraSetAt(Vec3f *at, s32 i) {
    RR_vec3Copy(at, &s_view_cameras[i].at);
}

void RR_viewCameraSetUp(Vec3f *up, s32 i) {
    RR_vec3Copy(up, &s_view_cameras[i].up);
}

void RR_viewUseCamera(s32 x) {
    g_view_camera = x;
}

// Stores v[0..2] scaled (the last by 1) as basis i of the current view.
void RR_viewBasisSet(Vec3f *v, s32 i, f32 s) {
    RR_vec3Scale(&v[0], &g_view_bases[g_view_current][i].v[0], s);
    RR_vec3Scale(&v[1], &g_view_bases[g_view_current][i].v[1], s);
    RR_vec3Scale(&v[2], &g_view_bases[g_view_current][i].v[2], 1.0f);
}

// Sets up the current view's three bases from camera i; the near and far ones are
// only enabled while they stay within 16384.
void RR_viewBasisFromCamera(s32 i) {
    Vec3f neg;
    Vec3f d;
    Vec3f b[3];

    RR_vec3Negate(&s_view_cameras[i].at, &neg);
    RR_vec3Add(&s_view_cameras[i].eye, &neg, &d);
    RR_vec3Copy(&d, &b[0]);
    RR_vec3Copy(&s_view_cameras[i].up, &b[2]);
    RR_vec3Zero(&b[1]);
    RR_viewBasisSet(&s_view_cameras[i].eye, VIEW_BASIS_TRACK, 4.0f);
    RR_vec3Zero(&g_view_bases[g_view_current][VIEW_BASIS_TRACK].unk24);
    g_view_bases[g_view_current][VIEW_BASIS_TRACK].enabled = 1;
    RR_viewBasisSet(b, VIEW_BASIS_NEAR, 100.0f);
    RR_vec3Copy(&neg, &g_view_bases[g_view_current][VIEW_BASIS_NEAR].unk24);
    g_view_bases[g_view_current][VIEW_BASIS_NEAR].enabled =
        RR_vec3Length(g_view_bases[g_view_current][VIEW_BASIS_NEAR].v) < 16384.0f;
    RR_viewBasisSet(b, VIEW_BASIS_FAR, 10.0f);
    RR_vec3Copy(&neg, &g_view_bases[g_view_current][VIEW_BASIS_FAR].unk24);
    g_view_bases[g_view_current][VIEW_BASIS_FAR].enabled =
        RR_vec3Length(g_view_bases[g_view_current][VIEW_BASIS_FAR].v) < 16384.0f;
}

u16 RR_viewBasisEnabled(s32 i) {
    return g_view_bases[g_view_current][i].enabled;
}

void RR_viewSetFov(f32 fov) {
    if (fov < 360.0f) {
        g_view_fov = fov;
    }
}

void RR_viewSetNear(f32 near) {
    if (0.0f < near && near < s_view_far) {
        s_view_near = near;
    }
    if (s_view_near > 1000.0f) {
        s_view_near = 1000.0f;
    }
}

void RR_viewSetFar(f32 far) {
    if (far < 16384.0f && s_view_near < far) {
        s_view_far = far;
    }
}

f32 RR_viewGetFarScaled(s32 i) {
    return s_view_far * g_view_far_scales[i];
}

void RR_viewSetAspect(f32 aspect) {
    s_view_aspect = aspect;
}

f32 RR_viewGetAspect(void) {
    return s_view_aspect;
}

void RR_viewBuildMatrices(void) {
    s32 buf;
    s32 i;
    f32 far;
    f32 near;

    buf = g_frame_count & 1;
    for (i = 0; i < 3; i++) {
        if (g_view_bases[g_view_current][i].enabled) {
            near = s_view_near * g_view_far_scales[i];
            far = s_view_far * g_view_far_scales[i];
            if (far > 32767.0f) {
                far = 32767.0f;
            }
            s_in_perspective = 1;
            guPerspective(&g_view_proj_mtxs[g_view_current][i][buf], &g_persp_norms[g_view_current][i][buf],
                          g_view_fov * s_view_fov_scales[i], s_view_aspect, near, far, 1.0f);
            s_in_perspective = 0;
            s_in_look_at = 1;
            guLookAt(&g_view_look_mtxs[g_view_current][i][buf],
                     g_view_bases[g_view_current][i].v[0].x, g_view_bases[g_view_current][i].v[0].y,
                     g_view_bases[g_view_current][i].v[0].z, g_view_bases[g_view_current][i].v[1].x,
                     g_view_bases[g_view_current][i].v[1].y, g_view_bases[g_view_current][i].v[1].z,
                     g_view_bases[g_view_current][i].v[2].x, g_view_bases[g_view_current][i].v[2].y,
                     g_view_bases[g_view_current][i].v[2].z);
            s_in_look_at = 0;
        }
    }
    g_view_mtx_buffer = buf;
}

// Loads basis i's matrices (this frame's buffer) into the display list.
void RR_viewLoadMatrices(s32 i) {
    Gfx *gfx = g_gfx_head;

    if (i != g_view_basis_loaded) {
        g_view_basis_loaded = i;
        gSPPerspNormalize(gfx++, (u32)(g_persp_norms[g_view_current][i][g_view_mtx_buffer] * s_persp_norm_scale));
        gSPMatrix(gfx++, &g_view_proj_mtxs[g_view_current][i][g_view_mtx_buffer], 7);
        gSPMatrix(gfx++, &g_view_look_mtxs[g_view_current][i][g_view_mtx_buffer], 5);
        g_gfx_head = gfx;
        if (g_mtx_count > s_mtx_count_max) {
            s_mtx_count_max = g_mtx_count;
        }
    }
}

void RR_mtxLoad(Mtx *m) {
    Gfx *gfx = g_gfx_head;

    _bcopy(m, g_mtx_pool[g_gfx_buffer] + g_mtx_count, sizeof(Mtx));
    gSPMatrix(gfx++, g_mtx_pool[g_gfx_buffer] + g_mtx_count++, 3);
    g_gfx_head = gfx;
    if (s_mtx_count_max < g_mtx_count) {
        s_mtx_count_max = g_mtx_count;
    }
}

void RR_mtxLoadQuat(Vec4f *q, Vec3f *pos) {
    Gfx *gfx = g_gfx_head;
    f32 mf[4][4];
    Mtx *m = g_mtx_pool[g_gfx_buffer] + g_mtx_count;

    RR_quatToMatrix(q, pos, mf);
    guMtxF2L(mf, m);
    gSPMatrix(gfx++, m, 3);
    g_gfx_head = gfx;
    g_mtx_count++;
    if (s_mtx_count_max < g_mtx_count) {
        s_mtx_count_max = g_mtx_count;
    }
}

void RR_mtxMul(Mtx *m) {
    Gfx *gfx = g_gfx_head;

    _bcopy(m, g_mtx_pool[g_gfx_buffer] + g_mtx_count, sizeof(Mtx));
    gSPMatrix(gfx++, g_mtx_pool[g_gfx_buffer] + g_mtx_count++, 0);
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
    gSPMatrix(gfx++, m, 0);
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

// Loads pool matrix i.
void RR_mtxPoolLoad(s32 i) {
    Gfx *gfx = g_gfx_head;

    gSPMatrix(gfx++, g_mtx_pool[g_gfx_buffer] + i, 3);
    g_gfx_head = gfx;
}

// Multiplies by pool matrix i.
void RR_mtxPoolMul(s32 i) {
    Gfx *gfx = g_gfx_head;

    gSPMatrix(gfx++, g_mtx_pool[g_gfx_buffer] + i, 0);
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
