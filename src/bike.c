// Bike physics (0x80037AC0 - 0x800415D4, one original file): engine torque, the bike's frame
// and wheel contacts, the angular steps, the wheel spin states, the drive train, the bike's
// pitch/lean, the wheels' grip states, rigid-body helpers, the bike's setup, gear
// changes and the racers' control handlers.
#include "common.h"
#include "bike.h"
#include "pad.h"
#include "particle.h"
#include "race.h"
#include "road.h"
#include "sfx.h"
#include "state.h"

f32 RR_angleWrap(f32 a);
f32 RR_angleDiff(f32 a, f32 b);
f32 RR_atan2Fast(f32 y, f32 x);
f32 RR_minF(f32 a, f32 b);
f32 RR_clampF(f32 x, f32 min, f32 max);
s32 RR_randI(s32 n);
void RR_eulerToQuat(Vec3f *e, Vec4f *q);
void RR_vec4Copy(Vec4f *src, Vec4f *dst);
f32 RR_bodyInertiaAbout(Body *b, Vec3f *n, u16 kind);
f32 func_80037B24(Bike *k);
void func_80037C54(Bike *k, BikeWheel *p);
void func_800383A0(f32 *p, f32 lo, f32 lo_step, f32 hi, f32 hi_step);
void func_80039DFC(Bike *k, BikeWheel *p);
void func_8003A5F8(Bike *k);
void func_8003A6E8(Bike *bk, f32 k);
void RR_bodyClearForces(Body *b);
void RR_bodyClearImpulses(Body *b);
void func_8003A000(Bike *k);
f32 RR_bodyContactImpulse(Body *b, Vec3f *r, Vec3f *n, f32 k, u16 kind);
void RR_bodyLoadParams(Body *b, s32 kind);

extern s32 D_800A54D8;
extern s32 D_800A54DC;
extern f32 D_8009F520[];
extern f32 D_8009F540[];
void func_800645E4(Racer *p, u16 held, u16 pressed, f32 x);
void func_80056000(s32 weapon);
void func_8003D710(Bike *k, BikeWheel *p);
void func_8003DC4C(Bike *k, BikeWheel *p);

s32 func_80068E20(Racer *p, f32 dist, f32 range, u16 keep);
void RR_vec3AddMaxLength(Vec3f *a, Vec3f *b, Vec3f *out);
extern f32 D_800A1410;
extern Racer D_800D8570[];
extern s32 D_800A6418;
extern f32 D_8009F500[];
extern f32 D_8009F560[];
void func_8003EBC0(Bike *k);
extern f32 D_8009F580[];
extern s32 D_8009F5A0[];
f32 __sinf(f32 x);
f32 func_8009C760(f32 x);
s32 RR_signI(f32 x);
void RR_swapF(f32 *a, f32 *b);
f32 RR_maxF(f32 a, f32 b);
f32 func_8009C830(f32 x);
void func_80039FE8(BikeWheel *p);
void RR_objInit(Obj *o);
void func_80063654(HitInfo *p);
s32 RR_bodyIntegrateLinear(Body *b);
s32 RR_bodyPredictLinear(Body *b);
void RR_bodyPredictAngular(Body *b);
void RR_bodyStepDelta(Body *b);
void RR_vec3Reject(Vec3f *a, Vec3f *b, Vec3f *out);
extern s32 D_800A4F24;          // view layout (0: one view, 1: two, 2: four)
f32 RR_rand01(void);
void RR_objReset(Obj *o);
void RR_objCopy(Obj *src, Obj *dst);
void func_8003F0E8(Bike *k);
void func_80056724(Bike *k, f32 hit);
void func_80056824(Bike *k, f32 hit);
void RR_bikeUpdate(Bike *k);
void func_8003E0A4(Bike *k);
void func_80063B50(RacerEvents *e, s32 event, char *name, s32 kind);
void func_80063B7C(Racer *r);
f32 func_80066AC8(Racer *p);
void RR_stateRequest(s32 state);
extern s32 D_800A4FA0[];
extern u16 D_8009F5C4;
extern Vec3f D_8009F5CC;         // straight up

f32 func_80037AC0(Bike *k) {
    f32 ret = 0.0f;
    f32 v = k->unk4F4;

    if (ret < v) {
        f32 max = k->params.unk18;
        if (max < v) {
            k->unk4F4 = max;
            v = max;
        }
        return k->params.unk14 * v / max;
    }
    if (k->wheel[0].unkC4) {
        ret = k->params.unk14 * 12.0f;
    }
    return ret;
}

// Engine torque.
f32 func_80037B24(Bike *k) {
    f32 s;
    f32 rpm;
    f32 v;
    f32 base;

    s = 1.0f;
    if (k->unk81C != 0) {
        return 0.0f;
    }
    rpm = k->unk490 < 1000.0f ? 1000.0f : k->unk490;
    if (rpm <= k->params.unk4) {
        base = k->params.unkC + (rpm - 1000.0f) * (k->params.unk8 - k->params.unkC) / (k->params.unk4 - 1000.0f);
    } else {
        base = k->params.unk8 + (rpm - k->params.unk4) * (k->params.unk10 - k->params.unk8) / (k->params.unk0 - k->params.unk4);
    }
    v = k->unk494;
    if (k->unk490 <= v) {
        s = 1.0f;
        if (!(k->params.unk0 < v)) {
            s = v / k->params.unk0;
        }
    } else if (v < k->unk490) {
        s = k->unk490 * -0.28f / k->params.unk0;
    }
    if (0.0f < k->unk4C8) {
        s *= 1.15f;
    }
    s *= k->unk9C;
    return base * s;
}

void func_80037C54(Bike *k, BikeWheel *p) {
    RR_vec3Cross(&p->unk98, &k->unkB8, &p->unkA4);
    RR_vec3Normalize(&p->unkA4);
}

// Rebuilds the bike's frame and wheel contacts from the body.
void func_80037C90(Bike *bk) {
    Body *b = &bk->body;
    f32 cy, sy, cx, sx, cz, sz;
    f32 cb, sb;
    f32 x1, z1, x2, z2, x3, z3, x4, z4, x5, z5, x6;
    f32 k;
    f32 w;
    f32 len;
    f32 dz;
    Vec3f dir;
    Vec3f v;

    cy = __cosf(bk->unk4AC);
    sy = __sinf(bk->unk4AC);
    cx = __cosf(b->euler_next.x);
    sx = __sinf(b->euler_next.x);
    cz = __cosf(b->euler_next.y);
    sz = __sinf(b->euler_next.y);
    cb = __cosf(b->euler_next.z);
    sb = __sinf(b->euler_next.z);
    bk->unkB8.x = cb * cy;
    bk->unkB8.y = sb * cy;
    bk->unkB8.z = -sy;
    bk->unkDC.x = -(sb * cy);
    bk->unkDC.y = cb * cy;
    bk->unkDC.z = 0.0f;
    RR_vec3Normalize(&bk->unkDC);
    RR_vec3Add(&bk->wheel[0].unk98, &bk->wheel[1].unk98, &dir);
    RR_vec3Normalize(&dir);
    dz = dir.z;
    bk->unk4B8 = -RR_angleWrap(RR_atan2Fast(RR_vec3Dot(&dir, &bk->unkDC), dz));
    bk->unk4C0 = __cosf(bk->unk4B8);
    bk->unk4BC = __sinf(bk->unk4B8);
    bk->unkC4.x = cb * sy * bk->unk4C0 + bk->unk4BC * sb;
    bk->unkC4.y = sb * sy * bk->unk4C0 - bk->unk4BC * cb;
    bk->unkC4.z = cy * bk->unk4C0;
    RR_vec3Cross(&bk->unkC4, &bk->unkB8, &bk->unkD0);
    RR_vec3Copy(&bk->unkC4, &bk->wheel[0].unk98);
    RR_vec3Copy(&bk->unkC4, &bk->wheel[1].unk98);
    func_80037C54(bk, &bk->wheel[0]);
    func_80037C54(bk, &bk->wheel[1]);

    x1 = bk->params.unk30 * 0.5f;
    z1 = bk->params.unk1C;
    bk->wheel[0].unk58.x = x1 * b->axis_x.x - z1 * b->axis_z.x;
    bk->wheel[0].unk58.y = x1 * b->axis_x.y - z1 * b->axis_z.y;
    bk->wheel[0].unk58.z = x1 * b->axis_x.z - z1 * b->axis_z.z;
    bk->wheel[0].unk64.x = x1 * b->axis_x_next.x - z1 * b->axis_z_next.x;
    bk->wheel[0].unk64.y = x1 * b->axis_x_next.y - z1 * b->axis_z_next.y;
    bk->wheel[0].unk64.z = x1 * b->axis_x_next.z - z1 * b->axis_z_next.z;
    RR_vec3Add(&b->pos, &bk->wheel[0].unk58, &bk->wheel[0].unk40);
    RR_vec3Add(&b->pos_next, &bk->wheel[0].unk64, &bk->wheel[0].unk4C);

    x2 = bk->params.unk30 * 0.5f;
    z2 = bk->params.unk20;
    bk->unk50C.x = x2 * b->axis_x_next.x + z2 * b->axis_z_next.x;
    bk->unk50C.y = x2 * b->axis_x_next.y + z2 * b->axis_z_next.y;
    bk->unk50C.z = x2 * b->axis_x_next.z + z2 * b->axis_z_next.z;
    RR_vec3Add(&b->pos_next, &bk->unk50C, &bk->unk524);

    x3 = bk->params.unk30 * -0.5f;
    z3 = bk->params.unk24;
    bk->unk518.x = x3 * b->axis_x_next.x + z3 * b->axis_z_next.x;
    bk->unk518.y = x3 * b->axis_x_next.y + z3 * b->axis_z_next.y;
    bk->unk518.z = x3 * b->axis_x_next.z + z3 * b->axis_z_next.z;
    RR_vec3Add(&b->pos_next, &bk->unk518, &bk->unk530);

    RR_vec3Cross(&b->ang_vel, &bk->wheel[0].unk58, &bk->wheel[0].unk70);
    RR_vec3Add(&bk->wheel[0].unk70, &b->vel, &bk->wheel[0].unk70);
    RR_vec3Cross(&b->ang_vel_next, &bk->wheel[0].unk64, &bk->wheel[0].unk7C);
    RR_vec3Add(&bk->wheel[0].unk7C, &b->vel_next, &bk->wheel[0].unk7C);
    bk->wheel[0].unk88 = RR_vec3Length(&bk->wheel[0].unk7C);

    x4 = bk->params.unk30 * -0.5f;
    z4 = bk->params.unk1C;
    bk->wheel[1].unk58.x = x4 * b->axis_x.x - z4 * b->axis_z.x;
    bk->wheel[1].unk58.y = x4 * b->axis_x.y - z4 * b->axis_z.y;
    bk->wheel[1].unk58.z = x4 * b->axis_x.z - z4 * b->axis_z.z;
    RR_vec3Add(&b->pos, &bk->wheel[1].unk58, &bk->unk53C);
    bk->unk53C.z -= bk->wheel[1].unk8;
    if (bk->unk100 == 9) {
        bk->unk548 = bk->params.unk1C * __sinf(RR_angleDiff(bk->unk4AC, b->euler.y));
        bk->unk54C = bk->params.unk1C * __cosf(RR_angleDiff(bk->unk4AC, b->euler.y));
    } else {
        bk->unk548 = 0.0f;
        bk->unk54C = bk->params.unk1C;
    }

    x5 = bk->params.unk30 * -0.5f - bk->unk548;
    z5 = bk->unk54C;
    bk->wheel[1].unk58.x = x5 * b->axis_x.x - z5 * b->axis_z.x;
    bk->wheel[1].unk58.y = x5 * b->axis_x.y - z5 * b->axis_z.y;
    bk->wheel[1].unk58.z = x5 * b->axis_x.z - z5 * b->axis_z.z;
    bk->wheel[1].unk64.x = x5 * b->axis_x_next.x - z5 * b->axis_z_next.x;
    bk->wheel[1].unk64.y = x5 * b->axis_x_next.y - z5 * b->axis_z_next.y;
    bk->wheel[1].unk64.z = x5 * b->axis_x_next.z - z5 * b->axis_z_next.z;
    RR_vec3Add(&b->pos, &bk->wheel[1].unk58, &bk->wheel[1].unk40);
    RR_vec3Add(&b->pos_next, &bk->wheel[1].unk64, &bk->wheel[1].unk4C);
    RR_vec3Cross(&b->ang_vel, &bk->wheel[1].unk58, &bk->wheel[1].unk70);
    RR_vec3Add(&bk->wheel[1].unk70, &b->vel, &bk->wheel[1].unk70);
    RR_vec3Cross(&b->ang_vel_next, &bk->wheel[1].unk64, &bk->wheel[1].unk7C);
    RR_vec3Add(&bk->wheel[1].unk7C, &b->vel_next, &bk->wheel[1].unk7C);
    bk->wheel[1].unk88 = RR_vec3Length(&bk->wheel[1].unk7C);

    if (2.0f < b->speed_next) {
        w = RR_vec3Dot(&bk->body.ang_vel_next, &b->axis_x);
        RR_vec3Copy(&b->vel_next, &v);
        k = w * bk->params.unk1C;
        v.x += k * b->axis_y.x;
        v.y += k * b->axis_y.y;
        k *= b->axis_y.z;
        v.z += k;
        x6 = RR_vec3Dot(&v, &bk->unkD0);
        k = RR_vec3Dot(&v, &bk->unkB8);
        len = sqrtf(k * k + x6 * x6);
        if (len != 0.0f) {
            bk->unk4B0 = x6 / len;
            bk->unk4B4 = k / len;
        } else {
            bk->unk4B0 = 0.0f;
            bk->unk4B4 = 1.0f;
        }
    } else {
        bk->unk4B0 = 0.0f;
        bk->unk4B4 = 1.0f;
    }
}

// Moves *p into [lo, hi] by at most the two step sizes.
void func_800383A0(f32 *p, f32 lo, f32 lo_step, f32 hi, f32 hi_step) {
    f32 t;
    f32 v;

    if (hi < lo) {
        RR_swapF(&lo, &hi);
        RR_swapF(&lo_step, &hi_step);
    }
    if (*p < lo) {
        t = (lo - *p) * 0.5f;
        if (t <= lo_step) {
            if (t <= hi_step) {
                *p = lo;
                lo_step -= t;
                hi_step -= t;
            } else {
                *p += hi_step;
                if (lo - *p < lo_step) {
                    *p = lo;
                } else {
                    *p += lo_step;
                }
                return;
            }
        } else if (t <= hi_step) {
            *p += lo_step;
            lo_step = 0.0f;
            if (lo - *p < hi_step) {
                hi_step -= lo - *p;
                *p = lo;
            } else {
                *p += hi_step;
                return;
            }
        } else {
            *p += lo_step;
            *p += hi_step;
            return;
        }
    }
    if (hi <= *p) {
        t = (*p - hi) * 0.5f;
        if (t <= lo_step) {
            if (t <= hi_step) {
                lo_step -= t;
                hi_step -= t;
                *p = hi;
            } else {
                *p -= hi_step;
                v = *p - hi;
                hi_step = 0.0f;
                if (v < lo_step) {
                    lo_step -= v;
                    *p = hi;
                } else {
                    *p -= lo_step;
                    return;
                }
            }
        } else if (t <= hi_step) {
            *p -= lo_step;
            if (*p - hi < hi_step) {
                *p = hi;
            } else {
                *p -= hi_step;
            }
            return;
        } else {
            *p -= lo_step;
            *p -= hi_step;
            return;
        }
    }
    if (lo_step <= hi_step) {
        hi_step -= lo_step;
        if (hi - *p <= hi_step) {
            *p = hi;
        } else {
            *p += hi_step;
        }
    } else {
        lo_step -= hi_step;
        if (*p - lo <= lo_step) {
            *p = lo;
        } else {
            *p -= lo_step;
        }
    }
}

// The bike's version of RR_bodyIntegrateAngular (no "moving again" test, and some states never rest).
void RR_bikeIntegrateAngular(Bike *k) {
    Body *b = &k->body;
    Vec3f prev_ang_vel;
    Vec4f spin;
    Vec4f dq;
    Vec3f local;
    Vec3f w;
    Vec3f dmom;
    f32 len;
    f32 h;

    if (b->flags & 1) {
        RR_vec3Copy(&b->ang_impulse, &dmom);
    } else {
        dmom.x = g_frame_dt * (b->torque.x + b->ang_impulse.x * g_frame_rate);
        dmom.y = g_frame_dt * (b->torque.y + b->ang_impulse.y * g_frame_rate);
        dmom.z = g_frame_dt * (b->torque.z + b->ang_impulse.z * g_frame_rate);
    }
    RR_vec3Add(&b->ang_mom, &dmom, &b->ang_mom);
    RR_vec3Copy(&b->ang_vel, &prev_ang_vel);
    local.x = RR_vec3Dot(&b->ang_mom, &b->axis_x);
    local.y = RR_vec3Dot(&b->ang_mom, &b->axis_y);
    local.z = RR_vec3Dot(&b->ang_mom, &b->axis_z);
    w.x = local.x * b->params.inv_inertia.x;
    w.y = local.y * b->params.inv_inertia.y;
    w.z = local.z * b->params.inv_inertia.z;
    b->ang_vel.x = w.x * b->axis_x.x + w.y * b->axis_y.x + w.z * b->axis_z.x;
    b->ang_vel.y = w.x * b->axis_x.y + w.y * b->axis_y.y + w.z * b->axis_z.y;
    b->ang_vel.z = w.x * b->axis_x.z + w.y * b->axis_y.z + w.z * b->axis_z.z;
    len = RR_vec3Length(&b->ang_vel);
    if (len > 12.0f) {
        RR_vec3Scale(&b->ang_vel, &b->ang_vel, 0.9f);
        RR_vec3Scale(&b->ang_mom, &b->ang_mom, 0.9f);
    }
    if (k->unk100 != 3 && k->unk100 != 6 && k->unk100 != 10 && k->unk100 != 9 &&
        b->speed < 0.375f && len < 0.75f && !(b->flags & 2)) {
        RR_vec3Zero(&b->vel);
        b->speed = 0.0f;
        RR_vec3Zero(&b->ang_vel);
        RR_vec3Zero(&b->ang_mom);
        b->flags |= 1;
    }
    h = g_frame_dt * 0.5f;
    spin.x = h * b->ang_vel.x;
    spin.y = h * b->ang_vel.y;
    spin.z = h * b->ang_vel.z;
    spin.w = 0.0f;
    RR_quatMul(&spin, &b->quat, &dq);
    RR_quatAdd(&dq, &b->quat, &b->quat);
    RR_quatNormalize(&b->quat, &b->quat);
    RR_quatToAxes(&b->quat, &b->axis_x, &b->axis_y, &b->axis_z);
    RR_axesToEuler(&b->axis_x, &b->axis_y, &b->axis_z, &b->euler);
}

