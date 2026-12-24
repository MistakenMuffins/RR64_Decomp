#ifndef BEZIER2_H
#define BEZIER2_H

// Quadratic Bezier curves in 2D (bezier2.c). A curve runs from a to b with control point c.
#include "common.h"

void RR_bezier2Point(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
void RR_bezier2Tangent(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);    // unit direction at t
void RR_bezier2Normal(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);     // the tangent turned 90 degrees
f32 RR_bezier2ExtremeT(Vec2f *a, Vec2f *b, Vec2f *c);                       // t of the turning point
f32 RR_bezier2Radius(Vec2f *a, Vec2f *b, Vec2f *c, f32 t);                  // of the bend at t (0: nearly straight)
f32 RR_bezier2LengthRough(Vec2f *a, Vec2f *b, Vec2f *c);
f32 RR_bezier2DistanceRough(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *p);        // from p to the curve

// Where the curve crosses the line through p0 and p1: t on the curve, the point (out) and s along the line
// (0 at p0, 1 at p1). They return 0 if there is no crossing. Of two, the first takes the one nearest to p0,
// the second prefers one between a and b.
s32 RR_bezier2CrossLine(Vec2f *a, Vec2f *b, Vec2f *c, f32 *t, Vec2f *p0, Vec2f *p1, Vec2f *out, f32 *s);
s32 RR_bezier2CrossLineOnCurve(Vec2f *a, Vec2f *b, Vec2f *c, f32 *t, Vec2f *p0, Vec2f *p1, Vec2f *out, f32 *s);

// The roots of a x^2 + b x + c = 0. Returns how many there are.
s32 RR_solveQuadratic(f32 a, f32 b, f32 c, f32 *root1, f32 *root2);

#endif
