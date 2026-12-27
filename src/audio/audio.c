// Music start-up (0x80020FE0 - 0x80021500): RR_audioInit copies the sound banks from ROM
// and starts the music library with a config for low memory or the Expansion Pak.
// The three scheduler hooks in s_audio_sched_hooks (RR_audioSchedInit, RR_audioWaitRetrace,
// RR_audioRunTask) let the music library run its audio tasks
// through our scheduler (g_sched).
#include "common.h"
#include "audio/music_library.h"
#include "ultra.h"
#include "audio/audio.h"
#include "core/game_thread.h"
#include "core/heap.h"
#include "core/sched.h"
#include "gfx/video.h"

void RR_romDma(u32 rom, u8 *ram, s32 size);

void RR_audioSchedInit(void);
void RR_audioWaitRetrace(void);
void RR_audioRunTask(MusTask *mus_task);

static s32 s_audio_heap_used = 0;           // UNUSED: what MusInitialize returned (never read)
static MusSched s_audio_sched_hooks = {
    RR_audioSchedInit,
    RR_audioWaitRetrace,
    RR_audioRunTask,
};

static SchedClient s_audio_sched_client;
static s32 s_unused_800C0DA8[2];  // UNUSED
static OSMesgQueue s_audio_retrace_queue;   // retrace messages
static s32 s_unused_800C0DC8[2];  // UNUSED
static OSMesgQueue s_audio_done_queue;      // audio task done
static s32 s_unused_800C0DE8[2];  // UNUSED
static OSMesg s_audio_retrace_msgs[4];
static OSMesg s_audio_done_msgs[4];
u8 g_song_data1[0x100];
u8 g_song_data2[0x100];
u8 g_song_data3[0x100];
u8 g_song_data4[0x100];
u8 g_song_data5[0x100];
u8 g_song_data6[0x100];
u8 g_song_data7[0x100];
static u8 s_fx_bank[0x2400];
static u8 s_sample_bank[0xD800];
static u8 *s_audio_heap;                    // music heap
static s32 s_audio_heap_size;

// ROM: the music library's sample pointer bank, its wave bank (passed as a ROM address),
// the effect bank and seven songs. Each X_rom_end is the end of X_rom: the same
// address as the next start, but a separate symbol (include/boot_syms.ld), which the ROM's
// code needs (it loads both addresses again instead of reusing one).
extern u8 s_sample_bank_rom[];
extern u8 s_sample_bank_rom_end[];
extern u8 s_wave_bank_rom[];    // wave bank
extern u8 s_fx_bank_rom[];
extern u8 s_fx_bank_rom_end[];
extern u8 s_song1_rom[];
extern u8 s_song1_rom_end[];
extern u8 s_song2_rom[];
extern u8 s_song2_rom_end[];
extern u8 s_song3_rom[];
extern u8 s_song3_rom_end[];
extern u8 s_song4_rom[];
extern u8 s_song4_rom_end[];
extern u8 s_song5_rom[];
extern u8 s_song5_rom_end[];
extern u8 s_song6_rom[];
extern u8 s_song6_rom_end[];
extern u8 s_song7_rom[];
extern u8 s_song7_rom_end[];

// Loads the sound banks and the songs from the ROM and starts the music library, once at start-up.
// The samples themselves stay in the ROM (s_wave_bank_rom). Without the Expansion Pak the library gets 8 channels, a
// smaller heap and fewer, smaller DMA buffers; with it 16 channels. It runs through our scheduler
// (s_audio_sched_hooks), at 44100 Hz, songs and effects both at full master volume.
void RR_audioInit(void) {
    MusConfig config;

    RR_romDma((u32)s_sample_bank_rom, s_sample_bank, s_sample_bank_rom_end - s_sample_bank_rom);
    RR_romDma((u32)s_song1_rom, g_song_data1, s_song1_rom_end - s_song1_rom);
    RR_romDma((u32)s_song2_rom, g_song_data2, s_song2_rom_end - s_song2_rom);
    RR_romDma((u32)s_song3_rom, g_song_data3, s_song3_rom_end - s_song3_rom);
    RR_romDma((u32)s_song4_rom, g_song_data4, s_song4_rom_end - s_song4_rom);
    RR_romDma((u32)s_song5_rom, g_song_data5, s_song5_rom_end - s_song5_rom);
    RR_romDma((u32)s_song6_rom, g_song_data6, s_song6_rom_end - s_song6_rom);
    RR_romDma((u32)s_song7_rom, g_song_data7, s_song7_rom_end - s_song7_rom);
    RR_romDma((u32)s_fx_bank_rom, s_fx_bank, s_fx_bank_rom_end - s_fx_bank_rom);

    if (g_low_memory) {
        s_audio_heap_size = 0x17C00;
        s_audio_heap = RR_heapAlloc(HEAP_GENERAL, 0x17C00);
        config.control_flag = 0;
        config.channels = 8;
        config.sched = &g_sched;
        config.thread_priority = 0x5A;
        config.ptr = s_sample_bank;
        config.heap = s_audio_heap;
        config.fifo_length = 0x40;
        config.wbk = s_wave_bank_rom;
        config.syn_output_rate = 44100;
        config.syn_updates = 0x100;
        config.syn_rsp_cmds = 0x1000;
        config.syn_retraceCount = 1;
        config.heap_length = s_audio_heap_size;
        config.default_fxbank = s_fx_bank;
        config.syn_num_dma_bufs = 0x12;
        config.syn_dma_buf_size = 0x200;
    } else {
        s_audio_heap_size = 0x1E828;
        s_audio_heap = RR_heapAlloc(HEAP_GENERAL, 0x1E828);
        config.control_flag = 0;
        config.channels = 16;
        config.sched = &g_sched;
        config.thread_priority = 0x5A;
        config.ptr = s_sample_bank;
        config.heap = s_audio_heap;
        config.fifo_length = 0x40;
        config.wbk = s_wave_bank_rom;
        config.syn_output_rate = 44100;
        config.syn_updates = 0x100;
        config.syn_rsp_cmds = 0x1000;
        config.syn_retraceCount = 1;
        config.heap_length = s_audio_heap_size;
        config.default_fxbank = s_fx_bank;
        config.syn_num_dma_bufs = 0x20;
        config.syn_dma_buf_size = 0x400;
    }
    MusSetScheduler(&s_audio_sched_hooks);
    s_audio_heap_used = MusInitialize(&config);
    MusSetMasterVolume(MUS_STOP_SONGS, 0x7FFF);
    MusSetMasterVolume(MUS_STOP_EFFECTS, 0x7FFF);
}

