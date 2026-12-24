// n_audio's decoder: has the RSP unpack a voice's ADPCM sample, fetched by DMA, and handles its loop and its end.
#include "n_audio.h"

static Acmd *_decodeChunk(Acmd *ptr, PVoice *f, s32 tsam, s32 nbytes, s16 outp, s16 inp, u32 flags);

Acmd *n_alAdpcmPull(PVoice *filter, s16 *outp, s32 out_count, Acmd *cmd) {
    Acmd *ptr = cmd;
    s16 inp;
    s32 tsam;
    s32 nframes;
    s32 nbytes;
    s32 overflow;
    s32 start_zero;
    s32 op;
    s32 op1;
    s32 nsam;
    s32 nover;
    s32 nleft;
    s32 decoded = 0;
    s32 looped = 0;
    PVoice *f = filter;

    if (out_count == 0) {
        return ptr;
    }
    inp = DMEM_IN;
    aLoadADPCM(ptr++, f->dc_book_size, K0_TO_PHYS(f->dc_table->book->book));
    looped = (out_count + f->dc_sample > f->dc_loop_end) && (f->dc_loop_count != 0);
    if (looped) {
        nsam = f->dc_loop_end - f->dc_sample;
    } else {
        nsam = out_count;
    }
    if (f->dc_last_sample) {
        nleft = ADPCM_SAMPLES - f->dc_last_sample;
    } else {
        nleft = 0;
    }
    tsam = nsam - nleft;
    if (tsam < 0) {
        tsam = 0;
    }
    nframes = (tsam + ADPCM_SAMPLES - 1) >> ADPCM_SHIFT;
    nbytes = nframes * ADPCM_BYTES;
    if (looped) {
        ptr = _decodeChunk(ptr, f, tsam, nbytes, *outp, inp, f->dc_first);
        // Skip what is left over of the last frame, or the first frame's state
        if (f->dc_last_sample) {
            *outp += f->dc_last_sample << 1;
        } else {
            *outp += ADPCM_SAMPLES << 1;
        }
        f->dc_last_sample = f->dc_loop_start & 0xF;
        f->dc_mem_in = (s32)f->dc_table->base + ADPCM_BYTES * ((s32)(f->dc_loop_start >> ADPCM_SHIFT) + 1);
        f->dc_sample = f->dc_loop_start;
        op = *outp;
        while (out_count > nsam) {
            op1 = (op + ((nframes + 1) << (ADPCM_SHIFT + 1)) + 16) & ~0x1F;
            out_count -= nsam;
            op += nsam << 1;
            if (f->dc_loop_count != -1 && f->dc_loop_count != 0) {
                f->dc_loop_count--;
            }
            nsam = out_count < f->dc_loop_end - f->dc_loop_start ? out_count : f->dc_loop_end - f->dc_loop_start;
            tsam = nsam - ADPCM_SAMPLES + f->dc_last_sample;
            if (tsam < 0) {
                tsam = 0;
            }
            nframes = (tsam + ADPCM_SAMPLES - 1) >> ADPCM_SHIFT;
            nbytes = nframes * ADPCM_BYTES;
            ptr = _decodeChunk(ptr, f, tsam, nbytes, op1, inp, f->dc_first | A_LOOP);
            aDMEMMove(ptr++, op1 + (f->dc_last_sample << 1), op, nsam << 1);
        }
        f->dc_last_sample = (out_count + f->dc_last_sample) & 0xF;
        f->dc_sample += out_count;
        f->dc_mem_in += ADPCM_BYTES * nframes;
        return ptr;
    }
    // No loop: clear what lies past the sample's end
    nsam = nframes << ADPCM_SHIFT;
    overflow = f->dc_mem_in + nbytes - ((s32)f->dc_table->base + f->dc_table->len);
    if (overflow < 0) {
        overflow = 0;
    }
    nover = (overflow / ADPCM_BYTES) << ADPCM_SHIFT;
    if (nover > nsam + nleft) {
        nover = nsam + nleft;
    }
    nbytes -= overflow;
    if (nover - (nover & 0xF) < out_count) {
        decoded = 1;
        ptr = _decodeChunk(ptr, f, nsam - nover, nbytes, *outp, inp, f->dc_first);
        if (f->dc_last_sample) {
            *outp += f->dc_last_sample << 1;
        } else {
            *outp += ADPCM_SAMPLES << 1;
        }
        f->dc_last_sample = (out_count + f->dc_last_sample) & 0xF;
        f->dc_sample += out_count;
        f->dc_mem_in += ADPCM_BYTES * nframes;
    } else {
        f->dc_last_sample = 0;
        f->dc_mem_in += ADPCM_BYTES * nframes;
    }
    if (nover) {
        f->dc_last_sample = 0;
        if (decoded) {
            start_zero = (nleft + nsam - nover) << 1;
        } else {
            start_zero = 0;
        }
        aClearBuffer(ptr++, start_zero + *outp, nover << 1);
    }
    return ptr;
}

