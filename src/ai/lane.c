// Computer riders choosing where to ride across the road (0x800526E0 - 0x80053FE0). All offsets
// are sideways distances from the track path. RR_cpuPickOffset works out the road's edges and a
// wanted offset (CpuState.wanted_offset), moved when one of two other racers (main_target, near_target) is close.
// RR_cpuAvoidTraffic then builds two lists of free gaps across the road, cutting out strips at the
// edges, vehicles and obstacles (RR_gapListCut), and RR_cpuPickGap picks a gap
// and sets CpuState.steer_stiffness to match.
#include "common.h"
#include "ai/cpu.h"
#include "ai/fight.h"
#include "ai/lane.h"
#include "ai/path.h"
#include "ai/racer.h"
#include "ai/route.h"
#include "core/bezier2.h"
#include "core/state.h"
#include "core/util.h"

#define GAPS_MAX 11         // room in the lists of gaps

// RR_cpuPickOffset: whom to ride up to.
enum {
    TARGET_NONE = 0,
    TARGET_MAIN = 1,        // CpuState.main_target
    TARGET_NEAR = 2         // CpuState.near_target
};

f32 RR_cpuMainTargetOffset(Racer *racer, f32 dist);
f32 RR_cpuNearTargetOffset(Racer *racer, f32 dist);

// Picks the gap to ride in and returns the offset to steer for: offset is where the rider is, wanted where it would
// like to be. A gap runs from x (left) to y (right). clear_gaps have more room to the things in the way; gaps are
// taken when the nearest of them is a good deal closer.
f32 RR_cpuPickGap(Racer *racer, f32 offset, f32 wanted, f32 gap_count, Vec2f *gaps, f32 clear_count,
                  Vec2f *clear_gaps) {
    DriveStyle *drive = racer->drive_style;
    s32 i;
    s32 best_clear = -1;
    s32 best_gap;
    f32 clear_dist = 1e9f;
    f32 gap_dist;
    f32 neg_half_width = (racer->cpu->right_edge - racer->cpu->left_edge) * -0.5f;
    f32 lo;
    f32 hi;
    f32 dist;

    // the nearest of clear_gaps. ROM quirk: neg_half_width is about the road's left edge; the loop for gaps has 0,
    // the path, in its place.
    for (i = 0; i < clear_count; i++) {
        lo = clear_gaps[i].x;
        hi = clear_gaps[i].y;
        if (neg_half_width < offset) {
            lo += 0.95f;
            hi += 0.95f;
        } else if (offset <= neg_half_width) {
            lo -= 0.95f;
            hi -= 0.95f;
        }
        dist = RR_outsideRange(offset, lo, hi);
        if (dist < clear_dist) {
            best_clear = i;
            clear_dist = dist;
            if (clear_dist == 0.0f) {
                break;
            }
        }
    }
    // in it already: straight on
    if (clear_dist == 0.0f && RR_outsideRange(offset, clear_gaps[i].x, clear_gaps[i].y) == 0.0f) {
        racer->cpu->steer_stiffness = racer->drive_style->steer_stiffness;
        return RR_clampF(offset, clear_gaps[best_clear].x, clear_gaps[best_clear].y);
    }
    // the nearest of gaps
    best_gap = -1;
    gap_dist = 1e9f;
    for (i = 0; i < gap_count; i++) {
        lo = gaps[i].x;
        hi = gaps[i].y;
        if (0.0f < offset) {
            lo += 0.95f;
            hi += 0.95f;
        } else if (offset <= 0.0f) {
            lo -= 0.95f;
            hi -= 0.95f;
        }
        dist = RR_outsideRange(offset, lo, hi);
        if (dist < gap_dist) {
            best_gap = i;
            gap_dist = dist;
            if (gap_dist == 0.0f) {
                break;
            }
        }
    }
    if (gap_dist < clear_dist - 1.8f) {
        wanted = RR_clampF(wanted, gaps[best_gap].x, gaps[best_gap].y);
        if (gaps[best_gap].y - gaps[best_gap].x < 3.6f) {
            wanted = (gaps[best_gap].y + gaps[best_gap].x) * 0.5f;
        } else {
            wanted = RR_clampF(wanted, gaps[best_gap].x + 1.8f, gaps[best_gap].y - 1.8f);
        }
    } else {
        wanted = RR_clampF(wanted, clear_gaps[best_clear].x, clear_gaps[best_clear].y);
    }
    if (gap_dist == 0.0f) {
        racer->cpu->steer_stiffness = drive->steer_stiffness * drive->gap_stiffness;
    } else {
        racer->cpu->steer_stiffness = drive->steer_stiffness * drive->dodge_stiffness;
    }
    return wanted;
}

