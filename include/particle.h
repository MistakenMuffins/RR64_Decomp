#ifndef PARTICLE_H
#define PARTICLE_H

// Particles: an emitter and its list of particles, both from pools (pool.c).
#include "common.h"

typedef struct PoolG {          // 0x2C bytes
    s32 unk0;                   // kind (-1: free, 0: not shown)
    Vec3f pos;
    Vec3f vel;
    f32 unk1C;                  // age
    f32 unk20;                  // life
    f32 unk24;
    struct PoolG *next;
} PoolG;

typedef struct PoolF {          // 0x80 bytes
    s32 unk0;
    s32 unk4;                   // particle count
    PoolG *unk8;                // and the first one
    u8 padC[0x7C - 0xC];
    struct PoolF *next;
} PoolF;

typedef char PoolG_size_check[(sizeof(PoolG) == 0x2C) ? 1 : -1];
typedef char PoolF_size_check[(sizeof(PoolF) == 0x80) ? 1 : -1];

#endif
