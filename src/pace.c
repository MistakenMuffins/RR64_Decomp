// How fast a computer rider goes (0x80055660 - 0x80056000). func_80055660 looks along the path for
// bends that are too tight for the speed, then sets the throttle, or the brake button when the
// speed has to come down.
#include "common.h"
#include "include_asm.h"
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

// func_80055660's constants.
const f32 D_80005050 = 0.949999988f;
const f32 D_80005054 = 0.0500000007f;
const f32 D_80005058 = 15.6460505f;
const f32 D_8000505C = 0.5f;
const f32 D_80005060 = 0.00999999978f;
const f32 D_80005064 = 1.48352981f;
const f32 D_80005068 = 1.48352981f;
const f32 D_8000506C = 0.5f;
const f32 D_80005070 = 0.392699093f;
const f32 D_80005074 = 0.25f;
const f32 D_80005078 = 0.75f;
const f32 D_8000507C = 5000.0f;
const f32 D_80005080 = 1000.0f;
const f32 D_80005084 = 0.0299999993f;

INCLUDE_ASM("asm/nonmatchings/pace", func_80055660);

// Throttle factor by how far r is behind the racer it's after: 1 up to Racer100.unkC, then towards
// Racer100.unk4.
f32 func_80055C40(Racer *r) {
    Racer100 *p = r->unk100;
    Racer *o = r->unk104->unk14;
    f32 d;
    f32 k;

    if (D_800D7620.unk0 != 0 && o != NULL && !o->rider->unk7F6 && !(r->unkF0->unk0 >= 0.0f)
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

    if (D_800D7620.unk0 != 0 && o != NULL && !o->rider->unk7F6 && !(r->unkF0->unk0 >= 0.0f)) {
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
