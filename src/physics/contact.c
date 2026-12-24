// Bike contact forces (0x800415E0 - 0x8004602C, one original file).
#include "common.h"
#include "bike.h"
#include "obj.h"

f32 RR_bodyInertiaAbout(Body *b, Vec3f *n, u16 kind);
void RR_vec3Cross(Vec3f *a, Vec3f *b, Vec3f *out);
f32 RR_groundSpringForce(f32 x, Vec3f *v, f32 mass);
f32 RR_bikeBrakeTorque(Bike *k);
f32 RR_bikeDriveForce(Bike *k);
f32 RR_bikeWheelGrip(Bike *k, BikeWheel *p, f32 *force, f32 *limit);
void RR_bikeForcesDown(Bike *k);
void RR_bikeForcesRiding(Bike *k);
void RR_bikeForcesWheelie(Bike *k);
void RR_bikeForcesWheelie2(Bike *k);
void RR_bikeForcesStoppie(Bike *k);
void RR_bikeForcesAir(Bike *k);
void RR_bikeForcesSliding(Bike *k);
void RR_bikeForcesRearSlide(Bike *k);
void RR_bikeForcesFrontSlide(Bike *k);
void RR_bikeForcesStoppieSlide(Bike *k);
void RR_bikeForcesWheelieSlide(Bike *k);
void RR_bikeForcesStopped(Bike *k);
void RR_bikeForcesBurnout(Bike *k);
void RR_bikeForces(Bike *k);
void RR_bikeWheelUpdateGrip(Bike *k, BikeWheel *p);
void RR_bikeWheelSpinUpdate(Bike *k, BikeWheel *p);
void RR_bikeWheelAddForce(Bike *k, BikeWheel *p);
void RR_bikeWheelAddTorque(Bike *k, BikeWheel *p);
void RR_vec3Reject(Vec3f *a, Vec3f *b, Vec3f *out);
f32 RR_angleDiff(f32 a, f32 b);
f32 sqrtf(f32 x);
f32 RR_rand01(void);
f32 RR_maxF(f32 a, f32 b);
f32 tanf(f32 x);
void RR_racerCrashCount(Racer *r);
void RR_bikeCrash(Bike *k);

// Contact forces for a bike down on one point (BIKE_STATE_DOWN_...). Works out the
// normal force at that point and its friction, with some random extra when the surface has just
// changed, then pushes each of the three points that is in the ground back out.
void RR_bikeForcesDown(Bike *k) {
    SurfaceInfo *surf = g_surface_props;
    Body *b = &k->body;
    Vec3f n, arm, v, tq, vxa, axn, c, push, drag, push_torque, drag_torque;
    f32 mu = 0.0f;
    f32 rough = 0.0f;
    f32 im, i, dn, dd, den, f, fric, d;

    if (k->state == BIKE_STATE_DOWN_FRONT) {
        RR_vec3Copy(&k->obj[BIKE_POINT_FRONT_END].normal, &n);
        mu = surf[k->obj[BIKE_POINT_FRONT_END].surface].friction[FRICTION_SLIDE] *
            g_physics.slide_friction[b->params.friction_kind];
        RR_vec3Copy(&k->front_arm, &arm);
        RR_vec3Copy(&k->body.vel_next, &v);
        if (k->prev_surface[BIKE_POINT_FRONT_END] != k->obj[BIKE_POINT_FRONT_END].surface) {
            rough = 0.8f;
        }
    } else if (k->state == BIKE_STATE_DOWN_REAR) {
        RR_vec3Copy(&k->obj[BIKE_POINT_REAR_END].normal, &n);
        mu = surf[k->obj[BIKE_POINT_REAR_END].surface].friction[FRICTION_SLIDE] *
            g_physics.slide_friction[b->params.friction_kind];
        RR_vec3Copy(&k->rear_arm, &arm);
        RR_vec3Copy(&k->body.vel_next, &v);
        if (k->prev_surface[BIKE_POINT_REAR_END] != k->obj[BIKE_POINT_REAR_END].surface) {
            rough = 0.8f;
        }
    } else if (k->state == BIKE_STATE_DOWN_BODY) {
        RR_vec3Copy(&k->normal_axis, &n);
        arm.x = -b->params.radius * k->normal_axis.x;
        arm.y = -b->params.radius * k->normal_axis.y;
        arm.z = -b->params.radius * k->normal_axis.z;
        mu = surf[k->obj[BIKE_POINT_BODY].surface].friction[FRICTION_SLIDE] *
            g_physics.slide_friction[b->params.friction_kind];
        RR_vec3Copy(&k->body.vel_next, &v);
        if (k->prev_surface[BIKE_POINT_BODY] != k->obj[BIKE_POINT_BODY].surface) {
            rough = 0.8f;
        }
    }
    RR_vec3Cross(&b->ang_vel_next, &arm, &c);
    RR_vec3Add(&v, &c, &v);
    RR_vec3Cross(&b->torque, &arm, &tq);
    d = RR_vec3Dot(&v, &n);
    v.x -= d * n.x;
    v.y -= d * n.y;
    v.z -= d * n.z;
    RR_vec3Cross(&arm, &v, &vxa); // not used, in the ROM too
    RR_vec3Cross(&arm, &n, &axn);
    im = b->params.mass / RR_bodyInertiaAbout(b, &axn, 1);
    i = RR_bodyInertiaAbout(b, &b->torque, 1);
    dn = RR_vec3Dot(&arm, &n);
    dd = RR_vec3Dot(&arm, &arm);
    RR_vec3Normalize(&v);
    den = im * (dd - dn * dn) + 1.0f;
    f = -RR_vec3Dot(&b->force, &k->normal_axis) - b->params.mass / i * RR_vec3Dot(&tq, &k->normal_axis);
    if (den != 0.0f) {
        f /= den;
    }
    if (f < 0.0f) {
        f = 0.0f;
    }
    fric = mu * f;
    if (b->params.mass * b->speed_next < fabsf(fric * g_frame_dt)) {
        if (0.0f < fric) {
            fric = b->params.mass * b->speed_next * g_frame_rate;
        } else {
            fric = -b->params.mass * b->speed_next * g_frame_rate;
        }
    }
    if (RR_rand01() < rough) {
        if (b->speed < 10.0f) {
            rough *= b->speed * 0.1f;
        }
        fric *= rough * 10.0f;
    }
    RR_vec3Scale(&n, &push, f);
    RR_vec3Add(&b->force, &push, &b->force);
    RR_vec3Cross(&arm, &push, &push_torque);
    RR_vec3Add(&b->torque, &push_torque, &b->torque);
    RR_vec3Scale(&v, &drag, -fric);
    RR_vec3Add(&b->force, &drag, &b->force);
    RR_vec3Cross(&arm, &drag, &drag_torque);
    RR_vec3Add(&b->torque, &drag_torque, &b->torque);
    if (-0.3f < k->depth[BIKE_POINT_FRONT_END]) {
        f = k->gravity_scale * RR_groundSpringForce(k->depth[BIKE_POINT_FRONT_END],
                                                    &k->obj[BIKE_POINT_FRONT_END].normal, b->params.mass);
        RR_vec3Scale(&k->obj[BIKE_POINT_FRONT_END].normal, &push, f);
        RR_vec3Cross(&k->front_arm, &push, &push_torque);
        RR_vec3Add(&b->force, &push, &b->force);
        RR_vec3Add(&b->torque, &push_torque, &b->torque);
        if (0.0f < f) {
            RR_vec3Copy(&k->front_arm, &arm);
            RR_vec3Copy(&b->vel_next, &v);
            RR_vec3Copy(&k->obj[BIKE_POINT_FRONT_END].normal, &n);
            RR_vec3Cross(&b->ang_vel_next, &arm, &c);
            v.x += c.x;
            v.y += c.y;
            v.z += c.z;
            fric = mu * f;
            d = RR_vec3Dot(&v, &n);
            v.x -= d * n.x;
            v.y -= d * n.y;
            v.z -= d * n.z;
            RR_vec3Normalize(&v);
            RR_vec3Scale(&v, &drag, -fric);
            RR_vec3Add(&b->force, &drag, &b->force);
            RR_vec3Cross(&arm, &drag, &drag_torque);
            RR_vec3Add(&b->torque, &drag_torque, &b->torque);
        }
    }
    if (-0.3f < k->depth[BIKE_POINT_REAR_END]) {
        f = k->gravity_scale * RR_groundSpringForce(k->depth[BIKE_POINT_REAR_END], &k->obj[BIKE_POINT_REAR_END].normal,
                                                    b->params.mass);
        RR_vec3Scale(&k->obj[BIKE_POINT_REAR_END].normal, &push, f);
        RR_vec3Cross(&k->rear_arm, &push, &push_torque);
        RR_vec3Add(&b->force, &push, &b->force);
        RR_vec3Add(&b->torque, &push_torque, &b->torque);
        if (0.0f < f) {
            RR_vec3Copy(&k->rear_arm, &arm);
            RR_vec3Copy(&b->vel_next, &v);
            RR_vec3Copy(&k->obj[BIKE_POINT_REAR_END].normal, &n);
            RR_vec3Cross(&b->ang_vel_next, &arm, &c);
            v.x += c.x;
            v.y += c.y;
            v.z += c.z;
            fric = mu * f;
            d = RR_vec3Dot(&v, &n);
            v.x -= d * n.x;
            v.y -= d * n.y;
            v.z -= d * n.z;
            RR_vec3Normalize(&v);
            RR_vec3Scale(&v, &drag, -fric);
            RR_vec3Add(&b->force, &drag, &b->force);
            RR_vec3Cross(&arm, &drag, &drag_torque);
            RR_vec3Add(&b->torque, &drag_torque, &b->torque);
        }
    }
    if (-0.3f < k->depth[BIKE_POINT_BODY]) {
        f = k->gravity_scale * RR_groundSpringForce(k->depth[BIKE_POINT_BODY], &k->obj[BIKE_POINT_BODY].normal,
                                                    b->params.mass);
        RR_vec3Scale(&k->obj[BIKE_POINT_BODY].normal, &push, f);
        RR_vec3Add(&b->force, &push, &b->force);
        if (0.0f < f) {
            arm.x = -b->params.radius * k->normal_axis.x;
            arm.y = -b->params.radius * k->normal_axis.y;
            arm.z = -b->params.radius * k->normal_axis.z;
            RR_vec3Copy(&b->vel_next, &v);
            RR_vec3Copy(&k->obj[BIKE_POINT_BODY].normal, &n);
            RR_vec3Cross(&b->ang_vel_next, &arm, &c);
            v.x += c.x;
            v.y += c.y;
            v.z += c.z;
            fric = mu * f;
            d = RR_vec3Dot(&v, &n);
            v.x -= d * n.x;
            v.y -= d * n.y;
            v.z -= d * n.z;
            RR_vec3Normalize(&v);
            RR_vec3Scale(&v, &drag, -fric);
            RR_vec3Add(&b->force, &drag, &b->force);
            RR_vec3Cross(&arm, &drag, &drag_torque);
            RR_vec3Add(&b->torque, &drag_torque, &b->torque);
        }
    }
}

