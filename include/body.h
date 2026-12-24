#ifndef BODY_H
#define BODY_H

#include "common.h"

// A body's collision spheres (up to 3): local offsets and radii.
typedef struct BodySpheres {
    s32 count;
    Vec3f p[3];
    f32 r[3];
} BodySpheres;

// Sphere centres in world space.
typedef struct SphereSet {
    s32 count;
    Vec3f p[4];
} SphereSet;

// The part of a body that is loaded from data (s_body_params[], by kind).
typedef struct BodyParams {
    f32 mass;
    f32 radius;
    f32 max_radius;         // from the middle to its farthest point
    Vec3f inertia;          // diagonal, body space
    Vec3f inv_inertia;      // diagonal, body space
    s32 friction_kind;      // index in PhysTune.slide_friction
    f32 drag_scale;
    BodySpheres spheres;
} BodyParams; // 0x60

// A rigid body (bikes and riders). The axes come in the order x, z, y.
typedef struct Body {
    BodyParams params;
    u16 flags;              // bit 0: at rest, bit 1: never put to rest
    u8 pad62[2];
    Vec3f pos;
    Vec3f vel;
    f32 speed;
    Vec3f accel;            // force / mass of the last step
    Vec3f pos_next;
    Vec3f vel_next;
    f32 speed_next;
    Vec3f ang_vel_next;
    Vec3f euler_next;
    Vec3f axis_x_next;
    Vec3f axis_z_next;
    Vec3f axis_y_next;
    Vec4f quat_next;
    Vec3f force;
    Vec3f impulse;
    Vec3f euler;
    Vec3f axis_x;
    Vec3f axis_z;
    Vec3f axis_y;
    Vec4f quat;
    Vec3f ang_vel;
    Vec3f ang_mom;
    Vec3f torque;
    Vec3f ang_impulse;
    Vec3f step;             // pos_next - pos
    u16 spheres_ready;      // prev and cur are up to date
    SphereSet prev;         // the spheres at pos, world space
    SphereSet cur;          // the spheres at pos_next, world space
} Body;

// Where two bodies touch.
typedef struct Hit {
    f32 t;
    f32 depth;
    s32 i;
    s32 j;
    Vec3f pos;
    Vec3f normal;
} Hit;

// Files something that can be hit into a square of the collision grids (collide_game.c).
typedef struct CollideNode {
    s32 type;               // 1 bike, 2 rider, 3 prop, 4 vehicle
    void *owner;
    struct CollideNode *next;
} CollideNode;

typedef char BodyParams_size_check[(sizeof(BodyParams) == 0x60) ? 1 : -1];
typedef char Body_flags_check[((u32)&((Body *)0)->flags == 0x60) ? 1 : -1];
typedef char Body_prev_check[((u32)&((Body *)0)->prev == 0x18C) ? 1 : -1];
typedef char Body_size_check[(sizeof(Body) == 0x1F4) ? 1 : -1];

// Physics tuning values.
typedef struct PhysTune {
    f32 gravity;
    f32 air_gravity;        // for a body in the air
    f32 drag;               // times the speed
    f32 drag_sq;            // times the speed squared
    f32 grip_friction[8];   // by BikeWheel.tire_kind
    f32 slide_friction[8];  // by BodyParams.friction_kind or BikeWheel.tire_kind
} PhysTune;

extern PhysTune g_physics;
extern BodyParams *s_body_params;     // by kind
extern f32 g_frame_dt;
extern f32 g_frame_dt_sq;   // g_frame_dt squared
extern f32 g_frame_rate;    // 1 / g_frame_dt

f32 RR_vec3Dot(Vec3f *a, Vec3f *b);
f32 RR_vec3Normalize(Vec3f *v);
f32 RR_vec3Length(Vec3f *v);
void RR_vec3Add(Vec3f *a, Vec3f *b, Vec3f *out);
void RR_vec3Sub(Vec3f *a, Vec3f *b, Vec3f *out);
void RR_vec3Copy(Vec3f *src, Vec3f *dst);
void RR_vec3Scale(Vec3f *v, Vec3f *out, f32 s);
void RR_vec3Zero(Vec3f *v);
f32 RR_quatNormalize(Vec4f *q, Vec4f *out);
void RR_quatAdd(Vec4f *a, Vec4f *b, Vec4f *out);
void RR_quatMul(Vec4f *a, Vec4f *b, Vec4f *out);
void RR_quatToAxes(Vec4f *q, Vec3f *x, Vec3f *y, Vec3f *z);
void RR_axesToEuler(Vec3f *x, Vec3f *y, Vec3f *z, Vec3f *out);

#endif
