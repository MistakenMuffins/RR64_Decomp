// Particles (0x80077780 - 0x80079130): sparks, dust and the like. Each emitter owns a few particles; they fly
// under gravity and drag, bounce off the ground and are drawn as sprites (particle.h, pool.c).
#include "common.h"
#include "body.h"
#include "model.h"
#include "obj.h"
#include "particle.h"
#include "sprite.h"

extern s32 D_800A4F24;          // view layout (0: one view, 1: two, 2: four)
extern s32 D_800A1424;          // particles in use
extern SpriteBank *g_ui_sprites;

PoolF *func_80046610(void);
void func_80046640(PoolF *p);
PoolG *func_800466D0(void);
void func_800466FC(PoolG *p);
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
void RR_particleBounce(PoolG *p, PoolF *f);

s32 RR_emitterInit(PoolF *f, s32 count, s32 kind) {
    PoolG *p;
    s32 i;

    if (D_800A1424 + count > 35) {
        f->unk8 = NULL;
        f->unk4 = 0;
        return 0;
    }
    f->unkC = 1;
    f->unk4 = count;
    f->unk8 = func_800466D0();
    p = f->unk8;
    for (i = 1; i < count; i++) {
        p->unk0 = kind;
        p->next = func_800466D0();
        p = p->next;
    }
    p->unk0 = kind;
    p->next = NULL;
    RR_objInit(&f->unk10);
    return 1;
}

void RR_emitterClear(PoolF *f) {
    PoolG *p = f->unk8;
    PoolG *next;
    s32 i;

    for (i = 0; i < f->unk4; i++) {
        next = p->next;
        func_800466FC(p);
        p = next;
    }
    f->unk4 = 0;
    f->unk8 = NULL;
}

// Sends the particles off from pos: at vel plus speed (up to speed_rand more) within spread of dir.
void RR_emitterLaunch(PoolF *f, Vec3f *pos, Vec3f *vel, Vec3f *dir, f32 spread, f32 speed, f32 speed_rand,
                      f32 life, f32 life_rand, f32 size, f32 size_rand) {
    PoolG *p = f->unk8;
    Vec3f v;
    Vec3f d;
    Vec3f axis;
    s32 i;

    for (i = 0; i < f->unk4; i++) {
        RR_vec3Copy(pos, &p->pos);
        RR_vec3Copy(vel, &p->vel);
        axis.x = RR_rand01();
        axis.y = RR_rand01();
        axis.z = RR_rand01();
        RR_vec3Cross(dir, &axis, &axis);
        RR_vec3RotateAxis(dir, &d, &axis, RR_randF(spread));
        RR_vec3Scale(&d, &v, speed + RR_randF(speed_rand));
        RR_vec3Add(&p->vel, &v, &p->vel);
        p->unk20 = life + RR_randF(life_rand);
        p->unk1C = 0.0f;
        p->unk24 = size + RR_randF(size_rand);
        p = p->next;
    }
}

// Moves an emitter's particles; frees it once they are all gone.
void func_80077A3C(PoolF *f) {
    PoolG *p = f->unk8;
    PoolF *q;
    s32 shown = 0;
    s32 i;

    if (f->unkC) {
        f->unkC = 0;
        return;
    }
    for (i = 0; i < f->unk4; i++) {
        if (p->unk0 == 0) {
            p = p->next;
            continue;
        }
        shown++;
        if (p->unk1C > p->unk20) {
            p->unk0 = 0;
        } else {
            p->vel.z -= g_frame_dt * D_800A7574[p->unk0].gravity;
            RR_vec3Scale(&p->vel, &p->vel, D_800A7574[p->unk0].drag);
            p->pos.x += g_frame_dt * p->vel.x;
            p->pos.y += g_frame_dt * p->vel.y;
            p->pos.z += g_frame_dt * p->vel.z;
        }
        if (D_800A7574[p->unk0].bounce >= 0.0f) {
            RR_particleBounce(p, f);
        }
        p->unk1C += g_frame_dt;
        p = p->next;
    }
    if (shown == 0) {
        RR_emitterClear(f);
        if (D_800A7570 == f) {
            D_800A7570 = f->next;
        } else {
            q = D_800A7570;
            while (q->next != NULL) {
                if (q->next == f) {
                    q->next = f->next;
                    break;
                }
                q = q->next;
            }
        }
        func_80046640(f);
    }
}

