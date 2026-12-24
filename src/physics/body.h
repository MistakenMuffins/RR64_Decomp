#ifndef BODY_H
#define BODY_H

// Rigid bodies (body.c) and the physics tuning.
#include "common.h"

// BodyParams.friction_kind. 2 - 6 are only for tires (BikeWheel.tire_kind).
enum {
    FRICTION_KIND_PERSON = 1,       // riders and props
    FRICTION_KIND_MACHINE = 7       // bikes, vehicles and weapons
};

// A body's collision spheres (up to 3): local offsets and radii.
typedef struct BodySpheres {
    s32 count;
    Vec3f p[3];
    f32 r[3];
} BodySpheres;

// Sphere centres in world space.
typedef struct SphereSet {
    s32 count;              // UNUSED: never set or read, BodySpheres.count is used
    Vec3f p[4];
} SphereSet;

// The part of a body that is loaded from data (s_body_params[], by kind).
typedef struct BodyParams {
    f32 mass;
    f32 radius;
    f32 max_radius;         // from the middle to its farthest point
    Vec3f inertia;          // diagonal, body space
    Vec3f inv_inertia;      // diagonal, body space
    s32 friction_kind;      // FRICTION_KIND_, index in PhysTune.slide_friction
    f32 drag_scale;
    BodySpheres spheres;
} BodyParams; // 0x60

// A rigid body (bikes and riders). The axes come in the order x, z, y.
typedef struct Body {
    BodyParams params;
    u16 flags;              // BODY_FLAG_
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
    f32 t;                  // when: 0 now, 1 at the end of the step
    f32 depth;              // how far they overlap already
    s32 i;                  // the sphere of the first body. UNUSED: set, never read
    s32 j;                  // and of the second
    Vec3f pos;
    Vec3f normal;           // away from the second body, towards the first
} Hit;

// Files something that can be hit into a square of the collision grids (collide_game.c).
typedef struct CollideNode {
    s32 type;               // COLLIDE_TYPE_: what owner is
    void *owner;
    struct CollideNode *next;
} CollideNode;

typedef char BodyParams_size_check[(sizeof(BodyParams) == 0x60) ? 1 : -1];
typedef char Body_flags_check[((u32)&((Body *)0)->flags == 0x60) ? 1 : -1];
typedef char Body_prev_check[((u32)&((Body *)0)->prev == 0x18C) ? 1 : -1];
typedef char Body_size_check[(sizeof(Body) == 0x1F4) ? 1 : -1];

// What a kind of ground does to a body on it (by Obj.surface).
typedef struct SurfaceInfo {
    f32 friction[3];        // 0 gripping, 1 sliding, 2 rolling drag
    f32 height;
    f32 bounce;             // 1 or more also makes sparks
} SurfaceInfo;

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

// By Obj.surface. RR_propContactForces only matches with a name like this (docs/compiler.md).
extern SurfaceInfo g_surface_props[];

// The HUD's pictures of the things to pick up, by PICKUP_ number.
extern u16 g_item_sprites[];

// Moving a body by one step.
void RR_bodyClearForces(Body *body);
void RR_bodyClearImpulses(Body *body);
s32 RR_bodyPredictLinear(Body *body);      // into the _next members
void RR_bodyPredictAngular(Body *body);
s32 RR_bodyIntegrateLinear(Body *body);    // into pos and vel
void RR_bodyIntegrateAngular(Body *body);
void RR_bodyStepDelta(Body *body);         // Body.step
void RR_vec3AddMaxLength(Vec3f *a, Vec3f *b, Vec3f *out);  // a + b, as long as the longer one

#endif
