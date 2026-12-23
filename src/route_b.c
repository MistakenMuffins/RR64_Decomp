// The race's way through the road network, second part (0x80068A98 - 0x8006A5F4); the
// original file starts in route.c.
#include "common.h"
#include "include_asm.h"
#include "bike.h"
#include "body.h"
#include "obj.h"
#include "race.h"
#include "racer.h"
#include "path.h"
#include "link.h"
#include "road.h"

extern u16 D_800A6478;      // a racer may be put back on the road (one a frame)
extern f32 D_800A6538;      // stay this far short of the finish
extern f32 D_800A653C;      // and this far behind the racer ahead
extern u16 D_800A6550[];
extern u16 D_800A6558[];
extern s32 D_800A4FA0[];    // camera mode per view (index in D_800A5270)
extern s32 D_800A4FC0;
extern s32 D_800A4FC4[];
extern Vec4f D_800A5198[];
extern Vec4f D_800A51D8[];
extern f32 D_800A52A8[4];   // per view: raised to clear the ground
extern f32 D_800A52B8[4];   // per view: pulled in to clear the ground (1: not)

f32 RR_bezier2LengthRough(Vec2f *a, Vec2f *b, Vec2f *c);
s32 RR_roadOfNode(s32 node);
s32 RR_roadNodeNearest(Vec3f *p, s32 *dir);
f32 RR_roadNodeT(Vec3f *p, s32 node, s32 dir);
void RR_trackRoadsLoad(void);
void RR_trackRoadsFree(void);
void RR_bezier2Point(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
void RR_bezier2Tangent(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
f32 RR_angleWrap(f32 a);
f32 RR_atan2Fast(f32 y, f32 x);
f32 RR_maxF(f32 a, f32 b);
f32 RR_minF(f32 a, f32 b);
f32 RR_bezier2ExtremeT(Vec2f *a, Vec2f *b, Vec2f *c);
f32 RR_bezier2Radius(Vec2f *a, Vec2f *b, Vec2f *c, f32 t);
void RR_bikeReset(Bike *k);
void RR_bikeRiderGetOn(Rider *r, Bike *k);
void func_8003EBC0(Rider *r);
void func_80041090(Rider *r, Vec2f *pos, f32 yaw, f32 speed);
s32 func_8004F650(Racer *r, s32 seg);
s32 RR_pathCross(Racer *unused, Vec2f *p, s32 *idx, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir);
void func_80051268(Racer *r);
void func_80051428(Racer *r);
f32 RR_clampF(f32 x, f32 min, f32 max);
void RR_vec2Copy(Vec2f *src, Vec2f *dst);
void RR_eulerToQuat(Vec3f *e, Vec4f *q);
void func_8007C0F8(s32 a, f32 x, f32 y, u16 b, s32 c);
f32 func_80066B84(Racer *p);
f32 func_80066DC4(Route *r, RoadPos *p, s32 to_road, s32 to_node, f32 t);
void func_80067070(f32 dist, PathNode *nodes, RacerInfo *info, s32 *node, f32 *t);
f32 func_800674C4(PathNode *nodes, RacerInfo *info, s32 node, f32 t);
f32 func_8006985C(PathNode *nodes, s32 node, f32 t);
void func_80068314(Route *r, RoadPos *p, s32 to_road, s32 to_node, f32 t);
void func_80068C70(RacerInfo *info);
f32 func_80068D0C(RacerInfo *info);
s32 func_80068E20(Racer *p, f32 dist, f32 range, u16 keep);

// Goes along the whole route to note its junctions.
void func_80068A98(Route *r) {
    RaceState st;
    RoadPos p;
    Vec3f v;
    s32 reverse = D_800D7620.reverse;

    st.unk0 = r;
    if (reverse) {
        RR_vec2Copy((Vec2f *)&st.unk0->start, (Vec2f *)&v);
        v.z = RR_angleWrap(st.unk0->start.z + PI);
        st.end = RR_roadNodeNearest(&v, &st.unk4);
        st.unk18 = RR_roadNodeT(&v, st.end, st.unk4);
    } else {
        st.end = RR_roadNodeNearest(&st.unk0->finish, &st.unk4);
        st.unk18 = RR_roadNodeT(&st.unk0->finish, st.end, st.unk4);
    }
    st.unk50 = 0.0f;
    st.unk54 = 0.0f;
    st.unk58 = 0;
    st.perps = 0;
    st.unk28 = 0;
    st.unk3C = 0;
    st.unk40 = 0;
    st.unkC = 0.0f;
    if (reverse) {
        RR_vec2Copy((Vec2f *)&st.unk0->finish, (Vec2f *)&v);
        v.z = RR_angleWrap(st.unk0->finish.z + PI);
    } else {
        RR_vec2Copy((Vec2f *)&st.unk0->start, (Vec2f *)&v);
        v.z = st.unk0->start.z;
    }
    p.node = RR_roadNodeNearest(&v, &p.dir);
    p.road = RR_roadOfNode(p.node);
    p.t = 0.0f;
    p.unk1C = 0.0f;
    p.unk18 = 0.0f;
    p.unk20 = NULL;
    p.unk30 = 0.0f;
    p.unk24 = NULL;
    p.unk34 = 0.0f;
    p.unk28 = NULL;
    p.unk2C = 3.4028235e38f;
    p.step = 0;
    p.len = RR_bezier2LengthRough(&D_800D6844[p.node].pos, &D_800D6844[p.node + p.dir * 2].pos, &D_800D6844[p.node + p.dir].pos);
    func_80068314(st.unk0, &p, RR_roadOfNode(st.end), st.end, st.unk18);
}

// Resets a racer's standing to the start of the path.
void func_80068C70(RacerInfo *info) {
    info->unk52 = 0;
    info->unk50 = 0;
    info->unk4E = 0;
    info->unk4C = 0;
    info->unk0 = 0;
    info->unk8 = 0.0f;
    info->lap = 0;
    info->unkC = RR_bezier2LengthRough(&D_800A6544[0].pos, &D_800A6544[2].pos, &D_800A6544[1].pos);
    info->unk20 = 0.0f;
    info->unk10 = 0.0f;
    info->unk24 = 0;
    info->unk14 = 0.0f;
    info->unk18 = 0.0f;
    info->unk1C = -1.0f;
    info->unk2C = NULL;
    info->unk30 = NULL;
    info->nearest = NULL;
    info->unk38 = 3.4028235e38f;
    info->unk3C = 3.4028235e38f;
    info->nearest_gap = 3.4028235e38f;
    info->unk5C = 0.0f;
}

// How far a racer has got in the race, laps included; steps the lap up past the finish.
// ROM quirk: the reset goes to a local that isn't used.
f32 func_80068D0C(RacerInfo *info) {
    RacerInfo tmp;
    f32 d = info->unk20 + RR_clampF(info->unk8, 0.0f, 1.0f) * info->unkC;

    if (info->unk4C || info->unk4E) {
        return 0.0f;
    }
    if (d > D_800D7620.unkC) {
        func_80068C70(&tmp);
        info->unk20 -= D_800D7620.unk10;
        info->lap++;
        if (D_800D8520.mode == 6) {
            info->lap = 0;
            info->score++;
        } else if (D_800D7620.unk60 == 0) {
            info->lap = 0;
        }
        d = info->unk20 + RR_clampF(info->unk8, 0.0f, 1.0f) * info->unkC;
    }
    return d + info->lap * D_800D7620.unk10;
}

// Puts a racer back on the road, dist (+ range) further along the route. Not past the
// finish or a racer ahead (unless keep), nor, except when it has waited too long, close
// to traffic, the racer behind, or on nodes that forbid it. One racer a frame; returns
// whether it was done.
s32 func_80068E20(Racer *p, f32 dist, f32 range, u16 keep) {
    Vec3f to;
    Vec3f from;
    Vec2f out;
    Vec2f pos;
    Vec2f tan;
    s32 node;
    f32 t;
    RacerF0 *f0 = p->unkF0;
    Rider *r = p->rider;
    Bike *bike = p->bike;
    RacerEC *ec = p->unkEC;
    RacerInfo *info = p->info;
    f32 speed = 200.0f;
    f32 top = func_80066B84(p);
    s32 safe = 1;
    s32 late = 0;
    s32 force = 0;
    f32 base;
    f32 least;
    f32 d;
    f32 yaw;
    Racer *o;
    Traffic *car;
    PathNode *from_node;
    PathNode *to_node;
    PathNode *mid_node;
    f32 x;
    s32 i;

    if (info->unk4C || info->unk4E) {
        return 0;
    }
    if (!D_800A6478) {
        return 0;
    }
    base = D_800D77A0[info->unk40].dist - RR_clampF(info->unk8, 0.0f, 1.0f) * info->unkC;
    if (r->unk4CC > 6.0f) {
        late = 1;
        if (r->unk4CC > 6.5f) {
            force = 1;
        }
    }
    least = RR_clampF(info->unk8, 0.0f, 1.0f) * info->unkC + range;
    dist += least;
    if (base + dist > D_800D7620.unk14 - D_800A6538) {
        dist = D_800D7620.unk14 - D_800A6538 - base;
        if (dist < least) {
            dist = least;
        }
        safe = 0;
    }
    d = dist;
    if ((s32)D_800A6578 >= 2) {
        for (i = info->unk40 - 1; i >= 0; i--) {
            o = D_800D77A0[i].unk0;
            if (!o->unk26 || p->unk26) {
                if (D_800D77A0[i].dist - D_800A653C < base + dist && !o->rider->unk7F6) {
                    if (fabsf(o->unkEC->unk4) < 8.0f) {
                        speed = o->rider->body.speed;
                    }
                    d = D_800D77A0[i].dist - D_800A653C - base;
                    break;
                }
            }
        }
    } else {
        for (i = info->unk40 - 1; i >= 0; i--) {
            o = D_800D77A0[i].unk0;
            if (!o->unk26 || !late) {
                if (D_800D77A0[i].dist - D_800A653C < base + dist && !o->rider->unk7F6) {
                    speed = o->rider->body.speed;
                    d = D_800D77A0[i].dist - D_800A653C - base;
                    break;
                }
            }
        }
    }
    if (!keep) {
        dist = d;
    }
    if (dist < least) {
        dist = least;
    }
    if (!D_800D7620.unk60) {
        dist = least;
    }
    if (safe && !force) {
        if (info->unk40 > (s32)D_800A656C - 1) {
            if (base + dist < D_800D77A0[info->unk40 + 1].dist +
                                  D_800D77A0[info->unk40 + 1].unk0->rider->body.speed * 0.75f + 4.0f) {
                return 0;
            }
        }
        for (i = D_800A6528 - 1; i >= 0; i--) {
            car = D_800D76E0[i];
            if (car->dist > base + dist + top * 0.75f) {
                break;
            }
            if (car->unk3C == 2) {
                if (base + dist < car->dist + car->body.speed * 0.75f && base + dist > car->dist - 18.0f) {
                    return 0;
                }
            } else if (base + dist < car->dist + 18.0f && base + dist > car->dist - 18.0f) {
                return 0;
            }
        }
    }
    func_80067070(dist, D_800A6544, info, &node, &t);
    if (D_800D7620.unk5A) {
        safe = 0;
    }
    if (safe && !force && D_800A6544[node + 2].type != 1 && D_800A6544[node].type != 1) {
        return 0;
    }
    if (safe && (D_800A6544[node + 1].flags & 2)) {
        return 0;
    }
    from_node = &D_800A6544[node];
    to_node = &D_800A6544[node + 2];
    mid_node = &D_800A6544[node + 1];
    RR_bezier2Point(&from_node->pos, &to_node->pos, &mid_node->pos, &pos, t);
    if (p->unk8 >= 0) {
        if (D_800DDEA4[(s32)((pos.x * 4.0f + (D_800DEA8C * D_800DACD0 >> 1)) / D_800DACD0) * D_800DEA8C +
                       (s32)((pos.y * 4.0f + (D_800DEA8C * D_800DACD0 >> 1)) / D_800DACD0)].type != 5) {
            if (!D_800A6558[p->unk8]) {
                func_8007C0F8(p->unk8, pos.x, pos.y, 1, 1);
            } else {
                D_800A6550[p->unk8] = 1;
            }
        }
    }
    D_800A6478 = 0;
    speed = RR_minF(sqrtf(D_8009F260.unk0[0] *
                          fabsf(RR_bezier2Radius(&from_node->pos, &to_node->pos, &mid_node->pos,
                                                 RR_bezier2ExtremeT(&from_node->pos, &to_node->pos, &mid_node->pos)))),
                    speed);
    func_800674C4(D_800A6544, info, node, t);
    D_800D77A0[info->unk40].dist = func_80068D0C(info);
    info->unk24 = 0;
    info->unk1C = -1.0f;
    info->unk14 = 0.0f;
    RR_bezier2Tangent(&from_node->pos, &to_node->pos, &mid_node->pos, &tan, t);
    RR_bikeReset(bike);
    func_8003EBC0(r);
    yaw = RR_angleWrap(RR_atan2Fast(tan.y, tan.x));
    func_80041090(r, &pos, yaw, RR_maxF(6.8f, RR_minF(top, speed)));
    RR_bikeRiderGetOn(r, bike);
    if (p->unk26) {
        func_80051428(p);
    }
    func_80051268(p);
    ec->unk0 = info->unk0;
    f0->seg = func_8004F650(p, info->unk0);
    RR_pathCross(p, (Vec2f *)&r->body.pos, &f0->seg, &f0->dist, &f0->t, &out, &f0->dir);
    if (p->unk8 >= 0) {
        from.x = 0.0f;
        from.y = r->unk4AC + from.x;
        x = from.x;
        from.z = RR_angleWrap(yaw + PI);
        RR_eulerToQuat(&from, &D_800A5198[p->unk8]);
        to.x = x;
        to.y = r->unk4AC + x;
        to.z = yaw;
        RR_eulerToQuat(&to, &D_800A51D8[p->unk8]);
        if (D_800A4FC0 >= 0) {
            D_800A4FA0[p->unk8] = D_800A4FC4[D_800A4FC0];
        } else {
            D_800A4FA0[p->unk8] = 1;
        }
        D_800A52A8[p->unk8] = 0.0f;
        D_800A52B8[p->unk8] = 1.0f;
    }
    return 1;
}

// The length of a route.
// ROM quirk: reverse and loaded stay 0, so the road network loaded here is never freed.
f32 func_800696E0(Route *r) {
    RaceState st;
    RoadPos p;
    Vec3f v;
    s32 reverse = 0;
    s32 loaded = 0;

    st.unk0 = r;
    if (D_800D6844 == NULL) {
        RR_trackRoadsLoad();
    }
    D_800D7620.unk0 = r;
    D_800D7620.reverse = 0;
    if (reverse) {
        RR_vec2Copy((Vec2f *)&st.unk0->start, (Vec2f *)&v);
        v.z = RR_angleWrap(st.unk0->start.z + PI);
        st.end = RR_roadNodeNearest(&v, &st.unk4);
        st.unk18 = RR_roadNodeT(&v, st.end, st.unk4);
    } else {
        st.end = RR_roadNodeNearest(&st.unk0->finish, &st.unk4);
        st.unk18 = RR_roadNodeT(&st.unk0->finish, st.end, st.unk4);
    }
    st.unk50 = 0.0f;
    st.unk54 = 0.0f;
    st.unk5A = 0;
    st.unk58 = 0;
    st.unk5C = 0;
    st.perps = 0;
    st.unk28 = 0;
    st.unk3C = 0;
    st.unk40 = 0;
    st.unkC = 0.0f;
    if (reverse) {
        RR_vec2Copy((Vec2f *)&st.unk0->finish, (Vec2f *)&v);
        v.z = RR_angleWrap(st.unk0->finish.z + PI);
        p.node = RR_roadNodeNearest(&v, &p.dir);
    } else {
        p.node = RR_roadNodeNearest(&st.unk0->start, &p.dir);
    }
    p.road = RR_roadOfNode(p.node);
    p.t = 0.0f;
    p.unk1C = 0.0f;
    p.unk18 = 0.0f;
    p.unk20 = NULL;
    p.unk24 = NULL;
    p.unk28 = NULL;
    p.step = 0;
    p.unk2C = 3.4028235e38f;
    p.unk30 = 3.4028235e38f;
    p.unk34 = 3.4028235e38f;
    p.len = RR_bezier2LengthRough(&D_800D6844[p.node].pos, &D_800D6844[p.node + p.dir * 2].pos, &D_800D6844[p.node + p.dir].pos);
    st.unkC = func_80066DC4(st.unk0, &p, RR_roadOfNode(st.end), st.end, st.unk18);
    if (loaded) {
        RR_trackRoadsFree();
    }
    return st.unkC;
}

const f32 D_800069A8 = 10000.0f;
const f32 D_800069AC = 0.5f;
const f32 D_800069B0 = 1.0f;
const f32 D_800069B4 = 4.0f;
const f32 D_800069B8 = 0.150000006f;
const f32 D_800069BC = 0.300000012f;
const f32 D_800069C0 = 1.0f;
const f32 D_800069C4 = 1.0f;
const f32 D_800069C8 = 400.0f;
const f32 D_800069CC = 11.0f;
const f32 D_800069D0 = 2.0f;
const f32 D_800069D4 = 0.699999988f;
const f32 D_800069D8 = 0.200000003f;
const f32 D_800069DC = 50.0f;
const f32 D_800069E0 = 1.0f;
const f32 D_800069E4 = 0.5f;
const f32 D_800069E8 = 1.0f;
const f32 D_800069EC = 0.75f;
const f32 D_800069F0 = 1.0f;
const f32 D_800069F4 = 4.0f;
const f32 D_800069F8 = 10.0f;
const f32 D_800069FC = 240.0f;

INCLUDE_ASM("asm/nonmatchings/route_b", func_8006985C);
INCLUDE_ASM("asm/nonmatchings/route_b", func_800698E4);
INCLUDE_ASM("asm/nonmatchings/route_b", func_80069900);
INCLUDE_ASM("asm/nonmatchings/route_b", func_80069978);
INCLUDE_ASM("asm/nonmatchings/route_b", func_80069B6C);
INCLUDE_ASM("asm/nonmatchings/route_b", func_80069FE4);
INCLUDE_ASM("asm/nonmatchings/route_b", func_8006A254);
INCLUDE_ASM("asm/nonmatchings/route_b", func_8006A380);
INCLUDE_ASM("asm/nonmatchings/route_b", func_8006A460);
