// Computer riders (0x80051150 - 0x800526D8): setting up a racer's driving state, its tables
// (g_racer_profiles / g_drive_styles / g_fight_styles / g_pace_styles entries by id), the control hook
// for the wait on the grid (RR_cpuWaitControls), picking the riders (RR_cpuPickRiders) and following the track
// path (RR_racerFollowPath).
#include "common.h"
#include "ai/gang.h"
#include "ai/cpu.h"
#include "ai/fight.h"
#include "ai/lane.h"
#include "ai/path.h"
#include "ai/racer.h"
#include "ai/route.h"
#include "ai/track_roads.h"
#include "audio/sound.h"
#include "core/state.h"
#include "core/util.h"
#include "core/vec.h"
#include "physics/attack.h"
#include "physics/bike.h"
#include "physics/body.h"
#include "race/event.h"
#include "race/race_event.h"
#include "race/race_frame.h"
#include "race/race_load.h"

#define GROUP_MAX 15        // RR_cpuPickRiders: room for the g_racer_profiles entries of one gang and type

// By Racer.id.
static CpuState s_cpu_states[MAX_RACERS];
PathPos g_racer_path_pos[MAX_RACERS];
RacerStatus g_racer_status[MAX_RACERS];
Obstacle *g_next_obstacle[MAX_RACERS];

void RR_racerFindStyles(Racer *racer);
f32 RR_cpuEasyRadius(Racer *racer);

// Gets a racer's place on the path and its record of fights ready; for every racer when the grid is set up.
// Path position to segment 0, offset 0, t 0, with the bike's own sideways axis as the road's normal; all bumped /
// attacked / hit / knocked out bits and counts to 0. Then RR_pathCross looks for the real segment and stores the
// sideways distance to the path as cpu->start_offset (path->offset itself stays 0 until the first update).
// UNUSED: start (never read; the bike's position is taken).
void RR_racerPathInit(Racer *racer, Vec3f *start) {
    Vec2f out;
    f32 t;
    PathPos *path = racer->path;
    Bike *bike = racer->bike;
    RacerStatus *status = racer->status;
    s32 i;

    path->off_since = -1.0f;
    path->off_ridden = 0.0f;
    path->seg = 0;
    path->offset = 0.0f;
    path->t = 0.0f;
    path->normal.x = bike->level_side.x;
    path->normal.y = bike->level_side.y;
    path->normal_ahead.x = bike->level_side.x;
    path->normal_ahead.y = bike->level_side.y;
    path->at_end = 0;
    status->node = racer->info->node;
    status->bumped = 0;
    status->attacked = 0;
    status->hit = 0;
    status->knocked_out = 0;
    status->ever_bumped = 0;
    status->ever_attacked = 0;
    status->ever_hit = 0;
    for (i = 0; i < MAX_RACERS; i++) {
        status->knockouts[i] = 0;
    }
    status->gang_attacked = 0;
    status->gang_hit = 0;
    status->gang_knocked_out = 0;
    status->gang_ever_attacked = 0;
    status->gang_ever_hit = 0;
    for (i = 0; i < GANG_COUNT; i++) {
        status->gang_knockouts[i] = 0;
    }
    RR_pathCross(racer, (Vec2f *)&bike->body.pos, &path->seg, &racer->cpu->start_offset, &t, &out, &path->normal);
    RR_bikeSoundsReset(racer->bike);
}

// Forgets where a racer was on the path, for one put back on the road and for a cop put in its place.
// Clears the off-path timer, offset and t, takes the bike's sideways axis as the road's normal again, and clears what
// was done to it lately. The segment, the "ever" bits and the knockout counts of the whole race stay.
void RR_racerPathReset(Racer *racer) {
    PathPos *path = racer->path;
    Bike *bike = racer->bike;
    RacerStatus *status = racer->status;

    path->off_since = -1.0f;
    path->offset = 0.0f;
    path->t = 0.0f;
    path->normal.x = bike->level_side.x;
    path->normal.y = bike->level_side.y;
    path->normal_ahead.x = bike->level_side.x;
    path->normal_ahead.y = bike->level_side.y;
    status->bumped = 0;
    status->attacked = 0;
    status->hit = 0;
    status->knocked_out = 0;
    status->gang_attacked = 0;
    status->gang_hit = 0;
    status->gang_knocked_out = 0;
}

