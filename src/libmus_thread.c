// libmus's thread: every retrace it hands the last block of sound to the audio interface and has the
// synthesizer and the RSP make the next one. Three buffers take turns.
#include "n_audio.h"

#define AUDIO_STACK_SIZE 0x2000

typedef struct AudioBuffer {
    s16 *ptr;
    s32 samples;
} AudioBuffer;

extern OSThread D_800DF7E0;
extern u8 *D_800DF990;              // the thread's stack
extern AudioBuffer *D_800DF994;
extern Acmd *D_800DF998;            // the command list
extern ALGlobals D_800DF9A0;
extern AudioBuffer *D_800A81B0;     // made last, to be played next
extern u64 D_8007DC90[];            // the audio microcode
extern u64 D_800A7800[];            // its data

ALDMANew func_80083E40(s32 count, s32 size);
void func_80083FB4(void);
void func_800835F0(ALGlobals *g, ALSynConfig *c);
s32 func_80084700(u32 retrace_count, u32 rate, u32 vsyncs_per_second, u32 percent);
s32 func_800847A4(u32 samples);
void audio_thread_entry_80084578(void *arg);

void osCreateThread(OSThread *t, s32 id, void (*entry)(void *), void *arg, void *sp, s32 pri);
void osStartThread(OSThread *t);
s32 osAiSetFrequency(u32 freq);
u32 osAiGetStatus(void);
u32 osAiGetLength(void);
s32 osAiSetNextBuffer(void *buf, u32 size);

void func_80084440(MusConfig *config, s32 vsyncs_per_second, s32 fx_type) {
    ALSynConfig c;
    s32 samples;
    u32 i;

    c.max_vvoices = c.max_pvoices = config->channels;
    c.max_updates = config->syn_updates;
    c.dma_proc = func_80083E40(config->syn_num_dma_bufs, config->syn_dma_buf_size);
    c.fx_type = fx_type;
    c.output_rate = osAiSetFrequency(config->syn_output_rate);
    c.heap = func_800848C4();
    func_800835F0(&D_800DF9A0, &c);
    samples = func_80084700(config->syn_retraceCount, c.output_rate, vsyncs_per_second, 15);
    D_800DF998 = __MusIntMemMalloc(config->syn_rsp_cmds * sizeof(Acmd));
    D_800DF994 = __MusIntMemMalloc(3 * sizeof(AudioBuffer));
    for (i = 0; i < 3; i++) {
        D_800DF994[i].ptr = __MusIntMemMalloc(samples * 4);
    }
    D_800DF990 = __MusIntMemMalloc(AUDIO_STACK_SIZE);
    osCreateThread(&D_800DF7E0, 3, audio_thread_entry_80084578, NULL, D_800DF990 + AUDIO_STACK_SIZE, config->thread_priority);
    osStartThread(&D_800DF7E0);
}

void audio_thread_entry_80084578(void *arg) {
    MusTask task;
    s32 cmd_len;
    u32 status;
    u32 samples;
    AudioBuffer *buf;
    Acmd *end;
    u32 index;

    task.ucode = D_8007DC90;
    task.ucode_data = D_800A7800;
    task.data = D_800DF998;
    index = 0;
    D_800A81AC->install();
    while (1) {
        do {
            D_800A81AC->wait_vsync();
            status = osAiGetStatus();
            samples = osAiGetLength() >> 2;
        } while (status & 0x80000000);
        func_80083FB4();
        if (D_800A81B0 != NULL && cmd_len != 0) {
            osAiSetNextBuffer(D_800A81B0->ptr, D_800A81B0->samples << 2);
        }
        buf = &D_800DF994[index];
        buf->samples = func_800847A4(samples);
        end = n_alAudioFrame(D_800DF998, &cmd_len, (s16 *)osVirtualToPhysical(buf->ptr), buf->samples);
        if (cmd_len) {
            task.data_size = (end - D_800DF998) * sizeof(Acmd);
            D_800A81AC->do_task(&task);
            D_800A81B0 = buf;
        }
        index = (index + 1) % 3;
    }
}
