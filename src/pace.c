// How fast a computer rider goes (0x80055660 - 0x80056000). func_80055660 looks along the path for
// bends that are too tight for the speed, then sets the throttle, or the brake button when the
// speed has to come down.
#include "common.h"
#include "bike.h"
#include "race.h"
#include "racer.h"
#include "path.h"

extern u32 D_800A6578;      // players
extern f32 D_800A24E0;

s32 RR_signI(f32 x);
f32 RR_clampF(f32 x, f32 lo, f32 hi);
void RR_swapF(f32 *a, f32 *b);
f32 RR_vec2Distance(Vec2f *a, Vec2f *b);
void RR_vec2Copy(Vec2f *src, Vec2f *dst);
f32 RR_bezier2Radius(Vec2f *a, Vec2f *b, Vec2f *c, f32 t);
f32 func_8004F2D0(Racer *r);
f32 func_8004F2F4(Racer *a, Racer *b);
f32 func_80055C40(Racer *r);
f32 func_80055D60(Racer *r);
f32 func_80055EC4(Racer *r);

// Sets a computer rider's throttle and brake button (0x10 in held); seg and t are its place on the path.
void func_80055660(Racer *r, s32 seg, f32 t, u16 *held, f32 *throttle) {
    Vec2f at;
    f32 lo;
    f32 hi;
    Rider *rd = r->rider;
    RacerF0 *f = r->unkF0;
    RacerF8 *g = r->unkF8;
    Racer104 *q = r->unk104;
    f32 far;
    f32 grip = rd->unk9C * 0.95f + 0.05f;
    f32 dist;
    f32 slow;
    f32 radius;
    f32 acc;
    f32 want;
    f32 have;
    f32 load;
    f32 lean;
    f32 rate;
    f32 max;
    f32 sq;
    f32 x;
    f32 turn;               // t of the segment's turning point
    f32 rpm;                // throttle for the next frame
    f32 speed;
    PathSeg *s;
    s32 i;

    if (f->unk0 >= 0.0f) {
        *throttle = rd->params.unk0;
        return;
    }
    // rpm's first zero is unused; it's inferred from an extra register copy in the ROM.
    slow = dist = rpm = 0.0f;
    if (!f->unk24) {
        load = rd->point[1].unk1C >= rd->point[0].unk1C ? rd->point[0].unk1C : rd->point[1].unk1C;
        x = (rd->body.speed - 15.64605f) / (grip * D_8009F260.unk0[0] * load * g->unk18);
        far = x * (rd->body.speed + 15.64605f) * 0.5f;
        at.x = rd->body.pos.x;
        at.y = rd->body.pos.y;
        for (i = -1; i < 6; i++) {
            if (D_800D7620.unk0 != NULL && seg + i == D_800A21C4 - 1) {
                if (i <= 0) {
                    f->unk24 = 1;
                }
                break;
            }
            if (i > 0) {
                s = &D_800A21C8[seg + i];
            } else {
                s = &D_800A21C8[seg];
            }
            if (i < 0) {
                radius = fabsf(RR_bezier2Radius(&s->a, &s->b, &s->c, t));
            } else {
                turn = s->unk24;
                if (i == 0 && turn < t) {
                    continue;
                }
                radius = fabsf(s->unk28);
                dist += RR_vec2Distance(&s->mid, &at);
                RR_vec2Copy(&s->mid, &at);
            }
            if (far < dist) {
                break;
            }
            if (q->unk10 < radius || radius <= 0.01f) {
                continue;
            }
            have = grip * D_8009F260.unk0[0] * s->unk40;
            want = rd->body.speed * rd->body.speed / radius;
            hi = (rd->unkA4 * rd->unk4C0 + rd->unk4BC) / (rd->unk4C0 - rd->unkA4 * rd->unk4BC);
            if (rd->unk4C0 * hi - rd->unk4BC < 0.0f) {
                hi = RR_signI(rd->unk4BC) * 1.4835298f;
            }
            lo = rd->unk4BC - rd->unkA4 * rd->unk4C0;
            lo /= rd->unk4C0 + rd->unkA4 * rd->unk4BC;
            if (rd->unk4C0 * lo - rd->unk4BC > 0.0f) {
                lo = RR_signI(rd->unk4BC) * 1.4835298f;
            }
            if (hi < lo) {
                RR_swapF(&lo, &hi);
            }
            if (s->unk28 > 0.0f) {
                sq = lo;
            } else {
                sq = hi;
            }
            sq *= have;
            sq = fabsf(sq);
            acc = want - sq;
            if (acc > 0.0f) {
                slow = sqrtf(radius * acc);
                x = slow / (have * rd->point[0].unk1C * g->unk18);
                if (dist < x * (2.0f * rd->body.speed - slow) * 0.5f) {
                    break;
                }
                slow = 0.0f;
            }
        }
    }
    rate = func_80055C40(r);
    speed = func_80055EC4(r);
    max = func_80055D60(r);
    lean = RR_clampF(rd->unk4A4, 0.3926991f, 2.8274333f);
    if (rd->body.speed <= speed && rd->body.speed <= max && slow <= 0.0f
        && g->unk20 * rd->point[1].unk10 > rd->unk4B0 && q->unk9C <= 0.0f
        && q->unk98 <= rd->unk4A8 + lean && rd->unk4A8 - lean <= q->unk98) {
        rpm = rd->params.unk0 * (r->unk100->unk20 * 0.25f + 0.75f) * rate;
        *throttle = rpm;
    } else {
        rpm = RR_clampF(rd->unk490 - 5000.0f, 1000.0f, rd->params.unk0);
        *throttle = rpm;
    }
    if (rd->body.speed * 0.03f < slow && rd->point[0].unk20 != 3 && g->unk1C * rd->point[0].unk10 > rd->unk4B0) {
        *held |= 0x10;
    }
}

