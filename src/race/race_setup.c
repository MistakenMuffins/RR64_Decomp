// The race (0x8006B740 - 0x800721D0). First its setup: takes the racers and puts them on the grid,
// decides how many cops, vehicles, pedestrians and things to pick up there will be, and puts those on
// the road ahead of the leader as the race goes on. Then the state hooks: the race's frame, the
// screens after it, the statistics, the attract mode.
#include "common.h"
#include "bike.h"
#include "body.h"
#include "event.h"
#include "link.h"
#include "load.h"
#include "menu.h"
#include "obj.h"
#include "pad.h"
#include "path.h"
#include "race.h"
#include "racer.h"
#include "road.h"
#include "scenery.h"
#include "sfx.h"
#include "state.h"
#include "text.h"
#include "view.h"

extern s32 g_menu_cursor;
extern f32 g_pulse_yellow[4];
extern f32 g_pulse_grey[4];
extern u8 g_menu_text_color[4];
extern s32 g_game_mode;          // game mode picked in the menus
extern s32 g_multi_page;          // vs. setup page
extern s32 g_cop_picture;          // COP_PICTURE_; NONE: pick one
extern u16 g_pause_camera_adjust;          // the pause menu page adjusts the camera
extern s32 g_racer_skins[];        // per racer
extern u16 g_damage_x2_all;
extern u16 g_damage_x4_all;
extern s32 g_racer_bikes[];        // per racer
extern u16 g_paused;
extern s32 g_controller_mask;
extern s32 s_attract_race_type;
extern s32 g_split_screen;          // view layout
extern s32 g_camera_mode[];        // camera mode per view (index in s_camera_modes)
extern Vec3f g_pack_center;        // middle of the racers
extern f32 s_pack_center_weight;          // weight of g_pack_center so far
extern s32 g_attract_camera;          // index in g_attract_camera_modes
extern s32 g_attract_camera_modes[];
extern Vec4f g_camera_eye_rots[];
extern Vec4f g_camera_look_rots[];
extern u16 g_camera_adjusted[];
extern s32 g_pickup_max;          // most pickups on the road at once (g_pickup_count)
extern s32 g_speed_class;
extern s32 s_level_speed_class[];        // by level
extern s32 g_track_index;
extern s32 g_race_track;
extern u32 g_cop_count;
extern u32 g_noncop_count;          // racers without the cops
extern s32 g_view_racer[];        // racer shown in each view
extern u16 s_press_start_shown;
extern f32 g_opponent_skill;
extern f32 s_police_car_share;          // share of police cars among the vehicles
extern s32 g_level_weapon[][2];     // weapon a player starts with, by speed class and Rider.kind
extern s32 s_traffic_spawned;          // vehicles set up so far
extern s32 s_props_spawned;          // and pedestrians
extern f32 s_stat_line_time;
extern char s_stat_end_one[];       // "."
extern char s_stat_end_many[];       // "s!"
extern s32 g_race_index;
extern s32 s_grid_columns;          // racers side by side on the grid
extern s32 g_level_race_counts[];        // per level
extern char s_player_names[][12];   // "Player 1" ...
extern u16 g_pad_playing[4];       // per controller: takes part
extern u32 g_bike_pool_size;          // Bike and Rider count
extern PathPos s_racer_path_pos[];
extern RacerStatus s_racer_status[];
extern char s_finish_place_text[][40];   // place at the finish, by racer
extern char s_finish_time_text[][40];   // time at the finish, by racer
extern u8 s_stat_line_shown[20];       // lines of the statistics that have been shown
extern RepeatEvent s_pickup_spawns;
extern RepeatEvent s_pedestrian_spawns;
extern RepeatEvent s_cop_spawns;
extern RepeatEvent s_traffic_spawns;
extern Racer g_racers[];
extern u16 g_intro_skip;
extern u8 g_pulse_color[4];
extern s32 g_screen_height;
extern s32 g_screen_width;
extern s32 g_title_frames;

#define FLT_MAX 3.4028235e38f

