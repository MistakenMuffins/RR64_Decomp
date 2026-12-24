#include "n_audio.h"

// n_alSynStopVoice
void func_800871B0(ALVoice *voice) {
    ALParam *update;

    if (voice->pvoice != NULL) {
        update = __n_allocParam();
        if (update == NULL) {
            return;
        }
        update->delta = n_syn->param_samples + voice->pvoice->offset;
        update->type = AL_FILTER_STOP_VOICE;
        update->next = NULL;
        n_alEnvmixerParam(voice->pvoice, AL_FILTER_ADD_UPDATE, update);
    }
}
