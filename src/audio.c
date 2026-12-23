// Music start-up (0x80020FE0 - 0x80021500): RR_audioInit copies the sound banks from ROM
// and starts the music library with a config for low memory or the Expansion Pak.
// The three scheduler hooks in D_8009DE24 (RR_audioSchedInit, RR_audioWaitRetrace,
// RR_audioRunTask) let the music library run its audio tasks
// through our scheduler (D_800AC798).
#include "common.h"

typedef void *OSMesg;

typedef struct OSMesgQueue {
    void *mtqueue;
    void *fullqueue;
    s32 validCount;
    s32 first;
    s32 msgCount;
    OSMesg *msg;
} OSMesgQueue;

typedef struct OSIoMesg {
    u8 data[0x18];
} OSIoMesg;

typedef struct OSTask {
    u32 type;
    u32 flags;
    void *ucode_boot;
    u32 ucode_boot_size;
    void *ucode;
    u32 ucode_size;
    void *ucode_data;
    u32 ucode_data_size;
    void *dram_stack;
    u32 dram_stack_size;
    void *output_buff;
    void *output_buff_size;
    void *data_ptr;
    u32 data_size;
    void *yield_data_ptr;
    u32 yield_data_size;
} OSTask; // 0x40

typedef struct SchedTask {
    s32 unk0;
    u16 flags;
    void *fb;
    OSTask *task;
    OSMesgQueue *msgQ;
    OSMesg msg;
} SchedTask; // 0x18

typedef struct SchedClient {
    struct SchedClient *next;
    OSMesgQueue *mq;
} SchedClient;

typedef struct SchedMsg {
    s16 type;
} SchedMsg;

typedef struct Sched Sched;

// The music library's start-up config (libmus musConfig).
typedef struct MusConfig {
    u32 control_flag;
    s32 channels;
    Sched *sched;
    s32 thread_priority;
    u8 *heap;
    s32 heap_length;
    u8 *ptr;
    u8 *wbk;
    void *default_fxbank;
    s32 fifo_length;
    s32 syn_updates;
    s32 syn_output_rate;
    s32 syn_rsp_cmds;
    s32 syn_retraceCount;
    s32 syn_num_dma_bufs;
    s32 syn_dma_buf_size;
    void *diskrom_handle;
} MusConfig;

// What the music library hands RR_audioRunTask.
typedef struct MusTask {
    void *data;
    u32 data_size;
    void *ucode;
    void *ucode_data;
} MusTask;

void osCreateMesgQueue(OSMesgQueue *mq, OSMesg *msg, s32 count);
s32 osRecvMesg(OSMesgQueue *mq, OSMesg *msg, s32 flag);
s32 osSendMesg(OSMesgQueue *mq, OSMesg msg, s32 flag);
void osInvalDCache(void *p, s32 n);
s32 osPiStartDma(OSIoMesg *io, s32 pri, s32 dir, u32 rom, void *ram, u32 size, OSMesgQueue *mq);
void *RR_heapAlloc(s32 flags, s32 size);
void RR_schedAddClient(Sched *sc, SchedClient *c, OSMesgQueue *mq);
OSMesgQueue *RR_schedGetAudioQ(Sched *sc);
void func_80080C9C(void *hooks);
s32 func_8007FE9C(MusConfig *config);
void MusSetMasterVolume(s32 flags, s32 volume);

void RR_romDma(u32 rom, u8 *ram, s32 size);

extern Sched D_800AC798;
extern OSMesgQueue D_800AC620;  // PI DMA done
extern u16 g_low_memory;
extern void *D_8009DE24[];      // scheduler hooks
extern s32 D_8009DE20;          // what func_8007FE9C returned
extern u8 *D_800D1110;          // music heap
extern s32 D_800D1114;          // its size

extern SchedClient D_800C0DA0;
extern OSMesgQueue D_800C0DB0;  // retrace messages
extern OSMesgQueue D_800C0DD0;  // audio task done
extern OSMesg D_800C0DF0[];
extern OSMesg D_800C0E00[];

extern u8 D_800C0E10[];
extern u8 D_800C0F10[];
extern u8 D_800C1010[];
extern u8 D_800C1110[];
extern u8 D_800C1210[];
extern u8 D_800C1310[];
extern u8 D_800C1410[];
extern u8 D_800C1510[];
extern u8 D_800C3910[];

// ROM: the music library's sample pointer bank, its wave bank (passed as a ROM address),
// the effect bank and eight small banks. Each D_xxx_end is the end of D_xxx: the same
// address as the next start, but a separate symbol (include/boot_syms.ld), which the ROM's
// code needs (it loads both addresses again instead of reusing one).
extern u8 D_B1305500[];
extern u8 D_B1305500_end[];
extern u8 D_B1312CF0[];     // wave bank
extern u8 D_B1E06160[];
extern u8 D_B1E06160_end[];
extern u8 D_B1E08380[];
extern u8 D_B1E08380_end[];
extern u8 D_B1E083F0[];
extern u8 D_B1E083F0_end[];
extern u8 D_B1E08460[];
extern u8 D_B1E08460_end[];
extern u8 D_B1E084D0[];
extern u8 D_B1E084D0_end[];
extern u8 D_B1E08540[];
extern u8 D_B1E08540_end[];
extern u8 D_B1E085B0[];
extern u8 D_B1E085B0_end[];
extern u8 D_B1E08620[];
extern u8 D_B1E08620_end[];

extern u8 D_8007E8F0[];         // rspboot
extern u8 D_8007E9C0[];

