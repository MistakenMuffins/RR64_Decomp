// 2D, 3D and 4D vectors, angles and triangles (0x80012870 - 0x8001447C). The original file may start earlier.
// Functions without a comment do what their name says, one axis at a time: out is the result. Sq: squared, without
// the root. Lerp: a at t = 0, b at t = 1. Angles are in radians.

#include "common.h"
#include "ultra.h"
#include "core/atan.h"
#include "core/vec.h"

// 1/127 cut off after nine digits: what the original source used (1.0f / 127.0f
// rounds one bit higher and doesn't match).
#define ONE_OVER_127 0.007874015f

f32 RR_vec2Dot(Vec2f *a, Vec2f *b) {
    return a->x * b->x + a->y * b->y;
}

// Scales v to length 1 in place. Returns its old length.
f32 RR_vec2Normalize(Vec2f *v) {
    f32 len = sqrtf(v->x * v->x + v->y * v->y);

    if (len != 0.0f) {
        f32 inv = 1.0f / len;
        v->x *= inv;
        v->y *= inv;
    }
    return len;
}

f32 RR_vec2Length(Vec2f *v) {
    return sqrtf(v->x * v->x + v->y * v->y);
}

f32 RR_vec2Distance(Vec2f *a, Vec2f *b) {
    f32 dx = a->x - b->x;
    f32 dy = a->y - b->y;
    return sqrtf(dx * dx + dy * dy);
}

f32 RR_vec2DistanceSq(Vec2f *a, Vec2f *b) {
    f32 dx = a->x - b->x;
    f32 dy = a->y - b->y;
    return dx * dx + dy * dy;
}

void RR_vec2Add(Vec2f *a, Vec2f *b, Vec2f *out) {
    out->x = a->x + b->x;
    out->y = a->y + b->y;
}

void RR_vec2Sub(Vec2f *a, Vec2f *b, Vec2f *out) {
    out->x = a->x - b->x;
    out->y = a->y - b->y;
}

void RR_vec2Copy(Vec2f *src, Vec2f *dst) {
    dst->x = src->x;
    dst->y = src->y;
}

// The x and y of a 3D vector.
void RR_vec3ToVec2(Vec3f *src, Vec2f *dst) {
    dst->x = src->x;
    dst->y = src->y;
}

// Same code as RR_vec2Copy. Sets the x and y of a 3D vector, passed as a Vec2f.
void RR_vec3SetXy(Vec2f *src, Vec2f *dst) {
    dst->x = src->x;
    dst->y = src->y;
}

void RR_vec3Cross(Vec3f *a, Vec3f *b, Vec3f *out) {
    Vec3f tmp;

    tmp.x = a->y * b->z - b->y * a->z;
    tmp.y = a->z * b->x - b->z * a->x;
    tmp.z = a->x * b->y - b->x * a->y;
    RR_vec3Copy(&tmp, out);
}

f32 RR_vec3Dot(Vec3f *a, Vec3f *b) {
    return a->x * b->x + a->y * b->y + a->z * b->z;
}

// Scales v to length 1 in place. Returns its old length.
f32 RR_vec3Normalize(Vec3f *v) {
    f32 len = sqrtf(v->x * v->x + v->y * v->y + v->z * v->z);

    if (len != 0.0f) {
        f32 inv = 1.0f / len;
        v->x *= inv;
        v->y *= inv;
        v->z *= inv;
    }
    return len;
}

f32 RR_vec3Length(Vec3f *v) {
    return sqrtf(v->x * v->x + v->y * v->y + v->z * v->z);
}

f32 RR_vec3LengthSq(Vec3f *v) {
    return v->x * v->x + v->y * v->y + v->z * v->z;
}

f32 RR_vec3Distance(Vec3f *a, Vec3f *b) {
    f32 dx = a->x - b->x;
    f32 dy = a->y - b->y;
    f32 dz = a->z - b->z;
    return sqrtf(dx * dx + dy * dy + dz * dz);
}