void func_80038994(Bike *bk) {
    Body *b = &bk->body;
    Vec4f spin;
    Vec4f dq;
    Vec3f w;
    Vec3f m;
    Vec3f c;
    f32 dt;
    f32 k;
    f32 n;
    f32 lim;
    f32 s;
    f32 len;
    f32 h;

    dt = g_frame_dt;
    b->ang_mom.x += dt * b->torque.x + b->ang_impulse.x;
    b->ang_mom.y += dt * b->torque.y + b->ang_impulse.y;
    b->ang_mom.z += dt * b->torque.z + b->ang_impulse.z;
    m.x = RR_vec3Dot(&b->ang_mom, &b->axis_x);
    m.y = RR_vec3Dot(&b->ang_mom, &b->axis_y);
    m.z = RR_vec3Dot(&b->ang_mom, &b->axis_z);
    w.x = m.x * b->params.inv_inertia.x;
    w.y = m.y * b->params.inv_inertia.y;
    w.z = m.z * b->params.inv_inertia.z;
    b->ang_vel.x = w.x * b->axis_x.x + w.y * b->axis_y.x + w.z * b->axis_z.x;
    b->ang_vel.y = w.x * b->axis_x.y + w.y * b->axis_y.y + w.z * b->axis_z.y;
    b->ang_vel.z = w.x * b->axis_x.z + w.y * b->axis_y.z + w.z * b->axis_z.z;
    RR_vec3Cross(&bk->unkB8, &bk->unkDC, &c);
    s = RR_vec3Dot(&b->ang_vel, &c);
    b->ang_vel.x -= s * c.x;
    b->ang_vel.y -= s * c.y;
    b->ang_vel.z -= s * c.z;
    k = RR_vec3Dot(&bk->unkE8, &bk->unkDC) / bk->body.params.mass;
    n = RR_vec3Dot(&b->vel, &bk->unkB8);
    lim = n * n * 0.125f;
    if (0.0f < k) {
        if (lim < k) {
            k = lim;
        }
    } else {
        lim = -lim;
        if (k < lim) {
            k = lim;
        }
    }
    if (1.0f < n) {
        s = k / n;
    } else {
        s = 0.0f;
        if (n < -0.375f) {
            bk->wheel[1].unk24 = 3;
        }
    }
    b->ang_vel.x += s * c.x;
    b->ang_vel.y += s * c.y;
    b->ang_vel.z += s * c.z;
    w.x = RR_vec3Dot(&b->ang_vel, &b->axis_x);
    w.y = RR_vec3Dot(&b->ang_vel, &b->axis_y);
    w.z = RR_vec3Dot(&b->ang_vel, &b->axis_z);
    m.x = w.x * b->params.inertia.x;
    m.y = w.y * b->params.inertia.y;
    m.z = w.z * b->params.inertia.z;
    b->ang_mom.x = m.x * b->axis_x.x + m.y * b->axis_y.x + m.z * b->axis_z.x;
    b->ang_mom.y = m.x * b->axis_x.y + m.y * b->axis_y.y + m.z * b->axis_z.y;
    b->ang_mom.z = m.x * b->axis_x.z + m.y * b->axis_y.z + m.z * b->axis_z.z;
    len = RR_vec3Length(&b->ang_vel);
    if (b->speed < 0.375f && len < 0.75f && !(b->flags & 2)) {
        RR_vec3Zero(&b->vel);
        RR_vec3Zero(&b->ang_vel);
        RR_vec3Zero(&b->ang_mom);
        b->flags |= 1;
    }
    h = g_frame_dt * 0.5f;
    spin.x = h * b->ang_vel.x;
    spin.y = h * b->ang_vel.y;
    spin.z = h * b->ang_vel.z;
    spin.w = 0.0f;
    RR_quatMul(&spin, &b->quat, &dq);
    RR_quatAdd(&dq, &b->quat, &b->quat);
    RR_quatNormalize(&b->quat, &b->quat);
    RR_quatToAxes(&b->quat, &b->axis_x, &b->axis_y, &b->axis_z);
    RR_axesToEuler(&b->axis_x, &b->axis_y, &b->axis_z, &b->euler);
}

void func_80038E48(Bike *bk) {
    Body *b = &bk->body;
    Vec4f spin;
    Vec4f dq;
    Vec3f w;
    Vec3f m;
    Vec3f c;
    f32 k;
    f32 n;
    f32 lim;
    f32 s;
    f32 len;
    f32 h;
    f32 dt;

    RR_vec3Cross(&bk->unkB8, &bk->unkDC, &c);
    s = RR_vec3Dot(&b->ang_vel, &c);
    b->ang_vel.x -= s * c.x;
    b->ang_vel.y -= s * c.y;
    b->ang_vel.z -= s * c.z;
    k = RR_vec3Dot(&bk->unkE8, &bk->unkDC) / bk->body.params.mass;
    n = RR_vec3Dot(&b->vel, &bk->unkB8);
    lim = n * n * 0.125f;
    if (0.0f < k) {
        if (lim < k) {
            k = lim;
        }
    } else {
        lim = -lim;
        if (k < lim) {
            k = lim;
        }
    }
    if (1.0f < n) {
        s = k / n;
    } else {
        s = 0.0f;
        if (n < -0.375f) {
            bk->wheel[1].unk24 = 3;
        }
    }
    b->ang_vel.x += s * c.x;
    b->ang_vel.y += s * c.y;
    b->ang_vel.z += s * c.z;
    w.x = RR_vec3Dot(&b->ang_vel, &b->axis_x);
    w.y = RR_vec3Dot(&b->ang_vel, &b->axis_y);
    w.z = RR_vec3Dot(&b->ang_vel, &b->axis_z);
    m.x = w.x * b->params.inertia.x;
    m.y = w.y * b->params.inertia.y;
    m.z = w.z * b->params.inertia.z;
    dt = g_frame_dt;
    b->ang_mom.x = m.x * b->axis_x.x + m.y * b->axis_y.x + m.z * b->axis_z.x;
    b->ang_mom.y = m.x * b->axis_x.y + m.y * b->axis_y.y + m.z * b->axis_z.y;
    b->ang_mom.z = m.x * b->axis_x.z + m.y * b->axis_y.z + m.z * b->axis_z.z;
    b->ang_mom.x += dt * b->torque.x + b->ang_impulse.x;
    b->ang_mom.y += dt * b->torque.y + b->ang_impulse.y;
    b->ang_mom.z += dt * b->torque.z + b->ang_impulse.z;
    m.x = RR_vec3Dot(&b->ang_mom, &b->axis_x);
    m.y = RR_vec3Dot(&b->ang_mom, &b->axis_y);
    m.z = RR_vec3Dot(&b->ang_mom, &b->axis_z);
    w.x = m.x * b->params.inv_inertia.x;
    w.y = m.y * b->params.inv_inertia.y;
    w.z = m.z * b->params.inv_inertia.z;
    b->ang_vel.x = w.x * b->axis_x.x + w.y * b->axis_y.x + w.z * b->axis_z.x;
    b->ang_vel.y = w.x * b->axis_x.y + w.y * b->axis_y.y + w.z * b->axis_z.y;
    b->ang_vel.z = w.x * b->axis_x.z + w.y * b->axis_y.z + w.z * b->axis_z.z;
    len = RR_vec3Length(&b->ang_vel);
    if (b->speed < 0.375f && len < 0.75f && !(b->flags & 2)) {
        RR_vec3Zero(&b->vel);
        b->speed = 0.0f;
        RR_vec3Zero(&b->ang_vel);
        RR_vec3Zero(&b->ang_mom);
        b->flags |= 1;
    }
    h = g_frame_dt * 0.5f;
    spin.x = h * b->ang_vel.x;
    spin.y = h * b->ang_vel.y;
    spin.z = h * b->ang_vel.z;
    spin.w = 0.0f;
    RR_quatMul(&spin, &b->quat, &dq);
    RR_quatAdd(&dq, &b->quat, &b->quat);
    RR_quatNormalize(&b->quat, &b->quat);
    RR_quatToAxes(&b->quat, &b->axis_x, &b->axis_y, &b->axis_z);
    RR_axesToEuler(&b->axis_x, &b->axis_y, &b->axis_z, &b->euler);
}

void func_80039324(Bike *bk) {
    Body *b = &bk->body;
    Vec3f prev_ang_vel;
    Vec4f spin;
    Vec4f dq;
    Vec3f w;
    Vec3f m;
    Vec3f c;
    f32 dt;
    f32 k;
    f32 n;
    f32 lim;
    f32 len;
    f32 h;

    dt = g_frame_dt;
    b->ang_mom.x += dt * b->torque.x + b->ang_impulse.x;
    b->ang_mom.y += dt * b->torque.y + b->ang_impulse.y;
    b->ang_mom.z += dt * b->torque.z + b->ang_impulse.z;
    RR_vec3Copy(&b->ang_vel, &prev_ang_vel);
    m.x = RR_vec3Dot(&b->ang_mom, &b->axis_x);
    m.y = RR_vec3Dot(&b->ang_mom, &b->axis_y);
    m.z = RR_vec3Dot(&b->ang_mom, &b->axis_z);
    w.x = m.x * b->params.inv_inertia.x;
    w.y = m.y * b->params.inv_inertia.y;
    w.z = m.z * b->params.inv_inertia.z;
    b->ang_vel.x = w.x * b->axis_x.x + w.y * b->axis_y.x + w.z * b->axis_z.x;
    b->ang_vel.y = w.x * b->axis_x.y + w.y * b->axis_y.y + w.z * b->axis_z.y;
    b->ang_vel.z = w.x * b->axis_x.z + w.y * b->axis_y.z + w.z * b->axis_z.z;
    RR_vec3Cross(&bk->unkB8, &bk->unkDC, &c);
    k = RR_vec3Dot(&b->ang_vel, &c);
    b->ang_vel.x -= k * c.x;
    b->ang_vel.y -= k * c.y;
    b->ang_vel.z -= k * c.z;
    k = RR_vec3Dot(&bk->unkE8, &bk->unkDC) / bk->body.params.mass;
    n = RR_vec3Dot(&b->vel, &bk->unkB8);
    lim = n * n * 0.125f;
    if (0.0f < k) {
        if (lim < k) {
            k = lim;
        }
    } else {
        lim = -lim;
        if (k < lim) {
            k = lim;
        }
    }
    if (1.0f < n) {
        k = k / n;
    } else {
        k = 0.0f;
        if (n < -0.375f) {
            bk->wheel[1].unk24 = 3;
        }
    }
    RR_clampF(k, 0.0f, 62.831856f);
    b->ang_vel.x += k * c.x;
    b->ang_vel.y += k * c.y;
    b->ang_vel.z += k * c.z;
    w.x = RR_vec3Dot(&b->ang_vel, &b->axis_x);
    w.y = RR_vec3Dot(&b->ang_vel, &b->axis_y);
    w.z = RR_vec3Dot(&b->ang_vel, &b->axis_z);
    m.x = w.x * b->params.inertia.x;
    m.y = w.y * b->params.inertia.y;
    m.z = w.z * b->params.inertia.z;
    b->ang_mom.x = m.x * b->axis_x.x + m.y * b->axis_y.x + m.z * b->axis_z.x;
    b->ang_mom.y = m.x * b->axis_x.y + m.y * b->axis_y.y + m.z * b->axis_z.y;
    b->ang_mom.z = m.x * b->axis_x.z + m.y * b->axis_y.z + m.z * b->axis_z.z;
    len = RR_vec3Length(&b->ang_vel);
    if (b->speed < 0.375f && len < 0.75f && !(b->flags & 2)) {
        RR_vec3Zero(&b->vel);
        b->speed = 0.0f;
        RR_vec3Zero(&b->ang_vel);
        RR_vec3Zero(&b->ang_mom);
        b->flags |= 1;
    }
    h = g_frame_dt * 0.5f;
    spin.x = h * b->ang_vel.x;
    spin.y = h * b->ang_vel.y;
    spin.z = h * b->ang_vel.z;
    spin.w = 0.0f;
    RR_quatMul(&spin, &b->quat, &dq);
    RR_quatAdd(&dq, &b->quat, &b->quat);
    RR_quatNormalize(&b->quat, &b->quat);
    RR_quatToAxes(&b->quat, &b->axis_x, &b->axis_y, &b->axis_z);
    RR_axesToEuler(&b->axis_x, &b->axis_y, &b->axis_z, &b->euler);
}

// Adds a wheel's force (unk8C, in its own axes) to the bike's accumulators.
void RR_bikeWheelAddForce(Bike *k, BikeWheel *p) {
    Body *b = &k->body;

    k->unkE8.x += k->unkB8.x * p->unk8C.x + p->unkA4.x * p->unk8C.y + p->unk98.x * p->unk8C.z;
    k->unkE8.y += k->unkB8.y * p->unk8C.x + p->unkA4.y * p->unk8C.y + p->unk98.y * p->unk8C.z;
    k->unkE8.z += k->unkB8.z * p->unk8C.x + p->unkA4.z * p->unk8C.y + p->unk98.z * p->unk8C.z;
    b->force.x += k->unkB8.x * p->unk8C.x + p->unkA4.x * p->unk8C.y + p->unk98.x * p->unk8C.z;
    b->force.y += k->unkB8.y * p->unk8C.x + p->unkA4.y * p->unk8C.y + p->unk98.y * p->unk8C.z;
    b->force.z += k->unkB8.z * p->unk8C.x + p->unkA4.z * p->unk8C.y + p->unk98.z * p->unk8C.z;
}

void RR_bikeWheelAddTorque(Bike *k, BikeWheel *p) {
    Body *b = &k->body;
    Vec3f t;

    RR_vec3Cross(&p->unk64, &p->unk98, &t);
    b->torque.x += p->unk8C.z * t.x;
    b->torque.y += p->unk8C.z * t.y;
    b->torque.z += p->unk8C.z * t.z;
    RR_vec3Cross(&p->unk64, &p->unkA4, &t);
    b->torque.x += p->unk8C.y * t.x;
    b->torque.y += p->unk8C.y * t.y;
    b->torque.z += p->unk8C.y * t.z;
    RR_vec3Cross(&p->unk64, &k->unkB8, &t);
    b->torque.x += p->unk8C.x * t.x;
    b->torque.y += p->unk8C.x * t.y;
    b->torque.z += p->unk8C.x * t.z;
}

void func_80039AAC(Bike *k, BikeWheel *p) {
    f32 target;
    f32 rate;
    f32 t;
    f32 ratio;

    if (p->unk0 == 1) {
        rate = func_80037AC0(k);
        target = 0.0f;
    } else {
        t = func_80037B24(k);
        ratio = k->params.unk40 * k->params.unk4C[k->unk48C];
        target = k->unk494 * 0.10471976f / ratio;
        rate = ratio * fabsf(t);
        if (k->unk7F6) {
            rate = target = 0.0f;
        }
    }
    func_800383A0(&p->unk28, target, rate * g_frame_dt / p->unkC, 0.0f, 0.0f);
    p->unk30 = 0.0f;
}

void func_80039B84(Bike *k, BikeWheel *p) {
    p->unk28 = RR_vec3Dot(&k->body.vel_next, &k->unkB8) / (p->unk4 * k->unk98);
    p->unk30 = 0.0f;
}

void func_80039BD4(Bike *k, BikeWheel *p) {
    p->unk28 = RR_vec3Dot(&k->body.vel_next, &k->unkB8) / (p->unk4 * k->unk98);
    p->unk30 = 0.0f;
}

void func_80039C24(Bike *k, BikeWheel *p) {
    f32 target;
    f32 rate;
    f32 t;
    f32 ratio;
    f32 cur;

    p->unk30 = -p->unk8C.x * p->unk4 * 1.1f;
    cur = RR_vec3Dot(&k->body.vel_next, &k->unkB8) / (p->unk4 * k->unk98);
    if (p->unk0 == 1) {
        rate = func_80037AC0(k);
        target = 0.0f;
    } else {
        t = func_80037B24(k);
        ratio = k->params.unk40 * k->params.unk4C[k->unk48C];
        target = k->unk494 * 0.10471976f / ratio;
        rate = ratio * fabsf(t);
        if (k->unk7F6) {
            rate = target = 0.0f;
        }
    }
    func_800383A0(&p->unk28, target, rate * g_frame_dt / p->unkC, cur, fabsf(p->unk30) * g_frame_dt / p->unkC);
    p->unk30 = 0.0f;
}

void func_80039D48(Bike *k, BikeWheel *p) {
    switch (p->unk20) {
        case 1:
            func_80039BD4(k, p);
            break;
        case 2:
            func_80039B84(k, p);
            break;
        case 4:
            func_80039AAC(k, p);
            break;
        case 3:
            func_80039C24(k, p);
            break;
    }
    if (p->unk28 < 0.0f) {
        p->unk28 = 0.0f;
    }
}

void func_80039DFC(Bike *k, BikeWheel *p) {
    f32 ratio;

    if (p->unkC4) {
        p->unkC0 += g_frame_dt;
    }
    RR_vec3Dot(&k->body.vel_next, &k->unkB8);
    ratio = p->unk4 * k->unk98;
    switch (p->unk24) {
        case 2:
            if (p->unk28 * ratio < 1.0f && 0.0f < k->unk4F4) {
                if (RR_vec3Length(&k->body.impulse) == 0.0f) {
                    p->unk28 = 0.0f;
                    p->unk24 = 1;
                }
            }
            break;
        case 1:
            if (p->unkC4 && 3.0f < p->unkC0) {
                p->unkC4 = 0;
                p->unkC0 = 0.0f;
            }
            if (0.375f < p->unk28 * (p->unk4 * k->unk98)) {
                p->unk24 = 2;
            }
            break;
        case 3:
            if (p->unk88 < 3.0f && p->unk28 * ratio < 1.5f) {
                if (0.0f < k->unk4F4) {
                    p->unk24 = 1;
                    p->unk28 = 0.0f;
                } else {
                    p->unk24 = 2;
                }
            }
            break;
    }
    p->unk20 = p->unk24;
    if (p->unk24 == 3) {
        p->unkB0 = 1.0f;
    } else if (p->unk24 != 2) {
        p->unkB0 = 0.0f;
    }
}

