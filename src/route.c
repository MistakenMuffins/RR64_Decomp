// The race's way through the road network (0x80066040 - 0x8006A5F4): builds the path
// (D_800A6544) from the route, measures distances along the network and along the path, puts
// up the objects at the junctions, and keeps track of where each racer is on the way.
#include "common.h"
#include "bike.h"
#include "body.h"
#include "obj.h"
#include "race.h"
#include "racer.h"
#include "path.h"
#include "link.h"
#include "road.h"
#include "load.h"
#include "menu.h"
#include "scenery.h"
#include "state.h"

extern s32 D_800A6418;      // speed class
extern f32 D_800A6458[];    // top speed by class
extern f32 D_800A6530;
extern s32 D_8009EAE4;      // 3, 4: more laps
extern s32 D_800A647C;      // junctions passed so far
extern f32 D_800D75F8[];    // per junction: distance along the route
extern f32 D_800D7D88[];    // how far the route turns there
extern s32 D_800D75D0[];    // and which kind of turn that is (1 - 6)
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
extern Racer D_800D8570[];
extern s32 D_800A6404;      // obstacles in the list D_800A6400
extern s32 D_800A6408;      // obstacles asked for
extern s32 D_800A6410;      // things to pick up on the road at the start (D_800A640C)
extern f32 D_800A6480[];    // per view: which way the course goes from the bike's heading

