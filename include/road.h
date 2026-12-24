#ifndef ROAD_H
#define ROAD_H

// What stands or moves on the road besides the racers.
#include "common.h"
#include "body.h"
#include "obj.h"

// How a kind of roadside object or vehicle collides. Sizes in centimetres.
typedef struct DfSub {
    u8 pad0[6];
    s16 width;
    s16 depth;
    s16 height;
    u16 is_box;             // else an upright cylinder
    u16 tag;                // 0xDEAD: a pickup, not solid
} DfSub;

// The second list of a DfEnt.
typedef struct DfPart {
    u8 unk0[0xE];
} DfPart;

// Varies in size: num_subs DfSubs, then num_parts DfParts.
typedef struct DfEnt {
    u8 num_subs;
    u8 num_parts;
    u8 unk2;
    u8 model;               // in its group
    u8 model_group;         // in s_model_group_sizes
    u8 pad5[3];
    DfSub sub;              // the first
} DfEnt;

// The file they come from.
typedef struct DfFile {
    u32 size;
    s32 count;
    DfEnt first;
} DfFile;

// A vehicle on the road (0x360 bytes, from a pool: pool.c).
typedef struct Traffic {
    s32 kind;               // 4: the police car
    s32 number;             // counts up with each one spawned
    f32 offset;             // how far to the right of the middle of the road
    f32 dir;                // along the path (1: rides with the race, -1: comes the other way)
    f32 lane_side;          // side it keeps to (1 or -1)
    s32 node;               // path node, then t from there, length of its curve, its distance (as RacerInfo)
    f32 t;
    f32 node_length;
    f32 node_dist;
    f32 dist;               // along the track
    s32 index;              // in the array of vehicles by distance, -1: not in it
    f32 wheelbase;
    f32 height;
    f32 width;              // all of it, not half
    f32 length;             // all of it, not half
    u32 drive_mode;         // 1 in its lane, 2 overtaking, 3 in the middle, 4 at the edge
    s32 new_drive_mode;     // the same for the next frame
    Body body;
    Obj obj[2];             // 0x238: ground under the front and the back
    Vec3f ground_normal;
    Vec3f level_side;       // to the left, level
    f32 target_speed;
    f32 accel;
    f32 chase_time;         // time the police car goes on chasing
    u16 is_driving;
    u16 off_world;          // no ground found
    CollideNode link[2];    // in the moving grid; the second is set up but nothing found uses it
    s32 engine_sound;       // playing (-1: none)
    s32 engine_sound_id;    // and which sound that is
    f32 pass_dist_sq;       // squared distance to beat for the passing-by sound
    struct Traffic *next;
} Traffic;

// Something standing on the road, in a list sorted by distance (0x20 bytes, from a pool: pool.c).
typedef struct Obstacle {
    Vec3f pos;
    f32 radius;
    f32 height;
    u16 kind;               // index into g_road_object_defs
    u16 unk16;
    struct Obstacle *next;
    f32 dist;               // -1: free
} Obstacle;

// An upright thing with a body that racers can hit (0x348 bytes, from a pool: pool.c).
typedef struct Prop {
    s32 kind;               // always 0 (inferred)
    s32 number;             // counts up with each one spawned
    u16 can_be_hit;
    u8 padA[2];
    s32 state;              // 1 standing, 2 knocked over, 3 walking, 4 in the air
    s32 new_state;          // the same for the next frame
    s32 start_state;
    Body body;
    f32 depth[2];           // how deep each end is in the ground (< 0: above it)
    Obj obj[2];             // 0x214: ground under each end
    Vec3f home_pos;         // where it was put
    Vec3f road_dir;         // the road's direction there
    s32 walk_kind;          // picks the animation of state 3 (1 or not)
    f32 walk_timer;
    f32 stand_timer;
    f32 anim_time;
    f32 state_time;         // when to stop walking or standing
    u16 off_world;          // no ground found
    f32 max_health;         // never read
    f32 health;             // 0 once knocked over
    f32 height;
    CollideNode link[2];    // in the moving grid, in the static grid
    struct Prop *next;
    s32 unk344;
} Prop;

typedef char Traffic_size_check[(sizeof(Traffic) == 0x360) ? 1 : -1];
typedef char Traffic_body_check[((u32)&((Traffic *)0)->body == 0x44) ? 1 : -1];
typedef char Traffic_is_driving_check[((u32)&((Traffic *)0)->is_driving == 0x334) ? 1 : -1];
typedef char Traffic_link_check[((u32)&((Traffic *)0)->link == 0x338) ? 1 : -1];
typedef char Traffic_ground_normal_check[((u32)&((Traffic *)0)->ground_normal == 0x310) ? 1 : -1];
typedef char Prop_home_pos_check[((u32)&((Prop *)0)->home_pos == 0x2EC) ? 1 : -1];
typedef char Prop_link_check[((u32)&((Prop *)0)->link == 0x328) ? 1 : -1];
typedef char Traffic_engine_sound_check[((u32)&((Traffic *)0)->engine_sound == 0x350) ? 1 : -1];
typedef char Obstacle_size_check[(sizeof(Obstacle) == 0x20) ? 1 : -1];
typedef char Prop_size_check[(sizeof(Prop) == 0x348) ? 1 : -1];

extern DfFile *s_road_object_file;
extern s32 s_road_object_def_count;
extern DfEnt *g_road_object_defs[];
extern s32 g_traffic_count;
extern s32 g_police_car_count;      // how many of them are police cars (kind 4)
extern Traffic *g_traffic_order[];
extern Obstacle *g_obstacles;
extern Obstacle *g_next_obstacle[];    // per racer: the first one not passed yet

void RR_propUpdate(Prop *p);                    // moves a prop
void RR_propInit(Prop *p, s32 id, s32 a2);    // sets up a new prop
void RR_trafficUpdate(Traffic *t);                 // moves a vehicle
void RR_trafficInit(Traffic *t, s32 id, s32 kind);              // sets up a new vehicle
void RR_trafficPlaceAt(Traffic *t, Vec2f *pos, Vec2f *dir);         // puts it on the road at pos, driving along dir

#endif
