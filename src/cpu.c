// Computer riders (0x80051150 - 0x800526D8): setting up a racer's driving state, its tables
// (D_800A3460 / D_800A3D80 / D_800A24F0 / D_800A4310 entries by id), the control hook that
// reads no pad (RR_cpuReadControls) and following the track path (RR_cpuFollowPath).
// func_800516B8 doesn't match yet (notes in nonmatching/cpu.c).
#include "common.h"
#include "include_asm.h"
#include "bike.h"
#include "event.h"
#include "path.h"
#include "race.h"
#include "racer.h"
#include "road.h"
#include "state.h"

extern RacerF4 D_800A3460[];
extern RacerF8 D_800A3D80[];
extern RacerFC D_800A24F0[];
extern Racer100 D_800A4310[];
extern Racer104 D_800D4A00[];
extern Racer D_800D8570[];
extern u32 D_800A656C;      // racer count
extern u16 D_800A54E2;
extern u16 D_800A24C6;
extern f32 D_800A6458[];
extern s32 D_800A6418;

s32 RR_pathCross(Racer *r, Vec2f *p, s32 *idx, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir);
void func_80050F64(Racer *r);
void func_800597A0(Rider *r);
void func_8005980C(Rider *r);
f32 RR_randF(f32 max);
f32 RR_minF(f32 a, f32 b);
f32 RR_clampF(f32 x, f32 min, f32 max);
void RR_vec3Zero(Vec3f *v);
void RR_vec2Copy(Vec2f *src, Vec2f *dst);
void func_80012A30(Vec2f *src, Vec2f *dst);
void func_80040558(Racer *p, u16 *pressed, u16 *held, f32 *throttle, f32 *brake, Vec3f *steer);
s32 func_800507B0(Vec2f *p, s32 *idx, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir);
void func_80063B50(u16 *counts, s32 event, char *name, s32 kind);
f32 func_800674C4(PathNode *nodes, RacerInfo *info, s32 node, f32 t);
f32 func_80068D0C(RacerInfo *info);
void func_8004F478(Racer *r);
void func_8004F494(Racer *r);
void func_8004F55C(Racer *r);
f32 RR_cpuRandOffset(Racer *r);
s32 func_8005A9DC(Racer *r);
void func_80051150(Racer *r, s32 arg1);
void func_80051428(Racer *r);
s32 func_80052038(Racer *r);
f32 func_80052668(Racer *r);

void func_80051150(Racer *r, s32 arg1) {
    Vec2f out;
    f32 t;
    RacerF0 *f = r->unkF0;
    Rider *rd = r->rider;
    RacerEC *e = r->unkEC;
    s32 i;

    f->unk0 = -1.0f;
    f->unk4 = 0.0f;
    f->seg = 0;
    f->dist = 0.0f;
    f->t = 0.0f;
    f->dir.x = rd->unkDC.x;
    f->dir.y = rd->unkDC.y;
    f->unk1C.x = rd->unkDC.x;
    f->unk1C.y = rd->unkDC.y;
    f->unk24 = 0;
    e->unk0 = r->info->unk0;
    e->unkC = 0;
    e->unk10 = 0;
    e->unk14 = 0;
    e->unk18 = 0;
    e->unk1C = 0;
    e->unk20 = 0;
    e->unk24 = 0;
    for (i = 0; i < 14; i++) {
        e->unk28[i] = 0;
    }
    e->unk36 = 0;
    e->unk38 = 0;
    e->unk3A = 0;
    e->unk3C = 0;
    e->unk3E = 0;
    for (i = 0; i < 9; i++) {
        e->unk40[i] = 0;
    }
    RR_pathCross(r, (Vec2f *)&rd->body.pos, &f->seg, &r->unk104->unk4, &t, &out, &f->dir);
    func_800597A0(r->rider);
}

