// Particles (0x80077780 - 0x80079130): sparks, dust and the like. Each emitter owns a few particles; they fly
// under gravity and drag, bounce off the ground and are drawn as sprites (particle.h, pool.c).
#include "common.h"
#include "core/game_thread.h"
#include "core/util.h"
#include "core/vec.h"
#include "gfx/camera.h"
#include "gfx/inst.h"
#include "gfx/sprite.h"
#include "gfx/video.h"
#include "physics/collide.h"
#include "world/obj.h"
#include "world/particle.h"
#include "world/pool.h"

Emitter *g_emitters = NULL;

static ParticleKind s_particle_kinds[14] = {
    // kind, what it turns into on the ground, gravity, drag, bounce
    {PARTICLE_HIDDEN,    0,                  0.0f,  0.0f,   -1.0f},
    {PARTICLE_CLOD,      PARTICLE_CLOD_PUFF, 14.0f, 0.99f,  1.5f},
    {PARTICLE_CLOD_PUFF, PARTICLE_CLOD_PUFF, 0.0f,  0.96f,  -1.0f},
    {PARTICLE_DUST,      PARTICLE_DUST,      0.0f,  0.96f,  -1.0f},
    {PARTICLE_SMOKE,     PARTICLE_SMOKE,     0.0f,  0.96f,  -1.0f},
    {PARTICLE_STONE,     0,                  7.0f,  0.97f,  1.0f},
    {PARTICLE_WATER,     0,                  10.0f, 0.98f,  1.0f},
    {PARTICLE_BARK,      PARTICLE_BARK,      14.0f, 0.99f,  1.5f},
    {8,                  8,                  14.0f, 0.99f,  1.5f},
    {PARTICLE_WOOD,      PARTICLE_WOOD,      0.0f,  0.99f,  -1.0f},
    {PARTICLE_GRASS,     PARTICLE_GRASS,     5.0f,  0.97f,  -1.0f},
    {PARTICLE_SPARK,     PARTICLE_SPARK,     0.0f,  0.99f,  -1.0f},
    {PARTICLE_SPRAY,     PARTICLE_SPRAY,     0.0f,  0.999f, -1.0f},
    {PARTICLE_TAZER,     PARTICLE_TAZER,     0.0f,  0.999f, -1.0f},
};

void RR_particleBounce(Particle *p, Emitter *f);

s32 RR_emitterInit(Emitter *f, s32 count, s32 kind) {
    Particle *p;
    s32 i;

    if (g_particle_used + count > 35) {
        f->particles = NULL;
        f->count = 0;
        return 0;
    }
    f->is_new = 1;
    f->count = count;
    f->particles = RR_particleAlloc();
    p = f->particles;
    for (i = 1; i < count; i++) {
        p->kind = kind;
        p->next = RR_particleAlloc();
        p = p->next;
    }
    p->kind = kind;
    p->next = NULL;
    RR_objInit(&f->ground);
    return 1;
}

void RR_emitterClear(Emitter *f) {
    Particle *p = f->particles;
    Particle *next;
    s32 i;

    for (i = 0; i < f->count; i++) {
        next = p->next;
        RR_particleFree(p);
        p = next;
    }
    f->count = 0;
    f->particles = NULL;
}

// Sends the particles off from pos: at vel plus speed (up to speed_rand more) within spread of dir.
void RR_emitterLaunch(Emitter *f, Vec3f *pos, Vec3f *vel, Vec3f *dir, f32 spread, f32 speed, f32 speed_rand,
                      f32 life, f32 life_rand, f32 size, f32 size_rand) {
    Particle *p = f->particles;
    Vec3f v;
    Vec3f d;
    Vec3f axis;
    s32 i;

    for (i = 0; i < f->count; i++) {
        RR_vec3Copy(pos, &p->pos);
        RR_vec3Copy(vel, &p->vel);
        axis.x = RR_rand01();
        axis.y = RR_rand01();
        axis.z = RR_rand01();
        RR_vec3Cross(dir, &axis, &axis);
        RR_vec3RotateAxis(dir, &d, &axis, RR_randF(spread));
        RR_vec3Scale(&d, &v, speed + RR_randF(speed_rand));
        RR_vec3Add(&p->vel, &v, &p->vel);
        p->life = life + RR_randF(life_rand);
        p->age = 0.0f;
        p->size = size + RR_randF(size_rand);
        p = p->next;
    }
}

