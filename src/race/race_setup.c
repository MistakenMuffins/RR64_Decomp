// The race (0x8006B740 - 0x800721D0). First its setup: takes the racers and puts them on the grid,
// decides how many cops, vehicles, pedestrians and things to pick up there will be, and puts those on
// the road ahead of the leader as the race goes on. Then the state hooks: the race's frame, the
// screens after it, the statistics, the attract mode.
#include "common.h"
#include "ultra.h"
#include "ai/gang.h"
#include "ai/cpu.h"
#include "ai/path.h"
#include "ai/racer.h"
#include "ai/route.h"
#include "audio/sfx.h"
#include "core/atan.h"
#include "core/bezier2.h"
#include "core/game.h"
#include "core/game_thread.h"
#include "core/mem_layout.h"
#include "core/pad.h"
#include "core/quat.h"
#include "core/state.h"
#include "core/state_hooks.h"
#include "core/util.h"
#include "core/vec.h"
#include "gfx/camera.h"
#include "gfx/inst.h"
#include "gfx/video.h"
#include "menu/cheat.h"
#include "menu/menu.h"
#include "menu/player.h"
#include "menu/text.h"
#include "physics/bike.h"
#include "physics/rider.h"
#include "race/event.h"
#include "race/pause.h"
#include "race/race_end.h"
#include "race/race_event.h"
#include "race/race_frame.h"
#include "race/race_load.h"
#include "race/race_over.h"
#include "race/race_setup.h"
#include "race/race_tables.h"
#include "world/link.h"
#include "world/obj.h"
#include "world/pool.h"
#include "world/road.h"
#include "world/spawn.h"

#define STAT_LINES 20               // most lines the statistics can have

static s32 s_unused_800A65F0 = 0;           // UNUSED: never read
f32 g_last_finish_time = -1.0f;
f32 g_opponent_skill = 0.5f;
static f32 s_police_car_share = 0.0f;       // share of police cars among the vehicles
s32 g_countdown = -1;
// Events whose time is a distance along the track:
static Event *s_front_events = NULL;        // of the first racer that is no cop (RacerInfo.is_cop)
static Event *s_leader_events = NULL;       // and of the leader (RaceState.leader)
static char *s_countdown_words[5] = {"3", "2", "1", "Go!", "Oops."};    // UNUSED: never read
s32 g_level_weapon[8][2] = {
    // RIDER_KIND_SPORT, RIDER_KIND_CRUISER
    {WEAPON_LEAD_PIPE, WEAPON_SPIKED_CLUB},
    {WEAPON_BATON, WEAPON_BASEBALL_BAT},
    {WEAPON_CATTLE_PROD, WEAPON_POOL_CUE},
    {WEAPON_MACE_SPRAY, WEAPON_TAZER},
    {WEAPON_PIPE_WRENCH, WEAPON_HAMMER},
    {WEAPON_MACE_SPRAY, WEAPON_CATTLE_PROD},
    {WEAPON_HAMMER, WEAPON_HAMMER},
    {WEAPON_BATON, WEAPON_BATON},
};
static s32 s_traffic_spawned = 0;           // vehicles set up so far
static s32 s_unused_800A6664 = 0;           // UNUSED: never read
static s32 s_props_spawned = 0;             // and pedestrians
f32 g_stat_text_scale = 1.0f;
static f32 s_stat_line_time = 1.5f;
static char s_stat_end_one[] = ".";
static char s_stat_end_many[] = "s!";

// UNUSED: only written, never read; place at the finish, by racer
static char s_finish_place_text[MAX_RACERS][40];
static char s_finish_time_text[MAX_RACERS][40];     // time at the finish, by racer
static u8 s_unused_800D8210[0x260];         // UNUSED: never read
static u8 s_stat_line_shown[STAT_LINES];    // lines of the statistics that have been shown
static RepeatEvent s_pickup_spawns;
static RepeatEvent s_pedestrian_spawns;
static RepeatEvent s_cop_spawns;
static RepeatEvent s_traffic_spawns;


#define PLACE_NAME_LAST 13          // "Last" in g_place_names
#define LEVEL_TRACKS 38             // tracks 0 - 37 are those of the levels' races
#define CIRCUIT_GAP 0.23f           // part of a round (RR_raceTick)
#define COUNTDOWN_STEP 0.85f        // seconds
#define TRAFFIC_LANE_OFFSET 2.75f   // from the middle of the road to the middle of a lane

// Puts a racer (a cop) at the edge of the road at a distance along the track, turned 10 degrees off its direction.
// Returns 0 if the path node there won't do (its type and flags; see RR_roadSpotFind).
// Resets the rider and his standing, moves the standing to the distance, takes the point, direction and side of the
// road's curve there, and steps to the right by a part of the road's width. Then bike and rider go there and the path
// following starts anew. On a 0 rider and standing have been reset already.
s32 RR_racerPlaceRoadside(Racer *racer, f32 dist) {
    Vec2f pos;
    Vec2f tangent;
    Vec2f normal;
    Vec2f crossing;
    s32 node;
    f32 t;
    Rider *rider = racer->rider;
    PathPos *path = racer->path;
    Bike *bike = racer->bike;
    RacerStatus *status = racer->status;
    RacerInfo *info = racer->info;
    PathNode *from;
    PathNode *to;
    PathNode *control;
    f32 offset;

    RR_riderReset(rider);
    RR_racerInfoReset(info);
    RR_racerInfoPlaceAt(dist, g_path_nodes, info, &node, &t);
    RR_racerInfoAdvance(g_path_nodes, info, node, t);
    g_race_order[info->order].dist = RR_racerInfoDist(info);
    if (g_path_nodes[node + 2].type != PATH_NODE_POINT && g_path_nodes[node].type != PATH_NODE_POINT) {
        return 0;
    }
    if (g_path_nodes[node + 1].flags & PATH_NODE_FLAG_NO_PLACING) {
        return 0;
    }
    from = &g_path_nodes[node];
    to = &g_path_nodes[node + 2];
    control = &g_path_nodes[node + 1];
    RR_bezier2Point(&from->pos, &to->pos, &control->pos, &pos, t);
    RR_bezier2Tangent(&from->pos, &to->pos, &control->pos, &tangent, t);
    RR_bezier2Normal(&from->pos, &to->pos, &control->pos, &normal, t);
    offset = g_path_nodes[node].right_width * 0.15f + 0.5f;
    pos.x -= offset * normal.x;
    pos.y -= offset * normal.y;
    RR_bikeReset(bike);
    // 10 degrees off the road's direction
    RR_bikePlace(bike, &pos, RR_angleWrap(RR_angleWrap(RR_atan2Fast(tangent.y, tangent.x)) + 0.17453292f), 0.0f);
    RR_bikeRiderGetOn(bike, rider);
    if (racer->is_cpu) {
        RR_cpuReset(racer);
    }
    RR_racerPathReset(racer);
    status->node = info->node;
    path->seg = RR_pathSegOfNode(racer, info->node);
    RR_pathCross(racer, (Vec2f *)&bike->body.pos, &path->seg, &path->offset, &path->t, &crossing, &path->normal);
    return 1;
}

// Finds the place at a distance along the track: node and t get the path node and how far along its curve. Returns 1
// if it is on an ordinary road, 0 if things mustn't be put there (between two nodes that aren't PATH_NODE_POINT, or
// flagged PATH_NODE_FLAG_NO_PLACING).
s32 RR_roadSpotFind(f32 dist, s32 *node, f32 *t) {
    RacerInfo info;

    RR_racerInfoReset(&info);
    RR_racerInfoPlaceAt(dist, g_path_nodes, &info, node, t);
    if (g_path_nodes[*node + 2].type != PATH_NODE_POINT && g_path_nodes[*node].type != PATH_NODE_POINT) {
        return 0;
    }
    if (g_path_nodes[*node + 1].flags & PATH_NODE_FLAG_NO_PLACING) {
        return 0;
    }
    return 1;
}

// Puts a vehicle on the road at a path node and t. Notes its place on the path and files it at the end of
// g_traffic_order; see ORIGINAL BUG below. Half of the vehicles come towards the racers (police cars never do); each
// is put in the lane that goes its way, 2.75 units from the middle.
void RR_trafficPlace(Traffic *car, s32 node, f32 t) {
    RacerInfo info;
    Vec2f pos;
    Vec2f tangent;
    Vec2f normal;
    PathNode *from;
    PathNode *to;
    PathNode *control;

    RR_racerInfoReset(&info);
    RR_racerInfoAdvance(g_path_nodes, &info, node, t);
    from = &g_path_nodes[node];
    to = &g_path_nodes[node + 2];
    control = &g_path_nodes[node + 1];
    RR_bezier2Point(&from->pos, &to->pos, &control->pos, &pos, t);
    RR_bezier2Tangent(&from->pos, &to->pos, &control->pos, &tangent, t);
    RR_bezier2Normal(&from->pos, &to->pos, &control->pos, &normal, t);
    car->node = info.node;
    car->t = info.t;
    car->node_length = info.node_length;
    car->node_dist = info.node_dist;
    car->dist = info.node_dist + info.t * info.node_length;
    g_traffic_order[g_traffic_count] = car;
    car->index = g_traffic_count++;
    // ORIGINAL BUG: counts every vehicle as a police car. Hardly any effect: RR_trafficSort counts them anew each
    // frame, so only when several vehicles come in the same frame a police car among them may be left out as one too
    // many. Meant: only for TRAFFIC_KIND_POLICE_CAR.
    g_police_car_count++;
    car->dir = 1.0f;
    if (car->kind != TRAFFIC_KIND_POLICE_CAR && RR_randI(100) < 50) {
        car->dir = -1.0f;
        tangent.x = -tangent.x;
        tangent.y = -tangent.y;
    }
    pos.x -= normal.x * TRAFFIC_LANE_OFFSET * car->dir;
    pos.y -= normal.y * TRAFFIC_LANE_OFFSET * car->dir;
    RR_trafficPlaceAt(car, &pos, &tangent);
}

