// The ROM loader (0x8000C720 - 0x8000D0B8): a thread that copies ROM data to RAM in 16 KB DMAs, so
// that the other threads can go on. Requests sit in a table of 32; their indexes go through a queue.
// Requests that nobody waits for are put off until no other request is left.
#include "common.h"
#include "ultra.h"
#include "core/heap.h"
#include "core/load.h"
#include "world/spawn.h"

#define LOAD_REQUEST_COUNT 32
#define LOAD_DMA_SIZE 0x4000    // the most that is copied at a time

// LoadRequest.flags.
#define LOAD_WAIT 0x1           // the caller waits for the load
#define LOAD_FIRST 0x5          // any of these puts a request before the others; nothing sets 0x4

typedef struct LoadRequest {
    s32 unused_1;           // UNUSED: always 0, never read
    u16 unused_2;           // UNUSED: always 1, never read
    u16 flags;              // LOAD_ bits
    void *dst;
    u32 rom;
    u32 size;
    u16 *done;              // set to done_value when the load is over
    u16 done_value;
} LoadRequest; // 0x1C

static u16 s_load_free_count = LOAD_REQUEST_COUNT;              // number of free requests
static u16 s_load_late_read = 0;                // put-off requests: next to read
static u16 s_load_late_write = 0;               // and next to write

ModelObj *g_weapon_anim_file;
static u64 s_load_stack[0x100];
RouteList *g_route_list;
static OSMesg s_load_dma_buf[1];
TrackRoads *g_track_roads;
static OSMesg s_load_request_buf[8];
SpawnList *g_spawn_list;
static OSThread s_load_thread;
OSMesgQueue g_load_async_done_queue;
ModelObj *g_speedometer_file;
ModelObj *g_rider_anim_file;
FontImage *g_font_image_medium;
FontImage *g_font_image_small;
FontImage *g_font_image_large;
FontImage *g_font_image_large_2;
FontImage *g_font_image_large_3;
static OSMesg s_load_async_done_buf[8];
static OSMesgQueue s_load_done_queue;           // loads done that the caller waits for
static u16 s_load_late_requests[LOAD_REQUEST_COUNT];    // put-off requests
static s32 s_unused_800B1570;                   // UNUSED: never read or set
SkinFile *g_skin_file;
static s32 s_unused_800B1578;                   // UNUSED: never read or set
static OSMesg s_load_done_buf[1];
static u16 s_load_free_requests[LOAD_REQUEST_COUNT];
static LoadRequest s_load_requests[LOAD_REQUEST_COUNT];
static OSMesgQueue s_load_dma_queue;            // DMA done
ModelObj *g_weapon_model_file;
static OSMesgQueue s_load_request_queue;        // requests for the loader thread

// Cartridge addresses of the start-up files (scalar u8: see -G1 in tools/egcs_cc.sh).
extern u8 s_routes_rom;
extern u8 s_rider_anims_rom_end;
extern u8 s_decal_models_rom;
extern u8 s_decal_models_rom_end;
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
extern u8 s_spawn_points_rom_end;

// Takes a free request from the end of the list of free ones and returns its index in s_load_requests. Interrupts are
// off meanwhile, because several threads load. Doesn't check whether there is one left.
u16 RR_loadRequestAlloc(void) {
    u32 mask = osSetIntMask(1);
    u16 request = s_load_free_requests[--s_load_free_count];

    osSetIntMask(mask);
    return request;
}

// Puts a request back at the end of the list of free ones, with interrupts off.
void RR_loadRequestFree(u16 request) {
    u32 mask = osSetIntMask(1);

    s_load_free_requests[s_load_free_count++] = request;
    osSetIntMask(mask);
}

