// The ROM loader (0x8000C720 - 0x8000D0B8): a thread that copies ROM data to RAM in 16 KB DMAs, so
// that the other threads can go on. Requests sit in a table of 32; their indexes go through a queue.
// Requests that nobody waits for are put off until no other request is left.
#include "common.h"
#include "font.h"
#include "load.h"
#include "path.h"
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

extern u16 s_load_free_count;              // number of free requests
extern u16 s_load_late_read;              // put-off requests: next to read
extern u16 s_load_late_write;              // and next to write
extern u64 s_load_stack[0x100];
extern OSMesg s_load_dma_buf[1];
extern OSMesg s_load_request_buf[8];
extern OSThread s_load_thread;
extern OSMesgQueue g_load_async_done_queue;      // loads done that nobody waited for
extern OSMesg s_load_async_done_buf[8];
extern OSMesgQueue s_load_done_queue;      // loads done that the caller waits for
extern u16 s_load_late_requests[32];          // put-off requests
extern OSMesg s_load_done_buf[1];
extern u16 s_load_free_requests[32];
extern LoadRequest s_load_requests[32];
extern OSMesgQueue s_load_dma_queue;      // DMA done
extern OSMesgQueue s_load_request_queue;      // requests for the loader thread

// Where the start-up files are kept.
extern ModelObj *g_weapon_anim_file;
extern ModelObj *g_speedometer_file;
extern ModelObj *g_rider_anim_file;
extern ModelObj *g_weapon_model_file;
extern ModelObj *g_decal_model_file;

// Cartridge addresses of the start-up files (scalar u8: see -G1 in tools/egcs_cc.sh).
extern u8 s_routes_rom;
extern u8 s_rider_anims_rom;
extern u8 s_rider_anims_rom_end;
extern u8 s_decal_models_rom;
extern u8 s_decal_models_rom_end;
extern u8 g_skins_rom;
extern u8 s_font_medium_rom;
extern u8 s_font_medium_rom_end;
extern u8 s_font_small_rom;
extern u8 s_font_small_rom_end;
extern u8 s_font_large_rom;
extern u8 s_font_large_rom_end;
extern u8 s_font_large_2_rom;
extern u8 s_font_large_2_rom_end;
extern u8 s_font_large_3_rom;
extern u8 s_font_large_3_rom_end;
extern u8 s_speedometer_rom;
extern u8 s_speedometer_rom_end;
extern u8 s_weapon_anims_rom;
extern u8 s_weapon_anims_rom_end;
extern u8 s_weapon_models_rom;
extern u8 s_weapon_models_rom_end;
extern u8 g_spawn_points_rom;
extern u8 s_spawn_points_rom_end;

void osInvalDCache(void *p, s32 n);
s32 osPiStartDma(OSIoMesg *io, s32 pri, s32 dir, u32 rom, void *ram, u32 size, OSMesgQueue *mq);
void osCreateThread(OSThread *t, s32 id, void (*entry)(void *), void *arg, void *sp, s32 pri);
void osStartThread(OSThread *t);
void *RR_heapAlloc(s32 heap, u32 size);

// Takes a free request.
u16 RR_loadRequestAlloc(void) {
    u32 mask = osSetIntMask(1);
    u16 i = s_load_free_requests[--s_load_free_count];

    osSetIntMask(mask);
    return i;
}

// Gives a request back.
void RR_loadRequestFree(u16 i) {
    u32 mask = osSetIntMask(1);

    s_load_free_requests[s_load_free_count++] = i;
    osSetIntMask(mask);
}

