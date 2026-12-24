#include "n_audio.h"

// n_alSynSetPan
void func_80086F50(ALVoice *voice, u8 pan) {
    ALParam *update;

    if (voice->pvoice != NULL) {
        update = __n_allocParam();
        if (update == NULL) {
            return;
        }
        update->delta = n_syn->param_samples + voice->pvoice->offset;
        update->type = AL_FILTER_SET_PAN;
        update->data.i = pan;
        update->next = NULL;
        n_alEnvmixerParam(voice->pvoice, AL_FILTER_ADD_UPDATE, update);
    }
}
