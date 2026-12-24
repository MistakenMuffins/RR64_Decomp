// n_audio's last step: interleaves left and right and writes the block to memory.
#include "n_audio.h"

Acmd *n_alSavePull(s32 sample_offset, Acmd *cmd) {
    Acmd *ptr = cmd;

    ptr = n_alMainBusPull(sample_offset, ptr);
    aInterleave(ptr++);
    aSaveBuffer(ptr++, FIXED_SAMPLE << 2, DMEM_IN, n_syn->sv_dram_out);
    return ptr;
}
