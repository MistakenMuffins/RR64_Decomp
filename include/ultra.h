#ifndef ULTRA_H
#define ULTRA_H

// libultra, Nintendo's N64 library, and the C and maths library: what the game uses of them.
#include "common.h"

struct Mtx;
struct OSPiHandle;

// The last argument of osRecvMesg and osSendMesg.
#define OS_MESG_NOBLOCK 0
#define OS_MESG_BLOCK 1

// osTvType.
#define OS_TV_PAL 0
#define OS_TV_NTSC 1

typedef void *OSMesg;

typedef struct OSMesgQueue {
    void *mtqueue;
    void *fullqueue;
    s32 validCount;
    s32 first;
    s32 msgCount;
    OSMesg *msg;
} OSMesgQueue;

// A request to read from a cartridge (0x18 bytes).
typedef struct OSIoMesg {
    u16 type;
    u8 pri;
    u8 status;
    OSMesgQueue *ret_queue;
    void *dram_addr;
    u32 dev_addr;
    u32 size;
    struct OSPiHandle *pi_handle;
} OSIoMesg;

typedef struct OSThread {
    u8 data[0x1B0];
} OSThread;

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

// One controller's state as osContInit reports it.
typedef struct OSContStatus {
    u16 type;               // 4: standard controller
    u8 status;              // 1: something is in the pak slot
    u8 errno;
} OSContStatus; // 0x4

typedef struct OSContPad {
    u16 button;
    s8 stick_x;
    s8 stick_y;
    u8 errno;               // not 0: no answer from the controller
} OSContPad; // 0x6

// A Controller Pak or Rumble Pak (libultra's layout).
typedef struct OSPfs {
    s32 status;
    OSMesgQueue *queue;
    s32 channel;
    u8 id[32];
    u8 label[32];
    s32 version;
    s32 dir_size;
    s32 inode_table;
    s32 minode_table;
    s32 dir_table;
    s32 inode_start_page;
    u8 banks;
    u8 activebank;
} OSPfs; // 0x68

// One file on a Controller Pak (libultra's OSPfsState).
typedef struct PfsState {
    u32 file_size;
    u32 game_code;
    u16 company_code;
    u8 ext_name[4];
    u8 game_name[16];
} PfsState; // 0x20

typedef struct OSViCommonRegs {
    u32 ctrl;
    u32 width;
    u32 burst;
    u32 v_sync;
    u32 h_sync;
    u32 leap;
    u32 h_start;
    u32 x_scale;
    u32 v_current;
} OSViCommonRegs;

typedef struct OSViFieldRegs {
    u32 origin;
    u32 y_scale;
    u32 v_start;
    u32 v_burst;
    u32 v_intr;
} OSViFieldRegs;

typedef struct OSViMode {
    u8 type;
    OSViCommonRegs com;
    OSViFieldRegs fld[2];
} OSViMode; // 0x50

extern u32 osTvType;        // OS_TV_ number
extern u32 osMemSize;       // bytes

// Threads.
void osInitialize(void);
void osCreateThread(OSThread *t, s32 id, void (*entry)(void *), void *arg, void *sp, s32 pri);
void osStartThread(OSThread *t);
void osSetThreadPri(OSThread *t, s32 pri);
u32 osSetIntMask(u32 mask);
u32 osGetCount(void);

// Messages.
void osCreateMesgQueue(OSMesgQueue *mq, OSMesg *msg, s32 count);
s32 osRecvMesg(OSMesgQueue *mq, OSMesg *msg, s32 flag);
s32 osSendMesg(OSMesgQueue *mq, OSMesg msg, s32 flag);
void osSetEventMesg(s32 event, OSMesgQueue *mq, OSMesg msg);

// The caches.
void osInvalDCache(void *p, s32 n);
void osWritebackDCacheAll(void);
u32 osVirtualToPhysical(void *addr);

// The cartridge.
void osCreatePiManager(s32 pri, OSMesgQueue *mq, OSMesg *msg, s32 count);
s32 osPiStartDma(OSIoMesg *io, s32 pri, s32 dir, u32 rom, void *ram, u32 size, OSMesgQueue *mq);
struct OSPiHandle *osCartRomInit(void);
s32 osEPiStartDma(struct OSPiHandle *handle, OSIoMesg *mb, s32 dir);