// Makes a computer rider ready for a race, when the grid is set up.
// Path and fight record (RR_racerPathInit), targets and tyres (RR_cpuReset), a random offset to cruise at that is
// renewed after 15 to 25 s, stiffness and top speed from its style and the speed class, the radius it needn't slow
// down for (with 10 % to spare), and the first racer as lead player if that is a person. start is only passed on, to
// be ignored there.
void RR_cpuInit(Racer *racer, Vec3f *start) {
    DriveStyle *drive = racer->drive_style;
    CpuState *cpu = racer->cpu;

    g_next_obstacle[racer->id] = g_obstacles;
    g_cpu_attacks[CPU_ATTACK_SPECIAL].buttons = g_buttons_special;
    RR_racerPathInit(racer, start);
    RR_cpuReset(racer);
    cpu->cruise_offset = RR_cpuRandOffset(racer);
    cpu->cruise_time = g_clock + 15.0f + RR_randF(10.0f);
    cpu->steer_stiffness = drive->steer_stiffness;
    cpu->top_speed = g_class_top_speed[g_speed_class];
    cpu->easy_radius = RR_cpuEasyRadius(racer) * 1.1f;
    cpu->lead_player = NULL;
    cpu->unused_time = g_clock + 5.0f + racer->id * 0.065f;
    cpu->slip_time = 0;
    cpu->held_buttons = 0;
    cpu->flip_buttons = 0;
    if (g_racers[0].is_cpu == 0) {
        cpu->lead_player = &g_racers[0];
    }
    racer->path->at_end = 0;
    RR_racerSmoothSpeedReset(racer);
    RR_racerSmoothAccelReset(racer);
    RR_bikeSoundsReset(racer->bike);
}

// Forgets a computer rider's targets and plans, and gives its tyres their grip: at the start and when it is put back
// on the road.
// No targets, no attack planned, all decisions about others due at once; the next taunt comes after 0.3 to 1.3 times
// the style's taunt_delay (seconds). Tyre friction = the tyre kind's value * (1 + the style's bonus); bike->grip, the
// grip it counts on in bends, is the weaker tyre's times the style's corner_grip.
// The odd order of the lines around taunt_time is the one that matches.
void RR_cpuReset(Racer *racer) {
    CpuState *cpu = racer->cpu;
    Bike *bike = racer->bike;
    DriveStyle *drive = racer->drive_style;
    RacerStatus *status = racer->status;
    f32 *grip_friction;
    f32 *slide_friction;
    PhysTune *tune;
    f32 rand_delay;
    f32 taunt_time;
    s32 i;

    cpu->steer_stiffness = drive->steer_stiffness;
    cpu->main_target = 0;
    cpu->near_target = 0;
    cpu->next_attack = 0;
    for (i = 0; i < MAX_RACERS; i++) {
        cpu->decide_time[i] = 0;
        cpu->wants_hit[i] = 0;
    }
    cpu->target_time = 0.0f;
    cpu->unused_time_2 = cpu->unused_time_3 = cpu->target_time;
    cpu->win_taunt_time = -1.0f;
    cpu->taunt_time = g_clock + racer->fight_style->taunt_delay * 0.3f;
    rand_delay = RR_randF(racer->fight_style->taunt_delay);
    tune = &g_physics;
    taunt_time = cpu->taunt_time + rand_delay;
    cpu->attack_time = g_clock;
    grip_friction = tune->grip_friction;
    cpu->taunt_time = taunt_time;
    slide_friction = tune->slide_friction;
    status->bumped = 0;
    status->attacked = 0;
    status->hit = 0;
    status->knocked_out = 0;
    status->gang_attacked = 0;
    status->gang_hit = 0;
    status->gang_knocked_out = 0;
    bike->wheel[WHEEL_FRONT].grip_friction =
        (drive->grip_bonus + 1.0f) * grip_friction[bike->wheel[WHEEL_FRONT].tire_kind];
    bike->wheel[WHEEL_FRONT].slide_friction =
        (drive->slide_bonus + 1.0f) * slide_friction[bike->wheel[WHEEL_FRONT].tire_kind];
    bike->wheel[WHEEL_REAR].grip_friction =
        (drive->grip_bonus + 1.0f) * grip_friction[bike->wheel[WHEEL_REAR].tire_kind];
    bike->wheel[WHEEL_REAR].slide_friction =
        (drive->slide_bonus + 1.0f) * slide_friction[bike->wheel[WHEEL_REAR].tire_kind];
    bike->grip = drive->corner_grip
        * RR_minF(bike->wheel[WHEEL_FRONT].grip_friction, bike->wheel[WHEEL_REAR].grip_friction);
}

