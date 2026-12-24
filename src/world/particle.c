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

// By PARTICLE_...: how each kind moves. PARTICLE_STONE and PARTICLE_UNUSED are never made.
static ParticleKind s_particle_kinds[14] = {
    // kind, what it turns into on the ground, gravity, drag, bounce
    {PARTICLE_HIDDEN,    PARTICLE_HIDDEN,    0.0f,  0.0f,   -1.0f},
    {PARTICLE_CLOD,      PARTICLE_CLOD_PUFF, 14.0f, 0.99f,  1.5f},
    {PARTICLE_CLOD_PUFF, PARTICLE_CLOD_PUFF, 0.0f,  0.96f,  -1.0f},
    {PARTICLE_DUST,      PARTICLE_DUST,      0.0f,  0.96f,  -1.0f},
    {PARTICLE_SMOKE,     PARTICLE_SMOKE,     0.0f,  0.96f,  -1.0f},
    {PARTICLE_STONE,     PARTICLE_HIDDEN,    7.0f,  0.97f,  1.0f},
    {PARTICLE_WATER,     PARTICLE_HIDDEN,    10.0f, 0.98f,  1.0f},
    {PARTICLE_BARK,      PARTICLE_BARK,      14.0f, 0.99f,  1.5f},
    {PARTICLE_UNUSED,    PARTICLE_UNUSED,    14.0f, 0.99f,  1.5f},
    {PARTICLE_WOOD,      PARTICLE_WOOD,      0.0f,  0.99f,  -1.0f},
    {PARTICLE_GRASS,     PARTICLE_GRASS,     5.0f,  0.97f,  -1.0f},
    {PARTICLE_SPARK,     PARTICLE_SPARK,     0.0f,  0.99f,  -1.0f},
    {PARTICLE_SPRAY,     PARTICLE_SPRAY,     0.0f,  0.999f, -1.0f},
    {PARTICLE_TAZER,     PARTICLE_TAZER,     0.0f,  0.999f, -1.0f},
};

void RR_particleBounce(Particle *particle, Emitter *emitter);

// Gives an emitter count particles of a kind, taken from the pool and linked into its own list, and prepares its search
// for the ground. Returns 0, with no particles, if the pool hasn't enough left, else 1. Where they are and how they fly
// is set by RR_emitterLaunch.
s32 RR_emitterInit(Emitter *emitter, s32 count, s32 kind) {
    Particle *particle;
    s32 i;

    if (g_particle_used + count > PARTICLE_POOL_SIZE) {
        emitter->particles = NULL;
        emitter->count = 0;
        return 0;
    }
    emitter->is_new = 1;
    emitter->count = count;
    emitter->particles = RR_particleAlloc();
    particle = emitter->particles;
    for (i = 1; i < count; i++) {
        particle->kind = kind;
        particle->next = RR_particleAlloc();
        particle = particle->next;
    }
    particle->kind = kind;
    particle->next = NULL;
    RR_objInit(&emitter->ground);
    return 1;
}

// Gives all of an emitter's particles back to the pool and leaves it empty. The emitter itself isn't freed.
void RR_emitterClear(Emitter *emitter) {
    Particle *particle = emitter->particles;
    Particle *next;
    s32 i;

    for (i = 0; i < emitter->count; i++) {
        next = particle->next;
        RR_particleFree(particle);
        particle = next;
    }
    emitter->count = 0;
    emitter->particles = NULL;
}

