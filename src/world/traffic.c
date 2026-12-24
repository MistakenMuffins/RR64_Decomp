// Things on the road that move by themselves (0x80074400 - 0x80077778, one original file): props
// that stand, walk and get knocked over, and the vehicles.
#include "common.h"
#include "road.h"
#include "race.h"
#include "path.h"
#include "sfx.h"

extern f32 s_walk_speeds[];        // walking speed, by Prop.walk_kind
extern f32 s_walk_anim_speeds[];        // animation speed, by Prop.walk_kind
extern f32 g_class_top_speed[];
extern s32 g_speed_class;

f32 RR_maxF(f32 a, f32 b);
f32 RR_minF(f32 a, f32 b);
f32 RR_clampF(f32 x, f32 lo, f32 hi);
f32 RR_randF(f32 max);
s32 RR_randI(s32 n);
f32 RR_atan2Fast(f32 y, f32 x);
f32 RR_angleWrap(f32 a);
void RR_vec2Copy(Vec2f *src, Vec2f *dst);
void RR_vec4Copy(Vec4f *src, Vec4f *dst);
void RR_vec3ToVec2(Vec3f *src, Vec2f *dst);
void RR_vec3SetXy(Vec2f *src, Vec2f *dst);
void RR_vec3AddMaxLength(Vec3f *a, Vec3f *b, Vec3f *out);
void RR_eulerToQuat(Vec3f *e, Vec4f *q);
void RR_quatSlerp(f32 t, Vec4f *a, Vec4f *b, Vec4f *out);
void RR_bezier2Point(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
void RR_bezier2Tangent(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
void RR_bezier2Normal(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
void RR_objInit(Obj *o);
f32 RR_groundSpringForce(f32 x, Vec3f *v, f32 mass);
f32 RR_bodyContactImpulse(Body *b, Vec3f *n, Vec3f *r, f32 k, u16 kind);
s32 RR_bodyIntegrateLinear(Body *b);
void RR_bodyIntegrateAngular(Body *b);
s32 RR_bodyPredictLinear(Body *b);
void RR_bodyPredictAngular(Body *b);
void RR_bodyStepDelta(Body *b);
void RR_bodyClearForces(Body *b);
void RR_bodyClearImpulses(Body *b);
s32 RR_pathNodesCrossAhead(Vec2f *p, s32 *idx, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir);
s32 RR_pathNodesCrossBothWays(Vec2f *p, s32 *idx, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir);
void RR_racerInfoPlaceAt(f32 dist, PathNode *nodes, RacerInfo *info, s32 *node, f32 *t);
f32 RR_racerInfoMove(PathNode *nodes, RacerInfo *info, s32 node, f32 t);
void RR_racerInfoReset(RacerInfo *info);

void RR_propContactForces(Prop *p) {
    Body *b = &p->body;
    Vec3f n;
    Vec3f r;
    Vec3f v;
    Vec3f w;
    Vec3f rxv;
    Vec3f c;
    Vec3f push;
    Vec3f drag;
    Vec3f push_torque;
    Vec3f drag_torque;
    f32 mu;
    f32 im;
    f32 rr;
    f32 nr;
    f32 vr;
    f32 den;
    f32 f;
    f32 fric;
    f32 d;

    if (p->depth[0] > p->depth[1]) {
        RR_vec3Copy(&p->obj[0].normal, &n);
        mu = g_surface_props[p->obj[0].surface].friction[FRICTION_SLIDE]
            * g_physics.slide_friction[b->params.friction_kind];
        r.x = p->obj[0].x * 0.25f - b->pos_next.x;
        r.y = p->obj[0].y * 0.25f - b->pos_next.y;
        r.z = p->obj[0].z * 0.25f - b->pos_next.z;
        RR_vec3Copy(&p->body.vel_next, &v);
    } else {
        RR_vec3Copy(&p->obj[1].normal, &n);
        mu = g_surface_props[p->obj[1].surface].friction[FRICTION_SLIDE]
            * g_physics.slide_friction[b->params.friction_kind];
        r.x = p->obj[1].x * 0.25f - b->pos_next.x;
        r.y = p->obj[1].y * 0.25f - b->pos_next.y;
        r.z = p->obj[1].z * 0.25f - b->pos_next.z;
        RR_vec3Copy(&p->body.vel_next, &v);
    }
    RR_vec3Cross(&b->ang_vel_next, &r, &c);
    v.x += c.x;
    v.y += c.y;
    v.z += c.z;
    RR_vec3Cross(&b->torque, &r, &w);
    d = RR_vec3Dot(&v, &n);
    v.x -= d * n.x;
    v.y -= d * n.y;
    v.z -= d * n.z;
    RR_vec3Cross(&r, &v, &rxv); // not used, in the ROM too
    im = b->params.mass * b->params.inv_inertia.y;
    rr = im * RR_vec3Dot(&r, &r);
    RR_vec3Normalize(&v);
    nr = RR_vec3Dot(&n, &r);
    vr = RR_vec3Dot(&v, &r);
    den = n.z - mu * v.z + rr * n.z - im * nr * r.z - rr * mu * v.z + im * mu * vr * r.z;
    f = -b->force.z - im * w.z;
    if (den != 0.0f) {
        f /= den;
    }
    if (f < 0.0f) {
        f = 0.0f;
    }
    fric = mu * f;
    push.x = f * n.x;
    push.y = f * n.y;
    push.z = f * n.z;
    b->force.x += push.x;
    b->force.y += push.y;
    b->force.z += push.z;
    RR_vec3Cross(&r, &push, &push_torque);
    b->torque.x += push_torque.x;
    b->torque.y += push_torque.y;
    b->torque.z += push_torque.z;
    drag.x = -fric * v.x;
    drag.y = -fric * v.y;
    drag.z = -fric * v.z;
    b->force.x += drag.x;
    b->force.y += drag.y;
    b->force.z += drag.z;
    RR_vec3Cross(&r, &drag, &drag_torque);
    b->torque.x += drag_torque.x;
    b->torque.y += drag_torque.y;
    b->torque.z += drag_torque.z;
    if (p->depth[0] > -0.3f) {
        if (p->depth[0] > 0.15f) {
            p->depth[0] = 0.15f;
        }
        r.x = p->obj[0].x * 0.25f - p->body.pos_next.x;
        r.y = p->obj[0].y * 0.25f - p->body.pos_next.y;
        r.z = p->obj[0].z * 0.25f - p->body.pos_next.z;
        f = RR_groundSpringForce(p->depth[0], &p->obj[0].normal, b->params.mass);
        RR_vec3Scale(&p->obj[0].normal, &push, f);
        RR_vec3Cross(&r, &push, &push_torque);
        RR_vec3Add(&b->force, &push, &b->force);
        RR_vec3Add(&b->torque, &push_torque, &b->torque);
        if (f > 0.0f) {
            RR_vec3Copy(&b->vel_next, &v);
            RR_vec3Copy(&p->obj[0].normal, &n);
            RR_vec3Cross(&b->ang_vel_next, &r, &c);
            v.x += c.x;
            v.y += c.y;
            v.z += c.z;
            d = RR_vec3Dot(&v, &n);
            v.x -= d * n.x;
            v.y -= d * n.y;
            v.z -= d * n.z;
            RR_vec3Normalize(&v);
            fric = g_surface_props[p->obj[0].surface].friction[FRICTION_SLIDE]
                * g_physics.slide_friction[b->params.friction_kind] * f;
            RR_vec3Scale(&v, &drag, -fric);
            RR_vec3Add(&b->force, &drag, &b->force);
            RR_vec3Cross(&r, &drag, &drag_torque);
            RR_vec3Add(&b->torque, &drag_torque, &b->torque);
        }
    }
    if (p->depth[1] > -0.3f) {
        if (p->depth[1] > 0.15f) {
            p->depth[1] = 0.15f;
        }
        r.x = p->obj[1].x * 0.25f - p->body.pos_next.x;
        r.y = p->obj[1].y * 0.25f - p->body.pos_next.y;
        r.z = p->obj[1].z * 0.25f - p->body.pos_next.z;
        f = RR_groundSpringForce(p->depth[1], &p->obj[1].normal, b->params.mass);
        RR_vec3Scale(&p->obj[1].normal, &push, f);
        RR_vec3Cross(&r, &push, &push_torque);
        RR_vec3Add(&b->force, &push, &b->force);
        RR_vec3Add(&b->torque, &push_torque, &b->torque);
        if (f > 0.0f) {
            RR_vec3Copy(&r, &r);
            RR_vec3Copy(&b->vel_next, &v);
            RR_vec3Copy(&p->obj[1].normal, &n);
            RR_vec3Cross(&b->ang_vel_next, &r, &c);
            v.x += c.x;
            v.y += c.y;
            v.z += c.z;
            d = RR_vec3Dot(&v, &n);
            v.x -= d * n.x;
            v.y -= d * n.y;
            v.z -= d * n.z;
            RR_vec3Normalize(&v);
            fric = g_surface_props[p->obj[1].surface].friction[FRICTION_SLIDE]
                * g_physics.slide_friction[b->params.friction_kind] * f;
            RR_vec3Scale(&v, &drag, -fric);
            RR_vec3Add(&b->force, &drag, &b->force);
            RR_vec3Cross(&r, &drag, &drag_torque);
            RR_vec3Add(&b->torque, &drag_torque, &b->torque);
        }
    }
}

// Gravity and, for a prop that has been knocked over, drag and the ground's forces.
void RR_propForces(Prop *p) {
    Body *b = &p->body;
    Vec3f v;
    f32 len;
    f32 f;

    if (p->state == PROP_STATE_AIR) {
        b->force.z -= p->body.params.mass * g_physics.air_gravity;
    } else {
        b->force.z -= p->body.params.mass * g_physics.gravity;
    }
    if (p->state == PROP_STATE_STANDING || p->state == PROP_STATE_WALKING || p->state == PROP_STATE_AIR) {
        return;
    }
    v.x = b->vel_next.x;
    v.y = b->vel_next.y;
    v.z = b->vel_next.z;
    len = RR_vec3Normalize(&v);
    f = g_physics.drag * len + g_physics.drag_sq * len * len;
    f *= b->params.drag_scale;
    b->force.x -= f * v.x;
    b->force.y -= f * v.y;
    b->force.z -= f * v.z;
    v.x = b->ang_vel_next.x;
    v.y = b->ang_vel_next.y;
    v.z = b->ang_vel_next.z;
    len = RR_vec3Normalize(&v);
    f = g_physics.drag * len + g_physics.drag_sq * len * len;
    f *= b->params.drag_scale;
    b->torque.x -= f * v.x;
    b->torque.y -= f * v.y;
    b->torque.z -= f * v.z;
    if (p->state != PROP_STATE_AIR) {
        RR_propContactForces(p);
    }
}

// Lifts a prop out of the ground and bounces it off when it is more than 0.15 deep; also finds out
// whether it left the ground or came back to it.
void RR_propKeepOnGround(Prop *p) {
    Body *b = &p->body;
    Vec3f a;
    Vec3f q;
    Vec3f push;
    Vec3f n;
    Vec3f c;
    Vec3f r;
    f32 h0;
    f32 h1;
    f32 depth;
    u16 was = p->off_world;

    p->off_world = 0;
    RR_vec3Copy(&b->pos, &a);
    a.x += b->axis_z.x * -0.6f;
    a.y += b->axis_z.y * -0.6f;
    a.z += b->axis_z.z * -0.6f;
    p->obj[0].x = a.x * 4.0f;
    p->obj[0].y = a.y * 4.0f;
    p->obj[0].z = (a.z + b->params.max_radius) * 4.0f;
    if (RR_objUpdateGround(&p->obj[0])) {
        h0 = p->obj[0].z * 0.25f - (a.z - 0.3f);
    } else {
        p->off_world = 1;
        h0 = 0.0f - a.z;
    }
    if (p->state == PROP_STATE_STANDING || p->state == PROP_STATE_WALKING) {
        if (p->off_world != was) {
            b->pos.z += h0;
        } else {
            if (h0 < -0.3f) {
                h0 = 0.0f;
                p->new_state = PROP_STATE_AIR;
                p->health = 0.0f;
            }
            if (h0 > 0.15f) {
                f32 imp;

                RR_vec3Sub(&a, &b->pos, &r);
                RR_vec3Copy(&p->obj[0].normal, &n);
                imp = RR_bodyContactImpulse(b, &n, &r, 0.85f, 0);
                RR_vec3Scale(&n, &push, imp);
                RR_vec3AddMaxLength(&b->impulse, &push, &b->impulse);
                RR_vec3Cross(&r, &push, &c);
                RR_vec3Scale(&c, &c, 0.25f);
                RR_vec3AddMaxLength(&b->ang_impulse, &c, &b->ang_impulse);
            }
            b->pos.z += h0;
        }
        return;
    }
    RR_vec3Copy(&b->pos, &q);
    q.x += b->axis_z.x * 0.6f;
    q.y += b->axis_z.y * 0.6f;
    q.z += b->axis_z.z * 0.6f;
    p->obj[1].x = q.x * 4.0f;
    p->obj[1].y = q.y * 4.0f;
    p->obj[1].z = (q.z + b->params.max_radius) * 4.0f;
    if (RR_objUpdateGround(&p->obj[1])) {
        h1 = p->obj[1].z * 0.25f - (q.z - 0.3f);
    } else {
        p->off_world = 1;
        h1 = 0.0f - q.z;
    }
    if (h0 > 0.15f) {
        f32 imp;

        RR_vec3Sub(&a, &b->pos, &r);
        RR_vec3Copy(&p->obj[0].normal, &n);
        imp = RR_bodyContactImpulse(b, &n, &r, 0.85f, 0);
        RR_vec3Scale(&n, &push, imp);
        RR_vec3AddMaxLength(&b->impulse, &push, &b->impulse);
        RR_vec3Cross(&r, &push, &c);
        RR_vec3Scale(&c, &c, 0.25f);
        RR_vec3AddMaxLength(&b->ang_impulse, &c, &b->ang_impulse);
    }
    if (h1 > 0.15f) {
        f32 imp;

        RR_vec3Sub(&q, &b->pos, &r);
        RR_vec3Copy(&p->obj[1].normal, &n);
        imp = RR_bodyContactImpulse(b, &n, &r, 0.85f, 0);
        RR_vec3Scale(&n, &push, imp);
        RR_vec3AddMaxLength(&b->impulse, &push, &b->impulse);
        RR_vec3Cross(&r, &push, &c);
        RR_vec3Scale(&c, &c, 0.25f);
        RR_vec3AddMaxLength(&b->ang_impulse, &c, &b->ang_impulse);
    }
    depth = (h0 > h1) ? h0 : h1;
    if (depth < -0.3f) {
        p->health = 0.0f;
        depth = p->health;
        p->new_state = PROP_STATE_AIR;
    } else if (p->state == PROP_STATE_AIR && depth > 0.0f) {
        p->new_state = PROP_STATE_DOWN;
        p->health = 0.0f;
    }
    if (depth < 0.15f) {
        depth *= 0.5f;
        b->pos.z += depth;
    } else {
        depth -= 0.15f;
        b->pos.z += depth;
    }
}

// Finds the ground under both ends of a prop (a standing one: only the lower end).
void RR_propFindGround(Prop *p) {
    Body *b = &p->body;
    Vec3f a;
    Vec3f q;
    s32 i;

    RR_vec3Copy(&p->body.pos_next, &a);
    a.x += b->axis_z_next.x * -0.6f;
    a.y += b->axis_z_next.y * -0.6f;
    a.z += b->axis_z_next.z * -0.6f;
    p->obj[0].x = a.x * 4.0f;
    p->obj[0].y = a.y * 4.0f;
    p->obj[0].z = (a.z + b->params.max_radius) * 4.0f;
    RR_objUpdateGround(&p->obj[0]);
    p->depth[0] = p->obj[0].z * 0.25f - (a.z - 0.3f);
    if (p->state == PROP_STATE_STANDING || p->state == PROP_STATE_WALKING) {
        p->depth[1] = 0.0f;
        RR_objInit(&p->obj[1]);
    } else {
        RR_vec3Copy(&p->body.pos_next, &q);
        q.x += b->axis_z_next.x * 0.6f;
        q.y += b->axis_z_next.y * 0.6f;
        q.z += b->axis_z_next.z * 0.6f;
        p->obj[1].x = q.x * 4.0f;
        p->obj[1].y = q.y * 4.0f;
        p->obj[1].z = (q.z + b->params.max_radius) * 4.0f;
        RR_objUpdateGround(&p->obj[1]);
        p->depth[1] = p->obj[1].z * 0.25f - (q.z - 0.3f);
    }
    for (i = 0; i < 2; i++) {
        if (fabsf(p->depth[i]) > 4.0f) {
            p->depth[i] = 0.0f;
            p->obj[i].same_cell = 0;
            p->obj[i].prev_tri[0] = NULL;
        }
    }
}

// A standing or walking prop only gets a small part of a knock.
void RR_propStandUpright(Prop *p) {
    Body *b = &p->body;
    Vec3f a;
    Vec3f v;
    Vec3f c;
    f32 f;
    f32 m;

    if (p->state == PROP_STATE_STANDING || p->state == PROP_STATE_WALKING) {
        RR_vec3Scale(&p->obj[0].normal, &a, RR_vec3Dot(&b->impulse, &p->obj[0].normal));
        RR_vec3Sub(&b->impulse, &a, &v);
        f = RR_vec3Normalize(&v);
        m = p->body.params.mass * 0.25f * p->height * p->height * b->params.inv_inertia.z;
        f = -f * 0.15f / (m + 1.0f);
        RR_vec3Scale(&v, &v, f);
        RR_vec3AddMaxLength(&b->impulse, &v, &b->impulse);
        RR_vec3Cross(&v, &b->axis_z, &c);
        RR_vec3Scale(&c, &c, p->height * 0.5f);
        RR_vec3AddMaxLength(&b->ang_impulse, &c, &b->ang_impulse);
    }
}

// One step of a prop: standing or walking about until it is knocked over, then as a rigid body.
void RR_propUpdate(Prop *p) {
    Body *b = &p->body;
    Vec3f c;
    f32 d;
    s32 state;

    RR_propForces(p);
    RR_propStandUpright(p);
    if (p->state == PROP_STATE_WALKING) {
        p->walk_timer += g_frame_dt;
        p->anim_time += g_frame_dt * s_walk_anim_speeds[p->walk_kind];
        if (p->anim_time > 1.0f) {
            p->anim_time -= 1.0f;
        }
        b->vel.x = b->axis_x.x * s_walk_speeds[p->walk_kind];
        b->vel.y = b->axis_x.y * s_walk_speeds[p->walk_kind];
        b->vel.z = b->axis_x.z * s_walk_speeds[p->walk_kind];
        RR_vec3Scale(&b->ang_vel, &b->ang_vel, 0.5f);
        RR_vec3Scale(&b->ang_mom, &b->ang_mom, 0.5f);
        b->euler.x *= 0.5f;
        b->euler.y *= 0.5f;
        RR_eulerToQuat(&b->euler, &b->quat);
        if (p->walk_timer > p->state_time) {
            RR_vec3Scale(&b->vel, &b->vel, 0.25f);
            p->anim_time = 0.0f;
            p->new_state = PROP_STATE_STANDING;
            p->state_time = RR_randF(2.0f) + 2.0f;
            b->flags |= BODY_FLAG_AT_REST;
        }
    } else {
        p->walk_timer = 0.0f;
    }
    if (p->state == PROP_STATE_STANDING) {
        p->stand_timer += g_frame_dt;
        p->anim_time += g_frame_dt * 0.4f;
        if (p->anim_time > 1.0f) {
            p->anim_time -= 1.0f;
        }
        RR_vec3Scale(&b->vel, &b->vel, 0.5f);
        RR_vec3Scale(&b->ang_vel, &b->ang_vel, 0.5f);
        RR_vec3Scale(&b->ang_mom, &b->ang_mom, 0.5f);
        if (p->stand_timer > p->state_time) {
            if (RR_randI(50) < 3) {
                p->walk_kind = 1;
            } else {
                p->walk_kind = 2;
            }
            b->flags &= ~BODY_FLAG_AT_REST;
            p->new_state = PROP_STATE_WALKING;
            p->anim_time = 0.0f;
            b->euler.x *= 0.5f;
            b->euler.y *= 0.5f;
            if (p->start_state == PROP_STATE_WALKING) {
                p->state_time = RR_randF(1.0f) + 2.0f;
                b->euler.z = RR_angleWrap(b->euler.z + 3.1415927f);
            } else {
                p->state_time = RR_randF(2.0f) + 2.0f;
                b->euler.z = RR_randF(6.2831855f);
            }
            RR_eulerToQuat(&b->euler, &b->quat);
        }
    } else {
        p->stand_timer = 0.0f;
    }
    RR_bodyIntegrateLinear(b);
    RR_bodyIntegrateAngular(b);
    if (p->state != PROP_STATE_AIR) {
        RR_vec3Scale(&b->vel, &b->vel, 0.99f);
    }
    state = p->state;
    if (state == PROP_STATE_AIR) {
        RR_vec3Scale(&b->ang_vel, &b->ang_vel, 0.99f);
        RR_vec3Scale(&b->ang_mom, &b->ang_mom, 0.99f);
        RR_vec3Scale(&b->ang_vel_next, &b->ang_vel_next, 0.99f);
    } else if (state == PROP_STATE_DOWN) {
        RR_vec3Scale(&b->ang_vel, &b->ang_vel, 0.96f);
        RR_vec3Scale(&b->ang_mom, &b->ang_mom, 0.96f);
        RR_vec3Scale(&b->ang_vel_next, &b->ang_vel_next, 0.96f);
    }
    RR_bodyClearImpulses(b);
    if (b->flags & BODY_FLAG_AT_REST) {
        RR_vec3Scale(&b->vel, &b->vel, 0.25f);
        RR_vec3Scale(&b->ang_vel, &b->ang_vel, 0.25f);
        RR_vec3Scale(&b->ang_mom, &b->ang_mom, 0.25f);
    }
    RR_propKeepOnGround(p);
    p->state = p->new_state;
    if (p->state == PROP_STATE_WALKING) {
        b->flags &= ~BODY_FLAG_AT_REST;
    } else if (p->state == PROP_STATE_STANDING) {
        b->flags |= BODY_FLAG_AT_REST;
    }
    RR_bodyPredictLinear(b);
    RR_bodyPredictAngular(b);
    RR_bodyStepDelta(b);
    RR_bodyClearForces(b);
    RR_propFindGround(p);
    if (p->state == PROP_STATE_DOWN) {
        d = RR_vec3Dot(&p->obj[1].normal, &b->axis_x_next);
        if (d > 0.0f) {
            if (d < 0.985f) {
                b->flags &= ~BODY_FLAG_AT_REST;
            }
            RR_vec3Cross(&b->axis_x_next, &p->obj[1].normal, &c);
            RR_vec3Scale(&c, &c, 64.0f);
            RR_vec3Add(&b->torque, &c, &b->torque);
        } else if (d < -0.0f) {
            if (d > -0.985f) {
                b->flags &= ~BODY_FLAG_AT_REST;
            }
            RR_vec3Cross(&b->axis_x_next, &p->obj[1].normal, &c);
            RR_vec3Scale(&c, &c, -48.0f);
            RR_vec3Add(&b->torque, &c, &b->torque);
        }
    }
    if (p->off_world) {
        p->can_be_hit = 0;
    }
}

// Sets up a prop's rigid body, at rest at the origin.
void RR_propBodyInit(Body *b) {
    b->params.mass = 50.0f;
    b->params.radius = 0.3f;
    b->params.max_radius = 0.9f;
    b->params.inertia.x = 28.0f;
    b->params.inertia.y = 28.0f;
    b->params.inertia.z = 7.0f;
    b->params.inv_inertia.x = 0.035714287f;
    b->params.inv_inertia.y = 0.035714287f;
    b->params.inv_inertia.z = 0.14285715f;
    b->params.friction_kind = 1;
    b->params.drag_scale = 0.25f;
    b->params.spheres.count = 3;
    b->params.spheres.p[0].x = 0.0f;
    b->params.spheres.p[0].y = 0.0f;
    b->params.spheres.p[0].z = 0.0f;
    b->params.spheres.r[0] = 0.3f;
    b->params.spheres.p[1].x = 0.0f;
    b->params.spheres.p[1].y = 0.0f;
    b->params.spheres.p[1].z = -0.6f;
    b->params.spheres.r[1] = 0.3f;
    b->params.spheres.p[2].x = 0.0f;
    b->params.spheres.p[2].y = 0.0f;
    b->params.spheres.p[2].z = 0.6f;
    b->params.spheres.r[2] = 0.3f;
    b->flags = 0;
    RR_vec3Zero(&b->pos);
    RR_vec3Zero(&b->vel);
    b->speed = 0.0f;
    RR_vec3Zero(&b->accel);
    RR_vec3Zero(&b->pos_next);
    RR_vec3Zero(&b->vel_next);
    b->speed_next = 0.0f;
    RR_vec3Zero(&b->ang_vel_next);
    RR_vec3Zero(&b->euler_next);
    b->axis_x_next.x = 1.0f;
    b->axis_x_next.y = 0.0f;
    b->axis_x_next.z = 0.0f;
    b->axis_z_next.x = 0.0f;
    b->axis_z_next.y = 0.0f;
    b->axis_z_next.z = 1.0f;
    b->axis_y_next.x = 0.0f;
    b->axis_y_next.y = 1.0f;
    b->axis_y_next.z = 0.0f;
    b->quat_next.x = 0.0f;
    b->quat_next.y = 0.0f;
    b->quat_next.z = 0.0f;
    b->quat_next.w = 1.0f;
    RR_vec3Zero(&b->force);
    RR_vec3Zero(&b->impulse);
    RR_vec3Zero(&b->euler);
    b->axis_x.x = 1.0f;
    b->axis_x.y = 0.0f;
    b->axis_x.z = 0.0f;
    b->axis_z.x = 0.0f;
    b->axis_z.y = 0.0f;
    b->axis_z.z = 1.0f;
    b->axis_y.x = 0.0f;
    b->axis_y.y = 1.0f;
    b->axis_y.z = 0.0f;
    b->quat.x = 0.0f;
    b->quat.y = 0.0f;
    b->quat.z = 0.0f;
    b->quat.w = 1.0f;
    RR_vec3Zero(&b->ang_vel);
    RR_vec3Zero(&b->ang_mom);
    RR_vec3Zero(&b->torque);
    RR_vec3Zero(&b->ang_impulse);
    RR_vec3Zero(&b->step);
    b->spheres_ready = 0;
}

// Sets up a prop, standing at the origin.
void RR_propInit(Prop *p, s32 arg1, s32 arg2) {
    p->kind = arg2;
    p->number = arg1;
    p->state = PROP_STATE_STANDING;
    p->new_state = PROP_STATE_STANDING;
    p->start_state = PROP_STATE_STANDING;
    RR_propBodyInit(&p->body);
    p->depth[0] = 0.0f;
    p->depth[1] = 0.0f;
    RR_objInit(&p->obj[0]);
    RR_objInit(&p->obj[1]);
    RR_vec3Zero(&p->home_pos);
    RR_vec3Zero(&p->road_dir);
    p->walk_kind = 0;
    p->walk_timer = 0.0f;
    p->stand_timer = 0.0f;
    p->anim_time = 0.0f;
    p->state_time = 1.0f;
    p->off_world = 0;
    p->max_health = 100.0f;
    p->health = 100.0f;
    p->height = 1.8f;
    p->link[0].type = COLLIDE_TYPE_PROP;
    p->link[0].owner = p;
    p->link[0].next = NULL;
    p->link[1].type = COLLIDE_TYPE_PROP;
    p->link[1].owner = p;
    p->link[1].next = NULL;
}

// Puts a vehicle on the ground under its front and back and turns it to match.
void RR_trafficFollowGround(Traffic *v) {
    Body *b = &v->body;
    Vec4f rot;
    Vec3f a;
    Vec3f q;
    Vec3f n;
    Vec3f d;                // height of the ground over the front and the back, the greater of the two
    f32 h0;
    f32 h1;
    f32 nz;

    v->off_world = 0;
    RR_vec3Copy(&v->body.pos_next, &a);
    a.x += v->wheelbase * 0.5f * b->axis_x_next.x;
    a.y += v->wheelbase * 0.5f * b->axis_x_next.y;
    a.z += v->wheelbase * 0.5f * b->axis_x_next.z;
    RR_vec3Copy(&v->body.pos_next, &q);
    q.x += v->wheelbase * -0.5f * b->axis_x_next.x;
    q.y += v->wheelbase * -0.5f * b->axis_x_next.y;
    q.z += v->wheelbase * -0.5f * b->axis_x_next.z;
    v->obj[0].x = a.x * 4.0f;
    v->obj[0].y = a.y * 4.0f;
    v->obj[0].z = (b->pos_next.z + b->params.max_radius) * 4.0f;
    if (RR_objUpdateGround(&v->obj[0])) {
        h0 = v->obj[0].z * 0.25f;
        d.x = h0 - a.z;
    } else {
        h0 = 0.0f;
        d.x = h0 - a.z;
        v->off_world = 1;
    }
    if (v->off_world) {
        v->obj[1].prev_tri[0] = NULL;
    } else {
        v->obj[1].prev_block = v->obj[0].block;
        v->obj[1].prev_cell = v->obj[0].cell;
        v->obj[1].prev_key = v->obj[0].key;
        v->obj[1].prev_item = v->obj[0].item;
        v->obj[1].prev_surface = v->obj[0].surface;
        v->obj[1].prev_tri[0] = v->obj[0].tri[0];
        v->obj[1].prev_tri[1] = v->obj[0].tri[1];
        v->obj[1].prev_tri[2] = v->obj[0].tri[2];
        RR_vec3Copy(&v->obj[0].normal, &v->obj[1].prev_normal);
    }
    v->obj[1].x = q.x * 4.0f;
    v->obj[1].y = q.y * 4.0f;
    v->obj[1].z = (b->pos_next.z + b->params.max_radius) * 4.0f;
    if (!v->off_world && RR_objUpdateGround(&v->obj[1])) {
        h1 = v->obj[1].z * 0.25f;
        d.y = h1 - q.z;
    } else {
        h0 = 0.0f;
        h1 = 0.0f;
        d.y = h1 - q.z;
        d.x = h0 - a.z;
        v->off_world = 1;
    }
    b->euler_next.y = -RR_angleWrap(RR_atan2Fast(h0 - h1, sqrtf((a.x - q.x) * (a.x - q.x) + (a.y - q.y) * (a.y - q.y))));
    d.z = RR_maxF(d.x, d.y);
    if (d.z < 0.15f) {
        d.z *= 0.5f;
        b->pos_next.z += d.z;
        a.z += d.z;
        q.z += d.z;
    } else {
        d.z -= 0.15f;
        b->pos_next.z += d.z;
        a.z += d.z;
        q.z += d.z;
    }
    n.x = v->obj[0].normal.x + v->obj[1].normal.x;
    n.y = v->obj[0].normal.y + v->obj[1].normal.y;
    n.z = v->obj[0].normal.z + v->obj[1].normal.z;
    RR_vec3Normalize(&n);
    nz = n.z;
    b->euler_next.x = -RR_angleWrap(RR_atan2Fast(RR_vec3Dot(&n, &v->level_side), nz));
    RR_vec3Copy(&n, &v->ground_normal);
    RR_eulerToQuat(&b->euler_next, &rot);
    RR_quatSlerp(0.2f, &b->quat, &rot, &b->quat_next);
    RR_quatToAxes(&b->quat_next, &b->axis_x_next, &b->axis_y_next, &b->axis_z_next);
}

// One step of a vehicle: keeps its distance to those ahead of it, drives along the path in its lane
// and turns its body to the road. The police car speeds up to the leader while it is chasing.
void RR_trafficUpdate(Traffic *v) {
    Body *b = &v->body;
    RacerInfo info;
    Vec3f pos;
    Vec2f point;
    Vec2f tangent;
    Vec2f normal;
    Vec2f p2;
    Vec2f p1;
    Vec2f p0;
    Vec2f out;
    Vec2f side;
    s32 node;
    f32 dist;
    f32 t;
    f32 right;
    f32 left;
    f32 turn = 0.0f;
    f32 brake;
    f32 x;                  // distance to another vehicle, later the new place across the road
    f32 wl;
    f32 wr;
    f32 lane;
    s32 lanes;
    s32 i;
    Traffic *o;
    f32 o_dist;
    s32 lanes_left;
    s32 lanes_right;
    left = -8.0f;
    right = 8.0f;
    if (!v->is_driving) {
        return;
    }
    RR_vec3Copy(&v->body.pos_next, &v->body.pos);
    RR_vec3Copy(&v->body.euler_next, &v->body.euler);
    RR_vec3Copy(&v->body.axis_x_next, &v->body.axis_x);
    RR_vec3Copy(&v->body.axis_y_next, &v->body.axis_y);
    RR_vec3Copy(&v->body.axis_z_next, &v->body.axis_z);
    RR_vec4Copy(&v->body.quat_next, &v->body.quat);
    RR_vec3Scale(&v->body.axis_x, &v->body.vel, b->speed);
    RR_vec3Copy(&v->body.vel, &v->body.vel_next);
    b->speed_next = b->speed;
    v->drive_mode = v->new_drive_mode;
    RR_racerInfoReset(&info);
    info.node = v->node;
    info.t = v->t;
    info.node_length = v->node_length;
    info.node_dist = v->node_dist;
    switch (v->drive_mode) {
        case DRIVE_MODE_EDGE:
            v->target_speed = 15.0f;
            break;
        case DRIVE_MODE_OVERTAKE:
            v->target_speed = 50.0f;
            break;
        case DRIVE_MODE_LANE:
        default:
            v->target_speed = 30.0f;
            break;
    }
    if (v->target_speed > b->speed) {
        brake = v->target_speed * 0.65f * v->target_speed / v->accel;
    } else {
        brake = b->speed * 0.65f * b->speed / v->accel;
    }
    if (v->dir > 0.0f) {
        left = -5.5f;
        right = 5.5f;
        for (i = v->index - 1; i >= 0; i--) {
            o = g_traffic_order[i];
            o_dist = o->dist;
            x = o_dist - v->dist;
            if (x < 2.0f * brake + v->length * 0.5f + o->length * 0.5f + 3.0f) {
                if (x < brake + v->length * 0.5f + o->length * 0.5f + 2.0f) {
                    if (v->drive_mode == DRIVE_MODE_OVERTAKE && o->drive_mode == DRIVE_MODE_OVERTAKE) {
                        v->target_speed = o->body.speed * 0.5f;
                        if (x < v->length * 0.5f + o->length * 0.5f + 10.0f) {
                            f32 d = v->body.speed - o->dir * o->body.speed;

                            if (d > 0.0f) {
                                o->body.speed += o->dir * 0.5f * d;
                                v->body.speed -= d * 0.5f;
                                if (o->body.speed < 0.0f) {
                                    o->body.speed = 0.0f;
                                }
                                if (v->body.speed < 0.0f) {
                                    v->body.speed = 0.0f;
                                }
                            } else {
                                o->body.speed += g_frame_dt * o->dir * o->accel;
                                v->body.speed -= g_frame_dt * v->accel;
                                if (o->body.speed < 0.0f) {
                                    o->body.speed = 0.0f;
                                }
                                if (v->body.speed < 0.0f) {
                                    v->body.speed = 0.0f;
                                }
                            }
                        }
                    }
                    if (!(o->offset + o->width * 0.5f < v->offset - (v->width * 0.5f + 0.5f))
                        && !(o->offset - o->width * 0.5f > v->offset + (v->width * 0.5f + 0.5f))) {
                        v->target_speed = 0.0f;
                        if (x < v->length * 0.5f + o->length * 0.5f + 1.0f) {
                            f32 d = v->body.speed - o->dir * o->body.speed;

                            if (d > 0.0f) {
                                o->body.speed += o->dir * 0.5f * d;
                                v->body.speed -= d * 0.5f;
                                if (o->body.speed < 0.0f) {
                                    o->body.speed = 0.0f;
                                }
                                if (v->body.speed < 0.0f) {
                                    v->body.speed = 0.0f;
                                }
                            } else {
                                o->body.speed += g_frame_dt * o->dir * o->accel;
                                v->body.speed -= g_frame_dt * v->accel;
                                if (o->body.speed < 0.0f) {
                                    o->body.speed = 0.0f;
                                }
                                if (v->body.speed < 0.0f) {
                                    v->body.speed = 0.0f;
                                }
                            }
                        }
                    }
                }
                if (v->drive_mode == DRIVE_MODE_OVERTAKE && (o->kind != TRAFFIC_KIND_POLICE_CAR || !(o->dir > 0.0f))) {
                    o->new_drive_mode = DRIVE_MODE_EDGE;
                }
                if (o->offset < v->offset) {
                    left = RR_maxF(left, o->offset + 1.0f + (v->width + o->width) * 0.5f);
                }
                if (v->offset < o->offset) {
                    right = RR_minF(right, o->offset - ((v->width + o->width) * 0.5f + 1.0f));
                }
            }
        }
        if (v->kind == TRAFFIC_KIND_POLICE_CAR && v->chase_time > 0.0f) {
            if (v->dist - 10.0f < g_race_order[g_race.front].dist) {
                if (v->new_drive_mode != DRIVE_MODE_OVERTAKE) {
                    v->new_drive_mode = DRIVE_MODE_OVERTAKE;
                }
            } else if (g_race_order[g_race.front].dist < v->dist - 30.0f) {
                v->new_drive_mode = DRIVE_MODE_LANE;
            }
            if (v->new_drive_mode == DRIVE_MODE_OVERTAKE) {
                v->target_speed = g_race_order[g_race.front].racer->bike->body.speed + 5.0f;
                if (v->target_speed > g_class_top_speed[g_speed_class] + 10.0f) {
                    v->target_speed = g_class_top_speed[g_speed_class] + 10.0f;
                }
                if (v->target_speed < 30.0f) {
                    v->target_speed = 30.0f;
                }
                v->chase_time -= g_frame_dt;
                if (v->chase_time < 0.0f) {
                    v->chase_time = 0.0f;
                }
            }
        }
    } else {
        for (i = v->index + 1; i <= g_traffic_count - 1; i++) {
            o = g_traffic_order[i];
            o_dist = o->dist;
            x = v->dist - o_dist;
            if (x < brake + v->length * 0.5f + o->length * 0.5f + 2.0f) {
                if (!(o->offset + (o->width * 0.5f + 0.5f) < v->offset - (v->width * 0.5f + 0.5f))
                    && !(o->offset - (o->width * 0.5f + 0.5f) > v->offset + (v->width * 0.5f + 0.5f))) {
                    v->target_speed = 0.0f;
                    if (x < v->length * 0.5f + o->length * 0.5f + 1.0f) {
                        f32 d = v->body.speed + o->dir * o->body.speed;

                        if (d > 0.0f) {
                            o->body.speed -= o->dir * 0.5f * d;
                            v->body.speed -= d * 0.5f;
                            if (o->body.speed < 0.0f) {
                                o->body.speed = 0.0f;
                            }
                            if (v->body.speed < 0.0f) {
                                v->body.speed = 0.0f;
                            }
                        } else {
                            o->body.speed -= g_frame_dt * o->dir * o->accel;
                            if (o->body.speed < 0.0f) {
                                o->body.speed = 0.0f;
                            }
                            v->body.speed -= g_frame_dt * v->accel;
                            if (o->body.speed < 0.0f) {
                                o->body.speed = 0.0f;
                            }
                            if (v->body.speed < 0.0f) {
                                v->body.speed = 0.0f;
                            }
                        }
                    }
                }
            }
        }
    }
    if (v->dir > 0.0f) {
        if (g_path_nodes[info.node].type != PATH_NODE_POINT) {
            if (v->drive_mode == DRIVE_MODE_OVERTAKE) {
                v->target_speed = 30.0f;
            } else {
                v->target_speed = 0.0f;
            }
        }
    } else {
        if (g_path_nodes[info.node].type != PATH_NODE_POINT && g_path_nodes[info.node + 2].type != PATH_NODE_POINT) {
            v->target_speed = 0.0f;
        }
    }
    if (info.node < 3) {
        v->target_speed = 0.0f;
    }
    if (info.node >= g_path_node_count - 5) {
        v->target_speed = 0.0f;
        if (info.node >= g_path_node_count - 3) {
            v->target_speed = 0.0f;
            b->speed = 0.0f;
        }
    }
    if (b->speed < v->target_speed) {
        b->speed += g_frame_dt * 0.25f * v->accel;
        if (b->speed > v->target_speed) {
            b->speed = v->target_speed;
        }
    } else if (b->speed > v->target_speed) {
        b->speed -= g_frame_dt * v->accel;
        if (b->speed < v->target_speed) {
            b->speed = v->target_speed;
        }
    }
    if (b->speed < 0.0f) {
        b->speed = 0.0f;
    }
    if (b->speed > 0.0f) {
        pos.x = v->body.pos.x + g_frame_dt * v->body.vel.x;
        pos.y = v->body.pos.y + g_frame_dt * v->body.vel.y;
        pos.z = v->body.pos.z + g_frame_dt * v->body.vel.z;
        RR_vec3ToVec2(&v->level_side, &side);
        if (v->dir < 0.0f) {
            side.x = -side.x;
            side.y = -side.y;
        }
        node = v->node;
        dist = v->offset;
        t = v->t;
        if (v->dir > 0.0f) {
            if (RR_pathNodesCrossAhead((Vec2f *)&pos, &node, &dist, &t, &out, &side)) {
                RR_racerInfoMove(g_path_nodes, &info, node, t);
            } else {
                RR_racerInfoPlaceAt(info.t * info.node_length + g_frame_dt * b->speed * v->dir, g_path_nodes, &info, &node, &t);
                dist = v->offset;
            }
        } else {
            if (RR_pathNodesCrossBothWays((Vec2f *)&pos, &node, &dist, &t, &out, &side)) {
                RR_racerInfoMove(g_path_nodes, &info, node, t);
            } else {
                RR_racerInfoPlaceAt(info.t * info.node_length + g_frame_dt * b->speed * v->dir, g_path_nodes, &info, &node, &t);
                dist = v->offset;
            }
        }
        v->node = info.node;
        v->t = info.t;
        v->node_length = info.node_length;
        v->node_dist = info.node_dist;
        v->dist = v->node_dist + RR_clampF(v->t, 0.0f, 1.0f) * v->node_length;
        RR_vec2Copy(&g_path_nodes[node].pos, &p0);
        RR_vec2Copy(&g_path_nodes[node + 1].pos, &p1);
        RR_vec2Copy(&g_path_nodes[node + 2].pos, &p2);
        RR_bezier2Point(&p0, &p2, &p1, &point, t);
        RR_bezier2Normal(&p0, &p2, &p1, &normal, t);
        lanes_left = (g_path_nodes[node].lanes >> PATH_LANES_LEFT_SHIFT) & PATH_LANES_MASK;
        lanes_right = (g_path_nodes[node].lanes & PATH_LANES_MASK) + 2;
        lanes = lanes_left + lanes_right;
        if (g_path_nodes[node].lanes & PATH_LANES_EXTRA) {
            lanes++;
        }
        wl = g_path_nodes[node].left_width * 0.15f;
        wr = g_path_nodes[node].right_width * 0.15f;
        lane = wl + wr;
        lane /= lanes;
        if (v->drive_mode == DRIVE_MODE_LANE) {
            if (v->dir > 0.0f) {
                v->lane_side = 1.0f;
            } else {
                v->lane_side = -1.0f;
            }
            x = lane * v->lane_side;
            if (g_path_nodes[node].lanes & PATH_LANES_EXTRA) {
                x += lane * 0.5f * v->dir;
            }
            x -= lane * 0.5f * v->dir;
        } else if (v->drive_mode == DRIVE_MODE_OVERTAKE) {
            x = (left + right - 1.5f + (v->number % 3) * 1.5f) * 0.1f + dist * 0.5f;
            if (x > wr - (v->width * 0.5f + 0.5f)) {
                x = wr - (v->width * 0.5f + 0.5f);
            } else if (x < -wl + (v->width * 0.5f + 0.5f)) {
                x = -wl + (v->width * 0.5f + 0.5f);
            }
        } else if (v->drive_mode == DRIVE_MODE_MIDDLE) {
            x = 0.0f;
        } else if (v->drive_mode == DRIVE_MODE_EDGE) {
            if (v->dir > 0.0f) {
                x = wr - (v->width * 0.5f + 0.5f);
            } else {
                x = -wl + (v->width * 0.5f + 0.5f);
            }
        } else {
            x = v->offset;
        }
        if (x > dist) {
            turn = x - dist;
            if (turn > 0.32f) {
                x = dist + 0.32f;
            }
            if (turn > 0.16f) {
                turn = 0.16f;
            }
        } else if (x < dist) {
            turn = x - dist;
            if (turn < -0.32f) {
                x = dist - 0.32f;
            }
            if (turn < -0.16f) {
                turn = -0.16f;
            }
        } else {
            v->offset = x;
        }
        if (v->body.speed > 0.0f) {
            v->offset = dist * 0.97f + x * 0.03f;
        } else {
            v->offset = dist;
        }
        b->pos_next.x = point.x - v->offset * normal.x;
        b->pos_next.y = point.y - v->offset * normal.y;
        RR_bezier2Tangent(&p0, &p2, &p1, &tangent, t);
        tangent.x *= v->dir;
        tangent.y *= v->dir;
        tangent.x -= normal.x * turn * 0.36f;
        tangent.y -= normal.y * turn * 0.36f;
        b->euler_next.x = 0.0f;
        b->euler_next.y = 0.0f;
        b->euler_next.z = RR_angleWrap(RR_atan2Fast(tangent.y, tangent.x));
    }
    RR_trafficFollowGround(v);
    RR_bodyStepDelta(b);
    RR_bodyClearForces(b);
    RR_vec3Copy(&v->body.axis_y, &v->level_side);
    v->level_side.z = 0.0f;
    RR_vec3Normalize(&v->level_side);
    RR_sfxTraffic(v);
    if (v->off_world) {
        if (v->is_driving && v->kind == TRAFFIC_KIND_POLICE_CAR) {
            g_police_car_count--;
            if (g_police_car_count < 0) {
                g_police_car_count = 0;
            }
        }
        v->is_driving = 0;
    }
}

// Sets up a vehicle's rigid body, at rest at the origin.
void RR_trafficBodyInit(Body *b) {
    b->params.mass = 2000.0f;
    b->params.radius = 1.0f;
    b->params.max_radius = 4.0f;
    b->params.inertia.x = 1400.0f;
    b->params.inertia.y = 1400.0f;
    b->params.inertia.z = 1400.0f;
    b->params.inv_inertia.x = 0.0007142857f;
    b->params.inv_inertia.y = 0.0007142857f;
    b->params.inv_inertia.z = 0.0007142857f;
    b->params.friction_kind = 7;
    b->params.drag_scale = 5.0f;
    b->params.spheres.count = 0;
    b->flags = 0;
    RR_vec3Zero(&b->pos);
    RR_vec3Zero(&b->vel);
    b->speed = 0.0f;
    RR_vec3Zero(&b->accel);
    RR_vec3Zero(&b->pos_next);
    RR_vec3Zero(&b->vel_next);
    b->speed_next = 0.0f;
    RR_vec3Zero(&b->ang_vel_next);
    RR_vec3Zero(&b->euler_next);
    b->axis_x_next.x = 1.0f;
    b->axis_x_next.y = 0.0f;
    b->axis_x_next.z = 0.0f;
    b->axis_z_next.x = 0.0f;
    b->axis_z_next.y = 0.0f;
    b->axis_z_next.z = 1.0f;
    b->axis_y_next.x = 0.0f;
    b->axis_y_next.y = 1.0f;
    b->axis_y_next.z = 0.0f;
    b->quat_next.x = 0.0f;
    b->quat_next.y = 0.0f;
    b->quat_next.z = 0.0f;
    b->quat_next.w = 1.0f;
    RR_vec3Zero(&b->force);
    RR_vec3Zero(&b->impulse);
    RR_vec3Zero(&b->euler);
    b->axis_x.x = 1.0f;
    b->axis_x.y = 0.0f;
    b->axis_x.z = 0.0f;
    b->axis_z.x = 0.0f;
    b->axis_z.y = 0.0f;
    b->axis_z.z = 1.0f;
    b->axis_y.x = 0.0f;
    b->axis_y.y = 1.0f;
    b->axis_y.z = 0.0f;
    b->quat.x = 0.0f;
    b->quat.y = 0.0f;
    b->quat.z = 0.0f;
    b->quat.w = 1.0f;
    RR_vec3Zero(&b->ang_vel);
    RR_vec3Zero(&b->ang_mom);
    RR_vec3Zero(&b->torque);
    RR_vec3Zero(&b->ang_impulse);
    RR_vec3Zero(&b->step);
    b->spheres_ready = 0;
}

// Sets up a vehicle of a kind.
void RR_trafficInit(Traffic *v, s32 arg1, s32 kind) {
    f32 d;

    v->kind = kind;
    v->number = arg1;
    v->offset = 0.0f;
    v->dir = 1.0f;
    v->lane_side = 0.0f;
    v->node = 0;
    v->t = 0.0f;
    v->node_length = 0.0f;
    v->node_dist = 0.0f;
    v->dist = 0.0f;
    v->index = 0;
    v->wheelbase = 3.0f;
    v->height = 1.0f;
    v->width = 3.0f;
    v->length = 6.0f;
    v->drive_mode = DRIVE_MODE_LANE;
    v->new_drive_mode = DRIVE_MODE_LANE;
    RR_trafficBodyInit(&v->body);
    v->ground_normal.x = 0.0f;
    v->ground_normal.y = 0.0f;
    v->ground_normal.z = 1.0f;
    v->level_side.x = 0.0f;
    v->level_side.y = 1.0f;
    v->level_side.z = 0.0f;
    v->target_speed = 0.0f;
    v->accel = 0.0f;
    if (kind == TRAFFIC_KIND_POLICE_CAR) {
        v->chase_time = 60.0f;
    } else {
        v->chase_time = 0.0f;
    }
    v->off_world = 0;
    RR_objInit(&v->obj[0]);
    RR_objInit(&v->obj[1]);
    v->link[0].type = COLLIDE_TYPE_TRAFFIC;
    v->link[0].owner = v;
    v->link[0].next = NULL;
    v->link[1].type = COLLIDE_TYPE_TRAFFIC;
    v->link[1].owner = v;
    v->link[1].next = NULL;
    v->engine_sound = -1;
    v->engine_sound_id = SOUND_NONE;
    if (RR_randI(100) < 30) {
        d = RR_randF(100.0f);
        v->pass_dist_sq = d * d;
    } else {
        v->pass_dist_sq = -100.0f;
    }
}

// Puts a vehicle on the road at pos, driving along dir.
void RR_trafficPlaceAt(Traffic *v, Vec2f *pos, Vec2f *dir) {
    Body *b = &v->body;

    v->drive_mode = DRIVE_MODE_LANE;
    v->new_drive_mode = DRIVE_MODE_LANE;
    b->speed = 30.0f;
    b->speed_next = 30.0f;
    b->vel.x = dir->x * 30.0f;
    b->vel.y = dir->y * 30.0f;
    b->vel.z = 0.0f;
    RR_vec3Copy(&v->body.vel, &v->body.vel_next);
    RR_vec3SetXy(pos, (Vec2f *)&v->body.pos);
    b->pos.z = 0.0f;
    RR_vec3SetXy(pos, (Vec2f *)&v->body.pos_next);
    b->pos_next.z = 0.0f;
    v->lane_side = v->dir;
    v->offset = v->dir * 2.75f;
    v->level_side.x = -dir->y;
    v->level_side.y = dir->x;
    v->level_side.z = 0.0f;
    b->axis_x.x = dir->x;
    b->axis_x.y = dir->y;
    b->axis_x.z = 0.0f;
    RR_vec3Copy(&v->level_side, &v->body.axis_y);
    RR_vec3Copy(&v->ground_normal, &v->body.axis_z);
    RR_vec3Copy(&v->body.axis_x, &v->body.axis_x_next);
    RR_vec3Copy(&v->body.axis_y, &v->body.axis_y_next);
    RR_vec3Copy(&v->body.axis_z, &v->body.axis_z_next);
    b->euler.x = 0.0f;
    b->euler.y = 0.0f;
    b->euler.z = RR_angleWrap(RR_atan2Fast(dir->y, dir->x));
    RR_vec3Copy(&v->body.euler, &v->body.euler_next);
    RR_eulerToQuat(&v->body.euler, &v->body.quat);
    RR_eulerToQuat(&v->body.euler_next, &v->body.quat_next);
    v->accel = g_physics.gravity;
}
