// Quadratic Bezier curves in 2D (0x80017050 - 0x80018018). A curve runs from a to b
// with control point c. t is the place on it: 0 at a, 1 at b; u is 1 - t.
#include "common.h"
#include "ultra.h"
#include "core/bezier2.h"
#include "core/util.h"
#include "core/vec.h"

// The point of the curve at t.
void RR_bezier2Point(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t) {
    f32 tt = t * t;
    f32 u = 1.0f - t;

    out->x = tt * b->x + u * u * a->x + (t + t) * u * c->x;
    out->y = tt * b->y + u * u * a->y + (t + t) * u * c->y;
}

// Unit direction of the curve at t.
void RR_bezier2Tangent(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t) {
    f32 u = 1.0f - t;
    f32 c_weight = 1.0f - (t + t);

    out->x = 2.0f * (t * b->x - u * a->x + c_weight * c->x);
    out->y = 2.0f * (t * b->y - u * a->y + c_weight * c->y);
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
    f32 curve_x = (b->x - ax) - (dx + dx);
    f32 ay = a->y;
    f32 dy = c->y - ay;
    f32 curve_y = (b->y - ay) - (dy + dy);
    f32 curve_sq = curve_x * curve_x + curve_y * curve_y;

    if (curve_sq == 0.0f) {
        return 0.5f;
    }
    return -(dy * curve_y + dx * curve_x) / curve_sq;
}

// Radius of curvature at t (0 if the curve is nearly straight there).
f32 RR_bezier2Radius(Vec2f *a, Vec2f *b, Vec2f *c, f32 t) {
    f32 ex = b->x - a->x;
    f32 dx = c->x - a->x;
    f32 c_weight = 1.0f - (t + t);
    f32 ey = b->y - a->y;
    f32 dy = c->y - a->y;
    Vec2f velocity;
    f32 speed;
    f32 cross;
    f32 radius;

    velocity.x = 2.0f * (t * ex + c_weight * dx);
    velocity.y = 2.0f * (t * ey + c_weight * dy);
    speed = RR_vec2Length(&velocity);
    speed = speed * speed * speed;
    cross = 2.0f * velocity.x * (ey - 2.0f * dy) - 2.0f * velocity.y * (ex - 2.0f * dx);
    radius = 0.0f;
    if (fabsf(cross) > 0.001f) {
        radius = speed / cross;
    }
    return radius;
}

// Real roots of a x^2 + b x + c = 0. Returns how many (0, 1 or 2).
s32 RR_solveQuadratic(f32 a, f32 b, f32 c, f32 *root1, f32 *root2) {
    f32 discriminant = b * b - a * 4.0f * c;

    if (a == 0.0f) {
        if (b == 0.0f) {
            return 0;
        }
        *root1 = -c / b;
        return 1;
    }
    if (discriminant > 0.0f) {
        a = 0.5f / a;
        discriminant = sqrtf(discriminant);
        *root1 = (-b + discriminant) * a;
        *root2 = (-b - discriminant) * a;
        return 2;
    }
    if (discriminant < 0.0f) {
        return 0;
    }
    *root1 = b * -0.5f / a;
    return 1;
}