// The loader thread.
void RR_loadThread(void *arg) {
    OSIoMesg io;
    OSMesg msg;
    u16 i;
    u32 rom;
    u32 size;
    u32 n;
    u8 *dst;

    for (;;) {
        if (s_load_late_read == s_load_late_write) {
            osRecvMesg(&s_load_request_queue, &msg, OS_MESG_BLOCK);
            i = (u32)msg;
            if (!(s_load_requests[i].flags & LOAD_FIRST)) {
                s_load_late_requests[s_load_late_write++] = i;
                s_load_late_write %= 32;
            }
        } else {
            i = s_load_late_requests[s_load_late_read];
        }
        if (!(s_load_requests[i].flags & LOAD_FIRST)) {
            while (osRecvMesg(&s_load_request_queue, &msg, OS_MESG_NOBLOCK) == 0) {
                i = (u32)msg;
                if (s_load_requests[i].flags & LOAD_FIRST) {
                    break;
                }
                s_load_late_requests[s_load_late_write++] = i;
                s_load_late_write %= 32;
            }
            if (!(s_load_requests[i].flags & LOAD_FIRST)) {
                i = s_load_late_requests[s_load_late_read++];
                s_load_late_read %= 32;
            }
        }
        rom = s_load_requests[i].rom;
        dst = s_load_requests[i].dst;
        size = s_load_requests[i].size;
        while (size != 0) {
            n = size;
            if (n > 0x4000) {
                n = 0x4000;
            }
            osInvalDCache(dst, n);
            osPiStartDma(&io, 0, 0, rom, dst, n, &s_load_dma_queue);
            if (s_load_requests[i].flags & LOAD_WAIT) {
                while (osRecvMesg(&s_load_dma_queue, NULL, OS_MESG_NOBLOCK) != 0) {
                }
            } else {
                osRecvMesg(&s_load_dma_queue, NULL, OS_MESG_BLOCK);
            }
            rom += n;
            size -= n;
            dst += n;
        }
        if (s_load_requests[i].done != NULL) {
            *s_load_requests[i].done = s_load_requests[i].done_value;
        }
        if (s_load_requests[i].flags & LOAD_WAIT) {
            osSendMesg(&s_load_done_queue, &msg, OS_MESG_BLOCK);
        } else {
            osSendMesg(&g_load_async_done_queue, &msg, OS_MESG_NOBLOCK);
        }
        RR_loadRequestFree(i);
    }
}

// Starts the loader.
void RR_loadInit(void) {
    u16 i;

    for (i = 0; i < 32; i++) {
        s_load_free_requests[i] = i;
    }
    s_load_free_count = 32;
    s_load_late_read = 0;
    s_load_late_write = 0;
    osCreateMesgQueue(&g_load_async_done_queue, s_load_async_done_buf, 8);
    osCreateMesgQueue(&s_load_done_queue, s_load_done_buf, 1);
    osCreateMesgQueue(&s_load_request_queue, s_load_request_buf, 8);
    osCreateMesgQueue(&s_load_dma_queue, s_load_dma_buf, 1);
    osCreateThread(&s_load_thread, 0x19, RR_loadThread, NULL, &s_load_stack[0x100], 0x2A);
    osStartThread(&s_load_thread);
}

// Copies size bytes from ROM to dst and waits for it.
void RR_loadRom(void *dst, s32 size, u32 rom) {
    u16 i = RR_loadRequestAlloc();

    s_load_requests[i].unk0 = 0;
    s_load_requests[i].unk4 = 1;
    s_load_requests[i].flags = LOAD_WAIT;
    s_load_requests[i].dst = dst;
    s_load_requests[i].rom = rom;
    s_load_requests[i].size = size;
    s_load_requests[i].done = NULL;
    s_load_requests[i].done_value = 0;
    osSendMesg(&s_load_request_queue, (OSMesg)(u32)i, OS_MESG_BLOCK);
    osRecvMesg(&s_load_done_queue, NULL, OS_MESG_BLOCK);
}

// The same, and sets *done to done_value at the end.
void RR_loadRomNotify(void *dst, s32 size, u32 rom, u16 *done, u16 done_value, s32 unused) {
    u16 i = RR_loadRequestAlloc();

    s_load_requests[i].unk0 = 0;
    s_load_requests[i].unk4 = 1;
    s_load_requests[i].flags = LOAD_WAIT;
    s_load_requests[i].dst = dst;
    s_load_requests[i].rom = rom;
    s_load_requests[i].size = size;
    s_load_requests[i].done = done;
    s_load_requests[i].done_value = done_value;
    osSendMesg(&s_load_request_queue, (OSMesg)(u32)i, OS_MESG_BLOCK);
    osRecvMesg(&s_load_done_queue, NULL, OS_MESG_BLOCK);
}