// Contact forces with both wheels gripping. Solves for the normal (force.z) and sideways (force.y)
// forces of both wheels, takes some of the drive off above speed 10, then checks grip: if a wheel
// slides, the normal forces are solved again with its friction in proportion. Forces above 100000
// are thrown away (and RR_bikeCrash called).
void RR_bikeForcesRiding(Bike *k) {
    Body *b = &k->body;
    Vec3f a, c, d, e, g, h, lift, f0, f1;
    f32 force1, limit1, force0, limit0;
    f32 fx, fy, rhs1, rhs2, rhs3, a1, a2, b1, b2, c2, d2, n1, n2, ba;
    SurfaceInfo *surf = g_surface_props;
    f32 k0, k1, drive, t, brake, grip, f, c1, d1, c3, d3, rhs4, rhs5, p, m, det, inv;

    if (-0.3f < k->depth[BIKE_POINT_FRONT_WHEEL]) {
        k0 = k->gravity_scale * RR_groundSpringForce(k->depth[BIKE_POINT_FRONT_WHEEL],
                                                     &k->wheel[WHEEL_FRONT].normal_axis, k->body.params.mass);
    } else {
        k0 = 0.0f;
    }
    if (k0 < 0.0f && 0.0f < k->wheelie_timer) {
        k0 = 0.0f;
    }
    if (-0.3f < k->depth[BIKE_POINT_REAR_WHEEL]) {
        k1 = k->gravity_scale * RR_groundSpringForce(k->depth[BIKE_POINT_REAR_WHEEL], &k->wheel[WHEEL_REAR].normal_axis,
                                                     b->params.mass);
    } else {
        k1 = 0.0f;
    }
    RR_vec3Cross(&k->wheel[WHEEL_FRONT].arm_next, &k->normal_axis, &a);
    RR_vec3Cross(&k->wheel[WHEEL_FRONT].arm_next, &k->side_axis, &c);
    RR_vec3Cross(&k->wheel[WHEEL_FRONT].arm_next, &k->forward_axis, &d);
    RR_vec3Cross(&k->wheel[WHEEL_REAR].arm_next, &k->normal_axis, &e);
    RR_vec3Cross(&k->wheel[WHEEL_REAR].arm_next, &k->side_axis, &g);
    RR_vec3Cross(&k->wheel[WHEEL_REAR].arm_next, &k->forward_axis, &h);
    RR_vec3Scale(&a, &f0, k0);
    RR_vec3Scale(&e, &f1, k1);
    drive = RR_bikeBrakeTorque(k) / k->wheel[WHEEL_FRONT].radius;
    if (10.0f < b->speed) {
        t = (b->speed_next - 10.0f) * 0.01f;
        if (0.8f < t) {
            t = 0.8f;
        }
        t *= drive;
        drive -= t;
    } else {
        t = 0.0f;
    }
    RR_vec3Scale(&k->forward_axis, &lift, -t);
    k->wheel[WHEEL_FRONT].force.x -= drive;
    k->wheel[WHEEL_FRONT].torque = -drive * k->wheel[WHEEL_FRONT].radius;
    brake = RR_bikeDriveForce(k);
    k->wheel[WHEEL_REAR].force.x += brake;
    k->wheel[WHEEL_REAR].torque = -brake * k->wheel[WHEEL_REAR].radius;
    n1 = -RR_vec3Dot(&k->level_side, &k->normal_axis);
    rhs1 = -RR_vec3Dot(&b->force, &k->normal_axis) + k0 + k1;
    n2 = -RR_vec3Dot(&k->level_side, &k->side_axis);
    rhs4 = -RR_vec3Dot(&b->force, &k->side_axis);
    a1 = RR_vec3Dot(&a, &k->side_axis);
    b1 = RR_vec3Dot(&e, &k->side_axis);
    c1 = RR_vec3Dot(&d, &k->side_axis);
    rhs2 = (-k->wheel[WHEEL_FRONT].force.x * c1 - k->wheel[WHEEL_REAR].force.x * RR_vec3Dot(&h, &k->side_axis)) * 0.5f -
        RR_vec3Dot(&b->torque, &k->side_axis) + RR_vec3Dot(&f0, &k->side_axis) + RR_vec3Dot(&f1, &k->side_axis);
    RR_bodyInertiaAbout(b, &k->side_axis, 1);
    a2 = RR_vec3Dot(&a, &k->forward_axis);
    b2 = RR_vec3Dot(&e, &k->forward_axis);
    c2 = RR_vec3Dot(&c, &k->forward_axis);
    d2 = RR_vec3Dot(&g, &k->forward_axis);
    rhs3 = -RR_vec3Dot(&b->torque, &k->forward_axis) + RR_vec3Dot(&f0, &k->forward_axis) + RR_vec3Dot(&f1, &k->forward_axis);
    c3 = -a1;
    d3 = -b1;
    rhs5 = (-k->wheel[WHEEL_FRONT].force.x * -a2 - k->wheel[WHEEL_REAR].force.x * -b2) * 0.5f -
        RR_vec3Dot(&b->torque, &k->normal_axis);
    m = d2 * c3 - d3 * c2;
    p = a2 * b1 - a1 * b2;
    c1 = c3 - d3;
    ba = b1 - a1;
    det = n1 * p * c1 + n2 * m * ba;
    if (det != 0.0f) {
        inv = 1.0f / det;
        k->wheel[WHEEL_FRONT].force.z = (n2 * (rhs1 * b1 - rhs2) * m +
                                         n1 * (rhs4 * b1 * m + c1 * (rhs3 * b1 - rhs2 * b2) +
                                               b1 * rhs5 * (d2 - c2))) * inv;
        k->wheel[WHEEL_REAR].force.z = (n2 * (rhs2 - a1 * rhs1) * m +
                                        n1 * (a1 * rhs4 * m + c1 * (rhs2 * a2 - a1 * rhs3) +
                                              a1 * rhs5 * (c2 - d2))) * inv;
        k->wheel[WHEEL_FRONT].force.y = (n2 * (d3 * rhs1 * p + ba * (rhs5 * d2 - rhs3 * d3) + rhs2 * d3 * (b2 - a2)) +
                                         n1 * (rhs5 - d3 * rhs4) * p) * inv;
        k->wheel[WHEEL_REAR].force.y = (n2 * (a1 * rhs1 * p + ba * (c3 * rhs3 - rhs5 * c2) + rhs2 * c3 * (a2 - b2)) +
                                        n1 * (c3 * rhs4 - rhs5) * p) * inv;
    } else {
        k->wheel[WHEEL_REAR].force.z = k->wheel[WHEEL_FRONT].force.z = rhs1 * 0.5f;
    }
    if (100000.0f < fabsf(k->wheel[WHEEL_FRONT].force.z) || 100000.0f < fabsf(k->wheel[WHEEL_REAR].force.z)) {
        u16 flag = k->tumbling;
        Racer *racer = k->racer;

        k->wheel[WHEEL_REAR].force.z = k->wheel[WHEEL_FRONT].force.z = rhs1 * 0.5f;
        k->wheel[WHEEL_FRONT].force.y = 0.0f;
        k->wheel[WHEEL_REAR].force.y = 0.0f;
        k->wheel[WHEEL_FRONT].force.x = 0.0f;
        k->wheel[WHEEL_REAR].force.x = 0.0f;
        if (flag == 0) {
            RR_racerCrashCount(racer);
            RR_bikeCrash(k);
        }
    }
    grip = RR_bikeWheelGrip(k, &k->wheel[WHEEL_REAR], &force1, &limit1);
    RR_bikeWheelGrip(k, &k->wheel[WHEEL_FRONT], &force0, &limit0);
    if (k->wheel[WHEEL_REAR].force.z < 0.0f) {
        k->wheel[WHEEL_REAR].force.x = k->wheel[WHEEL_REAR].force.y = 0.0f;
    }
    if (k->wheel[WHEEL_FRONT].force.z < 0.0f) {
        k->wheel[WHEEL_FRONT].force.x = k->wheel[WHEEL_FRONT].force.y = 0.0f;
    }
    if (force1 > limit1) {
        fy = grip * k->wheel[WHEEL_REAR].force.y / force1;
        fx = k->wheel[WHEEL_REAR].grip_friction * surf[k->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_GRIP] *
            k->wheel[WHEEL_REAR].force.x / force1;
        c1 = b1 + RR_vec3Dot(&h, &k->side_axis) * fx;
        rhs4 = -RR_vec3Dot(&b->torque, &k->side_axis) + RR_vec3Dot(&f0, &k->side_axis) + RR_vec3Dot(&f1, &k->side_axis);
        d1 = a1;
        // Reusing drive for the 1.0f coefficients is inferred from the register the ROM uses.
        drive = 1.0f;
        det = c1 * drive - d1 * drive;
        if (det != 0.0f) {
            inv = 1.0f / det;
            k->wheel[WHEEL_FRONT].force.z = (c1 * rhs1 - rhs4) * inv;
            k->wheel[WHEEL_REAR].force.z = (rhs4 - d1 * rhs1) * inv;
            force0 = fabsf(k->wheel[WHEEL_FRONT].force.y);
            limit0 = k->wheel[WHEEL_FRONT].grip_friction *
                RR_maxF(k->wheel[WHEEL_FRONT].force.z, k->wheel[WHEEL_REAR].force.z) *
                surf[k->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_GRIP];
            if (limit0 < 0.0f) {
                limit0 = 0.0f;
            }
            if (limit0 < force0) {
                k->wheel[WHEEL_FRONT].force.y /= force0;
                k->wheel[WHEEL_FRONT].force.y *= limit0;
            }
            k->wheel[WHEEL_REAR].force.y = fy * k->wheel[WHEEL_REAR].force.z;
            k->wheel[WHEEL_REAR].force.x = fx * k->wheel[WHEEL_REAR].force.z;
        }
    } else {
        limit0 = RR_maxF(limit0,
                         k->wheel[WHEEL_FRONT].grip_friction *
                         surf[k->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_GRIP] *
                         k->wheel[WHEEL_REAR].force.z);
        if (limit0 < force0) {
            fy = k->wheel[WHEEL_FRONT].grip_friction *
                surf[k->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_GRIP] *
                k->wheel[WHEEL_FRONT].force.y / force0;
            fx = k->wheel[WHEEL_FRONT].grip_friction *
                surf[k->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_GRIP] *
                k->wheel[WHEEL_FRONT].force.x / force0;
            d1 = a1 + RR_vec3Dot(&d, &k->side_axis) * fx;
            rhs4 = -RR_vec3Dot(&b->torque, &k->side_axis) + RR_vec3Dot(&f0, &k->side_axis) + RR_vec3Dot(&f1, &k->side_axis);
            c1 = b1;
            drive = 1.0f;
            det = c1 * drive - d1 * drive;
            if (det != 0.0f) {
                inv = 1.0f / det;
                k->wheel[WHEEL_FRONT].force.z = (c1 * rhs1 - rhs4) * inv;
                k->wheel[WHEEL_REAR].force.z = (rhs4 - d1 * rhs1) * inv;
                k->wheel[WHEEL_FRONT].force.y = fy * k->wheel[WHEEL_FRONT].force.z;
                k->wheel[WHEEL_FRONT].force.x = fx * k->wheel[WHEEL_FRONT].force.z;
            }
        }
    }
    if (100000.0f < RR_vec3Length(&k->wheel[WHEEL_FRONT].force) ||
        100000.0f < RR_vec3Length(&k->wheel[WHEEL_REAR].force)) {
        Racer *racer;
        u16 flag;

        RR_vec3Zero(&k->wheel[WHEEL_FRONT].force);
        RR_vec3Zero(&k->wheel[WHEEL_REAR].force);
        flag = k->tumbling;
        racer = k->racer;
        if (flag == 0) {
            RR_racerCrashCount(racer);
            RR_bikeCrash(k);
        }
    }
    RR_vec3Add(&b->force, &lift, &b->force);
    f = -b->params.mass * RR_vec3Dot(&k->body.vel, &k->forward_axis) * tanf(k->turn_angle);
    b->force.x += f * k->level_side.x;
    b->force.y += f * k->level_side.y;
    b->force.z += f * k->level_side.z;
    k->wheel_force.x += f * k->level_side.x;
    k->wheel_force.y += f * k->level_side.y;
    k->wheel_force.z += f * k->level_side.z;
}

