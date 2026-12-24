// Computer riders (0x80051150 - 0x800526D8): setting up a racer's driving state, its tables
// (s_racer_profiles / s_drive_styles / s_fight_styles / s_pace_styles entries by id), the control hook
// for the wait on the grid (RR_cpuWaitControls), picking the riders (RR_cpuPickRiders) and following the track
// path (RR_racerFollowPath).
#include "common.h"
#include "bike.h"
#include "event.h"
#include "path.h"
#include "race.h"
#include "racer.h"
#include "road.h"
#include "state.h"

extern s32 s_gang_order[][8];   // each group's order for RaceSetup.count
extern RacerProfile s_racer_profiles[];
extern DriveStyle s_drive_styles[];
extern FightStyle s_fight_styles[];
extern PaceStyle s_pace_styles[];
extern CpuState s_cpu_states[];
extern Racer g_racers[];
extern s32 g_buttons_special;
extern f32 g_class_top_speed[];
extern s32 g_speed_class;

s32 RR_pathCross(Racer *r, Vec2f *p, s32 *idx, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir);
void RR_racerLeavePath(Racer *r);
void RR_bikeSoundsReset(Bike *k);
void RR_bikeSoundsUpdate(Bike *k);
f32 RR_randF(f32 max);
f32 RR_rand01(void);
s32 RR_randI(s32 n);
f32 RR_minF(f32 a, f32 b);
f32 RR_clampF(f32 x, f32 min, f32 max);
s32 RR_clampI(s32 x, s32 lo, s32 hi);
s32 RR_wrapI(s32 x, s32 lo, s32 hi);
char *RR_strCopyN(char *dst, char *src, s32 n);
void RR_vec3Zero(Vec3f *v);
void RR_vec2Copy(Vec2f *src, Vec2f *dst);
void RR_vec3ToVec2(Vec3f *src, Vec2f *dst);
void RR_racerControlsRollOut(Racer *p, u16 *pressed, u16 *held, f32 *throttle, f32 *brake, Vec3f *steer);
s32 RR_pathNodesCross(Vec2f *p, s32 *idx, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir);
void RR_racerEventAdd(RacerEvents *e, s32 event, char *name, s32 kind);
f32 RR_racerInfoAdvance(PathNode *nodes, RacerInfo *info, s32 node, f32 t);
f32 RR_racerInfoDist(RacerInfo *info);
void RR_racerSmoothSpeedReset(Racer *r);
void RR_racerSmoothSpeedUpdate(Racer *r);
void RR_racerSmoothAccelReset(Racer *r);
f32 RR_cpuRandOffset(Racer *r);
s32 RR_racerFindNode(Racer *r);
void RR_racerPathInit(Racer *r, Vec3f *start);
void RR_cpuReset(Racer *r);
void RR_racerFindStyles(Racer *r);
s32 RR_racerTrackUpdate(Racer *r);
f32 RR_cpuEasyRadius(Racer *r);

void RR_racerPathInit(Racer *r, Vec3f *start) {
    Vec2f out;
    f32 t;
    PathPos *path = r->path;
    Bike *bk = r->bike;
    RacerStatus *status = r->status;
    s32 i;

    path->off_since = -1.0f;
    path->off_ridden = 0.0f;
    path->seg = 0;
    path->offset = 0.0f;
    path->t = 0.0f;
    path->normal.x = bk->level_side.x;
    path->normal.y = bk->level_side.y;
    path->normal_ahead.x = bk->level_side.x;
    path->normal_ahead.y = bk->level_side.y;
    path->at_end = 0;
    status->node = r->info->node;
    status->bumped = 0;
    status->attacked = 0;
    status->hit = 0;
    status->knocked_out = 0;
    status->ever_bumped = 0;
    status->ever_attacked = 0;
    status->ever_hit = 0;
    for (i = 0; i < 14; i++) {
        status->knockouts[i] = 0;
    }
    status->gang_attacked = 0;
    status->gang_hit = 0;
    status->gang_knocked_out = 0;
    status->gang_ever_attacked = 0;
    status->gang_ever_hit = 0;
    for (i = 0; i < 9; i++) {
        status->gang_knockouts[i] = 0;
    }
    RR_pathCross(r, (Vec2f *)&bk->body.pos, &path->seg, &r->cpu->start_offset, &t, &out, &path->normal);
    RR_bikeSoundsReset(r->bike);
}