f32 RR_vec3DistanceSq(Vec3f *a, Vec3f *b) {
    f32 dx = a->x - b->x;
    f32 dy = a->y - b->y;
    f32 dz = a->z - b->z;
    return dx * dx + dy * dy + dz * dz;
}

void RR_vec3Add(Vec3f *a, Vec3f *b, Vec3f *out) {
    out->x = a->x + b->x;
    out->y = a->y + b->y;
    out->z = a->z + b->z;
}

void RR_vec3Sub(Vec3f *a, Vec3f *b, Vec3f *out) {
    out->x = a->x - b->x;
    out->y = a->y - b->y;
    out->z = a->z - b->z;
}

void RR_vec3Negate(Vec3f *v, Vec3f *out) {
    out->x = -v->x;
    out->y = -v->y;
    out->z = -v->z;
}

void RR_vec3Copy(Vec3f *src, Vec3f *dst) {
    dst->x = src->x;
    dst->y = src->y;
    dst->z = src->z;
}

// Packed vector (each axis -127..127) to floats in -1..1.
void RR_vec3sToVec3f(Vec3s *in, Vec3f *out) {
    out->x = in->x * ONE_OVER_127;
    out->y = in->y * ONE_OVER_127;
    out->z = in->z * ONE_OVER_127;
}

// Same code as RR_vec3Copy.
void RR_vec3ToVec4(Vec3f *src, Vec3f *dst) {
    dst->x = src->x;
    dst->y = src->y;
    dst->z = src->z;
}

void RR_vec3Scale(Vec3f *v, Vec3f *out, f32 s) {
    out->x = s * v->x;
    out->y = s * v->y;
    out->z = s * v->z;
}

void RR_vec3ScaleXy(Vec3f *v, Vec3f *out, f32 s) {
    out->x = s * v->x;
    out->y = s * v->y;
    out->z = v->z;
}

void RR_vec3ScaleX(Vec3f *v, Vec3f *out, f32 s) {
    out->x = s * v->x;
    out->y = v->y;
    out->z = v->z;
}

void RR_vec3ScaleY(Vec3f *v, Vec3f *out, f32 s) {
    out->x = v->x;
    out->y = s * v->y;
    out->z = v->z;
}

void RR_vec3ScaleZ(Vec3f *v, Vec3f *out, f32 s) {
    out->x = v->x;
    out->y = v->y;
    out->z = s * v->z;
}

void RR_vec3Zero(Vec3f *v) {
    v->x = v->y = v->z = 0.0f;
}

// The direction up, 0, 0, 1.
void RR_vec3SetUp(Vec3f *v) {
    v->x = v->y = 0.0f;
    v->z = 1.0f;
}

// out = v.x * a + v.y * b + v.z * c, one axis at a time.
void RR_vec3Transform(Vec3f *v, Vec3f *a, Vec3f *b, Vec3f *c, Vec3f *out) {
    out->x = v->x * a->x + v->y * b->x + v->z * c->x;
    out->y = v->x * a->y + v->y * b->y + v->z * c->y;
    out->z = v->x * a->z + v->y * b->z + v->z * c->z;
}

void RR_vec3RotateX(Vec3f *v, Vec3f *out, f32 angle) {
    f32 c = __cosf(angle);
    f32 s = __sinf(angle);
    Vec3f tmp;

    RR_vec3Copy(v, &tmp);
    out->x = v->x;
    out->y = tmp.y * c - tmp.z * s;
    out->z = tmp.z * c + tmp.y * s;
}

void RR_vec3RotateY(Vec3f *v, Vec3f *out, f32 angle) {
    f32 c = __cosf(angle);
    f32 s = __sinf(angle);
    Vec3f tmp;

    RR_vec3Copy(v, &tmp);
    out->y = tmp.y;
    out->x = tmp.x * c + tmp.z * s;
    out->z = tmp.z * c - tmp.x * s;
}

