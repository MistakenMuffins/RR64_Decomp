// 2D and 3D vector helpers (0x80012870 - 0x80014254).
// The original file may start earlier or run further; these are the
// functions matched so far.

#include "common.h"

// 1/127 cut off after nine digits: what the original source used (1.0f / 127.0f
// rounds one bit higher and doesn't match).
#define ONE_OVER_127 0.007874015f

void vec3_copy(Vec3f *src, Vec3f *dst);
void vec3_rotate_x(Vec3f *v, Vec3f *out, f32 angle);
void vec3_rotate_y(Vec3f *v, Vec3f *out, f32 angle);
void vec3_rotate_z(Vec3f *v, Vec3f *out, f32 angle);
f32 func_8001B3E0(f32 y, f32 x);
f32 angle_wrap(f32 a);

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
    vec3_copy(&tmp, out);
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

f32 vec3_length(Vec3f *v) {
    return sqrtf(v->x * v->x + v->y * v->y + v->z * v->z);
}

f32 vec3_length_sq(Vec3f *v) {
    return v->x * v->x + v->y * v->y + v->z * v->z;
}

f32 vec3_distance(Vec3f *a, Vec3f *b) {
    f32 dx = a->x - b->x;
    f32 dy = a->y - b->y;
    f32 dz = a->z - b->z;
    return sqrtf(dx * dx + dy * dy + dz * dz);
}

f32 vec3_distance_sq(Vec3f *a, Vec3f *b) {
    f32 dx = a->x - b->x;
    f32 dy = a->y - b->y;
    f32 dz = a->z - b->z;
    return dx * dx + dy * dy + dz * dz;
}

void vec3_add(Vec3f *a, Vec3f *b, Vec3f *out) {
    out->x = a->x + b->x;
    out->y = a->y + b->y;
    out->z = a->z + b->z;
}

void vec3_sub(Vec3f *a, Vec3f *b, Vec3f *out) {
    out->x = a->x - b->x;
    out->y = a->y - b->y;
    out->z = a->z - b->z;
}

void vec3_negate(Vec3f *v, Vec3f *out) {
    out->x = -v->x;
    out->y = -v->y;
    out->z = -v->z;
}

void vec3_copy(Vec3f *src, Vec3f *dst) {
    dst->x = src->x;
    dst->y = src->y;
    dst->z = src->z;
}

// Packed vector (each axis -127..127) to floats in -1..1.
void vec3s_to_vec3f(Vec3s *in, Vec3f *out) {
    out->x = in->x * ONE_OVER_127;
    out->y = in->y * ONE_OVER_127;
    out->z = in->z * ONE_OVER_127;
}

// Same code as vec3_copy.
void func_80012DA0(Vec3f *src, Vec3f *dst) {
    dst->x = src->x;
    dst->y = src->y;
    dst->z = src->z;
}

void vec3_scale(Vec3f *v, Vec3f *out, f32 s) {
    out->x = s * v->x;
    out->y = s * v->y;
    out->z = s * v->z;
}

void vec3_scale_xy(Vec3f *v, Vec3f *out, f32 s) {
    out->x = s * v->x;
    out->y = s * v->y;
    out->z = v->z;
}

void vec3_scale_x(Vec3f *v, Vec3f *out, f32 s) {
    out->x = s * v->x;
    out->y = v->y;
    out->z = v->z;
}

void vec3_scale_y(Vec3f *v, Vec3f *out, f32 s) {
    out->x = v->x;
    out->y = s * v->y;
    out->z = v->z;
}

void vec3_scale_z(Vec3f *v, Vec3f *out, f32 s) {
    out->x = v->x;
    out->y = v->y;
    out->z = s * v->z;
}

void vec3_zero(Vec3f *v) {
    v->x = v->y = v->z = 0.0f;
}

void vec3_set_up(Vec3f *v) {
    v->x = v->y = 0.0f;
    v->z = 1.0f;
}

// out = v.x * a + v.y * b + v.z * c, one axis at a time.
void vec3_transform(Vec3f *v, Vec3f *a, Vec3f *b, Vec3f *c, Vec3f *out) {
    out->x = v->x * a->x + v->y * b->x + v->z * c->x;
    out->y = v->x * a->y + v->y * b->y + v->z * c->y;
    out->z = v->x * a->z + v->y * b->z + v->z * c->z;
}