void RR_racerPathReset(Racer *r) {
    PathPos *path = r->path;
    Bike *bk = r->bike;
    RacerStatus *status = r->status;

    path->off_since = -1.0f;
    path->offset = 0.0f;
    path->t = 0.0f;
    path->normal.x = bk->level_side.x;
    path->normal.y = bk->level_side.y;
    path->normal_ahead.x = bk->level_side.x;
    path->normal_ahead.y = bk->level_side.y;
    status->bumped = 0;
    status->attacked = 0;
    status->hit = 0;
    status->knocked_out = 0;
    status->gang_attacked = 0;
    status->gang_hit = 0;
    status->gang_knocked_out = 0;
}

// start (where the race starts) is only passed on; RR_racerPathInit ignores it.
void RR_cpuInit(Racer *r, Vec3f *start) {
    DriveStyle *drive = r->drive_style;
    CpuState *cpu = r->cpu;

    g_next_obstacle[r->id] = g_obstacles;
    g_cpu_attacks[6].buttons = g_buttons_special;
    RR_racerPathInit(r, start);
    RR_cpuReset(r);
    cpu->cruise_offset = RR_cpuRandOffset(r);
    cpu->cruise_time = g_clock + 15.0f + RR_randF(10.0f);
    cpu->steer_stiffness = drive->steer_stiffness;
    cpu->top_speed = g_class_top_speed[g_speed_class];
    cpu->easy_radius = RR_cpuEasyRadius(r) * 1.1f;
    cpu->lead_player = NULL;
    cpu->unk18 = g_clock + 5.0f + r->id * 0.065f;
    cpu->slip_time = 0;
    cpu->held_buttons = 0;
    cpu->flip_buttons = 0;
    if (g_racers[0].is_cpu == 0) {
        cpu->lead_player = &g_racers[0];
    }
    r->path->at_end = 0;
    RR_racerSmoothSpeedReset(r);
    RR_racerSmoothAccelReset(r);
    RR_bikeSoundsReset(r->bike);
}

void RR_cpuReset(Racer *r) {
    CpuState *cpu = r->cpu;
    Bike *bk = r->bike;
    DriveStyle *drive = r->drive_style;
    RacerStatus *status = r->status;
    f32 *ta;
    f32 *tb;
    PhysTune *t;
    f32 v;
    f32 w;
    s32 i;

    cpu->steer_stiffness = drive->steer_stiffness;
    cpu->main_target = 0;
    cpu->near_target = 0;
    cpu->next_attack = 0;
    for (i = 0; i < 14; i++) {
        cpu->decide_time[i] = 0;
        cpu->wants_hit[i] = 0;
    }
    cpu->target_time = 0.0f;
    cpu->unk74 = cpu->unk78 = cpu->target_time;
    cpu->win_taunt_time = -1.0f;
    cpu->taunt_time = g_clock + r->fight_style->taunt_delay * 0.3f;
    v = RR_randF(r->fight_style->taunt_delay);
    t = &g_physics;
    w = cpu->taunt_time + v;
    cpu->attack_time = g_clock;
    ta = t->grip_friction;
    cpu->taunt_time = w;
    tb = t->slide_friction;
    status->bumped = 0;
    status->attacked = 0;
    status->hit = 0;
    status->knocked_out = 0;
    status->gang_attacked = 0;
    status->gang_hit = 0;
    status->gang_knocked_out = 0;
    bk->wheel[WHEEL_FRONT].grip_friction = (drive->grip_bonus + 1.0f) * ta[bk->wheel[WHEEL_FRONT].tire_kind];
    bk->wheel[WHEEL_FRONT].slide_friction = (drive->slide_bonus + 1.0f) * tb[bk->wheel[WHEEL_FRONT].tire_kind];
    bk->wheel[WHEEL_REAR].grip_friction = (drive->grip_bonus + 1.0f) * ta[bk->wheel[WHEEL_REAR].tire_kind];
    bk->wheel[WHEEL_REAR].slide_friction = (drive->slide_bonus + 1.0f) * tb[bk->wheel[WHEEL_REAR].tire_kind];
    bk->grip = drive->corner_grip * RR_minF(bk->wheel[WHEEL_FRONT].grip_friction, bk->wheel[WHEEL_REAR].grip_friction);
}

