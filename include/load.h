#ifndef LOAD_H
#define LOAD_H

// The ROM loader (load.c) and the types of the files it loads at start-up.
#include "common.h"

typedef struct TexHdrEnt {
    s32 a;
    s32 b;
    s32 c;
} TexHdrEnt;

typedef struct TexHdr {
    u8 pad0[0xC];
    u16 unkC;
    u16 unkE;
    TexHdrEnt e[1];
} TexHdr;

// Where something is placed on the track.
typedef struct SpawnPoint {
    Vec3f pos;
    f32 kind;
} SpawnPoint;

typedef struct SpawnList {
    s32 count;
    SpawnPoint points[1];
} SpawnList;

extern TexHdr *D_800B1574;
extern SpawnList *D_800B1308;
extern SpawnPoint *D_800A1800;     // D_800B1308's points
extern s32 D_800A1804;             // and how many

void func_8000CAC4(void);
// sprite.c passes 1 or 4 as the last argument, which look like LoadRequest flags; the function never reads it.
void func_8000CC70(void *dst, s32 size, u32 rom, u16 *done, u16 done_value, s32 unused);
void func_8000CD34(void *dst, s32 heap, s32 size, u32 rom);
void func_8000CEE0(void);

#endif
