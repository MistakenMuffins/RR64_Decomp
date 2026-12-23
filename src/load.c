// The ROM loader (0x8000C720 - 0x8000D0B8): a thread that copies ROM data to RAM in 16 KB DMAs, so
// that the other threads can go on. Requests sit in a table of 32; their indexes go through a queue.
// Requests that nobody waits for are put off until no other request is left.
#include "common.h"
#include "sched.h"

#define LOAD_WAIT 1         // the caller waits for the load
#define LOAD_FIRST 5        // flags that put a request before the others

typedef struct LoadRequest {
    s32 unk0;
    u16 unk4;
    u16 flags;
    void *dst;
    u32 rom;
    u32 size;
    u16 *done;              // set to done_value when the load is over
    u16 done_value;
} LoadRequest; // 0x1C

extern u16 D_8009CE90;              // number of free requests
extern u16 D_8009CE92;              // put-off requests: next to read
extern u16 D_8009CE94;              // and next to write
extern u64 g_load_stack[0x100];
extern OSMesg D_800B12DC[1];
extern OSMesg D_800B12E8[8];
extern OSThread D_800B1310;         // loader thread
extern OSMesgQueue D_800B14C0;      // loads done that nobody waited for
extern OSMesg D_800B14F8[8];
extern OSMesgQueue D_800B1518;      // loads done that the caller waits for
extern u16 D_800B1530[32];          // put-off requests
extern OSMesg D_800B157C[1];
extern u16 D_800B1580[32];          // free requests
extern LoadRequest D_800B15C0[32];
extern OSMesgQueue D_800B1940;      // DMA done
extern OSMesgQueue D_800B1960;      // requests for the loader thread

// Where the start-up files are kept.
extern void *D_800B0AD0;
extern void *D_800B12D8;
extern void *D_800B1308;
extern void *D_800B14D8;
extern void *D_800B14DC;
extern void *D_800B14EC;
extern void *D_800B14F0;
extern void *D_800B1574;
extern void *D_800B1958;
extern void *D_800D42D8;
extern void *g_font_image_large;
extern void *g_font_image_medium;
extern void *g_font_image_small;

// Cartridge addresses of the start-up files (scalar u8: see -G1 in tools/egcs_cc.sh).
extern u8 D_B00B67C0;
extern u8 D_B0162A00;
extern u8 D_B0162A00_end;
extern u8 D_B018B280;
extern u8 D_B018B280_end;
extern u8 D_B0F6C440;
extern u8 D_B1017080;
extern u8 D_B1017080_end;
extern u8 D_B1018100;
extern u8 D_B1018100_end;
extern u8 D_B1019180;
extern u8 D_B1019180_end;
extern u8 D_B101A200;
extern u8 D_B101A200_end;
extern u8 D_B101B280;
extern u8 D_B101B280_end;
extern u8 D_B101C300;
extern u8 D_B101C300_end;
extern u8 D_B12F77C0;
extern u8 D_B12F77C0_end;
extern u8 D_B12FA240;
extern u8 D_B12FA240_end;
extern u8 D_B1304DC0;
extern u8 D_B1304DC0_end;

u32 osSetIntMask(u32 mask);
void osInvalDCache(void *p, s32 n);
s32 osPiStartDma(OSIoMesg *io, s32 pri, s32 dir, u32 rom, void *ram, u32 size, OSMesgQueue *mq);
void osCreateThread(OSThread *t, s32 id, void (*entry)(void *), void *arg, void *sp, s32 pri);
void osStartThread(OSThread *t);
void *RR_heapAlloc(s32 heap, u32 size);

// Takes a free request.
u16 func_8000C720(void) {
    u32 mask = osSetIntMask(1);
    u16 i = D_800B1580[--D_8009CE90];

    osSetIntMask(mask);
    return i;
}

// Gives a request back.
void func_8000C778(u16 i) {
    u32 mask = osSetIntMask(1);

    D_800B1580[D_8009CE90++] = i;
    osSetIntMask(mask);
}

