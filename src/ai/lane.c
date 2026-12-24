// Computer riders choosing where to ride across the road (0x800526E0 - 0x80053FE0). All offsets
// are sideways distances from the track path. RR_cpuPickOffset works out the road's edges and a
// wanted offset (CpuState.wanted_offset), moved when one of two other racers (main_target, near_target) is close.
// RR_cpuAvoidTraffic then builds two lists of free gaps across the road, cutting out strips at the
// edges, vehicles and obstacles (RR_gapListCut), and RR_cpuPickGap picks a gap
// and sets CpuState.steer_stiffness to match.
#include "common.h"
#include "bike.h"
#include "race.h"
#include "racer.h"
#include "path.h"
#include "road.h"

extern u32 g_frame_count;

f32 RR_clampF(f32 x, f32 min, f32 max);
s32 RR_clampI(s32 x, s32 lo, s32 hi);
f32 RR_outsideRange(f32 x, f32 lo, f32 hi);
f32 RR_randF(f32 max);
void RR_bezier2Point(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
void RR_bezier2Normal(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
s32 RR_pathCross(Racer *r, Vec2f *p, s32 *idx, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir);
f32 RR_racerGap(Racer *a, Racer *b);
f32 RR_racerSideGap(Racer *a, Racer *b);
f32 RR_bendSide(f32 x);
void RR_pathPlaceAt(f32 dist, PathNode *nodes, s32 start, s32 *node, f32 *t);
f32 RR_cpuAvoidTraffic(Racer *r, f32 x, f32 want);
f32 RR_cpuMainTargetOffset(Racer *r, f32 d);
f32 RR_cpuNearTargetOffset(Racer *r, f32 d);

// Picks the gap to ride in: x is where the rider is, want where it would like to be.
f32 RR_cpuPickGap(Racer *r, f32 x, f32 want, f32 na, Vec2f *a, f32 nb, Vec2f *b) {
    DriveStyle *drive = r->drive_style;
    s32 i;
    s32 jb = -1;
    s32 ja;
    f32 best = 1e9f;
    f32 best2;
    f32 mid = (r->cpu->right_edge - r->cpu->left_edge) * -0.5f;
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
        r->cpu->steer_stiffness = r->drive_style->steer_stiffness;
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
        r->cpu->steer_stiffness = drive->steer_stiffness * drive->gap_stiffness;
    } else {
        r->cpu->steer_stiffness = drive->steer_stiffness * drive->dodge_stiffness;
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
    f32 pos = g_race_order[r->info->order].dist;
    f32 time;
    f32 d;
    f32 k;
    DriveStyle *drive = r->drive_style;
    Traffic *v;
    Obstacle *o;
    s32 i;
    s32 hits;
    f32 rel;
    Traffic **list = g_traffic_order;

    r->cpu->flip_buttons &= ~RACE_BUTTON_WHEELIE;
    RR_pathPlaceAt(r->bike->body.speed + pos - r->info->node_dist, g_path_nodes, r->status->node, &node, &t);
    RR_bezier2Point(&g_path_nodes[node].pos, &g_path_nodes[node + 2].pos, &g_path_nodes[node + 1].pos, &p, t);
    RR_bezier2Normal(&g_path_nodes[node].pos, &g_path_nodes[node + 2].pos, &g_path_nodes[node + 1].pos, &dir, t);
    seg = node;
    if (t < g_path_segs[seg].t_min) {
        seg--;
    } else if (g_path_segs[seg].t_max < t) {
        seg++;
    }
    if (!RR_pathCross(r, &p, &seg, &dist, &t, &out, &dir)) {
        dist = 0.0f;
    }
    left = dist - g_path_nodes[node].left_width * 0.15f;
    right = dist + g_path_nodes[node].right_width * 0.15f;
    list_a[0].x = list_b[0].x = left - (g_path_nodes[node].left_shoulder & PATH_SHOULDER_INNER_MASK) * 0.3f
        - (g_path_nodes[node].left_shoulder >> PATH_SHOULDER_OUTER_SHIFT);
    list_a[0].y = list_b[0].y = right + (g_path_nodes[node].right_shoulder & PATH_SHOULDER_INNER_MASK) * 0.3f
        + (g_path_nodes[node].right_shoulder >> PATH_SHOULDER_OUTER_SHIFT);
    na = nb = 1;
    if ((g_path_nodes[node].flags & PATH_NODE_FLAG_BLOCKED_LEFT)
        || (g_path_nodes[node + 1].flags & PATH_NODE_FLAG_BLOCKED_LEFT)) {
        range.x = left - (g_path_nodes[node].left_shoulder & PATH_SHOULDER_INNER_MASK) * 0.3f - 0.8f;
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
    if ((g_path_nodes[node].flags & PATH_NODE_FLAG_BLOCKED_RIGHT)
        || (g_path_nodes[node + 1].flags & PATH_NODE_FLAG_BLOCKED_RIGHT)) {
        range.x = right + (g_path_nodes[node].right_shoulder & PATH_SHOULDER_INNER_MASK) * 0.3f - 0.8f;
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
    for (i = g_traffic_count - 1; i >= 0; i--) {
        v = list[i];
        if (v->is_driving != 0 && pos < v->dist + v->length + 10.0f) {
            break;
        }
    }
    hits = 0;
    for (; i >= 0; i--) {
        v = list[i];
        rel = r->bike->body.speed;
        if (0.0f < v->dir) {
            rel -= v->body.speed;
        } else {
            rel += v->body.speed;
        }
        dist = rel;
        if (dist <= 0.0f) {
            continue;
        }
        d = v->dist - pos;
        if (0.0f < d) {
            time = (d - v->length) / dist;
        } else {
            time = (d + v->length) / dist;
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
        RR_pathPlaceAt(time * r->bike->body.speed + pos - r->info->node_dist, g_path_nodes, r->status->node, &node, &t);
        RR_bezier2Point(&g_path_nodes[node].pos, &g_path_nodes[node + 2].pos, &g_path_nodes[node + 1].pos, &p, t);
        RR_bezier2Normal(&g_path_nodes[node].pos, &g_path_nodes[node + 2].pos, &g_path_nodes[node + 1].pos, &dir, t);
        seg = node;
        if (t < g_path_segs[seg].t_min) {
            seg--;
        } else if (g_path_segs[seg].t_max < t) {
            seg++;
        }
        if (!RR_pathCross(r, &p, &seg, &dist, &t, &out, &dir)) {
            dist = 0.0f;
        }
        k = 1.0f - RR_clampF((time - 1.0f) / 1.25f, 0.0f, 1.0f);
        range.x = dist + v->offset - k * (v->width + 0.8f);
        range.y = dist + v->offset + k * (v->width + 0.8f);
        if (v->number % drive->ignored_traffic == r->id + 8) {
            if (time < 0.75f && range.x <= x && x <= range.y) {
                r->cpu->flip_buttons |= RACE_BUTTON_WHEELIE;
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
    for (o = g_next_obstacle[r->id]; o != NULL; o = o->next) {
        if (pos < o->dist + o->radius + 10.0f) {
            g_next_obstacle[r->id] = o;
            break;
        }
    }
    for (; o != NULL; o = o->next) {
        d = o->dist - pos;
        dist = r->bike->body.speed;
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
        RR_pathPlaceAt(o->dist - o->radius - r->info->node_dist, g_path_nodes, r->status->node, &node, &t);
        RR_bezier2Normal(&g_path_nodes[node].pos, &g_path_nodes[node + 2].pos, &g_path_nodes[node + 1].pos, &dir, t);
        seg = node;
        if (t < g_path_segs[seg].t_min) {
            seg--;
        } else if (g_path_segs[seg].t_max < t) {
            seg++;
        }
        if (!RR_pathCross(r, (Vec2f *)&o->pos, &seg, &dist, &t, &out, &dir)) {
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
        r->cpu->steer_stiffness = drive->steer_stiffness;
        return RR_clampF(want, left + drive->edge_margin, right - drive->edge_margin);
    }
    return RR_cpuPickGap(r, x, want, na, list_a, nb, list_b);
}

// The road's edges are only refreshed every 16 frames.
void RR_cpuPickOffset(Racer *r) {
    DriveStyle *drive = r->drive_style;
    FightStyle *fight = r->fight_style;
    CpuState *cpu = r->cpu;
    RacerStatus *status = r->status;
    f32 d;
    f32 da;
    f32 db;
    f32 t;
    f32 v;
    s32 fa;
    s32 fb;
    s32 mode;

    if ((g_frame_count & 0xF) == (r->id & 0xF)) {
        d = -(status->offset - r->path->offset);
        cpu->left_edge = d - g_path_nodes[status->node].left_width * 0.15f;
        cpu->left_shoulder = cpu->left_edge
            - (g_path_nodes[status->node].left_shoulder & PATH_SHOULDER_INNER_MASK) * 0.3f;
        cpu->left_verge = cpu->left_shoulder - (g_path_nodes[status->node].left_shoulder >> PATH_SHOULDER_OUTER_SHIFT);
        cpu->right_edge = d + g_path_nodes[status->node].right_width * 0.15f;
        cpu->right_shoulder = cpu->right_edge
            + (g_path_nodes[status->node].right_shoulder & PATH_SHOULDER_INNER_MASK) * 0.3f;
        cpu->right_verge = cpu->right_shoulder
            + (g_path_nodes[status->node].right_shoulder >> PATH_SHOULDER_OUTER_SHIFT);
    }
    cpu->wanted_offset = cpu->cruise_offset;
    if (r->info != NULL) {
        if (g_race_order[r->info->order].dist < 100.0f) {
            cpu->wanted_offset = r->cpu->start_offset;
            return;
        }
        if (cpu->main_target != NULL) {
            da = fabsf(RR_racerGap(r, cpu->main_target));
            fa = cpu->wants_hit[cpu->main_target->id];
        } else {
            da = 100000.0f;
            fa = 0;
        }
        if (r->info != NULL && cpu->near_target != NULL) {
            db = fabsf(RR_racerGap(r, cpu->near_target));
            fb = cpu->wants_hit[cpu->near_target->id];
        } else {
            db = 100000.0f;
            fb = 0;
        }
        mode = 0;
        if (fa) {
            if (fb) {
                if (da < fight->main_range && cpu->main_target->is_cpu == 0) {
                    mode = 1;
                } else if (db < fight->near_range && cpu->near_target->is_cpu == 0) {
                    mode = 2;
                } else {
                    mode = 2;
                    if (da < db) {
                        mode = 1;
                    }
                }
            } else if (da < fight->main_range) {
                mode = 1;
            }
        } else if (fb) {
            if (db < fight->near_range && cpu->near_target->is_cpu == 0) {
                mode = 2;
            }
        }
        if (mode == 1) {
            t = (da - 1.8f) / fight->main_range;
            cpu->wanted_offset = t * cpu->cruise_offset + (1.0f - t) * RR_cpuMainTargetOffset(r, da);
        } else if (mode == 2) {
            t = (db - 1.8f) / fight->near_range;
            cpu->wanted_offset = t * cpu->cruise_offset + (1.0f - t) * RR_cpuNearTargetOffset(r, db);
        }
        cpu->wanted_offset = RR_clampF(cpu->wanted_offset, cpu->left_edge + drive->edge_margin, cpu->right_edge - drive->edge_margin);
        cpu->wanted_offset = RR_cpuAvoidTraffic(r, r->path->offset, cpu->wanted_offset);
    }
}

// Offset to pass the main target on: which side depends on the bend ahead (a segment's radius), or on
// which side of it r already is.
f32 RR_cpuMainTargetOffset(Racer *r, f32 d) {
    CpuState *cpu = r->cpu;
    PathPos *path = r->path;
    FightStyle *fight = r->fight_style;
    f32 gap;
    f32 v;
    s32 i;

    if (cpu->main_target == NULL) {
        return 0.0f;
    }
    if (cpu->wants_hit[cpu->main_target->id] == 0) {
        return cpu->cruise_offset;
    }
    gap = RR_racerSideGap(r, cpu->main_target);
    i = RR_clampI((path->seg + 1) & ~1, 0, g_path_seg_count - 1);
    v = RR_bendSide(g_path_segs[i].radius);
    if (v == 0.0f) {
        i = RR_clampI(i + 2, 0, g_path_seg_count - 1);
        v = RR_bendSide(g_path_segs[i].radius);
    }
    if (v == 0.0f) {
        v = 1.0f;
        if (0.0f < gap) {
            v = -1.0f;
        }
    }
    v *= fight->main_side;
    if (0.0f < r->fight_style->close_in && d < r->fight_style->close_range) {
        v = (0.0f <= v) ? v - r->fight_style->close_in : v + r->fight_style->close_in;
    }
    return cpu->main_target->path->offset + v;
}

// The same for the nearest racer.
f32 RR_cpuNearTargetOffset(Racer *r, f32 d) {
    CpuState *cpu = r->cpu;
    Racer *o = cpu->near_target;
    f32 v;
    s32 i;

    if (o == NULL) {
        return 0.0f;
    }
    if (cpu->wants_hit[o->id] == 0) {
        return cpu->cruise_offset;
    }
    i = RR_clampI((r->path->seg + 1) & ~1, 0, g_path_seg_count - 1);
    v = RR_bendSide(g_path_segs[i].radius);
    if (v == 0.0f) {
        i = RR_clampI(i + 2, 0, g_path_seg_count - 1);
        v = RR_bendSide(g_path_segs[i].radius);
    }
    if (v == 0.0f) {
        f32 gap = RR_racerSideGap(r, o);

        v = 1.0f;
        if (0.0f < gap) {
            v = -1.0f;
        }
    }
    v *= r->fight_style->near_side;
    if (0.0f < r->fight_style->close_in && d < r->fight_style->close_range) {
        v = (0.0f <= v) ? v - r->fight_style->close_in : v + r->fight_style->close_in;
    }
    return o->path->offset + v;
}

// A random offset between the road's edges, drive_style->edge_margin away from them.
f32 RR_cpuRandOffset(Racer *r) {
    DriveStyle *drive = r->drive_style;
    f32 a = -(g_path_nodes[r->status->node].left_width * 0.15f);
    f32 b = g_path_nodes[r->status->node].right_width * 0.15f;

    return a + drive->edge_margin + RR_randF(b - a - drive->edge_margin * 2.0f);
}
