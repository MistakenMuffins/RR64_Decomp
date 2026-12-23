// Split-screen views and their cameras (0x80015C10 - 0x80017050).
#include "common.h"
#include "gfx.h"

typedef struct ViewCamera {
    Vec3f eye;
    Vec3f at;
    Vec3f up;
} ViewCamera; // 0x24

typedef struct ViewBasis {
    Vec3f v[3];
    Vec3f unk24;
    u16 enabled;
} ViewBasis; // 0x34

void RR_vec3Copy(Vec3f *src, Vec3f *dst);
void RR_vec3Scale(Vec3f *v, Vec3f *out, f32 s);
void RR_vec3Negate(Vec3f *v, Vec3f *out);
void RR_vec3Add(Vec3f *a, Vec3f *b, Vec3f *out);
void RR_vec3Zero(Vec3f *v);
f32 RR_vec3Length(Vec3f *v);
void RR_viewBasisSet(Vec3f *v, s32 i, f32 s);
void func_80015CFC(s32 i, s32 border, u16 clear);
void RR_viewBuildMatrices(void);

extern s32 g_view_layout;    // 0: 1x1, 1: 1x2 (two rows), 2: 2x2
extern s32 g_view_current;    // current view
extern s32 g_view_count;    // view count
extern s32 g_view_cols[3]; // columns per layout
extern s32 g_view_rows[3]; // rows per layout
extern u16 g_view_dirty;    // set to force a re-layout
extern s32 D_8009DBA8;
extern s32 g_view_width;    // view width
extern s32 g_view_height;    // view height
extern f32 g_view_scale_x;     // x scale of the current view
extern f32 g_view_scale_y;     // y scale
extern s32 g_view_x;     // x offset
extern s32 g_view_y;     // y offset
extern s32 g_screen_width;
extern s32 g_screen_height;
extern f32 g_view_far_scales[];   // far-distance multipliers
extern f32 g_view_fov;     // field of view (degrees)
extern f32 g_view_near;     // near distance
extern f32 g_view_far;     // far distance
extern f32 g_view_aspect;     // aspect ratio
extern ViewCamera g_view_cameras[];
extern ViewBasis g_view_bases[][3];

extern s32 g_gfx_buffer;
extern s32 D_8009DBD4;      // frame buffer the view matrices were built for
extern s32 D_8009DBEC;      // basis whose matrices are loaded
extern f32 D_8009DBE4;
extern u16 D_800B73E8[][3][2];     // perspective normalisation: view, basis, buffer
extern u32 D_800B0810;      // matrices used this frame
extern u32 D_8009DBE8;      // most matrices used in any frame

void _bcopy(void *src, void *dst, s32 size);
void guMtxF2L(f32 mf[4][4], Mtx *m);
void RR_quatToMatrix(Vec4f *q, Vec3f *pos, f32 m[4][4]);

extern u32 g_frame_count;
extern f32 D_8009DBD8[];
extern u16 D_800B6DD8;
extern u16 D_800B6DDA;
extern s32 D_800B6DDC;      // right edge of the current view
extern s32 D_800B6DE0;      // bottom edge
extern void *D_800D6860;    // z buffer
extern void *D_800D6868[2]; // frame buffers
void guPerspective(Mtx *m, u16 *norm, f32 fov, f32 aspect, f32 near, f32 far, f32 scale);
void guLookAt(Mtx *m, f32, f32, f32, f32, f32, f32, f32, f32, f32);

void RR_viewSetLayout(s32 layout) {
    s32 w;
    s32 h;

    if (layout == g_view_layout && g_view_dirty == 0) {
        return;
    }
    w = g_screen_width / g_view_cols[layout];
    h = g_screen_height / g_view_rows[layout];
    g_view_layout = layout;
    g_view_current = -1;
    g_view_dirty = 0;
    g_view_count = g_view_cols[layout] * g_view_rows[layout];
    g_view_width = w;
    g_view_height = h;
}

