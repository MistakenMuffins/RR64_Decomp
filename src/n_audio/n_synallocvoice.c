#include "n_audio.h"

// n_alSynAllocVoice: gives a voice a physical one; 0 if there is none left to take.
s32 func_80086CC0(ALVoice *voice, ALVoiceConfig *vc) {
    PVoice *pvoice = NULL;
    ALParam *update;
    s32 stolen;

    voice->priority = vc->priority;
    voice->unity_pitch = vc->unity_pitch;
    voice->table = NULL;
    voice->fx_bus = vc->fx_bus;
    voice->state = 0;
    voice->pvoice = NULL;
    stolen = _allocatePVoice(&pvoice, vc->priority);
    if (pvoice != NULL) {
        if (stolen) {
            // Fade the old sound out and give this one an offset, so that it starts after that
            pvoice->offset = 552;
            pvoice->vvoice->pvoice = NULL;
            pvoice->vvoice = voice;
            voice->pvoice = pvoice;
            update = __n_allocParam();
            update->delta = n_syn->param_samples;
            update->type = AL_FILTER_SET_VOLUME;
            update->data.i = 0;
            update->more_data.i = 368;
            n_alEnvmixerParam(voice->pvoice, AL_FILTER_ADD_UPDATE, update);
            update = __n_allocParam();
            if (update != NULL) {
                update->delta = n_syn->param_samples + pvoice->offset;
                update->type = AL_FILTER_STOP_VOICE;
                update->next = NULL;
                n_alEnvmixerParam(voice->pvoice, AL_FILTER_ADD_UPDATE, update);
            }
        } else {
            pvoice->offset = 0;
            pvoice->vvoice = voice;
            voice->pvoice = pvoice;
        }
    }
    return pvoice != NULL;
}

// A free physical voice, or the least important busy one not above priority (then 1 is returned).
s32 _allocatePVoice(PVoice **pvoice, s16 priority) {
    ALLink *dl;
    PVoice *pv;
    s32 stolen = 0;

    if ((dl = n_syn->lame_list.next) != NULL) {
        *pvoice = (PVoice *)dl;
        alUnlink(dl);
        alLink(dl, &n_syn->alloc_list);
    } else if ((dl = n_syn->free_list.next) != NULL) {
        *pvoice = (PVoice *)dl;
        alUnlink(dl);
        alLink(dl, &n_syn->alloc_list);
    } else {
        for (dl = n_syn->alloc_list.next; dl != NULL; dl = dl->next) {
            pv = (PVoice *)dl;
            if (pv->vvoice->priority <= priority && pv->offset == 0) {
                *pvoice = pv;
                priority = pv->vvoice->priority;
                stolen = 1;
            }
        }
    }
    return stolen;
}
