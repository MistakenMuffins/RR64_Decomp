// view.c's unmatched attempt. RR_viewBuildMatrices (0x800167BC): 87 of 151 differ, the ROM hoists buf * 64, buf * 2,
// the constant 1 and 32767.0f out of the loop. Exact with an older egcs, see "older egcs" in nonmatching/util.c.
// Paste into src/view.c with these:
extern u32 g_frame_count;
extern f32 D_8009DBD8[];
extern u16 D_800B6DD8;
extern u16 D_800B6DDA;
void guPerspective(Mtx *m, u16 *norm, f32 fov, f32 aspect, f32 near, f32 far, f32 scale);
void guLookAt(Mtx *m, f32, f32, f32, f32, f32, f32, f32, f32, f32);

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