void func_80039FE8(BikeWheel *p) {
    p->unk24 = 3;
    p->unkB0 = 1.0f;
}

// Engine speed, the stall/restart timer, the drive state from the two wheels.
extern f32 D_800A1818;
extern f32 D_800A1408;
extern f32 D_800A140C;

void func_8003A000(Bike *k) {
    Body *b = &k->body;
    Vec3f push;
    f32 a;

    func_80039DFC(k, &k->wheel[0]);
    func_80039DFC(k, &k->wheel[1]);
    if (!(2.0f < k->wheel[1].unk28 * k->wheel[1].unk4) && k->unk81C != 0) {
        if (0.0f < k->unk490) {
            k->unk490 = k->unk490 + (k->unk494 - k->unk490) * 0.1f;
        } else {
            k->unk490 = 0.0f;
        }
    } else {
        k->unk490 = k->params.unk40 * k->params.unk4C[k->unk48C] * k->wheel[1].unk28 * 9.549296f;
    }
    if (k->unk490 < 0.0f) {
        k->unk490 = 0.0f;
    }
    if (k->unk490 == 0.0f && k->unk81C != 0) {
        if (k->unk85C == 0.0f) {
            if (k->racer->unk26) {
                a = ((k->racer->unk0 + 3) * 17 + RR_randI(3)) % 20 * 0.05f;
                if (D_800A1818 > a) {
                    k->unk85C = g_frame_dt;
                }
            } else {
                if (D_800A1818 >= 1.0f || k->unk494 > 1000.0f) {
                    k->unk85C = g_frame_dt;
                }
            }
        } else {
            k->unk85C += g_frame_dt;
            if (1.0f <= k->unk85C) {
                k->unk85C = 0.0f;
                k->unk490 = 1000.0f;
            }
        }
    }
    if (k->unk100 == 8) {
        k->unk7F0 = 1.0f;
    } else {
        k->unk7F0 = 1.0f - g_surface_props[k->obj[1].surface].unk0[2];
        k->unk7F0 *= __sinf(k->unk4AC) * 0.2f + 1.0f;
    }
    k->unk498 += D_800A1408 * RR_clampF(k->unk7F0 * k->unk490 - k->unk498, -D_800A140C, D_800A140C);
    if (k->unk7F6) {
        if (k->wheel[0].unk20 != 4) {
            k->wheel[0].unk20 = 3;
        }
        if (k->wheel[1].unk20 != 4) {
            k->wheel[1].unk20 = 3;
        }
        if (k->unk7FC) {
            k->unk100 = k->unk104;
            return;
        }
    }
    switch (k->wheel[0].unk20) {
        case 1:
            switch (k->wheel[1].unk20) {
                case 1:
                    k->unk104 = 1;
                    RR_vec3Zero(&k->body.vel);
                    RR_vec3Zero(&k->body.vel_next);
                    RR_vec3Zero(&k->wheel[0].unk70);
                    RR_vec3Zero(&k->wheel[1].unk70);
                    RR_vec3Zero(&k->wheel[0].unk7C);
                    RR_vec3Zero(&k->wheel[1].unk7C);
                    k->body.speed = 0.0f;
                    k->body.speed_next = 0.0f;
                    k->wheel[0].unk88 = 0.0f;
                    k->wheel[1].unk88 = 0.0f;
                    break;
                case 2:
                    k->unk104 = 2;
                    break;
                case 3:
                    k->unk104 = 6;
                    break;
                case 4:
                    k->unk104 = 10;
                    break;
            }
            break;
        case 2:
            switch (k->wheel[1].unk20) {
                case 1:
                    k->unk104 = 2;
                    break;
                case 2:
                    k->unk104 = 2;
                    break;
                case 3:
                    k->unk104 = 3;
                    break;
                case 4:
                    k->unk104 = 10;
                    break;
            }
            break;
        case 3:
            switch (k->wheel[1].unk20) {
                case 1:
                    k->unk104 = 4;
                    break;
                case 2:
                    k->unk104 = 4;
                    break;
                case 3:
                    k->unk104 = 5;
                    break;
                case 4:
                    k->unk104 = 12;
                    break;
            }
            break;
        case 4:
            switch (k->wheel[1].unk20) {
                case 1:
                    k->unk104 = 9;
                    break;
                case 2:
                    k->unk104 = 9;
                    break;
                case 3:
                    k->unk104 = 11;
                    break;
                case 4:
                    k->unk104 = 8;
                    break;
            }
            break;
    }
    k->unk100 = k->unk104;
    if (k->unk100 == 8) {
        k->body.flags |= 2;
    } else {
        k->body.flags &= ~2;
    }
    if (k->unk100 == 2) {
        if (RR_vec3Dot(&k->unkB8, &b->vel) < 1.0f) {
            RR_vec3Scale(&k->unkB8, &push, 1.0f);
            RR_vec3Add(&b->vel, &push, &b->vel);
            RR_vec3Add(&b->vel_next, &push, &b->vel_next);
        }
    }
}

void func_8003A550(Bike *k) {
    Body *b = &k->body;

    b->euler.y = k->unk4AC * 0.5f + b->euler.y * 0.5f;
}

void func_8003A578(Bike *k) {
    Body *b = &k->body;

    b->euler.y = k->unk4AC * 0.5f + b->euler.y * 0.5f;
    b->euler.z = RR_angleWrap(b->euler.z + RR_angleDiff(RR_angleWrap(RR_atan2Fast(b->vel.y, b->vel.x)), b->euler.z) * 0.2f);
}

void func_8003A5F8(Bike *bk) {
    Body *b = &bk->body;
    f32 h = bk->unk4AC;
    f32 k = 0.5f;
    f32 t = 1.0f;
    f32 y = h * k - bk->params.unk6C;

    if (1.25f < bk->unk4C8) {
        if (!(2.25f < bk->unk4C8)) {
            t = bk->unk4C8 - 1.25f;
        }
        y = RR_minF(b->euler.y - t * 0.05f, y);
    }
    b->euler.y = k * y + (1.0f - k) * b->euler.y;
    b->euler.z = RR_angleWrap(b->euler.z + RR_angleDiff(RR_angleWrap(RR_atan2Fast(b->vel.y, b->vel.x)), b->euler.z) * 0.2f);
}

void func_8003A6E8(Bike *bk, f32 k) {
    Body *b = &bk->body;

    b->euler.z = RR_angleWrap(b->euler.z + k * 0.25f * RR_angleDiff(RR_angleWrap(RR_atan2Fast(b->vel.y, b->vel.x)), b->euler.z));
}

void func_8003A758(Bike *k, f32 a, f32 b, f32 c) {
    Body *bd = &k->body;
    Vec3f va;
    Vec3f vb;
    Vec3f vc;
    f32 d;

    if (a < c && b < c) {
        if (c <= 0.15f) {
            c *= 0.5f;
        } else {
            c = c + 0.075f - 0.15f;
        }
        RR_vec3Scale(&k->unkC4, &vc, c / k->unkC4.z);
        RR_vec3Add(&k->wheel[0].unk40, &vc, &k->wheel[0].unk40);
        RR_vec3Add(&k->wheel[1].unk40, &vc, &k->wheel[1].unk40);
        RR_vec3Add(&k->unk53C, &vc, &k->unk53C);
        RR_vec3Add(&bd->pos, &vc, &bd->pos);
        return;
    }
    if (a <= 0.15f) {
        a *= 0.5f;
    } else {
        a = a + 0.075f - 0.15f;
    }
    if (b <= 0.15f) {
        b *= 0.5f;
    } else {
        b = b + 0.075f - 0.15f;
    }
    if (0.0f <= b && 0.0f <= a) {
        if (a < b) {
            a += (b - a) * 0.5f;
        } else if (b < a) {
            b += (a - b) * 0.5f;
        }
    }
    RR_vec3Scale(&k->unkC4, &va, a / k->unkC4.z);
    RR_vec3Scale(&k->unkC4, &vb, b / k->unkC4.z);
    RR_vec3Scale(&bd->axis_z, &vc, k->params.unk1C);
    RR_vec3Add(&k->wheel[0].unk40, &va, &k->wheel[0].unk40);
    RR_vec3Add(&k->wheel[1].unk40, &vb, &k->wheel[1].unk40);
    RR_vec3Add(&k->unk53C, &vb, &k->unk53C);
    bd->pos.x = (k->wheel[0].unk40.x + k->unk53C.x) * 0.5f;
    bd->pos.y = (k->wheel[0].unk40.y + k->unk53C.y) * 0.5f;
    bd->pos.z = (k->wheel[0].unk40.z + k->unk53C.z) * 0.5f;
    RR_vec3Add(&bd->pos, &vc, &bd->pos);
    if (bd->axis_z.z != 0.0f) {
        k->unk55C = a / bd->axis_z.z;
        k->unk560 = b / bd->axis_z.z;
    } else {
        k->unk55C = 0.15f;
        k->unk560 = 0.15f;
    }
    if (0.0f < k->unk4C8 || (k->unk100 == 9 && k->body.euler.y < -k->params.unk6C)) {
        func_8003A5F8(k);
        return;
    }
    if (k->wheel[0].unk20 == 4 || k->wheel[1].unk20 == 4) {
        return;
    }
    bd->euler.z = RR_angleWrap(RR_atan2Fast(k->wheel[0].unk40.y - k->wheel[1].unk40.y,
                                            k->wheel[0].unk40.x - k->wheel[1].unk40.x));
    d = sqrtf((k->wheel[0].unk40.x - k->wheel[1].unk40.x) * (k->wheel[0].unk40.x - k->wheel[1].unk40.x) +
              (k->wheel[0].unk40.y - k->wheel[1].unk40.y) * (k->wheel[0].unk40.y - k->wheel[1].unk40.y));
    bd->euler.y = -RR_angleWrap(RR_atan2Fast(k->wheel[0].unk40.z - k->wheel[1].unk40.z, d));
    if (k->unk100 == 2) {
        if (!k->unk81A && k->wheel[1].unkB4 < k->params.unk88 && k->wheel[0].unkB4 < k->params.unk88 &&
            k->wheel[1].unkB0 == 0.0f && k->wheel[0].unkB0 == 0.0f) {
            func_8003A6E8(k, 1.0f);
        }
        if (k->unk100 == 2) {
            bd->euler.x = RR_clampF(bd->euler.x, -1.4660766f, 1.4660766f);
        }
    }
}

void func_8003ABF8(Bike *k) {
    Body *b = &k->body;

    if (1.4660766f < b->euler_next.x) {
        b->euler_next.x = 1.4660766f;
    } else if (b->euler_next.x < -1.4660766f) {
        b->euler_next.x = -1.4660766f;
    } else {
        return;
    }
    RR_eulerToQuat(&b->euler_next, &b->quat_next);
    RR_quatToAxes(&b->quat_next, &b->axis_x_next, &b->axis_y_next, &b->axis_z_next);
}

void func_8003AC7C(Body *b, Vec3f *v, Vec3f *n, u16 kind) {
    f32 lv = RR_vec3Length(v);
    f32 ln = RR_vec3Length(n);
    f32 ke = b->params.mass * 0.5f * b->speed * b->speed;
    f32 e = lv * 0.5f * ln * lv * ln / RR_bodyInertiaAbout(b, n, kind);

    if (ke < e) {
        RR_vec3Scale(v, v, sqrtf(ke / e));
    }
}

