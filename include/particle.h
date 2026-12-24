#ifndef PARTICLE_H
#define PARTICLE_H

// Particles: an emitter and its list of particles, both from pools (pool.c).
#include "common.h"
#include "obj.h"

struct Inst;

typedef struct PoolG {          // 0x2C bytes
    s32 unk0;                   // kind (-1: free, 0: not shown)
    Vec3f pos;
    Vec3f vel;
    f32 unk1C;                  // age
    f32 unk20;                  // life
    f32 unk24;                  // size
    struct PoolG *next;
} PoolG;

typedef struct PoolF {          // 0x80 bytes
    s32 unk0;
    s32 unk4;                   // particle count
    PoolG *unk8;                // and the first one
    u16 unkC;                   // new: its first step is skipped
    Obj unk10;                  // finds the ground under each particle in turn
    struct PoolF *next;
} PoolF;

// How a kind of particle moves (D_800A7574[]).
typedef struct ParticleKind {
    s32 kind;
    s32 bounced;                // the kind it turns into on the ground (0: it's gone)
    f32 gravity;
    f32 drag;                   // what is left of the speed after a frame
    f32 bounce;                 // speed taken off along the ground's normal (1: it slides; < 0: no ground test)
} ParticleKind;

typedef char ParticleKind_size_check[(sizeof(ParticleKind) == 0x14) ? 1 : -1];
typedef char PoolG_size_check[(sizeof(PoolG) == 0x2C) ? 1 : -1];
typedef char PoolF_size_check[(sizeof(PoolF) == 0x80) ? 1 : -1];

extern PoolF *D_800A7570;       // the emitters in use
extern ParticleKind D_800A7574[];

void func_80077A3C(PoolF *f);                   // moves an emitter's particles
void func_80077C34(PoolF *f, s32 view);         // draws them

// Effects (particle.c). few: fewer particles, or none.
s32 func_800784B4(struct Inst *inst);           // near enough to a view to be worth it
void func_80078588(Vec3f *pos, Vec3f *vel, Vec3f *normal, u16 few);
void func_800786A8(Vec3f *pos, Vec3f *vel, Vec3f *normal, s32 surface, u16 few);
void func_8007880C(Vec3f *pos, Vec3f *vel, Vec3f *normal, s32 surface, u16 few);
void func_800789F4(Vec3f *pos, Vec3f *vel, Vec3f *normal, u16 few);
void func_80078B34(Vec3f *pos, Vec3f *vel, Vec3f *normal, u16 few);
void func_80078C5C(Vec3f *pos, Vec3f *vel, Vec3f *normal, s32 surface, u16 few);
PoolF *func_80078E0C(void);
PoolF *func_80078EF0(void);

#endif