// Puts a pedestrian beside the road at a distance along the track: 40 in 100 right, 40 left, 20 in the middle. The
// place is the point on the path's curve, moved sideways by a part of the road's width and up to 0.5 of its shoulder.
// Notes the road's direction and this place as his home, turns him along the road and has him start by walking.
void RR_propPlace(Prop *prop, f32 dist) {
    RacerInfo info;
    Vec2f pos;
    Vec2f tangent;
    Vec2f normal;
    s32 node;
    f32 t;
    PathNode *from;
    PathNode *to;
    PathNode *control;
    s32 roll;
    f32 offset;
    f32 yaw;

    RR_racerInfoReset(&info);
    RR_racerInfoPlaceAt(dist, g_path_nodes, &info, &node, &t);
    from = &g_path_nodes[node];
    to = &g_path_nodes[node + 2];
    control = &g_path_nodes[node + 1];
    RR_bezier2Point(&from->pos, &to->pos, &control->pos, &pos, t);
    RR_bezier2Tangent(&from->pos, &to->pos, &control->pos, &tangent, t);
    RR_bezier2Normal(&from->pos, &to->pos, &control->pos, &normal, t);
    // From here on dist is the side of the road: 1 right, -1 left.
    roll = RR_randI(100);
    if (roll < 40) {
        offset = g_path_nodes[node + 1].right_width * 0.15f +
            RR_minF(0.5f, (g_path_nodes[node + 1].right_shoulder & PATH_SHOULDER_INNER_MASK) * 0.3f * 0.5f);
        dist = 1.0f;
        prop->start_state = PROP_STATE_WALKING;
    } else if (roll < 80) {
        offset = g_path_nodes[node + 1].left_width * 0.15f +
            RR_minF(0.5f, (g_path_nodes[node + 1].left_shoulder & PATH_SHOULDER_INNER_MASK) * 0.3f * 0.5f);
        dist = -1.0f;
        prop->start_state = PROP_STATE_WALKING;
    } else {
        dist = 1.0f;
        offset = 0.0f;
        prop->start_state = PROP_STATE_WALKING;
    }
    pos.x -= dist * offset * normal.x;
    pos.y -= dist * offset * normal.y;
    yaw = RR_angleWrap(RR_atan2Fast(tangent.y, tangent.x));
    RR_vec3SetXy(&tangent, (Vec2f *)&prop->road_dir);
    prop->road_dir.z = 0.0f;
    RR_vec3SetXy(&pos, (Vec2f *)&prop->home_pos);
    prop->home_pos.z = 0.0f;
    RR_vec3Copy(&prop->home_pos, &prop->body.pos);
    prop->body.euler.z = yaw;
}

// Brings a cop into the race at a distance along the track: the first who isn't out on the road, or has been off the
// bike for more than 5 seconds. He stands at the roadside with his engine off until the first racer has passed him
// (RR_racerControlsWaitForLeader). If the place won't do, no cop comes this time. Called by s_cop_spawns.
void RR_copSpawn(f32 dist) {
    s32 i;

    for (i = 0; i < g_racer_count; i++) {
        if (g_racers[i].gang == GANG_COPS &&
            (!g_racers[i].active || (g_racers[i].bike->tumbling && g_racers[i].bike->crash_timer > 5.0f))) {
            if (RR_racerPlaceRoadside(&g_racers[i], dist)) {
                g_racers[i].filter_controls = RR_racerControlsWaitForLeader;
                g_racers[i].bike->engine_off = 1;
                g_racers[i].active = 1;
            }
            return;
        }
    }
}

// Puts a vehicle on the road at a distance along the track, if there's room for one more, the finish isn't within 100
// units and the place will do. By chance (s_police_car_share) it is a police car, but only while there are fewer than
// 3; else none comes. Takes a vehicle from the pool, sets it up and places it. Called by s_traffic_spawns.
void RR_trafficSpawn(f32 dist) {
    s32 node;
    f32 t;
    Traffic *car;
    s32 police;

    if (dist > g_race.path_length - 100.0f || g_traffic_count == TRAFFIC_MAX) {
        return;
    }
    if (RR_roadSpotFind(dist, &node, &t)) {
        police = 0;
        if (RR_rand01() < s_police_car_share) {
            police = 1;
        }
        if (!police || g_police_car_count < 3) {
            car = RR_trafficAlloc();
            if (car != NULL) {
                if (police) {
                    RR_trafficInit(car, s_traffic_spawned++, TRAFFIC_KIND_POLICE_CAR);
                    RR_instAddTraffic(car, TRAFFIC_KIND_POLICE_CAR);
                } else {
                    RR_trafficInit(car, s_traffic_spawned++, 0);
                    RR_instAddTraffic(car, 0);
                }
                car->is_driving = 1;
                car->off_world = 0;
                RR_trafficPlace(car, node, t);
            }
        }
    }
}

// Puts a pedestrian at a distance along the track, if the pool has one left: sets him up, adds his model and places
// him. Called by s_pedestrian_spawns, and for Ped Hunt at the start and the finish.
void RR_propSpawn(f32 dist) {
    Prop *prop = RR_propAlloc();

    if (prop != NULL) {
        RR_propInit(prop, s_props_spawned++, 0);
        RR_instAddProp(prop, 0);
        RR_propPlace(prop, dist);
        prop->can_be_hit = 1;
    }
}

// Picks a place on the road at a distance along the track: the point on the path's curve, up to 5.5 units to either
// side by chance, and 1 unit above the ground, which a probe from above finds. out gets it.
void RR_pickupSpot(Vec3f *out, f32 dist) {
    RacerInfo info;
    Vec2f pos;
    Vec2f normal;
    Obj obj;
    s32 node;
    f32 t;
    PathNode *from;
    PathNode *to;
    PathNode *control;
    f32 offset;

    RR_racerInfoReset(&info);
    RR_racerInfoPlaceAt(dist, g_path_nodes, &info, &node, &t);
    from = &g_path_nodes[node];
    to = &g_path_nodes[node + 2];
    control = &g_path_nodes[node + 1];
    RR_bezier2Point(&from->pos, &to->pos, &control->pos, &pos, t);
    RR_bezier2Normal(&from->pos, &to->pos, &control->pos, &normal, t);
    offset = RR_randF(11.0f) - 5.5f;
    pos.x += offset * normal.x;
    pos.y += offset * normal.y;
    RR_objInit(&obj);
    obj.x = pos.x * 4.0f;
    obj.y = pos.y * 4.0f;
    obj.z = -1000.0f;
    RR_objUpdateGround(&obj);
    out->x = pos.x;
    out->y = pos.y;
    out->z = obj.z * 0.25f + 1.0f;
}

// Puts up one more thing to pick up at a distance along the track, while there are fewer than g_pickup_max. The kind
// is by chance; those that would do nothing are left out: double damage if everybody has it, both kinds if everybody
// has quad damage. Without such a cheat or rule the modes from Ped Hunt to Cop Mode get quad damage instead of
// repairs. Called by s_pickup_spawns.
void RR_pickupSpawn(f32 dist) {
    SpawnPoint spot;

    if (g_pickup_count < g_pickup_max) {
        RR_pickupSpot(&spot.pos, dist);
        if (g_damage_x4_all) {
            spot.kind = RR_randI(14) + PICKUP_REPAIR;
        } else if (g_damage_x2_all) {
            spot.kind = RR_randI(15) + PICKUP_QUAD_DAMAGE;
        } else {
            spot.kind = RR_randI(16) + PICKUP_DOUBLE_DAMAGE;
            // no repairs in the modes from Ped Hunt to Cop Mode
            if (spot.kind == (f32)PICKUP_REPAIR && g_race_setup.mode - GAME_MODE_PED_HUNT < 4) {
                spot.kind = (f32)PICKUP_QUAD_DAMAGE;
            }
        }
        RR_instAddPickup(RR_linkAlloc(), &spot);
        g_pickup_count++;
    }
}

// Divides the racers that are no cops over the grid's columns, a gang each.
#define GRID_COLUMNS(n)                                \
    if (g_grid_columns == 2) {                         \
        g_race_setup.count[0] = ((n) + 1) / 2;         \
        g_race_setup.count[1] = (n) / 2;               \
        g_race_setup.count[2] = 0;                     \
        g_race_setup.count[3] = 0;                     \
    } else if (g_grid_columns == 3) {                  \
        g_race_setup.count[0] = ((n) + 2) / 3;         \
        g_race_setup.count[1] = ((n) + 1) / 3;         \
        g_race_setup.count[2] = 0;                     \
        g_race_setup.count[3] = (n) / 3;               \
    } else if (g_grid_columns == 4) {                  \
        g_race_setup.count[0] = ((n) + 3) / 4;         \
        g_race_setup.count[1] = ((n) + 2) / 4;         \
        g_race_setup.count[2] = ((n) + 1) / 4;         \
        g_race_setup.count[3] = (n) / 4;               \
    }                                                  \
    g_race_setup.count[RACE_GROUP_COPS] = g_cop_count; \
    g_race_setup.count[7] = 0

// A player's gang goes by the bike.
#define GANG_BY_BIKE(r)                                                                             \
    if ((r).bike_kind >= BIKE_KIND_SPORT_FIRST && (r).bike_kind < BIKE_KIND_SPORT_END) {            \
        (r).gang = GANG_SOLO_THRASHER_BIKE;                                                         \
    } else if ((r).bike_kind >= BIKE_KIND_CRUISER_FIRST && (r).bike_kind < BIKE_KIND_CRUISER_END) { \
        (r).gang = GANG_SOLO_RUMBLER_BIKE;                                                          \
    } else {                                                                                        \
        (r).gang = GANG_NONE;                                                                       \
    }

// Sets up a race for one player and its countdown; enter hook of GAME_STATE_SINGLE_COUNTDOWN. Takes the racers by the
// numbers set in the menu (cop mode: 3 more things to pick up), names the player "Player 1" and leaves out the prizes.
// The cheat for mostly cops makes all but two of the racers cops. Then divides the racers over the gangs, picks the
// player's gang by his bike and puts them on the grid.
void RR_raceSetupSingle(void) {
    s32 i;
    s32 noncops;

    g_pickup_extra = 0;
    if (g_race_setup.mode == GAME_MODE_COP) {
        g_pickup_extra = 3;
        g_pickup_max += 3;
    }
    g_controller_mask = CONTROLLERS_ALL;
    g_player_count = 1;
    g_racer_count = g_noncop_count + g_cop_count;
    g_race_setup.level = g_speed_class = g_level_speed_class[g_cur_level];
    RR_raceTakeRacers();
    RR_cameraResetModes();
    RR_strCopy(g_racers[0].name, "Player 1");
    for (i = 0; i < RACE_PRIZES; i++) {
        g_race_setup.prize[i] = 0;
    }
    if (g_cheats[CHEAT_MOSTLY_COPS]) {
        if (g_noncop_count >= 3) {
            g_noncop_count = 2;
        }
        g_cop_count = g_racer_count - g_noncop_count;
        if (g_race_setup.cops_per_km < 1.0f) {
            g_race_setup.cops_per_km = 1.0f;
        }
    }
    noncops = g_noncop_count;
    GRID_COLUMNS(noncops);
    GANG_BY_BIKE(g_racers[0]);
    RR_raceGridSetup();
}

// Gives the first racers the bikes, outfits, names and controllers of the players that take part. With three of them
// it also sets which racer each of the four views shows: the one with that controller, and for the view left over the
// fourth racer, or one of the players by chance if there are only three racers.
void RR_racePlayersTake(void) {
    s32 i;
    s32 j;
    s32 player = 0;

    for (i = 0; i < MAX_PLAYERS; i++) {
        if (g_pad_playing[i]) {
            g_racers[player].bike_kind = g_racer_bikes[i];
            g_racers[player].skin = g_racer_skins[i];
            g_racers[player].port = i;
            RR_strCopy(g_racers[player].name, g_player_names[i]);
            player++;
        }
    }
    if (g_player_count == 3) {
        for (i = 0; i < MAX_PLAYERS; i++) {
            for (j = 0; j < g_racer_count; j++) {
                if (g_racers[j].port == i) {
                    g_view_racer[i] = j;
                    g_racers[j].view = i;
                    break;
                }
            }
            if (j == g_racer_count) {
                if (j == 3) {
                    g_view_racer[i] = RR_randI(3);
                } else {
                    g_view_racer[i] = 3;
                    g_racers[3].view = i;
                }
            }
        }
    }
}