// The bike's main physics step: finds the ground (or the vehicle) under the two wheels, the body and
// the two ends of the frame, bounces whatever is too deep, picks the wheels' next states, then moves
// the bike out of the ground.
void RR_bikeUpdate(Bike *bk) {
    Body *b = &bk->body;
    SurfaceInfo *tbl = g_surface_props;
    f32 depth[5];           // how far each obj is into the ground
    Vec3f spray;
    Vec3f imp;
    Vec3f ang;
    Vec3f side;
    Vec3f spin;
    Vec3f front;            // the frame's front end
    Vec3f rear;             // and its rear end
    Vec3f front_arm;
    Vec3f rear_arm;
    Vec3f arm;
    Vec3f n;
    Vec3f vel;
    Vec3f pos;
    f32 hit = 0.0f;
    f32 max_hit = -1.0f;
    u16 was_off = bk->unk7FA;
    f32 h0;
    f32 h1;
    f32 a0;
    f32 c0;
    f32 a1;
    f32 c1;
    f32 a2;
    f32 c2;
    f32 a3;
    f32 c3;
    f32 a4;
    f32 c4;
    f32 d;
    f32 k;
    f32 max;
    s32 which;
    s32 i;

    for (i = 0; i < 5; i++) {
        bk->unk5AC[i] = bk->obj[i].surface;
    }
    bk->unk7FC = 0;
    RR_vec3Copy(&bk->wheel[0].unk40, &bk->wheel[0].unk34);
    RR_vec3Copy(&bk->wheel[1].unk40, &bk->wheel[1].unk34);
    RR_vec3Copy(&b->pos, &bk->wheel[0].unk40);
    a0 = bk->params.unk30 * 0.5f;
    c0 = bk->params.unk1C;
    bk->wheel[0].unk40.x += a0 * b->axis_x.x - c0 * b->axis_z.x;
    bk->wheel[0].unk40.y += a0 * b->axis_x.y - c0 * b->axis_z.y;
    bk->wheel[0].unk40.z += a0 * b->axis_x.z - c0 * b->axis_z.z;
    RR_vec3Copy(&b->pos, &bk->wheel[1].unk40);
    a1 = bk->params.unk30 * -0.5f - bk->unk548;
    c1 = bk->unk54C;
    bk->wheel[1].unk40.x += a1 * b->axis_x.x - c1 * b->axis_z.x;
    bk->wheel[1].unk40.y += a1 * b->axis_x.y - c1 * b->axis_z.y;
    bk->wheel[1].unk40.z += a1 * b->axis_x.z - c1 * b->axis_z.z;
    RR_vec3Copy(&b->pos, &bk->unk53C);
    a2 = bk->params.unk30 * -0.5f;
    c2 = bk->params.unk1C;
    bk->unk53C.x += a2 * b->axis_x.x - c2 * b->axis_z.x;
    bk->unk53C.y += a2 * b->axis_x.y - c2 * b->axis_z.y;
    bk->unk53C.z += a2 * b->axis_x.z - c2 * b->axis_z.z;
    a3 = bk->params.unk30 * 0.5f;
    c3 = bk->params.unk20;
    front_arm.x = a3 * b->axis_x.x + c3 * b->axis_z.x;
    front_arm.y = a3 * b->axis_x.y + c3 * b->axis_z.y;
    front_arm.z = a3 * b->axis_x.z + c3 * b->axis_z.z;
    a4 = bk->params.unk30 * -0.5f;
    c4 = bk->params.unk24;
    rear_arm.x = a4 * b->axis_x.x + c4 * b->axis_z.x;
    rear_arm.y = a4 * b->axis_x.y + c4 * b->axis_z.y;
    rear_arm.z = a4 * b->axis_x.z + c4 * b->axis_z.z;

    // The front wheel.
    bk->obj[0].x = bk->wheel[0].unk40.x * 4.0f;
    bk->obj[0].y = bk->wheel[0].unk40.y * 4.0f;
    bk->obj[0].z = (b->pos.z + b->params.unk8) * 4.0f;
    if (!bk->unk7FA && RR_objUpdateGround(&bk->obj[0])) {
        h0 = bk->obj[0].z * 0.25f;
        h0 -= RR_clampF(bk->unk858, 0.0f, 1.3f);
        RR_vec3Copy(&bk->obj[0].normal, &bk->wheel[0].unk98);
        depth[0] = h0 - (bk->wheel[0].unk40.z - bk->wheel[0].unk8);
        RR_objCopy(&bk->obj[0], &bk->obj[3]);
        RR_objCopy(&bk->obj[0], &bk->obj[2]);
    } else {
        bk->wheel[0].unk98.x = 0.0f;
        bk->wheel[0].unk98.y = 0.0f;
        bk->wheel[0].unk98.z = 1.0f;
        depth[0] = 0.0f;
        h0 = bk->wheel[0].unk40.z - bk->wheel[0].unk8;
        RR_objReset(&bk->obj[3]);
        RR_objReset(&bk->obj[2]);
    }
    if (bk->unk564[0] != NULL) {
        h0 = bk->unk564[0]->body.pos.z + bk->unk564[0]->unk30;
        bk->wheel[0].unk98.x = 0.0f;
        bk->wheel[0].unk98.y = 0.0f;
        bk->wheel[0].unk98.z = 1.0f;
        depth[0] = h0 - (bk->wheel[0].unk40.z - bk->wheel[0].unk8);
    } else if (bk->unk578[0]) {
        h0 = bk->unk584;
        bk->wheel[0].unk98.x = 0.0f;
        bk->wheel[0].unk98.y = 0.0f;
        bk->wheel[0].unk98.z = 1.0f;
        depth[0] = h0 - (bk->wheel[0].unk40.z - bk->wheel[0].unk8);
    }

    // The front end.
    bk->obj[3].normal.x = 0.0f;
    bk->obj[3].normal.y = 0.0f;
    bk->obj[3].normal.z = 1.0f;
    RR_vec3Add(&b->pos, &front_arm, &front);
    if (RR_vec3Dot(&bk->wheel[0].unk98, &front_arm) < bk->unk554 * 0.25f) {
        bk->obj[3].x = front.x * 4.0f;
        bk->obj[3].y = front.y * 4.0f;
        bk->obj[3].z = (b->pos.z + b->params.unk8) * 4.0f;
        if (!bk->unk7FA && RR_objUpdateGround(&bk->obj[3])) {
            depth[3] = bk->obj[3].z * 0.25f - (front.z - bk->params.unk28);
            depth[3] -= RR_clampF(bk->unk858, 0.0f, 1.3f);
            RR_objCopy(&bk->obj[3], &bk->obj[2]);
        } else {
            depth[3] = 0.0f;
            RR_objReset(&bk->obj[2]);
        }
        if (bk->unk564[3] != NULL) {
            depth[3] = bk->unk564[3]->body.pos.z;
            depth[3] -= front.z - bk->params.unk28;
        } else if (bk->unk578[3]) {
            depth[3] = bk->unk590;
            depth[3] -= front.z - bk->params.unk28;
        }
    } else {
        depth[3] = -10.0f;
        RR_objInit(&bk->obj[3]);
    }

    // The body.
    bk->obj[2].x = b->pos.x * 4.0f;
    bk->obj[2].y = b->pos.y * 4.0f;
    bk->obj[2].z = (b->pos.z + b->params.unk8) * 4.0f;
    if (RR_objUpdateGround(&bk->obj[2])) {
        depth[2] = bk->obj[2].z * 0.25f - (b->pos.z - b->params.unk4);
        depth[2] -= RR_clampF(bk->unk858, 0.0f, 1.3f);
        if (bk->unk7FA) {
            h0 = bk->obj[2].z * 0.25f;
            depth[0] = h0 - (bk->wheel[0].unk40.z - bk->wheel[0].unk8);
        }
        bk->unk7FA = 0;
        RR_objCopy(&bk->obj[2], &bk->obj[4]);
        RR_objCopy(&bk->obj[2], &bk->obj[1]);
    } else {
        bk->unk7FA = 1;
        h0 = 0.0f;
        bk->wheel[0].unk98.x = 0.0f;
        bk->wheel[0].unk98.y = 0.0f;
        bk->wheel[0].unk98.z = 1.0f;
        depth[0] = 0.0f - (bk->wheel[0].unk40.z - bk->wheel[0].unk8);
        depth[3] = 0.0f - (front.z - bk->params.unk28);
        depth[2] = 0.0f - (b->pos.z - b->params.unk4);
        RR_objReset(&bk->obj[4]);
        RR_objReset(&bk->obj[1]);
    }
    if (bk->unk564[2] != NULL) {
        depth[2] = bk->unk564[2]->body.pos.z + bk->unk564[2]->unk30;
        depth[2] -= b->pos.z - b->params.unk4;
    } else if (bk->unk578[2]) {
        depth[2] = bk->unk58C;
        depth[2] -= b->pos.z - b->params.unk4;
    }

    // The rear end.
    bk->obj[4].normal.x = 0.0f;
    bk->obj[4].normal.y = 0.0f;
    bk->obj[4].normal.z = 1.0f;
    RR_vec3Add(&b->pos, &rear_arm, &rear);
    if (RR_vec3Dot(&bk->unkC4, &rear_arm) < bk->unk558 * 0.25f) {
        bk->obj[4].x = rear.x * 4.0f;
        bk->obj[4].y = rear.y * 4.0f;
        bk->obj[4].z = (b->pos.z + b->params.unk8) * 4.0f;
        if (bk->unk7FA) {
            depth[4] = 0.0f - (rear.z - bk->params.unk2C);
        } else if (RR_objUpdateGround(&bk->obj[4])) {
            depth[4] = bk->obj[4].z * 0.25f - (rear.z - bk->params.unk2C);
            depth[4] -= RR_clampF(bk->unk858, 0.0f, 1.3f);
        } else {
            depth[4] = 0.0f;
        }
        RR_objCopy(&bk->obj[4], &bk->obj[1]);
        if (bk->unk564[4] != NULL) {
            depth[4] = bk->unk564[4]->body.pos.z + bk->unk564[4]->unk30;
            depth[4] -= rear.z - bk->params.unk2C;
        } else if (bk->unk578[4]) {
            depth[4] = bk->unk594;
            depth[4] -= rear.z - bk->params.unk2C;
        }
    } else {
        depth[4] = -10.0f;
        RR_objInit(&bk->obj[4]);
    }

    // The rear wheel.
    bk->obj[1].x = bk->wheel[1].unk40.x * 4.0f;
    bk->obj[1].y = bk->wheel[1].unk40.y * 4.0f;
    bk->obj[1].z = (b->pos.z + b->params.unk8) * 4.0f;
    if (bk->unk7FA) {
        h1 = 0.0f;
        depth[1] = 0.0f - (bk->wheel[1].unk40.z - bk->wheel[1].unk8);
        bk->unk550 = h1;
        bk->wheel[1].unk98.x = 0.0f;
        bk->wheel[1].unk98.y = 0.0f;
        bk->wheel[1].unk98.z = 1.0f;
        bk->obj[1].normal.x = 0.0f;
        bk->obj[1].normal.y = 0.0f;
        bk->obj[1].normal.z = 1.0f;
    } else if (RR_objUpdateGround(&bk->obj[1])) {
        h1 = bk->obj[1].z * 0.25f;
        h1 -= RR_clampF(bk->unk858, 0.0f, 1.3f);
        bk->unk550 = h1;
        RR_vec3Copy(&bk->obj[1].normal, &bk->wheel[1].unk98);
        depth[1] = h1 - (bk->wheel[1].unk40.z - bk->wheel[1].unk8);
    } else {
        h1 = bk->wheel[1].unk40.z - bk->wheel[1].unk8;
        bk->wheel[1].unk98.x = 0.0f;
        bk->wheel[1].unk98.y = 0.0f;
        bk->wheel[1].unk98.z = 1.0f;
        depth[1] = 0.0f;
        bk->unk550 = h1;
    }
    if (bk->unk564[1] != NULL) {
        h1 = bk->unk564[1]->body.pos.z + bk->unk564[1]->unk30;
        bk->wheel[1].unk98.x = 0.0f;
        bk->wheel[1].unk98.y = 0.0f;
        bk->wheel[1].unk98.z = 1.0f;
        depth[1] = h1 - (bk->wheel[1].unk40.z - bk->wheel[1].unk8);
    } else if (bk->unk578[1]) {
        h1 = bk->unk588;
        bk->wheel[1].unk98.x = 0.0f;
        bk->wheel[1].unk98.y = 0.0f;
        bk->wheel[1].unk98.z = 1.0f;
        depth[1] = h1 - (bk->wheel[1].unk40.z - bk->wheel[1].unk8);
    }

    for (i = 0; i < 5; i++) {
        if (10.0f < depth[i] && depth[2] < 8.0f) {
            depth[i] = 0.0f;
        }
        if (bk->unk818 && depth[i] < 0.0f) {
            depth[i] = 0.0f;
        }
    }
    d = sqrtf((bk->wheel[0].unk40.x - bk->wheel[1].unk40.x) * (bk->wheel[0].unk40.x - bk->wheel[1].unk40.x) +
              (bk->wheel[0].unk40.y - bk->wheel[1].unk40.y) * (bk->wheel[0].unk40.y - bk->wheel[1].unk40.y));
    bk->unk4AC = -RR_angleWrap(RR_atan2Fast(h0 - h1, d));

    // Just went off the ground's edge, or came back: move there and stop.
    if (bk->unk7FA != was_off) {
        depth[2] = (depth[0] + depth[1]) * 0.5f;
        b->pos.z += depth[2];
        bk->wheel[0].unk40.z += depth[2];
        bk->wheel[1].unk40.z += depth[2];
        if (bk->wheel[0].unk20 != 4 && bk->wheel[1].unk20 != 4) {
            if (bk->unk100 == 2 && bk->wheel[0].unkB0 == 0.0f && bk->wheel[1].unkB0 == 0.0f) {
                func_8003A578(bk);
            } else {
                func_8003A550(bk);
            }
        } else if (0.0f < bk->unk4C8 || (bk->unk100 == 9 && bk->body.euler.y < -bk->params.unk6C)) {
            func_8003A5F8(bk);
        }
        RR_eulerToQuat(&b->euler, &b->quat);
        RR_quatToAxes(&b->quat, &b->axis_x, &b->axis_y, &b->axis_z);
        return;
    }

    // The body hits the ground.
    if (0.05f < depth[2]) {
        RR_vec3Copy(&bk->obj[2].normal, &n);
        arm.x = bk->obj[2].x * 0.25f - b->pos.x;
        arm.y = bk->obj[2].y * 0.25f - b->pos.y;
        arm.z = bk->obj[2].z * 0.25f - b->pos.z;
        hit = RR_bodyContactImpulse(b, &n, &arm, tbl[bk->obj[2].surface].unk10 * 1.05f, 0);
        if (hit < 0.0f) {
            hit = 0.0f;
        }
        max_hit = (hit < max_hit) ? max_hit : hit;
    }
    if (0.15f < depth[2]) {
        RR_vec3Scale(&n, &imp, hit);
        RR_vec3AddMaxLength(&b->impulse, &imp, &b->impulse);
        RR_vec3Cross(&arm, &imp, &ang);
        RR_vec3Scale(&ang, &ang, 0.4f);
        RR_vec3AddMaxLength(&b->ang_impulse, &ang, &b->ang_impulse);
        RR_vec3Copy(&b->vel, &vel);
        RR_vec3Cross(&b->ang_vel, &arm, &spin);
        RR_vec3Add(&vel, &spin, &vel);
        RR_vec3Reject(&vel, &n, &vel);
        RR_vec3Normalize(&vel);
        k = 0.8f;
        RR_vec3Scale(&vel, &imp, -D_8009F260.unk30[b->params.unk24] * tbl[bk->obj[2].surface].unk0[1]);
        if (bk->obj[2].surface != bk->unk5AC[2] && RR_rand01() < k) {
            RR_vec3Cross(&arm, &vel, &side);
            if (b->speed < 10.0f) {
                k = b->speed * 0.1f * k;
            }
            RR_vec3Scale(&imp, &imp, k * 10.0f);
            func_8003AC7C(b, &imp, &side, 0);
        }
        RR_vec3AddMaxLength(&b->impulse, &imp, &b->impulse);
        RR_vec3Cross(&arm, &imp, &ang);
        RR_vec3Scale(&ang, &ang, 0.4f);
        RR_vec3AddMaxLength(&b->ang_impulse, &ang, &b->ang_impulse);
        if (func_800784B4(bk->inst)) {
            RR_vec3Copy(&b->pos, &pos);
            pos.z -= b->params.unk4;
            if (1.0f <= tbl[bk->obj[2].surface].unk10) {
                func_800789F4(&pos, &b->vel, &bk->obj[2].normal, bk->racer->unk26);
            } else {
                func_80078C5C(&pos, &b->vel, &bk->obj[2].normal, bk->obj[2].surface, bk->racer->unk26);
            }
        }
    }
    // The front end hits the ground.
    if (0.05f < depth[3]) {
        RR_vec3Copy(&bk->obj[3].normal, &n);
        arm.x = bk->obj[3].x * 0.25f - b->pos.x;
        arm.y = bk->obj[3].y * 0.25f - b->pos.y;
        arm.z = bk->obj[3].z * 0.25f - b->pos.z;
        hit = RR_bodyContactImpulse(b, &n, &arm, tbl[bk->obj[3].surface].unk10 * 1.05f, 0);
        max_hit = (hit < max_hit) ? max_hit : hit;
    }
    if (0.15f < depth[3]) {
        RR_vec3Scale(&n, &imp, hit);
        RR_vec3AddMaxLength(&b->impulse, &imp, &b->impulse);
        RR_vec3Cross(&arm, &imp, &ang);
        RR_vec3Scale(&ang, &ang, 0.4f);
        RR_vec3AddMaxLength(&b->ang_impulse, &ang, &b->ang_impulse);
        RR_vec3Copy(&b->vel, &vel);
        RR_vec3Cross(&b->ang_vel, &arm, &spin);
        RR_vec3Add(&vel, &spin, &vel);
        RR_vec3Reject(&vel, &n, &vel);
        RR_vec3Normalize(&vel);
        k = 0.8f;
        RR_vec3Scale(&vel, &imp, -D_8009F260.unk30[b->params.unk24] * tbl[bk->obj[3].surface].unk0[1]);
        if (bk->obj[3].surface != bk->unk5AC[3] && RR_rand01() < k) {
            RR_vec3Cross(&arm, &vel, &side);
            if (b->speed < 10.0f) {
                k = b->speed * 0.1f * k;
            }
            RR_vec3Scale(&imp, &imp, k * 10.0f);
            func_8003AC7C(b, &imp, &side, 0);
        }
        RR_vec3AddMaxLength(&b->impulse, &imp, &b->impulse);
        RR_vec3Cross(&arm, &imp, &ang);
        RR_vec3Scale(&ang, &ang, 0.4f);
        RR_vec3AddMaxLength(&b->ang_impulse, &ang, &b->ang_impulse);
        if (func_800784B4(bk->inst)) {
            RR_vec3Add(&arm, &b->pos, &pos);
            if (1.0f <= tbl[bk->obj[3].surface].unk10) {
                func_800789F4(&pos, &b->vel, &bk->obj[3].normal, bk->racer->unk26);
            } else {
                func_80078C5C(&pos, &b->vel, &bk->obj[3].normal, bk->obj[3].surface, bk->racer->unk26);
            }
        }
    }
    // The rear end hits the ground.
    if (0.05f < depth[4]) {
        RR_vec3Copy(&bk->obj[4].normal, &n);
        arm.x = bk->obj[4].x * 0.25f - b->pos.x;
        arm.y = bk->obj[4].y * 0.25f - b->pos.y;
        arm.z = bk->obj[4].z * 0.25f - b->pos.z;
        hit = RR_bodyContactImpulse(b, &n, &arm, tbl[bk->obj[4].surface].unk10 * 1.05f, 0);
        max_hit = (hit < max_hit) ? max_hit : hit;
    }
    if (0.15f < depth[4]) {
        RR_vec3Scale(&n, &imp, hit);
        RR_vec3AddMaxLength(&b->impulse, &imp, &b->impulse);
        RR_vec3Cross(&arm, &imp, &ang);
        RR_vec3Scale(&ang, &ang, 0.4f);
        RR_vec3AddMaxLength(&b->ang_impulse, &ang, &b->ang_impulse);
        RR_vec3Copy(&b->vel, &vel);
        RR_vec3Cross(&b->ang_vel, &arm, &spin);
        RR_vec3Add(&vel, &spin, &vel);
        RR_vec3Reject(&vel, &n, &vel);
        RR_vec3Normalize(&vel);
        k = 0.8f;
        RR_vec3Scale(&vel, &imp, -D_8009F260.unk30[b->params.unk24] * tbl[bk->obj[4].surface].unk0[1]);
        if (bk->obj[4].surface != bk->unk5AC[4] && RR_rand01() < k) {
            RR_vec3Cross(&arm, &vel, &side);
            if (b->speed < 10.0f) {
                k = b->speed * 0.1f * k;
            }
            RR_vec3Scale(&imp, &imp, k * 10.0f);
            func_8003AC7C(b, &imp, &side, 0);
        }
        RR_vec3AddMaxLength(&b->impulse, &imp, &b->impulse);
        RR_vec3Cross(&arm, &imp, &ang);
        RR_vec3Scale(&ang, &ang, 0.4f);
        RR_vec3AddMaxLength(&b->ang_impulse, &ang, &b->ang_impulse);
        if (func_800784B4(bk->inst)) {
            RR_vec3Add(&arm, &b->pos, &pos);
            if (1.0f <= tbl[bk->obj[4].surface].unk10) {
                func_800789F4(&pos, &b->vel, &bk->obj[4].normal, bk->racer->unk26);
            } else {
                func_80078C5C(&pos, &b->vel, &bk->obj[4].normal, bk->obj[4].surface, bk->racer->unk26);
            }
        }
    }

    // Which part is deepest?
    which = 0;
    max = depth[0];
    for (i = 1; i < 5; i++) {
        if (max < depth[i]) {
            which = i;
            max = depth[i];
        }
    }
    if (25.0f < max_hit) {
        func_80056824(bk, max_hit);
    }
    if (which != 0 && which != 1) {
        if (max < -0.3f) {
            bk->wheel[0].unk24 = 4;
            bk->wheel[1].unk24 = 4;
            bk->unk55C = -0.3f;
            bk->unk560 = -0.3f;
            bk->unk104 = 8;
            return;
        }
        if (which == 2 && (bk->wheel[0].unk20 == 2 || bk->wheel[1].unk20 == 2 || bk->unk564[0] != NULL ||
                           bk->unk564[1] != NULL || bk->unk578[0] || bk->unk578[1])) {
            b->ang_impulse.x -= b->axis_x.x * b->params.inertia.x * b->euler.x;
            b->ang_impulse.y -= b->axis_x.y * b->params.inertia.x * b->euler.x;
            b->ang_impulse.z -= b->axis_x.z * b->params.inertia.x * b->euler.x;
            RR_vec3Copy(&b->pos, &pos);
            pos.z -= b->params.unk4;
            if (func_800784B4(bk->inst) && (g_frame_count + bk->racer->unk0) % (D_800A4F24 + 1) == 0) {
                if (1.0f <= tbl[bk->obj[2].surface].unk10) {
                    func_80078588(&pos, &b->vel, &bk->obj[2].normal, bk->racer->unk26);
                } else {
                    func_8007880C(&pos, &b->vel, &bk->obj[2].normal, bk->obj[2].surface, bk->racer->unk26);
                }
            }
            func_80057A24(bk);
        } else {
            bk->unk7FC = 1;
            bk->wheel[0].unk24 = 4;
            bk->wheel[1].unk24 = 4;
            // Inferred: max isn't read again, so egcs drops this, but it separates the two uses of 4 below.
            if (bk->unk7F6) {
                max = 0.0f;
            }
            if (!bk->unk7F6) {
                func_80063B7C(bk->racer);
                func_8003F0E8(bk);
            }
            if (which == 2) {
                if (bk->unk7F6 == 1) {
                    bk->unk104 = 13;
                }
                RR_vec3Copy(&bk->obj[2].normal, &n);
                RR_vec3Scale(&n, &arm, -bk->body.params.unk4);
                if (func_800784B4(bk->inst) && (g_frame_count + bk->racer->unk0) % (D_800A4F24 + 1) == 0) {
                    // The offset, not the position: the original's mistake.
                    RR_vec3Add(&b->pos, &arm, &pos);
                    if (1.0f <= tbl[bk->obj[2].surface].unk10) {
                        func_80078588(&arm, &b->vel, &n, bk->racer->unk26);
                    } else {
                        func_8007880C(&arm, &b->vel, &n, bk->obj[2].surface, bk->racer->unk26);
                    }
                }
            } else if (which == 4) {
                if (bk->unk7F6 == 1) {
                    bk->unk104 = 15;
                }
                depth[2] = depth[4];
                RR_vec3Copy(&bk->obj[4].normal, &n);
                RR_vec3Copy(&rear_arm, &arm);
                if (func_800784B4(bk->inst) && (g_frame_count + bk->racer->unk0) % (D_800A4F24 + 1) == 0) {
                    RR_vec3Add(&rear_arm, &b->pos, &pos);
                    if (1.0f <= tbl[bk->obj[4].surface].unk10) {
                        func_80078588(&pos, &b->vel, &n, bk->racer->unk26);
                    } else {
                        func_8007880C(&pos, &b->vel, &n, bk->obj[4].surface, bk->racer->unk26);
                    }
                }
            } else if (which == 3) {
                if (bk->unk7F6 == 1) {
                    bk->unk104 = 14;
                }
                depth[2] = depth[3];
                RR_vec3Copy(&bk->obj[3].normal, &n);
                RR_vec3Copy(&front_arm, &arm);
                if (func_800784B4(bk->inst) && (g_frame_count + bk->racer->unk0) % (D_800A4F24 + 1) == 0) {
                    RR_vec3Add(&front_arm, &b->pos, &pos);
                    if (1.0f <= tbl[bk->obj[3].surface].unk10) {
                        func_80078588(&pos, &b->vel, &n, bk->racer->unk26);
                    } else {
                        func_8007880C(&pos, &b->vel, &n, bk->obj[3].surface, bk->racer->unk26);
                    }
                }
            }
        }
    } else {
        if (depth[0] < -0.3f) {
            bk->wheel[0].unk24 = 4;
            depth[0] = 0.0f;
        } else if (0.0f < depth[0] || which == 0) {
            if (bk->wheel[0].unk24 == 4) {
                if (bk->wheel[0].unk10 < fabsf(bk->unk4B0) || bk->wheel[0].unkC4) {
                    func_80039FE8(&bk->wheel[0]);
                } else {
                    bk->wheel[0].unk24 = 2;
                }
                if (bk->obj[0].surface == 13) {
                    RR_vec3Copy(&bk->wheel[0].unk40, &pos);
                    func_80078C5C(&pos, &b->vel, &bk->obj[0].normal, bk->obj[0].surface, bk->racer->unk26);
                }
            }
        } else if (0.0f < bk->unk4C8) {
            bk->wheel[0].unk24 = 4;
            depth[0] = 0.0f;
        }
        if (depth[1] < -0.3f) {
            bk->wheel[1].unk24 = 4;
            depth[1] = 0.0f;
        } else if (0.0f < depth[1] || which == 1) {
            if (bk->wheel[1].unk24 == 4) {
                if (bk->wheel[1].unk10 < fabsf(bk->unk4B0) || bk->wheel[1].unkC4) {
                    func_80039FE8(&bk->wheel[1]);
                } else {
                    bk->wheel[1].unk24 = 2;
                }
                if (bk->obj[1].surface == 13) {
                    RR_vec3Copy(&bk->wheel[1].unk40, &pos);
                    func_80078C5C(&pos, &b->vel, &bk->obj[1].normal, bk->obj[1].surface, bk->racer->unk26);
                }
            }
        }
    }

    if (0.15f < depth[0]) {
        RR_vec3Copy(&bk->wheel[0].unk58, &arm);
        RR_vec3Copy(&bk->wheel[0].unk98, &n);
        hit = RR_bodyContactImpulse(b, &n, &arm, tbl[bk->obj[0].surface].unk10 * 0.85f, 0);
        if (bk->wheel[0].unk20 == 4) {
            max_hit = RR_maxF(max_hit, hit);
        }
        RR_vec3Scale(&n, &imp, hit);
        RR_vec3AddMaxLength(&b->impulse, &imp, &b->impulse);
        RR_vec3Cross(&arm, &imp, &ang);
        RR_vec3Scale(&ang, &ang, 0.3f);
        RR_vec3AddMaxLength(&b->ang_impulse, &ang, &b->ang_impulse);
        RR_vec3Copy(&b->vel, &vel);
        RR_vec3Cross(&b->ang_vel, &arm, &spin);
        RR_vec3Add(&vel, &spin, &vel);
        k = fabsf(RR_vec3Dot(&bk->unkD0, &vel));
        if (0.0f < k) {
            k /= RR_vec3Length(&vel);
        }
        RR_vec3Reject(&vel, &n, &vel);
        RR_vec3Reject(&vel, &bk->unkB8, &vel);
        RR_vec3Normalize(&vel);
        RR_vec3Scale(&vel, &imp, -bk->wheel[0].unk18 * tbl[bk->obj[0].surface].unk0[1]);
        if (bk->obj[0].surface != bk->unk5AC[0] && RR_rand01() < k) {
            RR_vec3Cross(&arm, &vel, &side);
            if (b->speed < 10.0f) {
                k *= b->speed * 0.1f;
            }
            RR_vec3Scale(&imp, &imp, k * 10.0f);
            func_8003AC7C(b, &imp, &side, 0);
        }
        RR_vec3AddMaxLength(&b->impulse, &imp, &b->impulse);
        RR_vec3Cross(&arm, &imp, &ang);
        RR_vec3Scale(&ang, &ang, 0.3f);
        RR_vec3AddMaxLength(&b->ang_impulse, &ang, &b->ang_impulse);
        if (func_800784B4(bk->inst)) {
            RR_vec3Add(&b->pos, &arm, &pos);
            if (1.0f <= tbl[bk->obj[0].surface].unk10 && bk->wheel[0].unk20 == 4) {
                func_80078B34(&pos, &b->vel, &bk->obj[0].normal, bk->racer->unk26);
            }
        }
        if (b->params.mass * 10.0f < hit && bk->obj[0].surface == 13 && !bk->unk7F6) {
            func_80063B7C(bk->racer);
            func_8003F0E8(bk);
            bk->unk858 = 1.25f;
        }
    }
    if (0.15f < depth[1]) {
        RR_vec3Copy(&bk->wheel[1].unk58, &arm);
        RR_vec3Copy(&bk->wheel[1].unk98, &n);
        hit = RR_bodyContactImpulse(b, &n, &arm, tbl[bk->obj[1].surface].unk10 * 0.85f, 0);
        if (bk->wheel[1].unk20 == 4) {
            max_hit = RR_maxF(max_hit, hit);
        }
        RR_vec3Scale(&n, &imp, hit);
        RR_vec3AddMaxLength(&b->impulse, &imp, &b->impulse);
        RR_vec3Cross(&arm, &imp, &ang);
        RR_vec3Scale(&ang, &ang, 0.3f);
        RR_vec3AddMaxLength(&b->ang_impulse, &ang, &b->ang_impulse);
        RR_vec3Copy(&b->vel, &vel);
        RR_vec3Cross(&b->ang_vel, &arm, &spin);
        RR_vec3Add(&vel, &spin, &vel);
        k = fabsf(RR_vec3Dot(&bk->unkD0, &vel));
        if (0.0f < k) {
            k /= RR_vec3Length(&vel);
        }
        RR_vec3Reject(&vel, &n, &vel);
        RR_vec3Reject(&vel, &bk->unkB8, &vel);
        RR_vec3Normalize(&vel);
        RR_vec3Scale(&vel, &imp, -bk->wheel[1].unk18 * tbl[bk->obj[1].surface].unk0[1]);
        if (bk->obj[1].surface != bk->unk5AC[1] && RR_rand01() < k) {
            RR_vec3Cross(&arm, &vel, &side);
            if (b->speed < 10.0f) {
                k *= b->speed * 0.1f;
            }
            RR_vec3Scale(&imp, &imp, k * 10.0f);
            func_8003AC7C(b, &imp, &side, 0);
        }
        RR_vec3AddMaxLength(&b->impulse, &imp, &b->impulse);
        RR_vec3Cross(&arm, &imp, &ang);
        RR_vec3Scale(&ang, &ang, 0.3f);
        RR_vec3AddMaxLength(&b->ang_impulse, &ang, &b->ang_impulse);
        if (func_800784B4(bk->inst)) {
            RR_vec3Add(&b->pos, &arm, &pos);
            if (1.0f <= tbl[bk->obj[1].surface].unk10 && bk->wheel[1].unk20 == 4) {
                func_80078B34(&pos, &b->vel, &bk->obj[1].normal, bk->racer->unk26);
            }
        }
        if (b->params.mass * 10.0f < hit && bk->obj[1].surface == 13 && !bk->unk7F6) {
            func_80063B7C(bk->racer);
            func_8003F0E8(bk);
            bk->unk858 = 1.25f;
        }
    }
    if (150.0f < max_hit) {
        func_80056724(bk, max_hit);
    }
    func_8003A758(bk, depth[0], depth[1], depth[2]);
    RR_eulerToQuat(&b->euler, &b->quat);
    RR_quatToAxes(&b->quat, &b->axis_x, &b->axis_y, &b->axis_z);
    if (func_800784B4(bk->inst) && (g_frame_count + bk->racer->unk0) % (D_800A4F24 + 1) == 0) {
        if (bk->wheel[0].unk20 == 3) {
            if (RR_randI(100) < 7) {
                RR_vec3Scale(&bk->unkB8, &spray, bk->wheel[0].unk28 * -0.5f * bk->wheel[0].unk4);
                RR_vec3Add(&b->vel, &spray, &spray);
                func_800786A8(&bk->wheel[0].unk40, &spray, &bk->wheel[0].unk98, bk->obj[0].surface, bk->racer->unk26);
            }
        } else if (bk->wheel[0].unk20 == 2 && bk->obj[0].surface != 5 && RR_randI(100) < 4) {
            func_800786A8(&bk->wheel[0].unk40, &b->vel, &bk->wheel[0].unk98, bk->obj[0].surface, bk->racer->unk26);
        }
        if (bk->wheel[1].unk20 == 3) {
            if (RR_randI(100) < 7) {
                RR_vec3Scale(&bk->unkB8, &spray, bk->wheel[1].unk28 * -0.5f * bk->wheel[1].unk4);
                RR_vec3Add(&b->vel, &spray, &spray);
                func_800786A8(&bk->wheel[1].unk40, &spray, &bk->wheel[1].unk98, bk->obj[1].surface, bk->racer->unk26);
            }
        } else if (bk->wheel[1].unk20 == 2 && bk->obj[1].surface != 5 && RR_randI(100) < 4) {
            func_800786A8(&bk->wheel[1].unk40, &b->vel, &bk->wheel[1].unk98, bk->obj[1].surface, bk->racer->unk26);
        }
    }
}

