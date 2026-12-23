// Quaternion helpers (0x80015040 - 0x80015C10). Vec4f holds x, y, z (the vector
// part) and w (the scalar). The file starts after the stray words at 0x80015034.
#include "common.h"

void func_80012DA0(Vec3f *src, Vec3f *dst);
void func_8001344C(Vec3f *src, Vec3f *dst);
f32 RR_vec3Normalize(Vec3f *v);
void RR_vec3Cross(Vec3f *a, Vec3f *b, Vec3f *out);
f32 RR_vec3Dot(Vec3f *a, Vec3f *b);
void RR_vec4cToVec4f(Vec4c *in, Vec4f *out);
f32 RR_angleWrap(f32 a);
f32 RR_atan2Fast(f32 y, f32 x);
f32 RR_sqrtfSafe(f32 x);
f32 func_8009C9F0(f32 x);
f32 func_8009CAA0(f32 x);

f32 RR_quatLength(Vec4f *q);
f32 RR_quatLengthSq(Vec4f *q);
void RR_quatConjugate(Vec4f *q, Vec4f *out);
void RR_quatMul(Vec4f *a, Vec4f *b, Vec4f *out);

// Unit-length copy of q. Returns the old length; no zero check.
f32 RR_quatNormalize(Vec4f *q, Vec4f *out) {
    f32 len = RR_quatLength(q);
    f32 inv = 1.0f / len;

    out->x = q->x * inv;
    out->y = q->y * inv;
    out->z = q->z * inv;
    out->w = q->w * inv;
    return len;
}

f32 RR_quatLength(Vec4f *q) {
    return sqrtf(RR_quatLengthSq(q));
}

f32 RR_quatLengthSq(Vec4f *q) {
    return q->x * q->x + q->y * q->y + q->z * q->z + q->w * q->w;
}

void RR_quatAdd(Vec4f *a, Vec4f *b, Vec4f *out) {
    out->x = a->x + b->x;
    out->y = a->y + b->y;
    out->z = a->z + b->z;
    out->w = a->w + b->w;
}

// Hamilton product: out = a * b (xyz is the vector part, w the scalar).
void RR_quatMul(Vec4f *a, Vec4f *b, Vec4f *out) {
    Vec3f va;
    Vec3f vb;
    Vec3f c;

    func_8001344C((Vec3f *)a, &va);
    func_8001344C((Vec3f *)b, &vb);
    RR_vec3Cross(&va, &vb, &c);
    out->x = c.x + a->w * vb.x + b->w * va.x;
    out->y = c.y + a->w * vb.y + b->w * va.y;
    out->z = c.z + a->w * vb.z + b->w * va.z;
    out->w = a->w * b->w - RR_vec3Dot(&va, &vb);
}

void RR_quatConjugate(Vec4f *q, Vec4f *out) {
    out->x = -q->x;
    out->y = -q->y;
    out->z = -q->z;
    out->w = q->w;
}

void RR_quatInverse(Vec4f *q, Vec4f *out) {
    f32 inv = 1.0f / RR_quatLengthSq(q);

    RR_quatConjugate(q, out);
    out->x *= inv;
    out->y *= inv;
    out->z *= inv;
    out->w *= inv;
}

// Rotates v by the unit quaternion q: out = q * v * conj(q).
void RR_quatRotate(Vec4f *q, Vec3f *v, Vec3f *out) {
    Vec4f conj;
    Vec4f p;
    Vec4f r;
    Vec4f t;

    RR_quatConjugate(q, &conj);
    func_80012DA0(v, (Vec3f *)&p);
    p.w = 0.0f;
    RR_quatMul(q, &p, &t);
    RR_quatMul(&t, &conj, &r);
    func_8001344C((Vec3f *)&r, out);
}

// The three axes (rows of the rotation matrix) of q, each normalised.
void RR_quatToAxes(Vec4f *q, Vec3f *x, Vec3f *y, Vec3f *z) {
    x->x = 1.0f - 2.0f * (q->y * q->y + q->z * q->z);
    x->y = 2.0f * (q->x * q->y + q->w * q->z);
    x->z = 2.0f * (q->x * q->z - q->w * q->y);
    RR_vec3Normalize(x);
    y->x = 2.0f * (q->y * q->x - q->w * q->z);
    y->y = 1.0f - 2.0f * (q->x * q->x + q->z * q->z);
    y->z = 2.0f * (q->y * q->z + q->w * q->x);
    RR_vec3Normalize(y);
    z->x = 2.0f * (q->z * q->x + q->w * q->y);
    z->y = 2.0f * (q->z * q->y - q->w * q->x);
    z->z = 1.0f - 2.0f * (q->x * q->x + q->y * q->y);
    RR_vec3Normalize(z);
}

