// Racer controls and prediction helpers (0x8004EAD0 - 0x8004F640): func_8004EAD0 runs a
// racer's two control hooks (read the controls, then apply them); the rest are small helpers
// on per-racer tables indexed by Racer.unk0: a smoothed speed along the rider's heading
// (D_800D4940), a smoothed 2D acceleration (D_800D4978), predicted positions after t seconds,
// and track-distance differences between two racers. func_8004EB6C is the computer riders' driving.
#include "common.h"
#include "bike.h"
#include "race.h"
#include "racer.h"
#include "path.h"

extern f32 g_clock;
extern u32 g_state_frames;
extern s16 D_800D4920[];
extern f32 D_800D4940[];
extern Vec2f D_800D4978[];
extern f32 D_800A21B0;
extern f32 D_800A21B4;

void RR_riderSoundsUpdate(Rider *r);
void RR_vec2Copy(Vec2f *src, Vec2f *dst);
f32 RR_vec2Length(Vec2f *v);
f32 RR_clampF(f32 x, f32 min, f32 max);
void func_8004F52C(Vec2f *out, Racer *r);
f32 func_8004F2D0(Racer *r);
void func_80012A30(Vec3f *src, Vec2f *dst);
f32 RR_bezier2Radius(Vec2f *a, Vec2f *b, Vec2f *c, f32 t);
f32 RR_randF(f32 max);
void func_8003F0E8(Rider *r);
void func_800404BC(Racer *p, u16 *pressed, u16 *held, f32 *throttle, f32 *brake, Vec3f *steer);
void func_8004F174(Racer *r, Vec2f *out, f32 t);
s32 func_8004F398(Racer *r);
void func_8004F494(Racer *r);
void func_8004F588(Racer *r);
s32 RR_pathCross(Racer *r, Vec2f *p, s32 *idx, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir);
void func_80050F64(Racer *r);
s32 func_80052038(Racer *r);
void RR_cpuPickOffset(Racer *r);
f32 RR_cpuRandOffset(Racer *r);
void RR_cpuAttack(Racer *r, u16 *held);
void func_80055660(Racer *r, s32 seg, f32 t, u16 *held, f32 *throttle);
s32 RR_racerFindNode(Racer *r);
void func_80063B7C(Racer *r);
f32 func_8009C830(f32 x);

void func_8004EAD0(Racer *r) {
    Vec3f v;
    u16 a;
    u16 b;
    f32 c;
    f32 d;

    a = b = 0;
    c = d = 0.0f;
    RR_riderSoundsUpdate(r->rider);
    RR_vec3Zero(&v);
    if (r->unk10C != NULL) {
        r->unk10C(r, &a, &b, &c, &d, &v);
    }
    r->unk110(r, a, b, c, d, &v);
}

// Drives a computer rider: follows the track path, leans towards the wanted offset
// (Racer104.unk94) and works out the buttons and throttle.
void func_8004EB6C(Racer *r) {
    Vec3f steer;
    Vec2f p;
    Vec2f out;
    Vec2f out2;
    u16 held = 0;
    u16 pressed = 0;
    s32 idx;
    f32 dist;
    f32 t;
    s32 idx2;
    f32 dist2;
    f32 t2;
    f32 throttle;
    f32 brake;
    Rider *rd = r->rider;
    Bike *bk = r->bike;
    RacerF8 *g = r->unkF8;
    RacerF0 *f = r->unkF0;
    Racer104 *q = r->unk104;
    PathSeg *s;
    s32 seg;
    f32 old = f->dist;
    f32 radius;
    f32 force;
    f32 x;
    f32 k;
    f32 a;
    f32 b;
    f32 lean;

    RR_riderSoundsUpdate(rd);
    func_8004F494(r);
    func_8004F588(r);
    if (g_clock > q->unk8C) {
        q->unk8 = RR_cpuRandOffset(r);
        q->unk8C = g_clock + 15.0f + RR_randF(10.0f);
    }
    if ((g_state_frames & 0x3F) == r->unk0 * 2 && r->rider->unk7F6 == 0 && func_8004F398(r)) {
        func_80063B7C(r);
        func_8003F0E8(rd);
    }
    if (0.0f <= f->unk0) {
        if (g_state_frames % 28 != r->unk0 * 2) {
            return;
        }
        seg = RR_racerFindNode(r);
        if (seg != -1) {
            idx = seg;
            func_80012A30(&rd->unkDC, &f->dir);
            if (!RR_pathCross(r, (Vec2f *)&bk->body.pos, &idx, &f->dist, &f->t, &out, &f->dir)) {
                return;
            }
            if (!func_80052038(r)) {
                return;
            }
            f->seg = idx;
            f->unk0 = -1.0f;
        }
    } else {
        idx = f->seg;
        if (!RR_pathCross(r, (Vec2f *)&bk->body.pos, &idx, &dist, &t, &out, &f->dir) || !func_80052038(r)) {
            func_80050F64(r);
            return;
        }
        f->seg = idx;
        f->dist = dist;
        f->t = t;
    }
    r->unkEC->unk8 = (f->dist - old) * g_frame_rate;
    func_8004F174(r, &p, 0.24f);
    idx2 = f->seg;
    if (!RR_pathCross(r, &p, &idx2, &dist2, &t2, &out2, &f->unk1C)) {
        func_80050F64(r);
        return;
    }
    RR_cpuPickOffset(r);
    s = &D_800A21C8[idx2];
    radius = -RR_bezier2Radius(&s->a, &s->b, &s->c, t2);
    a = f->dist;
    b = g->unk8;
    x = RR_clampF(a - q->unk94, -b, b);
    if (radius != 0.0f) {
        force = rd->body.params.mass * rd->body.speed * rd->body.speed / radius;
    } else {
        force = 0.0f;
    }
    force *= 1.2f;
    k = q->unk0;
    lean = func_8009C830((force - (-k * -x - 2.0f * sqrtf(k * rd->body.params.mass) * (rd->body.vel.x * f->dir.x + rd->body.vel.y * f->dir.y)))
        / (rd->body.params.mass * (rd->unk9C * 0.95f + 0.05f) * D_8009F260.unk0[0]));
    a = rd->unk4A4;
    b = rd->unk4A8;
    lean = RR_clampF(lean, -a + b, a + b);
    if ((rd->point[1].unk20 == 3 || g->unk20 * rd->point[1].unk10 < rd->unk4B0)
        && (rd->point[0].unk20 == 3 || g->unk1C * rd->point[0].unk10 < rd->unk4B0)) {
        q->unk9C += g_frame_dt;
        if (lean < 0.0f) {
            lean = RR_clampF(lean + q->unk9C, -3.1415927f, 0.0f);
        } else {
            lean = RR_clampF(lean - q->unk9C, 0.0f, 3.1415927f);
        }
    } else {
        q->unk9C = 0.0f;
    }
    q->unk98 = lean;
    if (D_800D77A0[D_800D7620.leader].unk0 != NULL) {
        q->unk14 = D_800D77A0[D_800D7620.leader].unk0;
    }
    func_80055660(r, f->seg, f->t, &held, &throttle);
    RR_cpuAttack(r, &held);
    held ^= q->unkA2;
    q->unkA2 = 0;
    pressed = held & (held ^ q->unkA0);
    q->unkA0 = held;
    if (held & 0x4000) {
        pressed |= 0x4000;
    }
    steer.y = 0.0f;
    steer.z = 0.0f;
    steer.x = lean;
    brake = 0.0f;
    if (r->unk10C != NULL) {
        r->unk10C(r, &pressed, &held, &throttle, &brake, &steer);
    }
    if (r->bike->unk5C4 != 0.0f) {
        func_800404BC(r, &pressed, &held, &throttle, &brake, &steer);
    }
    r->unk110(r, pressed, held, throttle, brake, &steer);
}