void func_8003D4BC(BikeWheel *p) {
    if (p->unk20 != 4 && p->unk8C.z < 0.0f) {
        p->unk8C.x = p->unk8C.y = p->unk8C.z = 0.0f;
    }
}

// The wheel's grip: how far the sideways force is over the limit (p->unkB0) and the
// friction to use. *force gets the force, *limit the limit.
f32 func_8003D4F8(Bike *k, BikeWheel *p, f32 *force, f32 *limit) {
    SurfaceInfo *tbl = g_surface_props;
    f32 slide;
    f32 grip;
    f32 max;
    f32 f;
    f32 t;
    f32 ax;
    f32 az;
    f32 hi;
    f32 mu;
    s32 slip;

    slide = p->unk0 ? p->unk18 * tbl[k->obj[0].surface].unk0[1] : p->unk18 * tbl[k->obj[1].surface].unk0[1];
    grip = p->unk0 ? p->unk1C * tbl[k->obj[0].surface].unk0[0] : p->unk1C * tbl[k->obj[1].surface].unk0[0];
    max = grip * p->unk8C.z;
    if (max < k->body.params.mass) {
        max = k->body.params.mass;
    }
    *limit = max;
    f = sqrtf(p->unk8C.y * p->unk8C.y + p->unk8C.x * p->unk8C.x);
    *force = f;
    if (max < f) {
        ax = fabsf(p->unk8C.y);
        az = fabsf(p->unk8C.x);
        hi = max * 1.55f;
        // The same test as func_8003D710, but its result is never used.
        if (p->unkB4 > k->params.unk88 && (hi < ax || hi < az || hi * 1.5f - ax < az)) {
            slip = 1;
        }
        t = (f - max) / (max * 0.55f);
        p->unkB0 = t;
        if (p->unk0) {
            if (0.9f < t) {
                p->unkB0 = 0.9f;
            }
        } else {
            p->unkB0 = t + 0.01f;
            if (0.99f < p->unkB0) {
                p->unkB0 = 0.99f;
            }
        }
        p->unkB4 += p->unkB0 * g_frame_dt;
        if (k->params.unk88 < p->unkB4) {
            p->unkB4 = k->params.unk88;
        }
        mu = p->unkB0 * slide + (1.0f - p->unkB0) * grip;
    } else {
        p->unkB4 -= g_frame_dt;
        if (p->unkB4 < 0.0f) {
            p->unkB4 = 0.0f;
        }
        p->unkB0 = 0.0f;
        mu = grip;
    }
    return mu;
}

// A wheel that is gripping or rolling (states 1 and 2): rolling resistance, braking
// and the sideways grip limit.
void func_8003D710(Bike *k, BikeWheel *p) {
    SurfaceInfo *tbl = g_surface_props;
    Body *b = &k->body;
    Vec3f d;
    Vec3f t;
    f32 roll;
    f32 slide;
    f32 f;
    f32 max;
    f32 grip;
    f32 ax;
    f32 az;
    f32 hi;
    f32 x;
    f32 lim;
    f32 s;
    f32 ks;
    f32 km;

    roll = p->unk0 ? tbl[k->obj[0].surface].unk0[2] : tbl[k->obj[1].surface].unk0[2];
    slide = p->unk0 ? p->unk18 * tbl[k->obj[0].surface].unk0[1] : p->unk18 * tbl[k->obj[1].surface].unk0[1];
    grip = p->unk0 ? p->unk1C * tbl[k->obj[0].surface].unk0[0] : p->unk1C * tbl[k->obj[1].surface].unk0[0];
    RR_vec3Copy(&b->vel_next, &d);
    RR_vec3Normalize(&d);
    if (1.0f < b->speed && fabsf(k->unk504) < 0.017453292f) {
        if (p->unk10 < fabsf(k->unk4B0)) {
            func_80039FE8(p);
            b->force.x -= p->unkB8 * k->unk4B0 * k->unkD0.x;
            b->force.y -= p->unkB8 * k->unk4B0 * k->unkD0.y;
            b->force.z -= p->unkB8 * k->unk4B0 * k->unkD0.z;
        } else {
            if (0.0f < p->unkB0) {
                b->force.x -= d.x * 0.05f * p->unkB0 * p->unk8C.z * slide;
                b->force.y -= d.y * 0.05f * p->unkB0 * p->unk8C.z * slide;
                b->force.z -= d.z * 0.05f * p->unkB0 * p->unk8C.z * slide;
            } else {
                b->force.x -= p->unkBC * k->unk4B0 * k->unkD0.x;
                b->force.y -= p->unkBC * k->unk4B0 * k->unkD0.y;
                b->force.z -= p->unkBC * k->unk4B0 * k->unkD0.z;
            }
            b->force.x -= roll * d.x * p->unk8C.z;
            b->force.y -= roll * d.y * p->unk8C.z;
            b->force.z -= roll * d.z * p->unk8C.z;
        }
    }
    if (k->unk100 == 2 || k->unk100 == 9) {
        return;
    }
    max = grip * p->unk8C.z;
    if (max < b->params.mass) {
        max = b->params.mass;
    }
    f = sqrtf(p->unk8C.y * p->unk8C.y + p->unk8C.x * p->unk8C.x);
    if (max < f) {
        ax = fabsf(p->unk8C.y);
        az = fabsf(p->unk8C.x);
        hi = max * 1.55f;
        if (p->unkB4 > k->params.unk88 && (hi < ax || hi < az || hi * 1.5f - ax < az)) {
            func_80039FE8(p);
        } else if (0.0f < max) {
            lim = max * 0.55f;
            x = (f - max) / lim;
            p->unkB0 = x;
            lim = 0.99f;
            if (p->unk0) {
                lim = 0.9f;
            }
            if (lim < x) {
                p->unkB0 = lim;
            }
            p->unkB4 += p->unkB0 * g_frame_dt;
            if (k->params.unk88 < p->unkB4) {
                p->unkB4 = k->params.unk88;
            }
        }
        s = slide * p->unk8C.z;
        s += (1.0f - p->unkB0) * (max - s);
        ks = s / f;
        km = max / f;
        if (ks < km) {
            RR_vec3Scale(&k->unkD0, &t, RR_signI(p->unk8C.y) * (km - ks));
            RR_vec3Add(&k->unkE8, &t, &k->unkE8);
        }
        p->unk8C.y *= ks;
        p->unk8C.x *= ks;
        p->unk8C.z *= ks;
        return;
    }
    p->unkB4 -= g_frame_dt;
    if (p->unkB4 < 0.0f) {
        p->unkB4 = 0.0f;
    }
    p->unkB0 = 0.0f;
}

// A wheel that is sliding (state 3): back to gripping (2) or rolling (1) when it slows.
void func_8003DC4C(Bike *bk, BikeWheel *p) {
    Body *b = &bk->body;
    f32 v;
    f32 k;
    f32 ratio;
    f32 lean;
    f32 t;

    v = RR_vec3Dot(&bk->body.vel, &bk->unkB8);
    k = p->unk4 * bk->unk98;
    ratio = v / k;
    if (v <= -0.375f) {
        return;
    }
    if (fabsf(p->unk28 - ratio) * k < 1.0f) {
        lean = b->euler.x;
        if (fabsf(lean) < bk->unk4A8 + bk->unk4A4) {
            if (1.0f < fabsf(ratio) * k) {
                t = -func_8009C760(lean) * D_8009F260.unk0[0] * bk->unk9C / v;
                if (fabsf(bk->unk4B0) < p->unk10 && fabsf(b->ang_vel.z - t) < bk->params.unk30 * 0.7f &&
                    p->unkC4 == 0) {
                    p->unk24 = 2;
                    p->unk28 = ratio;
                    p->unkB0 = 0.0f;
                    return;
                }
            } else if (p->unk88 < 2.0f && b->speed_next < 1.0f) {
                if (p->unkC4 && 3.0f < p->unkC0) {
                    p->unkC4 = 0;
                    p->unkC0 = 0.0f;
                }
                if (0.0f < bk->unk4F4) {
                    p->unk24 = 1;
                    p->unk28 = 0.0f;
                    p->unkB0 = 0.0f;
                }
                return;
            }
        }
    }
    p->unkB0 = 1.0f;
}