// Throttle factor by how far r is behind the racer it's after: 1 up to Racer100.unkC, then towards
// Racer100.unk4.
f32 func_80055C40(Racer *r) {
    Racer100 *p = r->unk100;
    Racer *o = r->unk104->unk14;
    f32 d;
    f32 k;

    if (D_800D7620.unk0 != NULL && o != NULL && !o->rider->unk7F6 && !(r->unkF0->unk0 >= 0.0f)
        && r->rider->unk48C == r->rider->params.unk48) {
        if (o->unkF0->unk0 >= 0.0f) {
            d = func_8004F2F4(r, o) - (o->rider->unk7EC - o->unkF0->unk4);
        } else {
            d = func_8004F2F4(r, o);
        }
        d -= p->unkC;
        if (!(d <= 0.0f)) {
            k = RR_clampF(d, 0.0f, p->unk8) / p->unk8;
            return k * p->unk4 + (1.0f - k);
        }
    }
    return 1.0f;
}

// Top speed that keeps r's place in the pack behind the leader (447.03: no limit).
f32 func_80055D60(Racer *r) {
    Racer100 *p = r->unk100;
    f32 place = p->unk2C[r->unk0 - D_800A6578];
    Racer *o = r->unk104->unk14;
    f32 mine;
    f32 lead;
    f32 his;
    f32 gap;

    if (!(p->unk24 < 0.0f) && place != 0.0f && r->info->unk40 != 0) {
        mine = D_800D77A0[r->info->unk40].dist + r->rider->body.speed * 0.5f;
        if (o != NULL) {
            his = D_800D77A0[o->info->unk40].dist + o->rider->body.speed * 0.5f;
            lead = D_800D77A0[0].dist + D_800D77A0[0].unk0->rider->body.speed * 0.5f;
            gap = lead - his;
            if (gap > p->unk24 * D_800A24E0) {
                if (lead - RR_clampF(gap, p->unk24, p->unk28) * place < mine) {
                    return r->unk104->unkC * 0.76f;
                }
            }
        }
    }
    return 447.03f;
}

// Top speed when r is ahead of the racer it's after (447.03: no limit).
f32 func_80055EC4(Racer *r) {
    Racer100 *p = r->unk100;
    Racer *o = r->unk104->unk14;
    f32 d;
    f32 k;
    f32 f;

    if (D_800D7620.unk0 != NULL && o != NULL && !o->rider->unk7F6 && !(r->unkF0->unk0 >= 0.0f)) {
        d = func_8004F2F4(r, o);
        if (o->unkF0->unk0 >= 0.0f) {
            d -= o->rider->unk7EC - o->unkF0->unk4;
        }
        d -= p->unk18;
        if (!(d <= 0.0f)) {
            k = RR_clampF(d, 0.0f, p->unk14) / p->unk14;
            f = k * p->unk10 + (1.0f - k);
            return RR_clampF(func_8004F2D0(o) * f, r->unk104->unkC * 0.7f, 447.03f);
        }
    }
    return 447.03f;
}