// Sends an emitter's particles off from pos. Each gets the speed vel plus a push of its own: speed (up to speed_rand
// more, m/s) along dir, turned by a random angle up to spread (radians) about a random axis across dir. Life is life to
// life + life_rand seconds, size likewise.
// See ORIGINAL BUG below.
void RR_emitterLaunch(Emitter *emitter, Vec3f *pos, Vec3f *vel, Vec3f *dir, f32 spread, f32 speed, f32 speed_rand,
                      f32 life, f32 life_rand, f32 size, f32 size_rand) {
    Particle *particle = emitter->particles;
    Vec3f push;
    Vec3f heading;
    Vec3f axis;
    s32 i;

    for (i = 0; i < emitter->count; i++) {
        // ORIGINAL BUG (likely): the three random numbers are 0 to 1, never negative, so the axes don't go all the way
        // round dir. The particles don't spread in a cone, but all to one side, the same compass direction each time.
        // Probably meant: numbers from -1 to 1.
        RR_vec3Copy(pos, &particle->pos);
        RR_vec3Copy(vel, &particle->vel);
        axis.x = RR_rand01();
        axis.y = RR_rand01();
        axis.z = RR_rand01();
        RR_vec3Cross(dir, &axis, &axis);
        RR_vec3RotateAxis(dir, &heading, &axis, RR_randF(spread));
        RR_vec3Scale(&heading, &push, speed + RR_randF(speed_rand));
        RR_vec3Add(&particle->vel, &push, &particle->vel);
        particle->life = life + RR_randF(life_rand);
        particle->age = 0.0f;
        particle->size = size + RR_randF(size_rand);
        particle = particle->next;
    }
}

// Moves an emitter's particles by one step (g_frame_dt), called each step of the race for every emitter in use. The
// first call does nothing, so that the particles are seen where they start.
// Each particle that is still shown falls and slows down by its kind's gravity and drag, then may bounce off the
// ground; one that is older than its life is hidden. Once all are hidden the particles are freed, and the emitter is
// taken out of g_emitters and freed as well.
void RR_emitterUpdate(Emitter *emitter) {
    Particle *particle = emitter->particles;
    Emitter *prev;
    s32 shown = 0;
    s32 i;

    if (emitter->is_new) {
        emitter->is_new = 0;
        return;
    }
    for (i = 0; i < emitter->count; i++) {
        if (particle->kind == PARTICLE_HIDDEN) {
            particle = particle->next;
            continue;
        }
        shown++;
        if (particle->age > particle->life) {
            particle->kind = PARTICLE_HIDDEN;
        } else {
            particle->vel.z -= g_frame_dt * s_particle_kinds[particle->kind].gravity;
            RR_vec3Scale(&particle->vel, &particle->vel, s_particle_kinds[particle->kind].drag);
            particle->pos.x += g_frame_dt * particle->vel.x;
            particle->pos.y += g_frame_dt * particle->vel.y;
            particle->pos.z += g_frame_dt * particle->vel.z;
        }
        if (s_particle_kinds[particle->kind].bounce >= 0.0f) {
            RR_particleBounce(particle, emitter);
        }
        particle->age += g_frame_dt;
        particle = particle->next;
    }
    if (shown == 0) {
        RR_emitterClear(emitter);
        if (g_emitters == emitter) {
            g_emitters = emitter->next;
        } else {
            prev = g_emitters;
            while (prev->next != NULL) {
                if (prev->next == emitter) {
                    prev->next = emitter->next;
                    break;
                }
                prev = prev->next;
            }
        }
        RR_emitterFree(emitter);
    }
}

// The current particle as a sprite; scale is empty or "* factor".
#define DRAW(id, scale, a, r, g, b, r2, g2, b2, mode)                            \
    RR_spriteDraw(g_ui_sprites, id, scene_pos.x, scene_pos.y, scene_pos.z, 0, 0, \
                  particle->size scale, particle->size scale, a, r, g, b, r2, g2, b2, mode, view)

