// UPDATE 2026-12-23: tools/egcs_cc.sh now uses -fstructure-noalias, which fixes the load-ordering
// limitation described below. RR_mtxLoad, RR_mtxLoadQuat and RR_mtxMul match and are in src/; counts for the rest are out of date.
// view.c functions that don't match yet; the build uses their assembly.
// They share one problem: the ROM moves loads of globals above stores into
// the display list (and reorders the stores) in ways these versions don't.
//
// RR_viewBuildMatrices (0x800167BC): ~120 of 151 off. The ROM hoists buf*64,
//   buf*2, the constant 1 and 32767.0f out of the loop; egcs won't.
// RR_viewLoadMatrices (0x80016A18): 63 of 91 off. The ROM saves $s0 and never uses it.
// RR_mtxLoad (0x80016B84): 22 of 53 off. RR_mtxLoadQuat (0x80016C58): 6 of 48 off.
// RR_mtxMul (0x80016D18): 18 of 52 off.
// Paste into src/view.c (with its types and externs) to try them.

void RR_viewBuildMatrices(void) {
    s32 buf;
    s32 i;
    f32 far;
    f32 near;
    f32 max = 32767.0f;
    buf = g_frame_count & 1;
    for (i = 0; i < 3; i++) {
        if (g_view_bases[g_view_current][i].enabled) {
            far = g_view_far * g_view_far_scales[i];
            near = g_view_near * g_view_far_scales[i];
            if (far > max) {
                far = max;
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

#define gSPPerspNormalize(pkt, s) { Gfx *_g = (Gfx *)(pkt); _g->w0 = 0xDB0E0000; _g->w1 = (s); }
#define gSPMatrix(pkt, m, p) { Gfx *_g = (Gfx *)(pkt); _g->w0 = 0xDA380000 | (p); _g->w1 = (u32)(m) + 0x80000000; }

// Loads basis i's matrices (this frame's buffer) into the display list.
void RR_viewLoadMatrices(s32 i) {
    Gfx *gfx = g_gfx_head;

    if (i != D_8009DBEC) {
        D_8009DBEC = i;
        gSPPerspNormalize(gfx++, (u32)(D_800B73E8[g_view_current][i][D_8009DBD4] * D_8009DBE4));
        gSPMatrix(gfx++, &D_800B6568[g_view_current][i][D_8009DBD4], 7);
        gSPMatrix(gfx++, &D_800B6DE8[g_view_current][i][D_8009DBD4], 5);
        g_gfx_head = gfx;
        if (D_8009DBE8 < D_800B0810) {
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
