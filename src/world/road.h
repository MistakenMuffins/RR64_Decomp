#ifndef ROAD_H
#define ROAD_H

// What stands or moves on the road besides the racers (traffic.c).
#include "common.h"
#include "physics/body.h"
#include "world/obj.h"

// How a kind of roadside object or vehicle collides. Sizes in centimetres.
typedef struct DfSub {
    u8 pad0[6];
    s16 width;
    s16 depth;
    s16 height;
    u16 is_box;             // else an upright cylinder
    u16 tag;                // ROAD_OBJECT_TAG_PICKUP: not solid
} DfSub;

// The second list of a DfEnt.
typedef struct DfPart {
    u8 pad0[0xE];           // no kind of object has one
} DfPart;

// Varies in size: num_subs DfSubs, then num_parts DfParts.
typedef struct DfEnt {
    u8 num_subs;
    u8 num_parts;
    u8 unused_flag;         // UNUSED: 1 for two of the 295 kinds, never read
    u8 model;               // in its group
    u8 model_group;         // in g_model_group_sizes
    u8 pad5[3];
    DfSub sub;              // the first
} DfEnt;

// The file they come from.
typedef struct DfFile {
    u32 size;               // UNUSED: never read
    s32 count;
    DfEnt first;
} DfFile;

// A vehicle on the road (0x360 bytes, from a pool: pool.c).
typedef struct Traffic {
    s32 kind;               // TRAFFIC_KIND_...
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
    u32 drive_mode;         // DRIVE_MODE_...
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
    f32 height;             // UNUSED: from the SceneryItem, never read
    u16 kind;               // UNUSED: index into g_road_object_defs, from the SceneryItem, never read
    u16 unused_tag;         // UNUSED: from the SceneryItem, never read
    struct Obstacle *next;
    f32 dist;               // -1: free
} Obstacle;

// Prop.walk_kind. s_walk_speeds has two more, slower, which nothing uses.
enum {
    WALK_KIND_NONE = 0,
    WALK_KIND_RUN = 1,
    WALK_KIND_WALK = 2
};

#define TRAFFIC_MAX 20          // vehicles in g_traffic_order

// An upright thing with a body that racers can hit (0x348 bytes, from a pool: pool.c).
typedef struct Prop {
    s32 kind;               // UNUSED: always 0, never read
    s32 number;             // counts up with each one spawned
    u16 can_be_hit;
    u8 padA[2];
    s32 state;              // PROP_STATE_...
    s32 new_state;          // the same for the next frame
    s32 start_state;
    Body body;
    f32 depth[2];           // how deep each end (as obj) is in the ground (< 0: above it)
    Obj obj[2];             // 0x214: ground under each end: 0 the feet, 1 the head
    Vec3f home_pos;         // where it was put
    Vec3f road_dir;         // the road's direction there
    s32 walk_kind;          // WALK_KIND_...: speed and animation of PROP_STATE_WALKING
    f32 walk_timer;
    f32 stand_timer;
    f32 anim_time;
    f32 state_time;         // when to stop walking or standing
    u16 off_world;          // no ground found
    f32 max_health;         // UNUSED: always 100, never read
    f32 health;             // 0 once knocked over
    f32 height;
    CollideNode link[2];    // in the moving grid, in the static grid
    struct Prop *next;
    s32 pad344;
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

extern DfEnt *g_road_object_defs[];     // the kinds of roadside objects and vehicles (ROAD_OBJECT_...)
extern s32 g_model_group_sizes[];       // by MODEL_GROUP_...: models in it

void RR_roadObjectDefsLoad(void);   // road_object.c

void RR_propInit(Prop *prop, s32 number, s32 kind);
void RR_propUpdate(Prop *prop);         // moves a prop
void RR_trafficInit(Traffic *car, s32 number, s32 kind);
void RR_trafficUpdate(Traffic *car);  // moves a vehicle
void RR_trafficPlaceAt(Traffic *car, Vec2f *pos, Vec2f *dir);  // puts it on the road at pos, driving along dir

#endif