// Moves an emitter's particles; frees it once they are all gone.
void RR_emitterUpdate(Emitter *f) {
    Particle *p = f->particles;
    Emitter *q;
    s32 shown = 0;
    s32 i;

    if (f->is_new) {
        f->is_new = 0;
        return;
    }
    for (i = 0; i < f->count; i++) {
        if (p->kind == PARTICLE_HIDDEN) {
            p = p->next;
            continue;
        }
        shown++;
        if (p->age > p->life) {
            p->kind = PARTICLE_HIDDEN;
        } else {
            p->vel.z -= g_frame_dt * s_particle_kinds[p->kind].gravity;
            RR_vec3Scale(&p->vel, &p->vel, s_particle_kinds[p->kind].drag);
            p->pos.x += g_frame_dt * p->vel.x;
            p->pos.y += g_frame_dt * p->vel.y;
            p->pos.z += g_frame_dt * p->vel.z;
        }
        if (s_particle_kinds[p->kind].bounce >= 0.0f) {
            RR_particleBounce(p, f);
        }
        p->age += g_frame_dt;
        p = p->next;
    }
    if (shown == 0) {
        RR_emitterClear(f);
        if (g_emitters == f) {
            g_emitters = f->next;
        } else {
            q = g_emitters;
            while (q->next != NULL) {
                if (q->next == f) {
                    q->next = f->next;
                    break;
                }
                q = q->next;
            }
        }
        RR_emitterFree(f);
    }
}

#define DRAW(id, scale, a, r, g, b, r2, g2, b2, mode)                                                         \
    RR_spriteDraw(g_ui_sprites, id, s.x, s.y, s.z, 0, 0, p->size scale, p->size scale, a, r, g, b, r2, g2,    \
                  b2, mode, view)

// Draws an emitter's particles in a view; t is how much of its life each has behind it.
void RR_emitterDraw(Emitter *f, s32 view) {
    Particle *p = f->particles;
    Vec3f s;
    f32 t;
    s32 i;

    switch (g_split_screen) {
        case SPLIT_SCREEN_1_VIEW:
            break;
        case SPLIT_SCREEN_2_VIEWS:
            view += SCREEN_PART_TOP;
            break;
        case SPLIT_SCREEN_4_VIEWS:
            view += SCREEN_PART_TOP_LEFT;
            break;
    }
    for (i = 0; i < f->count; i++) {
        if (p->kind == PARTICLE_HIDDEN) {
            p = p->next;
            continue;
        }
        if (RR_posToScene(&p->pos, &s)) {
            t = RR_clampF(p->age / p->life, 0.0f, 1.0f);
            switch (p->kind) {
                case PARTICLE_CLOD:
                    DRAW(UI_SPRITE_CLOD_FIRST, * 0.5f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                         SPRITE_FLAG_WORLD_POS | SPRITE_FLAG_DEPTH);
                    break;
                case PARTICLE_CLOD_PUFF:
                    DRAW(UI_SPRITE_SMOKE_FIRST, * (t + 0.5f), 0.85 - t * 0.75f, 0.36f, 0.27f, 0.25f, 0.3f, 0.4f, 0.2f,
                         SPRITE_FLAG_SECOND_COLOR | SPRITE_FLAG_WORLD_POS | SPRITE_FLAG_DEPTH);
                    break;
                case PARTICLE_BARK:
                    DRAW(0x50, * 0.5f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                         SPRITE_FLAG_WORLD_POS | SPRITE_FLAG_DEPTH);
                    break;
                case 8:
                    DRAW(0x57, * 0.5f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                         SPRITE_FLAG_WORLD_POS | SPRITE_FLAG_DEPTH);
                    break;
                case PARTICLE_STONE:
                    DRAW(0x57, * 0.5f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                         SPRITE_FLAG_WORLD_POS | SPRITE_FLAG_DEPTH);
                    break;
                case PARTICLE_WATER:
                    DRAW(0x57, * 0.5f, 1.0f - t * 0.75f, 0.75f, 1.0f, 0.75f, 1.0f, 1.0f, 1.0f,
                         SPRITE_FLAG_WORLD_POS | SPRITE_FLAG_DEPTH);
                    break;
                case PARTICLE_SMOKE:
                    DRAW(UI_SPRITE_SMOKE_FIRST, * (t + 0.5f), 0.8f - t * 0.75f, 0.3f, 0.3f, 0.3f, 0.3f, 0.3f, 0.5f,
                         SPRITE_FLAG_SECOND_COLOR | SPRITE_FLAG_WORLD_POS | SPRITE_FLAG_DEPTH);
                    break;
                case PARTICLE_SPRAY:
                    DRAW(UI_SPRITE_SMOKE_FIRST, * (t + 0.5f), 0.85f - t * 0.75f, 0.8f, 0.35f, 0.35f, 0.3f, 0.3f, 0.5f,
                         SPRITE_FLAG_SECOND_COLOR | SPRITE_FLAG_WORLD_POS | SPRITE_FLAG_DEPTH);
                    break;
                case PARTICLE_DUST:
                    DRAW(UI_SPRITE_SMOKE_FIRST, * (t + 0.5f), 0.85f - t * 0.75f, 0.41f, 0.3f, 0.27f, 0.4f, 0.5f, 0.2f,
                         SPRITE_FLAG_SECOND_COLOR | SPRITE_FLAG_WORLD_POS | SPRITE_FLAG_DEPTH);
                    break;
                case PARTICLE_SPARK:
                    DRAW(0x47, , 1.0f - t * 0.5f, 1.0f, 1.0f - t, 0.0f, 1.0f, 1.0f, 1.0f,
                         SPRITE_FLAG_WORLD_POS | SPRITE_FLAG_DEPTH);
                    break;
                case PARTICLE_TAZER:
                    DRAW(0x47, , 1.0f - t * t * 0.75f, t * 0.5f + 0.45f, t * 0.5f + 0.45f, 1.0f - t * 0.05f, 1.0f,
                         1.0f, 1.0f, SPRITE_FLAG_WORLD_POS | SPRITE_FLAG_DEPTH);
                    break;
                case PARTICLE_WOOD:
                    DRAW(0x47, , 1.0f, 1.0f, 0.75f, 0.25f, 1.0f, 1.0f, 1.0f,
                         SPRITE_FLAG_WORLD_POS | SPRITE_FLAG_DEPTH);
                    break;
                case PARTICLE_GRASS:
                    DRAW(0x47, * 1.1f, 1.0f, 0.05f, 0.55f, 0.0f, 1.0f, 1.0f, 1.0f,
                         SPRITE_FLAG_WORLD_POS | SPRITE_FLAG_DEPTH);
                    break;
                default:
                    DRAW(0x47, , 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                         SPRITE_FLAG_WORLD_POS | SPRITE_FLAG_DEPTH);
                    break;
            }
        }
        p = p->next;
    }
}