void vec3_rotate_x(Vec3f *v, Vec3f *out, f32 angle) {
    f32 c = __cosf(angle);
    f32 s = __sinf(angle);
    Vec3f tmp;

    vec3_copy(v, &tmp);
    out->x = v->x;
    out->y = tmp.y * c - tmp.z * s;
    out->z = tmp.z * c + tmp.y * s;
}

void vec3_rotate_y(Vec3f *v, Vec3f *out, f32 angle) {
    f32 c = __cosf(angle);
    f32 s = __sinf(angle);
    Vec3f tmp;

    vec3_copy(v, &tmp);
    out->y = tmp.y;
    out->x = tmp.x * c + tmp.z * s;
    out->z = tmp.z * c - tmp.x * s;
}

void vec3_rotate_z(Vec3f *v, Vec3f *out, f32 angle) {
    f32 c = __cosf(angle);
    f32 s = __sinf(angle);
    Vec3f tmp;

    vec3_copy(v, &tmp);
    out->z = tmp.z;
    out->x = tmp.x * c - tmp.y * s;
    out->y = tmp.y * c + tmp.x * s;
}

// Rotates v by angle around axis: turn the axis onto Z, rotate, turn back.
void vec3_rotate_axis(Vec3f *v, Vec3f *out, Vec3f *axis, f32 angle) {
    Vec3f a;
    Vec3f b;
    f32 yaw = angle_wrap(func_8001B3E0(axis->x, axis->z));
    f32 pitch;

    vec3_rotate_y(v, &a, -yaw);
    pitch = angle_wrap(func_8001B3E0(axis->y, sqrtf(axis->x * axis->x + axis->z * axis->z)));
    vec3_rotate_x(&a, &b, pitch);
    vec3_rotate_z(&b, &a, angle);
    vec3_rotate_x(&a, &b, -pitch);
    vec3_rotate_y(&b, out, yaw);
}

void vec3_lerp(Vec3f *a, Vec3f *b, Vec3f *out, f32 t) {
    out->x = (1.0f - t) * a->x + t * b->x;
    out->y = (1.0f - t) * a->y + t * b->y;
    out->z = (1.0f - t) * a->z + t * b->z;
}

// Lerp between two packed vectors (-127..127), result as floats in -1..1.
void vec3s_lerp(Vec3s *a, Vec3s *b, Vec3f *out, f32 t) {
    f32 ta = (1.0f - t) * ONE_OVER_127;
    f32 tb = t * ONE_OVER_127;

    out->x = ta * a->x + tb * b->x;
    out->y = ta * a->y + tb * b->y;
    out->z = ta * a->z + tb * b->z;
}

// Same code as vec3_normalize.
f32 func_80013324(Vec3f *v) {
    f32 len = sqrtf(v->x * v->x + v->y * v->y + v->z * v->z);

    if (len != 0.0f) {
        f32 inv = 1.0f / len;
        v->x *= inv;
        v->y *= inv;
        v->z *= inv;
    }
    return len;
}

// Same code as vec3_length.
f32 func_800133C8(Vec3f *v) {
    return sqrtf(v->x * v->x + v->y * v->y + v->z * v->z);
}

void vec4_identity(Vec4f *q) {
    q->x = q->y = q->z = 0.0f;
    q->w = 1.0f;
}

void vec4_zero(Vec4f *q) {
    q->x = q->y = q->z = q->w = 0.0f;
}

// Same code as vec3_copy.
void func_8001344C(Vec3f *src, Vec3f *dst) {
    dst->x = src->x;
    dst->y = src->y;
    dst->z = src->z;
}

void vec4_copy(Vec4f *src, Vec4f *dst) {
    dst->x = src->x;
    dst->y = src->y;
    dst->z = src->z;
    dst->w = src->w;
}

// Packed 4-vector (each -127..127) to floats in -1..1.
void vec4c_to_vec4f(Vec4c *in, Vec4f *out) {
    out->x = in->x * ONE_OVER_127;
    out->y = in->y * ONE_OVER_127;
    out->z = in->z * ONE_OVER_127;
    out->w = in->w * ONE_OVER_127;
}

