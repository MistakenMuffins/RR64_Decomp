// n_audio's effects: delay lines with feedback, low-pass filters and chorus, on the effect bus.
#include "n_audio.h"

Acmd *_n_loadOutputBuffer(ALFx *r, ALDelay *d, s32 buff, Acmd *cmd);
Acmd *_n_loadBuffer(ALFx *r, s16 *curr_ptr, s32 buff, s32 count, Acmd *cmd);
Acmd *_n_saveBuffer(ALFx *r, s16 *curr_ptr, s32 buff, Acmd *cmd);
Acmd *_n_filterBuffer(ALLowPass *lp, s32 buff, Acmd *cmd);

#define SWAP(a, b) { s16 t = b; b = a; a = t; }

Acmd *n_alFxPull(s32 sample_offset, Acmd *cmd) {
    Acmd *ptr = cmd;
    ALFx *r = n_syn->aux_bus->fx;
    s16 i;
    s16 buff1 = DMEM_IN;
    s16 buff2 = DMEM_DECODED;
    s16 out_r = DMEM_AUX_R;
    s16 *in_ptr;
    s16 *out_ptr;
    s16 *prev_out_ptr = NULL;
    ALDelay *d;

    ptr = n_alAuxBusPull(sample_offset, ptr);
    aMix(ptr++, 0, 0xDA83, DMEM_AUX_L, DMEM_AUX_L);
    aMix(ptr++, 0, 0x5A82, DMEM_AUX_R, DMEM_AUX_L);
    ptr = _n_saveBuffer(r, r->input, DMEM_AUX_L, ptr);
    aClearBuffer(ptr++, DMEM_AUX_R, FIXED_SAMPLE << 1);
    for (i = 0; i < r->section_count; i++) {
        d = &r->delay[i];
        in_ptr = &r->input[-d->input];
        out_ptr = &r->input[-d->output];
        if (in_ptr == prev_out_ptr) {
            SWAP(buff1, buff2);
        } else {
            ptr = _n_loadBuffer(r, in_ptr, buff1, FIXED_SAMPLE, ptr);
        }
        ptr = _n_loadOutputBuffer(r, d, buff2, ptr);
        if (d->ffcoef) {
            aMix(ptr++, 0, (u16)d->ffcoef, buff1, buff2);
            if (d->rs == NULL && d->lp == NULL) {
                ptr = _n_saveBuffer(r, out_ptr, buff2, ptr);
            }
        }
        if (d->fbcoef) {
            aMix(ptr++, 0, (u16)d->fbcoef, buff2, buff1);
            ptr = _n_saveBuffer(r, in_ptr, buff1, ptr);
        }
        if (d->lp != NULL) {
            ptr = _n_filterBuffer(d->lp, buff2, ptr);
        }
        if (d->rs == NULL) {
            ptr = _n_saveBuffer(r, out_ptr, buff2, ptr);
        }
        if (d->gain) {
            aMix(ptr++, 0, (u16)d->gain, buff2, out_r);
        }
        prev_out_ptr = &r->input[d->output];
    }
    r->input += FIXED_SAMPLE;
    if (r->input > &r->base[r->length]) {
        r->input -= r->length;
    }
    aDMEMMove(ptr++, out_r, DMEM_AUX_L, FIXED_SAMPLE << 1);
    return ptr;
}

// ids 2 and up: section * 8 + parameter.
s32 n_alFxParamHdl(ALFx *filter, s32 id, void *param) {
    ALFx *f = filter;
    s32 p = (id - 2) % 8;
    s32 s = (id - 2) / 8;
    s32 val = *(s32 *)param;

    switch (p) {
        case 0:
            f->delay[s].input = (u32)val & 0xFFFFFFF8;
            break;
        case 1:
            f->delay[s].output = (u32)val & 0xFFFFFFF8;
            break;
        case 3:
            f->delay[s].ffcoef = val;
            break;
        case 2:
            f->delay[s].fbcoef = val;
            break;
        case 4:
            f->delay[s].gain = val;
            break;
        case 5:
            f->delay[s].rsinc = (((f32)val / 1000) * 2.0) / n_syn->output_rate;
            break;
        case 6:
            f->delay[s].rsgain = ((f32)val / 173123.404906676) * (f->delay[s].output - f->delay[s].input);
            break;
        case 7:
            if (f->delay[s].lp != NULL) {
                f->delay[s].lp->fc = val;
                init_lpfilter(f->delay[s].lp);
            }
            break;
    }
    return 0;
}