void RR_vec3RotateZ(Vec3f *v, Vec3f *out, f32 angle) {
    f32 c = __cosf(angle);
    f32 s = __sinf(angle);
    Vec3f tmp;

    RR_vec3Copy(v, &tmp);
    out->z = tmp.z;
    out->x = tmp.x * c - tmp.y * s;
    out->y = tmp.y * c + tmp.x * s;
}

// Rotates v by angle around axis: turn the axis onto Z, rotate, turn back.
void RR_vec3RotateAxis(Vec3f *v, Vec3f *out, Vec3f *axis, f32 angle) {
    Vec3f turned;
    Vec3f turned_2;
    f32 yaw = RR_angleWrap(RR_atan2Fast(axis->x, axis->z));
    f32 pitch;

    RR_vec3RotateY(v, &turned, -yaw);
    pitch = RR_angleWrap(RR_atan2Fast(axis->y, sqrtf(axis->x * axis->x + axis->z * axis->z)));
    RR_vec3RotateX(&turned, &turned_2, pitch);
    RR_vec3RotateZ(&turned_2, &turned, angle);
    RR_vec3RotateX(&turned, &turned_2, -pitch);
    RR_vec3RotateY(&turned_2, out, yaw);
}

void RR_vec3Lerp(Vec3f *a, Vec3f *b, Vec3f *out, f32 t) {
    out->x = (1.0f - t) * a->x + t * b->x;
    out->y = (1.0f - t) * a->y + t * b->y;
    out->z = (1.0f - t) * a->z + t * b->z;
}

// Lerp between two packed vectors (-127..127), result as floats in -1..1.
void RR_vec3sLerp(Vec3s *a, Vec3s *b, Vec3f *out, f32 t) {
    f32 a_weight = (1.0f - t) * ONE_OVER_127;
    f32 b_weight = t * ONE_OVER_127;

    out->x = a_weight * a->x + b_weight * b->x;
    out->y = a_weight * a->y + b_weight * b->y;
    out->z = a_weight * a->z + b_weight * b->z;
}

// Same code as RR_vec3Normalize.
f32 RR_vec3Normalize2(Vec3f *v) {
    f32 len = sqrtf(v->x * v->x + v->y * v->y + v->z * v->z);

    if (len != 0.0f) {
        f32 inv = 1.0f / len;
        v->x *= inv;
        v->y *= inv;
        v->z *= inv;
    }
    return len;
}

// Same code as RR_vec3Length.
f32 RR_vec3Length2(Vec3f *v) {
    return sqrtf(v->x * v->x + v->y * v->y + v->z * v->z);
}

// The quaternion that turns nothing.
void RR_vec4Identity(Vec4f *q) {
    q->x = q->y = q->z = 0.0f;
    q->w = 1.0f;
}

void RR_vec4Zero(Vec4f *q) {
    q->x = q->y = q->z = q->w = 0.0f;
}

// Same code as RR_vec3Copy.
void RR_vec4ToVec3(Vec3f *src, Vec3f *dst) {
    dst->x = src->x;
    dst->y = src->y;
    dst->z = src->z;
}

void RR_vec4Copy(Vec4f *src, Vec4f *dst) {
    dst->x = src->x;
    dst->y = src->y;
    dst->z = src->z;
    dst->w = src->w;
}

// Packed 4-vector (each -127..127) to floats in -1..1.
void RR_vec4cToVec4f(Vec4c *in, Vec4f *out) {
    out->x = in->x * ONE_OVER_127;
    out->y = in->y * ONE_OVER_127;
    out->z = in->z * ONE_OVER_127;
    out->w = in->w * ONE_OVER_127;
}

void RR_vec4Add(Vec4f *a, Vec4f *b, Vec4f *out) {
    out->x = a->x + b->x;
    out->y = a->y + b->y;
    out->z = a->z + b->z;
    out->w = a->w + b->w;
}

void RR_vec4Sub(Vec4f *a, Vec4f *b, Vec4f *out) {
    out->x = a->x - b->x;
    out->y = a->y - b->y;
    out->z = a->z - b->z;
    out->w = a->w - b->w;
}

