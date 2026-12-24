// n_audio's main bus: adds the effect bus's output to it.
#include "n_audio.h"

Acmd *n_alMainBusPull(s32 sample_offset, Acmd *cmd) {
    Acmd *ptr = cmd;

    aClearBuffer(ptr++, DMEM_MAIN_L, FIXED_SAMPLE << 2);
    ptr = n_syn->main_bus->filter.handler(sample_offset, ptr);
    aMix(ptr++, 0, 0x7FFF, DMEM_AUX_L, DMEM_MAIN_L);
    aMix(ptr++, 0, 0x7FFF, DMEM_AUX_R, DMEM_MAIN_R);
    return ptr;
}