// Sets up a race for several players and its countdown; enter hook of GAME_STATE_MULTI_COUNTDOWN. As
// RR_raceSetupSingle, with at least as many racers as players, always 3 more things to pick up, computer riders by the
// track's level, and four pedestrians near the start in Ped Hunt.
void RR_raceSetupMulti(void) {
    s32 i;
    s32 noncops;
    f32 first_curve_length;

    noncops = g_noncop_count < g_player_count ? g_player_count : g_noncop_count;
    g_pickup_extra = 3;
    g_pickup_max += 3;
    g_controller_mask = CONTROLLERS_ALL;
    g_racer_count = noncops + g_cop_count;
    RR_raceTakeRacers();
    RR_racePlayersTake();
    RR_cameraResetModes();
    g_race_setup.mode = g_game_mode;
    g_race_setup.level = g_speed_class = g_level_speed_class[g_cur_level];
    g_race_setup.type = g_race_setup.level + 1;
    for (i = 0; i < RACE_PRIZES; i++) {
        g_race_setup.prize[i] = 0;
    }
    GRID_COLUMNS(noncops);
    for (i = 0; i < g_player_count; i++) {
        GANG_BY_BIKE(g_racers[i]);
    }
    RR_raceGridSetup();
    first_curve_length = RR_bezier2LengthRough(&g_path_nodes[0].pos, &g_path_nodes[2].pos, &g_path_nodes[1].pos);
    // Ped Hunt: four pedestrians to begin with.
    if (g_race_setup.mode == GAME_MODE_PED_HUNT) {
        RR_propSpawn(first_curve_length + 20.0f);
        RR_propSpawn(first_curve_length + 21.0f);
        RR_propSpawn(first_curve_length + 22.0f);
        RR_propSpawn(first_curve_length + 23.0f);
    }
}

// Fills in the racers that take part (g_racer_count) and clears the others. Each gets a rider and a bike from the
// pools, his places in the tables for standing, path and status, and the functions that drive him: the players come
// first, with controller, view and messages, the rest are computer riders. Views that the split screen doesn't have
// are taken away again; views without a racer show one of the others.
void RR_raceTakeRacers(void) {
    s32 i;

    for (i = 0; i < g_racer_count; i++) {
        g_racers[i].id = i;
        g_racers[i].bike_kind = g_racer_bikes[i];
        g_racers[i].skin = g_racer_skins[i];
        g_racers[i].active = 1;
        if (i < MAX_PLAYERS) {
            g_view_racer[i] = i;
            g_racers[i].view = i;
        } else {
            g_racers[i].view = -1;
        }
        if (i < g_player_count) {
            g_racers[i].port = i;
            g_racers[i].is_cpu = 0;
            g_racers[i].update = RR_racerFollowPath;
            g_racers[i].filter_controls = RR_racerControlsAtStart;
        } else {
            g_racers[i].port = -1;
            g_racers[i].is_cpu = 1;
            g_racers[i].update = RR_cpuDrive;
            g_racers[i].filter_controls = RR_cpuWaitControls;
        }
        g_racers[i].bike = RR_bikeAlloc();
        g_racers[i].rider = RR_riderAlloc();
        g_racers[i].info = &g_racer_info[i];
        g_racers[i].path = &g_racer_path_pos[i];
        g_racers[i].status = &g_racer_status[i];
        g_racers[i].race_time = 0;
        RR_racerEventsClear(&g_racers[i].events);
        if ((i <= 0 || !g_racers[i].is_cpu) && i < 2) {
            RR_eventMessageOn(&g_racers[i].events, i);
        }
        g_racers[i].apply_controls = RR_bikeApplyControls;
        g_racers[i].unused = 0;
    }
    if (g_split_screen < SPLIT_SCREEN_4_VIEWS) {
        g_racers[3].view = -1;
        g_racers[2].view = -1;
        if (g_split_screen <= SPLIT_SCREEN_1_VIEW) {
            g_racers[1].view = -1;
        }
    }
    for (i = g_racer_count; i < MAX_RACERS; i++) {
        if (i < MAX_PLAYERS) {
            g_view_racer[i] = i % g_racer_count;
        }
        g_racers[i].view = -1;
        g_racers[i].id = i;
        g_racers[i].port = -1;
        g_racers[i].active = 0;
        g_racers[i].bike = NULL;
        g_racers[i].rider = NULL;
    }
}

// Files an event; needs an Event *e.
#define ADD_EVENT(list, when, what, where, val) \
    event = RR_eventAlloc();                    \
    event->kind = what;                         \
    event->time = when;                         \
    event->target = where;                      \
    event->arg.val;                             \
    list = RR_eventInsert(event, list)

// Empties all lists of events.
#define EVENTS_RESET()                    \
    RR_eventPoolReset();                  \
    g_time_events = RR_eventListInit();   \
    s_leader_events = RR_eventListInit(); \
    s_front_events = RR_eventListInit()

// Gets the race ready up to the countdown. In this order: the damage cheats; the computer riders are picked by skill,
// the players get their profiles; everybody's standing is reset and the racers are counted (cops of the computer stay
// out for now); in tag mode one becomes "it" by chance.
// Then for each racer: bike and rider with their models, the weapons (computer rider: his profile's; player: his own
// in the Big Game, else by cheat, mode or level; see ORIGINAL BUG below), health, the place on the grid behind the
// start and the camera. Last it files the events that count 3, 2, 1 at 0.85 seconds each and then go on to the race's
// state.
void RR_raceGridSetup(void) {
    Event *event;
    Vec3f start;
    Vec3f look;
    Vec3f eye;
    Vec2f grid_pos;
    Vec2f pos;
    Vec4f lod_offsets;
    s32 i;
    s32 j;
    s32 front_slot;
    s32 back_slot;

    lod_offsets.x = lod_offsets.y = 5.0f;
    lod_offsets.z = lod_offsets.w = 0.0f;
    if (g_cheats[CHEAT_QUAD_DAMAGE]) {
        g_damage_x4_all = 1;
        g_damage_x2_all = 0;
    } else if (g_cheats[CHEAT_DOUBLE_DAMAGE]) {
        g_damage_x4_all = 0;
        g_damage_x2_all = 1;
    } else {
        g_damage_x4_all = 0;
        g_damage_x2_all = 0;
    }
    RR_instSetLodOffsets(&lod_offsets);
    g_countdown = -1;
    // Who the racers are.
    RR_cpuPickRiders(&g_race_setup, g_opponent_skill - 0.5f, g_opponent_skill + 0.5f, 1.0f, 2);
    for (i = 0; i < g_racer_count && i < MAX_PLAYERS; i++) {
        if (!g_racers[i].is_cpu) {
            RR_racerPickProfile(&g_racers[i], i + PROFILE_TYPE_PLAYER_1);
            g_racers[i].profile->bike_kind = g_racers[i].bike_kind;
            g_racers[i].profile->skin = g_racers[i].skin;
        }
    }
    if (g_race_setup.mode == GAME_MODE_COP) {
        g_racers[0].gang = GANG_COPS;
        if (g_skins[g_racers[0].skin].is_male) {
            g_cop_picture = COP_PICTURE_MALE;
        } else {
            g_cop_picture = COP_PICTURE_FEMALE;
        }
    }
    // Their standing. Cops of the computer stay out until RR_copSpawn.
    for (i = 0; i < g_racer_count; i++) {
        g_racer_info[i].is_it = 0;
        g_racer_info[i].score = 0;
        if (g_racers[i].gang == GANG_COPS) {
            if (g_racers[i].is_cpu) {
                g_racers[i].active = 0;
            }
            g_racer_info[i].racing = 0;
            g_racer_info[i].is_cop = 1;
            g_race.cops++;
        } else {
            g_race.racers_left++;
            if (!g_racers[i].is_cpu) {
                g_race.players_left++;
            }
            g_racer_info[i].racing = 1;
            g_racer_info[i].is_cop = 0;
        }
        g_score_order[i].racer = &g_racers[i];
        g_score_order[i].score = 0;
        g_race_order[i].racer = &g_racers[i];
        if (i < g_racer_count) {        // always
            g_race_order[i].dist = (i / 3) * -3.25f;
        } else {
            g_race_order[i].dist = -999.0f;
        }
        RR_racerInfoReset(&g_racer_info[i]);
    }
    g_last_finish_time = -1.0f;
    g_damage_x4_all = g_cheats[CHEAT_QUAD_DAMAGE];
    if (g_race_setup.mode == GAME_MODE_TAG) {
        g_racer_info[RR_randI(g_racer_count)].is_it = 1;
        g_damage_x4_all = 1;
    } else if (g_race_setup.mode == GAME_MODE_COP) {
        g_racer_info[0].score = 0;
    }
    for (i = 0; i < TRAFFIC_MAX; i++) {
        g_traffic_order[i] = NULL;
    }
    // Bikes, riders, weapons and the grid: three to a row, the first five racers from the back, the others from the
    // front.
    front_slot = 0;
    back_slot = g_race.racers_left - 1;
    if (g_race_setup.mode == GAME_MODE_COP) {
        back_slot = g_race.racers_left;
    }
    for (i = 0; i < g_racer_count; i++) {
        RR_bikeInit(g_racers[i].bike, i, g_racers[i].profile->bike_kind);
        RR_riderInit(g_racers[i].rider, i, g_racers[i].profile->skin);
        RR_instAddBike(g_racers[i].bike, i, g_racers[i].profile->bike_kind);
        RR_instAddRider(g_racers[i].rider, i, g_racers[i].profile->skin, g_racers[i].profile->bike_kind);
        if (g_racers[i].is_cpu) {
            g_racers[i].rider->weapon_selected = g_racers[i].profile->weapon;
            g_racers[i].bike->weapon_count[g_racers[i].rider->weapon_selected] = 1;
            g_racers[i].bike->max_health *= 1.5f;
            g_racers[i].bike->health *= 1.5f;
        } else {
            if (g_player_count >= 2) {
                g_racers[i].rider->max_health *= 1.0f;
                g_racers[i].bike->max_health *= 2.0f;
                g_racers[i].bike->health *= 2.0f;
            }
            if (g_state == GAME_STATE_LEVEL_COUNTDOWN) {
                if (g_cheats[CHEAT_ALL_WEAPONS]) {
                    // ORIGINAL BUG: the smaller of 1 and his count gives the player no weapon that he doesn't have, and
                    // only one of each that he has. RR_raceKeepWeapons then keeps that, so in the Big Game the cheat
                    // for all weapons takes the spare ones away. Meant: RR_maxI, at least one of each.
                    for (j = 0; j < WEAPON_COUNT; j++) {
                        g_racers[i].bike->weapon_count[j] = RR_minI(1, g_player_info.weapon_count[j]);
                    }
                    g_racers[i].rider->weapon_selected = WEAPON_SPIKED_CLUB;
                } else {
                    for (j = 0; j < WEAPON_COUNT; j++) {
                        g_racers[i].bike->weapon_count[j] = g_player_info.weapon_count[j];
                    }
                    if (g_racers[i].bike->weapon_count[g_player_info.weapon] > 0) {
                        g_racers[i].rider->weapon_selected = g_player_info.weapon;
                    } else {
                        g_racers[i].rider->weapon_selected = WEAPON_HANDS;
                    }
                }
            } else if (g_cheats[CHEAT_ALL_WEAPONS]) {
                for (j = 0; j < WEAPON_COUNT; j++) {
                    g_racers[i].bike->weapon_count[j] = 1;
                }
                g_racers[i].rider->weapon_selected = WEAPON_SPIKED_CLUB;
            } else if (g_race_setup.mode == GAME_MODE_TAG) {
                g_racers[i].bike->weapon_count[WEAPON_HAMMER] = 1;
                g_racers[i].rider->weapon_selected = WEAPON_HAMMER;
            } else if (g_race_setup.mode == GAME_MODE_DEATHMATCH) {
                g_racers[i].bike->weapon_count[WEAPON_PIPE_WRENCH] = 1;
                g_racers[i].rider->weapon_selected = WEAPON_PIPE_WRENCH;
            } else {
                g_racers[i].bike->weapon_count[g_level_weapon[g_speed_class][g_racers[i].rider->kind]] = 1;
                g_racers[i].rider->weapon_selected = g_level_weapon[g_speed_class][g_racers[i].rider->kind];
            }
        }
        RR_riderReset(g_racers[i].rider);
        if (g_racers[i].active) {
            if (i >= 5) {
                grid_pos.x = (front_slot / 3) * -7.0f;
                grid_pos.y = 2.5f - (front_slot % 3) * 2.5f;
                front_slot++;
            } else {
                grid_pos.x = (back_slot / 3) * -7.0f;
                grid_pos.y = 2.5f - (back_slot % 3) * 2.5f;
                back_slot--;
            }
        }
        if (g_race.reverse) {
            RR_vec2Copy((Vec2f *)&g_race.route->finish, (Vec2f *)&start);
            start.z = RR_angleWrap(g_race.route->finish.z + PI);
        } else {
            RR_vec2Copy((Vec2f *)&g_race.route->start, (Vec2f *)&start);
            start.z = g_race.route->start.z;
        }
        RR_vec2Rotate(&grid_pos, &grid_pos, start.z);
        RR_vec2Add((Vec2f *)&start, &grid_pos, &pos);
        RR_bikePlace(g_racers[i].bike, &pos, start.z, 0.0f);
        RR_bikeRiderGetOn(g_racers[i].bike, g_racers[i].rider);
        if (g_racers[i].is_cpu) {
            RR_cpuInit(&g_racers[i], &start);
        } else {
            RR_racerPathInit(&g_racers[i], &start);
        }
        if (g_racers[i].view >= 0) {
            eye.x = 0.0f;
            eye.y = -1.4660766f;
            eye.z = RR_angleWrap(start.z + PI);
            RR_eulerToQuat(&eye, &g_camera_eye_rots[g_racers[i].view]);
            look.x = 0.0f;
            look.y = g_racers[i].bike->terrain_pitch + look.x;
            look.z = start.z;
            RR_eulerToQuat(&look, &g_camera_look_rots[g_racers[i].view]);
        }
        g_racers[i].bike->engine_off = 1;
    }
    // The countdown, then the race.
    EVENTS_RESET();
    ADD_EVENT(g_time_events, 0.01f, EVENT_KIND_SET_S32, &g_countdown, i = 0);
    ADD_EVENT(g_time_events, 2 * COUNTDOWN_STEP, EVENT_KIND_SET_S32, &g_countdown, i = 2);
    ADD_EVENT(g_time_events, COUNTDOWN_STEP, EVENT_KIND_SET_S32, &g_countdown, i = 1);
    ADD_EVENT(g_time_events, 3 * COUNTDOWN_STEP, EVENT_KIND_SET_S32, &g_countdown, i = 3);
    ADD_EVENT(g_time_events, 3 * COUNTDOWN_STEP, EVENT_KIND_CALL_S32, RR_stateSetNext, i = g_state_links[g_state].next);
}