void RR_vec4Scale(Vec4f *v, Vec4f *out, f32 s) {
    out->x = s * v->x;
    out->y = s * v->y;
    out->z = s * v->z;
    out->w = s * v->w;
}

// Wraps an angle in radians into -PI..PI.
f32 RR_angleWrap(f32 angle) {
    s32 half_turns;

    if (angle > PI) {
        half_turns = angle * (1.0f / PI);
        angle -= half_turns * PI;
        if (half_turns & 1) {
            angle -= PI;
        }
    } else if (angle <= -PI) {
        half_turns = -angle * (1.0f / PI);
        angle += half_turns * PI;
        if (half_turns & 1) {
            angle += PI;
        }
    }
    return angle;
}

// Signed difference a - b, wrapped into -PI..PI.
f32 RR_angleDiff(f32 a, f32 b) {
    return RR_angleWrap(a - b);
}

// Blend across a triangle: b + u * (a - b) + v * (c - b).
f32 RR_barycentric(f32 a, f32 b, f32 c, f32 u, f32 v) {
    return b + u * (a - b) + v * (c - b);
}

void RR_vec2Rotate(Vec2f *v, Vec2f *out, f32 angle) {
    f32 s = __sinf(angle);
    f32 c = __cosf(angle);
    Vec2f tmp;

    RR_vec2Copy(v, &tmp);
    out->x = tmp.x * c - tmp.y * s;
    out->y = tmp.y * c + tmp.x * s;
}

// Distance from p to the line segment a-b.
f32 RR_vec2SegmentDistance(Vec2f *a, Vec2f *b, Vec2f *p) {
    Vec2f ab;
    Vec2f ap;
    f32 t;
    f32 dx;
    f32 dy;

    RR_vec2Sub(b, a, &ab);
    RR_vec2Sub(p, a, &ap);
    t = RR_vec2Dot(&ab, &ap);
    if (t < 0.0f) {
        return RR_vec2Distance(a, p);
    }
    t /= RR_vec2Dot(&ab, &ab);
    if (t > 1.0f) {
        return RR_vec2Distance(b, p);
    }
    dx = ap.x - t * ab.x;
    dy = ap.y - t * ab.y;
    return sqrtf(dx * dx + dy * dy);
}

// Same code as RR_vec3Dot.
f32 RR_vec3Dot2(Vec3f *a, Vec3f *b) {
    return a->x * b->x + a->y * b->y + a->z * b->z;
}

// 1 if all four are the same.
s32 RR_vec4Equal(Vec4f *a, Vec4f *b) {
    return a->x == b->x && a->y == b->y && a->z == b->z && a->w == b->w;
}

// Whole numbers to floats, not scaled.
void RR_vec3sToVec3fRaw(Vec3s *in, Vec3f *out) {
    out->x = in->x;
    out->y = in->y;
    out->z = in->z;
}

// Same code as RR_vec3sToVec3fRaw.
void RR_vec3sToVec3fRaw2(Vec3s *in, Vec3f *out) {
    out->x = in->x;
    out->y = in->y;
    out->z = in->z;
}

// Floats to whole numbers, cut off.
void RR_vec3fToVec3s(Vec3f *in, Vec3s *out) {
    out->x = in->x;
    out->y = in->y;
    out->z = in->z;
}

// Same code as RR_vec3fToVec3s.
void RR_vec3fToVec3s2(Vec3f *in, Vec3s *out) {
    out->x = in->x;
    out->y = in->y;
    out->z = in->z;
}

// Copies a vertex's position and colour (not its flag or texture coords).
void RR_vtxCopyPosColor(Vtx *src, Vtx *dst) {
    dst->ob[0] = src->ob[0];
    dst->ob[1] = src->ob[1];
    dst->ob[2] = src->ob[2];
    dst->cn[0] = src->cn[0];
    dst->cn[1] = src->cn[1];
    dst->cn[2] = src->cn[2];
    dst->cn[3] = src->cn[3];
}