// Where the curve crosses the line through p0 and p1: t on the curve, the point, and s along the line (0 at p0,
// 1 at p1). Of two crossings it takes the one with the smaller |s|. Returns 0 if there is none.
// The curve is put into the line's equation, solved for y (first half) or for x if the line is steeper (second half),
// which gives a quadratic equation for t.
s32 RR_bezier2CrossLine(Vec2f *a, Vec2f *b, Vec2f *c, f32 *t, Vec2f *p0, Vec2f *p1, Vec2f *out, f32 *s) {
    f32 dx = p1->x - p0->x;
    f32 dy = p1->y - p0->y;
    f32 inv_dx = 1.0f / dx;
    f32 inv_dy = 1.0f / dy;
    f32 t1;
    f32 t2;
    f32 minus_slope;
    f32 u;
    f32 s1;
    f32 s2;
    s32 count;

    if (fabsf(dx) > fabsf(dy)) {
        minus_slope = -dy * inv_dx;
        count = RR_solveQuadratic(a->y + b->y - (c->y + c->y) + minus_slope * (a->x + b->x - (c->x + c->x)),
                                  2.0f * (c->y - a->y + minus_slope * (c->x - a->x)),
                                  a->y - p0->y + minus_slope * (a->x - p0->x), &t1, &t2);
        if (count > 0) {
            if (count >= 2) {
                u = 1.0f - t1;
                s1 = u * u * a->x + t1 * t1 * b->x + (t1 + t1) * u * c->x - p0->x;
                s1 *= inv_dx;
                u = 1.0f - t2;
                s2 = u * u * a->x + t2 * t2 * b->x + (t2 + t2) * u * c->x - p0->x;
                s2 *= inv_dx;
                if (fabsf(s1) > fabsf(s2)) {
                    *s = s2;
                    *t = t2;
                } else if (fabsf(s2) > fabsf(s1)) {
                    *s = s1;
                    *t = t1;
                } else if (s1 > s2) {
                    *s = s1;
                    *t = t1;
                } else {
                    *s = s2;
                    *t = t2;
                }
                RR_bezier2Point(a, b, c, out, *t);
                return 1;
            }
            u = 1.0f - t1;
            s1 = u * u * a->x + t1 * t1 * b->x + (t1 + t1) * u * c->x - p0->x;
            s1 *= inv_dx;
            *s = s1;
            *t = t1;
            RR_bezier2Point(a, b, c, out, *t);
            return 1;
        }
    } else if (fabsf(dy) > 0.001f) {
        minus_slope = -dx * inv_dy;
        count = RR_solveQuadratic(a->x + b->x - (c->x + c->x) + minus_slope * (a->y + b->y - (c->y + c->y)),
                                  2.0f * (c->x - a->x + minus_slope * (c->y - a->y)),
                                  a->x - p0->x + minus_slope * (a->y - p0->y), &t1, &t2);
        if (count > 0) {
            if (count >= 2) {
                u = 1.0f - t1;
                s1 = u * u * a->y + t1 * t1 * b->y + (t1 + t1) * u * c->y - p0->y;
                s1 *= inv_dy;
                u = 1.0f - t2;
                s2 = u * u * a->y + t2 * t2 * b->y + (t2 + t2) * u * c->y - p0->y;
                s2 *= inv_dy;
                if (fabsf(s1) > fabsf(s2)) {
                    *s = s2;
                    *t = t2;
                } else if (fabsf(s2) > fabsf(s1)) {
                    *s = s1;
                    *t = t1;
                } else if (s1 > s2) {
                    *s = s1;
                    *t = t1;
                } else {
                    *s = s2;
                    *t = t2;
                }
                RR_bezier2Point(a, b, c, out, *t);
                return 1;
            }
            u = 1.0f - t1;
            s1 = u * u * a->y + t1 * t1 * b->y + (t1 + t1) * u * c->y - p0->y;
            s1 *= inv_dy;
            *s = s1;
            *t = t1;
            RR_bezier2Point(a, b, c, out, *t);
            return 1;
        }
    }
    return 0;
}

