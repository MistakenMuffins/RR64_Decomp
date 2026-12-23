// Computer riders choosing where to ride across the road (0x800526E0 - 0x80053FE0). All offsets
// are sideways distances from the track path. RR_cpuPickOffset works out the road's edges and a
// wanted offset (Racer104.unk94), moved when one of two other racers (unk1C, unk20) is close.
// RR_cpuAvoidTraffic then builds two lists of free gaps across the road, cutting out strips at the
// edges, vehicles and obstacles (RR_gapListCut), and RR_cpuPickGap picks a gap
// and sets Racer104.unk0 to match.
#include "common.h"
#include "bike.h"

typedef struct RacerInfo {
    u8 pad0[0x20];
    f32 unk20;
    u8 pad24[0x1C];
    s32 unk40;
} RacerInfo;

typedef struct RacerEC {
    s32 unk0;               // track node
    f32 unk4;
} RacerEC;

typedef struct RacerF8 {
    s32 id;
    f32 unk4;
    u8 pad8[0x1C];
    f32 unk24;
    f32 unk28;
    f32 unk2C;
    s32 unk30;
} RacerF8;

typedef struct RacerFC {
    s32 id;
    u8 pad4[0x18];
    f32 unk1C;
    f32 unk20;
    u8 pad24[4];
    f32 unk28;
    f32 unk2C;
    f32 unk30;
    f32 unk34;
} RacerFC;

typedef struct Racer104 {
    f32 unk0;
    f32 unk4;
    f32 unk8;
    f32 unkC;
    f32 unk10;
    Racer *unk14;
    f32 unk18;
    Racer *unk1C;
    Racer *unk20;
    s32 unk24;
    s32 unk28[14];
    u8 unk60[14];
    u8 pad6E[0x26];
    f32 unk94;              // wanted offset from the path
    u8 pad98[0xA];
    u16 unkA2;
    f32 unkA4;              // left side: road edge, then two bands further out
    f32 unkA8;
    f32 unkAC;
    f32 unkB0;              // right side
    f32 unkB4;
    f32 unkB8;
} Racer104;

// One path segment (see path.c).
typedef struct PathSeg {
    Vec2f a;
    Vec2f c;
    Vec2f b;
    s32 node;
    f32 unk1C;              // lowest t
    f32 unk20;              // highest t
    f32 unk24;
    f32 unk28;
    u8 pad2C[0x24];
} PathSeg;

// A track node (0x10 bytes): widths left and right of the path (4, 5: units of 0.15; 6, 7: two
// outer bands, 5 bits in units of 0.3 and 3 bits in units of 1).
typedef struct PathNode {
    u16 unk0;
    u16 flags;
    u8 unk4;
    u8 unk5;
    u8 unk6;
    u8 unk7;
    Vec2f pos;
} PathNode;

typedef struct TrackPos {
    s32 unk0;
    f32 dist;
} TrackPos;

// A vehicle on the road.
typedef struct Traffic {
    s32 unk0;
    s32 unk4;
    f32 unk8;
    f32 unkC;
    u8 pad10[0x14];
    f32 dist;               // along the track
    u8 pad28[0xC];
    f32 unk34;              // half width
    f32 unk38;              // half length
    u8 pad3C[0x84];
    f32 speed;
    u8 padC4[0x270];
    u16 unk334;
} Traffic;

// Something standing on the road, in a list sorted by distance.
typedef struct Obstacle {
    Vec2f pos;
    f32 unk8;
    f32 radius;
    u8 pad10[8];
    struct Obstacle *next;
    f32 dist;
} Obstacle;

extern u32 g_frame_count;
extern s32 D_800A21C4;      // segment count
extern PathSeg *D_800A21C8;
extern s32 D_800A6528;      // vehicle count
extern PathNode *D_800A6544;
extern Obstacle *D_800D5AA0[];
extern Traffic *D_800D76E0[];
extern TrackPos D_800D77A0[];