f32 RR_bezier2LengthRough(Vec2f *a, Vec2f *b, Vec2f *c);
void RR_bezier2Point(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
void RR_bezier2Tangent(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
void RR_bezier2Normal(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
f32 RR_angleWrap(f32 a);
f32 RR_atan2Fast(f32 y, f32 x);
void RR_vec2Copy(Vec2f *src, Vec2f *dst);
void RR_vec3SetXy(Vec2f *src, Vec2f *dst);
void RR_vec2Add(Vec2f *a, Vec2f *b, Vec2f *out);
void RR_vec2Rotate(Vec2f *v, Vec2f *out, f32 angle);
void RR_eulerToQuat(Vec3f *e, Vec4f *q);
f32 RR_minF(f32 a, f32 b);
s32 RR_minI(s32 a, s32 b);
s32 RR_randI(s32 n);
f32 RR_rand01(void);
f32 RR_randF(f32 max);
s32 RR_strCopy(char *dst, char *src);
void RR_instSetLodOffsets(Vec4f *pos);
void RR_objInit(Obj *o);
void RR_riderInit(Rider *r, s32 model, s32 a2);
void RR_riderReset(Rider *r);
void RR_bikeRiderGetOn(Bike *k, Rider *r);
void RR_bikeInit(Bike *k, s32 idx, s32 kind);
void RR_bikeReset(Bike *k);
void RR_racerControlsAtStart(Racer *p, u16 *pressed, u16 *held, f32 *throttle, f32 *brake, Vec3f *steer);
void RR_racerControlsWaitForPlayer(Racer *p, u16 *pressed, u16 *held, f32 *throttle, f32 *brake, Vec3f *steer);
void RR_racerNoControls(Racer *p, u16 *pressed, u16 *held, f32 *throttle, f32 *brake, Vec3f *steer);
void RR_bikeApplyControls(Racer *p, u16 pressed, u16 held, f32 throttle, f32 brake, Vec3f *steer);
void RR_bikePlace(Bike *k, Vec2f *pos, f32 yaw, f32 speed);
Bike *RR_bikeAlloc(void);
Rider *RR_riderAlloc(void);
Prop *RR_propAlloc(void);
Traffic *RR_trafficAlloc(void);
void RR_instAddBike(Bike *o, s32 arg1, u32 kind);
void RR_instAddRider(Rider *o, s32 arg1, s32 a2, u32 kind);
void RR_instAddProp(Prop *o, s32 arg1);
void RR_instAddTraffic(Traffic *o, s32 arg1);
Link *RR_linkAlloc(void);
void RR_instAddPickup(Link *o, SpawnPoint *p);
void RR_cpuDrive(Racer *r);
s32 RR_pathSegOfNode(Racer *r, s32 seg);
s32 RR_pathCross(Racer *unused, Vec2f *p, s32 *idx, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir);
void RR_cpuWaitControls(Racer *r, u16 *a, u16 *b, f32 *c, f32 *d, Vec3f *v);
void RR_racerPathInit(Racer *r, Vec3f *start);
void RR_racerPathReset(Racer *r);
void RR_cpuInit(Racer *r, Vec3f *start);
void RR_cpuReset(Racer *r);
void RR_cpuPickRiders(RaceSetup *s, f32 a, f32 b, f32 c, s32 n);
void RR_racerPickProfile(Racer *r, s32 type);
void RR_eventMessageOn(RacerEvents *e, s32 view);
void RR_racerEventsClear(RacerEvents *e);
void RR_racerInfoPlaceAt(f32 dist, PathNode *nodes, RacerInfo *info, s32 *node, f32 *t);
f32 RR_racerInfoAdvance(PathNode *nodes, RacerInfo *info, s32 node, f32 t);
void RR_racerInfoReset(RacerInfo *info);
f32 RR_racerInfoDist(RacerInfo *info);
void RR_racePlayersTake(void);
s32 sprintf(char *buf, const char *fmt, ...);
s32 RR_wrapI(s32 x, s32 lo, s32 hi);
void RR_colorPulse(f32 *a, f32 *b);
void RR_buttonHintsDraw(char *a, char *b, char *c);
void RR_stateRequest(s32 state);
void RR_cameraButtons(void);
void RR_racerControlsRollOut(Racer *p, u16 *pressed, u16 *held, f32 *throttle, f32 *brake, Vec3f *steer);
void RR_racerRunControls(Racer *r);
void RR_racerSoundsOnly(Racer *r);
void RR_sfxStatBatteries(void);
void RR_sfxStatAccidents(void);
void RR_sfxStatHitAndRuns(void);
void RR_sfxStatResisted(void);
void RR_sfxStatAssaulted(void);
void RR_sfxStatMostWanted(void);
void RR_sfxStatPunchingBag(void);
void RR_sfxStatWeapons(void);
void RR_sfxStatCageRattler(void);
void RR_sfxStatLightningRod(void);
void RR_racerEventAdd(RacerEvents *e, s32 event, char *name, s32 kind);
void RR_racerWayBack(Racer *p);
void RR_racerWayAhead(Racer *p);
void RR_raceLoadEnter(void);
s32 RR_raceIsOver(void);
u16 RR_pauseUpdate(void);

// Puts a racer (a cop) at the edge of the road at a distance along the track. Returns 0 if the
// path node there won't do (its type and flags; see RR_roadSpotFind).
s32 RR_racerPlaceRoadside(Racer *r, f32 dist) {
    Vec2f pos;
    Vec2f tan;
    Vec2f norm;
    Vec2f out;
    s32 node;
    f32 t;
    Rider *rd = r->rider;
    PathPos *f0 = r->path;
    Bike *bk = r->bike;
    RacerStatus *ec = r->status;
    RacerInfo *info = r->info;
    PathNode *a;
    PathNode *b;
    PathNode *c;
    f32 w;

    RR_riderReset(rd);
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
    a = &g_path_nodes[node];
    b = &g_path_nodes[node + 2];
    c = &g_path_nodes[node + 1];
    RR_bezier2Point(&a->pos, &b->pos, &c->pos, &pos, t);
    RR_bezier2Tangent(&a->pos, &b->pos, &c->pos, &tan, t);
    RR_bezier2Normal(&a->pos, &b->pos, &c->pos, &norm, t);
    w = g_path_nodes[node].right_width * 0.15f + 0.5f;
    pos.x -= w * norm.x;
    pos.y -= w * norm.y;
    RR_bikeReset(bk);
    RR_bikePlace(bk, &pos, RR_angleWrap(RR_angleWrap(RR_atan2Fast(tan.y, tan.x)) + 0.17453292f), 0.0f);
    RR_bikeRiderGetOn(bk, rd);
    if (r->is_cpu) {
        RR_cpuReset(r);
    }
    RR_racerPathReset(r);
    ec->node = info->node;
    f0->seg = RR_pathSegOfNode(r, info->node);
    RR_pathCross(r, (Vec2f *)&bk->body.pos, &f0->seg, &f0->offset, &f0->t, &out, &f0->normal);
    return 1;
}

// Finds the place at a distance along the track; is it on an ordinary road?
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

// Puts a vehicle on the road at a path node, in the lane that goes its way.
void RR_trafficPlace(Traffic *car, s32 node, f32 t) {
    RacerInfo info;
    Vec2f pos;
    Vec2f tan;
    Vec2f norm;
    PathNode *a;
    PathNode *b;
    PathNode *c;

    RR_racerInfoReset(&info);
    RR_racerInfoAdvance(g_path_nodes, &info, node, t);
    a = &g_path_nodes[node];
    b = &g_path_nodes[node + 2];
    c = &g_path_nodes[node + 1];
    RR_bezier2Point(&a->pos, &b->pos, &c->pos, &pos, t);
    RR_bezier2Tangent(&a->pos, &b->pos, &c->pos, &tan, t);
    RR_bezier2Normal(&a->pos, &b->pos, &c->pos, &norm, t);
    car->node = info.node;
    car->t = info.t;
    car->node_length = info.node_length;
    car->node_dist = info.node_dist;
    car->dist = info.node_dist + info.t * info.node_length;
    g_traffic_order[g_traffic_count] = car;
    car->index = g_traffic_count++;
    g_police_car_count++;
    car->dir = 1.0f;
    if (car->kind != TRAFFIC_KIND_POLICE_CAR && RR_randI(100) < 50) {
        car->dir = -1.0f;
        tan.x = -tan.x;
        tan.y = -tan.y;
    }
    pos.x -= norm.x * 2.75f * car->dir;
    pos.y -= norm.y * 2.75f * car->dir;
    RR_trafficPlaceAt(car, &pos, &tan);
}

// Puts a pedestrian beside the road, on either side or (1 in 5) in the middle.
void RR_propPlace(Prop *p, f32 dist) {
    RacerInfo info;
    Vec2f pos;
    Vec2f tan;
    Vec2f norm;
    s32 node;
    f32 t;
    PathNode *a;
    PathNode *b;
    PathNode *c;
    s32 r;
    f32 w;
    f32 yaw;

    RR_racerInfoReset(&info);
    RR_racerInfoPlaceAt(dist, g_path_nodes, &info, &node, &t);
    a = &g_path_nodes[node];
    b = &g_path_nodes[node + 2];
    c = &g_path_nodes[node + 1];
    RR_bezier2Point(&a->pos, &b->pos, &c->pos, &pos, t);
    RR_bezier2Tangent(&a->pos, &b->pos, &c->pos, &tan, t);
    RR_bezier2Normal(&a->pos, &b->pos, &c->pos, &norm, t);
    // from here on dist is the side of the road
    r = RR_randI(100);
    if (r < 40) {
        w = g_path_nodes[node + 1].right_width * 0.15f +
            RR_minF(0.5f, (g_path_nodes[node + 1].right_shoulder & PATH_SHOULDER_INNER_MASK) * 0.3f * 0.5f);
        dist = 1.0f;
        p->start_state = PROP_STATE_WALKING;
    } else if (r < 80) {
        w = g_path_nodes[node + 1].left_width * 0.15f +
            RR_minF(0.5f, (g_path_nodes[node + 1].left_shoulder & PATH_SHOULDER_INNER_MASK) * 0.3f * 0.5f);
        dist = -1.0f;
        p->start_state = PROP_STATE_WALKING;
    } else {
        dist = 1.0f;
        w = 0.0f;
        p->start_state = PROP_STATE_WALKING;
    }
    pos.x -= dist * w * norm.x;
    pos.y -= dist * w * norm.y;
    yaw = RR_angleWrap(RR_atan2Fast(tan.y, tan.x));
    RR_vec3SetXy(&tan, (Vec2f *)&p->road_dir);
    p->road_dir.z = 0.0f;
    RR_vec3SetXy(&pos, (Vec2f *)&p->home_pos);
    p->home_pos.z = 0.0f;
    RR_vec3Copy(&p->home_pos, &p->body.pos);
    p->body.euler.z = yaw;
}

// Puts the first cop that isn't out on the road, or has been off the bike for a while, at a
// distance along the track.
void RR_copSpawn(f32 dist) {
    s32 i;

    for (i = 0; i < g_racer_count; i++) {
        if (g_racers[i].gang == GANG_COPS &&
            (!g_racers[i].active || (g_racers[i].bike->tumbling && g_racers[i].bike->crash_timer > 5.0f))) {
            if (RR_racerPlaceRoadside(&g_racers[i], dist)) {
                g_racers[i].filter_controls = RR_racerControlsWaitForPlayer;
                g_racers[i].bike->engine_off = 1;
                g_racers[i].active = 1;
            }
            return;
        }
    }
}

// Puts a vehicle on the road at a distance along the track, if there's room for one more.
void RR_trafficSpawn(f32 dist) {
    s32 node;
    f32 t;
    Traffic *car;
    s32 police;

    if (dist > g_race.path_length - 100.0f || g_traffic_count == 20) {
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

// Puts a pedestrian at a distance along the track.
void RR_propSpawn(f32 dist) {
    Prop *p = RR_propAlloc();

    if (p != NULL) {
        RR_propInit(p, s_props_spawned++, 0);
        RR_instAddProp(p, 0);
        RR_propPlace(p, dist);
        p->can_be_hit = 1;
    }
}

// Picks a place on the road at a distance along the track, a little above the ground.
void RR_pickupSpot(Vec3f *out, f32 dist) {
    RacerInfo info;
    Vec2f pos;
    Vec2f norm;
    Obj o;
    s32 node;
    f32 t;
    PathNode *a;
    PathNode *b;
    PathNode *c;
    f32 w;

    RR_racerInfoReset(&info);
    RR_racerInfoPlaceAt(dist, g_path_nodes, &info, &node, &t);
    a = &g_path_nodes[node];
    b = &g_path_nodes[node + 2];
    c = &g_path_nodes[node + 1];
    RR_bezier2Point(&a->pos, &b->pos, &c->pos, &pos, t);
    RR_bezier2Normal(&a->pos, &b->pos, &c->pos, &norm, t);
    w = RR_randF(11.0f) - 5.5f;
    pos.x += w * norm.x;
    pos.y += w * norm.y;
    RR_objInit(&o);
    o.x = pos.x * 4.0f;
    o.y = pos.y * 4.0f;
    o.z = -1000.0f;
    RR_objUpdateGround(&o);
    out->x = pos.x;
    out->y = pos.y;
    out->z = o.z * 0.25f + 1.0f;
}

// Puts up one more thing to pick up at a distance along the track.
void RR_pickupSpawn(f32 dist) {
    SpawnPoint p;

    if (g_pickup_count < g_pickup_max) {
        RR_pickupSpot(&p.pos, dist);
        if (g_damage_x4_all) {
            p.kind = RR_randI(14) + PICKUP_REPAIR;
        } else if (g_damage_x2_all) {
            p.kind = RR_randI(15) + PICKUP_QUAD_DAMAGE;
        } else {
            p.kind = RR_randI(16) + PICKUP_DOUBLE_DAMAGE;
            if (p.kind == (f32)PICKUP_REPAIR && g_race_setup.mode - GAME_MODE_PED_HUNT < 4) {
                p.kind = (f32)PICKUP_QUAD_DAMAGE;
            }
        }
        RR_instAddPickup(RR_linkAlloc(), &p);
        g_pickup_count++;
    }
}

// Divides the racers over the grid's columns.
#define GRID_COLUMNS(n)                                                                            \
    if (s_grid_columns == 2) {                                                                     \
        g_race_setup.count[0] = ((n) + 1) / 2;                                                     \
        g_race_setup.count[1] = (n) / 2;                                                           \
        g_race_setup.count[2] = 0;                                                                 \
        g_race_setup.count[3] = 0;                                                                 \
    } else if (s_grid_columns == 3) {                                                              \
        g_race_setup.count[0] = ((n) + 2) / 3;                                                     \
        g_race_setup.count[1] = ((n) + 1) / 3;                                                     \
        g_race_setup.count[2] = 0;                                                                 \
        g_race_setup.count[3] = (n) / 3;                                                           \
    } else if (s_grid_columns == 4) {                                                              \
        g_race_setup.count[0] = ((n) + 3) / 4;                                                     \
        g_race_setup.count[1] = ((n) + 2) / 4;                                                     \
        g_race_setup.count[2] = ((n) + 1) / 4;                                                     \
        g_race_setup.count[3] = (n) / 4;                                                           \
    }                                                                                              \
    g_race_setup.count[6] = g_cop_count;                                                           \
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

// Sets up a race for one player.
void RR_raceSetupSingle(void) {
    s32 i;
    s32 n;

    g_pickup_extra = 0;
    if (g_race_setup.mode == GAME_MODE_COP) {
        g_pickup_extra = 3;
        g_pickup_max += 3;
    }
    g_controller_mask = 15;
    g_player_count = 1;
    g_racer_count = g_noncop_count + g_cop_count;
    g_race_setup.level = g_speed_class = s_level_speed_class[g_cur_level];
    RR_raceTakeRacers();
    RR_cameraResetModes();
    RR_strCopy(g_racers[0].name, "Player 1");
    for (i = 0; i < 8; i++) {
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
    n = g_noncop_count;
    GRID_COLUMNS(n);
    GANG_BY_BIKE(g_racers[0]);
    RR_raceGridSetup();
}

// Fills in the players that take part, and with three of them who the fourth view shows.
void RR_racePlayersTake(void) {
    s32 i;
    s32 j;
    s32 n = 0;

    for (i = 0; i < 4; i++) {
        if (g_pad_playing[i]) {
            g_racers[n].bike_kind = g_racer_bikes[i];
            g_racers[n].skin = g_racer_skins[i];
            g_racers[n].port = i;
            RR_strCopy(g_racers[n].name, s_player_names[i]);
            n++;
        }
    }
    if (g_player_count == 3) {
        for (i = 0; i < 4; i++) {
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

// Sets up a race for several players.
void RR_raceSetupMulti(void) {
    s32 i;
    s32 n;
    f32 len;

    n = g_noncop_count < g_player_count ? g_player_count : g_noncop_count;
    g_pickup_extra = 3;
    g_pickup_max += 3;
    g_controller_mask = 15;
    g_racer_count = n + g_cop_count;
    RR_raceTakeRacers();
    RR_racePlayersTake();
    RR_cameraResetModes();
    g_race_setup.mode = g_game_mode;
    g_race_setup.level = g_speed_class = s_level_speed_class[g_cur_level];
    g_race_setup.type = g_race_setup.level + 1;
    for (i = 0; i < 8; i++) {
        g_race_setup.prize[i] = 0;
    }
    GRID_COLUMNS(n);
    for (i = 0; i < g_player_count; i++) {
        GANG_BY_BIKE(g_racers[i]);
    }
    RR_raceGridSetup();
    len = RR_bezier2LengthRough(&g_path_nodes[0].pos, &g_path_nodes[2].pos, &g_path_nodes[1].pos);
    if (g_race_setup.mode == GAME_MODE_PED_HUNT) {
        RR_propSpawn(len + 20.0f);
        RR_propSpawn(len + 21.0f);
        RR_propSpawn(len + 22.0f);
        RR_propSpawn(len + 23.0f);
    }
}

// Takes a rider and a bike for every racer and clears the racers left over.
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
        g_racers[i].info = &s_racer_info[i];
        g_racers[i].path = &s_racer_path_pos[i];
        g_racers[i].status = &s_racer_status[i];
        g_racers[i].race_time = 0;
        RR_racerEventsClear(&g_racers[i].events);
        if ((i <= 0 || !g_racers[i].is_cpu) && i < 2) {
            RR_eventMessageOn(&g_racers[i].events, i);
        }
        g_racers[i].apply_controls = RR_bikeApplyControls;
        g_racers[i].unk114 = 0;
    }
    if (g_split_screen < SPLIT_SCREEN_4_VIEWS) {
        g_racers[3].view = -1;
        g_racers[2].view = -1;
        if (g_split_screen <= SPLIT_SCREEN_1_VIEW) {
            g_racers[1].view = -1;
        }
    }
    for (i = g_racer_count; i < 14; i++) {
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
#define ADD_EVENT(list, when, what, where, val)                                                    \
    e = RR_eventAlloc();                                                                           \
    e->kind = what;                                                                                \
    e->time = when;                                                                                \
    e->target = where;                                                                             \
    e->arg.val;                                                                                    \
    list = RR_eventInsert(e, list)

#define EVENTS_RESET()                                                                             \
    RR_eventPoolReset();                                                                           \
    g_time_events = RR_eventListInit();                                                            \
    s_leader_events = RR_eventListInit();                                                          \
    s_front_events = RR_eventListInit()

// Picks the computer racers, resets everybody's standing, puts the racers on the grid and starts
// the countdown.
void RR_raceGridSetup(void) {
    Event *e;
    Vec3f start;
    Vec3f look;
    Vec3f eye;
    Vec2f place;
    Vec2f pos;
    Vec4f view;
    s32 i;
    s32 j;
    s32 front;
    s32 back;

    view.x = view.y = 5.0f;
    view.z = view.w = 0.0f;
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
    RR_instSetLodOffsets(&view);
    g_countdown = -1;
    RR_cpuPickRiders(&g_race_setup, g_opponent_skill - 0.5f, g_opponent_skill + 0.5f, 1.0f, 2);
    for (i = 0; i < g_racer_count && i < 4; i++) {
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
    for (i = 0; i < g_racer_count; i++) {
        s_racer_info[i].is_it = 0;
        s_racer_info[i].score = 0;
        if (g_racers[i].gang == GANG_COPS) {
            if (g_racers[i].is_cpu) {
                g_racers[i].active = 0;
            }
            s_racer_info[i].racing = 0;
            s_racer_info[i].is_cop = 1;
            g_race.cops++;
        } else {
            g_race.racers_left++;
            if (!g_racers[i].is_cpu) {
                g_race.players_left++;
            }
            s_racer_info[i].racing = 1;
            s_racer_info[i].is_cop = 0;
        }
        g_score_order[i].racer = &g_racers[i];
        g_score_order[i].score = 0;
        g_race_order[i].racer = &g_racers[i];
        if (i < g_racer_count) {
            g_race_order[i].dist = (i / 3) * -3.25f;
        } else {
            g_race_order[i].dist = -999.0f;
        }
        RR_racerInfoReset(&s_racer_info[i]);
    }
    g_last_finish_time = -1.0f;
    g_damage_x4_all = g_cheats[CHEAT_QUAD_DAMAGE];
    if (g_race_setup.mode == GAME_MODE_TAG) {
        s_racer_info[RR_randI(g_racer_count)].is_it = 1;
        g_damage_x4_all = 1;
    } else if (g_race_setup.mode == GAME_MODE_COP) {
        s_racer_info[0].score = 0;
    }
    for (i = 0; i < 20; i++) {
        g_traffic_order[i] = NULL;
    }
    front = 0;
    back = g_race.racers_left - 1;
    if (g_race_setup.mode == GAME_MODE_COP) {
        back = g_race.racers_left;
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
                    for (j = 0; j < 15; j++) {
                        g_racers[i].bike->weapon_count[j] = RR_minI(1, g_player_info.weapon_count[j]);
                    }
                    g_racers[i].rider->weapon_selected = WEAPON_SPIKED_CLUB;
                } else {
                    for (j = 0; j < 15; j++) {
                        g_racers[i].bike->weapon_count[j] = g_player_info.weapon_count[j];
                    }
                    if (g_racers[i].bike->weapon_count[g_player_info.weapon] > 0) {
                        g_racers[i].rider->weapon_selected = g_player_info.weapon;
                    } else {
                        g_racers[i].rider->weapon_selected = WEAPON_HANDS;
                    }
                }
            } else if (g_cheats[CHEAT_ALL_WEAPONS]) {
                for (j = 0; j < 15; j++) {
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
                place.x = (front / 3) * -7.0f;
                place.y = 2.5f - (front % 3) * 2.5f;
                front++;
            } else {
                place.x = (back / 3) * -7.0f;
                place.y = 2.5f - (back % 3) * 2.5f;
                back--;
            }
        }
        if (g_race.reverse) {
            RR_vec2Copy((Vec2f *)&g_race.route->finish, (Vec2f *)&start);
            start.z = RR_angleWrap(g_race.route->finish.z + PI);
        } else {
            RR_vec2Copy((Vec2f *)&g_race.route->start, (Vec2f *)&start);
            start.z = g_race.route->start.z;
        }
        RR_vec2Rotate(&place, &place, start.z);
        RR_vec2Add((Vec2f *)&start, &place, &pos);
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
    EVENTS_RESET();
    ADD_EVENT(g_time_events, 0.01f, EVENT_KIND_SET_S32, &g_countdown, i = 0);
    ADD_EVENT(g_time_events, 2 * 0.85f, EVENT_KIND_SET_S32, &g_countdown, i = 2);
    ADD_EVENT(g_time_events, 0.85f, EVENT_KIND_SET_S32, &g_countdown, i = 1);
    ADD_EVENT(g_time_events, 3 * 0.85f, EVENT_KIND_SET_S32, &g_countdown, i = 3);
    ADD_EVENT(g_time_events, 3 * 0.85f, EVENT_KIND_CALL_S32, RR_stateSetNext, i = g_state_links[g_state].next);
}

// Keeps the weapons the player has at the end of a race.
void RR_raceKeepWeapons(void) {
    s32 i;

    g_player_info.weapon = g_racers[0].rider->weapon_selected;
    for (i = 0; i < 15; i++) {
        g_player_info.weapon_count[i] = g_racers[0].bike->weapon_count[i];
    }
}

// Has func(dist) called n times over the length of the race; never, if n is 0. The event's time is
// a distance along the track.
#define REPEAT(ev, n, first, func, spread, dist)                                                   \
    if (n) {                                                                                       \
        ev.step = g_race.path_length / (n + 1);                                                    \
        ev.count = 0;                                                                              \
        ev.max = 1000;                                                                             \
        ev.event.kind = EVENT_KIND_CALL_F32;                                                       \
        ev.event.time = RR_randF(spread) + first;                                                  \
        ev.event.target = func;                                                                    \
        ev.event.arg.f = dist;                                                                     \
    } else {                                                                                       \
        REPEAT_NEVER(ev);                                                                          \
    }

#define REPEAT_NEVER(ev)                                                                           \
    ev.step = 0.0f;                                                                                \
    ev.count = 0;                                                                                  \
    ev.max = 0;                                                                                    \
    ev.event.time = FLT_MAX

// The race starts: gives the players their controls and works out where cops, vehicles,
// pedestrians and things to pick up will appear.
void RR_raceStart(void) {
    Event *e;
    Vec4f view;
    s32 i;
    u32 cars;
    u32 people;
    u32 cops;

    view.x = view.y = view.z = view.w = 0.0f;
    RR_instSetLodOffsets(&view);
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
    for (i = 0; i < 20; i++) {
        g_traffic_order[i] = NULL;
    }
    g_traffic_count = 0;
    g_police_car_count = 0;
    if (cars) {
        s_police_car_share = g_race_setup.cops_per_km * 0.25f / (g_race_setup.traffic_per_km + g_race_setup.cops_per_km * 0.25f);
    }
    REPEAT(s_traffic_spawns, cars, 400.0f, RR_trafficSpawn, 200.0f, 350.0f);
    ADD_EVENT(g_time_events, 1.5f, EVENT_KIND_SET_S32, &g_countdown, i = -1);
}

// A state that goes on to the next one after 4 seconds.
void RR_attractFinishEnter(void) {
    Event *e;
    Vec4f view;

    view.x = view.y = 5.0f;
    view.z = view.w = 0.0f;
    RR_instSetLodOffsets(&view);
    EVENTS_RESET();
    ADD_EVENT(g_time_events, 4.0f, EVENT_KIND_CALL_S32, RR_stateSetNext, i = g_state_links[g_state].next);
}

// The end of the race: stops the events and changes the cameras.
void RR_raceFinish(void) {
    Vec4f view;
    s32 i;

    EVENTS_RESET();
    view.x = view.y = 5.0f;
    view.z = view.w = 0.0f;
    RR_instSetLodOffsets(&view);
    if (g_race_setup.mode == GAME_MODE_COP) {
        g_racers[0].filter_controls = RR_racerNoControls;
    }
    for (i = 0; i < g_racer_count; i++) {
        if (g_racers[i].view >= 0) {
            g_camera_mode[g_racers[i].view] = CAMERA_MODE_ORBIT;
        }
    }
}

// A state that goes on to the next one after 10 seconds.
void RR_stateWait10Enter(void) {
    Event *e;
    Vec4f view;

    view.x = view.y = 5.0f;
    view.z = view.w = 0.0f;
    RR_instSetLodOffsets(&view);
    ADD_EVENT(g_time_events, 10.0f, EVENT_KIND_CALL_S32, RR_stateSetNext, i = g_state_links[g_state].next);
}

// Closes the gaps in the list of vehicles, counts them and sorts them, the furthest first.
void RR_trafficSort(void) {
    Traffic **list = g_traffic_order;
    s32 i;
    s32 j;
    s32 swaps;
    Traffic *car;
    Traffic *a;
    Traffic *b;

    g_police_car_count = 0;
    g_traffic_count = 0;
    for (i = 0; i < 20; i++) {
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
            a = list[j];
            b = list[j + 1];
            if (a->dist < b->dist) {
                list[j + 1] = a;
                a->index = j + 1;
                list[j] = b;
                b->index = j;
                swaps++;
            }
        }
    }
}

// Sorts the racers by score, the best first.
void RR_scoreSort(void) {
    s32 i;
    s32 j;
    s32 n;
    s32 swaps;
    Racer *r;
    s32 score;

    n = g_racer_count;
    if (g_race.is_over) {
        return;
    }
    for (i = 0; i < n; i++) {
        g_score_order[i].score = g_score_order[i].racer->info->score;
    }
    swaps = 1;
    for (i = 0; swaps > 0 && i < n - 1; i++) {
        swaps = 0;
        for (j = n - 2; j >= i; j--) {
            if (g_score_order[j].score < g_score_order[j + 1].score) {
                r = g_score_order[j + 1].racer;
                score = g_score_order[j + 1].score;
                g_score_order[j + 1].racer = g_score_order[j].racer;
                g_score_order[j + 1].score = g_score_order[j].score;
                g_score_order[j].racer = r;
                g_score_order[j].score = score;
                swaps++;
            }
        }
    }
}

// Runs the race for a frame: the racers' order, the events that are due, who has finished.
void RR_raceTick(void) {
    char str[40];
    s32 cheaters;
    s32 count;
    Racer *racers = g_racers;
    s32 n = g_racer_count;
    TrackPos *order = g_race_order;
    s32 i;
    s32 j;
    s32 k;
    s32 swaps;
    s32 finished;
    s32 place;
    f32 dist;
    RacerInfo *info;
    Racer *r;

    count = RR_minI(4, n);
    RR_trafficSort();
    if (g_race.has_score) {
        RR_scoreSort();
    }
    for (i = 0; i < n; i++) {
        order[i].dist = RR_racerInfoDist(order[i].racer->info);
    }
    RR_vec3Zero(&g_pack_center);
    s_pack_center_weight = 0.0f;
    for (i = 0; i < g_racer_count; i++) {
        if (!(racers[i].info->busted || racers[i].info->wrecked) && racers[i].active) {
            RR_vec3Scale(&g_pack_center, &g_pack_center, s_pack_center_weight);
            RR_vec3Add(&g_pack_center, &racers[i].bike->body.pos, &g_pack_center);
            s_pack_center_weight += 1.0f;
            if (racers[i].info->racing) {
                RR_vec3Add(&g_pack_center, &racers[i].bike->body.pos, &g_pack_center);
                s_pack_center_weight += 1.0f;
            }
            RR_vec3Scale(&g_pack_center, &g_pack_center, 1.0f / s_pack_center_weight);
        }
    }
    swaps = 1;
    for (i = 0; swaps > 0 && i < n - 1; i++) {
        swaps = 0;
        for (j = n - 2; j >= i; j--) {
            if (order[j].dist < order[j + 1].dist && order[j].racer->info->finished == 0) {
                r = order[j + 1].racer;
                dist = order[j + 1].dist;
                order[j + 1].racer = order[j].racer;
                order[j + 1].dist = order[j].dist;
                order[j].racer = r;
                order[j].dist = dist;
                swaps++;
            }
        }
    }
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
    for (i = 0; i < 4; i++) {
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
    finished = 0;
    cheaters = 0;
    for (i = 0; i < n; i++) {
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
    for (i = 0; i < n; i++) {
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
            if (n > 1) {
                info->behind_gap = order[1].dist - order[0].dist;
                info->behind = order[1].racer;
                info->nearest_gap = info->behind_gap;
                info->nearest = info->behind;
            } else {
                info->behind_gap = 3.40282347e+38f;
                info->behind = NULL;
                info->nearest_gap = 3.40282347e+38f;
                info->nearest = NULL;
            }
        } else if (i == n - 1) {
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
        if (info->racing) {
            finished++;
            if (g_race.is_over || (order[i].dist >= g_race.finish_dist && info->lap > g_race.laps)) {
                f32 t;
                f32 time;

                info->finished = 1;
                info->racing = 0;
                if (order[i].racer->bike->tumbling && place < 3) {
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
                info->pose = -1;
                if (g_player_count >= 2) {
                    if (g_race.finished == 1 || g_race.players_left == g_player_count - 1) {
                        info->pose = 1;
                    }
                } else if (info->order < 2) {
                    info->pose = RR_randI(2) + 1;
                }
                if (g_race.finished >= 2 && g_race.racers_left == 0) {
                    info->pose = RR_randI(2) + 4;
                    sprintf(s_finish_place_text[order[i].racer->id], "%s", g_place_names[13]);
                } else {
                    if (g_race.racers_left == 1 && g_race.finished >= 6) {
                        info->pose = RR_randI(2) + 4;
                    }
                    sprintf(s_finish_place_text[order[i].racer->id], "%s", g_place_names[order[i].racer->info->place]);
                }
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
    if (g_race.has_finish == 0) {
        g_race.leader = 0;
        for (i = 0; i < count; i++) {
            k = (i + 1) % count;
            dist = order[racers[k].info->order].dist - order[racers[i].info->order].dist;
            if (dist < 0.0f) {
                dist += g_race.path_length;
            }
            if (dist > g_race.path_length * 0.23f) {
                g_race.leader = racers[i].info->order;
                break;
            }
        }
        for (i = 0; i < g_racer_count; i++) {
            k = (g_race.leader + i) % g_racer_count;
            dist = order[k].dist - order[g_race.leader].dist;
            if (dist < 0.0f) {
                dist += g_race.path_length;
            }
            if (dist < g_race.path_length * 0.23f) {
                g_race.front = k;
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

// Lists the racers after a race, the players' lines brighter; past the end of the list only players.
void RR_raceResultsDraw(void) {
    char str[40];
    s32 total;
    s32 n = 0;
    s16 x = 72;
    s16 y = 36;
    u8 a = 240;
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
        n = i = 0;
    }
    i = 0;
    while (n < total - players) {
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
                n++;
            } else {
                sprintf(str, "%s   %s   %s", g_place_names[n], s_finish_time_text[g_race_order[i].racer->id],
                        g_race_order[i].racer->name);
                n++;
            }
            RR_textDrawEx(str, x * sx, y * sy, 255, g, b, a, 0, 0, 0, 0, FONT_SMALL_2, 0, 1, 1.0f);
            y += 15;
        } else if (g_race_order[i].racer->info->busted) {
            sprintf(str, "Busted    %s", g_race_order[i].racer->name);
            RR_textDrawEx(str, x * sx, y * sy, 255, g, b, a, 0, 0, 0, 0, FONT_SMALL_2, 0, 1, 1.0f);
            n++;
            y += 15;
        } else if (g_race_order[i].racer->info->wrecked) {
            sprintf(str, "Wrecked   %s", g_race_order[i].racer->name);
            RR_textDrawEx(str, x * sx, y * sy, 255, g, b, a, 0, 0, 0, 0, FONT_SMALL_2, 0, 1, 1.0f);
            n++;
            y += 15;
        } else if (g_race_order[i].racer->info->racing) {
            sprintf(str, "Missing   %s", g_race_order[i].racer->name);
            RR_textDrawEx(str, x * sx, y * sy, 255, g, b, a, 0, 0, 0, 0, FONT_SMALL_2, 0, 1, 1.0f);
            n++;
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
                RR_textDrawEx(str, x * sx, y * sy, 255, g, b, a, 0, 0, 0, 0, FONT_SMALL_2, 0, 1, 1.0f);
                y += 15;
            } else if (g_race_order[i].racer->info->busted) {
                sprintf(str, "Busted    %s", g_race_order[i].racer->name);
                RR_textDrawEx(str, x * sx, y * sy, 255, g, b, a, 0, 0, 0, 0, FONT_SMALL_2, 0, 1, 1.0f);
                y += 15;
            } else if (g_race_order[i].racer->info->wrecked) {
                sprintf(str, "Wrecked   %s", g_race_order[i].racer->name);
                RR_textDrawEx(str, x * sx, y * sy, 255, g, b, a, 0, 0, 0, 0, FONT_SMALL_2, 0, 1, 1.0f);
                y += 15;
            }
        }
    }
}

// The same in the mode where the player is a cop.
void RR_copResultsDraw(void) {
    char str[40];
    s32 total;
    s32 n = 0;
    s16 x = 72;
    s16 y = 36;
    u8 a = 240;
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
    for (i = 0; n < total; i++) {
        g = 255;
        b = 50;
        if (g_race_order[i].racer->info->finished) {
            sprintf(str, "Escaped   %s", g_race_order[i].racer->name);
            RR_textDrawEx(str, x * sx, y * sy, 255, g, b, a, 0, 0, 0, 0, FONT_SMALL_2, 0, 1, 1.0f);
            n++;
            y += 15;
        } else if (g_race_order[i].racer->info->busted) {
            sprintf(str, "Busted    %s", g_race_order[i].racer->name);
            RR_textDrawEx(str, x * sx, y * sy, 255, g, b, a, 0, 0, 0, 0, FONT_SMALL_2, 0, 1, 1.0f);
            n++;
            y += 15;
        } else if (g_race_order[i].racer->info->wrecked) {
            sprintf(str, "Busted    %s", g_race_order[i].racer->name);
            RR_textDrawEx(str, x * sx, y * sy, 255, g, b, a, 0, 0, 0, 0, FONT_SMALL_2, 0, 1, 1.0f);
            n++;
            y += 15;
        } else if (g_race_order[i].racer->info->racing) {
            sprintf(str, "Escaped   %s", g_race_order[i].racer->name);
            RR_textDrawEx(str, x * sx, y * sy, 255, g, b, a, 0, 0, 0, 0, FONT_SMALL_2, 0, 1, 1.0f);
            n++;
            y += 15;
        }
    }
}

// The same in the modes with a score.
void RR_scoreResultsDraw(void) {
    char str[40];
    s32 total;
    s32 n = 0;
    s16 x = 72;
    s16 y = 36;
    u8 a = 240;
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
    for (i = 0; n < total - players; i++) {
        if (g_score_order[i].racer->is_cpu == 0) {
            players--;
            g = 100;
            b = 0;
        } else {
            g = 255;
            b = 50;
        }
        sprintf(str, "%s   %ld   %s", g_place_names[n], g_score_order[i].score, g_score_order[i].racer->name);
        RR_textDrawEx(str, x * sx, y * sy, 255, g, b, a, 0, 0, 0, 0, FONT_SMALL_2, 0, 1, 1.0f);
        y += 15;
        n++;
    }
    g = 100;
    b = 0;
    for (; i < g_racer_count; i++) {
        if (g_score_order[i].racer->is_cpu == 0) {
            if (n == total - 1) {
                sprintf(str, "Lame   %ld   %s", g_score_order[i].score, g_score_order[i].racer->name);
            } else {
                sprintf(str, "%s   %ld   %s", g_place_names[n], g_score_order[i].score, g_score_order[i].racer->name);
            }
            RR_textDrawEx(str, x * sx, y * sy, 255, g, b, a, 0, 0, 0, 0, FONT_SMALL_2, 0, 1, 1.0f);
            y += 15;
            n++;
        }
    }
}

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

// The racer event a (and b, if not 0) happened to most often, and the next one after him.
// Returns how often; -1: nobody.
s32 RR_statTop(s32 a, s32 b, s32 *who, s32 *second, s32 *second_who) {
    s32 i;
    s32 n;
    s32 best = 0;

    *who = -1;
    *second = 0;
    *second_who = -1;
    for (i = 0; i < g_racer_count; i++) {
        if (b) {
            n = g_racers[i].events.count[a] + g_racers[i].events.count[b];
        } else {
            n = g_racers[i].events.count[a];
        }
        if (n > best) {
            *second = best;
            *second_who = *who;
            best = n;
            *who = i;
        } else if (n > *second) {
            *second = n;
            *second_who = i;
        }
    }
    return best;
}

// 1 until it is the line's turn to appear.
s32 RR_statLineHidden(s32 line) {
    if ((line + 0.2f) * s_stat_line_time < g_state_time) {
        return 0;
    }
    return 1;
}

// 1 the first time a line is shown.
s32 RR_statLineIsNew(s32 line) {
    if (line >= 20) {
        return 0;
    }
    if (s_stat_line_shown[line] == 0) {
        s_stat_line_shown[line] = 1;
        return 1;
    }
    return 0;
}

void RR_statLinesReset(void) {
    s32 i;

    for (i = 0; i < 20; i++) {
        s_stat_line_shown[i] = 0;
    }
}

#define DRAW_STAT_LINE(str, font)                                                                  \
    RR_textDrawEx(str, *x, *y, g_menu_text_color[0], g_menu_text_color[1], g_menu_text_color[2], g_menu_text_color[3], 0, 0, 0, 0, \
                  font, 0, 1, g_stat_text_scale);                                                  \
    *y += g_stat_text_scale * 24.0f * sy

// Statistics of the mode where the player is a cop.
void RR_statsCopDraw(f32 *x, f32 *y, s32 *line) {
    char str[60];
    s32 n;
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    *x *= sx;
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = g_race.busted + g_race.wrecked;
    if (n > 0) {
        (*line)++;
        sprintf(str, "Perps busted: %ld", n);
        DRAW_STAT_LINE(str, FONT_LARGE);
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = g_racers[0].info->score;
    (*line)++;
    if (n > 0) {
        sprintf(str, "You got %ld of them!", n);
    } else {
        sprintf(str, "You did not get any of them.");
    }
    DRAW_STAT_LINE(str, FONT_LARGE);
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = g_race.finished + g_race.racers_left;
    if (n > 0) {
        (*line)++;
        sprintf(str, "Suspects at large: %ld", n);
        DRAW_STAT_LINE(str, FONT_SMALL_2);
    }
    if (n == 0) {
        (*line)++;
        sprintf(str, "You have laid down the law!");
        DRAW_STAT_LINE(str, FONT_SMALL_2);
    }
}

// Statistics of a race with several players: who did it most.
void RR_statsMultiDraw(f32 *x, f32 *y, s32 *line) {
    char str[60];
    s32 who;
    s32 second;
    s32 second_who;
    s32 n;
    s32 total = 0;
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    *x *= sx;
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = RR_statTop(RACER_EVENT_HIT, 0, &who, &second, &second_who);
    if (n > 0 && who < g_player_count) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            RR_sfxStatBatteries();
        }
        total += n;
        sprintf(str, "Batteries: %ld by %s", n, g_racers[who].name);
        DRAW_STAT_LINE(str, FONT_LARGE);
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = RR_statTop(RACER_EVENT_CRASHED_OTHER, RACER_EVENT_KO, &who, &second, &second_who);
    if (n > 0 && who < g_player_count) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            RR_sfxStatAccidents();
        }
        sprintf(str, "Accidents caused: %ld by %s", n, g_racers[who].name);
        DRAW_STAT_LINE(str, FONT_LARGE);
        total += n;
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = RR_statTop(RACER_EVENT_PED_HIT, RACER_EVENT_PED_RUN_OVER, &who, &second, &second_who);
    if (n > 0 && who < g_player_count) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            RR_sfxStatHitAndRuns();
        }
        sprintf(str, "Hit and runs: %ld by %s", n, g_racers[who].name);
        DRAW_STAT_LINE(str, FONT_LARGE);
        total += n;
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = RR_statTop(RACER_EVENT_HIT_BY_COP, 0, &who, &second, &second_who);
    if (n > 0 && who < g_player_count) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            RR_sfxStatResisted();
        }
        sprintf(str, "Resisted arrest: %ld by %s", n, g_racers[who].name);
        DRAW_STAT_LINE(str, FONT_LARGE);
        total += n;
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = RR_statTop(RACER_EVENT_HIT_COP, 0, &who, &second, &second_who);
    if (n > 0 && who < g_player_count) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            RR_sfxStatAssaulted();
        }
        sprintf(str, "Assaulted officer: %ld by %s", n, g_racers[who].name);
        DRAW_STAT_LINE(str, FONT_LARGE);
        total += n;
    }
    if (total == 0) {
        (*line)++;
        sprintf(str, "Nothing of interest");
        DRAW_STAT_LINE(str, FONT_LARGE);
    }
}

// Statistics of a race with one player.
void RR_statsSoloDraw(f32 *x, f32 *y, s32 *line) {
    char str[60];
    s32 n;
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    *x *= sx;
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = g_racers[0].events.count[RACER_EVENT_HIT];
    if (n > 0) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            RR_sfxStatBatteries();
        }
        sprintf(str, "Batteries: %ld", n);
        DRAW_STAT_LINE(str, FONT_LARGE);
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = g_racers[0].events.count[RACER_EVENT_CRASHED_OTHER];
    n += g_racers[0].events.count[RACER_EVENT_KO];
    if (n > 0) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            RR_sfxStatAccidents();
        }
        sprintf(str, "Accidents caused: %ld", n);
        DRAW_STAT_LINE(str, FONT_LARGE);
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = g_racers[0].events.count[RACER_EVENT_PED_HIT];
    n += g_racers[0].events.count[RACER_EVENT_PED_RUN_OVER];
    if (n > 0) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            RR_sfxStatHitAndRuns();
        }
        sprintf(str, "Hit and runs: %ld", n);
        DRAW_STAT_LINE(str, FONT_LARGE);
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = g_racers[0].events.count[RACER_EVENT_HIT_BY_COP];
    if (n > 0) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            RR_sfxStatResisted();
        }
        sprintf(str, "Resisted arrest: %ld", n);
        DRAW_STAT_LINE(str, FONT_LARGE);
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = g_racers[0].events.count[RACER_EVENT_HIT_COP];
    if (n > 0) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            RR_sfxStatAssaulted();
        }
        sprintf(str, "Assaulted officer: %ld", n);
        DRAW_STAT_LINE(str, FONT_LARGE);
    }
}

// The race's records, as long as there is room for them.
void RR_statsAwardsDraw(f32 *x, f32 *y, s32 *line) {
    char str[60];
    s32 who;
    s32 second;
    s32 second_who;
    s32 n;
    char *end;
    f32 sy = g_screen_height / 240.0f;

    if (RR_statLineHidden(*line)) {
        return;
    }
    n = RR_statTop(RACER_EVENT_KO_COP, RACER_EVENT_CRASHED_COP, &who, &second, &second_who);
    if (n > 0 && who < g_player_count && *y < sy * 200.0f) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            RR_sfxStatMostWanted();
        }
        if (n == 1) {
            end = s_stat_end_one;
        } else {
            end = s_stat_end_many;
        }
        if (g_player_count >= 2) {
            sprintf(str, "Most wanted: %s. Crashed %ld cop%s", g_racers[who].name, n, end);
        } else {
            sprintf(str, "Most wanted: Crashed %ld cop%s", n, end);
        }
        DRAW_STAT_LINE(str, FONT_LARGE);
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = RR_statTop(RACER_EVENT_WAS_HIT, 0, &who, &second, &second_who);
    if (n > 1 && who < g_player_count && *y < sy * 200.0f) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            RR_sfxStatPunchingBag();
        }
        if (g_player_count >= 2) {
            sprintf(str, "Punching bag: %s. Hit %ld times!", g_racers[who].name, n);
        } else {
            sprintf(str, "Punching bag: Hit %ld times!", n);
        }
        DRAW_STAT_LINE(str, FONT_LARGE);
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = RR_statTop(RACER_EVENT_STOLE_WEAPON, 0, &who, &second, &second_who);
    if (n > 0 && who < g_player_count && *y < sy * 200.0f) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            RR_sfxStatWeapons();
        }
        if (n == 1) {
            end = s_stat_end_one;
        } else {
            end = s_stat_end_many;
        }
        if (g_player_count >= 2) {
            sprintf(str, "Master thief: %s. Stole %ld weapon%s", g_racers[who].name, n, end);
        } else {
            sprintf(str, "Master thief: Stole %ld weapon%s", n, end);
        }
        DRAW_STAT_LINE(str, FONT_LARGE);
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = RR_statTop(RACER_EVENT_HIT_VEHICLE, 0, &who, &second, &second_who);
    if (n > 1 && who < g_player_count && *y < sy * 200.0f) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            RR_sfxStatCageRattler();
        }
        if (g_player_count >= 2) {
            sprintf(str, "Cage rattler: %s. Damaged %ld cars!", g_racers[who].name, n);
        } else {
            sprintf(str, "Cage rattler: Damaged %ld cars!", n);
        }
        DRAW_STAT_LINE(str, FONT_LARGE);
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = RR_statTop(RACER_EVENT_LOST_WEAPON, 0, &who, &second, &second_who);
    if (n > 0 && who < g_player_count && *y < sy * 200.0f) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            RR_sfxStatWeapons();
        }
        if (n == 1) {
            end = s_stat_end_one;
        } else {
            end = s_stat_end_many;
        }
        if (g_player_count >= 2) {
            sprintf(str, "Butterfingers: %s. Lost %ld weapon%s", g_racers[who].name, n, end);
        } else {
            sprintf(str, "Butterfingers: Lost %ld weapon%s", n, end);
        }
        DRAW_STAT_LINE(str, FONT_LARGE);
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = RR_statTop(RACER_EVENT_STUNNED, 0, &who, &second, &second_who);
    if (n > 1 && who < g_player_count && *y < sy * 200.0f) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            RR_sfxStatLightningRod();
        }
        if (g_player_count >= 2) {
            sprintf(str, "Lightning rod: %s. Shocked %ld times!", g_racers[who].name, n);
        } else {
            sprintf(str, "Lightning rod: Shocked %ld times!", n);
        }
        DRAW_STAT_LINE(str, FONT_LARGE);
    }
}