// Control hook of a computer rider on the grid: holds the brake; one of level 1 revs with the player.
// ROM quirk: it compares Bike.rpm but takes desired_rpm.
void RR_cpuWaitControls(Racer *r, u16 *a, u16 *b, f32 *c, f32 *d, Vec3f *v) {
    u32 i;
    f32 m;

    *a &= CONTROLLER_BUTTONS_C;
    *b = (*b & CONTROLLER_BUTTONS_C) | CONTROLLER_BUTTON_R;
    if (r->profile->type == PROFILE_TYPE_LEVEL_1) {
        m = -1000.0f;
        for (i = 0; i < g_racer_count; i++) {
            if (g_racers[i].is_cpu == 0 && m < g_racers[i].bike->rpm) {
                m = g_racers[i].bike->desired_rpm;
            }
        }
        if (-1000.0f < m) {
            *c = RR_clampF(m, 1000.0f, r->bike->params.max_rpm);
        }
    }
    *d = 0.0f;
    RR_vec3Zero(v);
}

// Casts the computer riders: gives every racer slot not held by a player a s_racer_profiles entry of
// type s->type. s->count says how many racers each group gets; each player takes one place in his
// own group (or, when that's full, in one of two others), and the cops are picked at random. In the
// other groups a value from 0.01 to 0.99 picks the entry, higher ones nearer the start of the
// group's list: c for the first n riders, then falling from b towards a. Each choice is moved by
// one now and then, and an entry used again takes its other name.
void RR_cpuPickRiders(RaceSetup *s, f32 a, f32 b, f32 c, s32 n) {
    f32 odds[14];
    s32 count[9];
    s32 left[9];
    RacerProfile *table[9][15];
    s8 used[9][15];
    s32 k;
    s32 total = 0;
    s32 sevens = 0;
    s32 group = GANG_RUMBLERS;
    s32 i;
    s32 j;
    s32 slot;
    s32 x;
    s32 y;
    f32 step;
    f32 roll;

    for (i = 0; i < 9; i++) {
        left[i] = 0;
        count[i] = 0;
        for (j = 0; j < 15; j++) {
            table[i][j] = NULL;
            used[i][j] = 0;
        }
    }
    for (i = 0; i < 8; i++) {
        s32 g = s_gang_order[g_racers[0].gang][i];

        left[g] = s->count[i];
        total += s->count[i];
        if (g == GANG_COPS) {
            sevens += s->count[i];
        }
    }
    for (i = 0; i < 14; i++) {
        if (g_racers[i].active != 0 && g_racers[i].is_cpu == 0) {
            total--;
            if (left[g_racers[i].gang] > 0) {
                left[g_racers[i].gang]--;
            } else {
                if (g_racers[i].gang == GANG_THRASHERS) {
                    x = GANG_THRASHERS_2;
                    y = GANG_SOLO_THRASHER_BIKE;
                    group = GANG_RUMBLERS;
                } else if (g_racers[i].gang == GANG_THRASHERS_2) {
                    x = GANG_THRASHERS;
                    y = GANG_SOLO_THRASHER_BIKE;
                    group = GANG_RUMBLERS_2;
                } else if (g_racers[i].gang == GANG_RUMBLERS) {
                    x = GANG_RUMBLERS_2;
                    y = GANG_SOLO_RUMBLER_BIKE;
                    group = GANG_THRASHERS;
                } else if (g_racers[i].gang == GANG_RUMBLERS_2) {
                    x = GANG_RUMBLERS;
                    y = GANG_SOLO_RUMBLER_BIKE;
                    group = GANG_THRASHERS_2;
                } else if (g_racers[i].gang == GANG_SOLO_THRASHER_BIKE) {
                    x = GANG_THRASHERS;
                    y = GANG_THRASHERS_2;
                    group = GANG_RUMBLERS;
                } else if (g_racers[i].gang == GANG_SOLO_RUMBLER_BIKE) {
                    x = GANG_RUMBLERS;
                    y = GANG_RUMBLERS_2;
                    group = GANG_THRASHERS;
                } else if (RR_rand01() < 0.5f) {
                    x = GANG_THRASHERS;
                    y = GANG_THRASHERS_2;
                    group = GANG_RUMBLERS;
                } else {
                    x = GANG_RUMBLERS;
                    y = GANG_RUMBLERS_2;
                    group = GANG_THRASHERS;
                }
                if (left[x] > 0) {
                    left[x]--;
                } else if (left[y] > 0) {
                    left[y]--;
                }
            }
        }
    }
    for (i = 0; s_racer_profiles[i].type != PROFILE_TYPE_END; i++) {
        if (s_racer_profiles[i].type == s->type) {
            table[s_racer_profiles[i].gang][count[s_racer_profiles[i].gang]] = &s_racer_profiles[i];
            count[s_racer_profiles[i].gang]++;
        }
    }
    a = RR_clampF(a, 0.01f, 0.99f);
    b = RR_clampF(b, 0.01f, 0.99f);
    c = RR_clampF(c, 0.01f, 0.99f);
    for (i = 0; i < total - sevens && i < n; i++) {
        odds[i] = c;
    }
    step = (b - a) / (total - n);
    b -= step;
    for (i = n; i < total - sevens; i++) {
        odds[i] = b;
        b -= step;
    }
    k = 0;
    j = 0;
    i = 0;
    while (i < total) {
        while (g_racers[j].active != 0 && g_racers[j].is_cpu == 0) {
            j++;
        }
        while (left[group] <= 0) {
            group++;
            group = (group >= 0 && group < GANG_COUNT) ? group : GANG_THRASHERS;
        }
        if (group == GANG_COPS) {
            slot = RR_randI(count[GANG_COPS] * 100) / 100;
            if (used[group][slot] > 0) {
                slot = RR_wrapI(slot + 1, 0, count[GANG_COPS] - 1);
            }
        } else {
            slot = (1.0f - odds[k]) * count[group];
            k++;
            if (slot != 0) {
                roll = RR_rand01();
                if (roll < 0.25f && used[group][slot - 1] < 2) {
                    slot--;
                } else if (0.75f < roll) {
                    slot++;
                }
                if (count[group] >= 2) {
                    slot = RR_clampI(slot, 1, count[group] - 1);
                } else {
                    slot = 0;
                }
            }
        }
        slot = RR_clampI(slot, 0, count[group] - 1);
        g_racers[j].profile = table[group][slot];
        RR_racerFindStyles(&g_racers[j]);
        g_racers[j].bike_kind = g_racers[j].profile->bike_kind;
        g_racers[j].skin = g_racers[j].profile->skin;
        g_racers[j].gang = g_racers[j].profile->gang;
        RR_strCopyN(g_racers[j].name, g_racers[j].profile->name[used[group][slot] % 2], 12);
        used[group][slot]++;
        left[group]--;
        i++;
        j++;
        group++;
    }
}

