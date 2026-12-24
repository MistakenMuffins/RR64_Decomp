#include "n_audio.h"

// n_alSynSetFXMix: how much of the voice goes to the effect bus, 0 to 127.
void func_80086EB0(ALVoice *voice, u8 mix) {
    ALParam *update;

    if (voice->pvoice != NULL) {
        update = __n_allocParam();
        if (update == NULL) {
            return;
        }
        update->delta = n_syn->param_samples + voice->pvoice->offset;
        update->type = AL_FILTER_SET_FXAMT;
        if (mix > 127) {
            mix = 127;
        }
        update->data.i = mix;
        update->next = NULL;
        n_alEnvmixerParam(voice->pvoice, AL_FILTER_ADD_UPDATE, update);
    }
}