void RR_bikeForcesWheelie(Bike *bk) {
    Body *b = &bk->body;
    Vec3f a, c, d, tc, f, g, m;
    f32 o0, o1;
    f32 k, i, x, dc, dd, dp, y, u, e, v, det, inv, t, q;

    RR_vec3Cross(&b->torque, &bk->wheel[WHEEL_REAR].arm_next, &tc);
    RR_vec3Cross(&bk->wheel[WHEEL_REAR].arm_next, &bk->normal_axis, &a);
    RR_vec3Cross(&bk->wheel[WHEEL_REAR].arm_next, &bk->side_axis, &c);
    RR_vec3Cross(&bk->wheel[WHEEL_REAR].arm_next, &bk->forward_axis, &d);
    if (-0.3f < bk->depth[BIKE_POINT_REAR_WHEEL]) {
        k = bk->gravity_scale * RR_groundSpringForce(bk->depth[BIKE_POINT_REAR_WHEEL],
                                                     &bk->wheel[WHEEL_REAR].normal_axis, b->params.mass);
    } else {
        k = 0.0f;
    }
    RR_vec3Scale(&a, &f, k);
    RR_vec3Cross(&f, &bk->wheel[WHEEL_REAR].arm_next, &g);
    dc = RR_vec3Dot(&bk->wheel[WHEEL_REAR].arm_next, &bk->normal_axis);
    dd = RR_vec3Dot(&bk->wheel[WHEEL_REAR].arm_next, &bk->side_axis);
    RR_vec3Dot(&bk->wheel[WHEEL_REAR].arm_next, &bk->forward_axis);
    dp = RR_vec3Dot(&bk->wheel[WHEEL_REAR].arm_next, &bk->wheel[WHEEL_REAR].arm_next);
    m.z = b->params.mass / RR_bodyInertiaAbout(b, &a, 1);
    m.y = b->params.mass / RR_bodyInertiaAbout(b, &c, 1);
    i = RR_bodyInertiaAbout(b, &b->torque, 1);
    t = RR_bikeDriveForce(bk);
    bk->wheel[WHEEL_REAR].force.x += t;
    bk->wheel[WHEEL_REAR].torque = -t * bk->wheel[WHEEL_REAR].radius;
    x = RR_vec3Dot(&a, &bk->forward_axis);
    y = RR_vec3Dot(&c, &bk->forward_axis);
    u = -RR_vec3Dot(&b->torque, &bk->forward_axis) + RR_vec3Dot(&f, &bk->forward_axis);
    e = m.z * (dp - dc * dc) + 1.0f;
    q = -m.y * dc * dd;
    v = -RR_vec3Dot(&b->force, &bk->normal_axis) - b->params.mass / i * RR_vec3Dot(&tc, &bk->normal_axis) + k + b->params.mass / i * RR_vec3Dot(&g, &bk->normal_axis);
    det = x * q - y * e;
    if (det != 0.0f) {
        inv = 1.0f / det;
        bk->wheel[WHEEL_REAR].force.z = (q * u - y * v) * inv;
        bk->wheel[WHEEL_REAR].force.y = (x * v - e * u) * inv;
    } else {
        bk->wheel[WHEEL_REAR].force.z = u;
    }
    RR_bikeWheelGrip(bk, &bk->wheel[WHEEL_FRONT], &o0, &o1);
    RR_bikeWheelGrip(bk, &bk->wheel[WHEEL_REAR], &o0, &o1);
}

void RR_bikeForcesWheelie2(Bike *bk) {
    Body *b = &bk->body;
    Vec3f a, c, tc, f, g, m;
    f32 k, i, x, dc, dd, dp, y, u, e, v, det, inv, t, q;

    RR_vec3Cross(&b->torque, &bk->wheel[WHEEL_REAR].arm_next, &tc);
    RR_vec3Cross(&bk->wheel[WHEEL_REAR].arm_next, &bk->normal_axis, &a);
    RR_vec3Cross(&bk->wheel[WHEEL_REAR].arm_next, &bk->side_axis, &c);
    if (-0.3f < bk->depth[BIKE_POINT_REAR_WHEEL]) {
        k = bk->gravity_scale * RR_groundSpringForce(bk->depth[BIKE_POINT_REAR_WHEEL],
                                                     &bk->wheel[WHEEL_REAR].normal_axis, b->params.mass);
    } else {
        k = 0.0f;
    }
    RR_vec3Scale(&a, &f, k);
    RR_vec3Cross(&f, &bk->wheel[WHEEL_REAR].arm_next, &g);
    dc = RR_vec3Dot(&bk->wheel[WHEEL_REAR].arm_next, &bk->normal_axis);
    dd = RR_vec3Dot(&bk->wheel[WHEEL_REAR].arm_next, &bk->side_axis);
    RR_vec3Dot(&bk->wheel[WHEEL_REAR].arm_next, &bk->forward_axis);
    dp = RR_vec3Dot(&bk->wheel[WHEEL_REAR].arm_next, &bk->wheel[WHEEL_REAR].arm_next);
    m.z = b->params.mass / RR_bodyInertiaAbout(b, &a, 1);
    m.y = b->params.mass / RR_bodyInertiaAbout(b, &c, 1);
    i = RR_bodyInertiaAbout(b, &b->torque, 1);
    t = RR_bikeDriveForce(bk);
    bk->wheel[WHEEL_REAR].force.x += t;
    bk->wheel[WHEEL_REAR].torque = -t * bk->wheel[WHEEL_REAR].radius;
    x = RR_vec3Dot(&a, &bk->forward_axis);
    y = RR_vec3Dot(&c, &bk->forward_axis);
    u = -RR_vec3Dot(&b->torque, &bk->forward_axis) + RR_vec3Dot(&f, &bk->forward_axis);
    e = m.z * (dp - dc * dc) + 1.0f;
    q = -m.y * dc * dd;
    v = -RR_vec3Dot(&b->force, &bk->normal_axis) - b->params.mass / i * RR_vec3Dot(&tc, &bk->normal_axis) + k + b->params.mass / i * RR_vec3Dot(&g, &bk->normal_axis);
    det = x * q - y * e;
    if (det != 0.0f) {
        inv = 1.0f / det;
        bk->wheel[WHEEL_REAR].force.z = (q * u - y * v) * inv;
        bk->wheel[WHEEL_REAR].force.y = (x * v - e * u) * inv;
    } else {
        bk->wheel[WHEEL_REAR].force.z = u;
    }
}