// Keeps the weapons the player has at the end of a race of the Big Game: copies the one in hand and all counts from
// his bike to g_player_info. Exit hook of GAME_STATE_LEVEL_RACE.
void RR_raceKeepWeapons(void) {
    s32 i;

    g_player_info.weapon = g_racers[0].rider->weapon_selected;
    for (i = 0; i < WEAPON_COUNT; i++) {
        g_player_info.weapon_count[i] = g_racers[0].bike->weapon_count[i];
    }
}

// Has func(dist) called n times over the length of the race; never, if n is 0. The event's time is
// a distance along the track.
#define REPEAT(ev, n, first, func, spread, dist)  \
    if (n) {                                      \
        ev.step = g_race.path_length / (n + 1);   \
        ev.count = 0;                             \
        ev.max = 1000;                            \
        ev.event.kind = EVENT_KIND_CALL_F32;      \
        ev.event.time = RR_randF(spread) + first; \
        ev.event.target = func;                   \
        ev.event.arg.f = dist;                    \
    } else {                                      \
        REPEAT_NEVER(ev);                         \
    }

// Makes a repeated event that never comes due.
#define REPEAT_NEVER(ev) \
    ev.step = 0.0f;      \
    ev.count = 0;        \
    ev.max = 0;          \
    ev.event.time = FLT_MAX

// The race starts; enter hook of its state. Gives everybody the controls and the engine, and sets the clock to 0. Then
// works out from the race's length and its numbers per km how many vehicles, pedestrians and cops there will be, and
// spreads each kind evenly over the way as a repeated event, which puts them on the road about 350 units ahead of the
// leader. Things to pick up come every 1000 units, in the modes that have extra ones. Ped Hunt also gets four
// pedestrians at the finish. After 1.5 seconds g_countdown goes back to -1.
void RR_raceStart(void) {
    Event *event;
    Vec4f lod_offsets;
    s32 i;
    u32 cars;
    u32 people;
    u32 cops;

    lod_offsets.x = lod_offsets.y = lod_offsets.z = lod_offsets.w = 0.0f;
    RR_instSetLodOffsets(&lod_offsets);
    g_race.time = 0.0f;
    g_countdown = 3;
    for (i = 0; i < g_racer_count; i++) {
        g_racers[i].filter_controls = NULL;
        g_racers[i].bike->engine_off = 0;
    }
    if (g_attract_camera >= 0) {
        g_camera_mode[0] = g_attract_camera_modes[g_attract_camera];
    }
    EVENTS_RESET();
    cars = g_race.path_length * 0.001f * (g_race_setup.traffic_per_km + g_race_setup.cops_per_km);
    people = g_race.path_length * 0.001f * g_race_setup.peds_per_km;
    cops = g_race.path_length * 0.001f * g_race_setup.cops_per_km;
    REPEAT(s_cop_spawns, cops, 333.0f, RR_copSpawn, 150.0f, 333.0f);
    REPEAT(s_pedestrian_spawns, people, 350.0f, RR_propSpawn, 150.0f, 350.0f);
    if (g_pickup_extra > 0) {
        s_pickup_spawns.step = 1000.0f;
        s_pickup_spawns.count = 0;
        s_pickup_spawns.max = 1000;
        s_pickup_spawns.event.kind = EVENT_KIND_CALL_F32;
        s_pickup_spawns.event.time = RR_randF(100.0f) + 350.0f;
        s_pickup_spawns.event.target = RR_pickupSpawn;
        s_pickup_spawns.event.arg.f = 350.0f;
    } else {
        REPEAT_NEVER(s_pickup_spawns);
    }
    // Ped Hunt: four more pedestrians at the finish.
    if (g_race_setup.mode == GAME_MODE_PED_HUNT) {
        ADD_EVENT(s_front_events, g_race.path_length - 400.0f, EVENT_KIND_CALL_F32, RR_propSpawn,
                  f = g_race.path_length);
        ADD_EVENT(s_front_events, g_race.path_length - 400.0f, EVENT_KIND_CALL_F32, RR_propSpawn,
                  f = g_race.path_length);
        ADD_EVENT(s_front_events, g_race.path_length - 400.0f, EVENT_KIND_CALL_F32, RR_propSpawn,
                  f = g_race.path_length);
        ADD_EVENT(s_front_events, g_race.path_length - 400.0f, EVENT_KIND_CALL_F32, RR_propSpawn,
                  f = g_race.path_length);
    }
    for (i = 0; i < TRAFFIC_MAX; i++) {
        g_traffic_order[i] = NULL;
    }
    g_traffic_count = 0;
    g_police_car_count = 0;
    if (cars) {
        s_police_car_share =
            g_race_setup.cops_per_km * 0.25f / (g_race_setup.traffic_per_km + g_race_setup.cops_per_km * 0.25f);
    }
    REPEAT(s_traffic_spawns, cars, 400.0f, RR_trafficSpawn, 200.0f, 350.0f);
    ADD_EVENT(g_time_events, 1.5f, EVENT_KIND_SET_S32, &g_countdown, i = -1);
}

// Shows the end of the attract mode's race for 4 seconds: drops all events and files one that goes on to the next
// state. Enter hook of GAME_STATE_ATTRACT_FINISH.
void RR_attractFinishEnter(void) {
    Event *event;
    Vec4f lod_offsets;

    lod_offsets.x = lod_offsets.y = 5.0f;
    lod_offsets.z = lod_offsets.w = 0.0f;
    RR_instSetLodOffsets(&lod_offsets);
    EVENTS_RESET();
    ADD_EVENT(g_time_events, 4.0f, EVENT_KIND_CALL_S32, RR_stateSetNext, i = g_state_links[g_state].next);
}

// The end of the race: drops all events, has the cameras circle their racers and in cop mode takes the controls from
// the player. Enter hook of the finish states, where the results are shown.
void RR_raceFinish(void) {
    Vec4f lod_offsets;
    s32 i;

    EVENTS_RESET();
    lod_offsets.x = lod_offsets.y = 5.0f;
    lod_offsets.z = lod_offsets.w = 0.0f;
    RR_instSetLodOffsets(&lod_offsets);
    if (g_race_setup.mode == GAME_MODE_COP) {
        g_racers[0].filter_controls = RR_racerNoControls;
    }
    for (i = 0; i < g_racer_count; i++) {
        if (g_racers[i].view >= 0) {
            g_camera_mode[g_racers[i].view] = CAMERA_MODE_ORBIT;
        }
    }
}

// Would show a state for 10 seconds: files an event that goes on to the next state then.
// UNUSED: nothing calls it.
void RR_stateWait10Enter(void) {
    Event *event;
    Vec4f lod_offsets;

    lod_offsets.x = lod_offsets.y = 5.0f;
    lod_offsets.z = lod_offsets.w = 0.0f;
    RR_instSetLodOffsets(&lod_offsets);
    ADD_EVENT(g_time_events, 10.0f, EVENT_KIND_CALL_S32, RR_stateSetNext, i = g_state_links[g_state].next);
}