// Control hook of a computer rider waiting on the grid: it stands on the brake and, in level 1, revs along with the
// player.
// Leaves only the C buttons in changed and held and adds the brake (R); no turning and no leaning. Level 1 riders set
// their throttle (an rpm) to a player's, between 1000 and the bike's maximum; the others keep the throttle they had.
// See ORIGINAL BUG below.
void RR_cpuWaitControls(Racer *racer, u16 *changed, u16 *held, f32 *throttle, f32 *turn, Vec3f *steer) {
    u32 i;
    f32 player_rpm;

    *changed &= CONTROLLER_BUTTONS_C;
    *held = (*held & CONTROLLER_BUTTONS_C) | CONTROLLER_BUTTON_R;
    if (racer->profile->type == PROFILE_TYPE_LEVEL_1) {
        player_rpm = -1000.0f;
        for (i = 0; i < g_racer_count; i++) {
            // ORIGINAL BUG: compares rpm but takes desired_rpm. With one player no harm; with several the one who revs
            // highest isn't always the one that is copied. The same value was probably meant in both places.
            if (g_racers[i].is_cpu == 0 && player_rpm < g_racers[i].bike->rpm) {
                player_rpm = g_racers[i].bike->desired_rpm;
            }
        }
        if (-1000.0f < player_rpm) {
            *throttle = RR_clampF(player_rpm, 1000.0f, racer->bike->params.max_rpm);
        }
    }
    *turn = 0.0f;
    RR_vec3Zero(steer);
}

