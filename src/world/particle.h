#ifndef PARTICLE_H
#define PARTICLE_H

// Particles: an emitter and its list of particles, both from pools (pool.c).
#include "common.h"
#include "world/obj.h"

struct Inst;

#define EMITTER_POOL_SIZE 10
#define PARTICLE_POOL_SIZE 35

typedef struct Particle {   // 0x2C bytes
    s32 kind;               // PARTICLE_...
    Vec3f pos;
    Vec3f vel;
    f32 age;
    f32 life;
    f32 size;
    struct Particle *next;
} Particle;

typedef struct Emitter {    // 0x80 bytes
    s32 unused_kind;        // UNUSED: set to -1 while free, never read
    s32 count;
    Particle *particles;    // the first one
    u16 is_new;             // its first step is skipped
    Obj ground;             // finds the ground under each particle in turn
    struct Emitter *next;
} Emitter;

// How a kind of particle moves (s_particle_kinds[]).
typedef struct ParticleKind {
    s32 kind;                   // UNUSED: the entry's own index, never read
    s32 bounced;                // the kind it turns into on the ground (PARTICLE_HIDDEN: it's gone)
    f32 gravity;
    f32 drag;                   // what is left of the speed after a frame
    f32 bounce;                 // speed taken off along the ground's normal (1: it slides; < 0: no ground test)
} ParticleKind;

typedef char ParticleKind_size_check[(sizeof(ParticleKind) == 0x14) ? 1 : -1];
typedef char Particle_size_check[(sizeof(Particle) == 0x2C) ? 1 : -1];
typedef char Emitter_size_check[(sizeof(Emitter) == 0x80) ? 1 : -1];

extern Emitter *g_emitters;     // the emitters in use

void RR_emitterUpdate(Emitter *emitter);            // moves an emitter's particles
void RR_emitterDraw(Emitter *emitter, s32 view);    // draws them
s32 RR_instNearView(struct Inst *inst);             // near enough to a view to be worth it

// Effects. few: fewer particles, or none.
void RR_scrapeSparksAdd(Vec3f *pos, Vec3f *vel, Vec3f *normal, u16 few);
void RR_wheelSprayAdd(Vec3f *pos, Vec3f *vel, Vec3f *normal, s32 surface, u16 few);
void RR_slideDebrisAdd(Vec3f *pos, Vec3f *vel, Vec3f *normal, s32 surface, u16 few);
void RR_hitSparksAdd(Vec3f *pos, Vec3f *vel, Vec3f *normal, u16 few);
void RR_tireSmokeAdd(Vec3f *pos, Vec3f *vel, Vec3f *normal, u16 few);
void RR_hitDebrisAdd(Vec3f *pos, Vec3f *vel, Vec3f *normal, s32 surface, u16 few);
Emitter *RR_spraycanEffectNew(void);
Emitter *RR_tazerEffectNew(void);

#endif