// Makes view i current: its scale, offset and edges (shrunk by border), the viewport and the
// scissor. With clear, also fills the view's part of the z buffer and the frame buffer.
void func_80015CFC(s32 i, s32 border, u16 clear) {
    Gfx *gfx = g_gfx_head;
    s32 row;
    s32 col;
    f32 sx;
    f32 sy;
    ViewportList *l;

    if (i != g_view_current || g_view_dirty) {
        row = i / g_view_cols[g_view_layout];
        col = i - row * g_view_cols[g_view_layout];
        g_view_current = i;
        g_view_dirty = 0;
        g_view_scale_x = 1.0f / g_view_cols[g_view_layout];
        g_view_scale_y = 1.0f / g_view_rows[g_view_layout];
        g_view_x = col * g_view_width;
        g_view_y = row * g_view_height;
        D_800B6DDC = g_view_x + g_view_width;
        D_800B6DE0 = g_view_y + g_view_height;
        if (border) {
            g_view_x += border;
            g_view_y += border;
            D_800B6DDC -= border;
            D_800B6DE0 -= border;
        }
    } else {
        row = i / g_view_cols[g_view_layout];
        col = i - row * g_view_cols[g_view_layout];
    }
    sx = g_screen_width * 2 * g_view_scale_x;
    sy = g_screen_height * 2 * g_view_scale_y;
    l = D_8009CB90;
    l->vp[g_view_current].vp.vscale[0] = sx;
    l->vp[g_view_current].vp.vscale[1] = sy;
    l->vp[g_view_current].vp.vscale[2] = 0x1FF;
    l->vp[g_view_current].vp.vscale[3] = 0;
    l->vp[g_view_current].vp.vtrans[0] = sx + g_screen_width * col * 4 * g_view_scale_x;
    l->vp[g_view_current].vp.vtrans[1] = sy + g_screen_height * row * 4 * g_view_scale_y;
    l->vp[g_view_current].vp.vtrans[2] = 0x1FF;
    l->vp[g_view_current].vp.vtrans[3] = 0;
    gSPViewport(gfx++, &D_8009CB90->vp[g_view_current]);
    gDPSetScissor(gfx++, 0, 0, g_screen_width, g_screen_height);
    if (clear) {
        gDPSetScissor(gfx++, 0, 0, g_screen_width, g_screen_height);
        gCmd(gfx++, 0xE200001C, 0x0F0A4000);
        gCmd(gfx++, 0xE3000A01, 0x300000);
        gDPSetColorImage(gfx++, g_screen_width, D_800D6860);
        gCmd(gfx++, 0xF7000000, 0xFFFCFFFC);
        gDPFillRectangle(gfx++, g_view_x - border, g_view_y - border, D_800B6DDC + border,
                         D_800B6DE0 + border);
        gDPSetColorImage(gfx++, g_screen_width, D_800D6868[g_gfx_buffer]);
        gCmd(gfx++, 0xF7000000, 0x84218421);
        gDPFillRectangle(gfx++, g_view_x - border, g_view_y - border, D_800B6DDC + border,
                         D_800B6DE0 + border);
        gCmd(gfx++, 0xE3000A01, 0);
    }
    gDPSetScissor(gfx++, g_view_x, g_view_y, D_800B6DDC, D_800B6DE0);
    g_gfx_head = gfx;
}

// Full-screen x to the current view's x.
f32 RR_viewMapX(f32 x) {
    return x * g_view_scale_x + g_view_x;
}

f32 RR_viewMapY(f32 y) {
    return y * g_view_scale_y + g_view_y;
}

void RR_viewCameraSet(Vec3f *eye, Vec3f *at, Vec3f *up, s32 i) {
    RR_vec3Copy(eye, &g_view_cameras[i].eye);
    RR_vec3Copy(at, &g_view_cameras[i].at);
    RR_vec3Copy(up, &g_view_cameras[i].up);
}

void RR_viewCameraSetEye(Vec3f *eye, s32 i) {
    RR_vec3Copy(eye, &g_view_cameras[i].eye);
}

void RR_viewCameraSetAt(Vec3f *at, s32 i) {
    RR_vec3Copy(at, &g_view_cameras[i].at);
}

void RR_viewCameraSetUp(Vec3f *up, s32 i) {
    RR_vec3Copy(up, &g_view_cameras[i].up);
}