// Where the rider will be after t seconds (x and y), with the smoothed acceleration.
void func_8004F174(Racer *r, Vec2f *out, f32 t) {
    Rider *rd = r->rider;
    Vec2f acc;

    func_8004F52C(&acc, r);
    out->x = rd->body.pos.x + t * rd->body.vel.x + t * acc.x * 0.5f;
    out->y = rd->body.pos.y + t * rd->body.vel.y + t * acc.y * 0.5f;
}

void func_8004F20C(Racer *r, Vec3f *in, f32 t, Vec3f *out) {
    Rider *rd = r->rider;
    Vec2f acc;

    func_8004F52C(&acc, r);
    out->x = in->x + t * rd->body.vel.x + t * acc.x * 0.5f;
    out->y = in->y + t * rd->body.vel.y + t * acc.y * 0.5f;
    out->z = in->z + t * rd->body.vel.z + t * rd->body.accel.z;
}

// Speed along the rider's heading.
f32 func_8004F2D0(Racer *r) {
    Rider *rd = r->rider;

    return RR_vec3Dot(&rd->unkB8, &rd->body.vel);
}

// How far a is ahead of b along the track.
f32 func_8004F2F4(Racer *a, Racer *b) {
    return D_800D77A0[a->info->unk40].dist - D_800D77A0[b->info->unk40].dist;
}

f32 func_8004F330(Racer *a, Racer *b) {
    return b->unkEC->unk4 - a->unkEC->unk4;
}

// Cosine of the angle between a and b, over |a| only.
f32 func_8004F348(Vec2f *a, Vec2f *b) {
    return (a->x * b->x + a->y * b->y) / RR_vec2Length(a);
}

// 1 after three checks in a row outside unk104's range with the smoothed speed below 11.18.
s32 func_8004F398(Racer *r) {
    f32 y = r->unkEC->unk4;

    if (r->unk104->unkA8 < y && y < r->unk104->unkB4) {
        return 0;
    }
    if (D_800D4940[r->unk0] < 11.17575f) {
        D_800D4920[r->unk0]++;
    } else {
        D_800D4920[r->unk0] = 0;
    }
    if (D_800D4920[r->unk0] >= 3) {
        D_800D4920[r->unk0] = 0;
        return 1;
    }
    return 0;
}

f32 func_8004F45C(Racer *r) {
    return D_800D4940[r->unk0];
}

void func_8004F478(Racer *r) {
    D_800D4940[r->unk0] = 0.0f;
}

// Smooths the speed over D_800A21B0 seconds.
void func_8004F494(Racer *r) {
    f32 n = RR_clampF(D_800A21B0 * g_frame_rate, 1.0f, 10000.0f);
    f32 s = func_8004F2D0(r);

    D_800D4940[r->unk0] = (n - 1.0f) * D_800D4940[r->unk0] / n + s / n;
}

void func_8004F52C(Vec2f *out, Racer *r) {
    RR_vec2Copy(&D_800D4978[r->unk0], out);
}

void func_8004F55C(Racer *r) {
    D_800D4978[r->unk0].x = 0.0f;
    D_800D4978[r->unk0].y = 0.0f;
}

// Smooths the acceleration over D_800A21B4 seconds.
void func_8004F588(Racer *r) {
    f32 n = RR_clampF(D_800A21B4 * g_frame_rate, 1.0f, 10000.0f);
    f32 m = n - 1.0f;

    D_800D4978[r->unk0].x = m * D_800D4978[r->unk0].x / n + r->rider->body.accel.x / n;
    D_800D4978[r->unk0].y = m * D_800D4978[r->unk0].y / n + r->rider->body.accel.y / n;
}
