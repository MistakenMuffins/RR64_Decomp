#ifndef BIKE_H
#define BIKE_H

// Racers, their bikes and riders, and how a bike moves (bike.c).
#include "common.h"
#include "physics/body.h"
#include "world/obj.h"

// How deep a part is in the ground (Bike.depth, < 0: above it).
#define GROUND_DEPTH_AIR (-0.3f)    // higher than this it is in the air
#define GROUND_DEPTH_MAX 0.15f      // deeper than this the ground hits back
#define GROUND_DEPTH_NONE (-10.0f)  // not looked for: the part points up

struct Inst;
struct Node;
struct Bike;
struct Traffic;
struct Rider;
struct Emitter;
struct RacerInfo;
struct RacerStatus;
struct CpuState;
struct RacerProfile;
struct DriveStyle;
struct FightStyle;
struct PaceStyle;

// Where a racer is on the track path (Racer.path; see path.c).
typedef struct PathPos {
    f32 off_since;          // race time when it left the path (< 0: on it)
    f32 off_ridden;         // Bike.odometer (distance ridden) at that time
    s32 seg;                // path segment
    f32 offset;             // how far to the right of the path
    f32 t;
    Vec2f normal;           // across the path, to the left
    Vec2f normal_ahead;     // the same where it will be in a moment
    u16 at_end;             // on the last segment: no more bends to brake for
} PathPos;

// The two message lines RR_eventMessageDraw draws over a view, each while its alpha is high enough.
typedef struct EventMessage {
    u16 is_on;              // messages are shown (only the first two racers')
    s16 top_x;              // top line's place, on a 320 x 240 screen
    s16 top_y;
    s16 bottom_x;
    s16 bottom_y;
    char top_text[0x20];    // mostly what the racer did to others
    char bottom_text[0x20]; // mostly what happened to the racer
    f32 top_alpha;          // 255 when new, falls until it is too faint to show
    f32 bottom_alpha;
    u8 pad54[4];
} EventMessage;

// What has happened to a racer (0xB4 bytes): how often, by RACER_EVENT_ number, and the message about the last one.
typedef struct RacerEvents {
    u16 count[RACER_EVENT_COUNT];
    EventMessage msg;
} RacerEvents;

// One attack move (0x4C bytes, g_attack_moves[rider kind][move]).
typedef struct AttackMove {
    s32 id;
    s32 anim;
    f32 speed;
    f32 windup_end;         // the times are parts of the animation (0..1)
    f32 next_from;          // another move may start after this
    f32 hit_start;
    f32 hit_end;
    s32 combo_move;         // the move that may follow
    u16 can_hold;           // waits at the windup while the button is held
    u8 pad22[2];
    Vec3f reach;            // where the blow lands, in the rider's axes
    f32 angle_start;
    f32 angle_end;
    f32 radius;
    s16 weapon_anim;
    u16 jams_wheel;
    u16 hits_rider;
    u16 unused;             // UNUSED: 0 for every move, never read
    f32 hold_time;
    u16 stuns;              // RACER_EVENT_STUNNED
    u16 blinds;             // RACER_EVENT_BLINDED
} AttackMove;

// A racer's looks, by Racer.skin.
typedef struct SkinRef {
    u16 is_male;            // which of two builds
    s32 texture_set;        // four textures each in s_skin_textures
} SkinRef;

// A racer (0x118 bytes, g_racers[]): the rider, the bike and the controls (who drives it).
typedef struct Racer {
    s32 id;                 // its place in g_racers
    s32 port;               // controller
    s32 view;               // its view on a split screen (-1: none)
    char name[0xC];
    s32 bike_kind;
    s32 skin;
    s32 gang;               // GANG_ number
    u16 active;             // 0: the slot isn't used, or a cop who isn't out yet
    u16 is_cpu;
    s32 race_time;          // hundredths of a second until it finished or was out
    RacerEvents events;
    struct Bike *bike;
    struct Rider *rider;
    struct RacerInfo *info;
    struct RacerStatus *status;
    PathPos *path;
    struct RacerProfile *profile;
    struct DriveStyle *drive_style;
    struct FightStyle *fight_style;
    struct PaceStyle *pace_style;
    struct CpuState *cpu;
    void (*update)(struct Racer *racer); // every step: finds its place on the path; a computer rider is driven too
    // Control hooks: filter_controls changes the controls (NULL: none) before apply_controls uses them.
    void (*filter_controls)(struct Racer *racer, u16 *changed, u16 *held, f32 *throttle, f32 *turn, Vec3f *steer);
    void (*apply_controls)(struct Racer *racer, u16 changed, u16 held, f32 throttle, f32 turn, Vec3f *steer);
    s32 unused;             // UNUSED: always 0, never read
} Racer;