// Distance from p to the infinite line through a and b.
f32 RR_vec3LineDistance(Vec3f *a, Vec3f *b, Vec3f *p) {
    Vec3f ab;
    Vec3f ap;
    f32 along_sq;
    f32 dist_sq;

    RR_vec3Sub(b, a, &ab);
    RR_vec3Sub(p, a, &ap);
    along_sq = RR_vec3Dot(&ab, &ap);
    along_sq *= along_sq;
    along_sq /= RR_vec3Dot(&ab, &ab);
    dist_sq = RR_vec3Dot(&ap, &ap) - along_sq;
    if (dist_sq < 0.0f) {
        dist_sq = 0.0f;
    }
    return sqrtf(dist_sq);
}

// Distance from p to the line segment a-b.
f32 RR_vec3SegmentDistance(Vec3f *a, Vec3f *b, Vec3f *p) {
    Vec3f ab;
    Vec3f ap;
    f32 along_sq;
    f32 len_sq;
    f32 dist_sq;

    RR_vec3Sub(b, a, &ab);
    RR_vec3Sub(p, a, &ap);
    along_sq = RR_vec3Dot(&ab, &ap);
    if (along_sq < 0.0f) {
        return RR_vec3Distance(a, p);
    }
    along_sq *= along_sq;
    len_sq = RR_vec3Dot(&ab, &ab);
    along_sq /= len_sq;
    if (along_sq > len_sq) {
        return RR_vec3Distance(b, p);
    }
    dist_sq = RR_vec3Dot(&ap, &ap) - along_sq;
    if (dist_sq < 0.0f) {
        dist_sq = 0.0f;
    }
    return sqrtf(dist_sq);
}

// 1 if (x, y) is inside triangle a-b-c (edge-crossing test).
s32 RR_vec2InTriangle(Vec2f *a, Vec2f *b, Vec2f *c, f32 x, f32 y) {
    s32 inside = 0;

    if ((a->y <= y && y < c->y) || (c->y <= y && y < a->y)) {
        if (x < (c->x - a->x) * (y - a->y) / (c->y - a->y) + a->x) {
            inside = !inside;
        }
    }
    if ((b->y <= y && y < a->y) || (a->y <= y && y < b->y)) {
        if (x < (a->x - b->x) * (y - b->y) / (a->y - b->y) + b->x) {
            inside = !inside;
        }
    }
    if ((c->y <= y && y < b->y) || (b->y <= y && y < c->y)) {
        if (x < (b->x - c->x) * (y - c->y) / (b->y - c->y) + c->x) {
            inside = !inside;
        }
    }
    return inside;
}

// Weights (u, v) of point (x, y) along edges o-p and o-q of a triangle with
// whole-number corners. Returns 1 and the weights if the point is inside.
s32 RR_vec3sTriangleUv(Vec3s *p, Vec3s *o, Vec3s *q, f32 x, f32 y, f32 *u, f32 *v) {
    f32 px = p->x - o->x;
    f32 qx = q->x - o->x;
    f32 py = p->y - o->y;
    f32 qy = q->y - o->y;
    f32 det = qy * px - py * qx;
    f32 dx = (f32)o->x - x;
    f32 dy = (f32)o->y - y;
    s32 inside;

    inside = 1;
    if (det == 0.0f) {
        inside = 0;
    } else {
        *u = dy * qx - dx * qy;
        *v = py * dx - px * dy;
        if (*u >= 0.0f && *v >= 0.0f && *u + *v <= det) {
            det = 1.0f / det;
            *u *= det;
            *v *= det;
        } else {
            inside = 0;
        }
    }
    return inside;
}