void func_80051268(Racer *r) {
    RacerF0 *f = r->unkF0;
    Rider *rd = r->rider;
    RacerEC *e = r->unkEC;

    f->unk0 = -1.0f;
    f->dist = 0.0f;
    f->t = 0.0f;
    f->dir.x = rd->unkDC.x;
    f->dir.y = rd->unkDC.y;
    f->unk1C.x = rd->unkDC.x;
    f->unk1C.y = rd->unkDC.y;
    e->unkC = 0;
    e->unk10 = 0;
    e->unk14 = 0;
    e->unk18 = 0;
    e->unk36 = 0;
    e->unk38 = 0;
    e->unk3A = 0;
}

// arg1 (a stack address in the caller) is only passed on; func_80051150 ignores it.
void func_800512C8(Racer *r, s32 arg1) {
    RacerF8 *g = r->unkF8;
    Racer104 *q = r->unk104;

    D_800D5AA0[r->unk0] = D_800A6400;
    D_800A24C6 = D_800A54E2;
    func_80051150(r, arg1);
    func_80051428(r);
    q->unk8 = RR_cpuRandOffset(r);
    q->unk8C = g_clock + 15.0f + RR_randF(10.0f);
    q->unk0 = g->unk4;
    q->unkC = D_800A6458[D_800A6418];
    q->unk10 = func_80052668(r) * 1.1f;
    q->unk14 = NULL;
    q->unk18 = g_clock + 5.0f + r->unk0 * 0.065f;
    q->unk9C = 0;
    q->unkA0 = 0;
    q->unkA2 = 0;
    if (D_800D8570[0].unk26 == 0) {
        q->unk14 = &D_800D8570[0];
    }
    r->unkF0->unk24 = 0;
    func_8004F478(r);
    func_8004F55C(r);
    func_800597A0(r->rider);
}

void func_80051428(Racer *r) {
    Racer104 *q = r->unk104;
    Rider *rd = r->rider;
    RacerF8 *g = r->unkF8;
    RacerEC *e = r->unkEC;
    f32 *ta;
    f32 *tb;
    f32 *t;
    f32 v;
    f32 w;
    s32 i;

    q->unk0 = g->unk4;
    q->unk1C = 0;
    q->unk20 = 0;
    q->unk24 = 0;
    for (i = 0; i < 14; i++) {
        q->unk28[i] = 0;
        q->unk60[i] = 0;
    }
    q->unk70 = 0.0f;
    q->unk74 = q->unk78 = q->unk70;
    q->unk84 = -1.0f;
    q->unk88 = g_clock + r->unkFC->unkB0 * 0.3f;
    v = RR_randF(r->unkFC->unkB0);
    t = D_8009F260.unk0;
    w = q->unk88 + v;
    q->unk90 = g_clock;
    ta = t + 4;
    q->unk88 = w;
    tb = t + 12;
    e->unkC = 0;
    e->unk10 = 0;
    e->unk14 = 0;
    e->unk18 = 0;
    e->unk36 = 0;
    e->unk38 = 0;
    e->unk3A = 0;
    rd->point[0].unk1C = (g->unkC + 1.0f) * ta[rd->point[0].unk14];
    rd->point[0].unk18 = (g->unk10 + 1.0f) * tb[rd->point[0].unk14];
    rd->point[1].unk1C = (g->unkC + 1.0f) * ta[rd->point[1].unk14];
    rd->point[1].unk18 = (g->unk10 + 1.0f) * tb[rd->point[1].unk14];
    rd->unkA4 = g->unk14 * RR_minF(rd->point[0].unk1C, rd->point[1].unk1C);
}

// Control hook for a computer rider: no buttons from a pad.
void RR_cpuReadControls(Racer *r, u16 *a, u16 *b, f32 *c, f32 *d, Vec3f *v) {
    u32 i;
    f32 m;

    *a &= 0xF;
    *b = (*b & 0xF) | 0x10;
    if (r->unkF4->type == 1) {
        m = -1000.0f;
        for (i = 0; i < D_800A656C; i++) {
            if (D_800D8570[i].unk26 == 0 && m < D_800D8570[i].rider->unk490) {
                m = D_800D8570[i].rider->unk494;
            }
        }
        if (-1000.0f < m) {
            *c = RR_clampF(m, 1000.0f, r->rider->params.unk0);
        }
    }
    *d = 0.0f;
    RR_vec3Zero(v);
}