// Casts the computer riders: gives every racer slot not held by a player a g_racer_profiles entry of type setup->type,
// when the grid is set up.
// setup->count says how many racers each group (gang) gets, in the order of g_gang_order for the first player's gang.
// Each player takes one place in his own group (or, when that's full, in one of two others). The groups then take
// turns to give a rider. Cops are picked at random; elsewhere a skill from 0.01 to 0.99 picks the entry, a higher one
// nearer the start of the group's list: first_skill for the first first_count riders, then falling from skill_max
// towards skill_min. Each choice is moved by one now and then, and an entry used again takes its other name.
// Sets profile, styles, bike, skin, gang and name of each racer. See ORIGINAL BUG below.
void RR_cpuPickRiders(RaceSetup *setup, f32 skill_min, f32 skill_max, f32 first_skill, s32 first_count) {
    f32 skill[MAX_RACERS];
    s32 count[GANG_COUNT];                              // how many candidates there are
    s32 left[GANG_COUNT];                               // places still to be given away
    RacerProfile *candidates[GANG_COUNT][GROUP_MAX];
    s8 used[GANG_COUNT][GROUP_MAX];                     // how often each was picked
    s32 skill_idx;
    s32 total = 0;
    s32 cop_count = 0;
    s32 group = GANG_RUMBLERS;
    s32 i;
    s32 j;
    s32 pick;
    s32 second_group;
    s32 third_group;
    f32 step;
    f32 roll;

    for (i = 0; i < GANG_COUNT; i++) {
        left[i] = 0;
        count[i] = 0;
        for (j = 0; j < GROUP_MAX; j++) {
            candidates[i][j] = NULL;
            used[i][j] = 0;
        }
    }
    // the places of each group
    for (i = 0; i < 8; i++) {
        s32 gang = g_gang_order[g_racers[0].gang][i];

        left[gang] = setup->count[i];
        total += setup->count[i];
        if (gang == GANG_COPS) {
            cop_count += setup->count[i];
        }
    }
    // the players take theirs; group ends up as the one the first computer rider comes from
    for (i = 0; i < MAX_RACERS; i++) {
        if (g_racers[i].active != 0 && g_racers[i].is_cpu == 0) {
            total--;
            if (left[g_racers[i].gang] > 0) {
                left[g_racers[i].gang]--;
            } else {
                if (g_racers[i].gang == GANG_THRASHERS) {
                    second_group = GANG_THRASHERS_2;
                    third_group = GANG_SOLO_THRASHER_BIKE;
                    group = GANG_RUMBLERS;
                } else if (g_racers[i].gang == GANG_THRASHERS_2) {
                    second_group = GANG_THRASHERS;
                    third_group = GANG_SOLO_THRASHER_BIKE;
                    group = GANG_RUMBLERS_2;
                } else if (g_racers[i].gang == GANG_RUMBLERS) {
                    second_group = GANG_RUMBLERS_2;
                    third_group = GANG_SOLO_RUMBLER_BIKE;
                    group = GANG_THRASHERS;
                } else if (g_racers[i].gang == GANG_RUMBLERS_2) {
                    second_group = GANG_RUMBLERS;
                    third_group = GANG_SOLO_RUMBLER_BIKE;
                    group = GANG_THRASHERS_2;
                } else if (g_racers[i].gang == GANG_SOLO_THRASHER_BIKE) {
                    second_group = GANG_THRASHERS;
                    third_group = GANG_THRASHERS_2;
                    group = GANG_RUMBLERS;
                } else if (g_racers[i].gang == GANG_SOLO_RUMBLER_BIKE) {
                    second_group = GANG_RUMBLERS;
                    third_group = GANG_RUMBLERS_2;
                    group = GANG_THRASHERS;
                } else if (RR_rand01() < 0.5f) {
                    second_group = GANG_THRASHERS;
                    third_group = GANG_THRASHERS_2;
                    group = GANG_RUMBLERS;
                } else {
                    second_group = GANG_RUMBLERS;
                    third_group = GANG_RUMBLERS_2;
                    group = GANG_THRASHERS;
                }
                if (left[second_group] > 0) {
                    left[second_group]--;
                } else if (left[third_group] > 0) {
                    left[third_group]--;
                }
            }
        }
    }
    // the riders of this kind of race, by group
    for (i = 0; g_racer_profiles[i].type != PROFILE_TYPE_END; i++) {
        if (g_racer_profiles[i].type == setup->type) {
            candidates[g_racer_profiles[i].gang][count[g_racer_profiles[i].gang]] = &g_racer_profiles[i];
            count[g_racer_profiles[i].gang]++;
        }
    }
    // a skill for each computer rider but the cops
    skill_min = RR_clampF(skill_min, 0.01f, 0.99f);
    skill_max = RR_clampF(skill_max, 0.01f, 0.99f);
    first_skill = RR_clampF(first_skill, 0.01f, 0.99f);
    for (i = 0; i < total - cop_count && i < first_count; i++) {
        skill[i] = first_skill;
    }
    step = (skill_max - skill_min) / (total - first_count);
    skill_max -= step;
    for (i = first_count; i < total - cop_count; i++) {
        skill[i] = skill_max;
        skill_max -= step;
    }
    // one rider from each group in turn: i counts them, j is the racer
    skill_idx = 0;
    j = 0;
    i = 0;
    while (i < total) {
        while (g_racers[j].active != 0 && g_racers[j].is_cpu == 0) {
            j++;
        }
        // ORIGINAL BUG (likely): after a rider of the last group (GANG_NONE) group is GANG_COUNT here, and left[] is
        // read one past its end before group is set back. No effect: no race gives that group riders. The wrap was
        // probably meant to come first.
        while (left[group] <= 0) {
            group++;
            group = (group >= 0 && group < GANG_COUNT) ? group : GANG_THRASHERS;
        }
        if (group == GANG_COPS) {
            pick = RR_randI(count[GANG_COPS] * 100) / 100;
            if (used[group][pick] > 0) {
                pick = RR_wrapI(pick + 1, 0, count[GANG_COPS] - 1);
            }
        } else {
            pick = (1.0f - skill[skill_idx]) * count[group];
            skill_idx++;
            if (pick != 0) {
                roll = RR_rand01();
                if (roll < 0.25f && used[group][pick - 1] < 2) {
                    pick--;
                } else if (0.75f < roll) {
                    pick++;
                }
                if (count[group] >= 2) {
                    pick = RR_clampI(pick, 1, count[group] - 1);
                } else {
                    pick = 0;
                }
            }
        }
        pick = RR_clampI(pick, 0, count[group] - 1);
        g_racers[j].profile = candidates[group][pick];
        RR_racerFindStyles(&g_racers[j]);
        g_racers[j].bike_kind = g_racers[j].profile->bike_kind;
        g_racers[j].skin = g_racers[j].profile->skin;
        g_racers[j].gang = g_racers[j].profile->gang;
        RR_strCopyN(g_racers[j].name, g_racers[j].profile->name[used[group][pick] % 2], 12);
        used[group][pick]++;
        left[group]--;
        i++;
        j++;
        group++;
    }
}