f32 RR_clampF(f32 x, f32 min, f32 max);
s32 RR_clampI(s32 x, s32 lo, s32 hi);
f32 RR_outsideRange(f32 x, f32 lo, f32 hi);
f32 RR_randF(f32 max);
void RR_bezier2Point(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
void RR_bezier2Normal(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
s32 RR_pathCross(Racer *r, Vec2f *p, s32 *idx, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir);
f32 func_8004F2F4(Racer *a, Racer *b);
f32 func_8004F330(Racer *a, Racer *b);
f32 func_800555F0(f32 x);
void func_800671E8(f32 dist, PathNode *nodes, s32 start, s32 *node, f32 *t);
f32 RR_cpuAvoidTraffic(Racer *r, f32 x, f32 want);
f32 func_80053BE4(Racer *r, f32 d);
f32 func_80053DAC(Racer *r, f32 d);

// Picks the gap to ride in: x is where the rider is, want where it would like to be.
f32 RR_cpuPickGap(Racer *r, f32 x, f32 want, f32 na, Vec2f *a, f32 nb, Vec2f *b) {
    RacerF8 *g = r->unkF8;
    s32 i;
    s32 jb = -1;
    s32 ja;
    f32 best = 1e9f;
    f32 best2;
    f32 mid = (r->unk104->unkB0 - r->unk104->unkA4) * -0.5f;
    f32 lo;
    f32 hi;
    f32 d;

    for (i = 0; i < nb; i++) {
        lo = b[i].x;
        hi = b[i].y;
        if (mid < x) {
            lo += 0.95f;
            hi += 0.95f;
        } else if (x <= mid) {
            lo -= 0.95f;
            hi -= 0.95f;
        }
        d = RR_outsideRange(x, lo, hi);
        if (d < best) {
            jb = i;
            best = d;
            if (best == 0.0f) {
                break;
            }
        }
    }
    if (best == 0.0f && RR_outsideRange(x, b[i].x, b[i].y) == 0.0f) {
        r->unk104->unk0 = r->unkF8->unk4;
        return RR_clampF(x, b[jb].x, b[jb].y);
    }
    ja = -1;
    best2 = 1e9f;
    for (i = 0; i < na; i++) {
        lo = a[i].x;
        hi = a[i].y;
        if (0.0f < x) {
            lo += 0.95f;
            hi += 0.95f;
        } else if (x <= 0.0f) {
            lo -= 0.95f;
            hi -= 0.95f;
        }
        d = RR_outsideRange(x, lo, hi);
        if (d < best2) {
            ja = i;
            best2 = d;
            if (best2 == 0.0f) {
                break;
            }
        }
    }
    if (best2 < best - 1.8f) {
        want = RR_clampF(want, a[ja].x, a[ja].y);
        if (a[ja].y - a[ja].x < 3.6f) {
            want = (a[ja].y + a[ja].x) * 0.5f;
        } else {
            want = RR_clampF(want, a[ja].x + 1.8f, a[ja].y - 1.8f);
        }
    } else {
        want = RR_clampF(want, b[jb].x, b[jb].y);
    }
    if (best2 == 0.0f) {
        r->unk104->unk0 = g->unk4 * g->unk2C;
    } else {
        r->unk104->unk0 = g->unk4 * g->unk28;
    }
    return want;
}

// Cuts range out of gap *idx of the list. 0 if the gap is gone (*idx steps back), else 1; a cut
// in the middle splits the gap and steps *idx to the second half.
s32 RR_gapListCut(Vec2f *range, s32 *count, s32 *idx, Vec2f *list) {
    s32 i;

    if (range->x < list[*idx].x) {
        if (!(range->y < list[*idx].x)) {
            if (range->y < list[*idx].y) {
                list[*idx].x = range->y;
            } else {
                for (i = *idx; i < *count - 1; i++) {
                    list[i].x = list[i + 1].x;
                    list[i].y = list[i + 1].y;
                }
                (*count)--;
                (*idx)--;
                return 0;
            }
        }
    } else if (range->x < list[*idx].y) {
        if (range->y < list[*idx].y) {
            for (i = *count - 1; *idx < i; i--) {
                list[i + 1].x = list[i].x;
                list[i + 1].y = list[i].y;
            }
            list[*idx + 1].x = range->y;
            list[*idx + 1].y = list[*idx].y;
            list[*idx].y = range->x;
            (*count)++;
            (*idx)++;
        } else {
            list[*idx].y = range->x;
        }
    }
    return 1;
}

// The offset to steer for: want if the road is clear, else a gap past the vehicles and obstacles
// that will be reached in the next couple of seconds. x is the current offset.
f32 RR_cpuAvoidTraffic(Racer *r, f32 x, f32 want) {
    Vec2f p;
    Vec2f dir;
    Vec2f out;
    Vec2f range;
    Vec2f list_b[11];
    Vec2f list_a[11];
    s32 node;
    f32 t;
    s32 seg;
    f32 dist;
    s32 na;
    s32 idx;
    s32 nb;
    f32 left;
    f32 right;
    f32 pos = D_800D77A0[r->info->unk40].dist;
    f32 time;
    f32 d;
    f32 k;
    RacerF8 *g = r->unkF8;
    Traffic *v;
    Obstacle *o;
    s32 i;
    s32 hits;
    f32 rel;
    Traffic **list = D_800D76E0;

    r->unk104->unkA2 &= 0x7FFF;
    func_800671E8(r->rider->body.speed + pos - r->info->unk20, D_800A6544, r->unkEC->unk0, &node, &t);
    RR_bezier2Point(&D_800A6544[node].pos, &D_800A6544[node + 2].pos, &D_800A6544[node + 1].pos, &p, t);
    RR_bezier2Normal(&D_800A6544[node].pos, &D_800A6544[node + 2].pos, &D_800A6544[node + 1].pos, &dir, t);
    seg = node;
    if (t < D_800A21C8[seg].unk1C) {
        seg--;
    } else if (D_800A21C8[seg].unk20 < t) {
        seg++;
    }
    if (!RR_pathCross(r, &p, &seg, &dist, &t, &out, &dir)) {
        dist = 0.0f;
    }
    left = dist - D_800A6544[node].unk4 * 0.15f;
    right = dist + D_800A6544[node].unk5 * 0.15f;
    list_a[0].x = list_b[0].x = left - (D_800A6544[node].unk6 & 0x1F) * 0.3f - (D_800A6544[node].unk6 >> 5);
    list_a[0].y = list_b[0].y = right + (D_800A6544[node].unk7 & 0x1F) * 0.3f + (D_800A6544[node].unk7 >> 5);
    na = nb = 1;
    if ((D_800A6544[node].flags & 0x10) || (D_800A6544[node + 1].flags & 0x10)) {
        range.x = left - (D_800A6544[node].unk6 & 0x1F) * 0.3f - 0.8f;
        range.y = range.x + 1.6f;
        for (idx = 0; idx < na; idx++) {
            RR_gapListCut(&range, &na, &idx, list_a);
        }
        range.x -= 2.4f;
        range.y += 1.2f;
        for (idx = 0; idx < nb; idx++) {
            RR_gapListCut(&range, &nb, &idx, list_b);
        }
    }
    if ((D_800A6544[node].flags & 8) || (D_800A6544[node + 1].flags & 8)) {
        range.x = right + (D_800A6544[node].unk7 & 0x1F) * 0.3f - 0.8f;
        range.y = range.x + 1.6f;
        for (idx = 0; idx < na; idx++) {
            RR_gapListCut(&range, &na, &idx, list_a);
        }
        range.x -= 1.2f;
        range.y += 2.4f;
        for (idx = 0; idx < nb; idx++) {
            RR_gapListCut(&range, &nb, &idx, list_b);
        }
    }
    for (i = D_800A6528 - 1; i >= 0; i--) {
        v = list[i];
        if (v->unk334 != 0 && pos < v->dist + v->unk38 + 10.0f) {
            break;
        }
    }
    hits = 0;
    for (; i >= 0; i--) {
        v = list[i];
        rel = r->rider->body.speed;
        if (0.0f < v->unkC) {
            rel -= v->speed;
        } else {
            rel += v->speed;
        }
        dist = rel;
        if (dist <= 0.0f) {
            continue;
        }
        d = v->dist - pos;
        if (0.0f < d) {
            time = (d - v->unk38) / dist;
        } else {
            time = (d + v->unk38) / dist;
        }
        if (2.25f < time) {
            if (107287.2f < d) {
                break;
            }
            continue;
        }
        if (time < -0.25f) {
            continue;
        }
        if (time < 0.25f) {
            time = 0.0f;
        }
        func_800671E8(time * r->rider->body.speed + pos - r->info->unk20, D_800A6544, r->unkEC->unk0, &node, &t);
        RR_bezier2Point(&D_800A6544[node].pos, &D_800A6544[node + 2].pos, &D_800A6544[node + 1].pos, &p, t);
        RR_bezier2Normal(&D_800A6544[node].pos, &D_800A6544[node + 2].pos, &D_800A6544[node + 1].pos, &dir, t);
        seg = node;
        if (t < D_800A21C8[seg].unk1C) {
            seg--;
        } else if (D_800A21C8[seg].unk20 < t) {
            seg++;
        }
        if (!RR_pathCross(r, &p, &seg, &dist, &t, &out, &dir)) {
            dist = 0.0f;
        }
        k = 1.0f - RR_clampF((time - 1.0f) / 1.25f, 0.0f, 1.0f);
        range.x = dist + v->unk8 - k * (v->unk34 + 0.8f);
        range.y = dist + v->unk8 + k * (v->unk34 + 0.8f);
        if (v->unk4 % g->unk30 == r->unk0 + 8) {
            if (time < 0.75f && range.x <= x && x <= range.y) {
                r->unk104->unkA2 |= 0x8000;
            }
        } else {
            for (idx = 0; idx < na; idx++) {
                RR_gapListCut(&range, &na, &idx, list_a);
            }
            range.x -= k * 1.8f;
            range.y += k * 1.8f;
            for (idx = 0; idx < nb; idx++) {
                RR_gapListCut(&range, &nb, &idx, list_b);
            }
            if (++hits >= 4) {
                break;
            }
        }
    }
    for (o = D_800D5AA0[r->unk0]; o != NULL; o = o->next) {
        if (pos < o->dist + o->radius + 10.0f) {
            D_800D5AA0[r->unk0] = o;
            break;
        }
    }
    for (; o != NULL; o = o->next) {
        d = o->dist - pos;
        dist = r->rider->body.speed;
        if (0.0f < d) {
            time = (d - o->radius - 1.0f) / dist;
        } else {
            time = (d + o->radius + 1.0f) / dist;
        }
        if (1.5f < time) {
            break;
        }
        if (time < -0.25f) {
            continue;
        }
        if (time < 0.25f) {
            time = 0.0f;
        }
        func_800671E8(o->dist - o->radius - r->info->unk20, D_800A6544, r->unkEC->unk0, &node, &t);
        RR_bezier2Normal(&D_800A6544[node].pos, &D_800A6544[node + 2].pos, &D_800A6544[node + 1].pos, &dir, t);
        seg = node;
        if (t < D_800A21C8[seg].unk1C) {
            seg--;
        } else if (D_800A21C8[seg].unk20 < t) {
            seg++;
        }
        if (!RR_pathCross(r, &o->pos, &seg, &dist, &t, &out, &dir)) {
            dist = 0.0f;
        }
        k = 1.0f - RR_clampF((time - 0.75f) / 0.75f, 0.0f, 1.0f);
        range.x = dist - k * (o->radius + 0.8f);
        range.y = dist + k * (o->radius + 0.8f);
        for (idx = 0; idx < na; idx++) {
            RR_gapListCut(&range, &na, &idx, list_a);
        }
        range.x -= k * 1.2f;
        range.y += k * 1.2f;
        for (idx = 0; idx < nb; idx++) {
            RR_gapListCut(&range, &nb, &idx, list_b);
        }
        if (++hits >= 10) {
            break;
        }
    }
    if (hits <= 0) {
        r->unk104->unk0 = g->unk4;
        return RR_clampF(want, left + g->unk24, right - g->unk24);
    }
    return RR_cpuPickGap(r, x, want, na, list_a, nb, list_b);
}

// The road's edges are only refreshed every 16 frames.
void RR_cpuPickOffset(Racer *r) {
    RacerF8 *g = r->unkF8;
    RacerFC *c = r->unkFC;
    Racer104 *q = r->unk104;
    RacerEC *e = r->unkEC;
    f32 d;
    f32 da;
    f32 db;
    f32 t;
    f32 v;
    s32 fa;
    s32 fb;
    s32 mode;

    if ((g_frame_count & 0xF) == (r->unk0 & 0xF)) {
        d = -(e->unk4 - r->unkF0->dist);
        q->unkA4 = d - D_800A6544[e->unk0].unk4 * 0.15f;
        q->unkA8 = q->unkA4 - (D_800A6544[e->unk0].unk6 & 0x1F) * 0.3f;
        q->unkAC = q->unkA8 - (D_800A6544[e->unk0].unk6 >> 5);
        q->unkB0 = d + D_800A6544[e->unk0].unk5 * 0.15f;
        q->unkB4 = q->unkB0 + (D_800A6544[e->unk0].unk7 & 0x1F) * 0.3f;
        q->unkB8 = q->unkB4 + (D_800A6544[e->unk0].unk7 >> 5);
    }
    q->unk94 = q->unk8;
    if (r->info != NULL) {
        if (D_800D77A0[r->info->unk40].dist < 100.0f) {
            q->unk94 = r->unk104->unk4;
            return;
        }
        if (q->unk1C != NULL) {
            da = fabsf(func_8004F2F4(r, q->unk1C));
            fa = q->unk60[q->unk1C->unk0];
        } else {
            da = 100000.0f;
            fa = 0;
        }
        if (r->info != NULL && q->unk20 != NULL) {
            db = fabsf(func_8004F2F4(r, q->unk20));
            fb = q->unk60[q->unk20->unk0];
        } else {
            db = 100000.0f;
            fb = 0;
        }
        mode = 0;
        if (fa) {
            if (fb) {
                if (da < c->unk1C && q->unk1C->unk26 == 0) {
                    mode = 1;
                } else if (db < c->unk28 && q->unk20->unk26 == 0) {
                    mode = 2;
                } else {
                    mode = 2;
                    if (da < db) {
                        mode = 1;
                    }
                }
            } else if (da < c->unk1C) {
                mode = 1;
            }
        } else if (fb) {
            if (db < c->unk28 && q->unk20->unk26 == 0) {
                mode = 2;
            }
        }
        if (mode == 1) {
            t = (da - 1.8f) / c->unk1C;
            q->unk94 = t * q->unk8 + (1.0f - t) * func_80053BE4(r, da);
        } else if (mode == 2) {
            t = (db - 1.8f) / c->unk28;
            q->unk94 = t * q->unk8 + (1.0f - t) * func_80053DAC(r, db);
        }
        q->unk94 = RR_clampF(q->unk94, q->unkA4 + g->unk24, q->unkB0 - g->unk24);
        q->unk94 = RR_cpuAvoidTraffic(r, r->unkF0->dist, q->unk94);
    }
}

// Offset to pass racer unk1C on: which side depends on the bend ahead (a segment's unk28), or on
// which side of it r already is.
f32 func_80053BE4(Racer *r, f32 d) {
    Racer104 *q = r->unk104;
    RacerF0 *f = r->unkF0;
    RacerFC *c = r->unkFC;
    f32 gap;
    f32 v;
    s32 i;

    if (q->unk1C == NULL) {
        return 0.0f;
    }
    if (q->unk60[q->unk1C->unk0] == 0) {
        return q->unk8;
    }
    gap = func_8004F330(r, q->unk1C);
    i = RR_clampI((f->seg + 1) & ~1, 0, D_800A21C4 - 1);
    v = func_800555F0(D_800A21C8[i].unk28);
    if (v == 0.0f) {
        i = RR_clampI(i + 2, 0, D_800A21C4 - 1);
        v = func_800555F0(D_800A21C8[i].unk28);
    }
    if (v == 0.0f) {
        v = 1.0f;
        if (0.0f < gap) {
            v = -1.0f;
        }
    }
    v *= c->unk20;
    if (0.0f < r->unkFC->unk34 && d < r->unkFC->unk30) {
        v = (0.0f <= v) ? v - r->unkFC->unk34 : v + r->unkFC->unk34;
    }
    return q->unk1C->unkF0->dist + v;
}

// The same for racer unk20.
f32 func_80053DAC(Racer *r, f32 d) {
    Racer104 *q = r->unk104;
    Racer *o = q->unk20;
    f32 v;
    s32 i;

    if (o == NULL) {
        return 0.0f;
    }
    if (q->unk60[o->unk0] == 0) {
        return q->unk8;
    }
    i = RR_clampI((r->unkF0->seg + 1) & ~1, 0, D_800A21C4 - 1);
    v = func_800555F0(D_800A21C8[i].unk28);
    if (v == 0.0f) {
        i = RR_clampI(i + 2, 0, D_800A21C4 - 1);
        v = func_800555F0(D_800A21C8[i].unk28);
    }
    if (v == 0.0f) {
        f32 gap = func_8004F330(r, o);

        v = 1.0f;
        if (0.0f < gap) {
            v = -1.0f;
        }
    }
    v *= r->unkFC->unk2C;
    if (0.0f < r->unkFC->unk34 && d < r->unkFC->unk30) {
        v = (0.0f <= v) ? v - r->unkFC->unk34 : v + r->unkFC->unk34;
    }
    return o->unkF0->dist + v;
}

// A random offset between the road's edges, unkF8->unk24 away from them.
f32 RR_cpuRandOffset(Racer *r) {
    RacerF8 *g = r->unkF8;
    f32 a = -(D_800A6544[r->unkEC->unk0].unk4 * 0.15f);
    f32 b = D_800A6544[r->unkEC->unk0].unk5 * 0.15f;

    return a + g->unk24 + RR_randF(b - a - g->unk24 * 2.0f);
}
