#ifndef COLLIDE_H
#define COLLIDE_H

// Collisions: whether two things touch and how hard they push each other (collide.c).
#include "common.h"
#include "physics/bike.h"
#include "world/road.h"

// Near enough to be worth a closer look.
s32 RR_bodyNearBody(Body *a, Body *b, f32 d);
s32 RR_bikeNearBike(Body *a, Body *b, Vec3f *n, f32 d);
s32 RR_bikeNearRider(Body *a, Body *b, Vec3f *n, f32 d);
s32 RR_bikeNearProp(Body *a, Prop *p, Vec3f *n, f32 d);
s32 RR_bodyFindHit(Body *a, Body *b, Hit *h);
f32 RR_bodyPairImpulse(Body *a, Body *b, Hit *h);

// A body's spheres against something. These apply an impulse for each that touches and return the largest one.
f32 RR_bodyHitBody(Body *a, Body *b);
f32 RR_bodyHitPost(Body *a, Vec3f *p, f32 r, f32 hgt, f32 k);
f32 RR_bodyHitWall(Body *a, Vec3f *v0, Vec3f *v1, f32 hgt);
f32 RR_bodyHitTri(Body *a, Vec3f *v0, Vec3f *v1, Vec3f *v2);
f32 RR_bodyHitBox(Body *a, Vec3f *v0, Vec3f *v1, f32 hgt, f32 k);
f32 RR_bodyHitVehicle(Body *a, Traffic *v, Vec3f *v0, Vec3f *v1, f32 hgt, f32 k);

// The same for a bike, which has five.
f32 RR_bikeHitBody(Bike *bk, Body *b);
f32 RR_bikeHitProp(Bike *bk, Prop *p);
f32 RR_bikeHitPost(Bike *bk, Vec3f *p, f32 r, f32 hgt, f32 k);
f32 RR_bikeHitWall(Bike *bk, Vec3f *v0, Vec3f *v1, f32 hgt);
f32 RR_bikeHitWallBox(Bike *bk, Vec3f *v0, Vec3f *v1, f32 hgt, f32 k);
f32 RR_bikeHitBox(Bike *bk, Vec3f *v0, Vec3f *v1, f32 hgt, f32 k);
f32 RR_bikeHitVehicle(Bike *bk, Traffic *v, Vec3f *v0, Vec3f *v1, f32 hgt, f32 k);

// Others.
s32 RR_riderTouchPickup(Rider *rd, Vec3f *p, f32 r, f32 h, s32 event);
void RR_vec3Reject(Vec3f *a, Vec3f *b, Vec3f *out);

#endif