// Looks up the racer's driving, fighting and pace style by the ids in its g_racer_profiles entry, and its s_cpu_states
// slot by its own id. Searches each table from the start and doesn't stop until the id is found: a wrong id would run
// on past the end.
void RR_racerFindStyles(Racer *racer) {
    s32 i;

    for (i = 0;; i++) {
        if (g_drive_styles[i].id == racer->profile->drive_id) {
            racer->drive_style = &g_drive_styles[i];
            break;
        }
    }
    for (i = 0;; i++) {
        if (g_fight_styles[i].id == racer->profile->fight_id) {
            racer->fight_style = &g_fight_styles[i];
            break;
        }
    }
    for (i = 0;; i++) {
        if (g_pace_styles[i].id == racer->profile->pace_id) {
            racer->pace_style = &g_pace_styles[i];
            break;
        }
    }
    racer->cpu = &s_cpu_states[racer->id];
}

// Gives a player the profile and styles that go with his slot, for the values that the game reads for every racer.
// Takes the racer->id'th g_racer_profiles entry of this type (the table starts again at its end), then does the same
// lookups as RR_racerFindStyles. Never returns if there is no entry of the type.
void RR_racerPickProfile(Racer *racer, s32 type) {
    s32 i;
    s32 matches;
    RacerProfile *profile;
    RacerProfile *entry;

    matches = 0;
    racer->profile = NULL;
    for (i = 0;; i++) {
        entry = &g_racer_profiles[i];
        if (entry->type == PROFILE_TYPE_END) {
            i = 0;
        }
        profile = &g_racer_profiles[i];
        if (profile->type == type) {
            if (matches == racer->id) {
                racer->profile = profile;
                break;
            }
            matches++;
        }
    }
    for (i = 0;; i++) {
        if (g_drive_styles[i].id == racer->profile->drive_id) {
            racer->drive_style = &g_drive_styles[i];
            break;
        }
    }
    for (i = 0;; i++) {
        if (g_fight_styles[i].id == racer->profile->fight_id) {
            racer->fight_style = &g_fight_styles[i];
            break;
        }
    }
    for (i = 0;; i++) {
        if (g_pace_styles[i].id == racer->profile->pace_id) {
            racer->pace_style = &g_pace_styles[i];
            break;
        }
    }
    racer->cpu = &s_cpu_states[racer->id];
}