void vec4_add(Vec4f *a, Vec4f *b, Vec4f *out) {
    out->x = a->x + b->x;
    out->y = a->y + b->y;
    out->z = a->z + b->z;
    out->w = a->w + b->w;
}

void vec4_sub(Vec4f *a, Vec4f *b, Vec4f *out) {
    out->x = a->x - b->x;
    out->y = a->y - b->y;
    out->z = a->z - b->z;
    out->w = a->w - b->w;
}

void vec4_scale(Vec4f *v, Vec4f *out, f32 s) {
    out->x = s * v->x;
    out->y = s * v->y;
    out->z = s * v->z;
    out->w = s * v->w;
}

// Wraps an angle in radians into -PI..PI.
f32 angle_wrap(f32 a) {
    s32 n;

    if (a > PI) {
        n = a * (1.0f / PI);
        a -= n * PI;
        if (n & 1) {
            a -= PI;
        }
    } else if (a <= -PI) {
        n = -a * (1.0f / PI);
        a += n * PI;
        if (n & 1) {
            a += PI;
        }
    }
    return a;
}

// Signed difference a - b, wrapped into -PI..PI.
f32 angle_diff(f32 a, f32 b) {
    return angle_wrap(a - b);
}

// Blend across a triangle: b + u * (a - b) + v * (c - b).
f32 barycentric(f32 a, f32 b, f32 c, f32 u, f32 v) {
    return b + u * (a - b) + v * (c - b);
}

void vec2_rotate(Vec2f *v, Vec2f *out, f32 angle) {
    f32 s = __sinf(angle);
    f32 c = __cosf(angle);
    Vec2f tmp;

    vec2_copy(v, &tmp);
    out->x = tmp.x * c - tmp.y * s;
    out->y = tmp.y * c + tmp.x * s;
}

// Distance from p to the line segment a-b.
f32 vec2_segment_distance(Vec2f *a, Vec2f *b, Vec2f *p) {
    Vec2f ab;
    Vec2f ap;
    f32 t;
    f32 dx;
    f32 dy;

    vec2_sub(b, a, &ab);
    vec2_sub(p, a, &ap);
    t = vec2_dot(&ab, &ap);
    if (t < 0.0f) {
        return vec2_distance(a, p);
    }
    t /= vec2_dot(&ab, &ab);
    if (t > 1.0f) {
        return vec2_distance(b, p);
    }
    dx = ap.x - t * ab.x;
    dy = ap.y - t * ab.y;
    return sqrtf(dx * dx + dy * dy);
}

// Same code as vec3_dot.
f32 func_80013830(Vec3f *a, Vec3f *b) {
    return a->x * b->x + a->y * b->y + a->z * b->z;
}

s32 vec4_equal(Vec4f *a, Vec4f *b) {
    return a->x == b->x && a->y == b->y && a->z == b->z && a->w == b->w;
}

void vec3s_to_vec3f_raw(Vec3s *in, Vec3f *out) {
    out->x = in->x;
    out->y = in->y;
    out->z = in->z;
}

// Same code as vec3s_to_vec3f_raw.
void func_800138FC(Vec3s *in, Vec3f *out) {
    out->x = in->x;
    out->y = in->y;
    out->z = in->z;
}

void vec3f_to_vec3s(Vec3f *in, Vec3s *out) {
    out->x = in->x;
    out->y = in->y;
    out->z = in->z;
}

// Same code as vec3f_to_vec3s.
void func_80013964(Vec3f *in, Vec3s *out) {
    out->x = in->x;
    out->y = in->y;
    out->z = in->z;
}

// Copies a vertex's position and colour (not its flag or texture coords).
void vtx_copy_pos_color(Vtx *src, Vtx *dst) {
    dst->ob[0] = src->ob[0];
    dst->ob[1] = src->ob[1];
    dst->ob[2] = src->ob[2];
    dst->cn[0] = src->cn[0];
    dst->cn[1] = src->cn[1];
    dst->cn[2] = src->cn[2];
    dst->cn[3] = src->cn[3];
}

