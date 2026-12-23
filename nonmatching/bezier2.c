// RR_bezier2CrossLine (0x80017414): best attempt, 101 of 285 instructions differ.
// The shape is right (each branch calls RR_bezier2Point itself; flipped compares put
// r1 in $f20 as the ROM does). Left: the ROM loads 1.0f first and keeps out in $s6,
// and the float register choices in the head and the two-root pick differ.

#include "common.h"

void RR_bezier2Point(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
s32 RR_solveQuadratic(f32 a, f32 b, f32 c, f32 *r1, f32 *r2);

#define BEZ(a, b, c, t) ((1.0f - (t)) * (1.0f - (t)) * (a) + (t) * (t) * (b) + ((t) + (t)) * (1.0f - (t)) * (c))

s32 RR_bezier2CrossLine(Vec2f *a, Vec2f *b, Vec2f *c, f32 *t, Vec2f *p0, Vec2f *p1, Vec2f *out, f32 *s) {
    f32 dx = p1->x - p0->x;
    f32 dy = p1->y - p0->y;
    f32 ix = 1.0f / dx;
    f32 iy = 1.0f / dy;
    f32 r1, r2;
    f32 k;
    f32 s1, s2;
    s32 n;

    if (fabsf(dy) < fabsf(dx)) {
        k = -dy * ix;
        n = RR_solveQuadratic((a->y + b->y - (c->y + c->y)) + k * (a->x + b->x - (c->x + c->x)),
                            2.0f * ((c->y - a->y) + k * (c->x - a->x)),
                            (a->y - p0->y) + k * (a->x - p0->x), &r1, &r2);
        if (n <= 0) {
            return 0;
        }
        if (n >= 2) {
            s1 = (BEZ(a->x, b->x, c->x, r1) - p0->x) * ix;
            s2 = (BEZ(a->x, b->x, c->x, r2) - p0->x) * ix;
            if (fabsf(s1) > fabsf(s2)) {
                *s = s2;
                *t = r2;
            } else if (fabsf(s2) > fabsf(s1)) {
                *s = s1;
                *t = r1;
            } else if (!(s2 < s1)) {
                *s = s2;
                *t = r2;
            } else {
                *s = s1;
                *t = r1;
            }
            RR_bezier2Point(a, b, c, out, *t);
            return 1;
        } else {
            *s = (BEZ(a->x, b->x, c->x, r1) - p0->x) * ix;
            *t = r1;
            RR_bezier2Point(a, b, c, out, *t);
            return 1;
        }
    } else if (fabsf(dy) > 0.001f) {
        k = -dx * iy;
        n = RR_solveQuadratic((a->x + b->x - (c->x + c->x)) + k * (a->y + b->y - (c->y + c->y)),
                            2.0f * ((c->x - a->x) + k * (c->y - a->y)),
                            (a->x - p0->x) + k * (a->y - p0->y), &r1, &r2);
        if (n <= 0) {
            return 0;
        }
        if (n >= 2) {
            s1 = (BEZ(a->y, b->y, c->y, r1) - p0->y) * iy;
            s2 = (BEZ(a->y, b->y, c->y, r2) - p0->y) * iy;
            if (fabsf(s1) > fabsf(s2)) {
                *s = s2;
                *t = r2;
            } else if (fabsf(s2) > fabsf(s1)) {
                *s = s1;
                *t = r1;
            } else if (!(s2 < s1)) {
                *s = s2;
                *t = r2;
            } else {
                *s = s1;
                *t = r1;
            }
            RR_bezier2Point(a, b, c, out, *t);
            return 1;
        } else {
            *s = (BEZ(a->y, b->y, c->y, r1) - p0->y) * iy;
            *t = r1;
            RR_bezier2Point(a, b, c, out, *t);
            return 1;
        }
    } else {
        return 0;
    }
    RR_bezier2Point(a, b, c, out, *t);
    return 1;
}