void func_80016374(s32 x) {
    D_8009DBA8 = x;
}

// Stores v[0..2] scaled (the last by 1) as basis i of the current view.
void RR_viewBasisSet(Vec3f *v, s32 i, f32 s) {
    RR_vec3Scale(&v[0], &g_view_bases[g_view_current][i].v[0], s);
    RR_vec3Scale(&v[1], &g_view_bases[g_view_current][i].v[1], s);
    RR_vec3Scale(&v[2], &g_view_bases[g_view_current][i].v[2], 1.0f);
}

// Sets up the current view's three bases from camera i; bases 1 and 2 are
// only enabled while they stay within 16384.
void RR_viewBasisFromCamera(s32 i) {
    Vec3f neg;
    Vec3f d;
    Vec3f b[3];

    RR_vec3Negate(&g_view_cameras[i].at, &neg);
    RR_vec3Add(&g_view_cameras[i].eye, &neg, &d);
    RR_vec3Copy(&d, &b[0]);
    RR_vec3Copy(&g_view_cameras[i].up, &b[2]);
    RR_vec3Zero(&b[1]);
    RR_viewBasisSet(&g_view_cameras[i].eye, 0, 4.0f);
    RR_vec3Zero(&g_view_bases[g_view_current][0].unk24);
    g_view_bases[g_view_current][0].enabled = 1;
    RR_viewBasisSet(b, 1, 100.0f);
    RR_vec3Copy(&neg, &g_view_bases[g_view_current][1].unk24);
    g_view_bases[g_view_current][1].enabled = RR_vec3Length(g_view_bases[g_view_current][1].v) < 16384.0f;
    RR_viewBasisSet(b, 2, 10.0f);
    RR_vec3Copy(&neg, &g_view_bases[g_view_current][2].unk24);
    g_view_bases[g_view_current][2].enabled = RR_vec3Length(g_view_bases[g_view_current][2].v) < 16384.0f;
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
    if (0.0f < near && near < g_view_far) {
        g_view_near = near;
    }
    if (g_view_near > 1000.0f) {
        g_view_near = 1000.0f;
    }
}

void RR_viewSetFar(f32 far) {
    if (far < 16384.0f && g_view_near < far) {
        g_view_far = far;
    }
}

f32 RR_viewGetFarScaled(s32 i) {
    return g_view_far * g_view_far_scales[i];
}

void RR_viewSetAspect(f32 aspect) {
    g_view_aspect = aspect;
}

f32 RR_viewGetAspect(void) {
    return g_view_aspect;
}

// Not matched yet: see nonmatching/view.c.

void RR_viewBuildMatrices(void) {
    s32 buf;
    s32 i;
    f32 far;
    f32 near;

    buf = g_frame_count & 1;
    for (i = 0; i < 3; i++) {
        if (g_view_bases[g_view_current][i].enabled) {
            near = g_view_near * g_view_far_scales[i];
            far = g_view_far * g_view_far_scales[i];
            if (far > 32767.0f) {
                far = 32767.0f;
            }
            D_800B6DDA = 1;
            guPerspective(&D_800B6568[g_view_current][i][buf], &D_800B73E8[g_view_current][i][buf],
                          g_view_fov * D_8009DBD8[i], g_view_aspect, near, far, 1.0f);
            D_800B6DDA = 0;
            D_800B6DD8 = 1;
            guLookAt(&D_800B6DE8[g_view_current][i][buf],
                     g_view_bases[g_view_current][i].v[0].x, g_view_bases[g_view_current][i].v[0].y,
                     g_view_bases[g_view_current][i].v[0].z, g_view_bases[g_view_current][i].v[1].x,
                     g_view_bases[g_view_current][i].v[1].y, g_view_bases[g_view_current][i].v[1].z,
                     g_view_bases[g_view_current][i].v[2].x, g_view_bases[g_view_current][i].v[2].y,
                     g_view_bases[g_view_current][i].v[2].z);
            D_800B6DD8 = 0;
        }
    }
    D_8009DBD4 = buf;
}

