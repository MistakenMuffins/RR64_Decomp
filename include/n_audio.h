#ifndef N_AUDIO_H
#define N_AUDIO_H

// "n_audio", the audio library of Nintendo's N64 SDK that works in fixed blocks of 184 samples: the synthesizer
// under libmus. The CPU half is here; each frame it writes a list of commands for the RSP microcode at
// D_8007DC90. ALVoice, ALVoiceConfig, ALWaveTable and ALPlayer are in libmus.h.
#include "common.h"
#include "sched.h"
#include "libmus.h"

// ---- Commands for the RSP ----------------------------------------------------------

typedef struct Acmd {
    u32 w0;
    u32 w1;
} Acmd;

#define A_ADPCM 1
#define A_CLEARBUFF 2
#define A_ENVMIXER 3
#define A_LOADBUFF 4
#define A_RESAMPLE 5
#define A_SAVEBUFF 6
#define A_SETVOL 9
#define A_DMEMMOVE 10
#define A_LOADADPCM 11
#define A_MIXER 12
#define A_INTERLEAVE 13
#define A_POLEF 14
#define A_SETLOOP 15

// Flags of the commands above
#define A_INIT 1
#define A_CONTINUE 0
#define A_LOOP 2
#define A_VOL 4
#define A_RATE 0
#define A_LEFT 2
#define A_AUX 4

#define SHIFTL(v, s, w) ((u32)(((u32)(v) & ((1 << (w)) - 1)) << (s)))
#define aCmd(pkt, a, b) { Acmd *_a = (Acmd *)(pkt); _a->w0 = (a); _a->w1 = (b); }

#define aADPCMdec(pkt, s, f, c, a, d) \
    aCmd(pkt, SHIFTL(A_ADPCM, 24, 8) | SHIFTL(s, 0, 24), \
         SHIFTL(f, 28, 4) | SHIFTL(c, 16, 12) | SHIFTL(a, 12, 4) | SHIFTL(d, 0, 12))
#define aClearBuffer(pkt, d, c) aCmd(pkt, SHIFTL(A_CLEARBUFF, 24, 8) | SHIFTL(d, 0, 24), (u32)(c))
#define aEnvMixer(pkt, f, t, s) \
    aCmd(pkt, SHIFTL(A_ENVMIXER, 24, 8) | SHIFTL(f, 16, 8) | SHIFTL(t, 0, 16), (u32)(s))
#define aLoadBuffer(pkt, c, d, s) \
    aCmd(pkt, SHIFTL(A_LOADBUFF, 24, 8) | SHIFTL(c, 12, 12) | SHIFTL(d, 0, 12), (u32)(s))
#define aSaveBuffer(pkt, c, d, s) \
    aCmd(pkt, SHIFTL(A_SAVEBUFF, 24, 8) | SHIFTL(c, 12, 12) | SHIFTL(d, 0, 12), (u32)(s))
#define aResample(pkt, s, f, p, i, o) \
    aCmd(pkt, SHIFTL(A_RESAMPLE, 24, 8) | SHIFTL(s, 0, 24), \
         SHIFTL(f, 30, 2) | SHIFTL(p, 14, 16) | SHIFTL(i, 2, 12) | SHIFTL(o, 0, 2))
#define aSetVolume(pkt, f, v, t, r) \
    aCmd(pkt, SHIFTL(A_SETVOL, 24, 8) | SHIFTL(f, 16, 8) | SHIFTL(v, 0, 16), SHIFTL(t, 16, 16) | SHIFTL(r, 0, 16))
#define aDMEMMove(pkt, i, o, c) \
    aCmd(pkt, SHIFTL(A_DMEMMOVE, 24, 8) | SHIFTL(i, 0, 24), SHIFTL(o, 16, 16) | SHIFTL(c, 0, 16))
#define aLoadADPCM(pkt, c, d) aCmd(pkt, SHIFTL(A_LOADADPCM, 24, 8) | SHIFTL(c, 0, 24), (u32)(d))
#define aMix(pkt, f, g, i, o) \
    aCmd(pkt, SHIFTL(A_MIXER, 24, 8) | SHIFTL(f, 16, 8) | SHIFTL(g, 0, 16), SHIFTL(i, 16, 16) | SHIFTL(o, 0, 16))