Acmd *_n_loadOutputBuffer(ALFx *r, ALDelay *d, s32 buff, Acmd *cmd) {
    Acmd *ptr = cmd;
    s32 ratio;
    s32 count;
    s32 rbuff = DMEM_TEMP;
    s16 *out_ptr;
    f32 fincount;
    f32 fratio;
    f32 delta;
    s32 page;
    s32 ramalign = 0;
    s32 length;
    s32 incount = FIXED_SAMPLE;

    if (d->rs != NULL) {
        length = d->output - d->input;
        delta = _doModFunc(d, incount);
        delta /= length;
        delta = (s32)(delta * UNITY_PITCH);
        delta = delta / UNITY_PITCH;
        fratio = 1.0 - delta;
        fincount = d->rs->delta + fratio * (f32)incount;
        count = (s32)fincount;
        d->rs->delta = fincount - (f32)count;
        out_ptr = &r->input[-(d->output - d->rsdelta)];
        ramalign = ((s32)out_ptr & 7) >> 1;
        ptr = _n_loadBuffer(r, out_ptr - ramalign, rbuff, count + ramalign, ptr);
        page = buff >> 8;
        ratio = (s32)(fratio * UNITY_PITCH);
        aResample(ptr++, osVirtualToPhysical(d->rs->state), d->rs->first, ratio, rbuff + (ramalign << 1), page);
        d->rs->first = 0;
        d->rsdelta += count - incount;
    } else {
        out_ptr = &r->input[-d->output];
        ptr = _n_loadBuffer(r, out_ptr, buff, FIXED_SAMPLE, ptr);
    }
    return ptr;
}

// The delay line is a ring: what wraps around takes two transfers.
Acmd *_n_loadBuffer(ALFx *r, s16 *curr_ptr, s32 buff, s32 count, Acmd *cmd) {
    Acmd *ptr = cmd;
    s32 after_end;
    s32 before_end;
    s16 *updated_ptr;
    s16 *delay_end;

    delay_end = &r->base[r->length];
    if (curr_ptr < r->base) {
        curr_ptr += r->length;
    }
    updated_ptr = curr_ptr + count;
    if (updated_ptr > delay_end) {
        after_end = updated_ptr - delay_end;
        before_end = delay_end - curr_ptr;
        aLoadBuffer(ptr++, before_end << 1, buff, osVirtualToPhysical(curr_ptr));
        aLoadBuffer(ptr++, after_end << 1, buff + (before_end << 1), osVirtualToPhysical(r->base));
    } else {
        aLoadBuffer(ptr++, count << 1, buff, osVirtualToPhysical(curr_ptr));
    }
    return ptr;
}

Acmd *_n_saveBuffer(ALFx *r, s16 *curr_ptr, s32 buff, Acmd *cmd) {
    Acmd *ptr = cmd;
    s32 after_end;
    s32 before_end;
    s16 *updated_ptr;
    s16 *delay_end;

    delay_end = &r->base[r->length];
    if (curr_ptr < r->base) {
        curr_ptr += r->length;
    }
    updated_ptr = curr_ptr + FIXED_SAMPLE;
    if (updated_ptr > delay_end) {
        after_end = updated_ptr - delay_end;
        before_end = delay_end - curr_ptr;
        aSaveBuffer(ptr++, before_end << 1, buff, osVirtualToPhysical(curr_ptr));
        aSaveBuffer(ptr++, after_end << 1, buff + (before_end << 1), osVirtualToPhysical(r->base));
    } else {
        aSaveBuffer(ptr++, FIXED_SAMPLE << 1, buff, osVirtualToPhysical(curr_ptr));
    }
    return ptr;
}

Acmd *_n_filterBuffer(ALLowPass *lp, s32 buff, Acmd *cmd) {
    Acmd *ptr = cmd;
    s32 page = buff >> 8;

    aLoadADPCM(ptr++, 32, osVirtualToPhysical(lp->fcvec.fccoef));
    aPoleFilter(ptr++, lp->first, lp->fgain, page, osVirtualToPhysical(lp->fstate));
    lp->first = 0;
    return ptr;
}
