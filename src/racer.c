// Racer controls and prediction helpers (0x8004EAD0 - 0x8004F640): func_8004EAD0 runs a
// racer's two control hooks (read the controls, then apply them); the rest are small helpers
// on per-racer tables indexed by Racer.unk0: a smoothed speed along the rider's heading
// (D_800D4940), a smoothed 2D acceleration (D_800D4978), predicted positions after t seconds,
// and track-distance differences between two racers. func_8004EB6C (the big one, probably the
// computer riders' driving) doesn't match yet.
#include "common.h"
#include "include_asm.h"
#include "bike.h"

typedef struct RacerInfo {
    u8 pad0[0x40];
    s32 unk40;
} RacerInfo;

typedef struct RacerEC {
    f32 unk0;
    f32 unk4;
} RacerEC;

typedef struct Racer104 {
    u8 pad0[0xA8];
    f32 unkA8;
    u8 padAC[8];
    f32 unkB4;
} Racer104;

typedef struct TrackPos {
    s32 unk0;
    f32 dist;
} TrackPos;

extern TrackPos D_800D77A0[];
extern s16 D_800D4920[];
extern f32 D_800D4940[];
extern Vec2f D_800D4978[];
extern f32 D_800A21B0;
extern f32 D_800A21B4;

void func_8005980C(Rider *r);
void RR_vec2Copy(Vec2f *src, Vec2f *dst);
f32 RR_vec2Length(Vec2f *v);
f32 RR_clampF(f32 x, f32 min, f32 max);
void func_8004F52C(Vec2f *out, Racer *r);
f32 func_8004F2D0(Racer *r);

void func_8004EAD0(Racer *r) {
    Vec3f v;
    u16 a;
    u16 b;
    f32 c;
    f32 d;

    a = b = 0;
    c = d = 0.0f;
    func_8005980C(r->rider);
    RR_vec3Zero(&v);
    if (r->unk10C != NULL) {
        r->unk10C(r, &a, &b, &c, &d, &v);
    }
    r->unk110(r, a, b, c, d, &v);
}

const f32 D_80004D20 = 10.0f;
const f32 D_80004D24 = 15.0f;
const f32 D_80004D28 = -1.0f;
const f32 D_80004D2C = 1.2f;
const f32 D_80004D30 = 0.95f;
const f32 D_80004D34 = 0.05f;
const f32 D_80004D38 = -3.1415927f;

INCLUDE_ASM("asm/nonmatchings/racer", func_8004EB6C);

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