// Keeps the racer's place along the track (RacerStatus, info) up to date; every step while it is on the path.
// Finds where it crosses the nodes' curve, moves its RacerInfo there and updates its distance in g_race_order. More
// than 8 past the outer edge of the shoulder (and 16 from the middle) it is off the track. When it comes back from
// there, or finds the path again, distance gained along the track beyond what it rode counts as skipped. Skipped
// distance passing 1 %, 2.5 % and 5 % of the race reports a shortcut; in a race of the Big Game the last one also
// takes the controls over (RR_racerControlsRollOut) and leaves for the state's alt 6 seconds later.
// Returns 0 if the racer can't be placed on the track, else 1; does nothing for one that isn't racing.
s32 RR_racerTrackUpdate(Racer *racer) {
    Vec2f out;
    Vec2f dir;
    f32 dist;
    f32 t;
    RacerStatus *status = racer->status;
    s32 was_off_path = 0;
    f32 skipped = 0.0f;
    f32 moved;
    f32 left;
    f32 right;
    f32 past_left;
    f32 past_right;
    f32 rode;
    Event *event;

    // where it is, and how far it moved
    RR_vec2Copy(&racer->path->normal, &dir);
    if (racer->info->racing == 0 && racer->info->is_cop == 0) {
        return 1;
    }
    if (0.0f <= racer->path->off_since) {
        was_off_path = 1;
    }
    if (!RR_pathNodesCross((Vec2f *)&racer->rider->body.pos, &status->node, &dist, &t, &out, &dir)) {
        return 0;
    }
    status->offset = dist;
    moved = RR_racerInfoAdvance(g_path_nodes, racer->info, status->node, t);
    right = PATH_WIDTH(g_path_nodes[status->node].right_width)
        + PATH_INNER_BAND(g_path_nodes[status->node].right_shoulder)
        + PATH_OUTER_BAND(g_path_nodes[status->node].right_shoulder);
    left = PATH_WIDTH(g_path_nodes[status->node].left_width)
        + PATH_INNER_BAND(g_path_nodes[status->node].left_shoulder)
        + PATH_OUTER_BAND(g_path_nodes[status->node].left_shoulder);
    past_left = -status->offset - left;
    past_right = status->offset - right;
    // off the track or back on it: how much it skipped
    if ((past_left > 8.0f && status->offset < -16.0f) || (past_right > 8.0f && status->offset > 16.0f)) {
        if (racer->info->off_track == 0) {
            racer->info->off_track_ridden = racer->bike->odometer;
            racer->info->off_track_gain = 0.0f;
        }
        racer->info->off_track = 1;
        racer->info->off_track_gain += moved;
    } else if (was_off_path) {
        racer->info->off_track = 0;
        rode = racer->bike->odometer - racer->path->off_ridden;
        if (rode < moved) {
            skipped += moved - rode;
        }
        racer->info->off_track_gain = 0.0f;
        racer->info->off_track_ridden = -1.0f;
    } else {
        if (racer->info->off_track == 1) {
            rode = racer->bike->odometer - racer->info->off_track_ridden;
            if (rode < racer->info->off_track_gain) {
                skipped += racer->info->off_track_gain - rode;
            }
        }
        racer->info->off_track = 0;
        racer->info->off_track_ridden = -1.0f;
        racer->info->off_track_gain = 0.0f;
    }
    // shortcuts
    racer->info->skipped += skipped;
    if (racer->info->skipped - skipped < g_race.finish_dist * 0.01f && g_race.has_finish != 0
        && racer->info->skipped > g_race.finish_dist * 0.01f) {
        RR_racerEventAdd(&racer->events, RACER_EVENT_SHORTCUT_SMALL, racer->name, 0);
    }
    if (racer->info->skipped - skipped < g_race.finish_dist * 0.025f && g_race.has_finish != 0
        && racer->info->skipped > g_race.finish_dist * 0.025f) {
        RR_racerEventAdd(&racer->events, RACER_EVENT_SHORTCUT_MEDIUM, racer->name, 0);
    }
    if (racer->info->skipped - skipped < g_race.finish_dist * 0.05f && g_race.has_finish != 0
        && racer->info->skipped > g_race.finish_dist * 0.05f) {
        RR_racerEventAdd(&racer->events, RACER_EVENT_SHORTCUT_LARGE, racer->name, 0);
        if (g_state == GAME_STATE_LEVEL_RACE) {
            racer->filter_controls = RR_racerControlsRollOut;
            event = RR_eventAlloc();
            event->time = g_state_time + 6.0f;
            event->kind = EVENT_KIND_CALL_S32;
            event->target = RR_stateSetNext;
            event->arg.i = g_state_links[g_state].alt;
            g_time_events = RR_eventInsert(event, g_time_events);
        }
    }
    g_race_order[racer->info->order].dist = RR_racerInfoDist(racer->info);
    return 1;
}