// Contact forces with only the front wheel gripping. Solves for its normal (force.z), sideways
// (force.y) and forward (force.x) forces with Cramer's rule, then limits the forward force to what
// the drive gives.
void RR_bikeForcesStoppie(Bike *bk) {
    Body *b = &bk->body;
    Vec3f a, c, d, tc, f, g, m;
    f32 n, sum;
    f32 t, dd, k, i, x1, e, y1, q1, q3, q2, u, v, q4, inv, w, det, dp, db, dc, e2, zero;

    RR_vec3Cross(&b->torque, &bk->wheel[WHEEL_FRONT].arm_next, &tc);
    RR_vec3Cross(&bk->wheel[WHEEL_FRONT].arm_next, &bk->normal_axis, &a);
    RR_vec3Cross(&bk->wheel[WHEEL_FRONT].arm_next, &bk->side_axis, &c);
    RR_vec3Cross(&bk->wheel[WHEEL_FRONT].arm_next, &bk->forward_axis, &d);
    if (-0.3f < bk->depth[BIKE_POINT_FRONT_WHEEL]) {
        k = bk->gravity_scale * RR_groundSpringForce(bk->depth[BIKE_POINT_FRONT_WHEEL],
                                                     &bk->wheel[WHEEL_FRONT].normal_axis, bk->body.params.mass);
    } else {
        k = 0.0f;
    }
    RR_vec3Scale(&a, &f, k);
    RR_vec3Cross(&f, &bk->wheel[WHEEL_FRONT].arm_next, &g);
    dc = RR_vec3Dot(&bk->wheel[WHEEL_FRONT].arm_next, &bk->normal_axis);
    dd = RR_vec3Dot(&bk->wheel[WHEEL_FRONT].arm_next, &bk->side_axis);
    db = RR_vec3Dot(&bk->wheel[WHEEL_FRONT].arm_next, &bk->forward_axis);
    dp = RR_vec3Dot(&bk->wheel[WHEEL_FRONT].arm_next, &bk->wheel[WHEEL_FRONT].arm_next);
    m.z = b->params.mass / RR_bodyInertiaAbout(b, &a, 1);
    m.y = b->params.mass / RR_bodyInertiaAbout(b, &c, 1);
    m.x = b->params.mass / RR_bodyInertiaAbout(b, &d, 1);
    i = RR_bodyInertiaAbout(b, &b->torque, 1);
    t = RR_bikeBrakeTorque(bk) / bk->wheel[WHEEL_FRONT].radius;
    zero = 0.0f;
    x1 = RR_vec3Dot(&a, &bk->forward_axis);
    y1 = RR_vec3Dot(&c, &bk->forward_axis);
    u = -RR_vec3Dot(&b->torque, &bk->forward_axis) + RR_vec3Dot(&f, &bk->forward_axis);
    e = m.z * (dp - dc * dc) + 1.0f;
    q1 = -m.y * dc * dd;
    q2 = -m.x * dc * db;
    v = -RR_vec3Dot(&b->force, &bk->normal_axis) - b->params.mass / i * RR_vec3Dot(&tc, &bk->normal_axis) + k + b->params.mass / i * RR_vec3Dot(&g, &bk->normal_axis);
    q4 = -m.z * db * dc;
    q3 = -m.y * db * dd;
    e2 = m.x * (dp - db * db) + 1.0f;
    w = -RR_vec3Dot(&b->force, &bk->forward_axis) - b->params.mass / i * RR_vec3Dot(&tc, &bk->forward_axis) + b->params.mass / i * RR_vec3Dot(&g, &bk->forward_axis);
    det = x1 * (q3 * q2 - q1 * e2) + e * (y1 * e2 - q3 * zero) + q4 * (q1 * zero - y1 * q2);
    if (det != 0.0f) {
        inv = 1.0f / det;
        sum = u * (q3 * q2 - q1 * e2);
        sum += v * (y1 * e2 - q3 * zero);
        sum += w * (q1 * zero - y1 * q2);
        n = sum;
        n *= inv;
        bk->wheel[WHEEL_FRONT].force.z = n;
        bk->wheel[WHEEL_FRONT].force.y = (u * (e * e2 - q2 * q4) + v * (q4 * zero - x1 * e2) +
                                          w * (x1 * q2 - e * zero)) * inv;
        bk->wheel[WHEEL_FRONT].force.x = (u * (q1 * q4 - e * q3) + v * (x1 * q3 - y1 * q4) +
                                          w * (e * y1 - x1 * q1)) * inv;
    } else {
        bk->wheel[WHEEL_FRONT].force.z = v;
        bk->wheel[WHEEL_FRONT].force.x = bk->wheel[WHEEL_FRONT].force.y = 0.0f;
    }
    if (t < bk->wheel[WHEEL_FRONT].force.x) {
        bk->wheel[WHEEL_FRONT].force.x = t;
    } else if (bk->wheel[WHEEL_FRONT].force.x < -t) {
        bk->wheel[WHEEL_FRONT].force.x = -t;
    }
    bk->wheel[WHEEL_FRONT].torque = bk->wheel[WHEEL_FRONT].force.x * bk->wheel[WHEEL_FRONT].radius;
}

void RR_bikeForcesAir(Bike *k) {
}

void RR_bikeForcesSliding(Bike *k) {
    Body *b = &k->body;
    Vec3f a, c, q0, q1, u0, u1, f1, f0;
    f32 k0, k1, rhs, e0, e1, x, y, z, w, det, inv, s;

    RR_vec3Cross(&k->wheel[WHEEL_FRONT].arm_next, &k->normal_axis, &a);
    RR_vec3Cross(&k->wheel[WHEEL_REAR].arm_next, &k->normal_axis, &c);
    if (-0.3f < k->depth[BIKE_POINT_FRONT_WHEEL]) {
        k0 = k->gravity_scale * RR_groundSpringForce(k->depth[BIKE_POINT_FRONT_WHEEL],
                                                     &k->wheel[WHEEL_FRONT].normal_axis, k->body.params.mass);
    } else {
        k0 = 0.0f;
    }
    if (-0.3f < k->depth[BIKE_POINT_REAR_WHEEL]) {
        k1 = k->gravity_scale * RR_groundSpringForce(k->depth[BIKE_POINT_REAR_WHEEL], &k->wheel[WHEEL_REAR].normal_axis,
                                                     b->params.mass);
    } else {
        k1 = 0.0f;
    }
    RR_vec3Scale(&a, &f0, k0);
    RR_vec3Scale(&c, &f1, k1);
    u0.x = k->wheel[WHEEL_FRONT].vel_next.x - k->wheel[WHEEL_FRONT].omega * k->speed_scale *
        k->wheel[WHEEL_FRONT].radius * k->forward_axis.x;
    u0.y = k->wheel[WHEEL_FRONT].vel_next.y - k->wheel[WHEEL_FRONT].omega * k->speed_scale *
        k->wheel[WHEEL_FRONT].radius * k->forward_axis.y;
    u0.z = k->wheel[WHEEL_FRONT].vel_next.z - k->wheel[WHEEL_FRONT].omega * k->speed_scale *
        k->wheel[WHEEL_FRONT].radius * k->forward_axis.z;
    RR_vec3Reject(&u0, &k->normal_axis, &u0);
    RR_vec3Normalize(&u0);
    RR_vec3Cross(&k->wheel[WHEEL_FRONT].arm_next, &u0, &q0);
    u1.x = k->wheel[WHEEL_REAR].vel_next.x - k->wheel[WHEEL_REAR].omega * k->speed_scale * k->wheel[WHEEL_REAR].radius *
        k->forward_axis.x;
    u1.y = k->wheel[WHEEL_REAR].vel_next.y - k->wheel[WHEEL_REAR].omega * k->speed_scale * k->wheel[WHEEL_REAR].radius *
        k->forward_axis.y;
    u1.z = k->wheel[WHEEL_REAR].vel_next.z - k->wheel[WHEEL_REAR].omega * k->speed_scale * k->wheel[WHEEL_REAR].radius *
        k->forward_axis.z;
    RR_vec3Reject(&u1, &k->normal_axis, &u1);
    RR_vec3Normalize(&u1);
    RR_vec3Cross(&k->wheel[WHEEL_REAR].arm_next, &u1, &q1);
    rhs = -RR_vec3Dot(&b->force, &k->normal_axis) + k1 + k0;
    e0 = RR_vec3Dot(&a, &k->side_axis) -
        g_surface_props[k->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_SLIDE] *
        k->wheel[WHEEL_FRONT].slide_friction * RR_vec3Dot(&q0, &k->side_axis);
    e1 = RR_vec3Dot(&c, &k->side_axis) -
        g_surface_props[k->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_SLIDE] *
        k->wheel[WHEEL_REAR].slide_friction * RR_vec3Dot(&q1, &k->side_axis);
    x = RR_vec3Dot(&b->torque, &k->side_axis);
    y = RR_vec3Dot(&f1, &k->side_axis);
    z = RR_vec3Dot(&f0, &k->side_axis);
    w = -x + y + z;
    det = e1 - e0;
    if (det != 0.0f) {
        inv = 1.0f / det;
        k->wheel[WHEEL_FRONT].force.z = (e1 * rhs - w) * inv;
        k->wheel[WHEEL_REAR].force.z = (w - e0 * rhs) * inv;
        if (100000.0f < fabsf(k->wheel[WHEEL_FRONT].force.z)) {
            k->wheel[WHEEL_FRONT].force.z = 100000.0f;
        }
        if (100000.0f < fabsf(k->wheel[WHEEL_REAR].force.z)) {
            k->wheel[WHEEL_REAR].force.z = 100000.0f;
        }
        w = g_surface_props[k->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_SLIDE] *
            k->wheel[WHEEL_FRONT].slide_friction * k->wheel[WHEEL_FRONT].force.z;
        if (k->obj[BIKE_POINT_FRONT_WHEEL].surface != k->prev_surface[BIKE_POINT_FRONT_WHEEL]) {
            s = fabsf(RR_vec3Dot(&k->wheel[WHEEL_FRONT].vel_next, &k->side_axis));
            if (0.0f < s) {
                s /= k->wheel[WHEEL_FRONT].speed_next;
            }
            if (RR_rand01() < s) {
                if (b->speed < 10.0f) {
                    s *= b->speed * 0.1f;
                }
                w *= s * 10.0f;
            }
        }
        w = -w;
        k->wheel[WHEEL_FRONT].force.x += w * RR_vec3Dot(&u0, &k->forward_axis);
        w *= RR_vec3Dot(&u0, &k->side_axis);
        k->wheel[WHEEL_FRONT].force.y += w;
        w = g_surface_props[k->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_SLIDE] *
            k->wheel[WHEEL_REAR].slide_friction * k->wheel[WHEEL_REAR].force.z;
        if (k->obj[BIKE_POINT_REAR_WHEEL].surface != k->prev_surface[BIKE_POINT_REAR_WHEEL]) {
            s = fabsf(RR_vec3Dot(&k->wheel[WHEEL_REAR].vel_next, &k->side_axis));
            if (0.0f < s) {
                s /= k->wheel[WHEEL_REAR].speed_next;
            }
            if (RR_rand01() < s) {
                if (b->speed < 10.0f) {
                    s *= b->speed * 0.1f;
                }
                w *= s * 10.0f;
            }
        }
        w = -w;
        k->wheel[WHEEL_REAR].force.x += w * RR_vec3Dot(&u1, &k->forward_axis);
        w *= RR_vec3Dot(&u1, &k->side_axis);
        k->wheel[WHEEL_REAR].force.y += w;
    } else {
        k->wheel[WHEEL_REAR].force.z = k->wheel[WHEEL_FRONT].force.z = rhs * 0.5f;
    }
}