// The RSP.
extern u8 rspbootTextStart[];                // its boot code; ends where the graphics microcode starts
extern u8 rspbootTextEnd[];                  // the same address as gspF3DEX2_NoN_fifoTextStart
extern u8 gspF3DEX2_NoN_fifoTextStart[];     // the graphics microcode
extern u8 gspF3DEX2_NoN_fifoDataStart[];     // and its data

void osSpTaskLoad(OSTask *task);
void osSpTaskStartGo(OSTask *task);
void osSpTaskYield(void);
s32 osSpTaskYielded(OSTask *task);

// The video interface.
extern OSViMode osViModeTable[];

void osCreateViManager(s32 pri);
void osViSetMode(OSViMode *mode);
void osViSetSpecialFeatures(u32 func);
void osViSetEvent(OSMesgQueue *mq, OSMesg msg, s32 retraceCount);
void osViSwapBuffer(void *fb);
void osViBlack(s32 active);

// The audio interface.
s32 osAiSetFrequency(u32 freq);
u32 osAiGetStatus(void);
u32 osAiGetLength(void);
s32 osAiSetNextBuffer(void *buf, u32 size);

// Controllers and Rumble Paks.
s32 osContInit(OSMesgQueue *mq, u8 *pattern, OSContStatus *status);
s32 osContStartReadData(OSMesgQueue *mq);
void osContGetReadData(OSContPad *pad);
s32 osMotorInit(OSMesgQueue *mq, OSPfs *pfs, s32 chan);
s32 osMotorStart(OSPfs *pfs);
s32 osMotorStop(OSPfs *pfs);

// Controller Paks.
s32 osPfsInitPak(OSMesgQueue *mq, OSPfs *pfs, s32 chan);
s32 osPfsRepairId(OSPfs *pfs);
s32 osPfsNumFiles(OSPfs *pfs, s32 *max_files, s32 *files_used);
s32 osPfsFreeBlocks(OSPfs *pfs, s32 *bytes);
s32 osPfsFileState(OSPfs *pfs, s32 file, PfsState *state);
s32 osPfsFindFile(OSPfs *pfs, u16 company, u32 game, u8 *game_name, u8 *ext_name, s32 *file);
s32 osPfsAllocateFile(OSPfs *pfs, u16 company, u32 game, u8 *game_name, u8 *ext_name, s32 size, s32 *file);
s32 osPfsDeleteFile(OSPfs *pfs, u16 company, u32 game, u8 *game_name, u8 *ext_name);
s32 osPfsReadWriteFile(OSPfs *pfs, s32 file, u8 flag, s32 offset, s32 size, u8 *buf);

// Matrices.
void guMtxIdent(struct Mtx *m);
void guMtxF2L(f32 mf[4][4], struct Mtx *m);
void guMtxL2F(f32 mf[4][4], struct Mtx *m);
void guMtxCatF(f32 a[4][4], f32 b[4][4], f32 out[4][4]);
void guLookAt(struct Mtx *m, f32 eye_x, f32 eye_y, f32 eye_z, f32 at_x, f32 at_y, f32 at_z,
              f32 up_x, f32 up_y, f32 up_z);
void guOrtho(struct Mtx *m, f32 l, f32 r, f32 b, f32 t, f32 n, f32 f, f32 scale);
void guPerspective(struct Mtx *m, u16 *norm, f32 fov, f32 aspect, f32 near, f32 far, f32 scale);

// The C library and maths.
f32 sqrtf(f32 x);
f32 __sinf(f32 x);
f32 __cosf(f32 x);
f32 tanf(f32 x);
f32 asinf(f32 x);
f32 acosf(f32 x);
f32 atanf(f32 x);
void _bcopy(void *src, void *dst, s32 n);
void _bzero(void *dst, s32 n);
u32 strlen(const char *s);
s32 sprintf(char *buf, const char *fmt, ...);
void osSyncPrintf(const char *fmt, ...);

#endif