// Loads basis i's matrices (this frame's buffer) into the display list.
void RR_viewLoadMatrices(s32 i) {
    Gfx *gfx = g_gfx_head;

    if (i != D_8009DBEC) {
        D_8009DBEC = i;
        gSPPerspNormalize(gfx++, (u32)(D_800B73E8[g_view_current][i][D_8009DBD4] * D_8009DBE4));
        gSPMatrix(gfx++, &D_800B6568[g_view_current][i][D_8009DBD4], 7);
        gSPMatrix(gfx++, &D_800B6DE8[g_view_current][i][D_8009DBD4], 5);
        g_gfx_head = gfx;
        if (D_800B0810 > D_8009DBE8) {
            D_8009DBE8 = D_800B0810;
        }
    }
}

void RR_mtxLoad(Mtx *m) {
    Gfx *gfx = g_gfx_head;

    _bcopy(m, D_800B6550[g_gfx_buffer] + D_800B0810, sizeof(Mtx));
    gSPMatrix(gfx++, D_800B6550[g_gfx_buffer] + D_800B0810++, 3);
    g_gfx_head = gfx;
    if (D_8009DBE8 < D_800B0810) {
        D_8009DBE8 = D_800B0810;
    }
}

void RR_mtxLoadQuat(Vec4f *q, Vec3f *pos) {
    Gfx *gfx = g_gfx_head;
    f32 mf[4][4];
    Mtx *m = D_800B6550[g_gfx_buffer] + D_800B0810;

    RR_quatToMatrix(q, pos, mf);
    guMtxF2L(mf, m);
    gSPMatrix(gfx++, m, 3);
    g_gfx_head = gfx;
    D_800B0810++;
    if (D_8009DBE8 < D_800B0810) {
        D_8009DBE8 = D_800B0810;
    }
}

void RR_mtxMul(Mtx *m) {
    Gfx *gfx = g_gfx_head;

    _bcopy(m, D_800B6550[g_gfx_buffer] + D_800B0810, sizeof(Mtx));
    gSPMatrix(gfx++, D_800B6550[g_gfx_buffer] + D_800B0810++, 0);
    g_gfx_head = gfx;
    if (D_8009DBE8 < D_800B0810) {
        D_8009DBE8 = D_800B0810;
    }
}

// Multiplies the current matrix by one built from a quaternion and a position.
void func_80016DE8(Vec4f *q, Vec3f *pos) {
    Gfx *gfx = g_gfx_head;
    f32 mf[4][4];
    Mtx *m = D_800B6550[g_gfx_buffer] + D_800B0810;

    RR_quatToMatrix(q, pos, mf);
    guMtxF2L(mf, m);
    gSPMatrix(gfx++, m, 0);
    g_gfx_head = gfx;
    D_800B0810++;
    if (D_8009DBE8 < D_800B0810) {
        D_8009DBE8 = D_800B0810;
    }
}

// Copies m into the matrix pool without loading it.
void func_80016EA4(Mtx *m) {
    _bcopy(m, D_800B6550[g_gfx_buffer] + D_800B0810++, sizeof(Mtx));
}

// Loads pool matrix i.
void func_80016EF4(s32 i) {
    Gfx *gfx = g_gfx_head;

    gSPMatrix(gfx++, D_800B6550[g_gfx_buffer] + i, 3);
    g_gfx_head = gfx;
}

// Multiplies by pool matrix i.
void func_80016F48(s32 i) {
    Gfx *gfx = g_gfx_head;

    gSPMatrix(gfx++, D_800B6550[g_gfx_buffer] + i, 0);
    g_gfx_head = gfx;
}

// One full-screen view with camera 0 looking from eye to at. near is unused.
void RR_viewInit(Vec3f *eye, Vec3f *at, Vec3f *up, f32 aspect, f32 near, f32 far, f32 fov) {
    RR_viewSetLayout(0);
    func_80015CFC(0, 0, 0);
    func_80016374(0);
    RR_viewSetFov(fov);
    RR_viewSetFar(far);
    RR_viewSetAspect(aspect);
    RR_viewCameraSet(eye, at, up, 0);
    RR_viewBasisFromCamera(0);
    RR_viewBuildMatrices();
}
