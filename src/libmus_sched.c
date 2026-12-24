// libmus's default scheduler hooks (D_800A81A0), for libultra's scheduler. This game replaces them with its own
// (audio.c), so only func_80084290 is ever called.
#include "n_audio.h"

// libultra's scheduler messages and tasks.
typedef struct OSScMsg {
    s16 type;               // 1: retrace
    u8 misc[30];
} OSScMsg;

typedef struct OSScTask {
    struct OSScTask *next;
    u32 state;
    u32 flags;              // 2: needs the RSP
    void *framebuffer;
    OSTask list;
    OSMesgQueue *msgQ;
    OSMesg msg;
    u64 start_time;
    u64 total_time;
} OSScTask;

typedef struct SchedMem {
    SchedClient client;
    OSMesgQueue retrace_q;
    OSMesg retrace_buf[4];
    OSMesgQueue task_q;
    OSMesg task_buf[4];
} SchedMem;

extern Sched *D_800DF7D0;           // for these hooks it would have to be one of libultra's
extern SchedMem *D_800DF7D4;

void osScAddClient(Sched *sched, SchedClient *client, OSMesgQueue *mq);
OSMesgQueue *osScGetCmdQ(Sched *sched);

void func_80084290(Sched *sched) {
    D_800DF7D0 = sched;
}

void __OsSchedInstall(void) {
    D_800DF7D4 = __MusIntMemMalloc(sizeof(SchedMem));
    osCreateMesgQueue(&D_800DF7D4->retrace_q, D_800DF7D4->retrace_buf, 4);
    osCreateMesgQueue(&D_800DF7D4->task_q, D_800DF7D4->task_buf, 4);
    osScAddClient(D_800DF7D0, &D_800DF7D4->client, &D_800DF7D4->retrace_q);
}

// Waits for the next retrace, passing over older ones.
void func_80084300(void) {
    OSScMsg *msg;

    do {
        osRecvMesg(&D_800DF7D4->retrace_q, (OSMesg *)&msg, 1);
        osRecvMesg(&D_800DF7D4->retrace_q, NULL, 0);
    } while (msg->type != 1);
}

// Runs an audio task and waits for its end.
void func_80084360(MusTask *task) {
    OSScTask st;
    OSScMsg msg;

    st.next = NULL;
    st.msgQ = &D_800DF7D4->task_q;
    st.msg = &msg;
    st.flags = 2;
    st.list.data_ptr = task->data;
    st.list.data_size = task->data_size;
    st.list.type = 2;
    st.list.ucode_boot = D_8007E8F0;
    st.list.ucode_boot_size = (u32)D_8007E9C0 - (u32)D_8007E8F0;
    st.list.flags = 0;
    st.list.ucode = task->ucode;
    st.list.ucode_data = task->ucode_data;
    st.list.ucode_size = 0x1000;
    st.list.ucode_data_size = 0x800;
    st.list.dram_stack = NULL;
    st.list.dram_stack_size = 0;
    st.list.output_buff = NULL;
    st.list.output_buff_size = NULL;
    st.list.yield_data_ptr = NULL;
    st.list.yield_data_size = 0;
    osSendMesg(osScGetCmdQ(D_800DF7D0), &st, 1);
    osRecvMesg(&D_800DF7D4->task_q, NULL, 1);
}
