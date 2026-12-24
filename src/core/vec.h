#ifndef VEC_H
#define VEC_H

// 2D, 3D and 4D vectors and angles (vec.c). The Normalize functions return the old length.
#include "common.h"

// 2D.
void RR_vec2Copy(Vec2f *src, Vec2f *dst);
void RR_vec2Add(Vec2f *a, Vec2f *b, Vec2f *out);
void RR_vec2Sub(Vec2f *a, Vec2f *b, Vec2f *out);
f32 RR_vec2Dot(Vec2f *a, Vec2f *b);
f32 RR_vec2Length(Vec2f *v);
f32 RR_vec2Distance(Vec2f *a, Vec2f *b);
f32 RR_vec2DistanceSq(Vec2f *a, Vec2f *b);
f32 RR_vec2Normalize(Vec2f *v);
void RR_vec2Rotate(Vec2f *v, Vec2f *out, f32 angle);
f32 RR_vec2SegmentDistance(Vec2f *a, Vec2f *b, Vec2f *p);           // from p to the line a - b
s32 RR_vec2InTriangleUv(Vec2f *p, Vec2f *o, Vec2f *q, Vec2f *pt);   // 1: pt is inside

// 3D.
void RR_vec3SetXy(Vec2f *src, Vec2f *dst);
void RR_vec3Zero(Vec3f *v);
void RR_vec3Copy(Vec3f *src, Vec3f *dst);
void RR_vec3Negate(Vec3f *v, Vec3f *out);
void RR_vec3Add(Vec3f *a, Vec3f *b, Vec3f *out);
void RR_vec3Sub(Vec3f *a, Vec3f *b, Vec3f *out);
void RR_vec3Scale(Vec3f *v, Vec3f *out, f32 s);
f32 RR_vec3Dot(Vec3f *a, Vec3f *b);
void RR_vec3Cross(Vec3f *a, Vec3f *b, Vec3f *out);
f32 RR_vec3Length(Vec3f *v);
f32 RR_vec3LengthSq(Vec3f *v);
f32 RR_vec3Distance(Vec3f *a, Vec3f *b);
f32 RR_vec3DistanceSq(Vec3f *a, Vec3f *b);
f32 RR_vec3Normalize(Vec3f *v);
void RR_vec3Lerp(Vec3f *a, Vec3f *b, Vec3f *out, f32 t);
void RR_vec3Transform(Vec3f *v, Vec3f *a, Vec3f *b, Vec3f *c, Vec3f *out);  // v.x a + v.y b + v.z c
void RR_vec3RotateZ(Vec3f *v, Vec3f *out, f32 angle);
void RR_vec3RotateAxis(Vec3f *v, Vec3f *out, Vec3f *axis, f32 angle);
f32 RR_vec3SegmentDistance(Vec3f *a, Vec3f *b, Vec3f *p);

// Height and colour at x, y on the triangle p, o, q. 1: it is inside.
s32 RR_vtxTriangleSample(Vtx *p, Vtx *o, Vtx *q, f32 x, f32 y, f32 *height, u8 *color);

// 4D.
void RR_vec4Zero(Vec4f *q);
void RR_vec4Copy(Vec4f *src, Vec4f *dst);
void RR_vec4Add(Vec4f *a, Vec4f *b, Vec4f *out);

// Between the sizes, and from packed vectors (127 is 1).
void RR_vec3ToVec2(Vec3f *src, Vec2f *dst);
void RR_vec3ToVec4(Vec3f *src, Vec3f *dst);
void RR_vec4ToVec3(Vec3f *src, Vec3f *dst);
void RR_vec3sToVec3f(Vec3s *in, Vec3f *out);
void RR_vec3sLerp(Vec3s *a, Vec3s *b, Vec3f *out, f32 t);
void RR_vec4cToVec4f(Vec4c *in, Vec4f *out);

// Angles, wrapped to -PI .. PI.
f32 RR_angleWrap(f32 angle);
f32 RR_angleDiff(f32 a, f32 b);

#endif