// Allocates size bytes from heap, stores the address in *dst, fills them from ROM and waits for it.
void RR_loadAlloc(void *dst, s32 heap, s32 size, u32 rom) {
    u32 n = ((u32)(size + 15) >> 4) << 4;
    u16 i = RR_loadRequestAlloc();

    *(void **)dst = RR_heapAlloc(heap, n);
    s_load_requests[i].unk0 = 0;
    s_load_requests[i].unk4 = 1;
    s_load_requests[i].flags = LOAD_WAIT;
    s_load_requests[i].dst = *(void **)dst;
    s_load_requests[i].rom = rom;
    s_load_requests[i].size = n;
    s_load_requests[i].done = NULL;
    s_load_requests[i].done_value = 0;
    osSendMesg(&s_load_request_queue, (OSMesg)(u32)i, OS_MESG_BLOCK);
    osRecvMesg(&s_load_done_queue, NULL, OS_MESG_BLOCK);
}

// The same, but goes on without waiting.
void RR_loadAllocAsync(void *dst, s32 heap, s32 size, u32 rom) {
    u32 n = ((u32)(size + 15) >> 4) << 4;
    u16 i = RR_loadRequestAlloc();

    *(void **)dst = RR_heapAlloc(heap, n);
    s_load_requests[i].unk0 = 0;
    s_load_requests[i].unk4 = 1;
    s_load_requests[i].flags = 0;
    s_load_requests[i].dst = *(void **)dst;
    s_load_requests[i].rom = rom;
    s_load_requests[i].size = n;
    s_load_requests[i].done = NULL;
    s_load_requests[i].done_value = 0;
    osSendMesg(&s_load_request_queue, (OSMesg)(u32)i, OS_MESG_BLOCK);
}

// Loads the files that stay in memory all the time.
void RR_loadStartupFiles(void) {
    RR_loadAlloc(&g_route_list, HEAP_GENERAL, 0x1E00, (u32)&s_routes_rom);
    RR_loadAlloc(&g_rider_anim_file, HEAP_GENERAL, &s_rider_anims_rom_end - &s_rider_anims_rom,
                  (u32)&s_rider_anims_rom);
    RR_loadAlloc(&g_decal_model_file, HEAP_GENERAL, &s_decal_models_rom_end - &s_decal_models_rom,
                  (u32)&s_decal_models_rom);
    RR_loadAlloc(&g_skin_file, HEAP_GENERAL, 0x10, (u32)&g_skins_rom);
    RR_loadAlloc(&g_font_image_medium, HEAP_GENERAL, &s_font_medium_rom_end - &s_font_medium_rom,
                  (u32)&s_font_medium_rom);
    RR_loadAlloc(&g_font_image_small, HEAP_GENERAL, &s_font_small_rom_end - &s_font_small_rom, (u32)&s_font_small_rom);
    RR_loadAlloc(&g_font_image_large, HEAP_GENERAL, &s_font_large_rom_end - &s_font_large_rom, (u32)&s_font_large_rom);
    RR_loadAlloc(&g_font_image_large_2, HEAP_GENERAL, &s_font_large_2_rom_end - &s_font_large_2_rom,
                  (u32)&s_font_large_2_rom);
    RR_loadAlloc(&g_font_image_large_3, HEAP_GENERAL, &s_font_large_3_rom_end - &s_font_large_3_rom,
                  (u32)&s_font_large_3_rom);
    RR_loadAlloc(&g_speedometer_file, HEAP_GENERAL, &s_speedometer_rom_end - &s_speedometer_rom,
                  (u32)&s_speedometer_rom);
    RR_loadAlloc(&g_weapon_anim_file, HEAP_GENERAL, &s_weapon_anims_rom_end - &s_weapon_anims_rom,
                  (u32)&s_weapon_anims_rom);
    RR_loadAlloc(&g_weapon_model_file, HEAP_GENERAL, &s_weapon_models_rom_end - &s_weapon_models_rom,
                  (u32)&s_weapon_models_rom);
    RR_loadAlloc(&g_spawn_list, HEAP_GENERAL, &s_spawn_points_rom_end - &g_spawn_points_rom, (u32)&g_spawn_points_rom);
}