f32 func_8003DE40(Bike *k) {
    return k->params.unk40 * k->params.unk4C[k->unk48C] * func_80037B24(k) / k->wheel[1].unk4;
}

void func_8003DE8C(Bike *k) {
    RR_bodyClearForces(&k->body);
    RR_vec3Zero(&k->wheel[0].unk8C);
    RR_vec3Zero(&k->wheel[1].unk8C);
}

// The body's moment of inertia about axis n (kind != 0: the next step's axes).
f32 RR_bodyInertiaAbout(Body *b, Vec3f *n, u16 kind) {
    Vec3f d;

    RR_vec3Copy(n, &d);
    if (RR_vec3Normalize(&d) < 0.0001f) {
        return b->params.inertia.z;
    }
    if (kind != 0) {
        return b->params.inertia.x * fabsf(RR_vec3Dot(&b->axis_x_next, &d))
             + b->params.inertia.y * fabsf(RR_vec3Dot(&b->axis_y_next, &d))
             + b->params.inertia.z * fabsf(RR_vec3Dot(&b->axis_z_next, &d));
    } else {
        return b->params.inertia.x * fabsf(RR_vec3Dot(&b->axis_x, &d))
             + b->params.inertia.y * fabsf(RR_vec3Dot(&b->axis_y, &d))
             + b->params.inertia.z * fabsf(RR_vec3Dot(&b->axis_z, &d));
    }
}

// The impulse along n at offset r from the centre that stops the contact point (never negative).
f32 RR_bodyContactImpulse(Body *b, Vec3f *n, Vec3f *r, f32 k, u16 kind) {
    Vec3f c;
    Vec3f *w;
    f32 inertia;
    f32 j;
    f32 v;

    RR_vec3Cross(r, n, &c);
    inertia = RR_bodyInertiaAbout(b, &c, kind);
    if (kind) {
        v = RR_vec3Dot(&b->vel_next, n);
        w = &b->ang_vel_next;
    } else {
        v = RR_vec3Dot(&b->vel, n);
        w = &b->ang_vel;
    }
    j = -v;
    j -= RR_vec3Dot(w, &c);
    j *= k;
    j /= 1.0f / b->params.mass + RR_vec3Dot(&c, &c) / inertia;
    if (j < 0.0f) {
        j = 0.0f;
    }
    return j;
}

// Finds the ground under the bike's two wheels and three body spheres (obj[]) and how
// far each is into it (unk598; < 0: above it). A vehicle's top (unk564) or a wall's top
// (unk578, unk584 - unk594) replaces the ground. The grid works in quarter units. unk858, up to 1.3,
// lowers the ground.
void func_8003E0A4(Bike *k) {
    Body *b = &k->body;
    u16 reset = 0;
    u16 ok = k->unk7FA == 0;
    f32 h0;
    f32 h1;
    s32 i;

    if (k->wheel[0].unk20 == 4 || k->wheel[1].unk20 == 4) {
        reset = 1;
    }

    k->obj[0].x = k->wheel[0].unk4C.x * 4.0f;
    k->obj[0].y = k->wheel[0].unk4C.y * 4.0f;
    k->obj[0].z = (b->pos_next.z + b->params.unk8) * 4.0f;
    if (ok && RR_objUpdateGroundReset(&k->obj[0], reset)) {
        h0 = k->obj[0].z * 0.25f;
        h0 -= RR_clampF(k->unk858, 0.0f, 1.3f);
        k->unk598[0] = h0 - (k->wheel[0].unk4C.z - k->wheel[0].unk8);
        RR_vec3Copy(&k->obj[0].normal, &k->wheel[0].unk98);
        RR_objCopy(&k->obj[0], &k->obj[3]);
        RR_objCopy(&k->obj[0], &k->obj[2]);
    } else {
        ok = 0;
        h0 = 0.0f;
        k->wheel[0].unk98.x = 0.0f;
        k->wheel[0].unk98.y = 0.0f;
        k->wheel[0].unk98.z = 1.0f;
        k->unk598[0] = h0 - (k->wheel[0].unk4C.z - k->wheel[0].unk8);
        RR_objReset(&k->obj[3]);
        RR_objReset(&k->obj[2]);
    }
    if (k->unk564[0] != NULL) {
        h0 = k->unk564[0]->body.pos_next.z + k->unk564[0]->unk30;
        k->wheel[0].unk98.x = 0.0f;
        k->wheel[0].unk98.y = 0.0f;
        k->wheel[0].unk98.z = 1.0f;
        k->unk598[0] = h0 - (k->wheel[0].unk4C.z - k->wheel[0].unk8);
    } else if (k->unk578[0]) {
        h0 = k->unk584;
        k->wheel[0].unk98.x = 0.0f;
        k->wheel[0].unk98.y = 0.0f;
        k->wheel[0].unk98.z = 1.0f;
        k->unk598[0] = h0 - (k->wheel[0].unk4C.z - k->wheel[0].unk8);
    }

    if (RR_vec3Dot(&k->wheel[0].unk98, &k->unk50C) < k->unk554 * 0.25f) {
        k->obj[3].x = k->unk524.x * 4.0f;
        k->obj[3].y = k->unk524.y * 4.0f;
        k->obj[3].z = (b->pos_next.z + b->params.unk8) * 4.0f;
        if (ok && RR_objUpdateGroundReset(&k->obj[3], reset)) {
            k->unk598[3] = k->obj[3].z * 0.25f - (k->unk524.z - k->params.unk28);
            k->unk598[3] -= RR_clampF(k->unk858, 0.0f, 1.3f);
            RR_objCopy(&k->obj[3], &k->obj[2]);
        } else {
            ok = 0;
            k->unk598[3] = 0.0f - (k->unk524.z - k->params.unk28);
            RR_vec3Copy(&D_8009F5CC, &k->obj[3].normal);
        }
    } else {
        k->unk598[3] = -10.0f;
        RR_vec3Copy(&D_8009F5CC, &k->obj[3].normal);
        RR_objInit(&k->obj[3]);
    }
    if (k->unk564[3] != NULL) {
        k->unk598[3] = k->unk564[3]->body.pos_next.z + k->unk564[3]->unk30;
        k->unk598[3] -= k->unk524.z - k->params.unk28;
    } else if (k->unk578[3]) {
        k->unk598[3] = k->unk590;
        k->unk598[3] -= k->unk524.z - k->params.unk28;
    }

    k->obj[2].x = b->pos_next.x * 4.0f;
    k->obj[2].y = b->pos_next.y * 4.0f;
    k->obj[2].z = (b->pos_next.z + b->params.unk8) * 4.0f;
    if (ok && RR_objUpdateGroundReset(&k->obj[2], reset)) {
        h1 = k->obj[2].z * 0.25f;
        h1 -= RR_clampF(k->unk858, 0.0f, 1.3f);
        k->unk598[2] = h1 - (b->pos_next.z - b->params.unk4);
        RR_vec3Copy(&k->obj[2].normal, &k->unkC4);
        RR_objCopy(&k->obj[2], &k->obj[4]);
        RR_objCopy(&k->obj[2], &k->obj[1]);
    } else {
        ok = 0;
        h1 = 0.0f;
        k->unk598[2] = h1 - (b->pos_next.z - b->params.unk4);
        k->unkC4.x = 0.0f;
        k->unkC4.y = 0.0f;
        k->unkC4.z = 1.0f;
        h0 = 0.0f;
        k->wheel[0].unk98.x = 0.0f;
        k->wheel[0].unk98.y = 0.0f;
        k->wheel[0].unk98.z = 1.0f;
        k->unk598[0] = h0 - (k->wheel[0].unk4C.z - k->wheel[0].unk8);
        RR_objReset(&k->obj[4]);
        RR_objReset(&k->obj[1]);
    }
    if (k->unk564[2] != NULL) {
        h1 = k->unk564[2]->body.pos_next.z + k->unk564[2]->unk30;
        k->unkC4.x = 0.0f;
        k->unkC4.y = 0.0f;
        k->unkC4.z = 1.0f;
        k->unk598[2] = h1 - (b->pos_next.z - b->params.unk4);
    } else if (k->unk578[2]) {
        h1 = k->unk58C;
        k->unkC4.x = 0.0f;
        k->unkC4.y = 0.0f;
        k->unkC4.z = 1.0f;
        k->unk598[2] = h1 - (b->pos_next.z - b->params.unk4);
    }

    k->obj[4].x = k->unk530.x * 4.0f;
    k->obj[4].y = k->unk530.y * 4.0f;
    k->obj[4].z = (b->pos_next.z + b->params.unk8) * 4.0f;
    if (RR_vec3Dot(&k->wheel[0].unk98, &k->unk50C) < k->unk554 * 0.25f) {
        if (ok && RR_objUpdateGroundReset(&k->obj[4], reset)) {
            k->unk598[4] = k->obj[4].z * 0.25f - (k->unk530.z - k->params.unk2C);
            k->unk598[4] -= RR_clampF(k->unk858, 0.0f, 1.3f);
            RR_objCopy(&k->obj[4], &k->obj[1]);
        } else {
            ok = 0;
            k->unk598[4] = 0.0f - (k->unk530.z - k->params.unk2C);
            RR_vec3Copy(&D_8009F5CC, &k->obj[4].normal);
        }
    } else {
        k->unk598[4] = -10.0f;
        RR_vec3Copy(&D_8009F5CC, &k->obj[4].normal);
        RR_objInit(&k->obj[4]);
    }
    if (k->unk564[4] != NULL) {
        k->unk598[4] = k->unk564[4]->body.pos_next.z + k->unk564[4]->unk30;
        k->unk598[4] -= k->unk530.z - k->params.unk2C;
    } else if (k->unk578[4]) {
        k->unk598[4] = k->unk594;
        k->unk598[4] -= k->unk530.z - k->params.unk2C;
    }

    k->obj[1].x = k->wheel[1].unk4C.x * 4.0f;
    k->obj[1].y = k->wheel[1].unk4C.y * 4.0f;
    k->obj[1].z = (b->pos_next.z + b->params.unk8) * 4.0f;
    if (ok && RR_objUpdateGroundReset(&k->obj[1], reset)) {
        h0 = k->obj[1].z * 0.25f;
        h0 -= RR_clampF(k->unk858, 0.0f, 1.3f);
        k->unk598[1] = h0 - (k->wheel[1].unk4C.z - k->wheel[1].unk8);
        RR_vec3Copy(&k->obj[1].normal, &k->wheel[1].unk98);
    } else {
        h0 = 0.0f;
        k->wheel[1].unk98.x = 0.0f;
        k->wheel[1].unk98.y = 0.0f;
        k->wheel[1].unk98.z = 1.0f;
        k->wheel[0].unk98.x = 0.0f;
        k->wheel[0].unk98.y = 0.0f;
        k->wheel[0].unk98.z = 1.0f;
        k->unk598[1] = h0 - (k->wheel[1].unk4C.z - k->wheel[1].unk8);
        k->unk598[0] = h0 - (k->wheel[0].unk4C.z - k->wheel[0].unk8);
    }
    if (k->unk564[1] != NULL) {
        h0 = k->unk564[1]->body.pos_next.z + k->unk564[1]->unk30;
        k->wheel[1].unk98.x = 0.0f;
        k->wheel[1].unk98.y = 0.0f;
        k->wheel[1].unk98.z = 1.0f;
        k->unk598[1] = h0 - (k->wheel[1].unk4C.z - k->wheel[1].unk8);
    } else if (k->unk578[1]) {
        h0 = k->unk588;
        k->wheel[1].unk98.x = 0.0f;
        k->wheel[1].unk98.y = 0.0f;
        k->wheel[1].unk98.z = 1.0f;
        k->unk598[1] = h0 - (k->wheel[1].unk4C.z - k->wheel[1].unk8);
    }

    for (i = 0; i < 5; i++) {
        if (10.0f < k->unk598[i]) {
            k->unk598[i] = 0.0f;
            k->obj[i].unk18 = 0;
            k->obj[i].tri[0] = NULL;
            k->obj[i].prev_tri[0] = NULL;
        }
        if (k->unk818 && k->unk598[i] < 0.0f) {
            k->unk598[i] = 0.0f;
        }
    }
}
// Resets wheel p (front != 0: the front wheel).
void RR_bikeWheelReset(BikeWheel *p, u16 front) {
    p->unk20 = 2;
    p->unk24 = 2;
    p->unk0 = front;
    if (front) {
        p->unk4 = 0.28f;
        p->unk8 = 0.1f;
        p->unkC = 0.784f;
    } else {
        p->unk4 = 0.31f;
        p->unk8 = 0.1f;
        p->unkC = 1.1532f;
    }
    p->unk28 = 0.0f;
    p->unk2C = 0.0f;
    p->unk30 = 0.0f;
    RR_vec3Zero(&p->unk40);
    RR_vec3Zero(&p->unk4C);
    RR_vec3Zero(&p->unk58);
    RR_vec3Zero(&p->unk64);
    RR_vec3Zero(&p->unk70);
    RR_vec3Zero(&p->unk7C);
    p->unk88 = 0.0f;
    RR_vec3Zero(&p->unk8C);
    p->unk98.x = 0.0f;
    p->unk98.y = 0.0f;
    p->unk98.z = 1.0f;
    p->unk10 = __sinf((D_8009F580[D_800A6418] + 45.0f) * 0.017453292f);
    p->unk14 = D_8009F5A0[D_800A6418];
    p->unk18 = D_8009F260.unk30[p->unk14];
    p->unk1C = (&D_8009F260.unk0[4])[p->unk14];
    p->unkB0 = 0.0f;
    p->unkB4 = 0.0f;
    p->unkB8 = 1200.0f;
    p->unkBC = 2400.0f;
    p->unkC0 = 0.0f;
    p->unkC4 = 0;
}

void RR_bodyLoadParams(Body *b, s32 kind) {
    b->params = D_800A1404[kind];
    b->params.inertia.x *= 1.4f;
    b->params.inertia.y *= 1.4f;
    b->params.inertia.z *= 1.26f;
    b->params.inv_inertia.x = 1.0f / b->params.inertia.x;
    b->params.inv_inertia.y = 1.0f / b->params.inertia.y;
    b->params.inv_inertia.z = 1.0f / b->params.inertia.z;
}

void func_8003EB54(Body *b, s32 kind) {
    RR_bodyLoadParams(b, kind);
    RR_vec3Zero(&b->accel);
    RR_vec3Zero(&b->ang_vel_next);
    RR_vec3Zero(&b->euler);
    RR_vec3Zero(&b->euler_next);
    RR_vec3Zero(&b->ang_vel);
    RR_vec3Zero(&b->ang_mom);
    RR_bodyClearForces(b);
    RR_bodyClearImpulses(b);
    b->unk188 = 0;
    b->flags = 0;
}

// Resets bike k: its kind's parameters, the frame, the body, the wheels and the state.
void func_8003EBC0(Bike *k) {
    k->params = D_800A0800[k->unk0];
    k->params.unk8 *= 1.8f;
    k->params.unkC *= 1.8f;
    k->params.unk10 *= 1.8f;
    k->params.unk14 *= 1.8f;
    k->params.unk68 *= 1.8f;
    k->params.unk70 *= 1.8f;
    k->unk98 = 1.0f;
    k->unk9C = 1.0f;
    k->unkB8.x = 1.0f;
    k->unkB8.y = 0.0f;
    k->unkB8.z = 0.0f;
    k->unkC4.x = 0.0f;
    k->unkC4.y = 0.0f;
    k->unkC4.z = 1.0f;
    k->unkD0.x = 0.0f;
    k->unkD0.y = 1.0f;
    k->unkD0.z = 0.0f;
    k->unkDC.x = 0.0f;
    k->unkDC.y = 1.0f;
    k->unkDC.z = 0.0f;
    RR_vec3Zero(&k->unkE8);
    RR_vec3Zero(&k->unkF4);
    k->unk100 = 2;
    k->unk104 = 2;
    func_8003EB54(&k->body, k->unk0);
    switch (D_800D8520.mode) {
    case 5:
    case 6:
    case 7:
        k->unk4F8 = k->unk4FC;
        break;
    }
    RR_bikeWheelReset(&k->wheel[0], 1);
    RR_bikeWheelReset(&k->wheel[1], 0);
    k->unkA4 = k->wheel[0].unk1C < k->wheel[1].unk1C ? k->wheel[0].unk1C : k->wheel[1].unk1C;
    k->unk48C = 1;
    k->unk490 = 0.0f;
    k->unk494 = 0.0f;
    k->unk49C = k->unk498 = 0.0f;
    k->unk4A0 = 0.0f;
    k->unk4A4 = 0.0f;
    k->unk4A8 = 0.0f;
    k->unk4AC = 0.0f;
    k->unk4B0 = 0.0f;
    k->unk4B4 = 1.0f;
    k->unk4B8 = 0.0f;
    k->unk4BC = 0.0f;
    k->unk4C0 = 1.0f;
    k->unk4C4 = 0;
    k->unk4C8 = 0.0f;
    k->unk4CC = 0.0f;
    k->unk4D0 = 0.0f;
    k->unk4D4 = 0.0f;
    k->unk4D8 = 0.0f;
    k->unk4DC = 0.0f;
    k->unk4E0 = 0;
    k->unk4E4 = 1.0f;
    RR_vec3Zero(&k->unk4E8);
    k->unk4F4 = 0.0f;
    k->unk500 = 0.0f;
    k->unk504 = 0.0f;
    k->unk508 = 1.0f;
    RR_vec3Zero(&k->unk50C);
    RR_vec3Zero(&k->unk518);
    RR_vec3Zero(&k->unk524);
    RR_vec3Zero(&k->unk530);
    RR_vec3Zero(&k->unk53C);
    k->unk550 = 0.0f;
    k->unk548 = 0.0f;
    k->unk54C = k->params.unk1C;
    k->unk554 = sqrtf(k->params.unk30 * 0.25f * k->params.unk30 + k->params.unk20 * k->params.unk20);
    k->unk558 = sqrtf(k->params.unk30 * 0.25f * k->params.unk30 + k->params.unk24 * k->params.unk24);
    k->unk55C = 0.0f;
    k->unk560 = 0.0f;
    k->unk564[0] = NULL;
    k->unk564[1] = NULL;
    k->unk564[2] = NULL;
    k->unk564[3] = NULL;
    k->unk564[4] = NULL;
    k->unk578[0] = 0;
    k->unk578[1] = 0;
    k->unk578[2] = 0;
    k->unk578[3] = 0;
    k->unk578[4] = 0;
    k->unk598[0] = 0.0f;
    k->unk598[1] = 0.0f;
    k->unk598[2] = 0.0f;
    k->unk598[3] = 0.0f;
    k->unk598[4] = 0.0f;
    k->unk5AC[0] = 0.0f;
    k->unk5AC[1] = 0.0f;
    k->unk5AC[2] = 0.0f;
    k->unk5AC[3] = 0.0f;
    k->unk5AC[4] = 0.0f;
    RR_objInit(&k->obj[0]);
    RR_objInit(&k->obj[1]);
    RR_objInit(&k->obj[2]);
    RR_objInit(&k->obj[3]);
    RR_objInit(&k->obj[4]);
    RR_vec3Zero(&k->unk7DC);
    k->unk7E8 = 0.0f;
    k->unk7F0 = 1.0f;
    k->unk7F6 = 0;
    k->unk7F8 = 0;
    k->unk7FA = 0;
    k->unk7FC = 0;
    k->rider = NULL;
    k->unk804 = 0.0f;
    k->unk818 = 0;
    k->unk81A = 0;
    k->unk81C = 0;
    k->unk858 = 0.0f;
    k->unk85C = 0.0f;
    func_80063654(&k->unkA8);
}

