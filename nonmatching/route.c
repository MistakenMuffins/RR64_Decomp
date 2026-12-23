// func_80068314 (route.c, 0x784 bytes): 10 off, 481/481 instructions.
// Goes through the road network from p to (to_road, to_node), notes the turn at every junction
// (func_80068060) and places the links at the side roads (func_80067618).
//
// Only the order of the first instructions differs. The ROM saves all registers first, then come
// `sw zero,0x38(sp)` (n), `skip = 0`, `sum = 0`, `lui %hi(D_800A647C)`, `sw a1,0x9C(sp)` and the loads.
// Here skip, sum and the lui are between the saves. All of these give 10 or worse:
// - the zeros in the declarations or as statements, before or after the loads, chained
// - `D_800A647C = 0` before or after `dist -= p->t * len`
// - side[] set in a chain or in a loop
// - the order of sum and dist
// - `do {} while (0)` around the zeros: their order is right, but the loads and the arguments' stores
//   then come before them (21); around everything set at the start 22; empty 22
// Leaving variables unset gives 5 or 6, but is wrong.
// It looks as if a block or loop starts right after the saves. Not tried: the same statements in both
// arms of an if / else (this is what makes func_80066040 match).
//
// When it matches: delete its `const` lines in route.c, and join route_b.c to route.c again (without
// the two route_b lines in roadrash64.yaml).
void func_80068314(Route *r, RoadPos *p, s32 to_road, s32 to_node, f32 t) {
    Vec2f tan;
    f32 side[2];
    Vec3f pos;
    s32 n = 0;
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
    side[0] = -999.0f;
    side[1] = -999.0f;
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