s32 RR_instNearView(struct Inst *inst) {
    s32 i;

    if (inst->model->flags & NODE_FLAG_HIDDEN) {
        return 0;
    }
    for (i = 0; i < 1 << g_split_screen; i++) {
        if (inst->lod_dist[i] < g_lod_dists.base.w) {
            return 1;
        }
    }
    return 0;
}

Emitter *RR_emitterNew(s32 kind, s32 count) {
    Emitter *f = RR_emitterAlloc();

    if (f != NULL) {
        if (RR_emitterInit(f, count, kind)) {
            return f;
        }
        RR_emitterFree(f);
    }
    return NULL;
}

// Something scrapes along at vel: sparks fly back.
void RR_scrapeSparksAdd(Vec3f *pos, Vec3f *vel, Vec3f *normal, u16 few) {
    Emitter *f;
    s32 n;
    Vec3f dir;
    Vec3f v;

    RR_vec3Reject(vel, normal, &v);
    if (RR_vec3Length(&v) < 5.0f) {
        return;
    }
    n = few ? 2 : 4;
    n -= g_split_screen;
    if (n > 0) {
        f = RR_emitterNew(PARTICLE_SPARK, n);
        if (f != NULL) {
            RR_vec3Scale(&v, &dir, -1.0f);
            RR_vec3Normalize(&dir);
            RR_emitterLaunch(f, pos, &v, &dir, 0.65f, 8.0f, 10.0f, 0.3f, 0.2f, 0.5f, 0.2f);
            f->next = g_emitters;
            g_emitters = f;
        }
    }
}