#define DRAW(id, scale, a, r, g, b, r2, g2, b2, mode)                                                         \
    RR_spriteDraw(g_ui_sprites, id, s.x, s.y, s.z, 0, 0, p->unk24 scale, p->unk24 scale, a, r, g, b, r2, g2,  \
                  b2, mode, view)

// Draws an emitter's particles in a view; t is how much of its life each has behind it.
void func_80077C34(PoolF *f, s32 view) {
    PoolG *p = f->unk8;
    Vec3f s;
    f32 t;
    s32 i;

    switch (D_800A4F24) {
        case 0:
            break;
        case 1:
            view += 1;
            break;
        case 2:
            view += 3;
            break;
    }
    for (i = 0; i < f->unk4; i++) {
        if (p->unk0 == 0) {
            p = p->next;
            continue;
        }
        if (RR_posToScene(&p->pos, &s)) {
            t = RR_clampF(p->unk1C / p->unk20, 0.0f, 1.0f);
            switch (p->unk0) {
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

s32 func_800784B4(struct Inst *inst) {
    s32 i;

    if (inst->model->flags & 1) {
        return 0;
    }
    for (i = 0; i < 1 << D_800A4F24; i++) {
        if (inst->lod_dist[i] < D_8009DC58.base.w) {
            return 1;
        }
    }
    return 0;
}

PoolF *RR_emitterNew(s32 kind, s32 count) {
    PoolF *f = func_80046610();

    if (f != NULL) {
        if (RR_emitterInit(f, count, kind)) {
            return f;
        }
        func_80046640(f);
    }
    return NULL;
}

// Something scrapes along at vel: sparks fly back.
void func_80078588(Vec3f *pos, Vec3f *vel, Vec3f *normal, u16 few) {
    PoolF *f;
    s32 n;
    Vec3f dir;
    Vec3f v;

    RR_vec3Reject(vel, normal, &v);
    if (RR_vec3Length(&v) < 5.0f) {
        return;
    }
    n = few ? 2 : 4;
    n -= D_800A4F24;
    if (n > 0) {
        f = RR_emitterNew(11, n);
        if (f != NULL) {
            RR_vec3Scale(&v, &dir, -1.0f);
            RR_vec3Normalize(&dir);
            RR_emitterLaunch(f, pos, &v, &dir, 0.65f, 8.0f, 10.0f, 0.3f, 0.2f, 0.5f, 0.2f);
            f->next = D_800A7570;
            D_800A7570 = f;
        }
    }
}

// A wheel on a loose surface throws some of it up.
void func_800786A8(Vec3f *pos, Vec3f *vel, Vec3f *normal, s32 surface, u16 few) {
    PoolF *f;
    s32 kind;
    Vec3f dir;
    Vec3f v;

    if (few || D_800A4F24 != 0) {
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
        f->next = D_800A7570;
        D_800A7570 = f;
    }
}

// A body slides over the ground: what flies up depends on the surface, sparks where it's hard.
void func_8007880C(Vec3f *pos, Vec3f *vel, Vec3f *normal, s32 surface, u16 few) {
    PoolF *f;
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
    n -= D_800A4F24;
    if (n > 0) {
        f = RR_emitterNew(kind, n);
        if (f != NULL) {
            RR_vec3Scale(&v, &dir, -1.0f);
            RR_vec3Normalize(&dir);
            RR_emitterLaunch(f, pos, &v, &dir, 0.65f, 8.0f, 10.0f, life, life_rand, 0.5f, 0.2f);
            f->next = D_800A7570;
            D_800A7570 = f;
        }
    }
}

// Something hits a hard surface: sparks off it.
void func_800789F4(Vec3f *pos, Vec3f *vel, Vec3f *normal, u16 few) {
    PoolF *f;
    s32 n;
    Vec3f dir;
    Vec3f v;

    RR_vec3Reject(vel, normal, &v);
    if (RR_vec3Length(vel) < 7.5f) {
        return;
    }
    n = few ? 1 : 3;
    n -= D_800A4F24;
    if (n > 0) {
        f = RR_emitterNew(11, n);
        if (f != NULL) {
            RR_vec3Scale(&v, &v, 0.9f);
            RR_vec3Copy(normal, &dir);
            RR_emitterLaunch(f, pos, &v, &dir, 1.0f, 4.0f, 5.0f, 0.3f, 0.2f, 0.5f, 0.2f);
            f->next = D_800A7570;
            D_800A7570 = f;
        }
    }
}

// A puff of smoke, from a tyre that hits the road.
void func_80078B34(Vec3f *pos, Vec3f *vel, Vec3f *normal, u16 few) {
    PoolF *f;
    Vec3f dir;
    Vec3f v;

    if (few && D_800A4F24 != 0) {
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
        f->next = D_800A7570;
        D_800A7570 = f;
    }
}

// Something hits the ground: what flies up depends on the surface, sparks where it's hard.
void func_80078C5C(Vec3f *pos, Vec3f *vel, Vec3f *normal, s32 surface, u16 few) {
    PoolF *f;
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
    n -= D_800A4F24;
    if (n > 0) {
        RR_vec3Scale(&v, &v, 0.9f);
        f = RR_emitterNew(kind, n);
        if (f != NULL) {
            RR_vec3Copy(normal, &dir);
            RR_emitterLaunch(f, pos, &v, &dir, 1.0f, 2.0f, 2.0f, 0.3f, 0.2f, 0.5f, 0.2f);
            f->next = D_800A7570;
            D_800A7570 = f;
        }
    }
}

// The effects of two weapons (attack.c moves them along); they stay in the list until they burn out.
PoolF *func_80078E0C(void) {
    PoolF *f;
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
    f->next = D_800A7570;
    D_800A7570 = f;
    return f;
}

PoolF *func_80078EF0(void) {
    PoolF *f;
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
    f->next = D_800A7570;
    D_800A7570 = f;
    return f;
}

// Keeps a particle above the ground: it bounces, and may turn into another kind. Ground units are a quarter.
void RR_particleBounce(PoolG *p, PoolF *f) {
    f32 h;
    Vec3f v;

    f->unk10.prev_block = f->unk10.block;
    f->unk10.prev_cell = f->unk10.cell;
    f->unk10.prev_key = f->unk10.key;
    f->unk10.prev_item = f->unk10.item;
    f->unk10.prev_surface = f->unk10.surface;
    f->unk10.prev_tri[0] = f->unk10.tri[0];
    f->unk10.prev_tri[1] = f->unk10.tri[1];
    f->unk10.prev_tri[2] = f->unk10.tri[2];
    RR_vec3Copy(&f->unk10.normal, &f->unk10.prev_normal);
    f->unk10.x = p->pos.x * 4.0f;
    f->unk10.y = p->pos.y * 4.0f;
    f->unk10.z = p->pos.z * 4.0f + 4.0f;
    if (RR_objUpdateGround(&f->unk10)) {
        h = f->unk10.z * 0.25f;
        if (p->pos.z < h) {
            p->pos.z = h;
            RR_vec3Scale(&f->unk10.normal, &v, -D_800A7574[p->unk0].bounce * RR_vec3Dot(&p->vel, &f->unk10.normal));
            RR_vec3Add(&p->vel, &v, &p->vel);
            p->unk0 = D_800A7574[p->unk0].bounced;
        }
    }
}
