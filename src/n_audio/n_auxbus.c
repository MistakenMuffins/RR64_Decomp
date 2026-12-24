// n_audio's effect bus: clears both buses and mixes every voice into them.
#include "n_audio.h"

Acmd *n_alAuxBusPull(s32 sample_offset, Acmd *cmd) {
    Acmd *ptr = cmd;
    ALAuxBus *m = n_syn->aux_bus;
    PVoice **sources = m->sources;
    s32 i;

    aClearBuffer(ptr++, DMEM_AUX_L, FIXED_SAMPLE << 2);
    for (i = 0; i < m->source_count; i++) {
        ptr = n_alEnvmixerPull(sources[i], sample_offset, ptr);
    }
    return ptr;
}