// Brings the list of vehicles in order; called every frame and when one is taken away. First moves them up over the
// gaps, and counts the vehicles and the police cars among them. Then sorts them by distance along the track, the
// furthest first, by swapping neighbours until nothing changes. Each vehicle's index goes along.
void RR_trafficSort(void) {
    Traffic **list = g_traffic_order;
    s32 i;
    s32 j;
    s32 swaps;
    Traffic *car;
    Traffic *first;
    Traffic *second;

    g_police_car_count = 0;
    g_traffic_count = 0;
    for (i = 0; i < TRAFFIC_MAX; i++) {
        car = list[i];
        if (car != NULL) {
            if (car->kind == TRAFFIC_KIND_POLICE_CAR) {
                g_police_car_count++;
            }
            if (g_traffic_count != i) {
                list[g_traffic_count] = car;
                car->index = g_traffic_count;
                list[i] = NULL;
            }
            g_traffic_count++;
        }
    }
    swaps = 1;
    for (i = 0; swaps > 0 && i < g_traffic_count; i++) {
        swaps = 0;
        for (j = g_traffic_count - 2; j >= i; j--) {
            first = list[j];
            second = list[j + 1];
            if (first->dist < second->dist) {
                list[j + 1] = first;
                first->index = j + 1;
                list[j] = second;
                second->index = j;
                swaps++;
            }
        }
    }
}

// Sorts the racers by score, the best first, until the race is over. Fetches the scores and swaps neighbours until
// nothing changes; those with the same score keep their order.
void RR_scoreSort(void) {
    s32 i;
    s32 j;
    s32 count;
    s32 swaps;
    Racer *racer;
    s32 score;

    count = g_racer_count;
    if (g_race.is_over) {
        return;
    }
    for (i = 0; i < count; i++) {
        g_score_order[i].score = g_score_order[i].racer->info->score;
    }
    swaps = 1;
    for (i = 0; swaps > 0 && i < count - 1; i++) {
        swaps = 0;
        for (j = count - 2; j >= i; j--) {
            if (g_score_order[j].score < g_score_order[j + 1].score) {
                racer = g_score_order[j + 1].racer;
                score = g_score_order[j + 1].score;
                g_score_order[j + 1].racer = g_score_order[j].racer;
                g_score_order[j + 1].score = g_score_order[j].score;
                g_score_order[j].racer = racer;
                g_score_order[j].score = score;
                swaps++;
            }
        }
    }
}

// Runs the race's rules for a frame; tick hook of the race and its countdown. Sorts vehicles, scores and racers (by
// distance; those who have finished keep their place), works out the middle of the pack, and does the events that are
// due by the clock and by how far the first racer and the leader are, which brings on cops, vehicles, pedestrians and
// things to pick up.
// Then for each racer: the place, not counting cheaters who have finished, the gaps to those before and behind him,
// and whether he is over the finish line. If so he is out of the race: he rolls out, his camera looks at the middle of
// the pack, his time is worked out to a part of the frame, and he gets a pose for the celebration.
// Last, who is at the front (the police cars chase him) and who leads the players; races without a finish have a rule
// of their own for that.
void RR_raceTick(void) {
    char str[40];
    s32 cheaters;
    s32 first_racers;
    Racer *racers = g_racers;
    s32 racer_count = g_racer_count;
    TrackPos *order = g_race_order;
    s32 i;
    s32 j;
    s32 other;
    s32 swaps;
    s32 finished;
    s32 place;
    f32 dist;
    RacerInfo *info;
    Racer *racer;

    first_racers = RR_minI(MAX_PLAYERS, racer_count);
    RR_trafficSort();
    if (g_race.has_score) {
        RR_scoreSort();
    }
    for (i = 0; i < racer_count; i++) {
        order[i].dist = RR_racerInfoDist(order[i].racer->info);
    }
    // The middle of the pack; those still in the race count twice.
    RR_vec3Zero(&g_pack_center);
    g_pack_center_weight = 0.0f;
    for (i = 0; i < g_racer_count; i++) {
        if (!(racers[i].info->busted || racers[i].info->wrecked) && racers[i].active) {
            RR_vec3Scale(&g_pack_center, &g_pack_center, g_pack_center_weight);
            RR_vec3Add(&g_pack_center, &racers[i].bike->body.pos, &g_pack_center);
            g_pack_center_weight += 1.0f;
            if (racers[i].info->racing) {
                RR_vec3Add(&g_pack_center, &racers[i].bike->body.pos, &g_pack_center);
                g_pack_center_weight += 1.0f;
            }
            RR_vec3Scale(&g_pack_center, &g_pack_center, 1.0f / g_pack_center_weight);
        }
    }
    // Sorts the racers, the first in front; those who have finished keep their place.
    swaps = 1;
    for (i = 0; swaps > 0 && i < racer_count - 1; i++) {
        swaps = 0;
        for (j = racer_count - 2; j >= i; j--) {
            if (order[j].dist < order[j + 1].dist && order[j].racer->info->finished == 0) {
                racer = order[j + 1].racer;
                dist = order[j + 1].dist;
                order[j + 1].racer = order[j].racer;
                order[j + 1].dist = order[j].dist;
                order[j].racer = racer;
                order[j].dist = dist;
                swaps++;
            }
        }
    }
    // Events that are due, by the clock and by how far the racers are.
    g_time_events = RR_eventsRun(g_state_time, g_time_events);
    for (i = 0; i < g_racer_count; i++) {
        if (order[i].racer->info->is_cop == 0) {
            s_front_events = RR_eventsRun(order[i].dist, s_front_events);
            break;
        }
    }
    s_leader_events = RR_eventsRun(order[g_race.leader].dist, s_leader_events);
    RR_eventRepeat(&s_pickup_spawns, order[g_race.leader].dist);
    RR_eventRepeat(&s_pedestrian_spawns, order[g_race.leader].dist);
    RR_eventRepeat(&s_traffic_spawns, order[g_race.leader].dist);
    RR_eventRepeat(&s_cop_spawns, order[g_race.leader].dist);
    // The arrows that show the players the way.
    for (i = 0; i < MAX_PLAYERS; i++) {
        if (i >= g_racer_count) {
            break;
        }
        if (racers[i].view >= 0) {
            if (racers[i].path->off_since >= 0.0f) {
                RR_racerWayBack(&racers[i]);
            } else if (racers[i].info->off_track) {
                RR_racerWayAhead(&racers[i]);
            }
        }
    }
    // Everybody's place, neighbours and finish. Cheaters who have finished don't count for the others' places.
    finished = 0;
    cheaters = 0;
    for (i = 0; i < racer_count; i++) {
        if (order[i].racer->info->finished) {
            finished++;
            if (order[i].racer->events.count[RACER_EVENT_SHORTCUT_LARGE]) {
                cheaters++;
            }
        }
    }
    g_race.front = -1;
    g_race.leader = -1;
    g_race.mean_player = 0.0f;
    for (i = 0; i < racer_count; i++) {
        info = order[i].racer->info;
        if (info->finished || info->cop_finished) {
            continue;
        }
        place = finished - cheaters;
        if (info->racing && g_race.front == -1) {
            g_race.front = i;
        }
        if (info->racing && g_race.leader == -1 && order[i].racer->is_cpu == 0) {
            g_race.leader = i;
        }
        if (info->racing && order[i].racer->is_cpu == 0) {
            g_race.mean_player += i;
        }
        if (i == 0) {
            if (racer_count > 1) {
                info->behind_gap = order[1].dist - order[0].dist;
                info->behind = order[1].racer;
                info->nearest_gap = info->behind_gap;
                info->nearest = info->behind;
            } else {
                info->behind_gap = FLT_MAX;
                info->behind = NULL;
                info->nearest_gap = FLT_MAX;
                info->nearest = NULL;
            }
        } else if (i == racer_count - 1) {
            info->ahead_gap = order[i - 1].dist - order[i].dist;
            info->ahead = order[i - 1].racer;
            info->nearest_gap = info->ahead_gap;
            info->nearest = info->ahead;
        } else {
            info->ahead_gap = order[i - 1].dist - order[i].dist;
            info->ahead = order[i - 1].racer;
            info->behind_gap = order[i + 1].dist - order[i].dist;
            info->behind = order[i + 1].racer;
            if (info->ahead_gap < -info->behind_gap) {
                info->nearest_gap = info->ahead_gap;
                info->nearest = info->ahead;
            } else {
                info->nearest_gap = info->behind_gap;
                info->nearest = info->behind;
            }
        }
        info->order = i;
        info->place = place;
        // Over the finish line, or the race is over for all.
        if (info->racing) {
            finished++;
            if (g_race.is_over || (order[i].dist >= g_race.finish_dist && info->lap > g_race.laps)) {
                f32 t;
                f32 time;

                info->finished = 1;
                info->racing = 0;
                if (order[i].racer->bike->tumbling && place < QUALIFY_PLACES) {
                    RR_racerEventAdd(&order[i].racer->events, RACER_EVENT_DRAMATIC_FINISH, order[i].racer->name, place);
                }
                if (order[i].racer->view >= 0) {
                    g_camera_mode[order[i].racer->view] = CAMERA_MODE_POINT;
                }
                order[i].racer->filter_controls = RR_racerControlsRollOut;
                order[i].racer->bike->engine_off = 1;
                if (order[i].racer->is_cpu) {
                    order[i].racer->update = RR_racerRunControls;
                } else {
                    order[i].racer->update = RR_racerSoundsOnly;
                }
                if (order[i].racer->is_cpu == 0) {
                    g_race.players_left--;
                }
                g_last_finish_time = g_clock;
                g_race.racers_left--;
                g_race.finished++;
                info->pose = FINISH_POSE_NONE;
                if (g_player_count >= 2) {
                    if (g_race.finished == 1 || g_race.players_left == g_player_count - 1) {
                        info->pose = FINISH_POSE_FRONT;
                    }
                } else if (info->order < 2) {
                    info->pose = RR_randI(2) + FINISH_POSE_FRONT;
                }
                if (g_race.finished >= 2 && g_race.racers_left == 0) {
                    info->pose = RR_randI(2) + FINISH_POSE_LAST;
                    sprintf(s_finish_place_text[order[i].racer->id], "%s", g_place_names[PLACE_NAME_LAST]);
                } else {
                    if (g_race.racers_left == 1 && g_race.finished >= 6) {
                        info->pose = RR_randI(2) + FINISH_POSE_LAST;
                    }
                    sprintf(s_finish_place_text[order[i].racer->id], "%s", g_place_names[order[i].racer->info->place]);
                }
                // The time within the frame: t is how far past the line he is (at 100 units a second), at most the
                // whole frame.
                time = g_race.time;
                t = (order[i].dist - g_race.finish_dist) * 0.01f;
                if (i == 0) {
                    t += 0.01f;
                }
                if (t > g_frame_dt) {
                    t = g_frame_dt;
                }
                t = g_frame_dt - t;
                time += t;
                sprintf(s_finish_time_text[order[i].racer->id], "%ld:%2.2ld:%2.2ld", (s32)time / 60, (s32)time % 60,
                        (s32)((time - (s32)time) * 100.0f));
                order[i].racer->race_time += (u32)(time * 100.0f);
            }
        } else if (!(info->finished || info->cop_finished) && order[i].dist >= g_race.finish_dist) {
            info->cop_finished = 1;
            g_race.cops_finished++;
            if (order[i].racer->is_cpu) {
                order[i].racer->update = RR_racerRunControls;
            } else {
                order[i].racer->update = RR_racerSoundsOnly;
            }
        }
    }
    if (g_race.front == -1) {
        g_race.front = 0;
    }
    if (g_race.leader == -1) {
        g_race.leader = g_race.front;
    }
    if (g_race.players_left > 0) {
        g_race.mean_player /= g_race.players_left;
    } else {
        g_race.mean_player = 0.0f;
    }
    // Round and round without a finish: the leader is the first player who has a gap of more than CIRCUIT_GAP of the
    // round to the next one, the front the last racer in the row ahead of him within that.
    if (g_race.has_finish == 0) {
        g_race.leader = 0;
        for (i = 0; i < first_racers; i++) {
            other = (i + 1) % first_racers;
            dist = order[racers[other].info->order].dist - order[racers[i].info->order].dist;
            if (dist < 0.0f) {
                dist += g_race.path_length;
            }
            if (dist > g_race.path_length * CIRCUIT_GAP) {
                g_race.leader = racers[i].info->order;
                break;
            }
        }
        for (i = 0; i < g_racer_count; i++) {
            other = (g_race.leader + i) % g_racer_count;
            dist = order[other].dist - order[g_race.leader].dist;
            if (dist < 0.0f) {
                dist += g_race.path_length;
            }
            if (dist < g_race.path_length * CIRCUIT_GAP) {
                g_race.front = other;
            } else {
                break;
            }
        }
    }
    if (g_cheats[CHEAT_SHOW_POSITION] && g_player_count < 3) {
        sprintf(str, "%ld %ld", (s32)racers[0].bike->body.pos.x, (s32)racers[0].bike->body.pos.y);
        RR_textDrawEx(str, g_screen_width >> 1, 40.0f, 240, 40, 40, 220, 0, 0, 0, 0, FONT_SMALL, 0, 0, 1.0f);
    }
}

