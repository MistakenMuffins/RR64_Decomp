// libmus's own start of the synthesizer: as n_alInit and n_alSynNew, but with one effect big enough for any of
// the types in D_800A8184, so that songs can change the type while they play.
#include "n_audio.h"

// The effect's memory. All sections share the low-pass filter and the resampler.
typedef struct FxMemory {
    ALDelay *delay;
    s16 *base;
    ALResampler *rs;
    s16 *rs_state;
    ALLowPass *lp;
    s16 *lp_state;
} FxMemory;

extern s32 D_800A7FF8[];            // the big room's parameters
extern s32 D_800A8180;              // number of effect types
extern s32 *D_800A8184[];           // their parameters, then NULL
extern ALSynth *D_800DF750;
extern FxMemory D_800DF760;

void func_80083658(ALSynConfig *c);
ALFx *func_800838C8(s16 bus, ALSynConfig *c, ALHeap *hp);
void func_80083918(ALFx **fx_ar, ALSynConfig *c, ALHeap *hp);
void func_80083A60(s32 *param);
void func_80083D40(ALSynConfig *c);
s32 func_80083D58(void);
s32 func_80083D9C(void);

void func_800835F0(ALGlobals *g, ALSynConfig *c) {
    if (n_alGlobals == NULL) {
        n_alGlobals = g;
        if (n_syn == NULL) {
            func_80083D40(c);
            n_syn = D_800DF750 = &n_alGlobals->drvr;
            func_80083658(c);
        }
    }
}

// n_alSynNew with the effect made by func_800838C8.
void func_80083658(ALSynConfig *c) {
    s32 i;
    PVoice *pv;
    PVoice *pvoices;
    ALHeap *hp = c->heap;
    ALParam *params;
    ALParam *param_ptr;

    n_syn->head = NULL;
    n_syn->num_pvoices = c->max_pvoices;
    n_syn->cur_samples = 0;
    n_syn->param_samples = 0;
    n_syn->output_rate = c->output_rate;
    n_syn->max_out_samples = FIXED_SAMPLE;
    n_syn->dma = c->dma_proc;
    n_syn->sv_dram_out = 0;
    n_syn->sv_first = 1;

    n_syn->aux_bus = alHeapAlloc(hp, 1, sizeof(ALAuxBus));
    n_syn->aux_bus->source_count = 0;
    n_syn->aux_bus->max_sources = c->max_pvoices;
    n_syn->aux_bus->sources = alHeapAlloc(hp, c->max_pvoices, sizeof(PVoice *));
    n_syn->main_bus = alHeapAlloc(hp, 1, sizeof(ALMainBus));
    if (c->fx_type != AL_FX_NONE) {
        n_syn->aux_bus->fx = func_800838C8(0, c, hp);
        n_syn->main_bus->filter.handler = n_alFxPull;
    } else {
        n_syn->main_bus->filter.handler = n_alAuxBusPull;
    }

    n_syn->free_list.next = NULL;
    n_syn->free_list.prev = NULL;
    n_syn->lame_list.next = NULL;
    n_syn->lame_list.prev = NULL;
    n_syn->alloc_list.next = NULL;
    n_syn->alloc_list.prev = NULL;
    pvoices = alHeapAlloc(hp, c->max_pvoices, sizeof(PVoice));
    for (i = 0; i < c->max_pvoices; i++) {
        pv = &pvoices[i];
        alLink(&pv->node, &n_syn->free_list);
        pv->vvoice = NULL;
        alN_PVoiceNew(pv, n_syn->dma, hp);
        n_syn->aux_bus->sources[n_syn->aux_bus->source_count++] = pv;
    }

    params = alHeapAlloc(hp, c->max_updates, sizeof(ALParam));
    n_syn->param_list = NULL;
    for (i = 0; i < c->max_updates; i++) {
        param_ptr = &params[i];
        param_ptr->next = n_syn->param_list;
        n_syn->param_list = param_ptr;
    }
    n_syn->heap = hp;
}

