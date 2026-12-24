// The game thread (0x8005AC00 - 0x8005AED4): sets up the heaps for 4 or 8 MB of memory and every
// subsystem, then runs RR_gameFrame forever.
#include "common.h"
#include "ultra.h"
#include "ai/route.h"
#include "audio/audio.h"
#include "audio/sound.h"
#include "core/game.h"
#include "core/game_thread.h"
#include "core/heap.h"
#include "core/load.h"
#include "core/mem_layout.h"
#include "core/pad.h"
#include "gfx/camera.h"
#include "gfx/inst.h"
#include "gfx/model.h"
#include "gfx/node.h"
#include "gfx/sprite.h"
#include "gfx/video.h"
#include "world/decal.h"
#include "world/link.h"
#include "world/spawn.h"
#include "world/world.h"

static s32 s_unused_800A4F20 = 0;       // UNUSED: never read or set
s32 g_split_screen = SPLIT_SCREEN_1_VIEW;
u16 g_low_memory = 0;

// The video memory (RR_memLayoutInit).
void *g_rsp_output_end;
void *g_rsp_stack;                      // the graphics microcode's matrix stack
u8 *g_rsp_output;                       // its output buffer
static s32 s_unused_800D685C;           // UNUSED: nothing uses these 4 bytes
void *g_z_buffer;
static s32 s_unused_800D6864;           // UNUSED: the same
void *g_frame_buffers[2];
SpriteBank *g_ui_sprites;

// ROM addresses of the UI sprite bank: header, then pixels and palettes.
extern u8 s_ui_sprites_rom[];
extern u8 s_ui_sprites_rom_header_end[];
extern u8 s_ui_sprites_rom_data[];
extern u8 s_ui_sprites_rom_end[];

#define LOW_MEMORY (osMemSize <= 0x400000)     // 4 MB: no expansion pak

// The game thread: sets everything up, then runs the game frame by frame and never returns.
// 1. Looks whether there is an expansion pak (more than 4 MB) and makes the six heaps, larger with one. They are at
//    fixed addresses, one after the other up to the end of the memory. With 4 MB the draw distance is shorter as well.
// 2. The sound, the frame buffers and pools (RR_memLayoutInit), and the video, which stays black for now.
// 3. Loads the files that always stay in memory, then sets up what needs them: controllers, routes, models, music.
// UNUSED: arg (never read)
void RR_gameThreadEntry(void *arg) {
    if (LOW_MEMORY) {
        g_low_memory = 1;
    } else {
        g_low_memory = 0;
    }
    osCreateMesgQueue(&g_pi_dma_queue, g_pi_dma_msgs, 1);
    RR_heapResetAll();
    if (LOW_MEMORY) {
        RR_heapInit(HEAP_GENERAL, (HeapBlock *)0x800EA000, 0x1E8000, 64);
    } else {
        RR_heapInit(HEAP_GENERAL, (HeapBlock *)0x80100000, 0x460000, 64);
    }
    RR_audioInit();
    if (LOW_MEMORY) {
        g_draw_distance_min = 450.0f;
        g_draw_distance = 499.0f;
        RR_heapInit(HEAP_MODELS, (HeapBlock *)0x802D2000, 0x52000, 64);
        RR_heapInit(HEAP_CELLS, (HeapBlock *)0x80324000, 0x86000, 8);
        RR_heapInit(HEAP_CELL_LISTS, (HeapBlock *)0x803AA000, 0x18000, 8);
        RR_heapInit(HEAP_TEXTURES, (HeapBlock *)0x803C2000, 0x34000, 64);
        RR_heapInit(HEAP_SCENERY, (HeapBlock *)0x803F6000, 0xA000, 8);
        RR_memLayoutInit(0);
    } else {
        g_draw_distance_min = 450.0f;
        g_draw_distance = 900.0f;
        RR_heapInit(HEAP_MODELS, (HeapBlock *)0x80560000, 0xB0000, 64);
        RR_heapInit(HEAP_CELLS, (HeapBlock *)0x80610000, 0x100000, 8);
        RR_heapInit(HEAP_CELL_LISTS, (HeapBlock *)0x80710000, 0x20000, 8);
        RR_heapInit(HEAP_TEXTURES, (HeapBlock *)0x80730000, 0xB0000, 64);
        RR_heapInit(HEAP_SCENERY, (HeapBlock *)0x807E0000, 0x20000, 8);
        RR_memLayoutInit(1);
    }
    RR_videoInit();
    osViBlack(1);
    RR_spriteLoadsReset();
    RR_worldInit();
    RR_sceneryInit();
    RR_loadStartupFiles();
    g_ui_sprites = RR_spriteBankLoad((u32)s_ui_sprites_rom, (u32)s_ui_sprites_rom_header_end,
                                     (u32)s_ui_sprites_rom_data, (u32)s_ui_sprites_rom_end, 1);
    RR_padInit();
    RR_routesInit(g_route_list);
    RR_nodePoolInit();
    RR_modelsInit();
    RR_decalPoolInit();
    RR_mathInit();
    RR_instPoolInit();
    RR_soundEventPoolInit();
    g_sound_events = RR_soundEventListInit();
    RR_musicInit(&g_music, g_songs);
    RR_musicPlay();
    RR_orthoInit(1.0f);
    while (1) {
        RR_gameFrame();
    }
}
