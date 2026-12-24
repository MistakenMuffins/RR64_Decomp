// Quaternions, which hold rotations (0x80015040 - 0x80015C10). Vec4f holds x, y, z (the vector part) and w (the
// scalar). The file starts after the stray words at 0x80015034. Angles are in radians.
#include "common.h"
#include "ultra.h"
#include "core/atan.h"
#include "core/quat.h"
#include "core/vec.h"

f32 RR_quatLength(Vec4f *q);
f32 RR_quatLengthSq(Vec4f *q);

// out = q, scaled to length 1. Returns the old length. Doesn't check for length 0.
f32 RR_quatNormalize(Vec4f *q, Vec4f *out) {
    f32 len = RR_quatLength(q);
    f32 inv = 1.0f / len;

    out->x = q->x * inv;
    out->y = q->y * inv;
    out->z = q->z * inv;
    out->w = q->w * inv;
    return len;
}

// The length of q: the root of the sum of the squares.
f32 RR_quatLength(Vec4f *q) {
    return sqrtf(RR_quatLengthSq(q));
}

// The length of q squared, without the slow root.
f32 RR_quatLengthSq(Vec4f *q) {
    return q->x * q->x + q->y * q->y + q->z * q->z + q->w * q->w;
}

// out = a + b, member by member. For adding a small turn; the result has to be normalised.
void RR_quatAdd(Vec4f *a, Vec4f *b, Vec4f *out) {
    out->x = a->x + b->x;
    out->y = a->y + b->y;
    out->z = a->z + b->z;
    out->w = a->w + b->w;
}

// out = a * b (Hamilton product): the rotation b followed by a. Vector part: a x b + a.w b + b.w a; w: a.w b.w - a . b.
void RR_quatMul(Vec4f *a, Vec4f *b, Vec4f *out) {
    Vec3f a_vec;
    Vec3f b_vec;
    Vec3f cross;

    RR_vec4ToVec3((Vec3f *)a, &a_vec);
    RR_vec4ToVec3((Vec3f *)b, &b_vec);
    RR_vec3Cross(&a_vec, &b_vec, &cross);
    out->x = cross.x + a->w * b_vec.x + b->w * a_vec.x;
    out->y = cross.y + a->w * b_vec.y + b->w * a_vec.y;
    out->z = cross.z + a->w * b_vec.z + b->w * a_vec.z;
    out->w = a->w * b->w - RR_vec3Dot(&a_vec, &b_vec);
}

// The opposite rotation, for a quaternion of length 1: x, y and z change their sign.
void RR_quatConjugate(Vec4f *q, Vec4f *out) {
    out->x = -q->x;
    out->y = -q->y;
    out->z = -q->z;
    out->w = q->w;
}

// The opposite rotation, for a quaternion of any length: the conjugate divided by the length squared.
// UNUSED: nothing calls it
void RR_quatInverse(Vec4f *q, Vec4f *out) {
    f32 inv = 1.0f / RR_quatLengthSq(q);

    RR_quatConjugate(q, out);
    out->x *= inv;
    out->y *= inv;
    out->z *= inv;
    out->w *= inv;
}

// Turns v by q (length 1): out = q * v * conjugate(q), with v as a quaternion whose w is 0.
void RR_quatRotate(Vec4f *q, Vec3f *v, Vec3f *out) {
    Vec4f conj;
    Vec4f v_quat;
    Vec4f result;
    Vec4f half_done;

    RR_quatConjugate(q, &conj);
    RR_vec3ToVec4(v, (Vec3f *)&v_quat);
    v_quat.w = 0.0f;
    RR_quatMul(q, &v_quat, &half_done);
    RR_quatMul(&half_done, &conj, &result);
    RR_vec4ToVec3((Vec3f *)&result, out);
}

// The directions of an object's own x, y and z axes in the world, when q is its rotation: the rows of the rotation
// matrix, each normalised against rounding.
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

// Euler angles in radians of the rotation whose axes are x, y and z: out->x is the roll, out->y the pitch, out->z the
// heading (turned about x first, z last). The heading comes from where the x axis points, the pitch from how far it
// points up or down (up is negative), the roll from the z axis. When x points straight up or down, heading and roll are
// the same turn: all of it goes into the roll, see ORIGINAL BUG below.
void RR_axesToEuler(Vec3f *x, Vec3f *y, Vec3f *z, Vec3f *out) {
    f32 cos_y;

    out->y = -asinf(x->z);
    cos_y = RR_sqrtfSafe(1.0f - -x->z * -x->z);
    if (cos_y != 0.0f) {
        f32 angle_x;

        out->z = RR_angleWrap(RR_atan2Fast(x->y, x->x));
        out->x = angle_x = acosf(z->z / cos_y);
        if (y->z < 0.0f) {
            out->x = -angle_x;
        }
    } else {
        out->z = 0.0f;
        // ORIGINAL BUG: right only for x pointing straight down (x->z = -1). For straight up both arguments have the
        // wrong sign, and the roll is off by half a turn. It takes exactly +1, so it happens hardly ever. Probably
        // meant: atan2(-z->y, -x->z * z->x).
        out->x = RR_angleWrap(RR_atan2Fast(x->z * z->y, z->x));
    }
}