// Who is to blame for a hit or a crash, for a while: all cleared when the timer runs out (RR_hitInfoTick).
typedef struct HitInfo {
    Racer *last_hitter;
    Racer *racer;
    f32 time;
    s32 chain;              // how many racers in between
} HitInfo;

// The attack a rider is making (0x210 bytes).
typedef struct RiderAttack {
    u32 move;               // in g_attack_moves[rider kind]
    Body weapon;            // the weapon held, for its collisions
    Vec3f prev_pos;         // the weapon's pos of the last step
    s16 model;              // < 0: no weapon model shown
    u8 pad206[2];
    f32 damage;
    f32 push;               // the most it can push a body with
} RiderAttack;

typedef struct Rider {
    s32 character;
    Racer *racer;
    struct Inst *inst;
    s32 kind;
    HitInfo blame;
    s32 state;              // RIDER_STATE_ number
    u32 new_state;
    Body body;
    Vec3f ground_normal;
    f32 depth[2];           // how far his feet and head are into the ground (< 0: above it)
    Obj obj[2];             // ground under his feet, his head
    u16 off_world;          // no ground found
    u8 pad30A[2];
    f32 max_health;
    f32 health;
    Racer *nearest;
    f32 nearest_dist;
    Racer *next_nearest;
    f32 next_nearest_dist;
    RiderAttack attack;
    u16 weapon_placed;
    u8 pad536[2];
    struct Emitter *weapon_effect; // the particles of the weapon's effect (NULL: none)
    Vec3f blow_dir;
    f32 blow_speed;
    f32 attack_side;        // 1 or -1
    f32 hold_from;          // set while the button is held
    f32 attack_timer;
    f32 attack_time;        // 0..1
    f32 attack_anim_time;
    u16 attack_button;
    u8 pad562[2];
    s32 weapon;             // weapon held
    AttackMove *move;       // current move
    f32 combo_window;
    u16 attacking;
    u16 can_attack;
    u16 blow_released;
    u16 blow_live;
    u16 blow_done;
    u16 has_hit;
    u16 on_bike;
    u16 launch_me;          // set: he comes off his bike
    u16 lying;
    u8 pad582[2];
    struct Bike *bike;
    u8 pad588[0x10];
    CollideNode link[2];    // in the moving grid, in the static grid
    s32 weapon_selected;
    u16 show_weapon;
    u16 weapon_posed;
    s32 weapon_model;
    struct Node *weapon_node;
    struct Rider *next;     // in the free list (pool.c)
    f32 daze_timer;         // runs while stunned or blinded
    f32 blind_time;         // how long he is blinded
    f32 stun_time;          // how long he is stunned
    s32 fall_pose;          // FALL_POSE_ number
    s32 power_up;           // POWER_UP_ number
    f32 power_up_time;
    Vec3f draw_pos;
    u8 pad5E8[8];
} Rider; // 0x5F0

// A wheel of the bike and where it touches the ground (0xC8 bytes).
typedef struct BikeWheel {
    u16 is_front;
    u8 pad2[2];
    f32 radius;
    f32 hit_radius;         // also its height above the ground
    f32 moment;
    f32 max_sin_slip_angle;
    s32 tire_kind;
    f32 slide_friction;
    f32 grip_friction;
    u32 state;              // WHEEL_STATE_ number
    u32 new_state;
    f32 omega;
    f32 theta;
    f32 torque;
    Vec3f prev_pos;         // pos of the last step
    Vec3f pos;
    Vec3f pos_next;
    Vec3f arm;              // from the body's pos
    Vec3f arm_next;
    Vec3f vel;
    Vec3f vel_next;
    f32 speed_next;
    Vec3f force;            // x forward, y sideways, z along the ground's normal
    Vec3f normal_axis;
    Vec3f side_axis;
    f32 sliding_fract;
    f32 slide_timer;
    f32 slide_side_drag;
    f32 grip_side_drag;
    f32 jam_timer;
    u16 jammed;
    u8 padC6[2];
} BikeWheel;

