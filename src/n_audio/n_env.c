// n_audio's envelope mixer: carries out a voice's queued changes (ALParam) at their times and has the RSP
// mix it, with volume ramps, into the main and effect buses.
#include "n_audio.h"

extern s16 D_800A8360[EQPOWER_LENGTH];     // eqpower: volume of the left side by pan

static Acmd *_pullSubFrame(PVoice *e, s16 *inp, s16 *outp, s32 out_count, Acmd *cmd);
static s16 _getRate(f64 vol, f64 tgt, s32 count, u16 *ratel);
static s16 _getVol(s16 ivol, s32 samples, s16 ratem, u16 ratel);

Acmd *n_alEnvmixerPull(PVoice *filter, s32 sample_offset, Acmd *cmd) {
    Acmd *ptr = cmd;
    PVoice *e = filter;
    s16 outp = 0;
    s16 inp = 0;
    s32 last_offset;
    s32 this_offset = sample_offset;
    s32 samples;
    s32 out_count = FIXED_SAMPLE;
    ALParam *param;

    while (e->em_ctrl_list != NULL) {
        last_offset = this_offset;
        this_offset = e->em_ctrl_list->delta;
        samples = SAMPLE184(this_offset - last_offset);
        if (samples == 0) {
            this_offset = last_offset;
        }
        if (samples > out_count) {
            break;
        }
        switch (e->em_ctrl_list->type) {
            case AL_FILTER_START_VOICE_ALT: {
                ALStartParamAlt *p = (ALStartParamAlt *)e->em_ctrl_list;

                if (p->unity) {
                    e->rs_upitch = 1;
                }
                n_alLoadParam(e, AL_FILTER_SET_WAVETABLE, p->wave);
                e->em_motion = 1;
                e->em_first = 1;
                e->em_delta = 0;
                e->em_seg_end = SAMPLE184(p->samples);
                e->em_volume = (p->volume * p->volume) >> 15;
                e->em_pan = p->pan;
                e->em_dry_amt = D_800A8360[p->fx_mix];
                e->em_wet_amt = D_800A8360[EQPOWER_LENGTH - p->fx_mix - 1];
                if (p->samples) {
                    e->em_cvol_l = 1;
                    e->em_cvol_r = 1;
                } else {
                    e->em_cvol_l = (e->em_volume * D_800A8360[e->em_pan]) >> 15;
                    e->em_cvol_r = (e->em_volume * D_800A8360[EQPOWER_LENGTH - e->em_pan - 1]) >> 15;
                }
                e->rs_ratio = p->pitch;
                break;
            }
            case AL_FILTER_SET_FXAMT:
            case AL_FILTER_SET_PAN:
            case AL_FILTER_SET_VOLUME:
                ptr = _pullSubFrame(e, &inp, &outp, samples, ptr);
                if (e->em_delta >= e->em_seg_end) {
                    e->em_ltgt = (e->em_volume * D_800A8360[e->em_pan]) >> 15;
                    e->em_rtgt = (e->em_volume * D_800A8360[EQPOWER_LENGTH - e->em_pan - 1]) >> 15;
                    e->em_delta = e->em_seg_end;
                    e->em_cvol_l = e->em_ltgt;
                    e->em_cvol_r = e->em_rtgt;
                } else {
                    e->em_cvol_l = _getVol(e->em_cvol_l, e->em_delta, e->em_lrat_m, e->em_lrat_l);
                    e->em_cvol_r = _getVol(e->em_cvol_r, e->em_delta, e->em_rrat_m, e->em_rrat_l);
                }
                if (e->em_cvol_l == 0) {
                    e->em_cvol_l = 1;
                }
                if (e->em_cvol_r == 0) {
                    e->em_cvol_r = 1;
                }
                if (e->em_ctrl_list->type == AL_FILTER_SET_PAN) {
                    e->em_pan = e->em_ctrl_list->data.i;
                }
                if (e->em_ctrl_list->type == AL_FILTER_SET_VOLUME) {
                    e->em_delta = 0;
                    e->em_volume = (e->em_ctrl_list->data.i * e->em_ctrl_list->data.i) >> 15;
                    e->em_seg_end = SAMPLE184(e->em_ctrl_list->more_data.i);
                }
                if (e->em_ctrl_list->type == AL_FILTER_SET_FXAMT) {
                    e->em_dry_amt = D_800A8360[e->em_ctrl_list->data.i];
                    e->em_wet_amt = D_800A8360[EQPOWER_LENGTH - e->em_ctrl_list->data.i - 1];
                }
                e->em_first = 1;
                break;
            case AL_FILTER_START_VOICE: {
                ALStartParam *p = (ALStartParam *)e->em_ctrl_list;

                if (p->unity) {
                    e->rs_upitch = 1;
                }
                n_alLoadParam(e, AL_FILTER_SET_WAVETABLE, p->wave);
                e->em_motion = 1;
                break;
            }
            case AL_FILTER_STOP_VOICE:
                ptr = _pullSubFrame(e, &inp, &outp, samples, ptr);
                n_alEnvmixerParam(e, AL_FILTER_RESET, NULL);
                break;
            case AL_FILTER_FREE_VOICE: {
                ALFreeParam *p = (ALFreeParam *)e->em_ctrl_list;

                p->pvoice->offset = 0;
                _n_freePVoice(p->pvoice);
                break;
            }
            case AL_FILTER_SET_PITCH:
                ptr = _pullSubFrame(e, &inp, &outp, samples, ptr);
                e->rs_ratio = e->em_ctrl_list->data.f;
                break;
            case AL_FILTER_SET_UNITY_PITCH:
                ptr = _pullSubFrame(e, &inp, &outp, samples, ptr);
                e->rs_upitch = 1;
                break;
            case AL_FILTER_SET_WAVETABLE:
                ptr = _pullSubFrame(e, &inp, &outp, samples, ptr);
                n_alLoadParam(e, AL_FILTER_SET_WAVETABLE, (void *)e->em_ctrl_list->data.i);
                break;
            default:
                ptr = _pullSubFrame(e, &inp, &outp, samples, ptr);
                n_alEnvmixerParam(e, e->em_ctrl_list->type, (void *)e->em_ctrl_list->data.i);
                break;
        }
        outp += samples << 1;
        out_count -= samples;
        param = e->em_ctrl_list;
        e->em_ctrl_list = param->next;
        if (e->em_ctrl_list == NULL) {
            e->em_ctrl_tail = NULL;
        }
        __n_freeParam(param);
    }
    ptr = _pullSubFrame(e, &inp, &outp, out_count, ptr);
    if (e->em_delta > e->em_seg_end) {
        e->em_delta = e->em_seg_end;
    }
    return ptr;
}