// Goes from rotation a (t = 0) to b (t = 1) at an even speed, the short way round: for turning animations and cameras
// smoothly. The weights come from the angle between the two (sin((1 - t) angle) / sin(angle) and so on); b's sign is
// changed if they are more than half a turn apart. Nearly equal ones (cosine above 0.999) are blended with 1 - t and t.
// t is reused for b's weight (on purpose: that is what puts it in the same register as the ROM).
void RR_quatSlerp(f32 t, Vec4f *a, Vec4f *b, Vec4f *out) {
    f32 cos_angle = a->x * b->x + a->y * b->y + a->z * b->z + a->w * b->w;
    f32 sign;
    f32 a_weight;
    f32 angle;
    f32 sin_angle;

    if (cos_angle < 0.0f) {
        sign = -1.0f;
        cos_angle = -cos_angle;
    } else {
        sign = 1.0f;
    }
    if (1.0f - cos_angle < 0.001f) {
        a_weight = 1.0f - t;
        t = t * sign;
    } else {
        angle = acosf(cos_angle);
        sin_angle = __sinf(angle);
        a_weight = __sinf((1.0f - t) * angle) / sin_angle;
        t = sign * __sinf(t * angle) / sin_angle;
    }
    out->x = t * b->x + a_weight * a->x;
    out->y = t * b->y + a_weight * a->y;
    out->z = t * b->z + a_weight * a->z;
    out->w = t * b->w + a_weight * a->w;
}

// RR_quatSlerp for the packed quaternions of the animations' keys (members -127 to 127): turns both into floats first.
void RR_quatSlerpPacked(f32 t, Vec4c *a, Vec4c *b, Vec4f *out) {
    Vec4f a_float;
    Vec4f b_float;

    RR_vec4cToVec4f(a, &a_float);
    RR_vec4cToVec4f(b, &b_float);
    RR_quatSlerp(t, &a_float, &b_float, out);
}

// The quaternion for the Euler angles euler (radians; about x first, then y, then z), from the sines and cosines of the
// half angles. Normalised at the end.
void RR_eulerToQuat(Vec3f *euler, Vec4f *q) {
    f32 cx = __cosf(euler->x * 0.5f);
    f32 cy = __cosf(euler->y * 0.5f);
    f32 cz = __cosf(euler->z * 0.5f);
    f32 sx = __sinf(euler->x * 0.5f);
    f32 sy = __sinf(euler->y * 0.5f);
    f32 sz = __sinf(euler->z * 0.5f);

    q->w = cx * (cy * cz) + sx * (sy * sz);
    q->x = sx * (cy * cz) - cx * (sy * sz);
    q->y = cx * sy * cz + sx * cy * sz;
    q->z = cx * cy * sz - sx * sy * cz;
    RR_quatNormalize(q, q);
}

// The rotation about z that turns +x towards the direction (x, y), which can have any length; no rotation for (0, 0).
// Works without angles: sine and cosine of the half angle come from the cosine x / length with the half-angle formulas,
// the sign from y.
void RR_quatFromDir2(f32 x, f32 y, Vec4f *q) {
    f32 sign = 1.0f;
    f32 len = sqrtf(x * x + y * y);
    f32 half_cos;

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
    half_cos = x * 0.5f / len;
    q->w = sqrtf(half_cos + 0.5f);
    q->z = sign * RR_sqrtfSafe(0.5f - half_cos);
    q->y = 0.0f;
    q->x = 0.0f;
}

// The 4x4 matrix that turns by q (length 1), then moves by pos. For row vectors, as the N64 has them: the position is
// in the last row. Filled column by column.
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

// The rotation by angle (radians) about axis (length 1): w is the cosine of the half angle, x, y, z the axis times its
// sine.
void RR_quatFromAxisAngle(Vec3f *axis, f32 angle, Vec4f *q) {
    f32 half_angle = angle * 0.5f;
    f32 half_sin = __sinf(half_angle);

    q->w = __cosf(half_angle);
    q->x = axis->x * half_sin;
    q->y = axis->y * half_sin;
    q->z = axis->z * half_sin;
}