// The statistics screen after a race; the text shrinks until it fits.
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

void RR_wreckedCardEnter(void) {
    RR_screenReset();
    RR_sfxWrecked();
}

void RR_bustedCardEnter(void) {
    RR_screenReset();
    if (g_cop_picture == COP_PICTURE_NONE) {
        g_cop_picture = RR_randI(100) < 50 ? COP_PICTURE_MALE : COP_PICTURE_FEMALE;
    }
    RR_sfxBusted(g_cop_picture);
}

void RR_wreckedCardPost(void) {
}

void RR_bustedCardPost(void) {
}

// The attract mode's next track; the camera changes too.
s32 RR_attractNextTrack(s32 track) {
    g_attract_camera = (g_attract_camera + 1) % 2;
    track++;
    if (track >= 38) {
        track = 0;
    }
    return track;
}

void RR_attractLoadEnter(void) {
    s_attract_race_type = g_track_index % 4 + PROFILE_TYPE_LEVEL_1;
    g_track_index = g_race_track = RR_attractNextTrack(g_track_index);
    RR_raceLoadEnter();
}

void RR_attractFinishExit(void) {
}

void RR_attractRacePost(void) {
    RR_colorPulse(g_pulse_yellow, g_pulse_grey);
    s_press_start_shown = g_cheats[CHEAT_NO_PRESS_START] == 0;
    if (s_press_start_shown) {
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
        g_menu_cursor = 2;
    } else if (g_menu_buttons[0]) {
        g_attract_camera = (g_attract_camera + 1) % 2;
        g_camera_mode[0] = g_attract_camera_modes[g_attract_camera];
    }
}

