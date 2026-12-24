// Riders close to each other and how the field is kept together (0x80079D10 - 0x8007A3D8): less drag near
// another rider, the push that keeps two apart and the help for whoever is behind.
#include "common.h"
#include "bike.h"
#include "race.h"
#include "racer.h"

extern s32 D_800A6418;          // speed class
extern f32 D_800A6458[];        // top speed by class
extern f32 D_800A76C0[];        // gap for the full effect, by class
extern f32 D_800A76E0[];        // Rider.unk9C at normal speed, by class
extern Racer D_800D8570[];

f32 RR_clampF(f32 x, f32 lo, f32 hi);

// Two riders within 25 of each other, n from b to a: one that rides straight away from the other gets less drag.
void func_80079D10(Racer *a, Racer *b, Vec3f *n, f32 d) {
    Rider *ra = a->rider;
    Rider *rb = b->rider;
    f32 k;

    if (ra->unk7F6 || rb->unk7F6) {
        return;
    }
    if (ra->body.speed < 15.0f || rb->body.speed < 15.0f) {
        return;
    }
    k = 1.0f - d / 25.0f;
    if (RR_vec3Dot(&ra->body.vel, n) / ra->body.speed > 0.707f) {
        ra->unk508 = 1.0f - k * 0.1f;
    }
    if (-RR_vec3Dot(&rb->body.vel, n) / rb->body.speed > 0.707f) {
        rb->unk508 = 1.0f - k * 0.1f;
    }
}

// The one further back is pushed away from the other, stronger the closer they are.
void func_80079E38(Racer *a, Racer *b, Vec3f *n, f32 d) {
    Rider *ra = a->rider;
    Rider *rb = b->rider;
    Vec3f v;

    if (ra->unk7F6 || rb->unk7F6) {
        return;
    }
    if (ra->body.speed < 15.0f || rb->body.speed < 15.0f) {
        return;
    }
    if (d < 4.0f) {
        d = 4.0f;
    }
    RR_vec3Scale(n, &v, 480.0f / d);
    if (a->info->unk40 > b->info->unk40) {
        RR_vec3Add(&ra->body.force, &v, &ra->body.force);
    } else {
        RR_vec3Sub(&rb->body.force, &v, &rb->body.force);
    }
}

// The same between two players, and stronger.
void func_80079F38(Racer *a, Racer *b, Vec3f *n, f32 d) {
    Rider *ra = a->rider;
    Rider *rb = b->rider;
    Vec3f v;

    if (ra->unk7F6 || rb->unk7F6) {
        return;
    }
    if (ra->body.speed < 15.0f || rb->body.speed < 15.0f) {
        return;
    }
    if (d < 4.0f) {
        d = 4.0f;
    }
    RR_vec3Scale(n, &v, 800.0f / d);
    if (a->info->unk40 > b->info->unk40) {
        RR_vec3Add(&ra->body.force, &v, &ra->body.force);
    } else {
        RR_vec3Sub(&rb->body.force, &v, &rb->body.force);
    }
}

// Rubber band: sets how fast a racer's bike can go, by how far behind or ahead it is.
void func_8007A038(Racer *r) {
    Rider *rd = r->rider;
    TrackPos *pos = D_800D77A0;
    f32 f;
    f32 gap;
    s32 ref = D_800D7620.unk44;
    f32 mean = D_800D7620.unk4C;

    if (D_800A6578 == 1 && r->info->unk40 <= (s32)mean
        && D_800D8570[0].rider->body.speed < D_800A6458[D_800A6418] * 0.8125f
        && D_800D8570[0].rider->body.speed > D_800A6458[D_800A6418] * 0.875f) {
        f = 1.0f - g_surface_props[rd->obj[1].surface].unk0[2];
        rd->unk98 = f;
        rd->unk9C = D_800A76E0[D_800A6418] * f * f;
        return;
    }
    if (D_800D7620.unk60) {
        if (r->unkF0->unk0 >= 0.0f) {
            if (r->info->unk40 != ref) {
                gap = pos[ref].dist - (pos[r->info->unk40].dist + (rd->unk7EC - r->unkF0->unk4));
            } else {
                gap = 0.0f;
            }
        } else {
            gap = pos[(s32)mean].dist - pos[r->info->unk40].dist;
        }
    } else {
        gap = pos[D_800D7620.leader].dist - pos[r->info->unk40].dist;
        if (gap < D_800D7620.unkC * -0.23f) {
            gap += D_800D7620.unkC;
        }
        if (gap > D_800D7620.unkC * 0.77f) {
            gap -= D_800D7620.unkC;
        }
    }
    f = 1.0f;
    if (D_800D7620.unk60) {
        if (D_800D7620.perps > 0) {
            f += 8.0f / D_800D7620.perps * 0.012f * (r->info->unk40 - mean);
        }
    } else {
        gap *= 2.0f;
    }
    if (gap > 0.0f) {
        if (r->unk26) {
            f += RR_clampF(gap / (D_800A76C0[D_800A6418] * r->unk100->unk1C), 0.0f, 1.0f) * 0.15f;
        } else {
            f += RR_clampF(gap / D_800A76C0[D_800A6418], 0.0f, 1.0f) * 0.15f;
        }
    } else {
        if (r->unk26) {
            f += RR_clampF(gap / (D_800A76C0[D_800A6418] * r->unk100->unk1C), -1.0f, 0.0f) * 0.15f;
        } else {
            f += RR_clampF(gap / D_800A76C0[D_800A6418], -1.0f, 0.0f) * 0.15f;
        }
    }
    f = RR_clampF(f, 0.75f, 1.25f) * (1.0f - g_surface_props[rd->obj[1].surface].unk0[2]);
    rd->unk98 = f;
    rd->unk9C = D_800A76E0[D_800A6418] * f * f;
}