// A wheel on a loose surface throws some of it up.
void RR_wheelSprayAdd(Vec3f *pos, Vec3f *vel, Vec3f *normal, s32 surface, u16 few) {
    Emitter *f;
    s32 kind;
    Vec3f dir;
    Vec3f v;

    if (few || g_split_screen != SPLIT_SCREEN_1_VIEW) {
        return;
    }
    RR_vec3Reject(vel, normal, &v);
    if (RR_vec3Length(&v) < 5.0f) {
        return;
    }
    switch (surface) {
        case SURFACE_ROAD:
        case SURFACE_ROCK:
            kind = PARTICLE_SMOKE;
            break;
        case SURFACE_SHOULDER_GRASS:
        case SURFACE_GRASS:
            kind = PARTICLE_GRASS;
            break;
        case SURFACE_SHOULDER_DIRT:
        case SURFACE_DIRT:
            kind = PARTICLE_DUST;
            break;
        default:
            return;
    }
    f = RR_emitterNew(kind, 1);
    if (f != NULL) {
        RR_vec3Scale(&v, &v, 0.9f);
        RR_vec3Copy(normal, &dir);
        RR_emitterLaunch(f, pos, &v, &dir, 1.0f, 2.0f, 2.0f, 0.5f, 0.25f, 0.5f, 0.2f);
        f->next = g_emitters;
        g_emitters = f;
    }
}

// A body slides over the ground: what flies up depends on the surface, sparks where it's hard.
void RR_slideDebrisAdd(Vec3f *pos, Vec3f *vel, Vec3f *normal, s32 surface, u16 few) {
    Emitter *f;
    s32 n;
    s32 kind;
    f32 life = 0.3f;
    f32 life_rand = 0.2f;
    Vec3f dir;
    Vec3f v;

    RR_vec3Reject(vel, normal, &v);
    if (RR_vec3Length(&v) < 5.0f) {
        return;
    }
    switch (surface) {
        case SURFACE_WATER:
            n = RR_randI(2) + 3;
            kind = PARTICLE_WATER;
            break;
        case SURFACE_SHOULDER_GRASS:
        case SURFACE_GRASS:
            n = RR_randI(2) + 2;
            life = 1.5f;
            life_rand = 0.5f;
            kind = PARTICLE_CLOD;
            break;
        case SURFACE_SHOULDER_DIRT:
        case SURFACE_DIRT:
            n = 1;
            kind = PARTICLE_DUST;
            break;
        case SURFACE_TREES:
            n = RR_randI(2) + 2;
            kind = PARTICLE_BARK;
            break;
        case SURFACE_FENCE_WOOD:
            n = RR_randI(2) + 3;
            kind = PARTICLE_WOOD;
            break;
        default:
            n = RR_randI(3) + 3;
            kind = PARTICLE_SPARK;
            break;
    }
    if (few) {
        n >>= 1;
    }
    n -= g_split_screen;
    if (n > 0) {
        f = RR_emitterNew(kind, n);
        if (f != NULL) {
            RR_vec3Scale(&v, &dir, -1.0f);
            RR_vec3Normalize(&dir);
            RR_emitterLaunch(f, pos, &v, &dir, 0.65f, 8.0f, 10.0f, life, life_rand, 0.5f, 0.2f);
            f->next = g_emitters;
            g_emitters = f;
        }
    }
}

// Something hits a hard surface: sparks off it.
void RR_hitSparksAdd(Vec3f *pos, Vec3f *vel, Vec3f *normal, u16 few) {
    Emitter *f;
    s32 n;
    Vec3f dir;
    Vec3f v;

    RR_vec3Reject(vel, normal, &v);
    if (RR_vec3Length(vel) < 7.5f) {
        return;
    }
    n = few ? 1 : 3;
    n -= g_split_screen;
    if (n > 0) {
        f = RR_emitterNew(PARTICLE_SPARK, n);
        if (f != NULL) {
            RR_vec3Scale(&v, &v, 0.9f);
            RR_vec3Copy(normal, &dir);
            RR_emitterLaunch(f, pos, &v, &dir, 1.0f, 4.0f, 5.0f, 0.3f, 0.2f, 0.5f, 0.2f);
            f->next = g_emitters;
            g_emitters = f;
        }
    }
}

// A puff of smoke, from a tyre that hits the road.
void RR_tireSmokeAdd(Vec3f *pos, Vec3f *vel, Vec3f *normal, u16 few) {
    Emitter *f;
    Vec3f dir;
    Vec3f v;

    if (few && g_split_screen != SPLIT_SCREEN_1_VIEW) {
        return;
    }
    RR_vec3Reject(vel, normal, &v);
    if (RR_vec3Length(vel) < 7.5f) {
        return;
    }
    f = RR_emitterNew(PARTICLE_SMOKE, 1);
    if (f != NULL) {
        RR_vec3Scale(&v, &v, 0.9f);
        RR_vec3Copy(normal, &dir);
        RR_emitterLaunch(f, pos, &v, &dir, 1.0f, 2.0f, 2.0f, 0.3f, 0.2f, 0.5f, 0.2f);
        f->next = g_emitters;
        g_emitters = f;
    }
}