void RR_titlePost(void) {
    if (g_title_frames && g_intro_skip == 0) {
        if (!(g_cont_pattern & 1)) {
            g_title_frames = 0;
        } else {
            RR_colorPulse(g_pulse_yellow, g_pulse_grey);
            RR_textDraw("Press Start", 115.0f, 200.0f, g_pulse_color, FONT_SMALL_2, 1.0f);
            if (g_state_time > 500.0f || (g_menu_buttons[0] & CONTROLLER_BUTTON_START)) {
                RR_stateRequest(GAME_STATE_MAIN_MENU);
                g_menu_cursor = 2;
            }
        }
    }
}

void RR_attractRaceEnter(void) {
    s32 i;

    g_pickup_extra = 0;
    g_controller_mask = 15;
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
    for (i = 0; i < 8; i++) {
        g_race_setup.prize[i] = 0;
    }
    g_race_setup.type = s_attract_race_type;
    g_speed_class = s_attract_race_type - 1;
    g_race_setup.cops_per_km = 0.175f;
    g_race_setup.traffic_per_km = 3.0f;
    g_race_setup.peds_per_km = 2.0f;
    g_race_setup.count[0] = (g_noncop_count + 1) / 2;
    g_race_setup.count[1] = g_noncop_count / 2;
    g_race_setup.count[2] = 0;
    g_race_setup.count[3] = 0;
    g_race_setup.count[7] = 0;
    g_race_setup.count[6] = g_cop_count;
    g_racers[0].gang = GANG_THRASHERS;
    RR_raceGridSetup();
}
