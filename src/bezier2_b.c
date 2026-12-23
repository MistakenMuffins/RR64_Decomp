// The rest of bezier2.c (0x80017DB4 - 0x80018018). It is a separate file here only
// because RR_bezier2CrossLine and func_80017888, which sit between, are still asm.
#include "common.h"

void RR_bezier2Point(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
f32 RR_vec2Distance(Vec2f *a, Vec2f *b);
f32 RR_vec2SegmentDistance(Vec2f *a, Vec2f *b, Vec2f *p);
void RR_vec2Copy(Vec2f *src, Vec2f *dst);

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