void RR_bikeForcesRearSlide(Bike *k) {
    Body *b = &k->body;
    Vec3f a, c, d, e, q1, u1, f1, f0;
    f32 k0, k1, drive, a1, a2, b1, rhs1, rhs2, b2, c1, c2, rhs3, det, inv, n;

    RR_vec3Cross(&k->wheel[WHEEL_FRONT].arm_next, &k->normal_axis, &a);
    RR_vec3Cross(&k->wheel[WHEEL_FRONT].arm_next, &k->side_axis, &c);
    RR_vec3Cross(&k->wheel[WHEEL_FRONT].arm_next, &k->forward_axis, &d);
    drive = RR_bikeBrakeTorque(k) / k->wheel[WHEEL_FRONT].radius;
    k->wheel[WHEEL_FRONT].force.x -= drive;
    k->wheel[WHEEL_FRONT].torque = -drive * k->wheel[WHEEL_FRONT].radius;
    RR_vec3Cross(&k->wheel[WHEEL_REAR].arm_next, &k->normal_axis, &e);
    if (-0.3f < k->depth[BIKE_POINT_FRONT_WHEEL]) {
        k0 = k->gravity_scale * RR_groundSpringForce(k->depth[BIKE_POINT_FRONT_WHEEL],
                                                     &k->wheel[WHEEL_FRONT].normal_axis, k->body.params.mass);
    } else {
        k0 = 0.0f;
    }
    if (-0.3f < k->depth[BIKE_POINT_REAR_WHEEL]) {
        k1 = k->gravity_scale * RR_groundSpringForce(k->depth[BIKE_POINT_REAR_WHEEL], &k->wheel[WHEEL_REAR].normal_axis,
                                                     b->params.mass);
    } else {
        k1 = 0.0f;
    }
    RR_vec3Scale(&a, &f0, k0);
    RR_vec3Scale(&e, &f1, k1);
    u1.x = k->wheel[WHEEL_REAR].vel_next.x - k->wheel[WHEEL_REAR].omega * k->wheel[WHEEL_REAR].radius * k->speed_scale *
        k->forward_axis.x;
    u1.y = k->wheel[WHEEL_REAR].vel_next.y - k->wheel[WHEEL_REAR].omega * k->wheel[WHEEL_REAR].radius * k->speed_scale *
        k->forward_axis.y;
    u1.z = k->wheel[WHEEL_REAR].vel_next.z - k->wheel[WHEEL_REAR].omega * k->wheel[WHEEL_REAR].radius * k->speed_scale *
        k->forward_axis.z;
    RR_vec3Reject(&u1, &k->normal_axis, &u1);
    RR_vec3Normalize(&u1);
    RR_vec3Cross(&k->wheel[WHEEL_REAR].arm_next, &u1, &q1);
    rhs1 = -RR_vec3Dot(&b->force, &k->normal_axis) + k1 + k0;
    a1 = RR_vec3Dot(&a, &k->side_axis);
    b1 = RR_vec3Dot(&e, &k->side_axis) -
        g_surface_props[k->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_SLIDE] *
        k->wheel[WHEEL_REAR].slide_friction * RR_vec3Dot(&q1, &k->side_axis);
    rhs2 = -RR_vec3Dot(&b->torque, &k->side_axis) - k->wheel[WHEEL_FRONT].force.x * RR_vec3Dot(&d, &k->side_axis) +
        RR_vec3Dot(&f1, &k->side_axis) + RR_vec3Dot(&f0, &k->side_axis);
    a2 = RR_vec3Dot(&a, &k->forward_axis);
    b2 = RR_vec3Dot(&e, &k->forward_axis) -
        g_surface_props[k->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_SLIDE] *
        k->wheel[WHEEL_REAR].slide_friction * RR_vec3Dot(&q1, &k->forward_axis);
    c2 = RR_vec3Dot(&c, &k->forward_axis);
    rhs3 = -RR_vec3Dot(&b->torque, &k->forward_axis) - k->wheel[WHEEL_FRONT].force.x *
        RR_vec3Dot(&d, &k->forward_axis) + RR_vec3Dot(&f1, &k->forward_axis) + RR_vec3Dot(&f0, &k->forward_axis);
    c1 = 0.0f;
    det = b2 * c1 - b1 * c2 + a1 * c2 - a2 * c1;
    if (det != 0.0f) {
        inv = 1.0f / det;
        k->wheel[WHEEL_FRONT].force.z = (rhs1 * (b2 * c1 - b1 * c2) + rhs2 * c2 - rhs3 * c1) * inv;
        k->wheel[WHEEL_REAR].force.z = (rhs1 * a1 * c2 - rhs1 * c1 * a2 - rhs2 * c2 + rhs3 * c1) * inv;
        k->wheel[WHEEL_FRONT].force.y = (rhs1 * (b1 * a2 - a1 * b2) + rhs2 * (b2 - a2) + rhs3 * (a1 - b1)) * inv;
        n = g_surface_props[k->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_SLIDE] *
            k->wheel[WHEEL_REAR].slide_friction * k->wheel[WHEEL_REAR].force.z;
        k0 = fabsf(RR_vec3Dot(&k->wheel[WHEEL_REAR].vel_next, &k->side_axis));
        if (0.0f < k0) {
            k0 /= k->wheel[WHEEL_REAR].speed_next;
        }
        if (RR_rand01() < k0) {
            if (b->speed < 10.0f) {
                k0 *= b->speed * 0.1f;
            }
            n *= k0 * 10.0f;
        }
        n = -n;
        k->wheel[WHEEL_REAR].force.x += n * RR_vec3Dot(&u1, &k->forward_axis);
        n *= RR_vec3Dot(&u1, &k->side_axis);
        k->wheel[WHEEL_REAR].force.y += n;
    } else {
        k->wheel[WHEEL_FRONT].force.y = 0.0f;
        k->wheel[WHEEL_REAR].force.z = k->wheel[WHEEL_FRONT].force.z = rhs1 * 0.5f;
    }
}

