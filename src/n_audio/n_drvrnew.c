// n_audio's constructors: an effect's delay lines (from a table of parameters) and a voice.
#include "n_audio.h"

// The library's effects, each: sections, length, then 8 values a section (input, output, fbcoef, ffcoef, gain,
// chorus rate, chorus depth, low-pass filter).
extern s32 D_800A81D0[];    // small room
extern s32 D_800A8238[];    // big room
extern s32 D_800A82C0[];    // echo
extern s32 D_800A82E8[];    // chorus
extern s32 D_800A8310[];    // flange
extern s32 D_800A8338[];    // none

void n_alFxNew(ALFx **fx_ar, ALSynConfig *c, ALHeap *hp) {
    u16 i;
    u16 j;
    u16 k;
    s32 *param = NULL;
    ALFx *r;
    ALDelay *d;

    *fx_ar = r = alHeapAlloc(hp, 1, sizeof(ALFx));
    switch (c->fx_type) {
        case AL_FX_SMALLROOM:
            param = D_800A81D0;
            break;
        case AL_FX_BIGROOM:
            param = D_800A8238;
            break;
        case AL_FX_ECHO:
            param = D_800A82C0;
            break;
        case AL_FX_CHORUS:
            param = D_800A82E8;
            break;
        case AL_FX_FLANGE:
            param = D_800A8310;
            break;
        case AL_FX_CUSTOM:
            param = c->params;
            break;
        default:
            param = D_800A8338;
            break;
    }
    j = 0;
    r->section_count = param[j++];
    r->length = param[j++];
    r->delay = alHeapAlloc(hp, r->section_count, sizeof(ALDelay));
    r->base = alHeapAlloc(hp, r->length, sizeof(s16));
    r->input = r->base;
    for (k = 0; k < r->length; k++) {
        r->base[k] = 0;
    }
    for (i = 0; i < r->section_count; i++) {
        d = &r->delay[i];
        d->input = param[j++];
        d->output = param[j++];
        d->fbcoef = param[j++];
        d->ffcoef = param[j++];
        d->gain = param[j++];
        if (param[j]) {
            d->rsinc = (((f32)param[j++] / 1000) * 2.0) / c->output_rate;
            d->rsgain = ((f32)param[j++] / 173123.404906676) * (d->output - d->input);
            d->rsval = 1.0f;
            d->rsdelta = 0;
            d->rs = alHeapAlloc(hp, 1, sizeof(ALResampler));
            d->rs->state = alHeapAlloc(hp, 1, sizeof(ADPCMState));
            d->rs->delta = 0.0f;
            d->rs->first = 1;
        } else {
            d->rs = NULL;
            j++;
            j++;
        }
        if (param[j]) {
            d->lp = alHeapAlloc(hp, 1, sizeof(ALLowPass));
            d->lp->fstate = alHeapAlloc(hp, 1, 8);
            d->lp->fc = param[j++];
            init_lpfilter(d->lp);
        } else {
            d->lp = NULL;
            j++;
        }
    }
}

void alN_PVoiceNew(PVoice *pv, ALDMANew dma_new, ALHeap *hp) {
    // Decoder
    pv->dc_state = alHeapAlloc(hp, 1, sizeof(ADPCMState));
    pv->dc_lstate = alHeapAlloc(hp, 1, sizeof(ADPCMState));
    pv->dc_dma = dma_new(&pv->dc_dma_state);
    pv->dc_last_sample = 0;
    pv->dc_first = 1;
    pv->dc_mem_in = 0;
    // Resampler
    pv->rs_state = alHeapAlloc(hp, 1, sizeof(ADPCMState));
    pv->rs_delta = 0.0f;
    pv->rs_first = 1;
    pv->rs_upitch = 0;
    pv->rs_ratio = 1.0f;
    // Envelope mixer
    pv->em_state = alHeapAlloc(hp, 1, 0x50);
    pv->em_first = 1;
    pv->em_motion = 0;
    pv->em_volume = 1;
    pv->em_ltgt = 1;
    pv->em_rtgt = 1;
    pv->em_cvol_l = 1;
    pv->em_cvol_r = 1;
    pv->em_dry_amt = 0;
    pv->em_wet_amt = 0;
    pv->em_lrat_m = 1;
    pv->em_lrat_l = 0;
    pv->em_lrat_m = 1;
    pv->em_lrat_l = 0;
    pv->em_delta = 0;
    pv->em_seg_end = 0;
    pv->em_pan = 0;
    pv->em_ctrl_list = NULL;
    pv->em_ctrl_tail = NULL;
}