const f32 D_80004E84 = 0.5f;
const f32 D_80004E88 = 0.99f;
const f32 D_80004E8C = 0.01f;
const f32 D_80004E90 = 1.0f;
const f32 D_80004E94 = 0.25f;
const f32 D_80004E98 = 0.75f;

INCLUDE_ASM("asm/nonmatchings/cpu", func_800516B8);

// Looks up the racer's three tables by the ids in its D_800A3460 entry, and its D_800D4A00 slot.
void func_80051E24(Racer *r) {
    s32 i;

    for (i = 0;; i++) {
        if (D_800A3D80[i].id == r->unkF4->unkD) {
            r->unkF8 = &D_800A3D80[i];
            break;
        }
    }
    for (i = 0;; i++) {
        if (D_800A24F0[i].id == r->unkF4->unkE) {
            r->unkFC = &D_800A24F0[i];
            break;
        }
    }
    for (i = 0;; i++) {
        if (D_800A4310[i].id == r->unkF4->unkF) {
            r->unk100 = &D_800A4310[i];
            break;
        }
    }
    r->unk104 = &D_800D4A00[r->unk0];
}

// Picks the racer's D_800A3460 entry, the r->unk0'th one of this type (the table wraps at type
// 12), then the same lookups as func_80051E24.
void func_80051F00(Racer *r, s32 type) {
    s32 i;
    s32 n;
    RacerF4 *p;
    RacerF4 *q;

    n = 0;
    r->unkF4 = NULL;
    for (i = 0;; i++) {
        q = &D_800A3460[i];
        if (q->type == 12) {
            i = 0;
        }
        p = &D_800A3460[i];
        if (p->type == type) {
            if (n == r->unk0) {
                r->unkF4 = p;
                break;
            }
            n++;
        }
    }
    for (i = 0;; i++) {
        if (D_800A3D80[i].id == r->unkF4->unkD) {
            r->unkF8 = &D_800A3D80[i];
            break;
        }
    }
    for (i = 0;; i++) {
        if (D_800A24F0[i].id == r->unkF4->unkE) {
            r->unkFC = &D_800A24F0[i];
            break;
        }
    }
    for (i = 0;; i++) {
        if (D_800A4310[i].id == r->unkF4->unkF) {
            r->unk100 = &D_800A4310[i];
            break;
        }
    }
    r->unk104 = &D_800D4A00[r->unk0];
}