void RR_bikeForcesFrontSlide(Bike *k) {
    Body *b = &k->body;
    Vec3f a, c, d, e, q0, u0, f1, f0;
    f32 k0, k1, drive, a1, a2, b1, rhs1, rhs2, b2, c1, c2, rhs3, det, inv, n;

    RR_vec3Cross(&k->wheel[WHEEL_REAR].arm_next, &k->normal_axis, &a);
    RR_vec3Cross(&k->wheel[WHEEL_REAR].arm_next, &k->side_axis, &c);
    RR_vec3Cross(&k->wheel[WHEEL_REAR].arm_next, &k->forward_axis, &d);
    drive = RR_bikeDriveForce(k);
    k->wheel[WHEEL_REAR].force.x += drive;
    k->wheel[WHEEL_REAR].torque = -drive * k->wheel[WHEEL_REAR].radius;
    RR_vec3Cross(&k->wheel[WHEEL_FRONT].arm_next, &k->normal_axis, &e);
    if (-0.3f < k->depth[BIKE_POINT_FRONT_WHEEL]) {
        k0 = k->gravity_scale * RR_groundSpringForce(k->depth[BIKE_POINT_FRONT_WHEEL],
                                                     &k->wheel[WHEEL_FRONT].normal_axis, k->body.params.mass);
    } else {
        k0 = 0.0f;
    }
    if (k0 < 0.0f && 0.0f < k->wheelie_timer) {
        k0 = 0.0f;
    }
    if (-0.3f < k->depth[BIKE_POINT_REAR_WHEEL]) {
        k1 = k->gravity_scale * RR_groundSpringForce(k->depth[BIKE_POINT_REAR_WHEEL], &k->wheel[WHEEL_REAR].normal_axis,
                                                     b->params.mass);
    } else {
        k1 = 0.0f;
    }
    RR_vec3Scale(&e, &f0, k0);
    RR_vec3Scale(&a, &f1, k1);
    u0.x = k->wheel[WHEEL_FRONT].vel_next.x - k->wheel[WHEEL_FRONT].omega * k->speed_scale *
        k->wheel[WHEEL_FRONT].radius * k->forward_axis.x;
    u0.y = k->wheel[WHEEL_FRONT].vel_next.y - k->wheel[WHEEL_FRONT].omega * k->speed_scale *
        k->wheel[WHEEL_FRONT].radius * k->forward_axis.y;
    u0.z = k->wheel[WHEEL_FRONT].vel_next.z - k->wheel[WHEEL_FRONT].omega * k->speed_scale *
        k->wheel[WHEEL_FRONT].radius * k->forward_axis.z;
    RR_vec3Reject(&u0, &k->normal_axis, &u0);
    RR_vec3Normalize(&u0);
    RR_vec3Cross(&k->wheel[WHEEL_FRONT].arm_next, &u0, &q0);
    rhs1 = -RR_vec3Dot(&b->force, &k->normal_axis) + k1 + k0;
    a1 = RR_vec3Dot(&a, &k->side_axis);
    b1 = RR_vec3Dot(&e, &k->side_axis) -
        g_surface_props[k->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_SLIDE] *
        k->wheel[WHEEL_FRONT].slide_friction * RR_vec3Dot(&q0, &k->side_axis);
    rhs2 = -RR_vec3Dot(&b->torque, &k->side_axis) - k->wheel[WHEEL_REAR].force.x * RR_vec3Dot(&d, &k->side_axis) +
        RR_vec3Dot(&f1, &k->side_axis) + RR_vec3Dot(&f0, &k->side_axis);
    a2 = RR_vec3Dot(&a, &k->forward_axis);
    b2 = RR_vec3Dot(&e, &k->forward_axis) -
        g_surface_props[k->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_SLIDE] *
        k->wheel[WHEEL_FRONT].slide_friction * RR_vec3Dot(&q0, &k->forward_axis);
    c2 = RR_vec3Dot(&c, &k->forward_axis);
    rhs3 = -RR_vec3Dot(&b->torque, &k->forward_axis) - k->wheel[WHEEL_REAR].force.x * RR_vec3Dot(&d, &k->forward_axis) +
        RR_vec3Dot(&f1, &k->forward_axis) + RR_vec3Dot(&f0, &k->forward_axis);
    c1 = 0.0f;
    det = b2 * c1 - b1 * c2 + a1 * c2 - a2 * c1;
    if (det != 0.0f) {
        inv = 1.0f / det;
        k->wheel[WHEEL_REAR].force.z = (rhs1 * (b2 * c1 - b1 * c2) + rhs2 * c2 - rhs3 * c1) * inv;
        k->wheel[WHEEL_FRONT].force.z = (rhs1 * a1 * c2 - rhs1 * c1 * a2 - rhs2 * c2 + rhs3 * c1) * inv;
        k->wheel[WHEEL_REAR].force.y = (rhs1 * (b1 * a2 - a1 * b2) + rhs2 * (b2 - a2) + rhs3 * (a1 - b1)) * inv;
        n = g_surface_props[k->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_SLIDE] *
            k->wheel[WHEEL_FRONT].slide_friction * k->wheel[WHEEL_FRONT].force.z;
        k1 = fabsf(RR_vec3Dot(&k->wheel[WHEEL_FRONT].vel_next, &k->side_axis));
        if (0.0f < k1) {
            k1 /= k->wheel[WHEEL_FRONT].speed_next;
        }
        if (RR_rand01() < k1) {
            if (b->speed < 10.0f) {
                k1 *= b->speed * 0.1f;
            }
            n *= k1 * 10.0f;
        }
        n = -n;
        k->wheel[WHEEL_FRONT].force.x += n * RR_vec3Dot(&u0, &k->forward_axis);
        n *= RR_vec3Dot(&u0, &k->side_axis);
        k->wheel[WHEEL_FRONT].force.y += n;
    } else {
        k->wheel[WHEEL_FRONT].force.y = 0.0f;
        k->wheel[WHEEL_FRONT].force.z = k->wheel[WHEEL_REAR].force.z = rhs1 * 0.5f;
    }
}

void RR_bikeForcesStoppieSlide(Bike *bk) {
    Body *b = &bk->body;
    Vec3f a, c, d, dir, e, f, g;
    f32 k, d0, d1, m, i1, den, v, e0, e1, e2, fr;

    RR_vec3Cross(&b->torque, &bk->wheel[WHEEL_FRONT].arm_next, &c);
    RR_vec3Cross(&bk->wheel[WHEEL_FRONT].arm_next, &bk->normal_axis, &a);
    if (-0.3f < bk->depth[BIKE_POINT_FRONT_WHEEL]) {
        k = bk->gravity_scale * RR_groundSpringForce(bk->depth[BIKE_POINT_FRONT_WHEEL],
                                                     &bk->wheel[WHEEL_FRONT].normal_axis, b->params.mass);
    } else {
        k = 0.0f;
    }
    RR_vec3Scale(&a, &f, k);
    RR_vec3Cross(&f, &bk->wheel[WHEEL_FRONT].arm_next, &g);
    d0 = RR_vec3Dot(&bk->wheel[WHEEL_FRONT].arm_next, &bk->normal_axis);
    d1 = RR_vec3Dot(&bk->wheel[WHEEL_FRONT].arm_next, &bk->wheel[WHEEL_FRONT].arm_next);
    e.z = b->params.mass / RR_bodyInertiaAbout(b, &a, 1);
    i1 = RR_bodyInertiaAbout(b, &b->torque, 1);
    den = e.z * (d1 - d0 * d0) + 1.0f;
    e0 = RR_vec3Dot(&b->force, &bk->normal_axis);
    e1 = RR_vec3Dot(&c, &bk->normal_axis);
    e2 = RR_vec3Dot(&g, &bk->normal_axis);
    m = b->params.mass / i1;
    v = -e0 - m * e1 + k + m * e2;
    if (den != 0.0f) {
        bk->wheel[WHEEL_FRONT].force.z = v / den;
    } else {
        bk->wheel[WHEEL_FRONT].force.z = v;
    }
    fr = g_surface_props[bk->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_SLIDE] *
        bk->wheel[WHEEL_FRONT].slide_friction * bk->wheel[WHEEL_FRONT].force.z;
    RR_vec3Cross(&b->ang_vel, &bk->wheel[WHEEL_FRONT].arm, &d);
    RR_vec3Add(&d, &b->vel_next, &dir);
    RR_vec3Normalize(&dir);
    fr = -fr;
    bk->wheel[WHEEL_FRONT].force.x += fr * RR_vec3Dot(&dir, &bk->forward_axis);
    bk->wheel[WHEEL_FRONT].force.y += fr * RR_vec3Dot(&dir, &bk->side_axis);
    bk->wheel[WHEEL_FRONT].torque = bk->wheel[WHEEL_FRONT].force.x * bk->wheel[WHEEL_FRONT].radius;
}

void RR_bikeForcesWheelieSlide(Bike *bk) {
    Body *b = &bk->body;
    Vec3f a, c, d, dir, e, f, g;
    f32 k, d0, d1, m, i1, den, v, e0, e1, e2, fr;

    RR_vec3Cross(&b->torque, &bk->wheel[WHEEL_REAR].arm_next, &c);
    RR_vec3Cross(&bk->wheel[WHEEL_REAR].arm_next, &bk->normal_axis, &a);
    if (-0.3f < bk->depth[BIKE_POINT_REAR_WHEEL]) {
        k = bk->gravity_scale * RR_groundSpringForce(bk->depth[BIKE_POINT_REAR_WHEEL],
                                                     &bk->wheel[WHEEL_REAR].normal_axis, b->params.mass);
    } else {
        k = 0.0f;
    }
    RR_vec3Scale(&a, &f, k);
    RR_vec3Cross(&f, &bk->wheel[WHEEL_REAR].arm_next, &g);
    d0 = RR_vec3Dot(&bk->wheel[WHEEL_REAR].arm_next, &bk->normal_axis);
    d1 = RR_vec3Dot(&bk->wheel[WHEEL_REAR].arm_next, &bk->wheel[WHEEL_REAR].arm_next);
    e.z = b->params.mass / RR_bodyInertiaAbout(b, &a, 1);
    i1 = RR_bodyInertiaAbout(b, &b->torque, 1);
    den = e.z * (d1 - d0 * d0) + 1.0f;
    e0 = RR_vec3Dot(&b->force, &bk->normal_axis);
    e1 = RR_vec3Dot(&c, &bk->normal_axis);
    e2 = RR_vec3Dot(&g, &bk->normal_axis);
    m = b->params.mass / i1;
    v = -e0 - m * e1 + k + m * e2;
    if (den != 0.0f) {
        bk->wheel[WHEEL_REAR].force.z = v / den;
    } else {
        bk->wheel[WHEEL_REAR].force.z = v;
    }
    fr = g_surface_props[bk->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_SLIDE] *
        bk->wheel[WHEEL_REAR].slide_friction * bk->wheel[WHEEL_REAR].force.z;
    RR_vec3Cross(&b->ang_vel, &bk->wheel[WHEEL_REAR].arm, &d);
    RR_vec3Add(&d, &b->vel_next, &dir);
    RR_vec3Normalize(&dir);
    fr = -fr;
    bk->wheel[WHEEL_REAR].force.x += fr * RR_vec3Dot(&dir, &bk->forward_axis);
    bk->wheel[WHEEL_REAR].force.y += fr * RR_vec3Dot(&dir, &bk->side_axis);
    // The front wheel's radius in the ROM too.
    bk->wheel[WHEEL_REAR].torque = bk->wheel[WHEEL_REAR].force.x * bk->wheel[WHEEL_FRONT].radius;
}