// Sets up bike k for racer slot idx (kind: bit 0 adds 20 to unk4FC, bits 0-1 pick unkA0).
void RR_bikeInit(Bike *k, s32 idx, s32 kind) {
    s32 i;

    k->unk0 = kind;
    k->racer = &D_800D8570[idx];
    func_8003EBC0(k);
    k->unk7F4 = 1;
    k->unk4FC = D_8009F500[D_800A6418];
    if (kind & 1) {
        k->unk4FC = k->unk4FC + 20.0f;
    }
    k->params.unk88 *= D_8009F560[D_800A6418];
    if (D_800D8520.mode == 8 && k->racer->info->unk4A) {
        k->unk4F8 = k->unk4FC = 1.0f;
    } else {
        k->unk4F8 = k->unk4FC;
    }
    k->unk7EC = 0;
    k->link[0].type = 1;
    k->link[0].owner = k;
    k->link[0].next = 0;
    k->link[1].type = 1;
    k->link[1].owner = k;
    k->link[1].next = 0;
    for (i = 0; i < 15; i++) {
        k->unk838[i] = 0;
    }
    i = kind & 3;
    if (i == 0) {
        k->unkA0 = 0.9f;
    } else if (i == 3) {
        k->unkA0 = 1.1f;
    } else {
        k->unkA0 = 1.0f;
    }
}

void func_8003F0E8(Bike *k) {
    k->unk7F6 = 1;
    func_8003A000(k);
    if (k->unk7F8) {
        k->rider->unk57E = 1;
    }
}

s16 RR_angleQuadrant(f32 a) {
    return (a + 3.1415927f) / 1.5707964f;
}

// The bike's lean limits: the middle (unk4A8) and half width (unk4A4) of the range the ground
// friction (unkA4) allows around the ground's tilt, then the half width by speed.
void func_8003F158(Bike *k) {
    Body *b = &k->body;
    f32 hi;
    f32 lo;
    f32 t;

    if (k->body.speed < 1.0f) {
        k->unk4A4 = 0;
        k->unk4A8 = k->unk4B8;
    } else {
        hi = (k->unkA4 * k->unk4C0 + k->unk4BC) / (k->unk4C0 - k->unkA4 * k->unk4BC);
        if (k->unk4C0 * hi - k->unk4BC < 0.0f) {
            hi = RR_signI(k->unk4BC) * 1.4660766f;
        }
        lo = k->unk4BC - k->unkA4 * k->unk4C0;
        lo /= k->unk4C0 + k->unkA4 * k->unk4BC;
        if (k->unk4C0 * lo - k->unk4BC > 0.0f) {
            lo = RR_signI(k->unk4BC) * 1.4660766f;
        }
        if (hi < lo) {
            RR_swapF(&hi, &lo);
        }
        hi = func_8009C830(hi);
        lo = func_8009C830(lo);
        hi = RR_clampF(hi, 0.0f, 1.4660766f);
        lo = RR_clampF(lo, -1.4660766f, 0.0f);
        k->unk4A8 = RR_angleWrap(lo + hi) * 0.5f;
        k->unk4A4 = RR_angleDiff(hi, lo) * 0.5f;
    }
    t = RR_angleWrap(RR_atan2Fast(b->speed * b->speed * 0.125f, D_8009F260.unk0[0] * k->unk9C));
    k->unk4A4 = RR_minF(k->unk4A4, t);
    k->unk4A4 += 0.034906585f;
    k->unk4A4 = RR_maxF(k->unk4A4, 0.4537856f);
    k->unk4A4 = RR_minF(k->unk4A4, 1.4922565f);
    k->unk500 = 0.5235988f - k->unk4A4;
    if (k->unk500 < 0.0f) {
        k->unk500 = 0.0f;
    }
}

void func_8003F3B0(Bike *bk) {
    Body *b = &bk->body;
    Vec3f imp;
    Vec3f ang;
    f32 v;
    f32 c;
    f32 k;
    f32 t;

    if (bk->unk100 == 2) {
        v = RR_vec3Dot(&b->impulse, &bk->unkD0);
        c = RR_vec3Dot(&b->axis_z, &bk->unkD0);
        t = c * c;
        t = 1.0f - t;
        t = bk->body.params.mass * bk->params.unk1C * bk->params.unk1C * t * b->params.inv_inertia.x + 1.0f;
        k = -v * 0.5f / t;
        RR_vec3Scale(&bk->unkD0, &imp, k);
        RR_vec3AddMaxLength(&b->impulse, &imp, &b->impulse);
        RR_vec3Cross(&imp, &b->axis_z, &ang);
        RR_vec3Scale(&ang, &ang, bk->params.unk1C);
        RR_vec3AddMaxLength(&b->ang_impulse, &ang, &b->ang_impulse);
    }
    RR_vec3Zero(&bk->unkF4);
}

// Moves the bike one physics step: impulses into the body, the angular step for its state
// (unk100), RR_bikeUpdate, damping and the predicted step, then the timers. unk4E8 adds up the
// turn about each axis while unk4DC runs; when that ends, a big turn counts as an event (degrees).
void func_8003F4D4(Bike *k) {
    Body *b = &k->body;

    func_8003F3B0(k);
    if (k->unk100 == 1) {
        if (RR_vec3Length(&k->body.impulse) < k->body.params.mass * 0.75f) {
            RR_vec3Zero(&k->body.impulse);
        }
        if (RR_vec3Dot(&k->unkC4, &k->body.ang_impulse) < b->params.inertia.z * 1.5f) {
            RR_vec3Reject(&k->body.ang_impulse, &k->unkC4, &k->body.ang_impulse);
        }
    }
    if (!RR_bodyIntegrateLinear(b) && !k->unk7F6) {
        func_80063B7C(k->racer);
        func_8003F0E8(k);
    }
    k->unk4E8.z += g_frame_dt * RR_vec3Dot(&b->ang_vel, &b->axis_z);
    k->unk4E8.y += g_frame_dt * RR_vec3Dot(&b->ang_vel, &b->axis_y);
    k->unk4E8.x += g_frame_dt * RR_vec3Dot(&b->ang_vel, &b->axis_x);
    if (k->unk100 == 1) {
        if (b->speed < 0.375f) {
            b->flags |= 1;
        }
        if (fabsf(b->euler.x) > 0.08726646f) {
            b->flags &= ~1;
        }
    }
    switch (k->unk100) {
    case 2:
        if (k->unk81A) {
            RR_bikeIntegrateAngular(k);
        } else if (k->wheel[0].unkB0 == 0.0f && k->wheel[1].unkB0 == 0.0f) {
            if (b->speed > 2.0f) {
                func_80039324(k);
            } else {
                func_80038994(k);
            }
        } else {
            func_80038E48(k);
        }
        break;
    case 9:
        func_80039324(k);
        break;
    case 3:
    case 4:
    case 5:
    case 6:
        RR_vec3Scale(&b->ang_vel, &b->ang_vel, 0.98f);
        RR_vec3Scale(&b->ang_mom, &b->ang_mom, 0.98f);
        RR_bikeIntegrateAngular(k);
        break;
    case 1:
        RR_vec3Reject(&b->ang_mom, &k->unkC4, &b->ang_mom);
        RR_vec3Reject(&b->ang_vel, &k->unkC4, &b->ang_vel);
        RR_bikeIntegrateAngular(k);
        break;
    case 7:
    case 8:
    default:
        RR_bikeIntegrateAngular(k);
        break;
    }
    RR_bodyClearImpulses(b);
    RR_bikeUpdate(k);
    RR_vec3Copy(&k->body.pos, &k->unk7DC);
    func_8003A000(k);
    if (b->flags & 1) {
        RR_vec3Scale(&b->vel, &b->vel, 0.98f);
        RR_vec3Scale(&b->ang_vel, &b->ang_vel, 0.98f);
        RR_vec3Scale(&b->ang_mom, &b->ang_mom, 0.98f);
    }
    if (k->unk7F6) {
        if (k->unk100 != 8) {
            if (b->speed < 2.0f) {
                RR_vec3Scale(&b->vel, &b->vel, 0.98f);
                RR_vec3Scale(&b->ang_vel, &b->ang_vel, 0.98f);
                RR_vec3Scale(&b->ang_mom, &b->ang_mom, 0.98f);
            } else {
                RR_vec3Scale(&b->vel, &b->vel, 0.999f);
                RR_vec3Scale(&b->ang_vel, &b->ang_vel, 0.999f);
                RR_vec3Scale(&b->ang_mom, &b->ang_mom, 0.999f);
            }
        } else {
            RR_vec3Scale(&b->ang_vel, &b->ang_vel, 0.999f);
            RR_vec3Scale(&b->ang_mom, &b->ang_mom, 0.999f);
        }
    } else if (k->unk4F4 > 0.0f) {
        RR_vec3Scale(&b->ang_vel, &b->ang_vel, 0.98f);
        RR_vec3Scale(&b->ang_mom, &b->ang_mom, 0.98f);
    }
    if (!k->unk7F6 && k->unk100 != 1) {
        b->flags &= ~1;
    }
    if (k->unk7F6 && k->unk100 != 13) {
        b->flags &= ~1;
    }
    if (!RR_bodyPredictLinear(b) && !k->unk7F6) {
        func_80063B7C(k->racer);
        func_8003F0E8(k);
    }
    RR_bodyPredictAngular(b);
    if (k->unk100 == 2) {
        func_8003ABF8(k);
    }
    RR_bodyStepDelta(b);
    func_80037C90(k);
    func_8003F158(k);
    func_8003DE8C(k);
    func_8003E0A4(k);
    if (fabsf(b->euler_next.x) > 1.5184364f && (k->unk100 < 8 || k->unk100 > 10) && !k->unk7F6) {
        func_80063B7C(k->racer);
        func_8003F0E8(k);
    }
    if (k->unk7F6) {
        k->unk4CC += g_frame_dt;
        k->unk4D0 += g_frame_dt;
    }
    if (k->unk100 == 8) {
        k->unk4D4 += g_frame_dt;
        k->unk4D8 = 0.0f;
        k->unk4E4 -= g_frame_dt * 1.25f;
        if (k->unk4E4 < 0.1f) {
            k->unk4E4 = 0.1f;
        }
    } else {
        k->unk4D8 += g_frame_dt;
        k->unk4D4 = 0.0f;
        k->unk4E4 += g_frame_dt * 1.5f;
        if (k->unk4E4 > 1.0f) {
            k->unk4E4 = 1.0f;
        }
    }
    if (k->unk4DC > 0.0f) {
        if (k->wheel[0].unk20 == 2 || k->wheel[1].unk20 == 2 || k->wheel[0].unk20 == 1 || k->wheel[1].unk20 == 1 ||
            k->unk7F6) {
            k->unk4DC = 0.0f;
            if (!k->unk7F6) {
                if (k->unk4E8.z > 3.926991f || k->unk4E8.z < -3.926991f) {
                    func_80063B50(&k->racer->events, 0x10, k->racer->name, fabsf(k->unk4E8.z) * 57.29578f);
                } else if (k->unk4E8.y > 3.926991f || k->unk4E8.y < -3.926991f) {
                    func_80063B50(&k->racer->events, 0x12, k->racer->name, fabsf(k->unk4E8.y) * 57.29578f);
                } else if (k->unk4E8.x > 3.6128316f || k->unk4E8.x < -3.6128316f) {
                    func_80063B50(&k->racer->events, 0x14, k->racer->name, fabsf(k->unk4E8.x) * 57.29578f);
                } else {
                    func_80063B50(&k->racer->events, 0xF, k->racer->name, 0);
                }
            }
        } else {
            k->unk4DC += g_frame_dt;
        }
    } else if (!k->unk7F6 && k->unk4B4 <= 0.5566f && k->body.speed > 4.0f) {
        k->unk4DC = g_frame_dt;
        k->unk4E0 = g_state_frames & 1;
        func_80063B50(&k->racer->events, 0xE, k->racer->name, 0);
    }
    if (k->unk4D8 > 0.0f && k->unk4DC == 0.0f) {
        RR_vec3Zero(&k->unk4E8);
    }
    if (k->wheel[0].unk20 != 1 && k->wheel[0].unk20 != 2 && (k->wheel[1].unk20 == 1 || k->wheel[1].unk20 == 2)) {
        k->unk7E8 = k->wheel[1].unk28 * k->wheel[1].unk4;
    } else {
        k->unk7E8 = k->wheel[0].unk28 * k->wheel[0].unk4;
    }
    k->unk7EC += g_frame_dt * k->unk7E8 * k->unk98;
    k->unk7E8 *= k->unk7F0;
    if (k->unk7E8 < 0.0f) {
        k->unk7E8 = 0.0f;
    }
}

// A racer far behind the leader: try to move it up, and take some of the bike's unk4F8.
void func_8003FD60(Racer *p) {
    f32 lead;
    RacerInfo *info;

    if (D_800D7620.unk5A == 0) {
        lead = D_800D77A0[D_800D7620.leader].dist;
        info = p->info;
        if (500.0f < lead - D_800D77A0[info->unk40].dist &&
            func_80068E20(p, lead - 200.0f - info->unk20, 20.0f, 1)) {
            p->bike->unk4F8 -= 19.0f;
            if (p->bike->unk4F8 <= 0.0f) {
                p->bike->unk4F8 = 1.0f;
            }
        }
    }
}

// A racer's bike: time spent in water (surface 13: both wheels on it, one wheel on it with the
// other in the air, or lying in it), and whether to put the racer back on the road or, with no
// unk4F8 left, take it out of the race.
void func_8003FE48(Racer *p) {
    Bike *k = p->bike;
    s32 done = 0;
    f32 t = 0.0f;

    if (p->unkF0->unk0 > 0.0f && (p->unk26 || (D_800A6578 >= 2 && !D_800D7620.unk5A))) {
        t = D_800D7620.unk50 - p->unkF0->unk0;
    }
    if (k->wheel[0].unk20 != 4 && k->obj[0].surface == 13 && k->wheel[1].unk20 == 4) {
        k->unk858 += g_frame_dt * 0.4f;
    } else if (k->wheel[1].unk20 != 4 && k->obj[1].surface == 13 && k->wheel[0].unk20 == 4) {
        k->unk858 += g_frame_dt * 0.4f;
    } else if (k->wheel[1].unk20 != 4 && k->obj[1].surface == 13 && k->wheel[0].unk20 != 4 &&
               k->obj[0].surface == 13) {
        k->unk858 += g_frame_dt * 0.4f;
    } else if (k->unk7F6 && k->unk100 != 8 && k->obj[2].surface == 13) {
        k->unk858 += g_frame_dt * 0.4f;
    } else {
        k->unk858 = 0.0f;
    }
    if (k->unk858 > 1.0f && !k->unk7F6) {
        func_80063B7C(p);
        func_8003F0E8(k);
    }
    if (k->unk4CC > 5.0f && !k->unk4C4) {
        done = 1;
    } else if (k->unk4D4 > 10.0f && !D_8009F5C4) {
        done = 1;
    } else if (k->unk4D4 > 10.0f && !D_8009F5C4) {
        done = 1;
    } else if (!k->racer->unk26 && (k->unk7FA || k->rider->unk308)) {
        done = 1;
    } else if (t > 4.0f) {
        done = 1;
    } else if (k->unk858 > 0.75f) {
        done = 1;
    }
    if (done) {
        if (p->unk0 == 0 && p->info->unk4C) {
            if (p->unk8 >= 0) {
                D_800A4FA0[p->unk8] = 9;
            }
            if (g_state == 0x12) {
                RR_stateRequest(0x33);
            } else if (g_state == 0x17) {
                RR_stateRequest(0x32);
            }
        } else if (k->unk4F8 < 0.0f) {
            if (p->info->unk48) {
                if (!p->unk26) {
                    D_800D7620.unk28--;
                }
                D_800D7620.perps--;
                D_800D7620.unk38++;
                p->info->unk48 = 0;
                p->info->unk4E = 1;
                p->unk28 += (u32)(D_800D7620.unk50 * 100.0f);
                if (p->unk8 >= 0) {
                    D_800A4FA0[p->unk8] = 9;
                }
                if (!p->unk26 && D_800D7620.unk28 == 0) {
                    if (g_state == 0x17) {
                        RR_stateRequest(0x30);
                    } else if (g_state == 0x12) {
                        RR_stateRequest(0x31);
                    } else if (D_800D7620.unk3C > 0) {
                        RR_stateRequest(0x1E);
                    } else {
                        RR_stateRequest(0x1F);
                    }
                }
            }
        } else if (p->info->unk48) {
            func_80068E20(p, func_80066AC8(p), 0.0f, 0);
        }
    }
}