// What a bike starts from, one entry per kind (g_bike_param_table[Bike.kind]).
typedef struct BikeParams {
    f32 max_rpm;
    f32 peak_rpm;           // where the torque is highest
    f32 max_torque;
    f32 idle_torque;        // at 1000 rpm
    f32 redline_torque;     // at max_rpm
    f32 max_braking_torque;
    f32 max_braking_time;   // seconds until the brake is fully on
    f32 cg_height;
    f32 nose_height;
    f32 tail_height;
    f32 nose_radius;
    f32 tail_radius;
    f32 wheelbase;
    f32 rider_x;            // where the rider sits, along the bike
    f32 rider_y;            // UNUSED: always 0, never read
    f32 rider_height;
    f32 reduction;          // engine turns per wheel turn, before the gear's ratio
    s32 min_gear;
    s32 max_gear;
    f32 gear_ratio[7];      // by gear; 0 is reverse, which nothing uses
    f32 wheelie_spring;     // times the angle still to go: the torque that lifts the front
    f32 wheelie_angle;
    f32 stoppie_spring;     // the same for the rear, back down to stoppie_angle
    f32 stoppie_angle;
    f32 air_roll_spring;    // turns the bike to where the stick wants it in the air
    f32 air_pitch_spring;
    f32 air_yaw_spring;
    f32 unused_angle;       // UNUSED: 54 degrees on every bike, never read
    f32 max_slide_time;     // limit of the wheels' slide_timer
} BikeParams; // 0x8C

typedef struct Bike {
    s32 kind;
    Racer *racer;
    struct Inst *inst;
    BikeParams params;
    f32 speed_scale;        // 1, or more to catch up
    f32 gravity_scale;
    f32 air_gravity_scale;
    f32 grip;               // the lower grip_friction of the two wheels
    HitInfo blame;
    Vec3f forward_axis;
    Vec3f normal_axis;
    Vec3f side_axis;
    Vec3f level_side;
    Vec3f wheel_force;
    Vec3f hit_impulse;      // UNUSED: only added to, the sum is never read
    s32 state;              // BIKE_STATE_ number
    s32 new_state;          // the same for the next step
    Body body;
    BikeWheel wheel[2];
    s16 gear;
    u8 pad48E[2];
    f32 rpm;
    f32 desired_rpm;
    f32 avg_rpm;            // smoothed, the one shown and heard
    f32 desired_roll;
    f32 anim_lean;
    f32 safe_angle;         // how far it can lean to either side of safe_center
    f32 safe_center;
    f32 terrain_pitch;
    f32 sin_slip_angle;
    f32 cos_slip_angle;
    f32 bank_angle;
    f32 sin_bank_angle;
    f32 cos_bank_angle;
    u16 extend_crash;       // RACE_BUTTON_TAUNT held
    u8 pad4C6[2];
    f32 wheelie_timer;
    f32 crash_timer;
    f32 crash_anim_timer;
    f32 airborne_timer;
    f32 ground_timer;
    f32 slide_timer;
    s32 slide_anim;         // 0 or 1
    f32 lean_spring_fract;  // falls in the air, back to 1 on the ground
    Vec3f spin_angles;      // turned so far about each axis, for the stunt messages
    f32 brake_timer;
    f32 health;
    f32 max_health;
    f32 max_turn_angle;
    f32 turn_angle;
    f32 drag_factor;
    Vec3f front_arm;
    Vec3f rear_arm;
    Vec3f front_pos;
    Vec3f rear_pos;
    Vec3f draw_rear_pos;
    f32 rear_dx;
    f32 rear_dz;
    f32 rear_ground_z;
    f32 front_reach;
    f32 rear_reach;
    f32 front_sus_travel;
    f32 rear_sus_travel;
    // These arrays go by BIKE_POINT_ number. vehicle_under: the vehicle whose box the body sphere there is inside of
    // (RR_bikeHitVehicle).
    struct Traffic *vehicle_under[BIKE_POINT_COUNT];
    u16 on_top[BIKE_POINT_COUNT]; // on a wall or prop, front_wheel_top - rear_top high
    u8 pad582[2];
    f32 front_wheel_top;
    f32 rear_wheel_top;
    f32 body_top;
    f32 front_top;
    f32 rear_top;
    f32 depth[BIKE_POINT_COUNT]; // how far each of obj[] is into the ground (< 0: above it)
    f32 prev_surface[BIKE_POINT_COUNT]; // the obj[]s' surfaces in the last step
    Obj obj[BIKE_POINT_COUNT];
    Vec3f draw_pos;
    f32 speedometer;
    f32 odometer;
    f32 speed_factor;
    u16 auto_shift;
    u16 tumbling;           // crashed
    u16 rider_on;
    u16 off_world;          // no ground found
    u16 on_side;
    u8 pad7FE[2];
    Rider *rider;
    f32 stick_pitch;        // the stick's y as 0..1
    u8 pad808[0x10];
    u16 hop_step;           // 1 just thrown over something, then 2, 3, 0
    u16 hit_hard;
    u16 engine_off;
    u8 pad81E[2];
    CollideNode link[2];    // in the moving grid, in the static grid
    s16 weapon_count[16];   // by weapon
    f32 water_depth;        // grows with the time spent in water
    f32 start_timer;
    struct Bike *next;      // in the free list (pool.c)
    s32 pad864;
} Bike; // 0x868