void RR_bikeForcesStopped(Bike *k) {
    Body *b = &k->body;
    Vec3f c0, c1, s;
    f32 fn, d0, d1, dt, den, inv, t0, t1, drive, f, g;

    RR_vec3Scale(&k->side_axis, &s, 100.0f);
    RR_vec3Add(&b->torque, &s, &b->torque);
    RR_vec3Cross(&k->wheel[WHEEL_FRONT].arm_next, &k->normal_axis, &c0);
    RR_vec3Cross(&k->wheel[WHEEL_REAR].arm_next, &k->normal_axis, &c1);
    fn = -RR_vec3Dot(&b->force, &k->normal_axis);
    d0 = RR_vec3Dot(&c0, &k->side_axis);
    d1 = RR_vec3Dot(&c1, &k->side_axis);
    dt = -RR_vec3Dot(&b->torque, &k->side_axis);
    den = d1 - d0;
    if (den != 0.0f) {
        inv = 1.0f / den;
        k->wheel[WHEEL_FRONT].force.z = (d1 * fn - dt) * inv;
        k->wheel[WHEEL_REAR].force.z = (dt - d0 * fn) * inv;
    }
    drive = RR_bikeBrakeTorque(k);
    t0 = drive / k->wheel[WHEEL_FRONT].radius;
    if (g_surface_props[k->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_GRIP] *
        k->wheel[WHEEL_FRONT].grip_friction * k->wheel[WHEEL_FRONT].force.z < t0 || k->wheel[WHEEL_FRONT].jammed) {
        t0 = g_surface_props[k->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_SLIDE] *
            k->wheel[WHEEL_FRONT].grip_friction * k->wheel[WHEEL_FRONT].force.z;
        k->wheel[WHEEL_FRONT].new_state = WHEEL_STATE_SLIDING;
    }
    t1 = RR_bikeDriveForce(k);
    f = g_surface_props[k->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_GRIP] *
        k->wheel[WHEEL_REAR].grip_friction * k->wheel[WHEEL_REAR].force.z;
    if (f < t1) {
        t1 = f;
        k->wheel[WHEEL_REAR].new_state = WHEEL_STATE_SLIDING;
    }
    if (t1 <= t0) {
        k->wheel[WHEEL_FRONT].new_state = WHEEL_STATE_STOPPED;
        k->wheel[WHEEL_REAR].new_state = WHEEL_STATE_STOPPED;
        RR_vec3Zero(&b->force);
        RR_vec3Zero(&b->torque);
        RR_vec3Zero(&k->wheel[WHEEL_FRONT].force);
        RR_vec3Zero(&k->wheel[WHEEL_REAR].force);
    } else {
        RR_vec3Zero(&k->wheel[WHEEL_FRONT].force);
        RR_vec3Zero(&k->wheel[WHEEL_REAR].force);
        g = RR_vec3Dot(&b->force, &k->forward_axis) + t1 - t0;
        b->force.x = g * k->forward_axis.x;
        b->force.y = g * k->forward_axis.y;
        b->force.z = g * k->forward_axis.z;
        k->wheel[WHEEL_FRONT].new_state = WHEEL_STATE_ROLLING;
        k->wheel[WHEEL_REAR].new_state = WHEEL_STATE_ROLLING;
        RR_vec3Scale(&k->forward_axis, &b->vel, 1.0f);
        RR_vec3Copy(&b->vel, &b->vel_next);
        RR_vec3Copy(&b->vel, &k->wheel[WHEEL_FRONT].vel);
        RR_vec3Copy(&b->vel, &k->wheel[WHEEL_FRONT].vel_next);
        RR_vec3Copy(&b->vel, &k->wheel[WHEEL_REAR].vel);
        RR_vec3Copy(&b->vel, &k->wheel[WHEEL_REAR].vel_next);
        b->speed = 1.0f;
        b->speed_next = 1.0f;
        k->wheel[WHEEL_FRONT].speed_next = 1.0f;
        k->wheel[WHEEL_REAR].speed_next = 1.0f;
        k->body.flags &= ~BODY_FLAG_AT_REST;
        k->wheel[WHEEL_FRONT].omega = 1.0f / (k->wheel[WHEEL_FRONT].radius * k->speed_scale);
        k->wheel[WHEEL_REAR].omega = 1.0f / (k->wheel[WHEEL_REAR].radius * k->speed_scale);
    }
}

// Contact forces with both wheels on the ground. Solves for the two normal forces and the front
// wheel's forward and sideways forces, then adds friction. If brake_timer is 0 the front wheel gets no
// forward force.
void RR_bikeForcesBurnout(Bike *k) {
    Body *b = &k->body;
    Vec3f tc, a, d, c, q1, h, u1, u0, t0, t1, s, f0, f1;
    f32 k0, k1, pull;

    pull = b->params.mass * g_physics.gravity;
    pull *= __sinf(b->euler.x);
    RR_vec3Scale(&k->side_axis, &s, pull);
    RR_vec3Add(&b->force, &s, &b->force);
    RR_vec3Cross(&k->wheel[WHEEL_FRONT].arm_next, &k->normal_axis, &a);
    RR_vec3Cross(&k->wheel[WHEEL_FRONT].arm_next, &k->forward_axis, &d);
    RR_vec3Cross(&k->wheel[WHEEL_REAR].arm_next, &k->normal_axis, &c);
    if (-0.3f < k->depth[BIKE_POINT_FRONT_WHEEL]) {
        k0 = k->gravity_scale * RR_groundSpringForce(k->depth[BIKE_POINT_FRONT_WHEEL],
                                                     &k->wheel[WHEEL_FRONT].normal_axis, k->body.params.mass);
    } else {
        k0 = 0.0f;
    }
    if (-0.3f < k->depth[BIKE_POINT_REAR_WHEEL]) {
        k1 = k->gravity_scale * RR_groundSpringForce(k->depth[BIKE_POINT_REAR_WHEEL], &k->wheel[WHEEL_REAR].normal_axis,
                                                     b->params.mass);
    } else {
        k1 = 0.0f;
    }
    RR_vec3Scale(&a, &f0, k0);
    RR_vec3Scale(&c, &f1, k1);
    u0.x = k->wheel[WHEEL_FRONT].vel_next.x;
    u0.y = k->wheel[WHEEL_FRONT].vel_next.y;
    u0.z = k->wheel[WHEEL_FRONT].vel_next.z;
    RR_vec3Reject(&u0, &k->normal_axis, &u0);
    RR_vec3Normalize(&u0);
    RR_vec3Scale(&u0, &t0, -g_surface_props[k->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_SLIDE] *
                 k->wheel[WHEEL_FRONT].slide_friction);
    u1.x = k->wheel[WHEEL_REAR].vel_next.x - k->wheel[WHEEL_REAR].omega * k->wheel[WHEEL_REAR].radius * k->speed_scale *
        k->forward_axis.x;
    u1.y = k->wheel[WHEEL_REAR].vel_next.y - k->wheel[WHEEL_REAR].omega * k->wheel[WHEEL_REAR].radius * k->speed_scale *
        k->forward_axis.y;
    u1.z = k->wheel[WHEEL_REAR].vel_next.z - k->wheel[WHEEL_REAR].omega * k->wheel[WHEEL_REAR].radius * k->speed_scale *
        k->forward_axis.z;
    RR_vec3Reject(&u1, &k->normal_axis, &u1);
    RR_vec3Normalize(&u1);
    RR_vec3Scale(&u1, &t1, -g_surface_props[k->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_SLIDE] *
                 k->wheel[WHEEL_REAR].slide_friction);
    RR_vec3Cross(&k->wheel[WHEEL_REAR].arm_next, &t1, &q1);
    {
        f32 a1, b1, tx, e, c1, rhs1, rhs3;
        f32 w, im, dd, db, g, q, rhs2, rhs4, det, inv;

        rhs1 = -RR_vec3Dot(&b->force, &k->normal_axis) + k1 + k0;
        a1 = RR_vec3Dot(&a, &k->side_axis);
        b1 = RR_vec3Dot(&c, &k->side_axis) + RR_vec3Dot(&q1, &k->side_axis);
        c1 = RR_vec3Dot(&d, &k->side_axis);
        rhs2 = -RR_vec3Dot(&b->torque, &k->side_axis) + RR_vec3Dot(&f1, &k->side_axis) + RR_vec3Dot(&f0, &k->side_axis);
        w = RR_vec3Dot(&b->ang_vel, &k->normal_axis);
        w *= w;
        tx = RR_vec3Dot(&t1, &k->forward_axis);
        rhs3 = -RR_vec3Dot(&b->force, &k->forward_axis) + b->params.mass * 0.5f * k->params.wheelbase * w + RR_vec3Dot(&f1, &k->forward_axis) + RR_vec3Dot(&f0, &k->forward_axis);
        RR_vec3Cross(&q1, &k->wheel[WHEEL_FRONT].arm_next, &h);
        im = b->params.mass * b->params.inv_inertia.z;
        dd = RR_vec3Dot(&k->wheel[WHEEL_FRONT].arm_next, &k->side_axis);
        db = RR_vec3Dot(&k->wheel[WHEEL_FRONT].arm_next, &k->forward_axis);
        RR_vec3Cross(&b->torque, &k->wheel[WHEEL_FRONT].arm_next, &tc);
        g = RR_vec3Dot(&t1, &k->side_axis) * 1.5f + im * RR_vec3Dot(&h, &k->side_axis);
        e = im * (RR_vec3Dot(&k->wheel[WHEEL_FRONT].arm_next, &k->wheel[WHEEL_FRONT].arm_next) - dd * dd) + 1.0f;
        q = im * dd * db;
        rhs4 = -RR_vec3Dot(&b->force, &k->side_axis) - im * RR_vec3Dot(&tc, &k->side_axis);
        det = c1 * tx + a1 - b1;
        if (det != 0.0f) {
            inv = 1.0f / det;
            k->wheel[WHEEL_FRONT].force.z = (rhs1 * c1 * tx - c1 * rhs3 + rhs2 - rhs1 * b1) * inv;
            k->wheel[WHEEL_REAR].force.z = (a1 * rhs1 - rhs2 + c1 * rhs3) * inv;
            // The two c1 * rhs3 * g terms cancel; the ROM computes both.
            k->wheel[WHEEL_FRONT].force.y = (a1 * rhs1 * tx * q - a1 * rhs1 * g - rhs2 * tx * q + rhs2 * g +
                                             c1 * rhs3 * g - c1 * rhs3 * g - rhs3 * a1 * q - rhs4 * b1 +
                                             rhs4 * c1 * tx + rhs4 * a1) / e * inv;
            k->wheel[WHEEL_FRONT].force.x = (rhs2 * tx - rhs3 * b1 + rhs3 * a1 - a1 * rhs1 * tx) * inv;
            k->wheel[WHEEL_FRONT].force.x += k->wheel[WHEEL_FRONT].force.z * RR_vec3Dot(&t0, &k->forward_axis);
            k->wheel[WHEEL_FRONT].force.y += k->wheel[WHEEL_FRONT].force.z * RR_vec3Dot(&t0, &k->side_axis);
            if (k->brake_timer == 0.0f) {
                k->wheel[WHEEL_FRONT].force.x = 0.0f;
                k->wheel[WHEEL_FRONT].new_state = WHEEL_STATE_ROLLING;
            }
            if (100000.0f < fabsf(k->wheel[WHEEL_FRONT].force.z)) {
                k->wheel[WHEEL_FRONT].force.z = 100000.0f;
            }
            if (100000.0f < fabsf(k->wheel[WHEEL_REAR].force.z)) {
                k->wheel[WHEEL_REAR].force.z = 100000.0f;
            }
            k->wheel[WHEEL_REAR].force.x += k->wheel[WHEEL_REAR].force.z * RR_vec3Dot(&t1, &k->forward_axis);
            k->wheel[WHEEL_REAR].force.y += k->wheel[WHEEL_REAR].force.z * 1.5f * RR_vec3Dot(&t1, &k->side_axis);
        } else {
            k->wheel[WHEEL_REAR].force.z = k->wheel[WHEEL_FRONT].force.z = rhs1 * 0.5f;
        }
    }
}

