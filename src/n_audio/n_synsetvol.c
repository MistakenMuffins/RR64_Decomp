#include "n_audio.h"

// n_alSynSetVol: moves the voice to a volume in time microseconds.
void func_80087070(ALVoice *voice, s16 volume, s32 time) {
    ALParam *update;

    if (voice->pvoice != NULL) {
        update = __n_allocParam();
        if (update == NULL) {
            return;
        }
        update->delta = n_syn->param_samples + voice->pvoice->offset;
        update->type = AL_FILTER_SET_VOLUME;
        update->data.i = volume;
        update->more_data.i = _n_timeToSamples(time);
        update->next = NULL;
        n_alEnvmixerParam(voice->pvoice, AL_FILTER_ADD_UPDATE, update);
    }
}