// Draws an emitter's particles in a view, each as a sprite that stands in the scene. With a split screen the view's
// number is first turned into the part of the screen (SCREEN_PART_).
// The kind decides sprite, size and colours. t, how much of its life a particle has behind it (0 - 1), makes smoke and
// dust grow and fade, and sparks go from yellow to red. Hidden ones and those too far away are left out.
void RR_emitterDraw(Emitter *emitter, s32 view) {
    Particle *particle = emitter->particles;
    Vec3f scene_pos;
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
    for (i = 0; i < emitter->count; i++) {
        if (particle->kind == PARTICLE_HIDDEN) {
            particle = particle->next;
            continue;
        }
        if (RR_posToScene(&particle->pos, &scene_pos)) {
            t = RR_clampF(particle->age / particle->life, 0.0f, 1.0f);
            switch (particle->kind) {
                case PARTICLE_CLOD:
                    DRAW(UI_SPRITE_CLOD_FIRST, * 0.5f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                         SPRITE_FLAG_WORLD_POS | SPRITE_FLAG_DEPTH);
                    break;
                case PARTICLE_CLOD_PUFF:
                    DRAW(UI_SPRITE_SMOKE_FIRST, * (t + 0.5f), 0.85 - t * 0.75f, 0.36f, 0.27f, 0.25f, 0.3f, 0.4f, 0.2f,
                         SPRITE_FLAG_SECOND_COLOR | SPRITE_FLAG_WORLD_POS | SPRITE_FLAG_DEPTH);
                    break;
                case PARTICLE_BARK:
                    DRAW(UI_SPRITE_BARK, * 0.5f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                         SPRITE_FLAG_WORLD_POS | SPRITE_FLAG_DEPTH);
                    break;
                case PARTICLE_UNUSED:
                    DRAW(UI_SPRITE_WATER, * 0.5f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                         SPRITE_FLAG_WORLD_POS | SPRITE_FLAG_DEPTH);
                    break;
                case PARTICLE_STONE:
                    DRAW(UI_SPRITE_WATER, * 0.5f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                         SPRITE_FLAG_WORLD_POS | SPRITE_FLAG_DEPTH);
                    break;
                case PARTICLE_WATER:
                    DRAW(UI_SPRITE_WATER, * 0.5f, 1.0f - t * 0.75f, 0.75f, 1.0f, 0.75f, 1.0f, 1.0f, 1.0f,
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
                    DRAW(UI_SPRITE_SPARK, , 1.0f - t * 0.5f, 1.0f, 1.0f - t, 0.0f, 1.0f, 1.0f, 1.0f,
                         SPRITE_FLAG_WORLD_POS | SPRITE_FLAG_DEPTH);
                    break;
                case PARTICLE_TAZER:
                    DRAW(UI_SPRITE_SPARK, , 1.0f - t * t * 0.75f, t * 0.5f + 0.45f, t * 0.5f + 0.45f, 1.0f - t * 0.05f,
                         1.0f, 1.0f, 1.0f, SPRITE_FLAG_WORLD_POS | SPRITE_FLAG_DEPTH);
                    break;
                case PARTICLE_WOOD:
                    DRAW(UI_SPRITE_SPARK, , 1.0f, 1.0f, 0.75f, 0.25f, 1.0f, 1.0f, 1.0f,
                         SPRITE_FLAG_WORLD_POS | SPRITE_FLAG_DEPTH);
                    break;
                case PARTICLE_GRASS:
                    DRAW(UI_SPRITE_SPARK, * 1.1f, 1.0f, 0.05f, 0.55f, 0.0f, 1.0f, 1.0f, 1.0f,
                         SPRITE_FLAG_WORLD_POS | SPRITE_FLAG_DEPTH);
                    break;
                default:
                    DRAW(UI_SPRITE_SPARK, , 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                         SPRITE_FLAG_WORLD_POS | SPRITE_FLAG_DEPTH);
                    break;
            }
        }
        particle = particle->next;
    }
}

// 1 if an instance is in sight and near enough to one of the views (its lod_dist, a squared distance, under
// g_lod_dists.base.w) for effects like sparks and dust to be worth it; else 0.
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

// Takes an emitter from the pool and gives it count particles of a kind. If there are too few particles, the emitter
// goes back. Returns NULL if there was no emitter or not enough particles: then the effect is just not shown. The
// caller launches them and puts the emitter in the list g_emitters.
Emitter *RR_emitterNew(s32 kind, s32 count) {
    Emitter *emitter = RR_emitterAlloc();

    if (emitter != NULL) {
        if (RR_emitterInit(emitter, count, kind)) {
            return emitter;
        }
        RR_emitterFree(emitter);
    }
    return NULL;
}

// Sparks for something that scrapes along a hard surface (a bike on its side, a wall) at vel. Only the speed along the
// surface counts, and nothing happens under 5 m/s. 4 sparks, 2 with few set, less with a split screen; they fly off
// backwards, but still move along with the thing itself.
void RR_scrapeSparksAdd(Vec3f *pos, Vec3f *vel, Vec3f *normal, u16 few) {
    Emitter *emitter;
    s32 count;
    Vec3f dir;
    Vec3f slide_vel;

    RR_vec3Reject(vel, normal, &slide_vel);
    if (RR_vec3Length(&slide_vel) < 5.0f) {
        return;
    }
    count = few ? 2 : 4;
    count -= g_split_screen;
    if (count > 0) {
        emitter = RR_emitterNew(PARTICLE_SPARK, count);
        if (emitter != NULL) {
            RR_vec3Scale(&slide_vel, &dir, -1.0f);
            RR_vec3Normalize(&dir);
            RR_emitterLaunch(emitter, pos, &slide_vel, &dir, 0.65f, 8.0f, 10.0f, 0.3f, 0.2f, 0.5f, 0.2f);
            emitter->next = g_emitters;
            g_emitters = emitter;
        }
    }
}

// A wheel, or a rider on the ground, throws up some of the surface: one particle of smoke on road and rock, grass on
// grass, dust on dirt, nothing on anything else. It rises along the surface's normal and moves along at 0.9 of the
// speed. Not under 5 m/s along the surface, not with few set and never with a split screen.
void RR_wheelSprayAdd(Vec3f *pos, Vec3f *vel, Vec3f *normal, s32 surface, u16 few) {
    Emitter *emitter;
    s32 kind;
    Vec3f dir;
    Vec3f slide_vel;

    if (few || g_split_screen != SPLIT_SCREEN_1_VIEW) {
        return;
    }
    RR_vec3Reject(vel, normal, &slide_vel);
    if (RR_vec3Length(&slide_vel) < 5.0f) {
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
    emitter = RR_emitterNew(kind, 1);
    if (emitter != NULL) {
        RR_vec3Scale(&slide_vel, &slide_vel, 0.9f);
        RR_vec3Copy(normal, &dir);
        RR_emitterLaunch(emitter, pos, &slide_vel, &dir, 1.0f, 2.0f, 2.0f, 0.5f, 0.25f, 0.5f, 0.2f);
        emitter->next = g_emitters;
        g_emitters = emitter;
    }
}

// What flies up when a body slides over the ground faster than 5 m/s. The surface decides kind and number: water drops,
// clods of earth from grass (these live longest), dust, bark, wood, else sparks. few halves the number, a split screen
// takes one or two away, and if none are left there is no effect. They fly off backwards.
void RR_slideDebrisAdd(Vec3f *pos, Vec3f *vel, Vec3f *normal, s32 surface, u16 few) {
    Emitter *emitter;
    s32 count;
    s32 kind;
    f32 life = 0.3f;
    f32 life_rand = 0.2f;
    Vec3f dir;
    Vec3f slide_vel;

    RR_vec3Reject(vel, normal, &slide_vel);
    if (RR_vec3Length(&slide_vel) < 5.0f) {
        return;
    }
    switch (surface) {
        case SURFACE_WATER:
            count = RR_randI(2) + 3;
            kind = PARTICLE_WATER;
            break;
        case SURFACE_SHOULDER_GRASS:
        case SURFACE_GRASS:
            count = RR_randI(2) + 2;
            life = 1.5f;
            life_rand = 0.5f;
            kind = PARTICLE_CLOD;
            break;
        case SURFACE_SHOULDER_DIRT:
        case SURFACE_DIRT:
            count = 1;
            kind = PARTICLE_DUST;
            break;
        case SURFACE_TREES:
            count = RR_randI(2) + 2;
            kind = PARTICLE_BARK;
            break;
        case SURFACE_FENCE_WOOD:
            count = RR_randI(2) + 3;
            kind = PARTICLE_WOOD;
            break;
        default:
            count = RR_randI(3) + 3;
            kind = PARTICLE_SPARK;
            break;
    }
    if (few) {
        count >>= 1;
    }
    count -= g_split_screen;
    if (count > 0) {
        emitter = RR_emitterNew(kind, count);
        if (emitter != NULL) {
            RR_vec3Scale(&slide_vel, &dir, -1.0f);
            RR_vec3Normalize(&dir);
            RR_emitterLaunch(emitter, pos, &slide_vel, &dir, 0.65f, 8.0f, 10.0f, life, life_rand, 0.5f, 0.2f);
            emitter->next = g_emitters;
            g_emitters = emitter;
        }
    }
}

// Sparks for something that hits a hard surface at 7.5 m/s or more: 3, or 1 with few set, less with a split screen.
// They fly off along the surface's normal and move along the surface at 0.9 of the speed.
void RR_hitSparksAdd(Vec3f *pos, Vec3f *vel, Vec3f *normal, u16 few) {
    Emitter *emitter;
    s32 count;
    Vec3f dir;
    Vec3f slide_vel;

    RR_vec3Reject(vel, normal, &slide_vel);
    if (RR_vec3Length(vel) < 7.5f) {
        return;
    }
    count = few ? 1 : 3;
    count -= g_split_screen;
    if (count > 0) {
        emitter = RR_emitterNew(PARTICLE_SPARK, count);
        if (emitter != NULL) {
            RR_vec3Scale(&slide_vel, &slide_vel, 0.9f);
            RR_vec3Copy(normal, &dir);
            RR_emitterLaunch(emitter, pos, &slide_vel, &dir, 1.0f, 4.0f, 5.0f, 0.3f, 0.2f, 0.5f, 0.2f);
            emitter->next = g_emitters;
            g_emitters = emitter;
        }
    }
}

// A puff of smoke from a tyre that hits the road at 7.5 m/s or more: one particle, which rises along the road's normal
// and moves along at 0.9 of the speed. Left out if few is set and the screen is split.
void RR_tireSmokeAdd(Vec3f *pos, Vec3f *vel, Vec3f *normal, u16 few) {
    Emitter *emitter;
    Vec3f dir;
    Vec3f slide_vel;

    if (few && g_split_screen != SPLIT_SCREEN_1_VIEW) {
        return;
    }
    RR_vec3Reject(vel, normal, &slide_vel);
    if (RR_vec3Length(vel) < 7.5f) {
        return;
    }
    emitter = RR_emitterNew(PARTICLE_SMOKE, 1);
    if (emitter != NULL) {
        RR_vec3Scale(&slide_vel, &slide_vel, 0.9f);
        RR_vec3Copy(normal, &dir);
        RR_emitterLaunch(emitter, pos, &slide_vel, &dir, 1.0f, 2.0f, 2.0f, 0.3f, 0.2f, 0.5f, 0.2f);
        emitter->next = g_emitters;
        g_emitters = emitter;
    }
}

// What flies up when something hits the ground at 7.5 m/s or more. The surface decides kind and number: water drops, a
// clod of earth from grass, dust, wood, else sparks. few halves the number and a split screen takes one or two away.
// They fly off along the surface's normal.
void RR_hitDebrisAdd(Vec3f *pos, Vec3f *vel, Vec3f *normal, s32 surface, u16 few) {
    Emitter *emitter;
    s32 count;
    s32 kind;
    Vec3f dir;
    Vec3f slide_vel;

    RR_vec3Reject(vel, normal, &slide_vel);
    if (RR_vec3Length(vel) < 7.5f) {
        return;
    }
    switch (surface) {
        case SURFACE_WATER:
            count = RR_randI(3) + 3;
            kind = PARTICLE_WATER;
            break;
        case SURFACE_SHOULDER_GRASS:
        case SURFACE_GRASS:
            count = 1;
            kind = PARTICLE_CLOD;
            break;
        case SURFACE_SHOULDER_DIRT:
        case SURFACE_DIRT:
            count = 1;
            kind = PARTICLE_DUST;
            break;
        case SURFACE_FENCE_WOOD:
            count = RR_randI(2) + 2;
            kind = PARTICLE_WOOD;
            break;
        default:
            count = RR_randI(3) + 3;
            kind = PARTICLE_SPARK;
            break;
    }
    if (few) {
        count >>= 1;
    }
    count -= g_split_screen;
    if (count > 0) {
        RR_vec3Scale(&slide_vel, &slide_vel, 0.9f);
        emitter = RR_emitterNew(kind, count);
        if (emitter != NULL) {
            RR_vec3Copy(normal, &dir);
            RR_emitterLaunch(emitter, pos, &slide_vel, &dir, 1.0f, 2.0f, 2.0f, 0.3f, 0.2f, 0.5f, 0.2f);
            emitter->next = g_emitters;
            g_emitters = emitter;
        }
    }
}

// Makes the cloud of the spray can for a rider who uses it: an emitter with one particle, which attack.c then moves
// along with the blow. It stays in g_emitters until it burns out. Returns NULL if there were no particles left. dir is
// zero here, so the speeds given to RR_emitterLaunch have no effect.
Emitter *RR_spraycanEffectNew(void) {
    Emitter *emitter;
    Vec3f pos;
    Vec3f vel;
    Vec3f dir;

    RR_vec3Zero(&pos);
    RR_vec3Zero(&vel);
    RR_vec3Zero(&dir);
    emitter = RR_emitterNew(PARTICLE_SPRAY, 1);
    if (emitter == NULL) {
        return NULL;
    }
    RR_emitterLaunch(emitter, &pos, &vel, &dir, 0.1f, 5.0f, 1.0f, 0.25f, 0.05f, 0.4f, 0.2f);
    emitter->next = g_emitters;
    g_emitters = emitter;
    return emitter;
}

// Makes the flashes of the tazer and the cattle prod for a rider who uses one: as RR_spraycanEffectNew, but with three
// particles of another kind, and larger ones. Returns NULL if there were no particles left.
Emitter *RR_tazerEffectNew(void) {
    Emitter *emitter;
    Vec3f pos;
    Vec3f vel;
    Vec3f dir;

    RR_vec3Zero(&pos);
    RR_vec3Zero(&vel);
    RR_vec3Zero(&dir);
    emitter = RR_emitterNew(PARTICLE_TAZER, 3);
    if (emitter == NULL) {
        return NULL;
    }
    RR_emitterLaunch(emitter, &pos, &vel, &dir, 0.1f, 5.0f, 1.0f, 0.25f, 0.05f, 1.0f, 0.4f);
    emitter->next = g_emitters;
    g_emitters = emitter;
    return emitter;
}

// Keeps a particle above the ground. Finds the ground under it (all particles of an emitter share one search, so that
// each starts from the triangle of the last one; it starts 1 m above the particle; ground units are a quarter).
// A particle that is below the ground is put on it, loses bounce times its speed into the ground (1: it slides on, 1.5:
// it springs back at half) and turns into the kind that its own kind becomes on the ground: a clod into a puff, a drop
// into nothing.
void RR_particleBounce(Particle *particle, Emitter *emitter) {
    f32 ground_z;
    Vec3f push;

    emitter->ground.prev_block = emitter->ground.block;
    emitter->ground.prev_cell = emitter->ground.cell;
    emitter->ground.prev_key = emitter->ground.key;
    emitter->ground.prev_item = emitter->ground.item;
    emitter->ground.prev_surface = emitter->ground.surface;
    emitter->ground.prev_tri[0] = emitter->ground.tri[0];
    emitter->ground.prev_tri[1] = emitter->ground.tri[1];
    emitter->ground.prev_tri[2] = emitter->ground.tri[2];
    RR_vec3Copy(&emitter->ground.normal, &emitter->ground.prev_normal);
    emitter->ground.x = particle->pos.x * 4.0f;
    emitter->ground.y = particle->pos.y * 4.0f;
    emitter->ground.z = particle->pos.z * 4.0f + 4.0f;
    if (RR_objUpdateGround(&emitter->ground)) {
        ground_z = emitter->ground.z * 0.25f;
        if (particle->pos.z < ground_z) {
            particle->pos.z = ground_z;
            RR_vec3Scale(&emitter->ground.normal, &push,
                         -s_particle_kinds[particle->kind].bounce *
                             RR_vec3Dot(&particle->vel, &emitter->ground.normal));
            RR_vec3Add(&particle->vel, &push, &particle->vel);
            particle->kind = s_particle_kinds[particle->kind].bounced;
        }
    }
}