// Like RR_bezier2CrossLine, but prefers the crossing whose t is on the curve (0 to 1), or nearest to it; the
// smaller |s| decides only when both are on it.
s32 RR_bezier2CrossLineOnCurve(Vec2f *a, Vec2f *b, Vec2f *c, f32 *t, Vec2f *p0, Vec2f *p1, Vec2f *out, f32 *s) {
    f32 dx = p1->x - p0->x;
    f32 dy = p1->y - p0->y;
    f32 inv_dx = 1.0f / dx;
    f32 inv_dy = 1.0f / dy;
    f32 t1;
    f32 t2;
    f32 minus_slope;
    f32 u;
    f32 s1;
    f32 s2;
    f32 outside1;
    f32 outside2;
    s32 count;

    if (fabsf(dx) > fabsf(dy)) {
        minus_slope = -dy * inv_dx;
        count = RR_solveQuadratic(a->y + b->y - (c->y + c->y) + minus_slope * (a->x + b->x - (c->x + c->x)),
                                  2.0f * (c->y - a->y + minus_slope * (c->x - a->x)),
                                  a->y - p0->y + minus_slope * (a->x - p0->x), &t1, &t2);
        if (count > 0) {
            if (count >= 2) {
                outside1 = RR_outsideRange(t1, 0.0f, 1.0f);
                outside2 = RR_outsideRange(t2, 0.0f, 1.0f);
                u = 1.0f - t1;
                s1 = u * u * a->x + t1 * t1 * b->x + (t1 + t1) * u * c->x - p0->x;
                s1 *= inv_dx;
                u = 1.0f - t2;
                s2 = u * u * a->x + t2 * t2 * b->x + (t2 + t2) * u * c->x - p0->x;
                s2 *= inv_dx;
                if (outside1 == 0.0f && outside1 == outside2) {
                    if (fabsf(s1) < fabsf(s2)) {
                        *s = s1;
                        *t = t1;
                    } else {
                        *s = s2;
                        *t = t2;
                    }
                } else if (outside1 <= outside2) {
                    *s = s1;
                    *t = t1;
                } else {
                    *s = s2;
                    *t = t2;
                }
                RR_bezier2Point(a, b, c, out, *t);
                return 1;
            }
            u = 1.0f - t1;
            s1 = u * u * a->x + t1 * t1 * b->x + (t1 + t1) * u * c->x - p0->x;
            s1 *= inv_dx;
            *s = s1;
            *t = t1;
            RR_bezier2Point(a, b, c, out, *t);
            return 1;
        }
    } else if (fabsf(dy) > 0.001f) {
        minus_slope = -dx * inv_dy;
        count = RR_solveQuadratic(a->x + b->x - (c->x + c->x) + minus_slope * (a->y + b->y - (c->y + c->y)),
                                  2.0f * (c->x - a->x + minus_slope * (c->y - a->y)),
                                  a->x - p0->x + minus_slope * (a->y - p0->y), &t1, &t2);
        if (count > 0) {
            if (count >= 2) {
                outside1 = RR_outsideRange(t1, 0.0f, 1.0f);
                outside2 = RR_outsideRange(t2, 0.0f, 1.0f);
                u = 1.0f - t1;
                s1 = u * u * a->y + t1 * t1 * b->y + (t1 + t1) * u * c->y - p0->y;
                s1 *= inv_dy;
                u = 1.0f - t2;
                s2 = u * u * a->y + t2 * t2 * b->y + (t2 + t2) * u * c->y - p0->y;
                s2 *= inv_dy;
                if (outside1 == 0.0f && outside1 == outside2) {
                    if (fabsf(s1) < fabsf(s2)) {
                        *s = s1;
                        *t = t1;
                    } else {
                        *s = s2;
                        *t = t2;
                    }
                } else if (outside1 <= outside2) {
                    *s = s1;
                    *t = t1;
                } else {
                    *s = s2;
                    *t = t2;
                }
                RR_bezier2Point(a, b, c, out, *t);
                return 1;
            }
            u = 1.0f - t1;
            s1 = u * u * a->y + t1 * t1 * b->y + (t1 + t1) * u * c->y - p0->y;
            s1 *= inv_dy;
            *s = s1;
            *t = t1;
            RR_bezier2Point(a, b, c, out, *t);
            return 1;
        }
    }
    return 0;
}

// Matched by a library signature as osBbUsbDevGetHandle, but it's game code.
s32 RR_returnMinusOne(void) {
    return -1;
}

// Length of the curve's control polygon cut once (a, mid of a-c, mid of c-b, b).
f32 RR_bezier2LengthRough(Vec2f *a, Vec2f *b, Vec2f *c) {
    Vec2f mid[2];
    f32 len;

    mid[0].x = (a->x + c->x) * 0.5f;
    mid[0].y = (a->y + c->y) * 0.5f;
    mid[1].x = (b->x + c->x) * 0.5f;
    mid[1].y = (b->y + c->y) * 0.5f;
    len = 0.0f;
    len += RR_vec2Distance(a, &mid[0]);
    len += RR_vec2Distance(&mid[0], &mid[1]);
    return len + RR_vec2Distance(&mid[1], b);
}

// Rough distance from p to the curve, using the same polygon.
f32 RR_bezier2DistanceRough(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *p) {
    Vec2f mid[2];
    f32 best;
    f32 dist;

    mid[0].x = (a->x + c->x) * 0.5f;
    mid[0].y = (a->y + c->y) * 0.5f;
    mid[1].x = (b->x + c->x) * 0.5f;
    mid[1].y = (b->y + c->y) * 0.5f;
    best = RR_vec2SegmentDistance(a, &mid[0], p);
    dist = RR_vec2SegmentDistance(&mid[0], &mid[1], p);
    if (dist < best) {
        best = dist;
    }
    dist = RR_vec2SegmentDistance(&mid[1], b, p);
    if (dist < best) {
        best = dist;
    }
    return best;
}

// Curve length, summed over 1000 steps.
f32 RR_bezier2Length(Vec2f *a, Vec2f *b, Vec2f *c) {
    Vec2f prev;
    Vec2f cur;
    f32 length;
    s32 i;

    RR_vec2Copy(a, &prev);
    length = 0.0f;
    for (i = 1; i <= 1000; i++) {
        RR_bezier2Point(a, b, c, &cur, i * 0.001f);
        length += RR_vec2Distance(&prev, &cur);
        RR_vec2Copy(&cur, &prev);
    }
    return length;
}