f32 RR_bezier2LengthRough(Vec2f *a, Vec2f *b, Vec2f *c);
s32 RR_roadOfNode(s32 node);
s32 RR_junctionNext(Route *r, s32 n, Junction *j);
s32 RR_junctionNextReverse(Route *r, s32 end, Junction *j);
s32 RR_roadNodeNearest(Vec3f *p, s32 *dir);
f32 RR_roadNodeT(Vec3f *p, s32 node, s32 dir);
f32 RR_pathNodeT(Vec3f *p, s32 node);
void RR_bezier2Point(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
void RR_bezier2Tangent(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
void RR_bezier2Normal(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
f32 RR_angleWrap(f32 a);
f32 RR_angleDiff(f32 a, f32 b);
f32 RR_atan2Fast(f32 y, f32 x);
void RR_swapF(f32 *a, f32 *b);
f32 RR_maxF(f32 a, f32 b);
void RR_vec2Copy(Vec2f *src, Vec2f *dst);
void func_80012A44(Vec2f *src, Vec2f *dst);
void RR_vec2Add(Vec2f *a, Vec2f *b, Vec2f *out);
void RR_vec2Sub(Vec2f *a, Vec2f *b, Vec2f *out);
void RR_eulerToQuat(Vec3f *e, Vec4f *q);
void RR_objInit(Obj *o);
void func_8007AB74(s32 arg0);
void func_8007C0F8(s32 a, f32 x, f32 y, u16 b, s32 c);
Link *RR_linkAlloc(void);
void func_800478A4(Link *o, s32 arg1);
void *RR_heapAlloc(s32 heap, u32 size);
void RR_heapFree(s32 heap, void *p);
f32 func_80066AC8(Racer *p);
f32 func_80066B84(Racer *p);
s32 func_80066BA4(s32 road, s32 node, s32 dir, s32 *step, s32 *road_out, s32 *dir_out);
s32 func_80066D70(s32 node);
s32 func_80066DA0(s32 node);
f32 func_8006736C(PathNode *nodes, RacerInfo *info, s32 node, f32 t);
f32 func_800674C4(PathNode *nodes, RacerInfo *info, s32 node, f32 t);
f32 func_8006985C(PathNode *nodes, s32 node, f32 t);
void func_80067618(s32 node, s32 dir, f32 heading);
void func_800678E0(s32 node, s32 dir, f32 t);
void func_80067C60(s32 node, s32 dir, f32 t);
s32 func_80067FBC(f32 a);
void func_80068060(f32 dist, f32 from, f32 to, s32 n, f32 *side);
void func_80068314(Route *r, RoadPos *p, s32 to_road, s32 to_node, f32 t);
s32 RR_randI(s32 n);
s32 func_80050D80(Vec2f *p, s32 *idx, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir);
void func_800464E8(void);
Obstacle *func_80046550(void);
void func_8004657C(Obstacle *p);
void func_800479B4(Link *o, SpawnPoint *p);
void RR_trackRoadsLoad(void);
void RR_trackRoadsFree(void);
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
f32 func_80066DC4(Route *r, RoadPos *p, s32 to_road, s32 to_node, f32 t);
void func_80067070(f32 dist, PathNode *nodes, RacerInfo *info, s32 *node, f32 *t);
void func_80068C70(RacerInfo *info);
f32 func_80068D0C(RacerInfo *info);
s32 func_80068E20(Racer *p, f32 dist, f32 range, u16 keep);

// Builds the path of the race from its route: counts the nodes, copies them in riding order
// and measures the race (one way, or a circuit with laps).
void func_80066040(void) {
    Vec2f d;
    Vec3f v;
    s32 dir_first;
    s32 dir_last;
    s32 step;
    s32 road;
    s32 dir;
    s32 last;
    s32 first;
    s32 road_first;
    s32 node;
    s32 n;
    s32 i;
    PathNode *dst;

    D_800D7620.start = 0;
    D_800D7620.unk20 = 0;
    D_800D7620.laps = 0;
    if (D_800D7620.reverse) {
        RR_vec2Copy((Vec2f *)&D_800D7620.unk0->finish, (Vec2f *)&v);
        v.z = RR_angleWrap(D_800D7620.unk0->finish.z + PI);
        first = RR_roadNodeNearest(&v, &dir_first);
        road_first = RR_roadOfNode(first);
        RR_vec2Copy((Vec2f *)&D_800D7620.unk0->start, (Vec2f *)&v);
        v.z = RR_angleWrap(D_800D7620.unk0->start.z + PI);
        last = RR_roadNodeNearest(&v, &dir_last);
    } else {
        first = RR_roadNodeNearest(&D_800D7620.unk0->start, &dir_first);
        road_first = RR_roadOfNode(first);
        last = RR_roadNodeNearest(&D_800D7620.unk0->finish, &dir_last);
    }
    node = first;
    road = road_first;
    step = 0;
    dir = dir_first;
    for (n = 0;; n++) {
        node = func_80066BA4(road, node, dir, &step, &road, &dir);
        if (n > 0) {
            if (node == first) {
                n++;
                D_800D7620.start = n * 2;
                D_800D7620.end = n * 2;
                break;
            }
            if (node == last) {
                n++;
                D_800D7620.end = n * 2;
                break;
            }
        }
    }
    n++;
    if (D_800A6544 != NULL) {
        RR_heapFree(0, D_800A6544);
    }
    D_800A6540 = n * 2 + 3;
    D_800A6544 = RR_heapAlloc(0, (n * 2 + 4) * sizeof(PathNode));
    node = first;
    road = road_first;
    step = 0;
    dir = dir_first;
    for (i = 0; i < n * 2; i += 2) {
        dst = &D_800A6544[i];
        dst->type = D_800D6844[node].type;
        if (dir > 0) {
            dst->unk1 = D_800D6844[node].unk1;
            dst->unk4 = D_800D6844[node].unk4;
            dst->unk5 = D_800D6844[node].unk5;
            dst->unk6 = D_800D6844[node].unk6;
            dst->unk7 = D_800D6844[node].unk7;
            dst->flags = D_800D6844[node].flags;
        } else {
            dst->unk1 = D_800D6844[node].unk1 & 0x80;
            dst->unk1 |= (D_800D6844[node].unk1 & 7) << 3;
            dst->unk1 |= (D_800D6844[node].unk1 >> 3) & 7;
            dst->unk4 = D_800D6844[node].unk5;
            dst->unk5 = D_800D6844[node].unk4;
            dst->unk6 = D_800D6844[node].unk7;
            dst->unk7 = D_800D6844[node].unk6;
            dst->flags = D_800D6844[node].flags & 0xFF87;
            if (D_800D6844[node].flags & 0x10) {
                dst->flags |= 8;
            }
            if (D_800D6844[node].flags & 8) {
                dst->flags |= 0x10;
            }
            if (D_800D6844[node].flags & 0x20) {
                dst->flags |= 0x40;
            }
            if (D_800D6844[node].flags & 0x40) {
                dst->flags |= 0x20;
            }
        }
        RR_vec2Copy(&D_800D6844[node].pos, &dst->pos);
        dst = &D_800A6544[i + 1];
        dst->type = 4;
        if (dir > 0) {
            dst->unk1 = D_800D6844[node + dir].unk1;
            dst->unk4 = D_800D6844[node + dir].unk4;
            dst->unk5 = D_800D6844[node + dir].unk5;
            dst->unk6 = D_800D6844[node + dir].unk6;
            dst->unk7 = D_800D6844[node + dir].unk7;
            dst->flags = D_800D6844[node + dir].flags;
        } else {
            dst->unk1 = D_800D6844[node + dir].unk1 & 0x80;
            dst->unk1 |= (D_800D6844[node + dir].unk1 & 7) << 3;
            dst->unk1 |= (D_800D6844[node + dir].unk1 >> 3) & 7;
            dst->unk4 = D_800D6844[node + dir].unk5;
            dst->unk5 = D_800D6844[node + dir].unk4;
            dst->unk6 = D_800D6844[node + dir].unk7;
            dst->unk7 = D_800D6844[node + dir].unk6;
            dst->flags = D_800D6844[node + dir].flags & 0xFF87;
            if (D_800D6844[node + dir].flags & 0x10) {
                dst->flags |= 8;
            }
            if (D_800D6844[node + dir].flags & 8) {
                dst->flags |= 0x10;
            }
            if (D_800D6844[node + dir].flags & 0x20) {
                dst->flags |= 0x40;
            }
            if (D_800D6844[node + dir].flags & 0x40) {
                dst->flags |= 0x20;
            }
        }
        RR_vec2Copy(&D_800D6844[node + dir].pos, &dst->pos);
        node = func_80066BA4(road, node, dir, &step, &road, &dir);
    }
    dst = &D_800A6544[n * 2];
    dst->type = 1;
    dst->unk4 = D_800A6544[n * 2 - 1].unk4;
    dst->unk5 = D_800A6544[n * 2 - 1].unk5;
    dst->unk4 = D_800A6544[n * 2 - 1].unk6;
    dst->unk5 = D_800A6544[n * 2 - 1].unk7;
    dst->flags = D_800A6544[n * 2 - 1].flags;
    dst->unk1 = D_800A6544[n * 2 - 1].unk1;
    RR_vec2Copy(&D_800D6844[node].pos, &dst->pos);
    RR_vec2Sub(&D_800A6544[n * 2].pos, &D_800A6544[n * 2 - 1].pos, &d);
    dst = &D_800A6544[n * 2 + 1];
    dst->type = 4;
    dst->unk4 = D_800A6544[n * 2 - 1].unk4;
    dst->unk5 = D_800A6544[n * 2 - 1].unk5;
    dst->unk4 = D_800A6544[n * 2 - 1].unk6;
    dst->unk5 = D_800A6544[n * 2 - 1].unk7;
    dst->flags = D_800A6544[n * 2 - 1].flags;
    dst->unk1 = D_800A6544[n * 2 - 1].unk1;
    RR_vec2Add(&D_800A6544[n * 2].pos, &d, &D_800A6544[n * 2 + 1].pos);
    dst = &D_800A6544[n * 2 + 2];
    dst->type = 3;
    dst->unk4 = D_800A6544[n * 2 - 1].unk4;
    dst->unk5 = D_800A6544[n * 2 - 1].unk5;
    dst->unk4 = D_800A6544[n * 2 - 1].unk6;
    dst->unk5 = D_800A6544[n * 2 - 1].unk7;
    dst->flags = D_800A6544[n * 2 - 1].flags;
    dst->unk1 = D_800A6544[n * 2 - 1].unk1;
    RR_vec2Add(&D_800A6544[n * 2 + 1].pos, &d, &D_800A6544[n * 2 + 2].pos);
    if (D_800D7620.start != 0) {
        if (D_800D7620.reverse) {
            RR_vec2Copy((Vec2f *)&D_800D7620.unk0->finish, (Vec2f *)&v);
            v.z = RR_angleWrap(D_800D7620.unk0->finish.z + PI);
            D_800D7620.unk20 = RR_pathNodeT(&v, D_800D7620.start);
            RR_vec2Copy((Vec2f *)&D_800D7620.unk0->start, (Vec2f *)&v);
            v.z = RR_angleWrap(D_800D7620.unk0->start.z + PI);
            if (last == first) {
                D_800D7620.unk18 = RR_pathNodeT(&v, D_800D7620.start);
            } else {
                D_800D7620.unk18 = D_800D7620.unk20;
            }
        } else {
            D_800D7620.unk20 = RR_pathNodeT(&D_800D7620.unk0->start, D_800D7620.start);
            if (last == first) {
                D_800D7620.unk18 = RR_pathNodeT(&D_800D7620.unk0->finish, D_800D7620.start);
            } else {
                D_800D7620.unk18 = D_800D7620.unk20;
            }
        }
        D_800D7620.unkC = func_8006985C(D_800A6544, D_800D7620.end, D_800D7620.unk18);
        D_800D7620.unk10 = func_8006985C(D_800A6544, D_800D7620.start, D_800D7620.unk20);
        D_800D7620.unk10 -= D_800D7620.unk20 * RR_bezier2LengthRough(&D_800A6544[0].pos, &D_800A6544[2].pos, &D_800A6544[1].pos);
        if (D_8009EAE4 == 4) {
            D_800D7620.laps = 6;
        } else if (D_8009EAE4 == 3) {
            D_800D7620.laps = 2;
        } else {
            D_800D7620.laps = 0;
        }
        D_800D7620.unk14 = D_800D7620.unkC + D_800D7620.laps * D_800D7620.unk10;
    } else {
        if (D_800D7620.reverse) {
            RR_vec2Copy((Vec2f *)&D_800D7620.unk0->start, (Vec2f *)&v);
            v.z = RR_angleWrap(D_800D7620.unk0->start.z + PI);
            D_800D7620.unk18 = RR_pathNodeT(&v, D_800D7620.end);
            D_800D7620.unkC = func_8006985C(D_800A6544, D_800D7620.end, D_800D7620.unk18);
        } else {
            D_800D7620.unk18 = RR_pathNodeT(&D_800D7620.unk0->finish, D_800D7620.end);
            D_800D7620.unkC = func_8006985C(D_800A6544, D_800D7620.end, D_800D7620.unk18);
        }
        D_800D7620.unk10 = 0.0f;
        D_800D7620.laps = 0;
        D_800D7620.unk14 = D_800D7620.unkC;
    }
}

// A speed from the speed class and the rider's unk4CC, much lower for the leader.
f32 func_80066AC8(Racer *p) {
    if (p->info->unk50) {
        return 0.0f;
    }
    if (p->info->unk40 == 0 || ((s32)D_800A6578 >= 2 && p->info->unk40 == D_800D7620.leader)) {
        return D_800A6458[D_800A6418] * 0.1f * p->rider->unk4CC;
    }
    return D_800A6458[D_800A6418] * 0.45f * p->rider->unk4CC;
}

// Grows with the place in the race (0: first).
f32 func_80066B84(Racer *p) {
    return D_800A6530 * p->info->unk40;
}

// The network node after this one along the route, over junctions too.
s32 func_80066BA4(s32 road, s32 node, s32 dir, s32 *step, s32 *road_out, s32 *dir_out) {
    s32 next = road;
    s32 n = node + dir * 2;

    if (dir > 0 && D_800D6844[n].type == 3) {
        if (D_800D7620.reverse) {
            next = RR_junctionNextReverse(D_800D7620.unk0, next + 1, (Junction *)&D_800D6844[n + 1]);
        } else {
            next = RR_junctionNext(D_800D7620.unk0, *step, (Junction *)&D_800D6844[n + 1]);
        }
        if (next < 0) {
            next = road;
            n = node;
        } else {
            (*step)++;
            n = D_800D6840[next];
        }
    } else if (dir < 0 && D_800D6844[n].type == 2) {
        if (D_800D7620.reverse) {
            next = RR_junctionNextReverse(D_800D7620.unk0, road, (Junction *)&D_800D6844[n - 1]);
        } else {
            next = RR_junctionNext(D_800D7620.unk0, *step, (Junction *)&D_800D6844[n - 1]);
        }
        if (next < 0) {
            next = road;
            n = node;
        } else {
            (*step)++;
            n = D_800D6840[next];
        }
    }
    if (D_800D6844[n].type == 2) {
        *dir_out = 1;
    } else if (D_800D6844[n].type == 3) {
        *dir_out = -1;
    } else {
        *dir_out = dir;
    }
    *road_out = next - (next & 1);
    return n;
}

// The path node after this one.
s32 func_80066D70(s32 node) {
    if (node == D_800D7620.start) {
        node = 2;
    } else if (node != D_800A6540 - 3) {
        node += 2;
    }
    return node;
}

// The path node before this one.
s32 func_80066DA0(s32 node) {
    s32 i = node;

    if (i == 0) {
        i = D_800D7620.start - 2;
    } else {
        i -= 2;
    }
    return i;
}

// Moves p along the route to a place in the network; returns the distance.
f32 func_80066DC4(Route *r, RoadPos *p, s32 to_road, s32 to_node, f32 t) {
    s32 n = 0;
    f32 dist = 0.0f;
    f32 sum = 0.0f;
    f32 len = p->len;
    s32 node = p->node;
    s32 road = p->road;
    s32 dir = p->dir;

    dist -= p->t * len;
    while (road != to_road || node != to_node) {
        dist += len;
        sum += len;
        if (dir < 0) {
            node -= 2;
            if (D_800D6844[node].type == 2) {
                if (D_800D7620.reverse) {
                    road = RR_junctionNextReverse(r, RR_roadOfNode(node), (Junction *)&D_800D6844[node - 1]);
                } else {
                    road = RR_junctionNext(r, p->step, (Junction *)&D_800D6844[node - 1]);
                }
                if (road < 0) {
                    road = RR_roadOfNode(node);
                    dir = -dir;
                } else {
                    node = D_800D6840[road];
                    if (!(road & 1)) {
                        dir = 1;
                    } else {
                        road--;
                        dir = -1;
                    }
                    p->step++;
                }
            }
        } else {
            node += 2;
            if (D_800D6844[node].type == 3) {
                if (D_800D7620.reverse) {
                    road = RR_junctionNextReverse(r, RR_roadOfNode(node) + 1, (Junction *)&D_800D6844[node + 1]);
                } else {
                    road = RR_junctionNext(r, p->step, (Junction *)&D_800D6844[node + 1]);
                }
                if (road < 0) {
                    road = RR_roadOfNode(node);
                    dir = -dir;
                } else {
                    node = D_800D6840[road];
                    if (!(road & 1)) {
                        dir = 1;
                    } else {
                        road--;
                        dir = -1;
                    }
                    p->step++;
                }
            }
        }
        n++;
        len = RR_bezier2LengthRough(&D_800D6844[node].pos, &D_800D6844[node + dir * 2].pos, &D_800D6844[node + dir].pos);
    }
    dist += t * len;
    if (n >= 2) {
        p->unk18 += dist;
    }
    p->road = road;
    p->node = node;
    p->dir = dir;
    p->t = t;
    p->len = len;
    p->unk1C += sum;
    return dist;
}

// The place on the path dist away from a racer.
void func_80067070(f32 dist, PathNode *nodes, RacerInfo *info, s32 *node, f32 *t) {
    f32 sum = 0.0f;
    s32 i = info->unk0;
    f32 len = info->unkC;

    if (info->unk50) {
        *node = i;
        *t = info->unk8;
        return;
    }
    if (dist >= 0.0f) {
        sum += len;
        while (sum < dist) {
            i = func_80066D70(i);
            len = RR_bezier2LengthRough(&nodes[i].pos, &nodes[i + 2].pos, &nodes[i + 1].pos);
            sum += len;
            if (i == D_800A6540 - 3) {
                break;
            }
        }
        *node = i;
        *t = 1.0f - (sum - dist) / len;
    } else {
        sum = dist;
        while (sum < 0.0f) {
            i = func_80066DA0(i);
            len = RR_bezier2LengthRough(&nodes[i].pos, &nodes[i + 2].pos, &nodes[i + 1].pos);
            sum += len;
            if (i == 0) {
                break;
            }
        }
        *node = i;
        *t = sum / len;
    }
}

// The place on the path dist away from a node.
void func_800671E8(f32 dist, PathNode *nodes, s32 start, s32 *node, f32 *t) {
    s32 i = start;
    f32 len = RR_bezier2LengthRough(&nodes[i].pos, &nodes[i + 2].pos, &nodes[i + 1].pos);
    f32 sum = 0.0f;

    if (dist >= 0.0f) {
        sum += len;
        while (sum < dist) {
            i = func_80066D70(i);
            len = RR_bezier2LengthRough(&nodes[i].pos, &nodes[i + 2].pos, &nodes[i + 1].pos);
            sum += len;
            if (i == D_800A6540 - 3) {
                break;
            }
        }
        *node = i;
        *t = 1.0f - (sum - dist) / len;
    } else {
        sum = dist;
        while (sum < 0.0f) {
            i = func_80066DA0(i);
            len = RR_bezier2LengthRough(&nodes[i].pos, &nodes[i + 2].pos, &nodes[i + 1].pos);
            sum += len;
            if (i == 0) {
                break;
            }
        }
        *node = i;
        *t = sum / len;
    }
}

// Moves a racer's standing to a place on the path, either way; returns the distance.
f32 func_8006736C(PathNode *nodes, RacerInfo *info, s32 node, f32 t) {
    s32 n = 0;
    f32 dist = 0.0f;
    f32 sum = 0.0f;
    f32 len = info->unkC;
    s32 i = info->unk0;

    dist -= info->unk8 * len;
    while (i < node) {
        dist += len;
        sum += len;
        i = func_80066D70(i);
        len = RR_bezier2LengthRough(&nodes[i].pos, &nodes[i + 2].pos, &nodes[i + 1].pos);
        n++;
    }
    while (i > node) {
        dist -= len;
        i = func_80066DA0(i);
        len = RR_bezier2LengthRough(&nodes[i].pos, &nodes[i + 2].pos, &nodes[i + 1].pos);
        n++;
        sum -= len;
    }
    dist += t * len;
    if (n >= 2) {
        info->unk10 += dist;
    }
    info->unk0 = i;
    info->unk8 = t;
    info->unkC = len;
    info->unk20 += sum;
    return dist;
}

// The same, only forwards: on a path without laps it doesn't go back.
f32 func_800674C4(PathNode *nodes, RacerInfo *info, s32 node, f32 t) {
    s32 n = 0;
    f32 dist = 0.0f;
    f32 sum = 0.0f;
    f32 len = info->unkC;
    s32 i = info->unk0;

    dist -= info->unk8 * len;
    if (node < i && D_800D7620.start == 0) {
        info->unk8 = 0.0f;
        return 0.0f;
    }
    if (node == i && t < 0.0f && D_800D7620.start == 0) {
        info->unk8 = 0.0f;
        return 0.0f;
    }
    while (i != node) {
        dist += len;
        sum += len;
        i = func_80066D70(i);
        len = RR_bezier2LengthRough(&nodes[i].pos, &nodes[i + 2].pos, &nodes[i + 1].pos);
        n++;
    }
    dist += t * len;
    if (n >= 2) {
        info->unk10 += dist;
    }
    info->unk0 = i;
    info->unkC = len;
    info->unk8 = t;
    info->unk20 += sum;
    return dist;
}

// Puts a link of kind 1 on either side of a road, facing heading.
void func_80067618(s32 node, s32 dir, f32 heading) {
    Obj obj;
    Vec2f p;
    Vec2f n;
    Vec3f rot;
    Vec3f pos;
    Link *l;

    RR_objInit(&obj);
    RR_maxF(RR_bezier2LengthRough(&D_800D6844[node].pos, &D_800D6844[node + dir * 2].pos, &D_800D6844[node + dir].pos) * 0.5f,
            25.0f);
    RR_bezier2Point(&D_800D6844[node].pos, &D_800D6844[node + dir * 2].pos, &D_800D6844[node + dir].pos, &p, 0.667f);
    RR_bezier2Normal(&D_800D6844[node].pos, &D_800D6844[node + dir * 2].pos, &D_800D6844[node + dir].pos, &n, 0.667f);
    func_80012A44(&p, (Vec2f *)&pos);
    pos.x += n.x * 2.35f;
    pos.y += n.y * 2.35f;
    obj.x = pos.x * 4.0f;
    obj.y = pos.y * 4.0f;
    obj.z = -1000.0f;
    func_8007C0F8(0, pos.x, pos.y, 0, 0);
    RR_objUpdateGround(&obj);
    func_8007AB74(0);
    pos.z = obj.z * 0.25f;
    rot.x = rot.y = 0.0f;
    rot.z = heading;
    l = RR_linkAlloc();
    func_800478A4(l, 1);
    RR_vec3Copy(&pos, &l->pos);
    RR_eulerToQuat(&rot, &l->rot);
    func_80012A44(&p, (Vec2f *)&pos);
    pos.x -= n.x * 2.35f;
    pos.y -= n.y * 2.35f;
    obj.x = pos.x * 4.0f;
    obj.y = pos.y * 4.0f;
    obj.z = -1000.0f;
    func_8007C0F8(0, pos.x, pos.y, 0, 0);
    RR_objUpdateGround(&obj);
    func_8007AB74(0);
    pos.z = obj.z * 0.25f;
    rot.x = rot.y = 0.0f;
    rot.z = heading;
    l = RR_linkAlloc();
    func_800478A4(l, 1);
    RR_vec3Copy(&pos, &l->pos);
    RR_eulerToQuat(&rot, &l->rot);
}

// Puts a link of kind 3 on either edge of the road at t.
// ROM quirk: n is only two floats, and RR_vec3Scale reads three.
void func_800678E0(s32 node, s32 dir, f32 t) {
    Obj obj;
    Vec2f n;
    Vec3f rot;
    Vec3f pos;
    Vec3f off;
    Link *l;

    RR_bezier2Point(&D_800D6844[node].pos, &D_800D6844[node + dir * 2].pos, &D_800D6844[node + dir].pos, &n, t);
    func_80012A44(&n, (Vec2f *)&pos);
    pos.z = 0.0f;
    RR_bezier2Normal(&D_800D6844[node].pos, &D_800D6844[node + dir * 2].pos, &D_800D6844[node + dir].pos, &n, t);
    rot.x = rot.y = 0.0f;
    rot.z = RR_angleWrap(RR_angleWrap(RR_atan2Fast(n.y, n.x)) + 1.5707964f);
    if (t > 0.5f) {
        RR_vec3Scale((Vec3f *)&n, &off, D_800D6844[node + dir * 2].unk4 * (f32)dir * 0.15f);
    } else {
        RR_vec3Scale((Vec3f *)&n, &off, D_800D6844[node].unk4 * 0.15f * (f32)dir);
    }
    l = RR_linkAlloc();
    func_800478A4(l, 3);
    RR_vec3Add(&pos, &off, &l->pos);
    RR_objInit(&obj);
    obj.x = l->pos.x * 4.0f;
    obj.y = l->pos.y * 4.0f;
    obj.z = -1000.0f;
    func_8007C0F8(0, l->pos.x, l->pos.y, 0, 0);
    RR_objUpdateGround(&obj);
    func_8007AB74(0);
    l->pos.z = obj.z * 0.25f;
    RR_eulerToQuat(&rot, &l->rot);
    if (t > 0.5f) {
        RR_vec3Scale((Vec3f *)&n, &off, D_800D6844[node + dir * 2].unk5 * (f32)dir * 0.15f);
    } else {
        RR_vec3Scale((Vec3f *)&n, &off, D_800D6844[node].unk5 * 0.15f * (f32)dir);
    }
    l = RR_linkAlloc();
    func_800478A4(l, 3);
    RR_vec3Sub(&pos, &off, &l->pos);
    RR_objInit(&obj);
    obj.x = l->pos.x * 4.0f;
    obj.y = l->pos.y * 4.0f;
    obj.z = -1000.0f;
    func_8007C0F8(0, l->pos.x, l->pos.y, 0, 0);
    RR_objUpdateGround(&obj);
    func_8007AB74(0);
    l->pos.z = obj.z * 0.25f;
    RR_eulerToQuat(&rot, &l->rot);
}

// The same with links of kind 2.
void func_80067C60(s32 node, s32 dir, f32 t) {
    Obj obj;
    Vec2f n;
    Vec3f rot;
    Vec3f pos;
    Vec3f off;
    Link *l;

    RR_bezier2Point(&D_800D6844[node].pos, &D_800D6844[node + dir * 2].pos, &D_800D6844[node + dir].pos, &n, t);
    func_80012A44(&n, (Vec2f *)&pos);
    pos.z = 0.0f;
    RR_bezier2Normal(&D_800D6844[node].pos, &D_800D6844[node + dir * 2].pos, &D_800D6844[node + dir].pos, &n, t);
    rot.x = rot.y = 0.0f;
    rot.z = RR_angleWrap(RR_angleWrap(RR_atan2Fast(n.y, n.x)) + 1.5707964f);
    if (t > 0.5f) {
        RR_vec3Scale((Vec3f *)&n, &off, D_800D6844[node + dir * 2].unk4 * 0.15f * (f32)dir);
    } else {
        RR_vec3Scale((Vec3f *)&n, &off, D_800D6844[node].unk4 * 0.15f * (f32)dir);
    }
    l = RR_linkAlloc();
    func_800478A4(l, 2);
    RR_eulerToQuat(&rot, &l->rot);
    RR_vec3Add(&pos, &off, &l->pos);
    RR_objInit(&obj);
    obj.x = l->pos.x * 4.0f;
    obj.y = l->pos.y * 4.0f;
    obj.z = -1000.0f;
    func_8007C0F8(0, l->pos.x, l->pos.y, 0, 0);
    RR_objUpdateGround(&obj);
    func_8007AB74(0);
    l->pos.z = obj.z * 0.25f;
    if (t > 0.5f) {
        RR_vec3Scale((Vec3f *)&n, &off, D_800D6844[node + dir * 2].unk5 * 0.15f * (f32)dir);
    } else {
        RR_vec3Scale((Vec3f *)&n, &off, D_800D6844[node].unk5 * 0.15f * (f32)dir);
    }
    l = RR_linkAlloc();
    func_800478A4(l, 2);
    RR_vec3Sub(&pos, &off, &l->pos);
    RR_objInit(&obj);
    obj.x = l->pos.x * 4.0f;
    obj.y = l->pos.y * 4.0f;
    obj.z = -1000.0f;
    func_8007C0F8(0, l->pos.x, l->pos.y, 0, 0);
    RR_objUpdateGround(&obj);
    func_8007AB74(0);
    l->pos.z = obj.z * 0.25f;
    RR_eulerToQuat(&rot, &l->rot);
}

// The kind of turn: 1 straight on, 3, 4 one way, 5, 6 the other, 2 sharper than that.
s32 func_80067FBC(f32 a) {
    if (fabsf(a) < 0.2617994f) {
        return 1;
    }
    if (a < 0.0f) {
        if (a > -0.9599311f) {
            return 5;
        }
        if (a > -1.9198622f) {
            return 6;
        }
        return 2;
    }
    if (a < 0.9599311f) {
        return 3;
    }
    if (a < 1.9198622f) {
        return 4;
    }
    return 2;
}

// Notes a junction of the route: where it is and which way to turn, given the headings of
// the n roads not taken.
void func_80068060(f32 dist, f32 from, f32 to, s32 n, f32 *side) {
    f32 lo;
    f32 hi;

    D_800D75F8[D_800A647C] = dist;
    D_800D7D88[D_800A647C] = RR_angleDiff(to, from);
    D_800D75D0[D_800A647C] = func_80067FBC(D_800D7D88[D_800A647C]);
    if (n == 1) {
        lo = hi = RR_angleDiff(side[0], from);
        if (D_800D7D88[D_800A647C] < lo) {
            if (D_800D75D0[D_800A647C] == 2) {
                D_800D75D0[D_800A647C] = 6;
            }
        } else if (D_800D7D88[D_800A647C] > lo) {
            if (D_800D75D0[D_800A647C] == 2) {
                D_800D75D0[D_800A647C] = 4;
            }
        }
        if (D_800D7D88[D_800A647C] < 0.0f && lo > 0.0f) {
            if (D_800D75D0[D_800A647C] == 1) {
                D_800D75D0[D_800A647C] = 5;
            }
        }
        if (D_800D7D88[D_800A647C] > 0.0f && lo < 0.0f) {
            if (D_800D75D0[D_800A647C] == 1) {
                D_800D75D0[D_800A647C] = 3;
            }
        }
    } else if (n == 2) {
        lo = RR_angleDiff(side[0], from);
        hi = RR_angleDiff(side[1], from);
        if (lo > hi) {
            RR_swapF(&lo, &hi);
        }
        if (D_800D7D88[D_800A647C] < lo) {
            if (D_800D75D0[D_800A647C] == 2) {
                D_800D75D0[D_800A647C] = 6;
            }
        } else if (D_800D7D88[D_800A647C] > hi) {
            if (D_800D75D0[D_800A647C] == 2) {
                D_800D75D0[D_800A647C] = 4;
            }
        } else if (D_800D75D0[D_800A647C] != 1) {
            D_800D75D0[D_800A647C] = 1;
        }
    }
    D_800A647C++;
}

// Goes through the road network from p to (to_road, to_node), notes the turn at every junction
// (func_80068060) and places the links at the side roads (func_80067618).
void func_80068314(Route *r, RoadPos *p, s32 to_road, s32 to_node, f32 t) {
    Vec2f tan;
    s32 n = 0;
    f32 side[2] = {-999.0f, -999.0f};
    Vec3f pos;
    s32 from;
    s32 skip = 0;
    f32 dist = 0.0f;
    f32 sum = 0.0f;
    s32 node = p->node;
    s32 road = p->road;
    f32 len = p->len;
    s32 dir = p->dir;
    f32 head;
    f32 head_end;
    Junction *j;
    s32 other;
    s32 other_dir;
    s32 id;
    s32 k;
    s32 i;

    dist -= p->t * len;
    D_800A647C = 0;
    if (D_800D7620.reverse) {
        RR_vec2Copy((Vec2f *)&r->finish, (Vec2f *)&pos);
        pos.z = RR_angleWrap(r->finish.z + PI);
    } else {
        RR_vec2Copy((Vec2f *)&r->start, (Vec2f *)&pos);
        pos.z = r->start.z;
    }
    func_80067C60(node, dir, RR_roadNodeT(&pos, node, dir));
    while (road != to_road || node != to_node) {
        dist += len;
        sum += len;
        if (dir < 0) {
            node -= 2;
            from = node;
            if (D_800D6844[node].type == 2) {
                j = (Junction *)&D_800D6844[node - 1];
                if (D_800D7620.reverse) {
                    road = RR_junctionNextReverse(r, RR_roadOfNode(node), j);
                } else {
                    road = RR_junctionNext(r, p->step, j);
                }
                if (road < 0) {
                    road = RR_roadOfNode(node);
                    dir = -dir;
                } else {
                    node = D_800D6840[road];
                    if (!(road & 1)) {
                        dir = 1;
                    } else {
                        road--;
                        dir = -1;
                    }
                    len = RR_bezier2LengthRough(&D_800D6844[node].pos, &D_800D6844[node + dir * 2].pos,
                                                &D_800D6844[node + dir].pos);
                    p->step++;
                    if (skip) {
                        skip ^= 1;
                        continue;
                    }
                    RR_bezier2Tangent(&D_800D6844[node].pos, &D_800D6844[node + dir * 2].pos,
                                      &D_800D6844[node + dir].pos, &tan, 0.0f);
                    head = RR_angleWrap(RR_angleWrap(RR_atan2Fast(tan.y, tan.x)) + 1.5707964f);
                    RR_bezier2Tangent(&D_800D6844[node].pos, &D_800D6844[node + dir * 2].pos,
                                      &D_800D6844[node + dir].pos, &tan, 1.0f);
                    head_end = RR_angleWrap(RR_angleWrap(RR_atan2Fast(tan.y, tan.x)) + 1.5707964f);
                    k = 0;
                    for (i = 0; i < 4; i++) {
                        id = j->road[i];
                        if (id == -1) {
                            break;
                        }
                        other = D_800D6840[id];
                        if (other != node && other != from) {
                            other_dir = -1;
                            if (!(id & 1)) {
                                other_dir = 1;
                            }
                            RR_bezier2Tangent(&D_800D6844[other].pos, &D_800D6844[other + other_dir * 2].pos,
                                              &D_800D6844[other + other_dir].pos, &tan, 1.0f);
                            side[k++] = RR_angleWrap(RR_angleWrap(RR_atan2Fast(tan.y, tan.x)) + 1.5707964f);
                            func_80067618(other, other_dir, head_end);
                        }
                    }
                    func_80068060(dist, head, head_end, k, side);
                    skip ^= 1;
                }
            } else {
                len = RR_bezier2LengthRough(&D_800D6844[node].pos, &D_800D6844[node + dir * 2].pos,
                                            &D_800D6844[node + dir].pos);
            }
        } else {
            node += 2;
            from = node;
            if (D_800D6844[node].type == 3) {
                j = (Junction *)&D_800D6844[node + 1];
                if (D_800D7620.reverse) {
                    road = RR_junctionNextReverse(r, RR_roadOfNode(node) + 1, j);
                } else {
                    road = RR_junctionNext(r, p->step, j);
                }
                if (road < 0) {
                    road = RR_roadOfNode(node);
                    dir = -dir;
                } else {
                    node = D_800D6840[road];
                    if (!(road & 1)) {
                        dir = 1;
                    } else {
                        road--;
                        dir = -1;
                    }
                    p->step++;
                    len = RR_bezier2LengthRough(&D_800D6844[node].pos, &D_800D6844[node + dir * 2].pos,
                                                &D_800D6844[node + dir].pos);
                    if (skip) {
                        skip ^= 1;
                        continue;
                    }
                    RR_bezier2Tangent(&D_800D6844[node].pos, &D_800D6844[node + dir * 2].pos,
                                      &D_800D6844[node + dir].pos, &tan, 0.0f);
                    head = RR_angleWrap(RR_angleWrap(RR_atan2Fast(tan.y, tan.x)) + 1.5707964f);
                    RR_bezier2Tangent(&D_800D6844[node].pos, &D_800D6844[node + dir * 2].pos,
                                      &D_800D6844[node + dir].pos, &tan, 1.0f);
                    head_end = RR_angleWrap(RR_angleWrap(RR_atan2Fast(tan.y, tan.x)) + 1.5707964f);
                    k = 0;
                    for (i = 0; i < 4; i++) {
                        id = j->road[i];
                        if (id == -1) {
                            break;
                        }
                        other = D_800D6840[id];
                        if (other != node && other != from) {
                            other_dir = -1;
                            if (!(id & 1)) {
                                other_dir = 1;
                            }
                            RR_bezier2Tangent(&D_800D6844[other].pos, &D_800D6844[other + other_dir * 2].pos,
                                              &D_800D6844[other + other_dir].pos, &tan, 1.0f);
                            side[k++] = RR_angleWrap(RR_angleWrap(RR_atan2Fast(tan.y, tan.x)) + 1.5707964f);
                            func_80067618(other, other_dir, head_end);
                        }
                    }
                    func_80068060(dist, head, head_end, k, side);
                    skip ^= 1;
                }
            } else {
                len = RR_bezier2LengthRough(&D_800D6844[node].pos, &D_800D6844[node + dir * 2].pos,
                                            &D_800D6844[node + dir].pos);
            }
        }
        n++;
    }
    dist += t * len;
    if (n >= 2) {
        p->unk18 += dist;
    }
    p->road = road;
    p->node = node;
    p->dir = dir;
    p->len = len;
    p->t = t;
    p->unk1C += sum;
    func_800678E0(node, dir, t);
}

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

// The distance along the path from its start to a node and t.
// Inferred: st, from the frame and a store to its unkC that is never read (as in func_800696E0).
f32 func_8006985C(PathNode *nodes, s32 node, f32 t) {
    RaceState st;
    RacerInfo info;

    func_80068C70(&info);
    info.unk0 = 0;
    info.unk8 = 0.0f;
    info.unk20 = 0.0f;
    info.unkC = RR_bezier2LengthRough(&nodes[0].pos, &nodes[2].pos, &nodes[1].pos);
    st.unkC = func_8006736C(nodes, &info, node, t);
    return st.unkC;
}

// Takes the routes from the loaded file.
void func_800698E4(RouteList *p) {
    s32 *count = &p->count;

    D_800A6520 = *count;
    D_800A6524 = p->routes;
}

// Takes a random obstacle (never the first) out of a list of n; returns whether it did.
s32 RR_obstacleRemoveRandom(Obstacle *head, s32 n) {
    s32 k = RR_randI(n);
    Obstacle *p = head;
    Obstacle *o;
    Obstacle *next;
    s32 i;

    if (p == NULL) {
        return 0;
    }
    for (i = 0; i < k; i++) {
        p = p->next;
    }
    o = p->next;
    if (o != NULL) {
        next = o->next;
        func_8004657C(o);
        p->next = next;
        return 1;
    }
    return 0;
}

// Files a roadside object into the list of obstacles, sorted by distance, unless it is there
// already. Returns 0 when there is no room.
s32 RR_obstacleAdd(SceneryItem *item, f32 dist) {
    Obstacle *p;
    Obstacle *o;
    Obstacle *next;

    if (D_800A6404 >= 191) {
        if (RR_obstacleRemoveRandom(D_800A6400, D_800A6404)) {
            D_800A6404--;
        }
    }
    p = func_80046550();
    D_800A6408++;
    if (p == NULL) {
        return 0;
    }
    RR_vec3Copy(&item->pos, &p->pos);
    p->radius = item->radius;
    p->height = item->height;
    p->kind = item->kind;
    p->unk16 = item->unk2A;
    p->dist = dist;
    D_800A6404++;
    if (D_800A6400 == NULL) {
        D_800A6400 = p;
        p->next = NULL;
        return 1;
    }
    o = D_800A6400;
    if (dist < o->dist) {
        D_800A6400 = p;
        p->next = o;
        return 1;
    }
    while (o->next != NULL) {
        next = o->next;
        if (p->dist < next->dist) {
            if (p->pos.x == o->pos.x && p->pos.y == o->pos.y) {
                func_8004657C(p);
                D_800A6404--;
                D_800A6408--;
                return 1;
            }
            p->next = next;
            o->next = p;
            return 1;
        }
        if (p->dist == next->dist) {
            if (p->pos.x == next->pos.x && p->pos.y == next->pos.y) {
                func_8004657C(p);
                D_800A6404--;
                D_800A6408--;
                return 1;
            }
            if (p->pos.x == o->pos.x && p->pos.y == o->pos.y) {
                func_8004657C(p);
                D_800A6404--;
                D_800A6408--;
                return 1;
            }
            p->next = next;
            o->next = p;
            return 1;
        }
        o = next;
    }
    o->next = p;
    p->next = NULL;
    return 1;
}

// Lists the roadside objects that stand on the road or its edges, in the cells the path goes through.
// The longer the race, the narrower the edges looked at. ROM quirk: the outermost band counts 0.
void func_80069B6C(void) {
    Vec2f dir;
    Vec2f out;
    RacerInfo info;
    s32 idx = 0;
    f32 dist;
    f32 t;
    s32 last = -1;
    s32 cell;
    s32 i;
    s32 x;
    s32 y;
    s32 sub;
    s32 j;
    f32 k;
    SceneryBlock *block;
    SceneryList *list;
    SceneryItem *item;
    u16 *e;
    u16 *q;

    func_800464E8();
    D_800A6400 = NULL;
    D_800A6404 = 0;
    D_800A6408 = 0;
    if (D_800D7620.unkC > 10000.0f) {
        k = 10000.0f / D_800D7620.unkC * 0.5f;
    } else {
        k = 1.0f;
    }
    for (i = 0; i < D_800A6540 - 2; i += 2) {
        cell = (s32)((D_800A6544[i].pos.x * 4.0f + (D_800DEA8C * D_800DACD0 >> 1)) / D_800DACD0) * D_800DEA8C +
            (s32)((D_800A6544[i].pos.y * 4.0f + (D_800DEA8C * D_800DACD0 >> 1)) / D_800DACD0);
        if (cell != last) {
            last = cell;
            if (D_800DDEA4[cell].type != 5) {
                func_8007AB74(1);
                func_8007C0F8(0, D_800A6544[i].pos.x, D_800A6544[i].pos.y, 0, 1);
            }
            for (x = 0; x < 8; x++) {
                for (y = 0; y < 8; y++) {
                    sub = x * 8 + y;
                    block = D_800DDE98[cell].data;
                    if (block != NULL) {
                        e = block->lists;
                        e += sub;
                        if (*e != 0) {
                            list = (SceneryList *)((u8 *)e + *e);
                            q = list->items;
                            for (j = 0; j < list->count; j++, q++) {
                                item = (SceneryItem *)((u8 *)q - *q);
                                if (item->kind >= 0xFF && item->kind <= 0x101) {
                                    continue;
                                }
                                RR_bezier2Normal(&D_800A6544[i].pos, &D_800A6544[i + 2].pos, &D_800A6544[i + 1].pos, &dir, 0.0f);
                                if (i > 0) {
                                    idx = i - 2;
                                } else {
                                    idx = 0;
                                }
                                if (func_80050D80((Vec2f *)&item->pos, &idx, &dist, &t, &out, &dir)) {
                                    if (dist + item->radius > -(D_800A6544[idx].unk4 * 0.15f + k * ((D_800A6544[idx].unk6 & 0x1F) * 0.3f) +
                                                                (D_800A6544[idx].unk6 >> 5) * 0.0f) &&
                                        dist - item->radius < D_800A6544[idx].unk5 * 0.15f + k * ((D_800A6544[idx].unk7 & 0x1F) * 0.3f) +
                                                                (D_800A6544[idx].unk7 >> 5) * 0.0f) {
                                        func_80068C70(&info);
                                        if (t > 0.0f && t < 1.0f) {
                                            if (!RR_obstacleAdd(item, func_8006736C(D_800A6544, &info, idx, t))) {
                                                return;
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

// Puts out the things to pick up that lie near the path, except what the level or a cheat
// leaves out, and counts them.
void func_80069FE4(void) {
    Vec3f pos;
    Vec2f out;
    Vec2f dir;
    s32 idx;
    f32 dist;
    f32 t;
    s32 i;
    s32 j;
    s32 ok;

    for (i = 0; i < D_800A1804; i++) {
        pos.x = D_800A1800[i].pos.x;
        pos.y = D_800A1800[i].pos.y;
        pos.z = D_800A1800[i].pos.z;
        for (j = 0; j < D_800A6540 - 2; j += 2) {
            RR_bezier2Normal(&D_800A6544[j].pos, &D_800A6544[j + 2].pos, &D_800A6544[j + 1].pos, &dir, 0.0f);
            if (j > 0) {
                idx = j - 2;
            } else {
                idx = 0;
            }
            if (func_80050D80((Vec2f *)&pos, &idx, &dist, &t, &out, &dir)) {
                if (fabsf(dist) < 400.0f) {
                    ok = 1;
                    if (D_800A1800[i].kind == 11.0f && g_state == 0x16) {
                        if (D_800A6690 < 4) {
                            ok = 0;
                        }
                    }
                    if (D_800A77C8.unk16) {
                        if (D_800A1800[i].kind == 1.0f || D_800A1800[i].kind == 2.0f) {
                            ok = 0;
                        }
                    } else if (D_800A77C8.unk14) {
                        if (D_800A1800[i].kind == 1.0f) {
                            ok = 0;
                        }
                    }
                    if (ok) {
                        func_800479B4(RR_linkAlloc(), &D_800A1800[i]);
                        D_800A640C++;
                        break;
                    }
                }
            }
        }
    }
    D_800A6410 = D_800A640C;
}

// Works out which way a racer off the track has to go to get back to it, further along the
// longer it has been off.
void func_8006A254(Racer *p) {
    Vec2f pos;
    s32 node;
    f32 t;
    f32 d = (p->rider->unk7EC - p->unkF0->unk4) * 0.7f;

    if (D_800D7620.unk5A) {
        f32 max = D_800D7620.unkC * 0.2f;
        if (d > max) {
            d = max;
        }
    }
    func_80067070(p->info->unk8 * p->info->unkC + d, D_800A6544, p->info, &node, &t);
    RR_bezier2Point(&D_800A6544[node].pos, &D_800A6544[node + 2].pos, &D_800A6544[node + 1].pos, &pos, t);
    D_800A6480[p->unk8] = RR_angleDiff(RR_angleWrap(RR_atan2Fast(pos.y - p->bike->body.pos.y, pos.x - p->bike->body.pos.x)),
                                       p->bike->body.euler.z);
}

// The same for a point 50 further along the path.
void func_8006A380(Racer *p) {
    Vec2f pos;
    s32 node;
    f32 t;

    func_80067070(p->info->unk8 * p->info->unkC + 50.0f, D_800A6544, p->info, &node, &t);
    RR_bezier2Point(&D_800A6544[node].pos, &D_800A6544[node + 2].pos, &D_800A6544[node + 1].pos, &pos, t);
    D_800A6480[p->unk8] = RR_angleDiff(RR_angleWrap(RR_atan2Fast(pos.y - p->bike->body.pos.y, pos.x - p->bike->body.pos.x)),
                                       p->bike->body.euler.z);
}

// The arrow to show a racer and its colour: the way back to the track, or the way to turn at
// the next junction (blinking). 0: none.
s32 func_8006A460(s32 racer, f32 *r, f32 *g, f32 *b) {
    Racer *p = &D_800D8570[racer];
    RacerInfo *info = p->info;
    f32 dist = D_800D77A0[info->unk40].dist;
    s32 i;

    if (p->rider->unk7F6) {
        return 0;
    }
    if (p->unkF0->unk0 >= 0.0f) {
        *r = 1.0f;
        *g = 0.5f;
        *b = 0.5f;
        return func_80067FBC(D_800A6480[p->unk8]);
    }
    if (info->unk24) {
        *r = 1.0f;
        *g = 0.75f;
        *b = 0.75f;
        return func_80067FBC(D_800A6480[p->unk8]);
    }
    *r = 1.0f;
    *g = 1.0f;
    *b = 1.0f;
    if ((s32)(g_clock * 4.0f) & 1) {
        for (i = 0; i < D_800A647C; i++) {
            if (D_800D75F8[i] > dist - 10.0f && D_800D75F8[i] - dist < 240.0f) {
                return D_800D75D0[i];
            }
        }
    }
    return 0;
}