ALFx *func_800838C8(s16 bus, ALSynConfig *c, ALHeap *hp) {
    func_80083918(&n_syn->aux_bus->fx_array[bus], c, hp);
    return n_syn->aux_bus->fx_array[bus];
}

// Memory for the effect: as many sections, and as long a delay line, as the biggest type has.
void func_80083918(ALFx **fx_ar, ALSynConfig *c, ALHeap *hp) {
    ALFx *r;

    *fx_ar = r = alHeapAlloc(hp, 1, sizeof(ALFx));
    r->param_hdl = alFxParamHdl;
    D_800DF760.delay = alHeapAlloc(hp, func_80083D58(), sizeof(ALDelay));
    D_800DF760.base = alHeapAlloc(hp, func_80083D9C(), sizeof(s16));
    D_800DF760.rs = alHeapAlloc(hp, 1, sizeof(ALResampler));
    D_800DF760.rs_state = alHeapAlloc(hp, 1, sizeof(ADPCMState));
    D_800DF760.lp = alHeapAlloc(hp, 1, sizeof(ALLowPass));
    D_800DF760.lp_state = alHeapAlloc(hp, 1, 8);
    func_80083A60(c->params);
}

// Sets the effect up from a type's parameters (see n_alFxNew).
void func_80083A60(s32 *param) {
    u16 i;
    u16 j;
    ALFx *r = D_800DF750->aux_bus->fx_array[0];
    ALDelay *d;

    j = 0;
    r->section_count = param[j++];
    r->length = param[j++];
    r->delay = D_800DF760.delay;
    r->base = D_800DF760.base;
    r->input = r->base;
    for (i = 0; i < r->length; i++) {
        r->base[i] = 0;
    }
    for (i = 0; i < r->section_count; i++) {
        d = &r->delay[i];
        d->input = param[j++];
        d->output = param[j++];
        d->fbcoef = param[j++];
        d->ffcoef = param[j++];
        d->gain = param[j++];
        if (param[j]) {
            d->rsinc = (((f32)param[j++] / 1000) * 2.0) / D_800DF750->output_rate;
            d->rsgain = ((f32)param[j++] / 173123.404906676) * (d->output - d->input);
            d->rsval = 1.0f;
            d->rsdelta = 0;
            d->rs = D_800DF760.rs;
            d->rs->state = D_800DF760.rs_state;
            d->rs->delta = 0.0f;
            d->rs->first = 1;
        } else {
            d->rs = NULL;
            j++;
            j++;
        }
        if (param[j]) {
            d->lp = D_800DF760.lp;
            d->lp->fstate = D_800DF760.lp_state;
            d->lp->fc = param[j++];
            init_lpfilter(d->lp);
        } else {
            d->lp = NULL;
            j++;
        }
    }
}

void func_80083D40(ALSynConfig *c) {
    c->fx_type = AL_FX_CUSTOM;
    c->params = D_800A7FF8;
}

// The most sections a type has.
s32 func_80083D58(void) {
    s32 i;
    s32 max = 0;

    for (i = 0; D_800A8184[i] != NULL; i++) {
        if (max < D_800A8184[i][0]) {
            max = D_800A8184[i][0];
        }
    }
    return max;
}

// The longest delay line.
s32 func_80083D9C(void) {
    s32 i;
    s32 max = 0;

    for (i = 0; D_800A8184[i] != NULL; i++) {
        if (max < D_800A8184[i][1]) {
            max = D_800A8184[i][1];
        }
    }
    return max;
}

// Changes the effect type; 0 if there is such a type.
s32 func_80083DE0(s32 fx_type) {
    if (fx_type >= D_800A8180) {
        return 1;
    }
    func_80083A60(D_800A8184[fx_type]);
    alFxParam(D_800DF750->aux_bus->fx, AL_FILTER_SET_SOURCE, D_800DF750->aux_bus);
    return 0;
}
