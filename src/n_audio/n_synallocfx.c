#include "n_audio.h"

ALFx *n_alSynAllocFX(s16 bus, ALSynConfig *c, ALHeap *hp) {
    n_alFxNew(&n_syn->aux_bus->fx_array[bus], c, hp);
    return n_syn->aux_bus->fx_array[bus];
}
