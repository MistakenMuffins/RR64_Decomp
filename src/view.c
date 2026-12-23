// Split-screen views and their cameras (0x80015C10 - 0x80017050).
#include "common.h"
#include "include_asm.h"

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

void vec3_copy(Vec3f *src, Vec3f *dst);
void vec3_scale(Vec3f *v, Vec3f *out, f32 s);
void vec3_negate(Vec3f *v, Vec3f *out);
void vec3_add(Vec3f *a, Vec3f *b, Vec3f *out);
void vec3_zero(Vec3f *v);
f32 vec3_length(Vec3f *v);
void view_basis_set(Vec3f *v, s32 i, f32 s);
void func_80015CFC(s32 i, s32 border, u16 clear);
void view_build_matrices(void);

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

void view_set_layout(s32 layout) {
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

INCLUDE_ASM("asm/nonmatchings/view", func_80015CFC);

// Full-screen x to the current view's x.
f32 view_map_x(f32 x) {
    return x * g_view_scale_x + g_view_x;
}

f32 view_map_y(f32 y) {
    return y * g_view_scale_y + g_view_y;
}

void view_camera_set(Vec3f *eye, Vec3f *at, Vec3f *up, s32 i) {
    vec3_copy(eye, &g_view_cameras[i].eye);
    vec3_copy(at, &g_view_cameras[i].at);
    vec3_copy(up, &g_view_cameras[i].up);
}

void view_camera_set_eye(Vec3f *eye, s32 i) {
    vec3_copy(eye, &g_view_cameras[i].eye);
}

void view_camera_set_at(Vec3f *at, s32 i) {
    vec3_copy(at, &g_view_cameras[i].at);
}

void view_camera_set_up(Vec3f *up, s32 i) {
    vec3_copy(up, &g_view_cameras[i].up);
}

void func_80016374(s32 x) {
    D_8009DBA8 = x;
}

// Stores v[0..2] scaled (the last by 1) as basis i of the current view.
void view_basis_set(Vec3f *v, s32 i, f32 s) {
    vec3_scale(&v[0], &g_view_bases[g_view_current][i].v[0], s);
    vec3_scale(&v[1], &g_view_bases[g_view_current][i].v[1], s);
    vec3_scale(&v[2], &g_view_bases[g_view_current][i].v[2], 1.0f);
}

// Sets up the current view's three bases from camera i; bases 1 and 2 are
// only enabled while they stay within 16384.
void view_basis_from_camera(s32 i) {
    Vec3f neg;
    Vec3f d;
    Vec3f b[3];

    vec3_negate(&g_view_cameras[i].at, &neg);
    vec3_add(&g_view_cameras[i].eye, &neg, &d);
    vec3_copy(&d, &b[0]);
    vec3_copy(&g_view_cameras[i].up, &b[2]);
    vec3_zero(&b[1]);
    view_basis_set(&g_view_cameras[i].eye, 0, 4.0f);
    vec3_zero(&g_view_bases[g_view_current][0].unk24);
    g_view_bases[g_view_current][0].enabled = 1;
    view_basis_set(b, 1, 100.0f);
    vec3_copy(&neg, &g_view_bases[g_view_current][1].unk24);
    g_view_bases[g_view_current][1].enabled = vec3_length(g_view_bases[g_view_current][1].v) < 16384.0f;
    view_basis_set(b, 2, 10.0f);
    vec3_copy(&neg, &g_view_bases[g_view_current][2].unk24);
    g_view_bases[g_view_current][2].enabled = vec3_length(g_view_bases[g_view_current][2].v) < 16384.0f;
}

u16 view_basis_enabled(s32 i) {
    return g_view_bases[g_view_current][i].enabled;
}

void view_set_fov(f32 fov) {
    if (fov < 360.0f) {
        g_view_fov = fov;
    }
}

void view_set_near(f32 near) {
    if (0.0f < near && near < g_view_far) {
        g_view_near = near;
    }
    if (g_view_near > 1000.0f) {
        g_view_near = 1000.0f;
    }
}

void view_set_far(f32 far) {
    if (far < 16384.0f && g_view_near < far) {
        g_view_far = far;
    }
}

f32 view_get_far_scaled(s32 i) {
    return g_view_far * g_view_far_scales[i];
}

void view_set_aspect(f32 aspect) {
    g_view_aspect = aspect;
}

f32 view_get_aspect(void) {
    return g_view_aspect;
}

// Not matched yet: these build and load matrices into the display list. The
// attempts are in nonmatching/view.c.
INCLUDE_ASM("asm/nonmatchings/view", view_build_matrices);

INCLUDE_ASM("asm/nonmatchings/view", view_load_matrices);

INCLUDE_ASM("asm/nonmatchings/view", mtx_load);

INCLUDE_ASM("asm/nonmatchings/view", mtx_load_quat);

INCLUDE_ASM("asm/nonmatchings/view", mtx_mul);

INCLUDE_ASM("asm/nonmatchings/view", func_80016DE8);

INCLUDE_ASM("asm/nonmatchings/view", func_80016EA4);

// One full-screen view with camera 0 looking from eye to at. near is unused.
void view_init(Vec3f *eye, Vec3f *at, Vec3f *up, f32 aspect, f32 near, f32 far, f32 fov) {
    view_set_layout(0);
    func_80015CFC(0, 0, 0);
    func_80016374(0);
    view_set_fov(fov);
    view_set_far(far);
    view_set_aspect(aspect);
    view_camera_set(eye, at, up, 0);
    view_basis_from_camera(0);
    view_build_matrices();
}
