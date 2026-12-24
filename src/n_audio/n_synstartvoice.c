#include "n_audio.h"

// n_alSynStartVoice
void func_80087120(ALVoice *voice, ALWaveTable *table) {
    ALStartParam *update;

    if (voice->pvoice != NULL) {
        update = (ALStartParam *)__n_allocParam();
        if (update == NULL) {
            return;
        }
        update->delta = n_syn->param_samples + voice->pvoice->offset;
        update->type = AL_FILTER_START_VOICE;
        update->wave = table;
        update->next = NULL;
        update->unity = voice->unity_pitch;
        n_alEnvmixerParam(voice->pvoice, AL_FILTER_ADD_UPDATE, update);
    }
}
