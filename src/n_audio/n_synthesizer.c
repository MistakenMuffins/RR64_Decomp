// n_audio's synthesizer: its set-up and, every audio frame, the calls to the player and the command list.
#include "n_audio.h"

void n_alSynNew(ALSynConfig *c) {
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
        n_syn->aux_bus->fx = n_alSynAllocFX(0, c, hp);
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

// Runs the player as often as the frame needs it, then builds the commands block by block.
Acmd *n_alAudioFrame(Acmd *cmd_list, s32 *cmd_len, s16 *out_buf, s32 out_len) {
    ALPlayer *client;
    Acmd *cmd_ptr = cmd_list;
    s32 n_out;
    s16 *lout = out_buf;

    if (n_syn->head == NULL) {
        *cmd_len = 0;
        return cmd_ptr;
    }
    for (client = n_syn->head; client->samples_left - n_syn->cur_samples < out_len;) {
        n_syn->param_samples = client->samples_left & ~0xF;
        client->samples_left += _n_timeToSamplesNoRound(client->handler(client));
    }
    n_syn->param_samples &= ~0xF;
    while (out_len > 0) {
        n_out = n_syn->max_out_samples;
        if (n_out > out_len) {
            n_out = out_len;
        }
        n_syn->sv_dram_out = (s32)lout;
        cmd_ptr = n_alSavePull(n_syn->cur_samples, cmd_ptr);
        out_len -= n_out;
        lout += n_out << 1;
        n_syn->cur_samples += n_out;
    }
    *cmd_len = cmd_ptr - cmd_list;
    _n_collectPVoices();
    return cmd_ptr;
}

ALParam *__n_allocParam(void) {
    ALParam *update = NULL;

    if (n_syn->param_list != NULL) {
        update = n_syn->param_list;
        n_syn->param_list = update->next;
        update->next = NULL;
    }
    return update;
}

void __n_freeParam(ALParam *param) {
    param->next = n_syn->param_list;
    n_syn->param_list = param;
}

// Voices that ended during the last frame can be used again.
void _n_collectPVoices(void) {
    ALLink *dl;

    while ((dl = n_syn->lame_list.next) != NULL) {
        alUnlink(dl);
        alLink(dl, &n_syn->free_list);
    }
}

void _n_freePVoice(PVoice *pv) {
    alUnlink(&pv->node);
    alLink(&pv->node, &n_syn->lame_list);
}

s32 _n_timeToSamplesNoRound(s32 micros) {
    f32 tmp = ((f32)micros) * (f32)n_syn->output_rate / 1000000.0 + 0.5;

    return (s32)tmp;
}

s32 _n_timeToSamples(s32 micros) {
    f32 tmp = ((f32)micros) * (f32)n_syn->output_rate / 1000000.0 + 0.5;

    return (s32)tmp & ~0xF;
}