// Cuts range out of gap number *gap of the list. 0 if the gap is gone (*gap steps back), else 1; a cut
// in the middle splits the gap and steps *gap to the second half.
s32 RR_gapListCut(Vec2f *range, s32 *count, s32 *gap, Vec2f *gaps) {
    s32 i;

    if (range->x < gaps[*gap].x) {
        if (!(range->y < gaps[*gap].x)) {
            if (range->y < gaps[*gap].y) {
                gaps[*gap].x = range->y;
            } else {
                for (i = *gap; i < *count - 1; i++) {
                    gaps[i].x = gaps[i + 1].x;
                    gaps[i].y = gaps[i + 1].y;
                }
                (*count)--;
                (*gap)--;
                return 0;
            }
        }
    } else if (range->x < gaps[*gap].y) {
        if (range->y < gaps[*gap].y) {
            for (i = *count - 1; *gap < i; i--) {
                gaps[i + 1].x = gaps[i].x;
                gaps[i + 1].y = gaps[i].y;
            }
            gaps[*gap + 1].x = range->y;
            gaps[*gap + 1].y = gaps[*gap].y;
            gaps[*gap].y = range->x;
            (*count)++;
            (*gap)++;
        } else {
            gaps[*gap].y = range->x;
        }
    }
    return 1;
}