// Runs the pause menu and, unless paused, the race's clock; post hook of the race. Asks once a frame whether the race
// is over; then goes on to the next state after 2 seconds if nobody is left in the race, or after 8 if only computer
// riders are. A player busted in the Big Game goes to the fine instead. While paused it lets the C buttons adjust the
// camera.
void RR_racePost(void) {
    g_menu_up = RR_pauseUpdate();
    if (g_paused == 0) {
        g_race.time += g_frame_dt;
        if (g_race.is_over) {
            g_race.over_time += g_frame_dt;
            if ((g_race.racers_left == 0 && g_race.over_time > 2.0f) ||
                (g_race.players_left == 0 && g_race.over_time > 8.0f)) {
                if (g_state == GAME_STATE_LEVEL_RACE && g_racers[0].info->busted) {
                    RR_stateRequest(GAME_STATE_BUSTED_FINE);
                } else {
                    RR_stateRequest(g_state_links[g_state].next);
                }
            }
        } else {
            g_race.is_over = RR_raceIsOver();
        }
        g_camera_adjusted[0] = 0;
        g_camera_adjusted[1] = 0;
        g_camera_adjusted[2] = 0;
        g_camera_adjusted[3] = 0;
    } else if (g_pause_camera_adjust) {
        RR_cameraButtons();
    }
}

// Runs the pause menu during the countdown, with the C buttons for the camera if its page is up. Post hook of the
// countdown.
void RR_raceIntroPost(void) {
    g_menu_up = RR_pauseUpdate();
    if (g_pause_camera_adjust) {
        RR_cameraButtons();
    } else {
        g_camera_adjusted[0] = 0;
        g_camera_adjusted[1] = 0;
        g_camera_adjusted[2] = 0;
        g_camera_adjusted[3] = 0;
    }
}

// Lists the racers after a race, by their order: place, time and name, or "Cheater", "Busted", "Wrecked" or "Missing".
// Up to 10 lines; players' lines are in another colour.
// First come so many lines that there's room for the players who follow further down, then only those players, with
// their real place. See ORIGINAL BUG below.
void RR_raceResultsDraw(void) {
    char str[40];
    s32 total;
    s32 shown = 0;
    s16 x = 72;
    s16 y = 36;
    u8 alpha = 240;
    s32 players = g_player_count;
    s32 i;
    u8 g;
    u8 b;
    f32 sx;
    f32 sy;

    total = g_race.finished + g_race.wrecked + g_race.busted;
    sx = g_screen_width / 320.0f;
    sy = g_screen_height / 240.0f;
    // The reset in here is inferred: it changes nothing (n is already 0), but the ROM tests n < total - players
    // on entry as if n were unknown, and egcs only does that when n is set again on this path.
    if (total > 10) {
        total = 10;
        shown = i = 0;
    }
    i = 0;
    while (shown < total - players) {
        if (g_race_order[i].racer->is_cpu == 0) {
            players--;
            g = 100;
            b = 0;
        } else {
            g = 255;
            b = 50;
        }
        if (g_race_order[i].racer->info->finished) {
            if (g_race_order[i].racer->events.count[RACER_EVENT_SHORTCUT_LARGE]) {
                sprintf(str, "Cheater   %s", g_race_order[i].racer->name);
                shown++;
            } else {
                // ORIGINAL BUG: the place is the line's number, and the lines of cheaters count. Behind a cheater
                // everybody is shown a place worse than his real one, which leaves cheaters out (RR_raceTick) and
                // is what the prize goes by. Meant: info->place, as for the players further down.
                sprintf(str, "%s   %s   %s", g_place_names[shown], s_finish_time_text[g_race_order[i].racer->id],
                        g_race_order[i].racer->name);
                shown++;
            }
            RR_textDrawEx(str, x * sx, y * sy, 255, g, b, alpha, 0, 0, 0, 0, FONT_SMALL_2, 0, 1, 1.0f);
            y += 15;
        } else if (g_race_order[i].racer->info->busted) {
            sprintf(str, "Busted    %s", g_race_order[i].racer->name);
            RR_textDrawEx(str, x * sx, y * sy, 255, g, b, alpha, 0, 0, 0, 0, FONT_SMALL_2, 0, 1, 1.0f);
            shown++;
            y += 15;
        } else if (g_race_order[i].racer->info->wrecked) {
            sprintf(str, "Wrecked   %s", g_race_order[i].racer->name);
            RR_textDrawEx(str, x * sx, y * sy, 255, g, b, alpha, 0, 0, 0, 0, FONT_SMALL_2, 0, 1, 1.0f);
            shown++;
            y += 15;
        } else if (g_race_order[i].racer->info->racing) {
            sprintf(str, "Missing   %s", g_race_order[i].racer->name);
            RR_textDrawEx(str, x * sx, y * sy, 255, g, b, alpha, 0, 0, 0, 0, FONT_SMALL_2, 0, 1, 1.0f);
            shown++;
            y += 15;
        }
        i++;
    }
    for (; i < g_racer_count; i++) {
        g = 100;
        b = 0;
        if (g_race_order[i].racer->is_cpu == 0) {
            if (g_race_order[i].racer->info->finished) {
                if (g_race_order[i].racer->events.count[RACER_EVENT_SHORTCUT_LARGE]) {
                    sprintf(str, "Cheater   %s", g_race_order[i].racer->name);
                } else {
                    sprintf(str, "%s   %s   %s", g_place_names[g_race_order[i].racer->info->place],
                            s_finish_time_text[g_race_order[i].racer->id], g_race_order[i].racer->name);
                }
                RR_textDrawEx(str, x * sx, y * sy, 255, g, b, alpha, 0, 0, 0, 0, FONT_SMALL_2, 0, 1, 1.0f);
                y += 15;
            } else if (g_race_order[i].racer->info->busted) {
                sprintf(str, "Busted    %s", g_race_order[i].racer->name);
                RR_textDrawEx(str, x * sx, y * sy, 255, g, b, alpha, 0, 0, 0, 0, FONT_SMALL_2, 0, 1, 1.0f);
                y += 15;
            } else if (g_race_order[i].racer->info->wrecked) {
                sprintf(str, "Wrecked   %s", g_race_order[i].racer->name);
                RR_textDrawEx(str, x * sx, y * sy, 255, g, b, alpha, 0, 0, 0, 0, FONT_SMALL_2, 0, 1, 1.0f);
                y += 15;
            }
        }
    }
}

// Lists the racers after a race in the mode where the player is a cop, up to 11 lines: "Busted" for the busted and the
// wrecked, "Escaped" for those who finished or were still riding.
void RR_copResultsDraw(void) {
    char str[40];
    s32 total;
    s32 shown = 0;
    s16 x = 72;
    s16 y = 36;
    u8 alpha = 240;
    s32 i;
    s32 g;
    s32 b;
    f32 sx;
    f32 sy;

    total = g_race.finished + g_race.wrecked + g_race.busted;
    sx = g_screen_width / 320.0f;
    sy = g_screen_height / 240.0f;
    if (total > 11) {
        total = 11;
    }
    for (i = 0; shown < total; i++) {
        g = 255;
        b = 50;
        if (g_race_order[i].racer->info->finished) {
            sprintf(str, "Escaped   %s", g_race_order[i].racer->name);
            RR_textDrawEx(str, x * sx, y * sy, 255, g, b, alpha, 0, 0, 0, 0, FONT_SMALL_2, 0, 1, 1.0f);
            shown++;
            y += 15;
        } else if (g_race_order[i].racer->info->busted) {
            sprintf(str, "Busted    %s", g_race_order[i].racer->name);
            RR_textDrawEx(str, x * sx, y * sy, 255, g, b, alpha, 0, 0, 0, 0, FONT_SMALL_2, 0, 1, 1.0f);
            shown++;
            y += 15;
        } else if (g_race_order[i].racer->info->wrecked) {
            sprintf(str, "Busted    %s", g_race_order[i].racer->name);
            RR_textDrawEx(str, x * sx, y * sy, 255, g, b, alpha, 0, 0, 0, 0, FONT_SMALL_2, 0, 1, 1.0f);
            shown++;
            y += 15;
        } else if (g_race_order[i].racer->info->racing) {
            sprintf(str, "Escaped   %s", g_race_order[i].racer->name);
            RR_textDrawEx(str, x * sx, y * sy, 255, g, b, alpha, 0, 0, 0, 0, FONT_SMALL_2, 0, 1, 1.0f);
            shown++;
            y += 15;
        }
    }
}

// Lists the racers after a race in the modes with a score, the best first: place, score and name, up to 10 lines,
// players in another colour. As in RR_raceResultsDraw room is kept for players further down. The place is the line's
// number; a player in the last line is "Lame".
void RR_scoreResultsDraw(void) {
    char str[40];
    s32 total;
    s32 shown = 0;
    s16 x = 72;
    s16 y = 36;
    u8 alpha = 240;
    s32 players = g_player_count;
    s32 i;
    u8 g;
    u8 b;
    f32 sx;
    f32 sy;

    total = g_racer_count;
    sx = g_screen_width / 320.0f;
    sy = g_screen_height / 240.0f;
    if (total > 10) {
        total = 10;
    }
    for (i = 0; shown < total - players; i++) {
        if (g_score_order[i].racer->is_cpu == 0) {
            players--;
            g = 100;
            b = 0;
        } else {
            g = 255;
            b = 50;
        }
        sprintf(str, "%s   %ld   %s", g_place_names[shown], g_score_order[i].score, g_score_order[i].racer->name);
        RR_textDrawEx(str, x * sx, y * sy, 255, g, b, alpha, 0, 0, 0, 0, FONT_SMALL_2, 0, 1, 1.0f);
        y += 15;
        shown++;
    }
    g = 100;
    b = 0;
    for (; i < g_racer_count; i++) {
        if (g_score_order[i].racer->is_cpu == 0) {
            if (shown == total - 1) {
                sprintf(str, "Lame   %ld   %s", g_score_order[i].score, g_score_order[i].racer->name);
            } else {
                sprintf(str, "%s   %ld   %s", g_place_names[shown], g_score_order[i].score,
                        g_score_order[i].racer->name);
            }
            RR_textDrawEx(str, x * sx, y * sy, 255, g, b, alpha, 0, 0, 0, 0, FONT_SMALL_2, 0, 1, 1.0f);
            y += 15;
            shown++;
        }
    }
}

