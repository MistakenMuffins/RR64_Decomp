#ifndef MUSIC_LIBRARY_H
#define MUSIC_LIBRARY_H

// What the game uses of the N64's music library: its start-up config, the hooks for our scheduler and the calls that play
// something. The library itself isn't in this project. Like libultra it comes from your own ROM (`make split`).
#include "common.h"
#include "core/sched.h"

// For MusInitialize.
typedef struct MusConfig {
    u32 control_flag;
    s32 channels;
    Sched *sched;
    s32 thread_priority;
    u8 *heap;
    s32 heap_length;
    u8 *ptr;                // the sample bank, in RAM
    u8 *wbk;                // the wave bank, a ROM address
    void *default_fxbank;
    s32 fifo_length;
    s32 syn_updates;
    s32 syn_output_rate;    // in Hz
    s32 syn_rsp_cmds;
    s32 syn_retraceCount;
    s32 syn_num_dma_bufs;
    s32 syn_dma_buf_size;
    void *unused;           // UNUSED: the game never sets it
} MusConfig;

// A piece of work for the RSP, as the library hands it to MusSched.do_task.
typedef struct MusTask {
    void *data;
    u32 data_size;
    void *ucode;
    void *ucode_data;
} MusTask;

// What the library calls in the game (audio.c).
typedef struct MusSched {
    void (*install)(void);
    void (*wait_vsync)(void);
    void (*do_task)(MusTask *task);
} MusSched;

s32 MusInitialize(MusConfig *config);
void MusSetScheduler(MusSched *sched);
void MusSetMasterVolume(s32 flags, s32 volume);

// These two return a handle for the MusHandle... functions.
s32 MusStartSong(void *song);
s32 MusStartEffect2(s32 sound, s32 vol, s32 pan, s32 restart, s32 priority);
s32 MusStop(s32 flags, s32 speed);

s32 MusHandleAsk(s32 handle);              // still playing?
s32 MusHandleStop(s32 handle, s32 speed);
s32 MusHandleSetVolume(s32 handle, s32 vol);
s32 MusHandleSetFreqOffset(s32 handle, f32 freq);

#endif
