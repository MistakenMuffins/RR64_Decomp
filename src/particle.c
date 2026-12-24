// Particles (0x80077780 - 0x80079130): sparks, dust and the like. Each emitter owns a few particles; they fly
// under gravity and drag, bounce off the ground and are drawn as sprites (particle.h, pool.c).
#include "common.h"
#include "body.h"
#include "model.h"
#include "obj.h"
#include "particle.h"
#include "sprite.h"

extern s32 g_split_screen;          // view layout (0: one view, 1: two, 2: four)
extern s32 g_particle_used;
extern SpriteBank *g_ui_sprites;

Emitter *RR_emitterAlloc(void);
void RR_emitterFree(Emitter *p);
Particle *RR_particleAlloc(void);
void RR_particleFree(Particle *p);
s32 RR_randI(s32 n);
f32 RR_randF(f32 max);
f32 RR_rand01(void);
f32 RR_clampF(f32 x, f32 lo, f32 hi);
void RR_objInit(Obj *o);
void RR_vec3Reject(Vec3f *a, Vec3f *b, Vec3f *out);
void RR_vec3RotateAxis(Vec3f *v, Vec3f *out, Vec3f *axis, f32 angle);
s32 RR_posToScene(Vec3f *pos, Vec3f *out);
void RR_spriteDraw(SpriteBank *bank, u16 id, f32 x, f32 y, f32 z, s16 arg5, s16 arg6, f32 arg7,
                 f32 arg8, f32 arg9, f32 arg10, f32 arg11, f32 arg12, f32 arg13, f32 arg14,
                 f32 arg15, u16 arg16, u16 arg17);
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
        if (p->kind == 0) {
            p = p->next;
            continue;
        }
        shown++;
        if (p->age > p->life) {
            p->kind = 0;
        } else {
            p->vel.z -= g_frame_dt * g_particle_kinds[p->kind].gravity;
            RR_vec3Scale(&p->vel, &p->vel, g_particle_kinds[p->kind].drag);
            p->pos.x += g_frame_dt * p->vel.x;
            p->pos.y += g_frame_dt * p->vel.y;
            p->pos.z += g_frame_dt * p->vel.z;
        }
        if (g_particle_kinds[p->kind].bounce >= 0.0f) {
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
        case 0:
            break;
        case 1:
            view += 1;
            break;
        case 2:
            view += 3;
            break;
    }
    for (i = 0; i < f->count; i++) {
        if (p->kind == 0) {
            p = p->next;
            continue;
        }
        if (RR_posToScene(&p->pos, &s)) {
            t = RR_clampF(p->age / p->life, 0.0f, 1.0f);
            switch (p->kind) {
                case 1:
                    DRAW(0x48, * 0.5f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x18);
                    break;
                case 2:
                    DRAW(0x5F, * (t + 0.5f), 0.85 - t * 0.75f, 0.36f, 0.27f, 0.25f, 0.3f, 0.4f, 0.2f, 0x1C);
                    break;
                case 7:
                    DRAW(0x50, * 0.5f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x18);
                    break;
                case 8:
                    DRAW(0x57, * 0.5f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x18);
                    break;
                case 5:
                    DRAW(0x57, * 0.5f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x18);
                    break;
                case 6:
                    DRAW(0x57, * 0.5f, 1.0f - t * 0.75f, 0.75f, 1.0f, 0.75f, 1.0f, 1.0f, 1.0f, 0x18);
                    break;
                case 4:
                    DRAW(0x5F, * (t + 0.5f), 0.8f - t * 0.75f, 0.3f, 0.3f, 0.3f, 0.3f, 0.3f, 0.5f, 0x1C);
                    break;
                case 12:
                    DRAW(0x5F, * (t + 0.5f), 0.85f - t * 0.75f, 0.8f, 0.35f, 0.35f, 0.3f, 0.3f, 0.5f, 0x1C);
                    break;
                case 3:
                    DRAW(0x5F, * (t + 0.5f), 0.85f - t * 0.75f, 0.41f, 0.3f, 0.27f, 0.4f, 0.5f, 0.2f, 0x1C);
                    break;
                case 11:
                    DRAW(0x47, , 1.0f - t * 0.5f, 1.0f, 1.0f - t, 0.0f, 1.0f, 1.0f, 1.0f, 0x18);
                    break;
                case 13:
                    DRAW(0x47, , 1.0f - t * t * 0.75f, t * 0.5f + 0.45f, t * 0.5f + 0.45f, 1.0f - t * 0.05f, 1.0f,
                         1.0f, 1.0f, 0x18);
                    break;
                case 9:
                    DRAW(0x47, , 1.0f, 1.0f, 0.75f, 0.25f, 1.0f, 1.0f, 1.0f, 0x18);
                    break;
                case 10:
                    DRAW(0x47, * 1.1f, 1.0f, 0.05f, 0.55f, 0.0f, 1.0f, 1.0f, 1.0f, 0x18);
                    break;
                default:
                    DRAW(0x47, , 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x18);
                    break;
            }
        }
        p = p->next;
    }
}

s32 RR_instNearView(struct Inst *inst) {
    s32 i;

    if (inst->model->flags & 1) {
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
        f = RR_emitterNew(11, n);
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

    if (few || g_split_screen != 0) {
        return;
    }
    RR_vec3Reject(vel, normal, &v);
    if (RR_vec3Length(&v) < 5.0f) {
        return;
    }
    switch (surface) {
        case 5:
        case 11:
            kind = 4;
            break;
        case 7:
        case 10:
            kind = 10;
            break;
        case 6:
        case 9:
            kind = 3;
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
        case 13:
            n = RR_randI(2) + 3;
            kind = 6;
            break;
        case 7:
        case 10:
            n = RR_randI(2) + 2;
            life = 1.5f;
            life_rand = 0.5f;
            kind = 1;
            break;
        case 6:
        case 9:
            n = 1;
            kind = 3;
            break;
        case 12:
            n = RR_randI(2) + 2;
            kind = 7;
            break;
        case 4:
            n = RR_randI(2) + 3;
            kind = 9;
            break;
        default:
            n = RR_randI(3) + 3;
            kind = 11;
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
        f = RR_emitterNew(11, n);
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

    if (few && g_split_screen != 0) {
        return;
    }
    RR_vec3Reject(vel, normal, &v);
    if (RR_vec3Length(vel) < 7.5f) {
        return;
    }
    f = RR_emitterNew(4, 1);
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
        case 13:
            n = RR_randI(3) + 3;
            kind = 6;
            break;
        case 7:
        case 10:
            n = 1;
            kind = 1;
            break;
        case 6:
        case 9:
            n = 1;
            kind = 3;
            break;
        case 4:
            n = RR_randI(2) + 2;
            kind = 9;
            break;
        default:
            n = RR_randI(3) + 3;
            kind = 11;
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
    f = RR_emitterNew(12, 1);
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
    f = RR_emitterNew(13, 3);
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
            RR_vec3Scale(&f->ground.normal, &v, -g_particle_kinds[p->kind].bounce * RR_vec3Dot(&p->vel, &f->ground.normal));
            RR_vec3Add(&p->vel, &v, &p->vel);
            p->kind = g_particle_kinds[p->kind].bounced;
        }
    }
}