// Distance from p to the infinite line through a and b.
f32 vec3_line_distance(Vec3f *a, Vec3f *b, Vec3f *p) {
    Vec3f ab;
    Vec3f ap;
    f32 t;
    f32 d;

    vec3_sub(b, a, &ab);
    vec3_sub(p, a, &ap);
    t = vec3_dot(&ab, &ap);
    t *= t;
    t /= vec3_dot(&ab, &ab);
    d = vec3_dot(&ap, &ap) - t;
    if (d < 0.0f) {
        d = 0.0f;
    }
    return sqrtf(d);
}

// Distance from p to the line segment a-b.
f32 vec3_segment_distance(Vec3f *a, Vec3f *b, Vec3f *p) {
    Vec3f ab;
    Vec3f ap;
    f32 t;
    f32 len_sq;
    f32 d;

    vec3_sub(b, a, &ab);
    vec3_sub(p, a, &ap);
    t = vec3_dot(&ab, &ap);
    if (t < 0.0f) {
        return vec3_distance(a, p);
    }
    t *= t;
    len_sq = vec3_dot(&ab, &ab);
    t /= len_sq;
    if (t > len_sq) {
        return vec3_distance(b, p);
    }
    d = vec3_dot(&ap, &ap) - t;
    if (d < 0.0f) {
        d = 0.0f;
    }
    return sqrtf(d);
}

// 1 if (x, y) is inside triangle a-b-c (edge-crossing test).
s32 vec2_in_triangle(Vec2f *a, Vec2f *b, Vec2f *c, f32 x, f32 y) {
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
s32 vec3s_triangle_uv(Vec3s *p, Vec3s *o, Vec3s *q, f32 x, f32 y, f32 *u, f32 *v) {
    f32 px = p->x - o->x;
    f32 qx = q->x - o->x;
    f32 py = p->y - o->y;
    f32 qy = q->y - o->y;
    f32 det = qy * px - py * qx;
    f32 dx = (f32)o->x - x;
    f32 dy = (f32)o->y - y;
    s32 ret;
    ret = 1;
    if (det == 0.0f) {
        ret = 0;
    } else {
        *u = dy * qx - dx * qy;
        *v = py * dx - px * dy;
        if (*u >= 0.0f && *v >= 0.0f && *u + *v <= det) {
            det = 1.0f / det;
            *u *= det;
            *v *= det;
        } else {
            ret = 0;
        }
    }
    return ret;
}

// Height and lit colour at (x, y) on triangle p-o-q. Returns 1 if the point
// is inside the triangle.
s32 vtx_triangle_sample(Vtx *p, Vtx *o, Vtx *q, f32 x, f32 y, f32 *height, u8 *color) {
    f32 px = p->ob[0] - o->ob[0];
    f32 qx = q->ob[0] - o->ob[0];
    f32 py = p->ob[1] - o->ob[1];
    f32 qy = q->ob[1] - o->ob[1];
    f32 det = qy * px - py * qx;
    f32 dx = (f32)o->ob[0] - x;
    f32 dy = (f32)o->ob[1] - y;
    f32 u;
    f32 v;
    u8 *pc;
    u8 *oc;
    u8 *qc;
    if (det != 0.0f) {
        u = dy * qx - dx * qy;
        v = py * dx - px * dy;
        if (u >= 0.0f && v >= 0.0f && u + v <= det) {
            det = 1.0f / det;
            u *= det;
            v *= det;
            *height = barycentric(p->ob[2], o->ob[2], q->ob[2], u, v);
            pc = p->cn;
            oc = o->cn;
            qc = q->cn;
            color[0] = barycentric(pc[0], oc[0], qc[0], u, v);
            color[1] = barycentric(pc[1], oc[1], qc[1], u, v);
            color[2] = barycentric(pc[2], oc[2], qc[2], u, v);
            color[0] = ((color[0] * 3) >> 2) + 64;
            color[1] = ((color[1] * 3) >> 2) + 64;
            color[2] = ((color[2] * 3) >> 2) + 64;
            return 1;
        }
    }
    return 0;
}

// 1 if pt is inside triangle p-o-q.
s32 vec2_in_triangle_uv(Vec2f *p, Vec2f *o, Vec2f *q, Vec2f *pt) {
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