// Compile-time offset checks.
#define BIKE_ASSERT_OFFSET(T, f, o) typedef char T##_##f##_check[((u32)&((T *)0)->f == (o)) ? 1 : -1]
BIKE_ASSERT_OFFSET(Rider, depth, 0x228);
BIKE_ASSERT_OFFSET(Rider, obj, 0x230);
BIKE_ASSERT_OFFSET(AttackMove, blinds, 0x4A);
BIKE_ASSERT_OFFSET(BikeWheel, jammed, 0xC4);
BIKE_ASSERT_OFFSET(Bike, speed_scale, 0x98);
BIKE_ASSERT_OFFSET(Bike, body, 0x108);
BIKE_ASSERT_OFFSET(Bike, wheel, 0x2FC);
BIKE_ASSERT_OFFSET(Bike, gear, 0x48C);
BIKE_ASSERT_OFFSET(Bike, health, 0x4F8);
BIKE_ASSERT_OFFSET(Bike, rear_dz, 0x54C);
BIKE_ASSERT_OFFSET(Bike, obj, 0x5C0);
BIKE_ASSERT_OFFSET(Bike, speed_factor, 0x7F0);
BIKE_ASSERT_OFFSET(Bike, on_side, 0x7FC);
BIKE_ASSERT_OFFSET(Bike, rider, 0x800);
BIKE_ASSERT_OFFSET(Bike, start_timer, 0x85C);
BIKE_ASSERT_OFFSET(Bike, airborne_timer, 0x4D4);
BIKE_ASSERT_OFFSET(Bike, slide_timer, 0x4DC);
BIKE_ASSERT_OFFSET(Bike, brake_timer, 0x4F4);
BIKE_ASSERT_OFFSET(Bike, drag_factor, 0x508);
BIKE_ASSERT_OFFSET(Bike, vehicle_under, 0x564);
BIKE_ASSERT_OFFSET(Bike, on_top, 0x578);
BIKE_ASSERT_OFFSET(Bike, front_wheel_top, 0x584);
BIKE_ASSERT_OFFSET(Bike, depth, 0x598);
BIKE_ASSERT_OFFSET(Bike, params, 0xC);
BIKE_ASSERT_OFFSET(Bike, weapon_count, 0x838);
BIKE_ASSERT_OFFSET(Bike, safe_angle, 0x4A4);
BIKE_ASSERT_OFFSET(Bike, odometer, 0x7EC);
BIKE_ASSERT_OFFSET(Bike, link, 0x820);
BIKE_ASSERT_OFFSET(Bike, air_gravity_scale, 0xA0);
BIKE_ASSERT_OFFSET(Bike, water_depth, 0x858);
BIKE_ASSERT_OFFSET(BikeWheel, slide_friction, 0x18);
BIKE_ASSERT_OFFSET(Bike, max_turn_angle, 0x500);
BIKE_ASSERT_OFFSET(Bike, stick_pitch, 0x804);
BIKE_ASSERT_OFFSET(Racer, events, 0x2C);
BIKE_ASSERT_OFFSET(RacerEvents, msg, 0x5C);
BIKE_ASSERT_OFFSET(Rider, attack, 0x324);
BIKE_ASSERT_OFFSET(RiderAttack, damage, 0x208);
BIKE_ASSERT_OFFSET(Rider, weapon_placed, 0x534);
BIKE_ASSERT_OFFSET(Racer, bike, 0xE0);
BIKE_ASSERT_OFFSET(Racer, filter_controls, 0x10C);
BIKE_ASSERT_OFFSET(Racer, cpu, 0x104);
BIKE_ASSERT_OFFSET(Rider, move, 0x568);
BIKE_ASSERT_OFFSET(Rider, link, 0x598);
BIKE_ASSERT_OFFSET(Rider, next, 0x5C0);
BIKE_ASSERT_OFFSET(Rider, daze_timer, 0x5C4);
BIKE_ASSERT_OFFSET(Bike, next, 0x860);
typedef char AttackMove_size_check[(sizeof(AttackMove) == 0x4C) ? 1 : -1];
typedef char Rider_size_check[(sizeof(Rider) == 0x5F0) ? 1 : -1];
typedef char BikeParams_size_check[(sizeof(BikeParams) == 0x8C) ? 1 : -1];
typedef char Bike_size_check[(sizeof(Bike) == 0x868) ? 1 : -1];
typedef char Racer_size_check[(sizeof(Racer) == 0x118) ? 1 : -1];