// Looks up the racer's three tables by the ids in its s_racer_profiles entry, and its s_cpu_states slot.
void RR_racerFindStyles(Racer *r) {
    s32 i;

    for (i = 0;; i++) {
        if (s_drive_styles[i].id == r->profile->drive_id) {
            r->drive_style = &s_drive_styles[i];
            break;
        }
    }
    for (i = 0;; i++) {
        if (s_fight_styles[i].id == r->profile->fight_id) {
            r->fight_style = &s_fight_styles[i];
            break;
        }
    }
    for (i = 0;; i++) {
        if (s_pace_styles[i].id == r->profile->pace_id) {
            r->pace_style = &s_pace_styles[i];
            break;
        }
    }
    r->cpu = &s_cpu_states[r->id];
}

// Picks the racer's s_racer_profiles entry, the r->id'th one of this type (the table wraps at
// its end), then the same lookups as RR_racerFindStyles.
void RR_racerPickProfile(Racer *r, s32 type) {
    s32 i;
    s32 n;
    RacerProfile *p;
    RacerProfile *q;

    n = 0;
    r->profile = NULL;
    for (i = 0;; i++) {
        q = &s_racer_profiles[i];
        if (q->type == PROFILE_TYPE_END) {
            i = 0;
        }
        p = &s_racer_profiles[i];
        if (p->type == type) {
            if (n == r->id) {
                r->profile = p;
                break;
            }
            n++;
        }
    }
    for (i = 0;; i++) {
        if (s_drive_styles[i].id == r->profile->drive_id) {
            r->drive_style = &s_drive_styles[i];
            break;
        }
    }
    for (i = 0;; i++) {
        if (s_fight_styles[i].id == r->profile->fight_id) {
            r->fight_style = &s_fight_styles[i];
            break;
        }
    }
    for (i = 0;; i++) {
        if (s_pace_styles[i].id == r->profile->pace_id) {
            r->pace_style = &s_pace_styles[i];
            break;
        }
    }
    r->cpu = &s_cpu_states[r->id];
}