// Something hits the ground: what flies up depends on the surface, sparks where it's hard.
void RR_hitDebrisAdd(Vec3f *pos, Vec3f *vel, Vec3f *normal, s32 surface, u16 few) {
    Emitter *f;
    s32 n;
    s32 kind;
    Vec3f dir;
    Vec3f v;

    RR_vec3Reject(vel, normal, &v);
    if (RR_vec3Length(vel) < 7.5f) {
        return;
    }
    switch (surface) {
        case SURFACE_WATER:
            n = RR_randI(3) + 3;
            kind = PARTICLE_WATER;
            break;
        case SURFACE_SHOULDER_GRASS:
        case SURFACE_GRASS:
            n = 1;
            kind = PARTICLE_CLOD;
            break;
        case SURFACE_SHOULDER_DIRT:
        case SURFACE_DIRT:
            n = 1;
            kind = PARTICLE_DUST;
            break;
        case SURFACE_FENCE_WOOD:
            n = RR_randI(2) + 2;
            kind = PARTICLE_WOOD;
            break;
        default:
            n = RR_randI(3) + 3;
            kind = PARTICLE_SPARK;
            break;
    }
    if (few) {
        n >>= 1;
    }
    n -= g_split_screen;
    if (n > 0) {
        RR_vec3Scale(&v, &v, 0.9f);
        f = RR_emitterNew(kind, n);
        if (f != NULL) {
            RR_vec3Copy(normal, &dir);
            RR_emitterLaunch(f, pos, &v, &dir, 1.0f, 2.0f, 2.0f, 0.3f, 0.2f, 0.5f, 0.2f);
            f->next = g_emitters;
            g_emitters = f;
        }
    }
}

// The effects of two weapons (attack.c moves them along); they stay in the list until they burn out.
Emitter *RR_spraycanEffectNew(void) {
    Emitter *f;
    Vec3f pos;
    Vec3f vel;
    Vec3f dir;

    RR_vec3Zero(&pos);
    RR_vec3Zero(&vel);
    RR_vec3Zero(&dir);
    f = RR_emitterNew(PARTICLE_SPRAY, 1);
    if (f == NULL) {
        return NULL;
    }
    RR_emitterLaunch(f, &pos, &vel, &dir, 0.1f, 5.0f, 1.0f, 0.25f, 0.05f, 0.4f, 0.2f);
    f->next = g_emitters;
    g_emitters = f;
    return f;
}

Emitter *RR_tazerEffectNew(void) {
    Emitter *f;
    Vec3f pos;
    Vec3f vel;
    Vec3f dir;

    RR_vec3Zero(&pos);
    RR_vec3Zero(&vel);
    RR_vec3Zero(&dir);
    f = RR_emitterNew(PARTICLE_TAZER, 3);
    if (f == NULL) {
        return NULL;
    }
    RR_emitterLaunch(f, &pos, &vel, &dir, 0.1f, 5.0f, 1.0f, 0.25f, 0.05f, 1.0f, 0.4f);
    f->next = g_emitters;
    g_emitters = f;
    return f;
}

// Keeps a particle above the ground: it bounces, and may turn into another kind. Ground units are a quarter.
void RR_particleBounce(Particle *p, Emitter *f) {
    f32 h;
    Vec3f v;

    f->ground.prev_block = f->ground.block;
    f->ground.prev_cell = f->ground.cell;
    f->ground.prev_key = f->ground.key;
    f->ground.prev_item = f->ground.item;
    f->ground.prev_surface = f->ground.surface;
    f->ground.prev_tri[0] = f->ground.tri[0];
    f->ground.prev_tri[1] = f->ground.tri[1];
    f->ground.prev_tri[2] = f->ground.tri[2];
    RR_vec3Copy(&f->ground.normal, &f->ground.prev_normal);
    f->ground.x = p->pos.x * 4.0f;
    f->ground.y = p->pos.y * 4.0f;
    f->ground.z = p->pos.z * 4.0f + 4.0f;
    if (RR_objUpdateGround(&f->ground)) {
        h = f->ground.z * 0.25f;
        if (p->pos.z < h) {
            p->pos.z = h;
            RR_vec3Scale(&f->ground.normal, &v, -s_particle_kinds[p->kind].bounce * RR_vec3Dot(&p->vel, &f->ground.normal));
            RR_vec3Add(&p->vel, &v, &p->vel);
            p->kind = s_particle_kinds[p->kind].bounced;
        }
    }
}
