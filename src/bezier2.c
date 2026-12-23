// Quadratic Bezier curves in 2D (0x80017050 - 0x80018018; the end is in bezier2_b.c). A curve runs from a to b
// with control point c.
#include "common.h"

f32 RR_vec2Normalize(Vec2f *v);
f32 RR_vec2Length(Vec2f *v);
void RR_bezier2Tangent(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);

void RR_bezier2Point(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t) {
    f32 tt = t * t;
    f32 u = 1.0f - t;

    out->x = tt * b->x + u * u * a->x + (t + t) * u * c->x;
    out->y = tt * b->y + u * u * a->y + (t + t) * u * c->y;
}

// Unit direction of the curve at t.
void RR_bezier2Tangent(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t) {
    f32 u = 1.0f - t;
    f32 k = 1.0f - (t + t);

    out->x = 2.0f * (t * b->x - u * a->x + k * c->x);
    out->y = 2.0f * (t * b->y - u * a->y + k * c->y);
    RR_vec2Normalize(out);
}

// The tangent turned 90 degrees.
void RR_bezier2Normal(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t) {
    f32 x;
    f32 y;

    RR_bezier2Tangent(a, b, c, out, t);
    x = out->x;
    y = out->y;
    out->y = x;
    out->x = -y;
}

// t of the point closest to the curve's turning point; 0.5 for a straight line.
f32 RR_bezier2ExtremeT(Vec2f *a, Vec2f *b, Vec2f *c) {
    f32 ax = a->x;
    f32 dx = c->x - ax;
    f32 fx = (b->x - ax) - (dx + dx);
    f32 ay = a->y;
    f32 dy = c->y - ay;
    f32 fy = (b->y - ay) - (dy + dy);
    f32 len = fx * fx + fy * fy;

    if (len == 0.0f) {
        return 0.5f;
    }
    return -(dy * fy + dx * fx) / len;
}

// Radius of curvature at t (0 if the curve is nearly straight there).
f32 RR_bezier2Radius(Vec2f *a, Vec2f *b, Vec2f *c, f32 t) {
    f32 ex = b->x - a->x;
    f32 dx = c->x - a->x;
    f32 k = 1.0f - (t + t);
    f32 ey = b->y - a->y;
    f32 dy = c->y - a->y;
    Vec2f v;
    f32 len;
    f32 cross;
    f32 r;

    v.x = 2.0f * (t * ex + k * dx);
    v.y = 2.0f * (t * ey + k * dy);
    len = RR_vec2Length(&v);
    len = len * len * len;
    cross = 2.0f * v.x * (ey - 2.0f * dy) - 2.0f * v.y * (ex - 2.0f * dx);
    r = 0.0f;
    if (fabsf(cross) > 0.001f) {
        r = len / cross;
    }
    return r;
}

// Real roots of a x^2 + b x + c = 0. Returns how many (0, 1 or 2).
s32 RR_solveQuadratic(f32 a, f32 b, f32 c, f32 *r1, f32 *r2) {
    f32 d = b * b - a * 4.0f * c;

    if (a == 0.0f) {
        if (b == 0.0f) {
            return 0;
        }
        *r1 = -c / b;
        return 1;
    }
    if (d > 0.0f) {
        a = 0.5f / a;
        d = sqrtf(d);
        *r1 = (-b + d) * a;
        *r2 = (-b - d) * a;
        return 2;
    }
    if (d < 0.0f) {
        return 0;
    }
    *r1 = b * -0.5f / a;
    return 1;
}
