// The race's way through the road network (0x80066040 - 0x80068A98): builds the path
// (D_800A6544) from the route, measures distances along the network and along the path, and puts
// up the objects at the junctions. The original file goes on in route_b.c, split off because
// egcs would put a constant of the first function there into .text, right behind the
// INCLUDE_ASM of func_80068314.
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

extern s32 D_800A6418;      // speed class
extern f32 D_800A6458[];    // top speed by class
extern f32 D_800A6530;
extern s32 D_8009EAE4;      // 3, 4: more laps
extern s32 D_800A647C;      // junctions passed so far
extern f32 D_800D75F8[];    // per junction: distance along the route
extern f32 D_800D7D88[];    // how far the route turns there
extern s32 D_800D75D0[];    // and which kind of turn that is (1 - 6)

f32 RR_bezier2LengthRough(Vec2f *a, Vec2f *b, Vec2f *c);
s32 RR_roadOfNode(s32 node);
s32 RR_junctionNext(Route *r, s32 n, Junction *j);
s32 RR_junctionNextReverse(Route *r, s32 end, Junction *j);
s32 RR_roadNodeNearest(Vec3f *p, s32 *dir);
f32 RR_pathNodeT(Vec3f *p, s32 node);
void RR_bezier2Point(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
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

const f32 D_80006934 = -999.0f;
const f32 D_80006938 = 3.14159274f;
const f32 D_8000693C = 1.57079637f;
const f32 D_80006940 = 1.0f;
const f32 D_80006944 = 1.0f;
const f32 D_80006948 = 1.57079637f;
const f32 D_8000694C = 1.57079637f;
const f32 D_80006950 = 1.0f;
const f32 D_80006954 = 1.0f;
const f32 D_80006958 = 1.57079637f;

INCLUDE_ASM("asm/nonmatchings/route", func_80068314);
