// 2D and 3D vector helpers (0x80012870 - 0x80012B9C).
// The original file may start earlier or run further; these are the
// functions matched so far.

#include "common.h"

void func_80012D3C(Vec3f *src, Vec3f *dst);

f32 vec2_dot(Vec2f *a, Vec2f *b) {
    return a->x * b->x + a->y * b->y;
}

// Scales v to length 1 in place. Returns its old length.
f32 vec2_normalize(Vec2f *v) {
    f32 len = sqrtf(v->x * v->x + v->y * v->y);

    if (len != 0.0f) {
        f32 inv = 1.0f / len;
        v->x *= inv;
        v->y *= inv;
    }
    return len;
}

f32 vec2_length(Vec2f *v) {
    return sqrtf(v->x * v->x + v->y * v->y);
}

f32 vec2_distance(Vec2f *a, Vec2f *b) {
    f32 dx = a->x - b->x;
    f32 dy = a->y - b->y;
    return sqrtf(dx * dx + dy * dy);
}

f32 vec2_distance_sq(Vec2f *a, Vec2f *b) {
    f32 dx = a->x - b->x;
    f32 dy = a->y - b->y;
    return dx * dx + dy * dy;
}

void vec2_add(Vec2f *a, Vec2f *b, Vec2f *out) {
    out->x = a->x + b->x;
    out->y = a->y + b->y;
}

void vec2_sub(Vec2f *a, Vec2f *b, Vec2f *out) {
    out->x = a->x - b->x;
    out->y = a->y - b->y;
}

void vec2_copy(Vec2f *src, Vec2f *dst) {
    dst->x = src->x;
    dst->y = src->y;
}

// Same code as vec2_copy; the original probably had three names for it.
void func_80012A30(Vec2f *src, Vec2f *dst) {
    dst->x = src->x;
    dst->y = src->y;
}

void func_80012A44(Vec2f *src, Vec2f *dst) {
    dst->x = src->x;
    dst->y = src->y;
}

void vec3_cross(Vec3f *a, Vec3f *b, Vec3f *out) {
    Vec3f tmp;

    tmp.x = a->y * b->z - b->y * a->z;
    tmp.y = a->z * b->x - b->z * a->x;
    tmp.z = a->x * b->y - b->x * a->y;
    func_80012D3C(&tmp, out);
}

f32 vec3_dot(Vec3f *a, Vec3f *b) {
    return a->x * b->x + a->y * b->y + a->z * b->z;
}

// Scales v to length 1 in place. Returns its old length.
f32 vec3_normalize(Vec3f *v) {
    f32 len = sqrtf(v->x * v->x + v->y * v->y + v->z * v->z);

    if (len != 0.0f) {
        f32 inv = 1.0f / len;
        v->x *= inv;
        v->y *= inv;
        v->z *= inv;
    }
    return len;
}
