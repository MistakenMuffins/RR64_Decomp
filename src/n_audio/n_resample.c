// n_audio's resampler: has the RSP play a voice's decoded sample at its pitch.
#include "n_audio.h"

Acmd *n_alResamplePull(PVoice *filter, s16 *outp, Acmd *cmd) {
    PVoice *f = filter;
    Acmd *ptr = cmd;
    s16 inp;
    s32 in_count;
    s32 incr;
    f32 fin_count;

    inp = DMEM_DECODED;
    if (f->rs_upitch) {
        ptr = n_alAdpcmPull(f, &inp, FIXED_SAMPLE, ptr);
        aDMEMMove(ptr++, inp, *outp, FIXED_SAMPLE << 1);
    } else {
        if (f->rs_ratio > MAX_RATIO) {
            f->rs_ratio = MAX_RATIO;
        }
        f->rs_ratio = (s32)(f->rs_ratio * UNITY_PITCH);
        f->rs_ratio = f->rs_ratio / UNITY_PITCH;
        fin_count = f->rs_delta + f->rs_ratio * (f32)FIXED_SAMPLE;
        in_count = (s32)fin_count;
        f->rs_delta = fin_count - (f32)in_count;
        ptr = n_alAdpcmPull(f, &inp, in_count, ptr);
        incr = (s32)(f->rs_ratio * UNITY_PITCH);
        aResample(ptr++, osVirtualToPhysical(f->rs_state), f->rs_first, incr, inp, 0);
        f->rs_first = 0;
    }
    return ptr;
}

s32 n_alResampleParam(PVoice *filter, s32 id, void *param) {
    n_alLoadParam(filter, id, param);
    return 0;
}