// Racer.update of a player in the race: engine sounds, smoothed speed, and his place on the path.
// On the path it looks for the crossing near the current segment and updates the track position; when either fails he
// has left the path (RR_racerLeavePath). Off the path (path->off_since >= 0) it searches all nodes again, but only
// once every 28 frames, in a frame of its own for each racer.
void RR_racerFollowPath(Racer *racer) {
    Bike *bike = racer->bike;
    Rider *rider = racer->rider;
    PathPos *path = racer->path;
    Vec2f out;
    s32 new_seg;
    s32 seg;

    RR_bikeSoundsUpdate(bike);
    RR_racerSmoothSpeedUpdate(racer);
    if (0.0f <= path->off_since) {
        if (g_state_frames % 28 == racer->id * 2) {
            seg = RR_racerFindNode(racer);
            if (seg != -1) {
                new_seg = seg;
                RR_vec3ToVec2(&bike->level_side, &path->normal);
                if (RR_pathCross(racer, (Vec2f *)&rider->body.pos, &new_seg, &path->offset, &path->t, &out,
                                 &path->normal)) {
                    if (RR_racerTrackUpdate(racer)) {
                        path->seg = new_seg;
                        path->off_since = -1.0f;
                    }
                }
            }
        }
    } else {
        seg = path->seg;
        if (!RR_pathCross(racer, (Vec2f *)&rider->body.pos, &seg, &path->offset, &path->t, &out, &path->normal)
            || !RR_racerTrackUpdate(racer)) {
            RR_racerLeavePath(racer);
        } else {
            path->seg = seg;
        }
    }
}

// Racer.update of a player after the finish: only his bike's sounds go on.
void RR_racerSoundsOnly(Racer *racer) {
    RR_bikeSoundsUpdate(racer->bike);
}

// The radius of the tightest bend a bike can take at the class's top speed without sliding: v^2 / (grip * gravity),
// with the weaker tyre's grip. The rubber band's gravity_scale counts for 95 %.
f32 RR_cpuEasyRadius(Racer *racer) {
    Bike *bike = racer->bike;
    f32 gravity_scale = bike->gravity_scale * 0.95f + 0.05f;
    f32 grip;
    f32 top_speed;
    f32 rear_grip = bike->wheel[WHEEL_REAR].grip_friction;
    f32 front_grip = bike->wheel[WHEEL_FRONT].grip_friction;

    grip = (front_grip <= rear_grip) ? front_grip : rear_grip;
    top_speed = g_class_top_speed[g_speed_class];
    return top_speed * top_speed / (grip * gravity_scale * g_physics.gravity);
}