// Automatic gear changes.
void RR_bikeAutoShift(Bike *k) {
    f32 rpm;
    f32 k1;
    f32 k2;
    f32 up;

    if (k->unk100 == 8 || k->wheel[1].unk20 == 3) {
        return;
    }
    if (k->unk100 == 1) {
        if (k->params.unk44 < k->unk48C) {
            rpm = k->unk490 * k->params.unk4C[k->unk48C - 1] / k->params.unk4C[k->unk48C];
            if (rpm <= k->params.unk4) {
                k->unk490 = rpm;
                k->unk48C--;
            }
        }
        return;
    }
    if (k->unk48C < k->params.unk48) {
        k2 = (k->params.unk8 - k->params.unkC) / (k->params.unk4 - 1000.0f);
        k1 = (k->params.unk10 - k->params.unk8) / (k->params.unk0 - k->params.unk4);
        rpm = k->unk490 * k->params.unk4C[k->unk48C + 1] / k->params.unk4C[k->unk48C];
        up = (k->params.unk8 - k->params.unkC - k1 * k->params.unk4 + k2 * 1000.0f + k1 * k->unk490) / k2;
        if (up <= rpm || k->params.unk0 <= k->unk490) {
            k->unk490 = rpm;
            k->unk48C++;
            k->unk498 += D_800A1410;
        }
    }
    if (k->params.unk44 < k->unk48C) {
        rpm = k->unk490 * k->params.unk4C[k->unk48C - 1] / k->params.unk4C[k->unk48C];
        if (rpm <= k->params.unk4) {
            k->unk498 += D_800A1410;
            k->unk490 = rpm;
            k->unk48C--;
        }
    }
}

// Controls of a racer that does nothing.
void RR_racerNoControls(Racer *p, u16 *pressed, u16 *held, f32 *throttle, f32 *brake, Vec3f *steer) {
    *pressed = 0;
    *held = 0x10;
    *throttle = 0.0f;
    *brake = 0.0f;
    RR_vec3Zero(steer);
}

void func_800404BC(Racer *p, u16 *pressed, u16 *held, f32 *throttle, f32 *brake, Vec3f *steer) {
    Rider *r = p->rider;

    r->unk570 = 0;
    r->unk572 = 1;
    r->unk576 = 0;
    r->unk558 = 0.0f;
    *pressed = 0;
    *held = 0;
    *brake = 0.0f;
    RR_vec3Zero(steer);
}

void func_80040500(Racer *p, u16 *pressed, u16 *held, f32 *throttle, f32 *brake, Vec3f *steer) {
    *pressed &= D_800A54D8 | 0xF;
    *held = (*held & (D_800A54D8 | 0xF)) | 0x10;
    *brake = 0.0f;
    RR_vec3Zero(steer);
}

void func_80040558(Racer *p, u16 *pressed, u16 *held, f32 *throttle, f32 *brake, Vec3f *steer) {
    *pressed &= D_800A54D8 | 0x2F;
    *held = (*held & (D_800A54D8 | 0x2F)) | 0x10;
    *throttle = 1000.0f;
    *brake = 0.0f;
    steer->x = RR_clampF(steer->x, -0.08726646f, 0.08726646f);
    steer->y = 0.0f;
    steer->z = 0.0f;
}

void func_800405E4(Racer *p, u16 *pressed, u16 *held, f32 *throttle, f32 *brake, Vec3f *steer) {
    if (D_800D77A0[0].dist > D_800D77A0[p->info->unk40].dist) {
        p->unk10C = 0;
        p->bike->unk81C = 0;
    }
    *pressed &= 0xF;
    *held = (*held & 0xF) | 0x10;
    *brake = 0.0f;
    RR_vec3Zero(steer);
}

// A player's controls: buttons, the stick (with a dead zone of 5) and the steering targets.
void RR_racerPlayerControls(Racer *p, u16 *pressed, u16 *held, f32 *throttle, f32 *brake, Vec3f *steer) {
    Bike *k = p->bike;
    f32 x;
    f32 y;
    f32 s;

    *pressed = g_controller_pressed[p->port];
    *held = g_controller_buttons[p->port];
    if (k->unk7F6) {
        *throttle = 0.0f;
        *brake = 0.0f;
        RR_vec3Zero(steer);
        return;
    }
    s = g_stick_x[p->port];
    if (5.0f < s) {
        x = s - 5.0f;
    } else {
        x = 0.0f;
        if (s < -5.0f) {
            x = s + 5.0f;
        }
    }
    s = g_stick_y[p->port];
    if (5.0f < s) {
        y = s - 5.0f;
    } else {
        y = 0.0f;
        if (s < -5.0f) {
            y = s + 5.0f;
        }
    }
    x = RR_clampF(x, -50.0f, 50.0f);
    y = RR_clampF(y, -50.0f, 50.0f);
    k->unk804 = (y + 50.0f) * 0.01f;
    if (*held & 0x2000) {
        *throttle = k->params.unk0;
    } else {
        *throttle = 0.0f;
    }
    if (x == 0.0f) {
        steer->x = k->unk4A8 * 0.15f;
    } else if (k->unk100 != 2) {
        steer->x = k->unk4A8 + x * 0.02f * 0.45f * k->unk4A4;
    } else {
        steer->x = k->unk4A8 + x * 0.02f * k->unk4A4;
    }
    *brake = x * 0.02f * k->unk500;
    steer->y = y * 0.02f * 0.6632251f;
    steer->z = -x * 0.02f * 0.6632251f;
}

// Applies a racer's controls to its bike: throttle and gears, held-button timers, the lean and pitch
// targets, then the torques that turn the body to them (in the air, unk100 8, about all three axes).
// While down (unk7F6) the attack button picks the next weapon the rider has instead.
void func_8004090C(Racer *p, u16 pressed, u16 held, f32 throttle, f32 brake, Vec3f *steer) {
    Bike *bk = p->bike;
    Body *b = &bk->body;
    Vec3f force;
    Vec3f torque;
    f32 k;
    f32 c;
    f32 pitch_vel;
    f32 diff_pitch;
    f32 pitch_torque;
    f32 yaw_vel;
    f32 diff_yaw;
    f32 yaw_torque;
    f32 roll_vel;
    f32 diff_roll;
    f32 roll_torque;
    f32 inertia;

    bk->unk494 = bk->unk494 * 0.75f + throttle * 0.25f;
    if (bk->params.unk0 < bk->unk494) {
        bk->unk494 = bk->params.unk0;
    }
    if (bk->unk7F4) {
        RR_bikeAutoShift(bk);
    }
    if (bk->params.unk0 * 1.25f < bk->unk490) {
        bk->unk490 = bk->params.unk0 * 1.25f;
    }
    if (held & D_800A54DC) {
        bk->unk4F4 += g_frame_dt;
    } else {
        bk->unk4F4 = 0.0f;
    }
    if (held & 0x20) {
        bk->unk4C4 = 1;
    } else {
        bk->unk4C4 = 0;
    }
    bk->unk504 += (brake - bk->unk504) * 0.15f;
    bk->unk49C = steer->x;
    if (bk->unk4C8 > 0.0f) {
        bk->unk4C8 += g_frame_dt;
        if (bk->unk4C8 > 0.15f && !(held & 0x8000)) {
            bk->unk4C8 = 0.0f;
        }
    } else if ((held & 0x8000) && b->speed > 6.0f && bk->unk100 == 2) {
        bk->unk4C8 = g_frame_dt;
        func_80063B50(&bk->racer->events, 0x26, bk->racer->name, 0);
        bk->wheel[0].unk24 = 4;
        bk->unk104 = 9;
    }
    if ((bk->unk100 != 2 && bk->unk100 != 9) || b->speed < 6.0f) {
        bk->unk4C8 = 0.0f;
    }
    if (bk->unk100 == 8 && !bk->unk7F6) {
        k = bk->params.unk7C;
        c = 2.0f * sqrtf(k * b->params.inertia.y);
        pitch_vel = RR_vec3Dot(&b->ang_vel, &b->axis_y);
        diff_pitch = b->euler.y - steer->y;
        pitch_torque = -k * diff_pitch - c * pitch_vel;
        b->torque.x += pitch_torque * b->axis_y.x;
        b->torque.y += pitch_torque * b->axis_y.y;
        b->torque.z += pitch_torque * b->axis_y.z;
        k = bk->params.unk80;
        c = 2.0f * sqrtf(k * b->params.inertia.z);
        yaw_vel = b->ang_vel.z;
        diff_yaw = RR_angleDiff(b->euler.z, RR_angleWrap(RR_atan2Fast(b->vel.y, b->vel.x)) + steer->z);
        yaw_torque = -k * diff_yaw - c * yaw_vel;
        b->torque.z += yaw_torque;
        k = bk->params.unk78;
        c = 2.0f * sqrtf(k * b->params.inertia.x);
        roll_vel = RR_vec3Dot(&b->ang_vel, &b->axis_x);
        bk->unk49C = 0.0f;
        diff_roll = b->euler.x - bk->unk49C;
        roll_torque = -k * diff_roll - c * roll_vel;
        b->torque.x += roll_torque * b->axis_x.x;
        b->torque.y += roll_torque * b->axis_x.y;
        b->torque.z += roll_torque * b->axis_x.z;
    }
    if (!bk->unk7F6) {
        switch (bk->unk100) {
        case 1:
        case 2:
            k = 3600.0f;
            break;
        case 3:
        case 4:
        case 6:
        case 9:
        case 10:
            k = 1800.0f;
            break;
        case 5:
            k = 900.0f;
            break;
        case 7:
        case 8:
        case 11:
        case 12:
        case 13:
        case 14:
        case 15:
        default:
            k = 0.0f;
            break;
        }
        if (!bk->unk7F6 && b->speed <= 2.0f) {
            k += 500.0f;
        }
        k *= 1.2005999f;
        k *= D_8009F540[D_800A6418] + (1.0f - D_8009F540[D_800A6418]) * bk->unk4E4;
        k *= D_8009F520[D_800A6418];
        if (bk->rider->unk5C8 > 0.0f || bk->rider->unk5CC > 0.0f) {
            k *= 0.25f;
        }
        c = 2.0f * sqrtf(k * b->params.inertia.x);
        roll_vel = RR_vec3Dot(&b->ang_vel, &b->axis_x);
        diff_roll = b->euler.x - bk->unk49C;
        roll_torque = -k * diff_roll - c * roll_vel;
        RR_vec3Scale(&b->axis_x, &torque, roll_torque);
        RR_vec3Add(&b->torque, &torque, &b->torque);
        inertia = b->params.inertia.x;
        RR_vec3Scale(&torque, &torque, bk->params.unk1C * (b->params.mass / inertia));
        RR_vec3Cross(&torque, &b->axis_z, &force);
        RR_vec3Scale(&bk->unkD0, &force, RR_vec3Dot(&force, &bk->unkD0));
        RR_vec3Add(&b->force, &force, &b->force);
    }
    if (!bk->unk7F6) {
        func_800645E4(p, held, pressed, steer->x);
    } else if (held & pressed & D_800A54D8) {
        bk->rider->unk5B0++;
        while (bk->unk838[bk->rider->unk5B0] == 0) {
            bk->rider->unk5B0++;
            if (bk->rider->unk5B0 >= 15u) {
                bk->rider->unk5B0 = 1;
                break;
            }
        }
        func_80056000(bk->rider->unk5B0);
    }
}

void func_80040FC0(Bike *k, BikeWheel *p) {
    if (p->unkC4) {
        p->unkC0 += g_frame_dt;
        if (7.0f < p->unkC0) {
            p->unkC4 = 0;
            p->unkC0 = 0.0f;
        }
    }
    if (p->unk24 != 4) {
        if (p->unk20 == 3) {
            func_8003DC4C(k, p);
        } else if (p->unk20 == 1 || p->unk20 == 2) {
            func_8003D710(k, p);
        }
    }
    if (p->unk20 == 4) {
        p->unkB4 -= g_frame_dt;
        if (p->unkB4 < 0.0f) {
            p->unkB4 = 0.0f;
        }
    }
}

// Puts bike k on the ground at pos, facing yaw, moving at the given speed: finds the ground under
// both wheels, rebuilds the body's orientation from it, then the speeds, states and gear.
void func_80041090(Bike *k, Vec2f *pos, f32 yaw, f32 speed) {
    Body *b = &k->body;
    f32 cos_yaw;
    f32 sin_yaw;
    f32 h0;
    f32 h1;
    Obj obj;
    Vec3f e;
    Vec4f q;

    b->euler.x = 0.0f;
    b->euler.y = 0.0f;
    b->euler.z = yaw;
    cos_yaw = __cosf(yaw);
    sin_yaw = __sinf(yaw);
    b->pos.x = pos->x;
    b->pos.y = pos->y;
    k->wheel[0].unk58.x = k->params.unk30 * 0.5f;
    k->wheel[0].unk58.y = 0.0f;
    k->wheel[0].unk58.z = -k->params.unk1C;
    k->wheel[1].unk58.x = -k->params.unk30 * 0.5f;
    k->wheel[1].unk58.y = 0.0f;
    k->wheel[1].unk58.z = -k->params.unk1C;
    k->wheel[1].unk40.x = b->pos.x + k->wheel[1].unk58.x * cos_yaw - k->wheel[1].unk58.y * sin_yaw;
    k->wheel[1].unk40.y = b->pos.y + k->wheel[1].unk58.y * cos_yaw + k->wheel[1].unk58.x * sin_yaw;
    k->wheel[0].unk40.x = b->pos.x + k->wheel[0].unk58.x * cos_yaw - k->wheel[0].unk58.y * sin_yaw;
    k->wheel[0].unk40.y = b->pos.y + k->wheel[0].unk58.y * cos_yaw + k->wheel[0].unk58.x * sin_yaw;

    RR_objInit(&obj);
    obj.x = k->wheel[1].unk40.x * 4.0f;
    obj.y = k->wheel[1].unk40.y * 4.0f;
    obj.z = -1000.0f;
    if (RR_objUpdateGround(&obj)) {
        h1 = obj.z * 0.25f;
        k->unk550 = h1;
    } else {
        h1 = 0.0f;
        k->unk7FA = 1;
        k->unk550 = h1;
        k->wheel[1].unk40.z = k->wheel[1].unk8;
    }
    obj.x = k->wheel[0].unk40.x * 4.0f;
    obj.y = k->wheel[0].unk40.y * 4.0f;
    obj.z = -1000.0f;
    if (k->unk7FA == 0 && RR_objUpdateGround(&obj)) {
        h0 = obj.z * 0.25f;
    } else {
        h1 = h0 = 0.0f;
        k->unk7FA = 1;
        k->wheel[0].unk40.z = k->wheel[0].unk8;
        k->unk550 = h0;
        k->wheel[1].unk40.z = k->wheel[1].unk8;
    }
    k->wheel[1].unk4C.z = k->wheel[1].unk40.z = h1 + k->wheel[1].unk8;
    k->wheel[0].unk4C.z = k->wheel[0].unk40.z = h0 + k->wheel[0].unk8;
    b->pos.z = (h0 + h1) * 0.5f;
    b->pos.z += k->params.unk1C;

    b->euler.x = 0.0f;
    b->euler.y = k->unk4AC = -RR_angleWrap(RR_atan2Fast(h0 - h1, k->params.unk30));
    b->euler.z = yaw;
    e.x = 0.0f;
    e.y = k->unk4AC;
    e.z = yaw;
    RR_eulerToQuat(&e, &q);
    RR_vec4Copy(&q, &b->quat);
    RR_quatNormalize(&b->quat, &b->quat);
    RR_quatToAxes(&b->quat, &b->axis_x, &b->axis_y, &b->axis_z);
    RR_axesToEuler(&b->axis_x, &b->axis_y, &b->axis_z, &b->euler);
    RR_vec4Copy(&b->quat, &b->quat_next);

    b->speed = speed;
    b->vel.x = speed * b->axis_x.x;
    b->vel.y = speed * b->axis_x.y;
    b->vel.z = speed * b->axis_x.z;
    RR_vec3Copy(&b->vel, &k->wheel[0].unk70);
    RR_vec3Copy(&b->vel, &k->wheel[1].unk70);
    RR_vec3Copy(&b->vel_next, &k->wheel[0].unk7C);
    RR_vec3Copy(&b->vel_next, &k->wheel[1].unk7C);
    k->wheel[0].unk88 = speed;
    k->wheel[1].unk88 = speed;
    k->unk98 = 1.0f;
    k->unk9C = 1.0f;
    k->wheel[0].unk28 = speed / k->wheel[0].unk4;
    k->wheel[1].unk28 = speed / k->wheel[1].unk4;
    if (0.0f < speed) {
        k->wheel[0].unk20 = 2;
        k->wheel[1].unk20 = 2;
        k->wheel[0].unk24 = 2;
        k->wheel[1].unk24 = 2;
        k->unk100 = 2;
        k->unk104 = 2;
        b->flags = 0;
    } else {
        k->wheel[0].unk20 = 1;
        k->wheel[1].unk20 = 1;
        k->wheel[0].unk24 = 1;
        k->wheel[1].unk24 = 1;
        k->unk100 = 1;
        k->unk104 = 1;
        b->flags = 1;
    }
    RR_vec3Zero(&b->ang_vel);
    RR_vec3Zero(&b->ang_mom);
    RR_vec3Zero(&b->ang_vel_next);
    RR_vec3Copy(&b->vel, &b->vel_next);
    b->speed_next = b->speed;
    RR_vec3Copy(&b->pos, &b->pos_next);
    RR_vec3Copy(&b->euler, &b->euler_next);
    RR_vec3Copy(&b->axis_x, &b->axis_x_next);
    RR_vec3Copy(&b->axis_y, &b->axis_y_next);
    RR_vec3Copy(&b->axis_z, &b->axis_z_next);
    RR_vec3Zero(&k->unkE8);
    func_80037C90(k);
    RR_bodyClearForces(b);
    RR_bodyClearImpulses(b);

    k->unk490 = k->params.unk40 * k->params.unk4C[k->unk48C] * k->wheel[1].unk28 * 9.549296f;
    while (k->unk48C < k->params.unk48 && k->params.unk0 < k->unk490) {
        k->unk48C++;
        k->unk490 = k->params.unk40 * k->params.unk4C[k->unk48C] * k->wheel[1].unk28 * 9.549296f;
    }
    k->unk498 = k->unk490;
    RR_vec3Copy(&k->body.pos, &k->unk7DC);
}