#define ROM_DMA_CHUNK 0x4000        // 16 KB

// Copies size bytes from the ROM (address rom) to ram in DMAs of ROM_DMA_CHUNK, waiting for each one. Drops the data
// cache for each piece first, so that the CPU sees the new bytes.
void RR_romDma(u32 rom, u8 *ram, s32 size) {
    OSIoMesg io;
    OSMesg msg;
    s32 chunk;
    u32 src = rom;    // copies of rom and ram, not the parameters: that sets the ROM's
    u8 *dst = ram;    // prologue order

    while (size != 0) {
        chunk = size;
        if (size > ROM_DMA_CHUNK) {
            chunk = ROM_DMA_CHUNK;
        }
        osInvalDCache(dst, chunk);
        osPiStartDma(&io, 0, 0, src, dst, chunk, &g_pi_dma_queue);
        osRecvMesg(&g_pi_dma_queue, &msg, OS_MESG_BLOCK);
        src += chunk;
        size -= chunk;
        dst += chunk;
    }
}

// Scheduler hook, called by the music library when it starts: makes the two message queues and becomes a client of our
// scheduler, which then sends a message each retrace.
void RR_audioSchedInit(void) {
    osCreateMesgQueue(&s_audio_retrace_queue, s_audio_retrace_msgs, 4);
    osCreateMesgQueue(&s_audio_done_queue, s_audio_done_msgs, 4);
    RR_schedAddClient(&g_sched, &s_audio_sched_client, &s_audio_retrace_queue);
}

// Scheduler hook: waits for the next retrace message, so that the music library makes one piece of sound per frame.
// Throws away one more message if there is a second one waiting, and goes on waiting for messages of other types.
void RR_audioWaitRetrace(void) {
    OSMesg msg;

    do {
        osRecvMesg(&s_audio_retrace_queue, &msg, OS_MESG_BLOCK);
        osRecvMesg(&s_audio_retrace_queue, NULL, OS_MESG_NOBLOCK);
    } while (((SchedMsg *)msg)->type != OS_SC_RETRACE_MSG);
}

// Scheduler hook: runs one audio task of the music library on the RSP and waits until it is done.
// Fills an OSTask and a SchedTask from *mus_task, sends it to the scheduler's audio queue and waits for the message in
// s_audio_done_queue; that is why the two can be locals.
void RR_audioRunTask(MusTask *mus_task) {
    SchedTask sched_task;
    OSTask task;

    // This odd order is the one that matches.
    task.data_ptr = mus_task->data;
    sched_task.unused = 0;
    task.data_size = mus_task->data_size;
    sched_task.task = &task;
    sched_task.flags = 0;
    task.ucode = mus_task->ucode;
    sched_task.fb = NULL;
    sched_task.msgQ = &s_audio_done_queue;
    task.ucode_data = mus_task->ucode_data;
    task.type = M_AUDTASK;
    sched_task.msg = NULL;
    task.ucode_boot = rspbootTextStart;
    task.ucode_boot_size = gspF3DEX2_NoN_fifoTextStart - rspbootTextStart;
    task.flags = 0;
    task.ucode_size = 0x1000;
    task.ucode_data_size = 0x800;
    task.dram_stack = NULL;
    task.dram_stack_size = 0;
    task.output_buff = NULL;
    task.output_buff_size = NULL;
    task.yield_data_ptr = NULL;
    task.yield_data_size = 0;
    osSendMesg(RR_schedGetAudioQ(&g_sched), &sched_task, OS_MESG_BLOCK);
    osRecvMesg(&s_audio_done_queue, NULL, OS_MESG_BLOCK);
}