// Shows the results after the finish, the list that goes with the game mode, until A or Start is pressed. Post hook of
// the finish states.
void RR_raceResultsPost(void) {
    if (g_menu_up == 0) {
        if (g_race.has_score) {
            if (g_race_setup.mode == GAME_MODE_COP) {
                RR_copResultsDraw();
            } else {
                RR_scoreResultsDraw();
            }
        } else {
            RR_raceResultsDraw();
        }
    }
    RR_buttonHintsDraw(NULL, NULL, " CONTINUE");
    if (g_menu_buttons[0] & MENU_BUTTONS_CONTINUE) {
        RR_stateRequest(g_state_links[g_state].next);
    }
}

// Finds who did something most often: the racer whose count of an event (and of event_2, if not 0) is the highest, the
// first one if several have it. Returns the count (0: nobody); who gets the racer's number (-1: nobody), second and
// second_who the count and number of the next one.
// UNUSED: second, second_who (set, but no caller reads them).
s32 RR_statTop(s32 event, s32 event_2, s32 *who, s32 *second, s32 *second_who) {
    s32 i;
    s32 count;
    s32 best = 0;

    *who = -1;
    *second = 0;
    *second_who = -1;
    for (i = 0; i < g_racer_count; i++) {
        if (event_2) {
            count = g_racers[i].events.count[event] + g_racers[i].events.count[event_2];
        } else {
            count = g_racers[i].events.count[event];
        }
        if (count > best) {
            *second = best;
            *second_who = *who;
            best = count;
            *who = i;
        } else if (count > *second) {
            *second = count;
            *second_who = i;
        }
    }
    return best;
}

// Returns 1 until it is the line's turn to appear: line 0 comes 0.3 seconds after the screen, each next one 1.5
// seconds later.
s32 RR_statLineHidden(s32 line) {
    if ((line + 0.2f) * s_stat_line_time < g_state_time) {
        return 0;
    }
    return 1;
}

// Returns 1 the first time a line is shown, so that its sound plays once, and notes it in s_stat_line_shown. Lines
// past the 20th are never new.
s32 RR_statLineIsNew(s32 line) {
    if (line >= STAT_LINES) {
        return 0;
    }
    if (s_stat_line_shown[line] == 0) {
        s_stat_line_shown[line] = 1;
        return 1;
    }
    return 0;
}

// Makes all lines of the statistics new again, before the screen is shown.
void RR_statLinesReset(void) {
    s32 i;

    for (i = 0; i < STAT_LINES; i++) {
        s_stat_line_shown[i] = 0;
    }
}

// A line of the statistics; *y goes on to the next one.
#define DRAW_STAT_LINE(str, font)                                                                \
    RR_textDrawEx(str, *x, *y, g_menu_text_color[0], g_menu_text_color[1], g_menu_text_color[2], \
                  g_menu_text_color[3], 0, 0, 0, 0, font, 0, 1, g_stat_text_scale);              \
    *y += g_stat_text_scale * 24.0f * sy

// Draws the statistics of the mode where the player is a cop: perps busted (the wrecked count too), how many of them
// by him, and how many are still at large. Goes line by line and stops at the first whose turn hasn't come. x is
// scaled to the screen, y goes on to the next line, line counts them.
void RR_statsCopDraw(f32 *x, f32 *y, s32 *line) {
    char str[60];
    s32 count;
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    // ORIGINAL BUG: the caller has already multiplied x by sx. No effect: the screen is 320 wide outside of races, so
    // sx is 1. Meant: only once. The same in RR_statsMultiDraw and RR_statsSoloDraw.
    *x *= sx;
    if (RR_statLineHidden(*line)) {
        return;
    }
    count = g_race.busted + g_race.wrecked;
    if (count > 0) {
        (*line)++;
        sprintf(str, "Perps busted: %ld", count);
        DRAW_STAT_LINE(str, FONT_LARGE);
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    count = g_racers[0].info->score;
    (*line)++;
    if (count > 0) {
        sprintf(str, "You got %ld of them!", count);
    } else {
        sprintf(str, "You did not get any of them.");
    }
    DRAW_STAT_LINE(str, FONT_LARGE);
    if (RR_statLineHidden(*line)) {
        return;
    }
    count = g_race.finished + g_race.racers_left;
    if (count > 0) {
        (*line)++;
        sprintf(str, "Suspects at large: %ld", count);
        DRAW_STAT_LINE(str, FONT_SMALL_2);
    }
    if (count == 0) {
        (*line)++;
        sprintf(str, "You have laid down the law!");
        DRAW_STAT_LINE(str, FONT_SMALL_2);
    }
}

// Draws the statistics of a race with several players: for each of five things (hits, crashes caused, pedestrians,
// blows from cops and to cops) the player who did it most, with a sound when the line is new. Left out if nobody did
// it or a computer rider did it most; "Nothing of interest" if that goes for all. x, y and line as in RR_statsCopDraw.
void RR_statsMultiDraw(f32 *x, f32 *y, s32 *line) {
    char str[60];
    s32 who;
    s32 second;
    s32 second_who;
    s32 count;
    s32 total = 0;
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    *x *= sx;       // ORIGINAL BUG: a second time, see RR_statsCopDraw
    if (RR_statLineHidden(*line)) {
        return;
    }
    count = RR_statTop(RACER_EVENT_HIT, 0, &who, &second, &second_who);
    if (count > 0 && who < g_player_count) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            RR_sfxStatBatteries();
        }
        total += count;
        sprintf(str, "Batteries: %ld by %s", count, g_racers[who].name);
        DRAW_STAT_LINE(str, FONT_LARGE);
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    count = RR_statTop(RACER_EVENT_CRASHED_OTHER, RACER_EVENT_KO, &who, &second, &second_who);
    if (count > 0 && who < g_player_count) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            RR_sfxStatAccidents();
        }
        sprintf(str, "Accidents caused: %ld by %s", count, g_racers[who].name);
        DRAW_STAT_LINE(str, FONT_LARGE);
        total += count;
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    count = RR_statTop(RACER_EVENT_PED_HIT, RACER_EVENT_PED_RUN_OVER, &who, &second, &second_who);
    if (count > 0 && who < g_player_count) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            RR_sfxStatHitAndRuns();
        }
        sprintf(str, "Hit and runs: %ld by %s", count, g_racers[who].name);
        DRAW_STAT_LINE(str, FONT_LARGE);
        total += count;
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    count = RR_statTop(RACER_EVENT_HIT_BY_COP, 0, &who, &second, &second_who);
    if (count > 0 && who < g_player_count) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            RR_sfxStatResisted();
        }
        sprintf(str, "Resisted arrest: %ld by %s", count, g_racers[who].name);
        DRAW_STAT_LINE(str, FONT_LARGE);
        total += count;
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    count = RR_statTop(RACER_EVENT_HIT_COP, 0, &who, &second, &second_who);
    if (count > 0 && who < g_player_count) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            RR_sfxStatAssaulted();
        }
        sprintf(str, "Assaulted officer: %ld by %s", count, g_racers[who].name);
        DRAW_STAT_LINE(str, FONT_LARGE);
        total += count;
    }
    if (total == 0) {
        (*line)++;
        sprintf(str, "Nothing of interest");
        DRAW_STAT_LINE(str, FONT_LARGE);
    }
}

// Draws the statistics of a race with one player: how often he did each of the five things of RR_statsMultiDraw,
// without those he never did, with a sound when a line is new. x, y and line as in RR_statsCopDraw.
void RR_statsSoloDraw(f32 *x, f32 *y, s32 *line) {
    char str[60];
    s32 count;
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    *x *= sx;       // ORIGINAL BUG: a second time, see RR_statsCopDraw
    if (RR_statLineHidden(*line)) {
        return;
    }
    count = g_racers[0].events.count[RACER_EVENT_HIT];
    if (count > 0) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            RR_sfxStatBatteries();
        }
        sprintf(str, "Batteries: %ld", count);
        DRAW_STAT_LINE(str, FONT_LARGE);
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    count = g_racers[0].events.count[RACER_EVENT_CRASHED_OTHER];
    count += g_racers[0].events.count[RACER_EVENT_KO];
    if (count > 0) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            RR_sfxStatAccidents();
        }
        sprintf(str, "Accidents caused: %ld", count);
        DRAW_STAT_LINE(str, FONT_LARGE);
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    count = g_racers[0].events.count[RACER_EVENT_PED_HIT];
    count += g_racers[0].events.count[RACER_EVENT_PED_RUN_OVER];
    if (count > 0) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            RR_sfxStatHitAndRuns();
        }
        sprintf(str, "Hit and runs: %ld", count);
        DRAW_STAT_LINE(str, FONT_LARGE);
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    count = g_racers[0].events.count[RACER_EVENT_HIT_BY_COP];
    if (count > 0) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            RR_sfxStatResisted();
        }
        sprintf(str, "Resisted arrest: %ld", count);
        DRAW_STAT_LINE(str, FONT_LARGE);
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    count = g_racers[0].events.count[RACER_EVENT_HIT_COP];
    if (count > 0) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            RR_sfxStatAssaulted();
        }
        sprintf(str, "Assaulted officer: %ld", count);
        DRAW_STAT_LINE(str, FONT_LARGE);
    }
}