// The offset to steer for: wanted if the road is clear, else a gap past the vehicles and obstacles
// that will be reached in the next couple of seconds. offset is the current one.
f32 RR_cpuAvoidTraffic(Racer *racer, f32 offset, f32 wanted) {
    Vec2f path_pos;
    Vec2f dir;
    Vec2f out;
    Vec2f range;            // the strip something takes up, from x (left) to y (right)
    Vec2f clear_gaps[GAPS_MAX]; // see RR_cpuPickGap
    Vec2f gaps[GAPS_MAX];
    s32 node;
    f32 t;
    s32 seg;
    f32 dist;               // sideways from the nodes' curve to the path; also the speed something is reached at
    s32 gap_count;
    s32 gap;
    s32 clear_count;
    f32 left;
    f32 right;
    f32 track_dist = g_race_order[racer->info->order].dist;
    f32 time;               // until it is reached
    f32 dist_ahead;
    f32 width_scale;        // 1 when it is near, less the later it is reached
    DriveStyle *drive = racer->drive_style;
    Traffic *traffic;
    Obstacle *obstacle;
    s32 i;
    s32 in_way;
    f32 closing_speed;
    Traffic **traffic_order = g_traffic_order;

    // the road where it will be in a second: one gap from edge to edge
    racer->cpu->flip_buttons &= ~RACE_BUTTON_WHEELIE;
    RR_pathPlaceAt(racer->bike->body.speed + track_dist - racer->info->node_dist, g_path_nodes, racer->status->node,
                   &node, &t);
    RR_bezier2Point(NODE_CURVE(g_path_nodes, node), &path_pos, t);
    RR_bezier2Normal(NODE_CURVE(g_path_nodes, node), &dir, t);
    seg = node;
    if (t < g_path_segs[seg].t_min) {
        seg--;
    } else if (g_path_segs[seg].t_max < t) {
        seg++;
    }
    if (!RR_pathCross(racer, &path_pos, &seg, &dist, &t, &out, &dir)) {
        dist = 0.0f;
    }
    left = dist - PATH_WIDTH(g_path_nodes[node].left_width);
    right = dist + PATH_WIDTH(g_path_nodes[node].right_width);
    gaps[0].x = clear_gaps[0].x = left - PATH_INNER_BAND(g_path_nodes[node].left_shoulder)
        - PATH_OUTER_BAND(g_path_nodes[node].left_shoulder);
    gaps[0].y = clear_gaps[0].y = right + PATH_INNER_BAND(g_path_nodes[node].right_shoulder)
        + PATH_OUTER_BAND(g_path_nodes[node].right_shoulder);
    gap_count = clear_count = 1;

    // what stands along the shoulders
    if ((g_path_nodes[node].flags & PATH_NODE_FLAG_BLOCKED_LEFT)
        || (g_path_nodes[node + 1].flags & PATH_NODE_FLAG_BLOCKED_LEFT)) {
        range.x = left - PATH_INNER_BAND(g_path_nodes[node].left_shoulder) - 0.8f;
        range.y = range.x + 1.6f;
        for (gap = 0; gap < gap_count; gap++) {
            RR_gapListCut(&range, &gap_count, &gap, gaps);
        }
        range.x -= 2.4f;
        range.y += 1.2f;
        for (gap = 0; gap < clear_count; gap++) {
            RR_gapListCut(&range, &clear_count, &gap, clear_gaps);
        }
    }
    if ((g_path_nodes[node].flags & PATH_NODE_FLAG_BLOCKED_RIGHT)
        || (g_path_nodes[node + 1].flags & PATH_NODE_FLAG_BLOCKED_RIGHT)) {
        range.x = right + PATH_INNER_BAND(g_path_nodes[node].right_shoulder) - 0.8f;
        range.y = range.x + 1.6f;
        for (gap = 0; gap < gap_count; gap++) {
            RR_gapListCut(&range, &gap_count, &gap, gaps);
        }
        range.x -= 1.2f;
        range.y += 2.4f;
        for (gap = 0; gap < clear_count; gap++) {
            RR_gapListCut(&range, &clear_count, &gap, clear_gaps);
        }
    }

    // vehicles: the first one not passed yet, then up to 4 of those reached within 2.25 s
    for (i = g_traffic_count - 1; i >= 0; i--) {
        traffic = traffic_order[i];
        if (traffic->is_driving != 0 && track_dist < traffic->dist + traffic->length + 10.0f) {
            break;
        }
    }
    in_way = 0;
    for (; i >= 0; i--) {
        traffic = traffic_order[i];
        closing_speed = racer->bike->body.speed;
        if (0.0f < traffic->dir) {
            closing_speed -= traffic->body.speed;
        } else {
            closing_speed += traffic->body.speed;
        }
        dist = closing_speed;
        if (dist <= 0.0f) {
            continue;
        }
        dist_ahead = traffic->dist - track_dist;
        if (0.0f < dist_ahead) {
            time = (dist_ahead - traffic->length) / dist;
        } else {
            time = (dist_ahead + traffic->length) / dist;
        }
        if (2.25f < time) {
            if (107287.2f < dist_ahead) {   // 240 s at 447.03, the speed that stands for no limit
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
        RR_pathPlaceAt(time * racer->bike->body.speed + track_dist - racer->info->node_dist, g_path_nodes,
                       racer->status->node, &node, &t);
        RR_bezier2Point(NODE_CURVE(g_path_nodes, node), &path_pos, t);
        RR_bezier2Normal(NODE_CURVE(g_path_nodes, node), &dir, t);
        seg = node;
        if (t < g_path_segs[seg].t_min) {
            seg--;
        } else if (g_path_segs[seg].t_max < t) {
            seg++;
        }
        if (!RR_pathCross(racer, &path_pos, &seg, &dist, &t, &out, &dir)) {
            dist = 0.0f;
        }
        width_scale = 1.0f - RR_clampF((time - 1.0f) / 1.25f, 0.0f, 1.0f);
        range.x = dist + traffic->offset - width_scale * (traffic->width + 0.8f);
        range.y = dist + traffic->offset + width_scale * (traffic->width + 0.8f);
        if (traffic->number % drive->ignored_traffic == racer->id + 8) {
            // one it doesn't avoid: a wheelie when it is about to hit it
            if (time < 0.75f && range.x <= offset && offset <= range.y) {
                racer->cpu->flip_buttons |= RACE_BUTTON_WHEELIE;
            }
        } else {
            for (gap = 0; gap < gap_count; gap++) {
                RR_gapListCut(&range, &gap_count, &gap, gaps);
            }
            range.x -= width_scale * 1.8f;
            range.y += width_scale * 1.8f;
            for (gap = 0; gap < clear_count; gap++) {
                RR_gapListCut(&range, &clear_count, &gap, clear_gaps);
            }
            if (++in_way >= 4) {
                break;
            }
        }
    }

    // obstacles: the same, those reached within 1.5 s, until there are 10 things
    for (obstacle = g_next_obstacle[racer->id]; obstacle != NULL; obstacle = obstacle->next) {
        if (track_dist < obstacle->dist + obstacle->radius + 10.0f) {
            g_next_obstacle[racer->id] = obstacle;
            break;
        }
    }
    for (; obstacle != NULL; obstacle = obstacle->next) {
        dist_ahead = obstacle->dist - track_dist;
        dist = racer->bike->body.speed;
        if (0.0f < dist_ahead) {
            time = (dist_ahead - obstacle->radius - 1.0f) / dist;
        } else {
            time = (dist_ahead + obstacle->radius + 1.0f) / dist;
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
        RR_pathPlaceAt(obstacle->dist - obstacle->radius - racer->info->node_dist, g_path_nodes, racer->status->node,
                       &node, &t);
        RR_bezier2Normal(NODE_CURVE(g_path_nodes, node), &dir, t);
        seg = node;
        if (t < g_path_segs[seg].t_min) {
            seg--;
        } else if (g_path_segs[seg].t_max < t) {
            seg++;
        }
        if (!RR_pathCross(racer, (Vec2f *)&obstacle->pos, &seg, &dist, &t, &out, &dir)) {
            dist = 0.0f;
        }
        width_scale = 1.0f - RR_clampF((time - 0.75f) / 0.75f, 0.0f, 1.0f);
        range.x = dist - width_scale * (obstacle->radius + 0.8f);
        range.y = dist + width_scale * (obstacle->radius + 0.8f);
        for (gap = 0; gap < gap_count; gap++) {
            RR_gapListCut(&range, &gap_count, &gap, gaps);
        }
        range.x -= width_scale * 1.2f;
        range.y += width_scale * 1.2f;
        for (gap = 0; gap < clear_count; gap++) {
            RR_gapListCut(&range, &clear_count, &gap, clear_gaps);
        }
        if (++in_way >= 10) {
            break;
        }
    }
    if (in_way <= 0) {
        racer->cpu->steer_stiffness = drive->steer_stiffness;
        return RR_clampF(wanted, left + drive->edge_margin, right - drive->edge_margin);
    }
    return RR_cpuPickGap(racer, offset, wanted, gap_count, gaps, clear_count, clear_gaps);
}

// Sets CpuState.wanted_offset: near the racer it wants to hit, else the cruise offset, then past what is in the way.
// The road's edges are only refreshed every 16 frames.
void RR_cpuPickOffset(Racer *racer) {
    DriveStyle *drive = racer->drive_style;
    FightStyle *fight = racer->fight_style;
    CpuState *cpu = racer->cpu;
    RacerStatus *status = racer->status;
    f32 shift;              // from an offset on the nodes' curve to one on the path
    f32 main_dist;
    f32 near_dist;
    f32 cruise_share;
    s32 hit_main;
    s32 hit_near;
    s32 target;

    if ((g_frame_count & 0xF) == (racer->id & 0xF)) {
        shift = -(status->offset - racer->path->offset);
        cpu->left_edge = shift - PATH_WIDTH(g_path_nodes[status->node].left_width);
        cpu->left_shoulder = cpu->left_edge
            - PATH_INNER_BAND(g_path_nodes[status->node].left_shoulder);
        cpu->left_verge = cpu->left_shoulder - PATH_OUTER_BAND(g_path_nodes[status->node].left_shoulder);
        cpu->right_edge = shift + PATH_WIDTH(g_path_nodes[status->node].right_width);
        cpu->right_shoulder = cpu->right_edge
            + PATH_INNER_BAND(g_path_nodes[status->node].right_shoulder);
        cpu->right_verge = cpu->right_shoulder
            + PATH_OUTER_BAND(g_path_nodes[status->node].right_shoulder);
    }
    cpu->wanted_offset = cpu->cruise_offset;
    if (racer->info != NULL) {
        if (g_race_order[racer->info->order].dist < 100.0f) {
            cpu->wanted_offset = racer->cpu->start_offset;
            return;
        }
        if (cpu->main_target != NULL) {
            main_dist = fabsf(RR_racerGap(racer, cpu->main_target));
            hit_main = cpu->wants_hit[cpu->main_target->id];
        } else {
            main_dist = 100000.0f;
            hit_main = 0;
        }
        if (racer->info != NULL && cpu->near_target != NULL) {
            near_dist = fabsf(RR_racerGap(racer, cpu->near_target));
            hit_near = cpu->wants_hit[cpu->near_target->id];
        } else {
            near_dist = 100000.0f;
            hit_near = 0;
        }
        target = TARGET_NONE;
        if (hit_main) {
            if (hit_near) {
                if (main_dist < fight->main_range && cpu->main_target->is_cpu == 0) {
                    target = TARGET_MAIN;
                } else if (near_dist < fight->near_range && cpu->near_target->is_cpu == 0) {
                    target = TARGET_NEAR;
                } else {
                    target = TARGET_NEAR;
                    if (main_dist < near_dist) {
                        target = TARGET_MAIN;
                    }
                }
            } else if (main_dist < fight->main_range) {
                target = TARGET_MAIN;
            }
        } else if (hit_near) {
            if (near_dist < fight->near_range && cpu->near_target->is_cpu == 0) {
                target = TARGET_NEAR;
            }
        }
        if (target == TARGET_MAIN) {
            cruise_share = (main_dist - 1.8f) / fight->main_range;
            cpu->wanted_offset = cruise_share * cpu->cruise_offset
                + (1.0f - cruise_share) * RR_cpuMainTargetOffset(racer, main_dist);
        } else if (target == TARGET_NEAR) {
            cruise_share = (near_dist - 1.8f) / fight->near_range;
            cpu->wanted_offset = cruise_share * cpu->cruise_offset
                + (1.0f - cruise_share) * RR_cpuNearTargetOffset(racer, near_dist);
        }
        cpu->wanted_offset = RR_clampF(cpu->wanted_offset, cpu->left_edge + drive->edge_margin,
                                       cpu->right_edge - drive->edge_margin);
        cpu->wanted_offset = RR_cpuAvoidTraffic(racer, racer->path->offset, cpu->wanted_offset);
    }
}

// Offset to pass the main target on: which side depends on the bend ahead (a segment's radius), or on
// which side of it the racer already is.
f32 RR_cpuMainTargetOffset(Racer *racer, f32 dist) {
    CpuState *cpu = racer->cpu;
    PathPos *path = racer->path;
    FightStyle *fight = racer->fight_style;
    f32 gap;
    f32 side;
    s32 seg;

    if (cpu->main_target == NULL) {
        return 0.0f;
    }
    if (cpu->wants_hit[cpu->main_target->id] == 0) {
        return cpu->cruise_offset;
    }
    gap = RR_racerSideGap(racer, cpu->main_target);
    seg = RR_clampI((path->seg + 1) & ~1, 0, g_path_seg_count - 1);
    side = RR_bendSide(g_path_segs[seg].radius);
    if (side == 0.0f) {
        seg = RR_clampI(seg + 2, 0, g_path_seg_count - 1);
        side = RR_bendSide(g_path_segs[seg].radius);
    }
    if (side == 0.0f) {
        side = 1.0f;
        if (0.0f < gap) {
            side = -1.0f;
        }
    }
    side *= fight->main_side;
    if (0.0f < racer->fight_style->close_in && dist < racer->fight_style->close_range) {
        side = (0.0f <= side) ? side - racer->fight_style->close_in : side + racer->fight_style->close_in;
    }
    return cpu->main_target->path->offset + side;
}

// The same for the nearest racer.
f32 RR_cpuNearTargetOffset(Racer *racer, f32 dist) {
    CpuState *cpu = racer->cpu;
    Racer *target = cpu->near_target;
    f32 side;
    s32 seg;

    if (target == NULL) {
        return 0.0f;
    }
    if (cpu->wants_hit[target->id] == 0) {
        return cpu->cruise_offset;
    }
    seg = RR_clampI((racer->path->seg + 1) & ~1, 0, g_path_seg_count - 1);
    side = RR_bendSide(g_path_segs[seg].radius);
    if (side == 0.0f) {
        seg = RR_clampI(seg + 2, 0, g_path_seg_count - 1);
        side = RR_bendSide(g_path_segs[seg].radius);
    }
    if (side == 0.0f) {
        f32 gap = RR_racerSideGap(racer, target);

        side = 1.0f;
        if (0.0f < gap) {
            side = -1.0f;
        }
    }
    side *= racer->fight_style->near_side;
    if (0.0f < racer->fight_style->close_in && dist < racer->fight_style->close_range) {
        side = (0.0f <= side) ? side - racer->fight_style->close_in : side + racer->fight_style->close_in;
    }
    return target->path->offset + side;
}

// A random offset between the road's edges, drive_style->edge_margin away from them.
f32 RR_cpuRandOffset(Racer *racer) {
    DriveStyle *drive = racer->drive_style;
    f32 left = -PATH_WIDTH(g_path_nodes[racer->status->node].left_width);
    f32 right = PATH_WIDTH(g_path_nodes[racer->status->node].right_width);

    return left + drive->edge_margin + RR_randF(right - left - drive->edge_margin * 2.0f);
}