#define aPoleFilter(pkt, f, g, t, s) \
    aCmd(pkt, SHIFTL(A_POLEF, 24, 8) | SHIFTL(f, 16, 8) | SHIFTL(g, 0, 16), SHIFTL(t, 24, 8) | SHIFTL(s, 0, 24))
#define aSetLoop(pkt, a) aCmd(pkt, SHIFTL(A_SETLOOP, 24, 8), (u32)(a))
#define aInterleave(pkt) { Acmd *_a = (Acmd *)(pkt); _a->w0 = SHIFTL(A_INTERLEAVE, 24, 8); }

#define K0_TO_PHYS(x) ((u32)(x) & 0x1FFFFFFF)

// ---- Sizes ------------------------------------------------------------------------------

#define FIXED_SAMPLE 184            // samples in a block
#define SAMPLE184(delta) ((((delta) + (FIXED_SAMPLE / 2)) / FIXED_SAMPLE) * FIXED_SAMPLE)
#define ADPCM_SAMPLES 16            // samples in an ADPCM frame
#define ADPCM_SHIFT 4
#define ADPCM_BYTES 9               // bytes in one
#define UNITY_PITCH 32768.0f
#define MAX_RATIO 1.99996
#define EQPOWER_LENGTH 128

// Places in the RSP's data memory
#define DMEM_IN 0                   // decoder input, reverb buffer 0
#define DMEM_DECODED 0x170          // resampler input, reverb buffer 1
#define DMEM_TEMP 0x2E0
#define DMEM_MAIN_L 0x4E0
#define DMEM_MAIN_R 0x650
#define DMEM_AUX_L 0x7C0
#define DMEM_AUX_R 0x930

// ---- Types --------------------------------------------------------------------------------

typedef struct ALLink {
    struct ALLink *next;
    struct ALLink *prev;
} ALLink;

typedef struct ALHeap {
    u8 *base;
    u8 *cur;
    s32 len;
    s32 count;
} ALHeap;

#define alHeapAlloc(hp, elem, size) alHeapDBAlloc(0, 0, (hp), (elem), (size))

typedef s16 ADPCMState[16];

// Where a sample repeats; samples that are not ADPCM have no state.
typedef struct ALADPCMLoop {
    u32 start;
    u32 end;
    u32 count;
    ADPCMState state;
} ALADPCMLoop;

typedef struct ALADPCMBook {
    s32 order;
    s32 npredictors;
    s16 book[1];
} ALADPCMBook;

// ALParam.type and the ids of the filters' set_param functions
enum {
    AL_FILTER_FREE_VOICE,
    AL_FILTER_SET_SOURCE,
    AL_FILTER_ADD_SOURCE,
    AL_FILTER_ADD_UPDATE,
    AL_FILTER_RESET,
    AL_FILTER_SET_WAVETABLE,
    AL_FILTER_SET_DRAM,
    AL_FILTER_SET_PITCH,
    AL_FILTER_SET_UNITY_PITCH,
    AL_FILTER_START,
    AL_FILTER_SET_STATE,
    AL_FILTER_SET_VOLUME,
    AL_FILTER_SET_PAN,
    AL_FILTER_START_VOICE_ALT,
    AL_FILTER_START_VOICE,
    AL_FILTER_STOP_VOICE,
    AL_FILTER_SET_FXAMT
};

typedef union ALParamData {
    f32 f;
    s32 i;
} ALParamData;

// Something to change in a voice at a given sample. The three types after it are the same entry for
// AL_FILTER_START_VOICE_ALT, AL_FILTER_START_VOICE and AL_FILTER_FREE_VOICE.
typedef struct ALParam {
    struct ALParam *next;
    s32 delta;              // when, in samples
    s16 type;
    s16 unity;
    ALParamData data;
    ALParamData more_data;
    s32 unk14;
    s32 unk18;
} ALParam;

typedef struct ALStartParamAlt {
    struct ALParam *next;
    s32 delta;
    s16 type;
    s16 unity;
    f32 pitch;
    s16 volume;
    u8 pan;
    u8 fx_mix;
    s32 samples;
    ALWaveTable *wave;
} ALStartParamAlt;