// Draws the awards for the most in the race: "Most wanted", "Punching bag", "Master thief", "Cage rattler",
// "Butterfingers" and "Lightning rod". Each goes to the racer with the highest count, but is only shown if that is a
// player, the count is high enough and there is room above y 200. Names him if there are several players. y and line
// go on as in RR_statsCopDraw.
void RR_statsAwardsDraw(f32 *x, f32 *y, s32 *line) {
    char str[60];
    s32 who;
    s32 second;
    s32 second_who;
    s32 count;
    char *end;
    f32 sy = g_screen_height / 240.0f;

    if (RR_statLineHidden(*line)) {
        return;
    }

    // Most wanted: the most cops knocked out or crashed.
    count = RR_statTop(RACER_EVENT_KO_COP, RACER_EVENT_CRASHED_COP, &who, &second, &second_who);
    if (count > 0 && who < g_player_count && *y < sy * 200.0f) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            RR_sfxStatMostWanted();
        }
        if (count == 1) {
            end = s_stat_end_one;
        } else {
            end = s_stat_end_many;
        }
        if (g_player_count >= 2) {
            sprintf(str, "Most wanted: %s. Crashed %ld cop%s", g_racers[who].name, count, end);
        } else {
            sprintf(str, "Most wanted: Crashed %ld cop%s", count, end);
        }
        DRAW_STAT_LINE(str, FONT_LARGE);
    }
    if (RR_statLineHidden(*line)) {
        return;
    }

    // Punching bag: hit the most often, at least twice.
    count = RR_statTop(RACER_EVENT_WAS_HIT, 0, &who, &second, &second_who);
    if (count > 1 && who < g_player_count && *y < sy * 200.0f) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            RR_sfxStatPunchingBag();
        }
        if (g_player_count >= 2) {
            sprintf(str, "Punching bag: %s. Hit %ld times!", g_racers[who].name, count);
        } else {
            sprintf(str, "Punching bag: Hit %ld times!", count);
        }
        DRAW_STAT_LINE(str, FONT_LARGE);
    }
    if (RR_statLineHidden(*line)) {
        return;
    }

    // Master thief: the most weapons stolen.
    count = RR_statTop(RACER_EVENT_STOLE_WEAPON, 0, &who, &second, &second_who);
    if (count > 0 && who < g_player_count && *y < sy * 200.0f) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            RR_sfxStatWeapons();
        }
        if (count == 1) {
            end = s_stat_end_one;
        } else {
            end = s_stat_end_many;
        }
        if (g_player_count >= 2) {
            sprintf(str, "Master thief: %s. Stole %ld weapon%s", g_racers[who].name, count, end);
        } else {
            sprintf(str, "Master thief: Stole %ld weapon%s", count, end);
        }
        DRAW_STAT_LINE(str, FONT_LARGE);
    }
    if (RR_statLineHidden(*line)) {
        return;
    }

    // Cage rattler: the most cars hit, at least two.
    count = RR_statTop(RACER_EVENT_HIT_VEHICLE, 0, &who, &second, &second_who);
    if (count > 1 && who < g_player_count && *y < sy * 200.0f) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            RR_sfxStatCageRattler();
        }
        if (g_player_count >= 2) {
            sprintf(str, "Cage rattler: %s. Damaged %ld cars!", g_racers[who].name, count);
        } else {
            sprintf(str, "Cage rattler: Damaged %ld cars!", count);
        }
        DRAW_STAT_LINE(str, FONT_LARGE);
    }
    if (RR_statLineHidden(*line)) {
        return;
    }

    // Butterfingers: the most weapons lost.
    count = RR_statTop(RACER_EVENT_LOST_WEAPON, 0, &who, &second, &second_who);
    if (count > 0 && who < g_player_count && *y < sy * 200.0f) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            RR_sfxStatWeapons();
        }
        if (count == 1) {
            end = s_stat_end_one;
        } else {
            end = s_stat_end_many;
        }
        if (g_player_count >= 2) {
            sprintf(str, "Butterfingers: %s. Lost %ld weapon%s", g_racers[who].name, count, end);
        } else {
            sprintf(str, "Butterfingers: Lost %ld weapon%s", count, end);
        }
        DRAW_STAT_LINE(str, FONT_LARGE);
    }
    if (RR_statLineHidden(*line)) {
        return;
    }

    // Lightning rod: stunned the most often, at least twice.
    count = RR_statTop(RACER_EVENT_STUNNED, 0, &who, &second, &second_who);
    if (count > 1 && who < g_player_count && *y < sy * 200.0f) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            RR_sfxStatLightningRod();
        }
        if (g_player_count >= 2) {
            sprintf(str, "Lightning rod: %s. Shocked %ld times!", g_racers[who].name, count);
        } else {
            sprintf(str, "Lightning rod: Shocked %ld times!", count);
        }
        DRAW_STAT_LINE(str, FONT_LARGE);
    }
}

// Draws the statistics screen after a race: the lines for the mode, then the awards (not in cop mode). While it is too
// long for the screen the text shrinks a little each frame. After 0.9 seconds A or Start goes on: single races move on
// to the level's next race, several players go back to the page where the race is picked. Post hook of the statistics
// states.
void RR_statsPost(void) {
    f32 x;
    f32 y;
    s32 line;
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    x = sx * 40.0f;
    y = sy * 55.0f;
    RR_colorPulse(g_pulse_yellow, g_pulse_grey);
    line = 0;
    if (g_race_setup.mode == GAME_MODE_COP) {
        RR_statsCopDraw(&x, &y, &line);
    } else if (g_player_count >= 2) {
        RR_statsMultiDraw(&x, &y, &line);
    } else {
        RR_statsSoloDraw(&x, &y, &line);
    }
    if (g_race_setup.mode != GAME_MODE_COP) {
        RR_statsAwardsDraw(&x, &y, &line);
    }
    // The else is a dead store; it's inferred from the ROM working out g_race_setup's address again below.
    if (y >= sy * 200.0f) {
        g_stat_text_scale -= 0.02f;
    } else {
        sx = 0.0f;
    }
    RR_buttonHintsDraw(NULL, NULL, " CONTINUE");
    if ((g_menu_buttons[0] & MENU_BUTTONS_CONTINUE) && g_state_time > 0.9f) {
        if (g_state == GAME_STATE_SINGLE_STATS && g_race_setup.mode != GAME_MODE_COP) {
            g_race_index = RR_wrapI(g_race_index + 1, 0, g_level_race_counts[g_cur_level] - 1);
        } else if (g_state == GAME_STATE_MULTI_STATS) {
            g_multi_page = MULTI_PAGE_RACE;
        }
        RR_stateRequest(g_state_links[g_state].next);
    }
}

// A single race ended with the bike wrecked: clears the last screen's leftovers and plays the sound. Enter hook of
// GAME_STATE_WRECKED_CARD.
void RR_wreckedCardEnter(void) {
    RR_screenReset();
    RR_sfxWrecked();
}

// A single race ended with the player busted: picks a cop's picture by chance if it isn't known who did it, and plays
// the sound. Enter hook of GAME_STATE_BUSTED_CARD.
void RR_bustedCardEnter(void) {
    RR_screenReset();
    if (g_cop_picture == COP_PICTURE_NONE) {
        g_cop_picture = RR_randI(100) < 50 ? COP_PICTURE_MALE : COP_PICTURE_FEMALE;
    }
    RR_sfxBusted(g_cop_picture);
}

// Does nothing: the state table needs a post hook for GAME_STATE_WRECKED_CARD.
void RR_wreckedCardPost(void) {
}

// Does nothing: the state table needs a post hook for GAME_STATE_BUSTED_CARD.
void RR_bustedCardPost(void) {
}

// Returns the attract mode's track after this one: the next of the 38 tracks of the levels' races, then the first
// again. Also changes to the other of the two cameras.
s32 RR_attractNextTrack(s32 track) {
    g_attract_camera = (g_attract_camera + 1) % 2;
    track++;
    if (track >= LEVEL_TRACKS) {
        track = 0;
    }
    return track;
}

// Loads the attract mode's next race: picks the kind of computer riders from the last track's number (levels 1 to 4 in
// turn), goes on to the next track and starts loading. Enter hook of GAME_STATE_ATTRACT_LOAD.
void RR_attractLoadEnter(void) {
    g_attract_race_type = g_track_index % 4 + PROFILE_TYPE_LEVEL_1;
    g_track_index = g_race_track = RR_attractNextTrack(g_track_index);
    RR_raceLoadEnter();
}

// Does nothing: the state table has an exit hook of its own for GAME_STATE_ATTRACT_FINISH.
void RR_attractFinishExit(void) {
}

// Runs the attract mode's race: draws the pulsing "Press Start" (unless a cheat hides it) and keeps the race's clock;
// 2 seconds after the race is over it goes on. Start, or 500 seconds, leads to the main menu; any other button changes
// to the other camera. Post hook of GAME_STATE_ATTRACT_RACE.
void RR_attractRacePost(void) {
    RR_colorPulse(g_pulse_yellow, g_pulse_grey);
    g_press_start_shown = g_cheats[CHEAT_NO_PRESS_START] == 0;
    if (g_press_start_shown) {
        RR_textDraw("Press Start", 115.0f, 200.0f, g_pulse_color, FONT_SMALL_2, 1.0f);
    }
    if (g_paused == 0) {
        g_race.time += g_frame_dt;
        if (g_race.is_over) {
            g_race.over_time += g_frame_dt;
            if (g_race.over_time > 2.0f) {
                RR_stateRequest(g_state_links[g_state].next);
            }
        } else {
            g_race.is_over = RR_raceIsOver();
        }
    }
    if (g_state_time > 500.0f || (g_menu_buttons[0] & CONTROLLER_BUTTON_START)) {
        RR_stateRequest(GAME_STATE_MAIN_MENU);
        g_menu_cursor = MAIN_MENU_BIG_GAME;
    } else if (g_menu_buttons[0]) {
        g_attract_camera = (g_attract_camera + 1) % 2;
        g_camera_mode[0] = g_attract_camera_modes[g_attract_camera];
    }
}

// Draws "Press Start" on the title screen; also runs in the attract mode's countdown and finish. Start, or 500
// seconds, leads to the main menu. Does nothing while the Controller Pak menu is up (g_intro_skip) or without a
// controller in the first port.
void RR_titlePost(void) {
    if (g_title_frames && g_intro_skip == 0) {
        if (!(g_cont_pattern & 1)) {
            g_title_frames = 0;
        } else {
            RR_colorPulse(g_pulse_yellow, g_pulse_grey);
            RR_textDraw("Press Start", 115.0f, 200.0f, g_pulse_color, FONT_SMALL_2, 1.0f);
            if (g_state_time > 500.0f || (g_menu_buttons[0] & CONTROLLER_BUTTON_START)) {
                RR_stateRequest(GAME_STATE_MAIN_MENU);
                g_menu_cursor = MAIN_MENU_BIG_GAME;
            }
        }
    }
}

// Sets up the attract mode's race and its countdown: only computer riders, no prizes, fixed numbers of cops, vehicles
// and pedestrians per km, and two gangs of the same size. Takes no more racers than there are bikes. Enter hook of
// GAME_STATE_ATTRACT_COUNTDOWN.
void RR_attractRaceEnter(void) {
    s32 i;

    g_pickup_extra = 0;
    g_controller_mask = CONTROLLERS_ALL;
    g_pickup_max += g_pickup_extra;   // inferred: the ROM loads g_pickup_max here and does nothing with it
    g_player_count = 0;
    if (g_noncop_count + g_cop_count > g_bike_pool_size) {
        g_cop_count = g_bike_pool_size - g_noncop_count;
    }
    g_racer_count = g_noncop_count + g_cop_count;
    g_game_mode = GAME_MODE_THRASH;
    g_race_setup.mode = GAME_MODE_THRASH;
    RR_raceTakeRacers();
    g_race_setup.level = LEVEL_1;
    g_race_setup.mode = GAME_MODE_THRASH;
    g_race_setup.track = g_race_track;
    for (i = 0; i < RACE_PRIZES; i++) {
        g_race_setup.prize[i] = 0;
    }
    g_race_setup.type = g_attract_race_type;
    g_speed_class = g_attract_race_type - 1;
    g_race_setup.cops_per_km = 0.175f;
    g_race_setup.traffic_per_km = 3.0f;
    g_race_setup.peds_per_km = 2.0f;
    g_race_setup.count[0] = (g_noncop_count + 1) / 2;
    g_race_setup.count[1] = g_noncop_count / 2;
    g_race_setup.count[2] = 0;
    g_race_setup.count[3] = 0;
    g_race_setup.count[7] = 0;
    g_race_setup.count[RACE_GROUP_COPS] = g_cop_count;
    g_racers[0].gang = GANG_THRASHERS;
    RR_raceGridSetup();
}
