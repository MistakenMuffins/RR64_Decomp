// The game thread (0x8005AC00 - 0x8005AED4): sets up the heaps for 4 or 8 MB of memory and every
// subsystem, then runs RR_gameFrame forever.
#include "common.h"
#include "sched.h"
#include "sound.h"
#include "sprite.h"

struct HeapBlock;

extern u32 osMemSize;
extern u16 g_low_memory;
extern OSMesgQueue D_800AC620;      // PI DMA done
extern OSMesg D_800AC660[1];
extern f32 D_800A4FE8;
extern f32 g_draw_distance;
extern SpriteBank *g_ui_sprites;
extern void *D_800B12D8;
extern Music g_music;
extern Song D_800A4840[];
// ROM addresses of the UI sprite bank: header, then pixels and palettes.
extern u8 D_B1E08690[];
extern u8 D_B1E08690_end[];
extern u8 D_B1E0A7B0[];
extern u8 D_B1F662B0[];

void osViBlack(s32 active);
void RR_heapResetAll(void);
void RR_heapInit(s32 heap, struct HeapBlock *base, s32 size, s32 align);
void RR_audioInit(void);
void RR_memLayoutInit(u16 hires);
void func_8000A060(void);
void RR_spriteLoadsReset(void);
SpriteBank *RR_spriteBankLoad(u32 start, u32 end, u32 data, u32 data_end, u16 streamed);
void func_8007A3E8(void);
void func_8007A930(void);
void func_8000CEE0(void);
void func_8000B6FC(void);
void func_800698E4(void *p);
void RR_nodePoolInit(void);
void func_80047EB8(void);
void func_80079950(void);
void RR_mathInit(void);
void RR_instPoolInit(void);
void func_8000FB90(f32 x);
void RR_gameFrame(void);

#define LOW_MEMORY (osMemSize <= 0x400000)

void RR_gameThreadEntry(void *arg) {
    if (LOW_MEMORY) {
        g_low_memory = 1;
    } else {
        g_low_memory = 0;
    }
    osCreateMesgQueue(&D_800AC620, D_800AC660, 1);
    RR_heapResetAll();
    if (LOW_MEMORY) {
        RR_heapInit(0, (struct HeapBlock *)0x800EA000, 0x1E8000, 64);
    } else {
        RR_heapInit(0, (struct HeapBlock *)0x80100000, 0x460000, 64);
    }
    RR_audioInit();
    if (LOW_MEMORY) {
        D_800A4FE8 = 450.0f;
        g_draw_distance = 499.0f;
        RR_heapInit(5, (struct HeapBlock *)0x802D2000, 0x52000, 64);
        RR_heapInit(1, (struct HeapBlock *)0x80324000, 0x86000, 8);
        RR_heapInit(2, (struct HeapBlock *)0x803AA000, 0x18000, 8);
        RR_heapInit(3, (struct HeapBlock *)0x803C2000, 0x34000, 64);
        RR_heapInit(4, (struct HeapBlock *)0x803F6000, 0xA000, 8);
        RR_memLayoutInit(0);
    } else {
        D_800A4FE8 = 450.0f;
        g_draw_distance = 900.0f;
        RR_heapInit(5, (struct HeapBlock *)0x80560000, 0xB0000, 64);
        RR_heapInit(1, (struct HeapBlock *)0x80610000, 0x100000, 8);
        RR_heapInit(2, (struct HeapBlock *)0x80710000, 0x20000, 8);
        RR_heapInit(3, (struct HeapBlock *)0x80730000, 0xB0000, 64);
        RR_heapInit(4, (struct HeapBlock *)0x807E0000, 0x20000, 8);
        RR_memLayoutInit(1);
    }
    func_8000A060();
    osViBlack(1);
    RR_spriteLoadsReset();
    func_8007A3E8();
    func_8007A930();
    func_8000CEE0();
    g_ui_sprites = RR_spriteBankLoad((u32)D_B1E08690, (u32)D_B1E08690_end, (u32)D_B1E0A7B0, (u32)D_B1F662B0, 1);
    func_8000B6FC();
    func_800698E4(D_800B12D8);
    RR_nodePoolInit();
    func_80047EB8();
    func_80079950();
    RR_mathInit();
    RR_instPoolInit();
    RR_soundEventPoolInit();
    g_sound_events = RR_soundEventListInit();
    RR_musicInit(&g_music, D_800A4840);
    RR_musicPlay();
    func_8000FB90(1.0f);
    while (1) {
        RR_gameFrame();
    }
}