// Keeps the racer's place along the track (RacerStatus, info) up to date. For a racer far off the road,
// or finding the path again, track distance gained beyond what it rode counts as skipped. Passing
// 1%, 2.5% and 5% of the race distance reports a shortcut; in a race of the Big Game the last one
// also takes the controls over (RR_racerControlsRollOut) and leaves for the state's alt 6 seconds later.
// Returns 0 if the racer can't be placed on the track.
s32 RR_racerTrackUpdate(Racer *r) {
    Vec2f out;
    Vec2f dir;
    f32 dist;
    f32 t;
    RacerStatus *status = r->status;
    s32 back = 0;
    f32 skipped = 0.0f;
    f32 moved;
    f32 left;
    f32 right;
    f32 past_left;
    f32 past_right;
    f32 rode;
    Event *ev;

    RR_vec2Copy(&r->path->normal, &dir);
    if (r->info->racing == 0 && r->info->is_cop == 0) {
        return 1;
    }
    if (0.0f <= r->path->off_since) {
        back = 1;
    }
    if (!RR_pathNodesCross((Vec2f *)&r->rider->body.pos, &status->node, &dist, &t, &out, &dir)) {
        return 0;
    }
    status->offset = dist;
    moved = RR_racerInfoAdvance(g_path_nodes, r->info, status->node, t);
    right = g_path_nodes[status->node].right_width * 0.15f
        + (g_path_nodes[status->node].right_shoulder & PATH_SHOULDER_INNER_MASK) * 0.3f
        + (g_path_nodes[status->node].right_shoulder >> PATH_SHOULDER_OUTER_SHIFT);
    left = g_path_nodes[status->node].left_width * 0.15f
        + (g_path_nodes[status->node].left_shoulder & PATH_SHOULDER_INNER_MASK) * 0.3f
        + (g_path_nodes[status->node].left_shoulder >> PATH_SHOULDER_OUTER_SHIFT);
    past_left = -status->offset - left;
    past_right = status->offset - right;
    if ((past_left > 8.0f && status->offset < -16.0f) || (past_right > 8.0f && status->offset > 16.0f)) {
        if (r->info->off_track == 0) {
            r->info->off_track_ridden = r->bike->odometer;
            r->info->off_track_gain = 0.0f;
        }
        r->info->off_track = 1;
        r->info->off_track_gain += moved;
    } else if (back) {
        r->info->off_track = 0;
        rode = r->bike->odometer - r->path->off_ridden;
        if (rode < moved) {
            skipped += moved - rode;
        }
        r->info->off_track_gain = 0.0f;
        r->info->off_track_ridden = -1.0f;
    } else {
        if (r->info->off_track == 1) {
            rode = r->bike->odometer - r->info->off_track_ridden;
            if (rode < r->info->off_track_gain) {
                skipped += r->info->off_track_gain - rode;
            }
        }
        r->info->off_track = 0;
        r->info->off_track_ridden = -1.0f;
        r->info->off_track_gain = 0.0f;
    }
    r->info->skipped += skipped;
    if (r->info->skipped - skipped < g_race.finish_dist * 0.01f && g_race.has_finish != 0
        && r->info->skipped > g_race.finish_dist * 0.01f) {
        RR_racerEventAdd(&r->events, RACER_EVENT_SHORTCUT_SMALL, r->name, 0);
    }
    if (r->info->skipped - skipped < g_race.finish_dist * 0.025f && g_race.has_finish != 0
        && r->info->skipped > g_race.finish_dist * 0.025f) {
        RR_racerEventAdd(&r->events, RACER_EVENT_SHORTCUT_MEDIUM, r->name, 0);
    }
    if (r->info->skipped - skipped < g_race.finish_dist * 0.05f && g_race.has_finish != 0
        && r->info->skipped > g_race.finish_dist * 0.05f) {
        RR_racerEventAdd(&r->events, RACER_EVENT_SHORTCUT_LARGE, r->name, 0);
        if (g_state == GAME_STATE_LEVEL_RACE) {
            r->filter_controls = RR_racerControlsRollOut;
            ev = RR_eventAlloc();
            ev->time = g_state_time + 6.0f;
            ev->kind = EVENT_KIND_CALL_S32;
            ev->target = RR_stateSetNext;
            ev->arg.i = g_state_links[g_state].alt;
            g_time_events = RR_eventInsert(ev, g_time_events);
        }
    }
    g_race_order[r->info->order].dist = RR_racerInfoDist(r->info);
    return 1;
}