extern BikeParams g_bike_param_table[];     // by Bike.kind

// As picked in the menus.
extern s32 g_racer_bikes[];     // per racer: Bike.kind
extern s32 g_picked_bikes[];    // per player
extern u32 g_picked_skins[];    // per player: Racer.skin

// The damage cheats.
extern u16 g_damage_x2_all;
extern u16 g_damage_x4_all;

// Setting up, moving and crashing a bike.
void RR_bikeInit(Bike *bike, s32 racer_id, s32 kind);
void RR_bikeReset(Bike *bike);
void RR_bikePlace(Bike *bike, Vec2f *pos, f32 yaw, f32 speed);     // on the ground at pos
void RR_bikeUpdate(Bike *bike);                                    // moves a bike by one step
void RR_bikeCrash(Bike *bike);
void RR_bodyLoadParams(Body *body, s32 kind);

// The wheels.
void RR_bikeWheelAddForce(Bike *bike, BikeWheel *wheel);
void RR_bikeWheelAddTorque(Bike *bike, BikeWheel *wheel);
void RR_bikeWheelSpinUpdate(Bike *bike, BikeWheel *wheel);
void RR_bikeWheelStartSlide(BikeWheel *wheel);
void RR_bikeWheelUpdateGrip(Bike *bike, BikeWheel *wheel);
f32 RR_bikeWheelGrip(Bike *bike, BikeWheel *wheel, f32 *force, f32 *limit);
f32 RR_bikeBrakeTorque(Bike *bike);
f32 RR_bikeDriveForce(Bike *bike);

// How a body answers to a push. use_next: with the speeds and axes of the next step.
f32 RR_bodyInertiaAbout(Body *body, Vec3f *axis, u16 use_next);
f32 RR_bodyContactImpulse(Body *body, Vec3f *normal, Vec3f *arm, f32 bounce, u16 use_next);

// Racer.filter_controls and Racer.apply_controls.
void RR_racerNoControls(Racer *racer, u16 *changed, u16 *held, f32 *throttle, f32 *turn, Vec3f *steer);
void RR_racerControlsRelease(Racer *racer, u16 *changed, u16 *held, f32 *throttle, f32 *turn, Vec3f *steer);
void RR_racerControlsAtStart(Racer *racer, u16 *changed, u16 *held, f32 *throttle, f32 *turn, Vec3f *steer);
void RR_racerControlsRollOut(Racer *racer, u16 *changed, u16 *held, f32 *throttle, f32 *turn, Vec3f *steer);
void RR_racerControlsWaitForLeader(Racer *racer, u16 *changed, u16 *held, f32 *throttle, f32 *turn, Vec3f *steer);
void RR_racerPlayerControls(Racer *racer, u16 *changed, u16 *held, f32 *throttle, f32 *turn, Vec3f *steer);
void RR_bikeApplyControls(Racer *racer, u16 changed, u16 held, f32 throttle, f32 turn, Vec3f *steer);

// Racers far behind, in the water or beyond repair.
void RR_racerCatchUp(Racer *racer);
void RR_racerCheckRespawn(Racer *racer);

#endif