typedef struct ALStartParam {
    struct ALParam *next;
    s32 delta;
    s16 type;
    s16 unity;
    ALWaveTable *wave;
} ALStartParam;

typedef struct ALFreeParam {
    struct ALParam *next;
    s32 delta;
    s16 type;
    s16 unity;
    struct PVoice *pvoice;
} ALFreeParam;

typedef u32 ALDMAProc(s32 addr, s32 len, void *state);
typedef ALDMAProc *(*ALDMANew)(void **state);

// A physical voice: decoder (dc), resampler (rs) and envelope mixer (em) in one.
typedef struct PVoice {
    ALLink node;
    ALVoice *vvoice;
    ADPCMState *dc_state;
    ADPCMState *dc_lstate;
    u32 dc_loop_start;
    u32 dc_loop_end;
    u32 dc_loop_count;      // -1: for ever
    ALWaveTable *dc_table;
    s32 dc_book_size;
    ALDMAProc *dc_dma;
    void *dc_dma_state;
    s32 dc_sample;
    s32 dc_last_sample;
    s32 dc_first;
    s32 dc_mem_in;
    s16 *rs_state;
    f32 rs_ratio;
    s32 rs_upitch;
    f32 rs_delta;
    s32 rs_first;
    s16 *em_state;
    s16 em_pan;
    s16 em_volume;
    s16 em_cvol_l;          // the volume now
    s16 em_cvol_r;
    s16 em_dry_amt;
    s16 em_wet_amt;
    u16 em_lrat_l;          // the volume's rate of change: fraction, then whole part
    s16 em_lrat_m;
    s16 em_ltgt;            // the volume to reach
    u16 em_rrat_l;
    s16 em_rrat_m;
    s16 em_rtgt;
    s32 em_delta;
    s32 em_seg_end;
    s32 em_first;
    ALParam *em_ctrl_list;
    ALParam *em_ctrl_tail;
    s32 em_motion;          // 1: playing
    s32 offset;             // 552 while it takes over a stolen voice
} PVoice;

typedef char PVoice_size_check[(sizeof(PVoice) == 0x8C) ? 1 : -1];

typedef Acmd *(*ALCmdHandler)(s32 sample_offset, Acmd *cmd);
typedef s32 ALSetParam(void *filter, s32 id, void *param);

typedef struct ALFilter {
    struct ALFilter *source;
    ALCmdHandler handler;
    ALSetParam *set_param;
    s16 inp;
    s16 outp;
    s32 type;
} ALFilter;

typedef struct ALResampler {
    ALFilter filter;
    s16 *state;
    f32 ratio;
    s32 upitch;
    f32 delta;
    s32 first;
    ALParam *ctrl_list;
    ALParam *ctrl_tail;
    s32 motion;
} ALResampler;

typedef union ALFilterCoef {
    s16 fccoef[16];
    s64 force_alignment;
} ALFilterCoef;

typedef struct ALLowPass {
    s16 fc;
    s16 fgain;
    ALFilterCoef fcvec;
    s16 *fstate;
    s32 first;
} ALLowPass;

// One section of an effect: a delay line's tap.
typedef struct ALDelay {
    u32 input;
    u32 output;
    s16 ffcoef;
    s16 fbcoef;
    s16 gain;
    f32 rsinc;              // chorus: a resampler whose ratio swings
    f32 rsval;
    s32 rsdelta;
    f32 rsgain;
    ALLowPass *lp;
    ALResampler *rs;
} ALDelay;

typedef struct ALFx {
    ALFilter filter;
    s16 *base;              // the delay line, a ring buffer
    s16 *input;
    u32 length;
    ALDelay *delay;
    u8 section_count;
    ALSetParam *param_hdl;
} ALFx;

typedef struct ALMainBus {
    ALFilter filter;
} ALMainBus;

typedef struct ALAuxBus {
    ALFilter filter;
    s32 source_count;
    s32 max_sources;
    PVoice **sources;
    ALFx *fx;
    ALFx *fx_array[8];
} ALAuxBus;

