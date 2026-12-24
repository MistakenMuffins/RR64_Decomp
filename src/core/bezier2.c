// Quadratic Bezier curves in 2D (0x80017050 - 0x80018018). A curve runs from a to b
// with control point c.
#include "common.h"

f32 RR_vec2Normalize(Vec2f *v);
f32 RR_vec2Length(Vec2f *v);
void RR_bezier2Tangent(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
f32 RR_outsideRange(f32 x, f32 lo, f32 hi);
f32 RR_vec2Distance(Vec2f *a, Vec2f *b);
f32 RR_vec2SegmentDistance(Vec2f *a, Vec2f *b, Vec2f *p);
void RR_vec2Copy(Vec2f *src, Vec2f *dst);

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

// Where the curve crosses the line through p0 and p1: t on the curve, the point, and s along the line (0 at p0,
// 1 at p1). Of two crossings it takes the one with the smaller |s|. Returns 0 if there is none.
s32 RR_bezier2CrossLine(Vec2f *a, Vec2f *b, Vec2f *c, f32 *t, Vec2f *p0, Vec2f *p1, Vec2f *out, f32 *s) {
    f32 dx = p1->x - p0->x;
    f32 dy = p1->y - p0->y;
    f32 ix = 1.0f / dx;
    f32 iy = 1.0f / dy;
    f32 r1;
    f32 r2;
    f32 k;
    f32 u;
    f32 s1;
    f32 s2;
    s32 n;

    if (fabsf(dx) > fabsf(dy)) {
        k = -dy * ix;
        n = RR_solveQuadratic(a->y + b->y - (c->y + c->y) + k * (a->x + b->x - (c->x + c->x)),
                              2.0f * (c->y - a->y + k * (c->x - a->x)),
                              a->y - p0->y + k * (a->x - p0->x), &r1, &r2);
        if (n > 0) {
            if (n >= 2) {
                u = 1.0f - r1;
                s1 = u * u * a->x + r1 * r1 * b->x + (r1 + r1) * u * c->x - p0->x;
                s1 *= ix;
                u = 1.0f - r2;
                s2 = u * u * a->x + r2 * r2 * b->x + (r2 + r2) * u * c->x - p0->x;
                s2 *= ix;
                if (fabsf(s1) > fabsf(s2)) {
                    *s = s2;
                    *t = r2;
                } else if (fabsf(s2) > fabsf(s1)) {
                    *s = s1;
                    *t = r1;
                } else if (s1 > s2) {
                    *s = s1;
                    *t = r1;
                } else {
                    *s = s2;
                    *t = r2;
                }
                RR_bezier2Point(a, b, c, out, *t);
                return 1;
            }
            u = 1.0f - r1;
            s1 = u * u * a->x + r1 * r1 * b->x + (r1 + r1) * u * c->x - p0->x;
            s1 *= ix;
            *s = s1;
            *t = r1;
            RR_bezier2Point(a, b, c, out, *t);
            return 1;
        }
    } else if (fabsf(dy) > 0.001f) {
        k = -dx * iy;
        n = RR_solveQuadratic(a->x + b->x - (c->x + c->x) + k * (a->y + b->y - (c->y + c->y)),
                              2.0f * (c->x - a->x + k * (c->y - a->y)),
                              a->x - p0->x + k * (a->y - p0->y), &r1, &r2);
        if (n > 0) {
            if (n >= 2) {
                u = 1.0f - r1;
                s1 = u * u * a->y + r1 * r1 * b->y + (r1 + r1) * u * c->y - p0->y;
                s1 *= iy;
                u = 1.0f - r2;
                s2 = u * u * a->y + r2 * r2 * b->y + (r2 + r2) * u * c->y - p0->y;
                s2 *= iy;
                if (fabsf(s1) > fabsf(s2)) {
                    *s = s2;
                    *t = r2;
                } else if (fabsf(s2) > fabsf(s1)) {
                    *s = s1;
                    *t = r1;
                } else if (s1 > s2) {
                    *s = s1;
                    *t = r1;
                } else {
                    *s = s2;
                    *t = r2;
                }
                RR_bezier2Point(a, b, c, out, *t);
                return 1;
            }
            u = 1.0f - r1;
            s1 = u * u * a->y + r1 * r1 * b->y + (r1 + r1) * u * c->y - p0->y;
            s1 *= iy;
            *s = s1;
            *t = r1;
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
    f32 ix = 1.0f / dx;
    f32 iy = 1.0f / dy;
    f32 r1;
    f32 r2;
    f32 k;
    f32 u;
    f32 s1;
    f32 s2;
    f32 d1;
    f32 d2;
    s32 n;

    if (fabsf(dx) > fabsf(dy)) {
        k = -dy * ix;
        n = RR_solveQuadratic(a->y + b->y - (c->y + c->y) + k * (a->x + b->x - (c->x + c->x)),
                              2.0f * (c->y - a->y + k * (c->x - a->x)),
                              a->y - p0->y + k * (a->x - p0->x), &r1, &r2);
        if (n > 0) {
            if (n >= 2) {
                d1 = RR_outsideRange(r1, 0.0f, 1.0f);
                d2 = RR_outsideRange(r2, 0.0f, 1.0f);
                u = 1.0f - r1;
                s1 = u * u * a->x + r1 * r1 * b->x + (r1 + r1) * u * c->x - p0->x;
                s1 *= ix;
                u = 1.0f - r2;
                s2 = u * u * a->x + r2 * r2 * b->x + (r2 + r2) * u * c->x - p0->x;
                s2 *= ix;
                if (d1 == 0.0f && d1 == d2) {
                    if (fabsf(s1) < fabsf(s2)) {
                        *s = s1;
                        *t = r1;
                    } else {
                        *s = s2;
                        *t = r2;
                    }
                } else if (d1 <= d2) {
                    *s = s1;
                    *t = r1;
                } else {
                    *s = s2;
                    *t = r2;
                }
                RR_bezier2Point(a, b, c, out, *t);
                return 1;
            }
            u = 1.0f - r1;
            s1 = u * u * a->x + r1 * r1 * b->x + (r1 + r1) * u * c->x - p0->x;
            s1 *= ix;
            *s = s1;
            *t = r1;
            RR_bezier2Point(a, b, c, out, *t);
            return 1;
        }
    } else if (fabsf(dy) > 0.001f) {
        k = -dx * iy;
        n = RR_solveQuadratic(a->x + b->x - (c->x + c->x) + k * (a->y + b->y - (c->y + c->y)),
                              2.0f * (c->x - a->x + k * (c->y - a->y)),
                              a->x - p0->x + k * (a->y - p0->y), &r1, &r2);
        if (n > 0) {
            if (n >= 2) {
                d1 = RR_outsideRange(r1, 0.0f, 1.0f);
                d2 = RR_outsideRange(r2, 0.0f, 1.0f);
                u = 1.0f - r1;
                s1 = u * u * a->y + r1 * r1 * b->y + (r1 + r1) * u * c->y - p0->y;
                s1 *= iy;
                u = 1.0f - r2;
                s2 = u * u * a->y + r2 * r2 * b->y + (r2 + r2) * u * c->y - p0->y;
                s2 *= iy;
                if (d1 == 0.0f && d1 == d2) {
                    if (fabsf(s1) < fabsf(s2)) {
                        *s = s1;
                        *t = r1;
                    } else {
                        *s = s2;
                        *t = r2;
                    }
                } else if (d1 <= d2) {
                    *s = s1;
                    *t = r1;
                } else {
                    *s = s2;
                    *t = r2;
                }
                RR_bezier2Point(a, b, c, out, *t);
                return 1;
            }
            u = 1.0f - r1;
            s1 = u * u * a->y + r1 * r1 * b->y + (r1 + r1) * u * c->y - p0->y;
            s1 *= iy;
            *s = s1;
            *t = r1;
            RR_bezier2Point(a, b, c, out, *t);
            return 1;
        }
    }
    return 0;
}

// Matched by a library signature as osBbUsbDevGetHandle, but it's game code.
s32 func_80017DB4(void) {
    return -1;
}

// Length of the curve's control polygon cut once (a, mid of a-c, mid of c-b, b).
f32 RR_bezier2LengthRough(Vec2f *a, Vec2f *b, Vec2f *c) {
    Vec2f m[2];
    f32 len;

    m[0].x = (a->x + c->x) * 0.5f;
    m[0].y = (a->y + c->y) * 0.5f;
    m[1].x = (b->x + c->x) * 0.5f;
    m[1].y = (b->y + c->y) * 0.5f;
    len = 0.0f;
    len += RR_vec2Distance(a, &m[0]);
    len += RR_vec2Distance(&m[0], &m[1]);
    return len + RR_vec2Distance(&m[1], b);
}

// Rough distance from p to the curve, using the same polygon.
f32 RR_bezier2DistanceRough(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *p) {
    Vec2f m[2];
    f32 best;
    f32 d;

    m[0].x = (a->x + c->x) * 0.5f;
    m[0].y = (a->y + c->y) * 0.5f;
    m[1].x = (b->x + c->x) * 0.5f;
    m[1].y = (b->y + c->y) * 0.5f;
    best = RR_vec2SegmentDistance(a, &m[0], p);
    d = RR_vec2SegmentDistance(&m[0], &m[1], p);
    if (d < best) {
        best = d;
    }
    d = RR_vec2SegmentDistance(&m[1], b, p);
    if (d < best) {
        best = d;
    }
    return best;
}

// Curve length, summed over 1000 steps.
f32 RR_bezier2Length(Vec2f *a, Vec2f *b, Vec2f *c) {
    Vec2f prev;
    Vec2f cur;
    f32 len;
    s32 i;

    RR_vec2Copy(a, &prev);
    len = 0.0f;
    for (i = 1; i <= 1000; i++) {
        RR_bezier2Point(a, b, c, &cur, i * 0.001f);
        len += RR_vec2Distance(&prev, &cur);
        RR_vec2Copy(&cur, &prev);
    }
    return len;
}