// Height and lit colour at (x, y) on triangle p-o-q. Returns 1 if the point
// is inside the triangle.
s32 RR_vtxTriangleSample(Vtx *p, Vtx *o, Vtx *q, f32 x, f32 y, f32 *height, u8 *color) {
    f32 px = p->ob[0] - o->ob[0];
    f32 qx = q->ob[0] - o->ob[0];
    f32 py = p->ob[1] - o->ob[1];
    f32 qy = q->ob[1] - o->ob[1];
    f32 det = qy * px - py * qx;
    f32 dx = (f32)o->ob[0] - x;
    f32 dy = (f32)o->ob[1] - y;
    f32 u;
    f32 v;
    u8 *p_color;
    u8 *o_color;
    u8 *q_color;

    if (det != 0.0f) {
        u = dy * qx - dx * qy;
        v = py * dx - px * dy;
        if (u >= 0.0f && v >= 0.0f && u + v <= det) {
            det = 1.0f / det;
            u *= det;
            v *= det;
            *height = RR_barycentric(p->ob[2], o->ob[2], q->ob[2], u, v);
            p_color = p->cn;
            o_color = o->cn;
            q_color = q->cn;
            color[0] = RR_barycentric(p_color[0], o_color[0], q_color[0], u, v);
            color[1] = RR_barycentric(p_color[1], o_color[1], q_color[1], u, v);
            color[2] = RR_barycentric(p_color[2], o_color[2], q_color[2], u, v);
            // From 0 - 255 to 64 - 255.
            color[0] = ((color[0] * 3) >> 2) + 64;
            color[1] = ((color[1] * 3) >> 2) + 64;
            color[2] = ((color[2] * 3) >> 2) + 64;
            return 1;
        }
    }
    return 0;
}

// 1 if pt is inside triangle p-o-q.
s32 RR_vec2InTriangleUv(Vec2f *p, Vec2f *o, Vec2f *q, Vec2f *pt) {
    f32 px;
    f32 py;
    f32 qx;
    f32 qy;
    f32 det;
    f32 dx;
    f32 dy;
    f32 u;
    f32 v;

    px = p->x - o->x;
    qx = q->x - o->x;
    py = p->y - o->y;
    qy = q->y - o->y;
    dx = o->x - pt->x;
    det = qy * px - py * qx;
    dy = o->y - pt->y;

    if (det != 0.0f) {
        u = (dy * qx - dx * qy) / det;
        v = (py * dx - px * dy) / det;
        return u >= 0.0f && v >= 0.0f && u + v <= 1.0f;
    }
    return 0;
}

// Distance of v from a plane (normal x, y, z and offset w); 0 within 1 of it.
f32 RR_planeDistance(Vec4f *plane, Vec3f *point) {
    f32 dist = plane->x * point->x + plane->y * point->y + plane->z * point->z + plane->w;

    if (dist < 1.0f && dist > -1.0f) {
        return 0.0f;
    }
    return dist;
}

// The same code again.
f32 RR_planeDistance2(Vec4f *plane, Vec3f *point) {
    f32 dist = plane->x * point->x + plane->y * point->y + plane->z * point->z + plane->w;

    if (dist < 1.0f && dist > -1.0f) {
        return 0.0f;
    }
    return dist;
}

// The same for a point in whole numbers.
f32 RR_planeDistanceVec3s(Vec4f *plane, Vec3s *point) {
    f32 dist = plane->x * point->x + plane->y * point->y + plane->z * point->z + plane->w;

    if (dist < 1.0f && dist > -1.0f) {
        return 0.0f;
    }
    return dist;
}

// 1 if v is in front of the plane, or less than 1 behind it.
s32 RR_planeInFrontVec3s(Vec4f *plane, Vec3s *point) {
    f32 dist = plane->x * point->x + plane->y * point->y + plane->z * point->z + plane->w;

    if (dist > -1.0f) {
        return 1;
    }
    return 0;
}

// 1 if a and b point away from each other (dot product -0.01 or less).
s32 RR_vec3Opposed(Vec3f *a, Vec3f *b) {
    f32 dot = a->x * b->x + a->y * b->y + a->z * b->z;

    if (dot > -0.01f) {
        return 0;
    }
    return 1;
}