// The start-up config for the synthesizer.
typedef struct ALSynConfig {
    s32 max_vvoices;
    s32 max_pvoices;
    s32 max_updates;
    s32 max_fx_busses;
    ALDMANew dma_proc;
    ALHeap *heap;
    s32 output_rate;
    u8 fx_type;
    s32 *params;            // for AL_FX_CUSTOM
} ALSynConfig;

// ALSynConfig.fx_type
enum {
    AL_FX_NONE,
    AL_FX_SMALLROOM,
    AL_FX_BIGROOM,
    AL_FX_CHORUS,
    AL_FX_FLANGE,
    AL_FX_ECHO,
    AL_FX_CUSTOM
};

typedef struct ALSynth {
    ALPlayer *head;
    ALLink free_list;
    ALLink alloc_list;
    ALLink lame_list;
    s32 param_samples;
    s32 cur_samples;
    ALDMANew dma;
    ALHeap *heap;
    ALParam *param_list;
    ALMainBus *main_bus;
    ALAuxBus *aux_bus;
    s32 num_pvoices;
    s32 max_aux_busses;
    s32 output_rate;
    s32 max_out_samples;
    s32 sv_dram_out;
    s32 sv_first;
} ALSynth;

typedef struct ALGlobals {
    ALSynth drvr;
} ALGlobals;

// ---- Functions and globals ----------------------------------------------------------------

extern ALGlobals *n_alGlobals;
extern ALSynth *n_syn;

void alLink(ALLink *link, ALLink *after);
void alUnlink(ALLink *link);
void alHeapInit(ALHeap *hp, u8 *base, s32 len);
void *alHeapDBAlloc(u8 *file, s32 line, ALHeap *hp, s32 num, s32 size);
void alCopy(void *src, void *dst, s32 len);
s32 alFxParam(void *filter, s32 id, void *param);
s32 alFxParamHdl(void *filter, s32 id, void *param);
f32 _doModFunc(ALDelay *d, s32 count);
void init_lpfilter(ALLowPass *lp);

void n_alFxNew(ALFx **fx, ALSynConfig *c, ALHeap *hp);
void alN_PVoiceNew(PVoice *pv, ALDMANew dma_new, ALHeap *hp);
Acmd *n_alEnvmixerPull(PVoice *e, s32 sample_offset, Acmd *cmd);
s32 n_alEnvmixerParam(PVoice *e, s32 id, void *param);
Acmd *n_alAdpcmPull(PVoice *f, s16 *outp, s32 out_count, Acmd *cmd);
s32 n_alLoadParam(PVoice *f, s32 id, void *param);
Acmd *n_alResamplePull(PVoice *e, s16 *outp, Acmd *cmd);
s32 n_alResampleParam(PVoice *f, s32 id, void *param);
Acmd *n_alAuxBusPull(s32 sample_offset, Acmd *cmd);
Acmd *n_alFxPull(s32 sample_offset, Acmd *cmd);
Acmd *n_alSavePull(s32 sample_offset, Acmd *cmd);
Acmd *n_alMainBusPull(s32 sample_offset, Acmd *cmd);
s32 n_alFxParamHdl(ALFx *f, s32 id, void *param);
void n_alInit(ALGlobals *g, ALSynConfig *c);
s32 _allocatePVoice(PVoice **pvoice, s16 priority);
void n_alSynDelete(void);
void n_alSynNew(ALSynConfig *c);
Acmd *n_alAudioFrame(Acmd *cmd_list, s32 *cmd_len, s16 *out_buf, s32 out_len);
ALParam *__n_allocParam(void);
void __n_freeParam(ALParam *param);
void _n_collectPVoices(void);
void _n_freePVoice(PVoice *pv);
s32 _n_timeToSamplesNoRound(s32 micros);
s32 _n_timeToSamples(s32 micros);
ALFx *n_alSynAllocFX(s16 bus, ALSynConfig *c, ALHeap *hp);

ALHeap *func_800848C4(void);                       // libmus's heap (__MusIntMemGetHeapAddr)
void func_800848D0(void *dst, s32 value, s32 size);

u32 osVirtualToPhysical(void *addr);

#endif