// The loader thread: for ever takes a request, copies its data from the cartridge and tells whoever waits for it.
// Requests that nobody waits for go into a ring of put-off ones first; one is taken from there, the oldest, only when
// the queue has no urgent request. The data comes in pieces of at most 16 KB. For an urgent one the thread asks again
// and again whether a piece is there, so threads of a lower priority stand still; else it sleeps until then. At the end
// it sets *done, sends a message to the queue of the waiting or of the other requests, and gives the request back.
// UNUSED: arg (never read)
void RR_loadThread(void *arg) {
    OSIoMesg io;
    OSMesg msg;
    u16 request;
    u32 rom;
    u32 size;
    u32 chunk;
    u8 *dst;

    for (;;) {
        // Which request is next? One that somebody waits for, else the oldest of the put-off ones.
        if (s_load_late_read == s_load_late_write) {
            osRecvMesg(&s_load_request_queue, &msg, OS_MESG_BLOCK);
            request = (u32)msg;
            if (!(s_load_requests[request].flags & LOAD_FIRST)) {
                s_load_late_requests[s_load_late_write++] = request;
                s_load_late_write %= LOAD_REQUEST_COUNT;
            }
        } else {
            request = s_load_late_requests[s_load_late_read];
        }
        if (!(s_load_requests[request].flags & LOAD_FIRST)) {
            while (osRecvMesg(&s_load_request_queue, &msg, OS_MESG_NOBLOCK) == 0) {
                request = (u32)msg;
                if (s_load_requests[request].flags & LOAD_FIRST) {
                    break;
                }
                s_load_late_requests[s_load_late_write++] = request;
                s_load_late_write %= LOAD_REQUEST_COUNT;
            }
            if (!(s_load_requests[request].flags & LOAD_FIRST)) {
                request = s_load_late_requests[s_load_late_read++];
                s_load_late_read %= LOAD_REQUEST_COUNT;
            }
        }
        // Copy it, a piece at a time.
        rom = s_load_requests[request].rom;
        dst = s_load_requests[request].dst;
        size = s_load_requests[request].size;
        while (size != 0) {
            chunk = size;
            if (chunk > LOAD_DMA_SIZE) {
                chunk = LOAD_DMA_SIZE;
            }
            osInvalDCache(dst, chunk);
            osPiStartDma(&io, 0, 0, rom, dst, chunk, &s_load_dma_queue);
            if (s_load_requests[request].flags & LOAD_WAIT) {
                while (osRecvMesg(&s_load_dma_queue, NULL, OS_MESG_NOBLOCK) != 0) {
                }
            } else {
                osRecvMesg(&s_load_dma_queue, NULL, OS_MESG_BLOCK);
            }
            rom += chunk;
            size -= chunk;
            dst += chunk;
        }
        // Tell that it is done.
        if (s_load_requests[request].done != NULL) {
            *s_load_requests[request].done = s_load_requests[request].done_value;
        }
        if (s_load_requests[request].flags & LOAD_WAIT) {
            osSendMesg(&s_load_done_queue, &msg, OS_MESG_BLOCK);
        } else {
            osSendMesg(&g_load_async_done_queue, &msg, OS_MESG_NOBLOCK);
        }
        RR_loadRequestFree(request);
    }
}

// Starts the loader, once at start-up: puts all requests into the list of free ones, empties the ring of put-off ones,
// makes the message queues and starts the thread, with a higher priority than the game thread.
void RR_loadInit(void) {
    u16 i;

    for (i = 0; i < LOAD_REQUEST_COUNT; i++) {
        s_load_free_requests[i] = i;
    }
    s_load_free_count = LOAD_REQUEST_COUNT;
    s_load_late_read = 0;
    s_load_late_write = 0;
    osCreateMesgQueue(&g_load_async_done_queue, s_load_async_done_buf, 8);
    osCreateMesgQueue(&s_load_done_queue, s_load_done_buf, 1);
    osCreateMesgQueue(&s_load_request_queue, s_load_request_buf, 8);
    osCreateMesgQueue(&s_load_dma_queue, s_load_dma_buf, 1);
    osCreateThread(&s_load_thread, 0x19, RR_loadThread, NULL, &s_load_stack[0x100], 0x2A);
    osStartThread(&s_load_thread);
}