s32 n_alLoadParam(PVoice *filter, s32 id, void *param) {
    PVoice *f = filter;

    switch (id) {
        case AL_FILTER_SET_WAVETABLE:
            f->dc_table = param;
            f->dc_mem_in = (s32)f->dc_table->base;
            f->dc_sample = 0;
            switch (f->dc_table->type) {
                case 0:
                    // Whole frames only
                    f->dc_table->len = ADPCM_BYTES * (f->dc_table->len / ADPCM_BYTES);
                    f->dc_book_size = 2 * f->dc_table->book->order * f->dc_table->book->npredictors * 8;
                    if (f->dc_table->loop != NULL) {
                        f->dc_loop_start = f->dc_table->loop->start;
                        f->dc_loop_end = f->dc_table->loop->end;
                        f->dc_loop_count = f->dc_table->loop->count;
                        alCopy(&f->dc_table->loop->state, f->dc_lstate, sizeof(ADPCMState));
                    } else {
                        f->dc_loop_start = f->dc_loop_end = f->dc_loop_count = 0;
                    }
                    break;
                case 1:
                    if (f->dc_table->loop != NULL) {
                        f->dc_loop_start = f->dc_table->loop->start;
                        f->dc_loop_end = f->dc_table->loop->end;
                        f->dc_loop_count = f->dc_table->loop->count;
                    } else {
                        f->dc_loop_start = f->dc_loop_end = f->dc_loop_count = 0;
                    }
                    break;
            }
            break;
        case AL_FILTER_RESET:
            f->dc_last_sample = 0;
            f->dc_first = 1;
            f->dc_sample = 0;
            if (f->dc_table != NULL) {
                f->dc_mem_in = (s32)f->dc_table->base;
                if (f->dc_table->type == 0) {
                    if (f->dc_table->loop != NULL) {
                        f->dc_loop_count = f->dc_table->loop->count;
                    }
                } else if (f->dc_table->type == 1) {
                    if (f->dc_table->loop != NULL) {
                        f->dc_loop_count = f->dc_table->loop->count;
                    }
                }
            }
            break;
    }
}

static Acmd *_decodeChunk(Acmd *ptr, PVoice *f, s32 tsam, s32 nbytes, s16 outp, s16 inp, u32 flags) {
    s32 dram_align;
    s32 dram_loc;

    if (nbytes > 0) {
        dram_loc = f->dc_dma(f->dc_mem_in, nbytes, f->dc_dma_state);
        dram_align = dram_loc & 7;
        nbytes += dram_align;
        aLoadBuffer(ptr++, nbytes + 8 - (nbytes & 7), inp, dram_loc - dram_align);
    } else {
        dram_align = 0;
    }
    if (flags & A_LOOP) {
        aSetLoop(ptr++, K0_TO_PHYS(f->dc_lstate));
    }
    aADPCMdec(ptr++, f->dc_state, flags, tsam << 1, dram_align, outp);
    f->dc_first = 0;
    return ptr;
}
