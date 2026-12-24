// The game thread (0x8005AC00 - 0x8005AED4): sets up the heaps for 4 or 8 MB of memory and every
// subsystem, then runs RR_gameFrame forever.
#include "common.h"
#include "heap.h"
#include "load.h"
#include "model.h"
#include "pad.h"
#include "path.h"
#include "sched.h"
#include "sound.h"
#include "sprite.h"
#include "video.h"
#include "world.h"

extern u32 osMemSize;
extern u16 g_low_memory;
extern OSMesgQueue g_pi_dma_queue;      // PI DMA done
extern OSMesg s_pi_dma_msgs[1];
extern f32 g_draw_distance_min;
extern f32 g_draw_distance;
extern SpriteBank *g_ui_sprites;
extern Music s_music;
extern Song s_songs[];
// ROM addresses of the UI sprite bank: header, then pixels and palettes.
extern u8 s_ui_sprites_rom[];
extern u8 s_ui_sprites_rom_header_end[];
extern u8 s_ui_sprites_rom_data[];
extern u8 s_ui_sprites_rom_end[];

void osViBlack(s32 active);
void RR_heapResetAll(void);
void RR_heapInit(s32 heap, HeapBlock *base, s32 size, s32 align);
void RR_audioInit(void);
void RR_memLayoutInit(u16 hires);
void RR_spriteLoadsReset(void);
SpriteBank *RR_spriteBankLoad(u32 start, u32 end, u32 data, u32 data_end, u16 streamed);
void RR_routesInit(RouteList *p);
void RR_nodePoolInit(void);
void RR_modelsInit(void);
void RR_decalPoolInit(void);
void RR_mathInit(void);
void RR_instPoolInit(void);
void RR_gameFrame(void);

#define LOW_MEMORY (osMemSize <= 0x400000)

void RR_gameThreadEntry(void *arg) {
    if (LOW_MEMORY) {
        g_low_memory = 1;
    } else {
        g_low_memory = 0;
    }
    osCreateMesgQueue(&g_pi_dma_queue, s_pi_dma_msgs, 1);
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
    g_ui_sprites = RR_spriteBankLoad((u32)s_ui_sprites_rom, (u32)s_ui_sprites_rom_header_end, (u32)s_ui_sprites_rom_data, (u32)s_ui_sprites_rom_end, 1);
    RR_padInit();
    RR_routesInit(g_route_list);
    RR_nodePoolInit();
    RR_modelsInit();
    RR_decalPoolInit();
    RR_mathInit();
    RR_instPoolInit();
    RR_soundEventPoolInit();
    g_sound_events = RR_soundEventListInit();
    RR_musicInit(&s_music, s_songs);
    RR_musicPlay();
    RR_orthoInit(1.0f);
    while (1) {
        RR_gameFrame();
    }
}