// Euler angles (out->x, y, z) of the rotation whose axes are x, y and z.
void RR_axesToEuler(Vec3f *x, Vec3f *y, Vec3f *z, Vec3f *out) {
    f32 c;

    out->y = -func_8009CAA0(x->z);
    c = RR_sqrtfSafe(1.0f - -x->z * -x->z);
    if (c != 0.0f) {
        f32 a;

        out->z = RR_angleWrap(RR_atan2Fast(x->y, x->x));
        out->x = a = func_8009C9F0(z->z / c);
        if (y->z < 0.0f) {
            out->x = -a;
        }
    } else {
        out->z = 0.0f;
        out->x = RR_angleWrap(RR_atan2Fast(x->z * z->y, z->x));
    }
}

// Spherical interpolation from a to b by t, the short way round. t is reused
// for b's weight (that is what puts it in the same register as the ROM).
void RR_quatSlerp(f32 t, Vec4f *a, Vec4f *b, Vec4f *out) {
    f32 cosom = a->x * b->x + a->y * b->y + a->z * b->z + a->w * b->w;
    f32 sign;
    f32 s0;
    f32 omega;
    f32 sinom;

    if (cosom < 0.0f) {
        sign = -1.0f;
        cosom = -cosom;
    } else {
        sign = 1.0f;
    }
    if (1.0f - cosom < 0.001f) {
        s0 = 1.0f - t;
        t = t * sign;
    } else {
        omega = func_8009C9F0(cosom);
        sinom = __sinf(omega);
        s0 = __sinf((1.0f - t) * omega) / sinom;
        t = sign * __sinf(t * omega) / sinom;
    }
    out->x = t * b->x + s0 * a->x;
    out->y = t * b->y + s0 * a->y;
    out->z = t * b->z + s0 * a->z;
    out->w = t * b->w + s0 * a->w;
}

// RR_quatSlerp on packed quaternions (each -127..127).
void RR_quatSlerpPacked(f32 t, Vec4c *a, Vec4c *b, Vec4f *out) {
    Vec4f fa;
    Vec4f fb;

    RR_vec4cToVec4f(a, &fa);
    RR_vec4cToVec4f(b, &fb);
    RR_quatSlerp(t, &fa, &fb, out);
}

// Quaternion for the Euler angles e (radians), normalised.
void RR_eulerToQuat(Vec3f *e, Vec4f *q) {
    f32 cx = __cosf(e->x * 0.5f);
    f32 cy = __cosf(e->y * 0.5f);
    f32 cz = __cosf(e->z * 0.5f);
    f32 sx = __sinf(e->x * 0.5f);
    f32 sy = __sinf(e->y * 0.5f);
    f32 sz = __sinf(e->z * 0.5f);

    q->w = cx * (cy * cz) + sx * (sy * sz);
    q->x = sx * (cy * cz) - cx * (sy * sz);
    q->y = cx * sy * cz + sx * cy * sz;
    q->z = cx * cy * sz - sx * sy * cz;
    RR_quatNormalize(q, q);
}

// Rotation about Z that turns +X towards the direction (x, y).
void RR_quatFromDir2(f32 x, f32 y, Vec4f *q) {
    f32 sign = 1.0f;
    f32 len = sqrtf(x * x + y * y);
    f32 c;

    if (len == 0.0f) {
        q->w = sign;
        q->z = 0.0f;
        q->y = 0.0f;
        q->x = 0.0f;
        return;
    }
    if (y < 0.0f) {
        sign = -1.0f;
    }
    c = x * 0.5f / len;
    q->w = sqrtf(c + 0.5f);
    q->z = sign * RR_sqrtfSafe(0.5f - c);
    q->y = 0.0f;
    q->x = 0.0f;
}

// 4x4 matrix (row vectors) for rotation q followed by translation pos,
// filled column by column.
void RR_quatToMatrix(Vec4f *q, Vec3f *pos, f32 m[4][4]) {
    f32 x2 = q->x + q->x;
    f32 xx = q->x * x2;
    f32 y2 = q->y + q->y;
    f32 xy = q->x * y2;
    f32 z2 = q->z + q->z;
    f32 xz = q->x * z2;
    f32 yy = q->y * y2;
    f32 yz = q->y * z2;
    f32 zz = q->z * z2;
    f32 wx = q->w * x2;
    f32 wy = q->w * y2;
    f32 wz = q->w * z2;

    m[0][0] = 1.0f - (yy + zz);
    m[1][0] = xy - wz;
    m[2][0] = xz + wy;
    m[3][0] = pos->x;
    m[0][1] = xy + wz;
    m[1][1] = 1.0f - (xx + zz);
    m[2][1] = yz - wx;
    m[3][1] = pos->y;
    m[0][2] = xz - wy;
    m[1][2] = yz + wx;
    m[2][2] = 1.0f - (xx + yy);
    m[3][2] = pos->z;
    m[0][3] = 0.0f;
    m[1][3] = 0.0f;
    m[2][3] = 0.0f;
    m[3][3] = 1.0f;
}

// Rotation by angle (radians) about the unit axis.
void RR_quatFromAxisAngle(Vec3f *axis, f32 angle, Vec4f *q) {
    f32 h = angle * 0.5f;
    f32 s = __sinf(h);

    q->w = __cosf(h);
    q->x = axis->x * s;
    q->y = axis->y * s;
    q->z = axis->z * s;
}
