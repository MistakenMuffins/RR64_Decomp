// Quaternion helpers (0x80015040 - 0x80015534). Vec4f holds x, y, z (the vector
// part) and w (the scalar). The file starts after the stray words at 0x80015034.
#include "common.h"

void func_80012DA0(Vec3f *src, Vec3f *dst);
void func_8001344C(Vec3f *src, Vec3f *dst);
f32 vec3_normalize(Vec3f *v);
void vec3_cross(Vec3f *a, Vec3f *b, Vec3f *out);
f32 vec3_dot(Vec3f *a, Vec3f *b);

f32 quat_length(Vec4f *q);
f32 quat_length_sq(Vec4f *q);
void quat_conjugate(Vec4f *q, Vec4f *out);
void quat_mul(Vec4f *a, Vec4f *b, Vec4f *out);

// Unit-length copy of q. Returns the old length; no zero check.
f32 quat_normalize(Vec4f *q, Vec4f *out) {
    f32 len = quat_length(q);
    f32 inv = 1.0f / len;

    out->x = q->x * inv;
    out->y = q->y * inv;
    out->z = q->z * inv;
    out->w = q->w * inv;
    return len;
}

f32 quat_length(Vec4f *q) {
    return sqrtf(quat_length_sq(q));
}

f32 quat_length_sq(Vec4f *q) {
    return q->x * q->x + q->y * q->y + q->z * q->z + q->w * q->w;
}

void quat_add(Vec4f *a, Vec4f *b, Vec4f *out) {
    out->x = a->x + b->x;
    out->y = a->y + b->y;
    out->z = a->z + b->z;
    out->w = a->w + b->w;
}

// Hamilton product: out = a * b (xyz is the vector part, w the scalar).
void quat_mul(Vec4f *a, Vec4f *b, Vec4f *out) {
    Vec3f va;
    Vec3f vb;
    Vec3f c;

    func_8001344C((Vec3f *)a, &va);
    func_8001344C((Vec3f *)b, &vb);
    vec3_cross(&va, &vb, &c);
    out->x = c.x + a->w * vb.x + b->w * va.x;
    out->y = c.y + a->w * vb.y + b->w * va.y;
    out->z = c.z + a->w * vb.z + b->w * va.z;
    out->w = a->w * b->w - vec3_dot(&va, &vb);
}

void quat_conjugate(Vec4f *q, Vec4f *out) {
    out->x = -q->x;
    out->y = -q->y;
    out->z = -q->z;
    out->w = q->w;
}

void quat_inverse(Vec4f *q, Vec4f *out) {
    f32 inv = 1.0f / quat_length_sq(q);

    quat_conjugate(q, out);
    out->x *= inv;
    out->y *= inv;
    out->z *= inv;
    out->w *= inv;
}

// Rotates v by the unit quaternion q: out = q * v * conj(q).
void quat_rotate(Vec4f *q, Vec3f *v, Vec3f *out) {
    Vec4f conj;
    Vec4f p;
    Vec4f r;
    Vec4f t;

    quat_conjugate(q, &conj);
    func_80012DA0(v, (Vec3f *)&p);
    p.w = 0.0f;
    quat_mul(q, &p, &t);
    quat_mul(&t, &conj, &r);
    func_8001344C((Vec3f *)&r, out);
}

// The three axes (rows of the rotation matrix) of q, each normalised.
void quat_to_axes(Vec4f *q, Vec3f *x, Vec3f *y, Vec3f *z) {
    x->x = 1.0f - 2.0f * (q->y * q->y + q->z * q->z);
    x->y = 2.0f * (q->x * q->y + q->w * q->z);
    x->z = 2.0f * (q->x * q->z - q->w * q->y);
    vec3_normalize(x);
    y->x = 2.0f * (q->y * q->x - q->w * q->z);
    y->y = 1.0f - 2.0f * (q->x * q->x + q->z * q->z);
    y->z = 2.0f * (q->y * q->z + q->w * q->x);
    vec3_normalize(y);
    z->x = 2.0f * (q->z * q->x + q->w * q->y);
    z->y = 2.0f * (q->z * q->y - q->w * q->x);
    z->z = 1.0f - 2.0f * (q->x * q->x + q->y * q->y);
    vec3_normalize(z);
}