// Keeps the racer's place along the track (RacerEC, info) up to date. For a racer far off the road,
// or finding the path again, track distance gained beyond what it rode counts as skipped. Passing
// 1%, 2.5% and 5% of the race distance reports events 0x29, 0x2A and 0x2B; in state 23 the last one
// also takes the controls over (func_80040558) and leaves for the state's alt 6 seconds later.
// Returns 0 if the racer can't be placed on the track.
s32 func_80052038(Racer *r) {
    Vec2f out;
    Vec2f dir;
    f32 dist;
    f32 t;
    RacerEC *e = r->unkEC;
    s32 back = 0;
    f32 skipped = 0.0f;
    f32 moved;
    f32 left;
    f32 right;
    f32 past_left;
    f32 past_right;
    f32 rode;
    Event *ev;

    RR_vec2Copy(&r->unkF0->dir, &dir);
    if (r->info->unk48 == 0 && r->info->unk4A == 0) {
        return 1;
    }
    if (0.0f <= r->unkF0->unk0) {
        back = 1;
    }
    if (!func_800507B0((Vec2f *)&r->bike->body.pos, &e->unk0, &dist, &t, &out, &dir)) {
        return 0;
    }
    e->unk4 = dist;
    moved = func_800674C4(D_800A6544, r->info, e->unk0, t);
    right = D_800A6544[e->unk0].unk5 * 0.15f + (D_800A6544[e->unk0].unk7 & 0x1F) * 0.3f + (D_800A6544[e->unk0].unk7 >> 5);
    left = D_800A6544[e->unk0].unk4 * 0.15f + (D_800A6544[e->unk0].unk6 & 0x1F) * 0.3f + (D_800A6544[e->unk0].unk6 >> 5);
    past_left = -e->unk4 - left;
    past_right = e->unk4 - right;
    if ((past_left > 8.0f && e->unk4 < -16.0f) || (past_right > 8.0f && e->unk4 > 16.0f)) {
        if (r->info->unk24 == 0) {
            r->info->unk1C = r->rider->unk7EC;
            r->info->unk14 = 0.0f;
        }
        r->info->unk24 = 1;
        r->info->unk14 += moved;
    } else if (back) {
        r->info->unk24 = 0;
        rode = r->rider->unk7EC - r->unkF0->unk4;
        if (rode < moved) {
            skipped += moved - rode;
        }
        r->info->unk14 = 0.0f;
        r->info->unk1C = -1.0f;
    } else {
        if (r->info->unk24 == 1) {
            rode = r->rider->unk7EC - r->info->unk1C;
            if (rode < r->info->unk14) {
                skipped += r->info->unk14 - rode;
            }
        }
        r->info->unk24 = 0;
        r->info->unk1C = -1.0f;
        r->info->unk14 = 0.0f;
    }
    r->info->unk18 += skipped;
    if (r->info->unk18 - skipped < D_800D7620.unk14 * 0.01f && D_800D7620.unk60 != 0
        && r->info->unk18 > D_800D7620.unk14 * 0.01f) {
        func_80063B50(r->unk2C, 0x29, r->name, 0);
    }
    if (r->info->unk18 - skipped < D_800D7620.unk14 * 0.025f && D_800D7620.unk60 != 0
        && r->info->unk18 > D_800D7620.unk14 * 0.025f) {
        func_80063B50(r->unk2C, 0x2A, r->name, 0);
    }
    if (r->info->unk18 - skipped < D_800D7620.unk14 * 0.05f && D_800D7620.unk60 != 0
        && r->info->unk18 > D_800D7620.unk14 * 0.05f) {
        func_80063B50(r->unk2C, 0x2B, r->name, 0);
        if (g_state == 23) {
            r->unk10C = func_80040558;
            ev = func_80079190();
            ev->time = D_800A1818 + 6.0f;
            ev->kind = 4;
            ev->target = RR_stateSetNext;
            ev->arg = g_state_links[g_state].alt;
            D_800A658C = func_800791B0(ev, D_800A658C);
        }
    }
    D_800D77A0[r->info->unk40].dist = func_80068D0C(r->info);
    return 1;
}

// Follows the track path: every 28 frames a racer off the path (unkF0->unk0 >= 0) tries to get
// back on; one on it tracks its segment, or drops off when that fails.
void RR_cpuFollowPath(Racer *r) {
    Rider *rd = r->rider;
    Bike *bk = r->bike;
    RacerF0 *f = r->unkF0;
    Vec2f out;
    s32 idx;
    s32 seg;

    func_8005980C(rd);
    func_8004F494(r);
    if (0.0f <= f->unk0) {
        if (g_state_frames % 28 == r->unk0 * 2) {
            seg = func_8005A9DC(r);
            if (seg != -1) {
                idx = seg;
                func_80012A30((Vec2f *)&rd->unkDC, &f->dir);
                if (RR_pathCross(r, (Vec2f *)&bk->body.pos, &idx, &f->dist, &f->t, &out, &f->dir)) {
                    if (func_80052038(r)) {
                        f->seg = idx;
                        f->unk0 = -1.0f;
                    }
                }
            }
        }
    } else {
        seg = f->seg;
        if (!RR_pathCross(r, (Vec2f *)&bk->body.pos, &seg, &f->dist, &f->t, &out, &f->dir) || !func_80052038(r)) {
            func_80050F64(r);
        } else {
            f->seg = seg;
        }
    }
}

void func_8005264C(Racer *r) {
    func_8005980C(r->rider);
}

f32 func_80052668(Racer *r) {
    Rider *rd = r->rider;
    f32 k = rd->unk9C * 0.95f + 0.05f;
    f32 m;
    f32 v;
    f32 b = rd->point[1].unk1C;
    f32 a = rd->point[0].unk1C;

    m = (a <= b) ? a : b;
    v = D_800A6458[D_800A6418];
    return v * v / (m * k * D_8009F260.unk0[0]);
}