f32 RR_groundSpringForce(f32 x, Vec3f *v, f32 mass) {
    f32 k = g_physics.gravity * 0.06667f;

    if (0.15f < x) {
        x = 0.15f;
    }
    if (x < -0.6f) {
        x = -0.6f;
    }
    return -(k * mass * g_frame_rate) * (-x / v->z);
}

void RR_bikeForces(Bike *bk) {
    Body *b = &bk->body;
    Vec3f v;
    Vec3f s;
    f32 w = 0.0f;
    f32 len, f, k, c, d, t, a;

    RR_vec3Zero(&bk->wheel_force);
    if (bk->state == BIKE_STATE_AIRBORNE) {
        if (1.0f <= bk->airborne_timer) {
            b->force.z -= bk->body.params.mass * bk->air_gravity_scale * g_physics.air_gravity;
        } else {
            b->force.z -= bk->body.params.mass * (bk->airborne_timer * bk->air_gravity_scale * g_physics.air_gravity + (1.0f - bk->airborne_timer) * g_physics.gravity);
        }
    } else {
        b->force.z -= bk->body.params.mass * bk->gravity_scale * g_physics.gravity;
        RR_vec3Copy(&bk->body.vel_next, &v);
        len = RR_vec3Normalize(&v);
        f = (g_physics.drag * len + g_physics.drag_sq * len * len);
        f *= b->params.drag_scale;
        f *= bk->drag_factor;
        b->force.x -= f * v.x;
        b->force.y -= f * v.y;
        b->force.z -= f * v.z;
        RR_vec3Copy(&bk->body.ang_vel_next, &v);
        len = RR_vec3Normalize(&v);
        f = (g_physics.drag * len + g_physics.drag_sq * len * len);
        f *= b->params.drag_scale;
        b->torque.x -= f * v.x;
        b->torque.y -= f * v.y;
        b->torque.z -= f * v.z;
    }
    if (bk->state == BIKE_STATE_WHEELIE || bk->state == BIKE_STATE_RIDING) {
        if (0.0f < bk->wheelie_timer) {
            k = bk->params.wheelie_spring;
            c = 2.0f * sqrtf(k * b->params.inertia.y);
            d = RR_vec3Dot(&b->ang_vel_next, &bk->side_axis);
            if (1.25f < bk->wheelie_timer) {
                a = 0.185f;
            } else {
                a = RR_angleDiff(b->euler_next.y, bk->terrain_pitch * 0.5f - bk->params.wheelie_angle);
            }
            t = -k * a - c * d;
            b->torque.x += t * bk->side_axis.x;
            b->torque.y += t * bk->side_axis.y;
            b->torque.z += t * bk->side_axis.z;
            RR_vec3Scale(&b->ang_mom, &b->ang_mom, 0.99f);
            RR_vec3Scale(&b->ang_vel, &b->ang_vel, 0.99f);
            RR_vec3Scale(&b->ang_vel_next, &b->ang_vel_next, 0.99f);
        } else if (bk->state == BIKE_STATE_WHEELIE) {
            k = bk->params.wheelie_spring * 0.25f;
            c = 2.0f * sqrtf(k * b->params.inertia.y);
            d = RR_vec3Dot(&b->ang_vel_next, &bk->side_axis);
            t = -k * RR_angleDiff(b->euler_next.y, bk->terrain_pitch) - c * d;
            b->torque.x += t * bk->side_axis.x;
            b->torque.y += t * bk->side_axis.y;
            b->torque.z += t * bk->side_axis.z;
        }
    }
    if (bk->state == BIKE_STATE_STOPPIE || bk->state == BIKE_STATE_RIDING) {
        if (b->euler_next.y > bk->params.stoppie_angle) {
            k = bk->params.stoppie_spring;
            c = 2.0f * sqrtf(k * b->params.inertia.y);
            d = RR_vec3Dot(&b->ang_vel_next, &bk->side_axis);
            t = -k * RR_angleDiff(b->euler_next.y, bk->params.stoppie_angle) - c * d;
            b->torque.x += t * bk->side_axis.x;
            b->torque.y += t * bk->side_axis.y;
            b->torque.z += t * bk->side_axis.z;
        }
    }
    switch (bk->state) {
        case BIKE_STATE_RIDING:
            RR_bikeForcesRiding(bk);
            break;
        case BIKE_STATE_WHEELIE:
            RR_bikeForcesWheelie(bk);
            break;
        case BIKE_STATE_STOPPIE:
            RR_bikeForcesStoppie(bk);
            break;
        case BIKE_STATE_DOWN_BODY:
        case BIKE_STATE_DOWN_FRONT:
        case BIKE_STATE_DOWN_REAR:
            RR_bikeForcesDown(bk);
            break;
        case BIKE_STATE_SLIDING:
            RR_bikeForcesSliding(bk);
            break;
        case BIKE_STATE_AIRBORNE:
            RR_bikeForcesAir(bk);
            break;
        case BIKE_STATE_REAR_SLIDE:
            RR_bikeForcesRearSlide(bk);
            break;
        case BIKE_STATE_FRONT_SLIDE:
            RR_bikeForcesFrontSlide(bk);
            break;
        case BIKE_STATE_STOPPIE_SLIDE:
            RR_bikeForcesStoppieSlide(bk);
            break;
        case BIKE_STATE_WHEELIE_SLIDE:
            RR_bikeForcesWheelieSlide(bk);
            break;
        case BIKE_STATE_BURNOUT:
            RR_bikeForcesBurnout(bk);
            break;
        case BIKE_STATE_STOPPED:
            RR_bikeForcesStopped(bk);
            break;
    }
    RR_bikeWheelUpdateGrip(bk, &bk->wheel[WHEEL_FRONT]);
    RR_bikeWheelUpdateGrip(bk, &bk->wheel[WHEEL_REAR]);
    if (0.0f < bk->wheelie_timer && bk->wheel[WHEEL_FRONT].force.z < 0.0f) {
        RR_vec3Zero(&bk->wheel[WHEEL_FRONT].force);
    }
    RR_bikeWheelAddForce(bk, &bk->wheel[WHEEL_FRONT]);
    RR_bikeWheelAddForce(bk, &bk->wheel[WHEEL_REAR]);
    if (bk->state == BIKE_STATE_RIDING) {
        w = RR_vec3Dot(&b->torque, &bk->forward_axis);
    }
    RR_bikeWheelAddTorque(bk, &bk->wheel[WHEEL_FRONT]);
    RR_bikeWheelAddTorque(bk, &bk->wheel[WHEEL_REAR]);
    if (bk->state == BIKE_STATE_RIDING) {
        RR_vec3Reject(&b->torque, &bk->forward_axis, &b->torque);
        RR_vec3Scale(&bk->forward_axis, &s, w);
        RR_vec3Add(&b->torque, &s, &b->torque);
    }
    RR_bikeWheelSpinUpdate(bk, &bk->wheel[WHEEL_FRONT]);
    RR_bikeWheelSpinUpdate(bk, &bk->wheel[WHEEL_REAR]);
}

