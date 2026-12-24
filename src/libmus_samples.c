// libmus: how many samples to make each frame. Whole blocks don't add up to a frame, so now and then a frame
// is a block shorter or longer, by how much sound is still waiting to be played.
#include "n_audio.h"

extern u32 D_800DF9F0;              // samples in a normal frame
extern u32 D_800DF9F4;              // in a short one
extern u32 D_800DF9F8;              // in a long one
extern u32 D_800DF9FC;              // how many should be waiting
extern s32 D_800A81C0;              // 1: the last frame was a normal one

// Returns the size a buffer needs, in samples.
s32 func_80084700(u32 retrace_count, u32 rate, u32 vsyncs_per_second, u32 percent) {
    u32 extra;

    D_800DF9F0 = ((retrace_count * rate + vsyncs_per_second - 1) / vsyncs_per_second / FIXED_SAMPLE + 1) * FIXED_SAMPLE;
    D_800DF9F4 = D_800DF9F0 - FIXED_SAMPLE;
    D_800DF9F8 = D_800DF9F0 + FIXED_SAMPLE;
    D_800DF9FC = D_800DF9F0 * percent / 100;
    extra = D_800DF9FC + FIXED_SAMPLE;
    return D_800DF9F0 + extra;
}

s32 func_800847A4(u32 samples) {
    if (samples > D_800DF9FC + FIXED_SAMPLE) {
        if (D_800A81C0) {
            D_800A81C0 = 0;
            return D_800DF9F4;
        }
    } else if (samples < D_800DF9FC) {
        if (D_800A81C0) {
            D_800A81C0 = 0;
            return D_800DF9F8;
        }
    } else {
        D_800A81C0 = 1;
    }
    return D_800DF9F0;
}