s32 n_alEnvmixerParam(PVoice *e, s32 id, void *param) {
    switch (id) {
        case AL_FILTER_ADD_UPDATE:
            if (e->em_ctrl_tail != NULL) {
                e->em_ctrl_tail->next = param;
            } else {
                e->em_ctrl_list = param;
            }
            e->em_ctrl_tail = param;
            break;
        case AL_FILTER_RESET:
            e->em_first = 1;
            e->em_motion = 0;
            e->em_volume = 1;
            e->em_seg_end = 0;
            e->rs_delta = 0.0f;
            e->rs_first = 1;
            e->rs_upitch = 0;
            n_alLoadParam(e, AL_FILTER_RESET, param);
            break;
        case AL_FILTER_START:
            e->em_motion = 1;
            break;
        default:
            n_alLoadParam(e, id, param);
            break;
    }
    return 0;
}

static Acmd *_pullSubFrame(PVoice *filter, s16 *inp, s16 *outp, s32 out_count, Acmd *cmd) {
    Acmd *ptr = cmd;
    PVoice *e = filter;

    if (e->em_motion != 1 || out_count == 0) {
        return ptr;
    }
    ptr = n_alResamplePull(e, inp, ptr);
    if (e->em_first) {
        e->em_first = 0;
        e->em_ltgt = (e->em_volume * D_800A8360[e->em_pan]) >> 15;
        e->em_lrat_m = _getRate(e->em_cvol_l, e->em_ltgt, e->em_seg_end, &e->em_lrat_l);
        e->em_rtgt = (e->em_volume * D_800A8360[EQPOWER_LENGTH - e->em_pan - 1]) >> 15;
        e->em_rrat_m = _getRate(e->em_cvol_r, e->em_rtgt, e->em_seg_end, &e->em_rrat_l);
        aSetVolume(ptr++, A_RATE, e->em_ltgt, e->em_lrat_m, e->em_lrat_l);
        aSetVolume(ptr++, A_VOL | A_LEFT, e->em_cvol_l, e->em_dry_amt, e->em_wet_amt);
        aSetVolume(ptr++, A_VOL, e->em_rtgt, e->em_rrat_m, e->em_rrat_l);
        aEnvMixer(ptr++, A_INIT, e->em_cvol_r, osVirtualToPhysical(e->em_state));
    } else {
        aEnvMixer(ptr++, A_CONTINUE, 0, osVirtualToPhysical(e->em_state));
    }
    *inp += FIXED_SAMPLE << 1;
    e->em_delta += FIXED_SAMPLE;
    return ptr;
}

// How much the volume changes each step of 8 samples to go from vol to tgt in count samples.
static s16 _getRate(f64 vol, f64 tgt, s32 count, u16 *ratel) {
    s16 s;
    f64 invn;
    f64 a;
    f64 f;

    if (count == 0) {
        if (tgt >= vol) {
            *ratel = 0xFFFF;
            return 0x7FFF;
        } else {
            *ratel = 0;
            return 0x8000;
        }
    }
    invn = 1.0 / count;
    if (tgt < 1.0) {
        tgt = 1.0;
    }
    if (vol <= 0) {
        vol = 1.0;
    }
    a = (tgt - vol) * invn * 8.0;
    s = a;
    f = a - s;
    f += 1.0;
    s--;
    s += (s16)f;
    f -= (s16)f;
    *ratel = 65535.0 * f;
    return s;
}

static s16 _getVol(s16 ivol, s32 samples, s16 ratem, u16 ratel) {
    s32 tmpl;
    s32 tmpm;

    samples >>= 3;
    if (samples == 0) {
        return ivol;
    }
    tmpl = ratel * samples;
    tmpm = ratem * samples;
    tmpl >>= 16;
    tmpl += tmpm;
    return ivol + tmpl;
}