// Copies size bytes from the cartridge address rom to dst and waits for it: fills a request, sends its index to the
// loader thread and sleeps until that says it is done.
// UNUSED: nothing calls it
void RR_loadRom(void *dst, s32 size, u32 rom) {
    u16 request = RR_loadRequestAlloc();

    s_load_requests[request].unused_1 = 0;
    s_load_requests[request].unused_2 = 1;
    s_load_requests[request].flags = LOAD_WAIT;
    s_load_requests[request].dst = dst;
    s_load_requests[request].rom = rom;
    s_load_requests[request].size = size;
    s_load_requests[request].done = NULL;
    s_load_requests[request].done_value = 0;
    osSendMesg(&s_load_request_queue, (OSMesg)(u32)request, OS_MESG_BLOCK);
    osRecvMesg(&s_load_done_queue, NULL, OS_MESG_BLOCK);
}

// RR_loadRom that also sets *done to done_value at the end (done can be NULL). For the pixels and palettes of streamed
// sprites. In spite of the name it waits as well.
// UNUSED: unused (never read; sprite.c passes 1 or 4, which look like LoadRequest flags)
void RR_loadRomNotify(void *dst, s32 size, u32 rom, u16 *done, u16 done_value, s32 unused) {
    u16 request = RR_loadRequestAlloc();

    s_load_requests[request].unused_1 = 0;
    s_load_requests[request].unused_2 = 1;
    s_load_requests[request].flags = LOAD_WAIT;
    s_load_requests[request].dst = dst;
    s_load_requests[request].rom = rom;
    s_load_requests[request].size = size;
    s_load_requests[request].done = done;
    s_load_requests[request].done_value = done_value;
    osSendMesg(&s_load_request_queue, (OSMesg)(u32)request, OS_MESG_BLOCK);
    osRecvMesg(&s_load_done_queue, NULL, OS_MESG_BLOCK);
}

// Loads a file into new memory and waits for it: allocates size bytes, rounded up to a multiple of 16, from heap,
// stores the address in *dst and has the loader thread fill them from the cartridge address rom.
void RR_loadAlloc(void *dst, s32 heap, s32 size, u32 rom) {
    u32 padded_size = ((u32)(size + 15) >> 4) << 4;
    u16 request = RR_loadRequestAlloc();

    *(void **)dst = RR_heapAlloc(heap, padded_size);
    s_load_requests[request].unused_1 = 0;
    s_load_requests[request].unused_2 = 1;
    s_load_requests[request].flags = LOAD_WAIT;
    s_load_requests[request].dst = *(void **)dst;
    s_load_requests[request].rom = rom;
    s_load_requests[request].size = padded_size;
    s_load_requests[request].done = NULL;
    s_load_requests[request].done_value = 0;
    osSendMesg(&s_load_request_queue, (OSMesg)(u32)request, OS_MESG_BLOCK);
    osRecvMesg(&s_load_done_queue, NULL, OS_MESG_BLOCK);
}

// RR_loadAlloc without the waiting, for the track's cells while the race goes on: *dst is set at once, but the data is
// only there when a message comes in g_load_async_done_queue.
void RR_loadAllocAsync(void *dst, s32 heap, s32 size, u32 rom) {
    u32 padded_size = ((u32)(size + 15) >> 4) << 4;
    u16 request = RR_loadRequestAlloc();

    *(void **)dst = RR_heapAlloc(heap, padded_size);
    s_load_requests[request].unused_1 = 0;
    s_load_requests[request].unused_2 = 1;
    s_load_requests[request].flags = 0;
    s_load_requests[request].dst = *(void **)dst;
    s_load_requests[request].rom = rom;
    s_load_requests[request].size = padded_size;
    s_load_requests[request].done = NULL;
    s_load_requests[request].done_value = 0;
    osSendMesg(&s_load_request_queue, (OSMesg)(u32)request, OS_MESG_BLOCK);
}

// Loads the files that stay in memory all the time, one after the other: routes, animations, decals, fonts,
// speedometer, weapons, spawn points. Of the skin file only the first 16 bytes, which say how long its list is
// (RR_skinFileInit).
void RR_loadStartupFiles(void) {
    RR_loadAlloc(&g_route_list, HEAP_GENERAL, 0x1E00, (u32)&s_routes_rom);
    RR_loadAlloc(&g_rider_anim_file, HEAP_GENERAL, &s_rider_anims_rom_end - &g_rider_anims_rom,
                 (u32)&g_rider_anims_rom);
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
