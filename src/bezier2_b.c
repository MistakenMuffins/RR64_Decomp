// The rest of bezier2.c (0x80017DB4 - 0x80018018). It is a separate file here only
// because bezier2_cross_line and func_80017888, which sit between, are still asm.
#include "common.h"

void bezier2_point(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
f32 vec2_distance(Vec2f *a, Vec2f *b);
f32 vec2_segment_distance(Vec2f *a, Vec2f *b, Vec2f *p);
void vec2_copy(Vec2f *src, Vec2f *dst);

// Matched by a library signature as osBbUsbDevGetHandle, but it's game code.
s32 func_80017DB4(void) {
    return -1;
}

// Length of the curve's control polygon cut once (a, mid of a-c, mid of c-b, b).
f32 bezier2_length_rough(Vec2f *a, Vec2f *b, Vec2f *c) {
    Vec2f m[2];
    f32 len;

    m[0].x = (a->x + c->x) * 0.5f;
    m[0].y = (a->y + c->y) * 0.5f;
    m[1].x = (b->x + c->x) * 0.5f;
    m[1].y = (b->y + c->y) * 0.5f;
    len = 0.0f;
    len += vec2_distance(a, &m[0]);
    len += vec2_distance(&m[0], &m[1]);
    return len + vec2_distance(&m[1], b);
}

// Rough distance from p to the curve, using the same polygon.
f32 bezier2_distance_rough(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *p) {
    Vec2f m[2];
    f32 best;
    f32 d;

    m[0].x = (a->x + c->x) * 0.5f;
    m[0].y = (a->y + c->y) * 0.5f;
    m[1].x = (b->x + c->x) * 0.5f;
    m[1].y = (b->y + c->y) * 0.5f;
    best = vec2_segment_distance(a, &m[0], p);
    d = vec2_segment_distance(&m[0], &m[1], p);
    if (d < best) {
        best = d;
    }
    d = vec2_segment_distance(&m[1], b, p);
    if (d < best) {
        best = d;
    }
    return best;
}

// Curve length, summed over 1000 steps.
f32 bezier2_length(Vec2f *a, Vec2f *b, Vec2f *c) {
    Vec2f prev;
    Vec2f cur;
    f32 len;
    s32 i;

    vec2_copy(a, &prev);
    len = 0.0f;
    for (i = 1; i <= 1000; i++) {
        bezier2_point(a, b, c, &cur, i * 0.001f);
        len += vec2_distance(&prev, &cur);
        vec2_copy(&cur, &prev);
    }
    return len;
}