// The loader thread.
void func_8000C7D0(void *arg) {
    OSIoMesg io;
    OSMesg msg;
    u16 i;
    u32 rom;
    u32 size;
    u32 n;
    u8 *dst;

    for (;;) {
        if (D_8009CE92 == D_8009CE94) {
            osRecvMesg(&D_800B1960, &msg, 1);
            i = (u32)msg;
            if (!(D_800B15C0[i].flags & LOAD_FIRST)) {
                D_800B1530[D_8009CE94++] = i;
                D_8009CE94 %= 32;
            }
        } else {
            i = D_800B1530[D_8009CE92];
        }
        if (!(D_800B15C0[i].flags & LOAD_FIRST)) {
            while (osRecvMesg(&D_800B1960, &msg, 0) == 0) {
                i = (u32)msg;
                if (D_800B15C0[i].flags & LOAD_FIRST) {
                    break;
                }
                D_800B1530[D_8009CE94++] = i;
                D_8009CE94 %= 32;
            }
            if (!(D_800B15C0[i].flags & LOAD_FIRST)) {
                i = D_800B1530[D_8009CE92++];
                D_8009CE92 %= 32;
            }
        }
        rom = D_800B15C0[i].rom;
        dst = D_800B15C0[i].dst;
        size = D_800B15C0[i].size;
        while (size != 0) {
            n = size;
            if (n > 0x4000) {
                n = 0x4000;
            }
            osInvalDCache(dst, n);
            osPiStartDma(&io, 0, 0, rom, dst, n, &D_800B1940);
            if (D_800B15C0[i].flags & LOAD_WAIT) {
                while (osRecvMesg(&D_800B1940, NULL, 0) != 0) {
                }
            } else {
                osRecvMesg(&D_800B1940, NULL, 1);
            }
            rom += n;
            size -= n;
            dst += n;
        }
        if (D_800B15C0[i].done != NULL) {
            *D_800B15C0[i].done = D_800B15C0[i].done_value;
        }
        if (D_800B15C0[i].flags & LOAD_WAIT) {
            osSendMesg(&D_800B1518, &msg, 1);
        } else {
            osSendMesg(&D_800B14C0, &msg, 0);
        }
        func_8000C778(i);
    }
}

// Starts the loader.
void func_8000CAC4(void) {
    u16 i;

    for (i = 0; i < 32; i++) {
        D_800B1580[i] = i;
    }
    D_8009CE90 = 32;
    D_8009CE92 = 0;
    D_8009CE94 = 0;
    osCreateMesgQueue(&D_800B14C0, D_800B14F8, 8);
    osCreateMesgQueue(&D_800B1518, D_800B157C, 1);
    osCreateMesgQueue(&D_800B1960, D_800B12E8, 8);
    osCreateMesgQueue(&D_800B1940, D_800B12DC, 1);
    osCreateThread(&D_800B1310, 0x19, func_8000C7D0, NULL, &g_load_stack[0x100], 0x2A);
    osStartThread(&D_800B1310);
}

// Copies size bytes from ROM to dst and waits for it.
void func_8000CBC4(void *dst, s32 size, u32 rom) {
    u16 i = func_8000C720();

    D_800B15C0[i].unk0 = 0;
    D_800B15C0[i].unk4 = 1;
    D_800B15C0[i].flags = LOAD_WAIT;
    D_800B15C0[i].dst = dst;
    D_800B15C0[i].rom = rom;
    D_800B15C0[i].size = size;
    D_800B15C0[i].done = NULL;
    D_800B15C0[i].done_value = 0;
    osSendMesg(&D_800B1960, (OSMesg)(u32)i, 1);
    osRecvMesg(&D_800B1518, NULL, 1);
}

