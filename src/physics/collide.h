#ifndef COLLIDE_H
#define COLLIDE_H

// Collisions: whether two things touch and how hard they push each other (collide.c).
#include "common.h"
#include "physics/bike.h"
#include "world/road.h"

// A bike's spheres (Hit.i, Hit.j, index in BodySpheres). Only RR_bikeHitWall knows the last two.
enum {
    BIKE_SPHERE_BODY = 0,
    BIKE_SPHERE_FRONT_WHEEL = 1,
    BIKE_SPHERE_REAR_WHEEL = 2,
    BIKE_SPHERE_NOSE = 3,
    BIKE_SPHERE_TAIL = 4,
    BIKE_SPHERE_COUNT = 5
};

// Near enough to be worth a closer look.
s32 RR_bodyNearBody(Body *a, Body *b, f32 dist);
s32 RR_bikeNearBike(Body *a, Body *b, Vec3f *dir, f32 dist);
s32 RR_bikeNearRider(Body *bike_body, Body *rider_body, Vec3f *dir, f32 dist);
s32 RR_bikeNearProp(Body *bike_body, Prop *prop, Vec3f *dir, f32 dist);

// Where two bodies touch, and the push that parts them.
s32 RR_bodyFindHit(Body *a, Body *b, Hit *hit);
f32 RR_bodyPairImpulse(Body *a, Body *b, Hit *hit);

// A body's spheres against something. These apply an impulse for each that touches and return the largest one.
f32 RR_bodyHitBody(Body *a, Body *b);
f32 RR_bodyHitPost(Body *body, Vec3f *pos, f32 radius, f32 height, f32 hardness);
f32 RR_bodyHitWall(Body *body, Vec3f *v0, Vec3f *v1, f32 height);
f32 RR_bodyHitTri(Body *body, Vec3f *v0, Vec3f *v1, Vec3f *v2);
f32 RR_bodyHitBox(Body *body, Vec3f *v0, Vec3f *v1, f32 height, f32 thickness);
f32 RR_bodyHitVehicle(Body *body, Traffic *traffic, Vec3f *v0, Vec3f *v1, f32 height, f32 thickness);

// The same for a bike, which may be thrown over what it hits (Bike.hop_step).
f32 RR_bikeHitBody(Bike *bike, Body *other);
f32 RR_bikeHitProp(Bike *bike, Prop *prop);
f32 RR_bikeHitPost(Bike *bike, Vec3f *pos, f32 radius, f32 height, f32 hardness);
f32 RR_bikeHitWall(Bike *bike, Vec3f *v0, Vec3f *v1, f32 height);
f32 RR_bikeHitWallBox(Bike *bike, Vec3f *v0, Vec3f *v1, f32 height, f32 thickness);
f32 RR_bikeHitBox(Bike *bike, Vec3f *v0, Vec3f *v1, f32 height, f32 thickness);
f32 RR_bikeHitVehicle(Bike *bike, Traffic *traffic, Vec3f *v0, Vec3f *v1, f32 height, f32 thickness);

s32 RR_riderTouchPickup(Rider *rider, Vec3f *pos, f32 radius, f32 height, s32 pickup);
void RR_vec3Reject(Vec3f *a, Vec3f *b, Vec3f *out);

#endif