// Follows the track path: every 28 frames a racer off the path (path->off_since >= 0) tries to get
// back on; one on it tracks its segment, or drops off when that fails.
void RR_racerFollowPath(Racer *r) {
    Bike *bk = r->bike;
    Rider *rd = r->rider;
    PathPos *path = r->path;
    Vec2f out;
    s32 idx;
    s32 seg;

    RR_bikeSoundsUpdate(bk);
    RR_racerSmoothSpeedUpdate(r);
    if (0.0f <= path->off_since) {
        if (g_state_frames % 28 == r->id * 2) {
            seg = RR_racerFindNode(r);
            if (seg != -1) {
                idx = seg;
                RR_vec3ToVec2(&bk->level_side, &path->normal);
                if (RR_pathCross(r, (Vec2f *)&rd->body.pos, &idx, &path->offset, &path->t, &out, &path->normal)) {
                    if (RR_racerTrackUpdate(r)) {
                        path->seg = idx;
                        path->off_since = -1.0f;
                    }
                }
            }
        }
    } else {
        seg = path->seg;
        if (!RR_pathCross(r, (Vec2f *)&rd->body.pos, &seg, &path->offset, &path->t, &out, &path->normal) || !RR_racerTrackUpdate(r)) {
            RR_racerLeavePath(r);
        } else {
            path->seg = seg;
        }
    }
}

void RR_racerSoundsOnly(Racer *r) {
    RR_bikeSoundsUpdate(r->bike);
}

f32 RR_cpuEasyRadius(Racer *r) {
    Bike *bk = r->bike;
    f32 k = bk->gravity_scale * 0.95f + 0.05f;
    f32 m;
    f32 v;
    f32 b = bk->wheel[WHEEL_REAR].grip_friction;
    f32 a = bk->wheel[WHEEL_FRONT].grip_friction;

    m = (a <= b) ? a : b;
    v = g_class_top_speed[g_speed_class];
    return v * v / (m * k * g_physics.gravity);
}