// The same, and sets *done to done_value at the end.
void func_8000CC70(void *dst, s32 size, u32 rom, u16 *done, u16 done_value, s32 unused) {
    u16 i = func_8000C720();

    D_800B15C0[i].unk0 = 0;
    D_800B15C0[i].unk4 = 1;
    D_800B15C0[i].flags = LOAD_WAIT;
    D_800B15C0[i].dst = dst;
    D_800B15C0[i].rom = rom;
    D_800B15C0[i].size = size;
    D_800B15C0[i].done = done;
    D_800B15C0[i].done_value = done_value;
    osSendMesg(&D_800B1960, (OSMesg)(u32)i, 1);
    osRecvMesg(&D_800B1518, NULL, 1);
}

// Allocates size bytes from heap, stores the address in *dst, fills them from ROM and waits for it.
void func_8000CD34(void *dst, s32 heap, s32 size, u32 rom) {
    u32 n = ((u32)(size + 15) >> 4) << 4;
    u16 i = func_8000C720();

    *(void **)dst = RR_heapAlloc(heap, n);
    D_800B15C0[i].unk0 = 0;
    D_800B15C0[i].unk4 = 1;
    D_800B15C0[i].flags = LOAD_WAIT;
    D_800B15C0[i].dst = *(void **)dst;
    D_800B15C0[i].rom = rom;
    D_800B15C0[i].size = n;
    D_800B15C0[i].done = NULL;
    D_800B15C0[i].done_value = 0;
    osSendMesg(&D_800B1960, (OSMesg)(u32)i, 1);
    osRecvMesg(&D_800B1518, NULL, 1);
}

// The same, but goes on without waiting.
void func_8000CE14(void *dst, s32 heap, s32 size, u32 rom) {
    u32 n = ((u32)(size + 15) >> 4) << 4;
    u16 i = func_8000C720();

    *(void **)dst = RR_heapAlloc(heap, n);
    D_800B15C0[i].unk0 = 0;
    D_800B15C0[i].unk4 = 1;
    D_800B15C0[i].flags = 0;
    D_800B15C0[i].dst = *(void **)dst;
    D_800B15C0[i].rom = rom;
    D_800B15C0[i].size = n;
    D_800B15C0[i].done = NULL;
    D_800B15C0[i].done_value = 0;
    osSendMesg(&D_800B1960, (OSMesg)(u32)i, 1);
}

// Loads the files that stay in memory all the time.
void func_8000CEE0(void) {
    func_8000CD34(&D_800B12D8, 0, 0x1E00, (u32)&D_B00B67C0);
    func_8000CD34(&D_800B14DC, 0, &D_B0162A00_end - &D_B0162A00, (u32)&D_B0162A00);
    func_8000CD34(&D_800D42D8, 0, &D_B018B280_end - &D_B018B280, (u32)&D_B018B280);
    func_8000CD34(&D_800B1574, 0, 0x10, (u32)&D_B0F6C440);
    func_8000CD34(&g_font_image_medium, 0, &D_B1017080_end - &D_B1017080, (u32)&D_B1017080);
    func_8000CD34(&g_font_image_small, 0, &D_B1018100_end - &D_B1018100, (u32)&D_B1018100);
    func_8000CD34(&g_font_image_large, 0, &D_B1019180_end - &D_B1019180, (u32)&D_B1019180);
    func_8000CD34(&D_800B14EC, 0, &D_B101A200_end - &D_B101A200, (u32)&D_B101A200);
    func_8000CD34(&D_800B14F0, 0, &D_B101B280_end - &D_B101B280, (u32)&D_B101B280);
    func_8000CD34(&D_800B14D8, 0, &D_B101C300_end - &D_B101C300, (u32)&D_B101C300);
    func_8000CD34(&D_800B0AD0, 0, &D_B12F77C0_end - &D_B12F77C0, (u32)&D_B12F77C0);
    func_8000CD34(&D_800B1958, 0, &D_B12FA240_end - &D_B12FA240, (u32)&D_B12FA240);
    func_8000CD34(&D_800B1308, 0, &D_B1304DC0_end - &D_B1304DC0, (u32)&D_B1304DC0);
}