void RR_audioInit(void) {
    MusConfig config;

    RR_romDma((u32)D_B1305500, D_800C3910, D_B1305500_end - D_B1305500);
    RR_romDma((u32)D_B1E08380, D_800C0E10, D_B1E08380_end - D_B1E08380);
    RR_romDma((u32)D_B1E083F0, D_800C0F10, D_B1E083F0_end - D_B1E083F0);
    RR_romDma((u32)D_B1E08460, D_800C1010, D_B1E08460_end - D_B1E08460);
    RR_romDma((u32)D_B1E084D0, D_800C1110, D_B1E084D0_end - D_B1E084D0);
    RR_romDma((u32)D_B1E08540, D_800C1210, D_B1E08540_end - D_B1E08540);
    RR_romDma((u32)D_B1E085B0, D_800C1310, D_B1E085B0_end - D_B1E085B0);
    RR_romDma((u32)D_B1E08620, D_800C1410, D_B1E08620_end - D_B1E08620);
    RR_romDma((u32)D_B1E06160, D_800C1510, D_B1E06160_end - D_B1E06160);

    if (g_low_memory) {
        D_800D1114 = 0x17C00;
        D_800D1110 = RR_heapAlloc(0, 0x17C00);
        config.control_flag = 0;
        config.channels = 8;
        config.sched = &D_800AC798;
        config.thread_priority = 0x5A;
        config.ptr = D_800C3910;
        config.heap = D_800D1110;
        config.fifo_length = 0x40;
        config.wbk = D_B1312CF0;
        config.syn_output_rate = 44100;
        config.syn_updates = 0x100;
        config.syn_rsp_cmds = 0x1000;
        config.syn_retraceCount = 1;
        config.heap_length = D_800D1114;
        config.default_fxbank = D_800C1510;
        config.syn_num_dma_bufs = 0x12;
        config.syn_dma_buf_size = 0x200;
    } else {
        D_800D1114 = 0x1E828;
        D_800D1110 = RR_heapAlloc(0, 0x1E828);
        config.control_flag = 0;
        config.channels = 16;
        config.sched = &D_800AC798;
        config.thread_priority = 0x5A;
        config.ptr = D_800C3910;
        config.heap = D_800D1110;
        config.fifo_length = 0x40;
        config.wbk = D_B1312CF0;
        config.syn_output_rate = 44100;
        config.syn_updates = 0x100;
        config.syn_rsp_cmds = 0x1000;
        config.syn_retraceCount = 1;
        config.heap_length = D_800D1114;
        config.default_fxbank = D_800C1510;
        config.syn_num_dma_bufs = 0x20;
        config.syn_dma_buf_size = 0x400;
    }
    func_80080C9C(D_8009DE24);
    D_8009DE20 = func_8007FE9C(&config);
    MusSetMasterVolume(2, 0x7FFF);
    MusSetMasterVolume(1, 0x7FFF);
}

// Copies size bytes from ROM in 16 KB DMAs, waiting for each one.
void RR_romDma(u32 rom, u8 *ram, s32 size) {
    OSIoMesg io;
    OSMesg msg;
    s32 n;
    u32 r = rom;    // copies of rom and ram, not the parameters: that sets the ROM's
    u8 *d = ram;    // prologue order

    while (size != 0) {
        n = size;
        if (size > 0x4000) {
            n = 0x4000;
        }
        osInvalDCache(d, n);
        osPiStartDma(&io, 0, 0, r, d, n, &D_800AC620);
        osRecvMesg(&D_800AC620, &msg, 1);
        r += n;
        size -= n;
        d += n;
    }
}

// Scheduler hook: become a scheduler client.
void RR_audioSchedInit(void) {
    osCreateMesgQueue(&D_800C0DB0, D_800C0DF0, 4);
    osCreateMesgQueue(&D_800C0DD0, D_800C0E00, 4);
    RR_schedAddClient(&D_800AC798, &D_800C0DA0, &D_800C0DB0);
}

// Scheduler hook: wait for the next retrace message.
void RR_audioWaitRetrace(void) {
    OSMesg msg;

    do {
        osRecvMesg(&D_800C0DB0, &msg, 1);
        osRecvMesg(&D_800C0DB0, NULL, 0);
    } while (((SchedMsg *)msg)->type != 1);
}

// Scheduler hook: run one audio task and wait until it is done.
void RR_audioRunTask(MusTask *mt) {
    SchedTask st;
    OSTask t;

    // This odd order is the one that matches.
    t.data_ptr = mt->data;
    st.unk0 = 0;
    t.data_size = mt->data_size;
    st.task = &t;
    st.flags = 0;
    t.ucode = mt->ucode;
    st.fb = NULL;
    st.msgQ = &D_800C0DD0;
    t.ucode_data = mt->ucode_data;
    t.type = 2;
    st.msg = NULL;
    t.ucode_boot = D_8007E8F0;
    t.ucode_boot_size = D_8007E9C0 - D_8007E8F0;
    t.flags = 0;
    t.ucode_size = 0x1000;
    t.ucode_data_size = 0x800;
    t.dram_stack = NULL;
    t.dram_stack_size = 0;
    t.output_buff = NULL;
    t.output_buff_size = NULL;
    t.yield_data_ptr = NULL;
    t.yield_data_size = 0;
    osSendMesg(RR_schedGetAudioQ(&D_800AC798), &st, 1);
    osRecvMesg(&D_800C0DD0, NULL, 1);
}
