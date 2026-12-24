// Riders (0x80034F60 - 0x80037AB0): setting up a rider's rigid body and the ground under his feet and
// head, gravity and drag, the ground forces, getting on and off the bike, and rider events.
#include "common.h"
#include "bike.h"
#include "particle.h"

extern Racer g_racers[];
// Struct fields, not plain globals: RR_riderEvent reads them after storing through r.
typedef struct RiderTune {
    f32 v;
} RiderTune;
extern RiderTune s_damage_x2_time;
extern RiderTune s_damage_x4_time;
extern s32 g_camera_mode[];
extern f32 g_frame_vblanks;

void RR_vec4Copy(Vec4f *src, Vec4f *dst);
void RR_vec3AddMaxLength(Vec3f *a, Vec3f *b, Vec3f *out);
void RR_bodyClearForces(Body *b);
void RR_bodyClearImpulses(Body *b);
s32 RR_bodyIntegrateLinear(Body *b);
void RR_bodyIntegrateAngular(Body *b);
s32 RR_bodyPredictLinear(Body *b);
void RR_bodyPredictAngular(Body *b);
void RR_bodyStepDelta(Body *b);
s32 RR_randI(s32 n);
void RR_effectHide(Emitter *p);
void RR_objInit(Obj *o);
void RR_hitInfoClear(HitInfo *p);
void RR_hitInfoTick(HitInfo *p);
void RR_weaponBodyUpdate(Rider *r);
void RR_bodyLoadParams(Body *b, s32 kind);
void RR_sfxWeaponGet(s32 a, Rider *r);
void RR_riderReset(Rider *r);
void RR_bikeRiderGetOff(Bike *k, Rider *r);
void RR_riderGroundForces(Rider *r);
void RR_riderUpdate(Rider *r);
void RR_vec3Reject(Vec3f *a, Vec3f *b, Vec3f *out);
f32 RR_groundSpringForce(f32 x, Vec3f *v, f32 mass);
f32 RR_bodyContactImpulse(Body *b, Vec3f *n, Vec3f *r, f32 k, u16 kind);
void RR_sfxRiderImpact(Rider *r, f32 hit);

void RR_riderBodyParams(Body *b, s32 kind) {
    b->params.mass = 40.0f;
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
    if (kind == RIDER_KIND_SPORT) {
        b->params.spheres.count = 2;
        b->params.spheres.p[0].y = 0.0f;
        b->params.spheres.p[0].z = 0.0f;
        b->params.spheres.r[0] = 0.3f;
        b->params.spheres.p[1].y = 0.0f;
        b->params.spheres.r[1] = 0.25f;
        b->params.spheres.p[0].x = -0.01f;
        b->params.spheres.p[1].x = 0.22f;
        b->params.spheres.p[1].z = 0.32f;
    } else if (kind == RIDER_KIND_CRUISER) {
        b->params.spheres.count = 2;
        b->params.spheres.p[0].y = 0.0f;
        b->params.spheres.r[0] = 0.3f;
        b->params.spheres.p[1].y = 0.0f;
        b->params.spheres.r[1] = 0.25f;
        b->params.spheres.p[0].x = -0.06f;
        b->params.spheres.p[0].z = 0.08f;
        b->params.spheres.p[1].x = 0.11f;
        b->params.spheres.p[1].z = 0.42f;
    }
}

void RR_riderBodyReset(Body *b, s32 kind) {
    RR_riderBodyParams(b, kind);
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

void RR_riderReset(Rider *r) {
    r->state = RIDER_STATE_AIR;
    r->new_state = RIDER_STATE_AIR;
    RR_riderBodyReset(&r->body, r->kind);
    r->ground_normal.x = 0.0f;
    r->ground_normal.y = 0.0f;
    r->ground_normal.z = 1.0f;
    r->depth[0] = 0.0f;
    r->depth[1] = 0.0f;
    RR_objInit(&r->obj[0]);
    RR_objInit(&r->obj[1]);
    r->off_world = 0;
    r->health = r->max_health;
    r->nearest = NULL;
    r->nearest_dist = 3.4028235e38f;
    r->next_nearest = NULL;
    r->next_nearest_dist = 3.4028235e38f;
    RR_vec3Zero(&r->blow_dir);
    r->blow_speed = 30.0f;
    r->attack_side = 1.0f;
    r->hold_from = 0.0f;
    r->attack_timer = 0.0f;
    r->attack_time = 0.0f;
    r->attack_anim_time = 0.0f;
    r->move = &g_attack_moves[r->kind][ATTACK_MOVE_PUNCH_TAP];
    r->combo_window = 0.2f;
    r->attacking = 0;
    r->can_attack = 1;
    r->blow_released = 0;
    r->blow_live = 0;
    r->has_hit = 0;
    r->blow_done = 0;
    r->on_bike = 0;
    r->launch_me = 0;
    r->bike = NULL;
    r->link[0].type = COLLIDE_TYPE_RIDER;
    r->link[0].owner = r;
    r->link[0].next = 0;
    r->link[1].type = COLLIDE_TYPE_RIDER;
    r->link[1].owner = r;
    r->link[1].next = 0;
    r->show_weapon = 0;
    r->weapon_posed = 0;
    r->weapon_model = -1;
    r->daze_timer = 0.0f;
    r->blind_time = 0.0f;
    r->stun_time = 0.0f;
    r->fall_pose = FALL_POSE_FLYING;
    r->lying = 0;
    RR_vec3Zero(&r->draw_pos);
    RR_effectHide(r->weapon_effect);
    r->weapon_effect = NULL;
}

void RR_riderInit(Rider *r, s32 racer, s32 character) {
    r->character = character;
    r->racer = &g_racers[racer];
    r->power_up = POWER_UP_NONE;
    r->power_up_time = 0.0f;
    r->weapon_node = NULL;
    r->weapon_effect = NULL;
    r->max_health = 1100.0f;
    RR_riderReset(r);
}

void RR_riderSpheresLying(Body *b) {
    b->params.spheres.count = 2;
    b->params.spheres.r[0] = 0.35f;
    b->params.spheres.r[1] = 0.35f;
    b->params.spheres.p[0].x = 0.04f;
    b->params.spheres.p[1].x = 0.04f;
}

void RR_riderGroundContacts(Rider *r) {
    Body *b;
    Vec3f p;
    Vec3f q;
    Vec3f s;
    Vec3f n;
    Vec3f c;
    Vec3f d;
    f32 h0;
    f32 h1;
    f32 hit;
    f32 depth;

    b = &r->body;
    RR_vec3Copy(&r->body.pos, &p);
    p.x += b->axis_z.x * -0.6f;
    p.y += b->axis_z.y * -0.6f;
    p.z += b->axis_z.z * -0.6f;
    r->obj[0].x = p.x * 4.0f;
    r->obj[0].y = p.y * 4.0f;
    r->obj[0].z = (p.z + b->params.max_radius) * 4.0f;
    if (RR_objUpdateGround(&r->obj[0])) {
        h0 = r->obj[0].z * 0.25f - (p.z - 0.3f);
        r->off_world = 0;
    } else {
        h0 = 0.0f - (p.z - 0.3f);
        r->off_world = 1;
    }
    RR_vec3Copy(&b->pos, &q);
    q.x += b->axis_z.x * 0.6f;
    q.y += b->axis_z.y * 0.6f;
    q.z += b->axis_z.z * 0.6f;
    r->obj[1].x = q.x * 4.0f;
    r->obj[1].y = q.y * 4.0f;
    r->obj[1].z = (q.z + b->params.max_radius) * 4.0f;
    if (RR_objUpdateGround(&r->obj[1])) {
        if (r->off_world) {
            h0 = 0.0f;
        }
        h1 = r->obj[1].z * 0.25f - (q.z - 0.3f);
        r->off_world = 0;
    } else if (r->off_world) {
        h1 = 0.0f - (q.z - 0.3f);
    } else {
        h1 = 0.0f;
    }
    hit = 0.0f;
    if (h0 > 0.15f) {
        f32 imp;

        RR_vec3Sub(&p, &b->pos, &d);
        RR_vec3Copy(&r->obj[0].normal, &n);
        imp = RR_bodyContactImpulse(b, &n, &d, 0.85f, 0);
        hit = (hit < imp) ? imp : hit;
        RR_vec3Scale(&n, &s, imp);
        RR_vec3AddMaxLength(&b->impulse, &s, &b->impulse);
        RR_vec3Cross(&d, &s, &c);
        RR_vec3Scale(&c, &c, 0.25f);
        RR_vec3AddMaxLength(&b->ang_impulse, &c, &b->ang_impulse);
        if (RR_instNearView(r->inst)) {
            RR_wheelSprayAdd(&p, &b->vel, &n, r->obj[0].surface, r->racer->is_cpu);
        }
    }
    if (h1 > 0.15f) {
        f32 imp;

        RR_vec3Sub(&q, &b->pos, &d);
        RR_vec3Copy(&r->obj[1].normal, &n);
        imp = RR_bodyContactImpulse(b, &n, &d, 0.85f, 0);
        hit = (hit < imp) ? imp : hit;
        RR_vec3Scale(&n, &s, imp);
        RR_vec3AddMaxLength(&b->impulse, &s, &b->impulse);
        RR_vec3Cross(&d, &s, &c);
        RR_vec3Scale(&c, &c, 0.25f);
        RR_vec3AddMaxLength(&b->ang_impulse, &c, &b->ang_impulse);
        if (RR_instNearView(r->inst)) {
            RR_wheelSprayAdd(&q, &b->vel, &n, r->obj[1].surface, r->racer->is_cpu);
        }
        r->lying = 1;
        RR_riderSpheresLying(b);
    }
    if (hit > 20.0f) {
        RR_sfxRiderImpact(r, hit);
    }
    if (h0 > 10.0f && h1 < 8.0f) {
        h0 = 0.0f;
    } else if (h1 > 10.0f && h0 < 8.0f) {
        h1 = 0.0f;
    }
    depth = (h0 > h1) ? h0 : h1;
    if (depth < -0.3f) {
        depth = 0.0f;
        r->new_state = RIDER_STATE_AIR;
    } else if (r->state == RIDER_STATE_AIR && depth > 0.0f) {
        r->new_state = RIDER_STATE_GROUND;
    }
    if (depth < 0.15f) {
        depth *= 0.5f;
        b->pos.z += depth;
    } else {
        depth -= 0.15f;
        b->pos.z += depth;
    }
}

void RR_riderGroundHeights(Rider *r) {
    Body *b;
    Vec3f p;
    Vec3f q;

    b = &r->body;
    RR_vec3Copy(&r->body.pos_next, &p);
    p.x += b->axis_z_next.x * -0.6f;
    p.y += b->axis_z_next.y * -0.6f;
    p.z += b->axis_z_next.z * -0.6f;
    r->obj[0].x = p.x * 4.0f;
    r->obj[0].y = p.y * 4.0f;
    r->obj[0].z = (p.z + b->params.max_radius) * 4.0f;
    RR_objUpdateGround(&r->obj[0]);
    RR_vec3Copy(&r->obj[0].normal, &r->ground_normal);
    r->depth[0] = r->obj[0].z * 0.25f - (p.z - 0.3f);
    RR_vec3Copy(&r->body.pos_next, &q);
    q.x += b->axis_z_next.x * 0.6f;
    q.y += b->axis_z_next.y * 0.6f;
    q.z += b->axis_z_next.z * 0.6f;
    r->obj[1].x = q.x * 4.0f;
    r->obj[1].y = q.y * 4.0f;
    r->obj[1].z = (q.z + b->params.max_radius) * 4.0f;
    RR_objUpdateGround(&r->obj[1]);
    r->depth[1] = r->obj[1].z * 0.25f - (q.z - 0.3f);
    if (r->depth[0] > 8.0f && r->depth[1] < 2.0f) {
        r->depth[1] = r->depth[0];
        r->obj[0].same_cell = 0;
        r->obj[0].prev_tri[0] = NULL;
        r->obj[1].same_cell = 0;
        r->obj[1].prev_tri[0] = NULL;
    } else if (r->depth[1] > 8.0f && r->depth[0] < 2.0f) {
        r->depth[0] = r->depth[1];
        r->obj[0].same_cell = 0;
        r->obj[0].prev_tri[0] = NULL;
        r->obj[1].same_cell = 0;
        r->obj[1].prev_tri[0] = NULL;
    }
}

// Ground forces on a rider who is off the bike: ground reaction and friction at his deeper end
// (cancelling the downward force), then a spring force and its friction for each end (feet, head)
// within 0.3 of the ground.
void RR_riderGroundForcesOneEnd(Rider *rd) {
    Body *b;
    Vec3f n;
    Vec3f r;
    Vec3f v;
    Vec3f w;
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

    b = &rd->body;
    if (rd->depth[0] > rd->depth[1]) {
        RR_vec3Copy(&rd->obj[0].normal, &n);
        r.x = rd->obj[0].x * 0.25f - rd->body.pos_next.x;
        r.y = rd->obj[0].y * 0.25f - rd->body.pos_next.y;
        r.z = rd->obj[0].z * 0.25f - rd->body.pos_next.z;
        mu = g_surface_props[rd->obj[0].surface].friction[FRICTION_SLIDE] *
            g_physics.slide_friction[b->params.friction_kind];
        RR_vec3Copy(&rd->body.vel_next, &v);
    } else {
        RR_vec3Copy(&rd->obj[1].normal, &n);
        r.x = rd->obj[1].x * 0.25f - rd->body.pos_next.x;
        r.y = rd->obj[1].y * 0.25f - rd->body.pos_next.y;
        r.z = rd->obj[1].z * 0.25f - rd->body.pos_next.z;
        mu = g_surface_props[rd->obj[1].surface].friction[FRICTION_SLIDE] *
            g_physics.slide_friction[b->params.friction_kind];
        RR_vec3Copy(&rd->body.vel_next, &v);
    }
    RR_vec3Cross(&b->ang_vel_next, &r, &c);
    RR_vec3Add(&v, &c, &v);
    RR_vec3Cross(&b->torque, &r, &w);
    RR_vec3Reject(&v, &n, &v);
    RR_vec3Normalize(&v);
    im = b->params.mass * b->params.inv_inertia.y;
    rr = im * RR_vec3Dot(&r, &r);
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
    push.x = f * n.x;
    push.y = f * n.y;
    push.z = f * n.z;
    fric = g_physics.slide_friction[b->params.friction_kind] * f;
    RR_vec3Add(&b->force, &push, &b->force);
    RR_vec3Cross(&r, &push, &push_torque);
    RR_vec3Add(&b->torque, &push_torque, &b->torque);
    drag.x = -fric * v.x;
    drag.y = -fric * v.y;
    drag.z = -fric * v.z;
    RR_vec3Add(&b->force, &drag, &b->force);
    RR_vec3Cross(&r, &drag, &drag_torque);
    RR_vec3Add(&b->torque, &drag_torque, &b->torque);
    if (rd->depth[0] > -0.3f) {
        r.x = rd->obj[0].x * 0.25f - rd->body.pos_next.x;
        r.y = rd->obj[0].y * 0.25f - rd->body.pos_next.y;
        r.z = rd->obj[0].z * 0.25f - rd->body.pos_next.z;
        f = RR_groundSpringForce(rd->depth[0], &rd->obj[0].normal, b->params.mass);
        RR_vec3Scale(&rd->obj[0].normal, &push, f);
        RR_vec3Cross(&r, &push, &push_torque);
        RR_vec3Add(&b->force, &push, &b->force);
        RR_vec3Add(&b->torque, &push_torque, &b->torque);
        if (f > 0.0f) {
            RR_vec3Copy(&b->vel_next, &v);
            RR_vec3Copy(&rd->obj[0].normal, &n);
            RR_vec3Cross(&b->ang_vel_next, &r, &c);
            RR_vec3Add(&v, &c, &v);
            RR_vec3Reject(&v, &n, &v);
            RR_vec3Normalize(&v);
            fric = g_surface_props[rd->obj[0].surface].friction[FRICTION_SLIDE] *
                g_physics.slide_friction[b->params.friction_kind] * f;
            RR_vec3Scale(&v, &drag, -fric);
            RR_vec3Add(&b->force, &drag, &b->force);
            RR_vec3Cross(&r, &drag, &drag_torque);
            RR_vec3Add(&b->torque, &drag_torque, &b->torque);
        }
    }
    if (rd->depth[1] > -0.3f) {
        r.x = rd->obj[1].x * 0.25f - rd->body.pos_next.x;
        r.y = rd->obj[1].y * 0.25f - rd->body.pos_next.y;
        r.z = rd->obj[1].z * 0.25f - rd->body.pos_next.z;
        f = RR_groundSpringForce(rd->depth[1], &rd->obj[1].normal, b->params.mass);
        RR_vec3Scale(&rd->obj[1].normal, &push, f);
        RR_vec3Cross(&r, &push, &push_torque);
        RR_vec3Add(&b->force, &push, &b->force);
        RR_vec3Add(&b->torque, &push_torque, &b->torque);
        if (f > 0.0f) {
            RR_vec3Copy(&r, &r);
            RR_vec3Copy(&b->vel_next, &v);
            RR_vec3Copy(&rd->obj[1].normal, &n);
            RR_vec3Cross(&b->ang_vel_next, &r, &c);
            RR_vec3Add(&v, &c, &v);
            RR_vec3Reject(&v, &n, &v);
            RR_vec3Normalize(&v);
            fric = g_surface_props[rd->obj[1].surface].friction[FRICTION_SLIDE] *
                g_physics.slide_friction[b->params.friction_kind] * f;
            RR_vec3Scale(&v, &drag, -fric);
            RR_vec3Add(&b->force, &drag, &b->force);
            RR_vec3Cross(&r, &drag, &drag_torque);
            RR_vec3Add(&b->torque, &drag_torque, &b->torque);
        }
    }
}

// The same with feet and head both near the ground: shares the downward force between the two ends
// so that it is cancelled without pitching the body, then adds friction, a spring force for each
// end within 0.3 of the ground and that force's friction.
void RR_riderGroundForces(Rider *rd) {
    Body *b;
    Vec3f n[2];
    Vec3f r[2];
    Vec3f v[2];
    Vec3f w[2];
    Vec3f arm[2];
    Vec3f c[2];
    Vec3f push[2];
    Vec3f drag[2];
    Vec3f push_torque[2];
    Vec3f drag_torque[2];
    Vec3f side;
    Vec3f up;
    f32 speed[2];
    f32 f[2];
    f32 fric[2];
    f32 rr[2];
    f32 im;
    f32 load;
    f32 a0;
    f32 a1;
    f32 pitch;
    f32 den;
    f32 inv;
    s32 i;
    Obj *wheel;
    f32 *grip;
    f32 *mu;

    b = &rd->body;
    if (rd->depth[0] < -0.15f || rd->depth[1] < -0.15f) {
        RR_riderGroundForcesOneEnd(rd);
        return;
    }
    RR_vec3Copy(&rd->obj[0].normal, &n[0]);
    r[0].x = rd->obj[0].x * 0.25f - rd->body.pos_next.x;
    r[0].y = rd->obj[0].y * 0.25f - rd->body.pos_next.y;
    r[0].z = rd->obj[0].z * 0.25f - rd->body.pos_next.z;
    RR_vec3Copy(&rd->body.vel_next, &v[0]);
    RR_vec3Cross(&rd->body.axis_z_next, &n[0], &arm[0]);
    RR_vec3Scale(&arm[0], &arm[0], 0.6f);
    RR_vec3Copy(&rd->obj[1].normal, &n[1]);
    r[1].x = rd->obj[1].x * 0.25f - rd->body.pos_next.x;
    r[1].y = rd->obj[1].y * 0.25f - rd->body.pos_next.y;
    r[1].z = rd->obj[1].z * 0.25f - rd->body.pos_next.z;
    RR_vec3Copy(&rd->body.vel_next, &v[1]);
    RR_vec3Cross(&rd->body.axis_z_next, &n[0], &arm[1]);
    RR_vec3Scale(&arm[1], &arm[1], -0.6f);
    RR_vec3Add(&n[0], &n[1], &up);
    RR_vec3Normalize(&up);
    RR_vec3Cross(&up, &rd->body.axis_z_next, &side);
    RR_vec3Cross(&rd->body.ang_vel_next, &r[0], &c[0]);
    RR_vec3Cross(&rd->body.ang_vel_next, &r[1], &c[1]);
    RR_vec3Add(&v[0], &c[0], &v[0]);
    RR_vec3Add(&v[1], &c[1], &v[1]);
    RR_vec3Cross(&rd->body.torque, &r[0], &w[0]);
    RR_vec3Cross(&rd->body.torque, &r[1], &w[1]);
    RR_vec3Reject(&v[0], &n[0], &v[0]);
    RR_vec3Reject(&v[1], &n[1], &v[1]);
    im = b->params.mass * b->params.inv_inertia.y;
    rr[0] = im * RR_vec3Dot(&r[0], &r[0]);
    rr[1] = im * RR_vec3Dot(&r[1], &r[1]);
    speed[0] = RR_vec3Normalize(&v[0]);
    speed[1] = RR_vec3Normalize(&v[1]);
    load = -RR_vec3Dot(&rd->body.force, &up);
    a0 = RR_vec3Dot(&arm[0], &side);
    a1 = RR_vec3Dot(&arm[1], &side);
    pitch = -RR_vec3Dot(&rd->body.torque, &side);
    den = a1 - a0;
    if (den != 0.0f) {
        inv = 1.0f / den;
        f[0] = (a1 * load - pitch) * inv;
        f[1] = (pitch - a0 * load) * inv;
    } else {
        f[1] = f[0] = load * 0.5f;
    }
    for (i = 0; i < 2; i++) {
        if (f[i] < 0.0f) {
            f[i] = 0.0f;
        }
        fric[i] = g_physics.slide_friction[b->params.friction_kind] * f[i];
        push[i].x = f[i] * n[i].x;
        push[i].y = f[i] * n[i].y;
        push[i].z = f[i] * n[i].z;
        RR_vec3Add(&b->force, &push[i], &b->force);
        RR_vec3Cross(&r[i], &push[i], &push_torque[i]);
        RR_vec3Add(&b->torque, &push_torque[i], &b->torque);
        drag[i].x = -fric[i] * v[i].x;
        drag[i].y = -fric[i] * v[i].y;
        drag[i].z = -fric[i] * v[i].z;
        RR_vec3Add(&b->force, &drag[i], &b->force);
        RR_vec3Cross(&r[i], &drag[i], &drag_torque[i]);
        RR_vec3Add(&b->torque, &drag_torque[i], &b->torque);
    }
    for (i = 0; i < 2; i++) {
        if (rd->depth[i] > -0.3f) {
            r[i].x = rd->obj[i].x * 0.25f - rd->body.pos_next.x;
            r[i].y = rd->obj[i].y * 0.25f - rd->body.pos_next.y;
            r[i].z = rd->obj[i].z * 0.25f - rd->body.pos_next.z;
            f[i] = RR_groundSpringForce(rd->depth[i], &rd->obj[i].normal, b->params.mass);
            RR_vec3Scale(&rd->obj[i].normal, &push[i], f[i]);
            RR_vec3Add(&b->force, &push[i], &b->force);
            RR_vec3Cross(&r[i], &push[i], &push_torque[i]);
            RR_vec3Add(&b->torque, &push_torque[i], &b->torque);
            if (f[i] > 0.0f) {
                wheel = &rd->obj[i];
                grip = &g_surface_props[wheel->surface].friction[FRICTION_SLIDE];
                mu = &g_physics.slide_friction[b->params.friction_kind];
                fric[i] = *grip * *mu * f[i];
                RR_vec3Scale(&v[i], &drag[i], -fric[i]);
                RR_vec3Add(&b->force, &drag[i], &b->force);
                RR_vec3Cross(&r[i], &drag[i], &drag_torque[i]);
                RR_vec3Add(&b->torque, &drag_torque[i], &b->torque);
            }
        }
    }
}

void RR_riderGravityDrag(Rider *r) {
    Body *b;
    Vec3f v;
    f32 len;
    f32 f;

    b = &r->body;
    if (r->on_bike == 0) {
        if (r->state == RIDER_STATE_AIR) {
            b->force.z -= r->body.params.mass * g_physics.air_gravity;
        } else {
            b->force.z -= r->body.params.mass * g_physics.gravity;
            RR_vec3Copy(&r->body.vel_next, &v);
            len = RR_vec3Normalize(&v);
            f = (g_physics.drag * len + g_physics.drag_sq * len * len);
            f *= b->params.drag_scale;
            b->force.x -= f * v.x;
            b->force.y -= f * v.y;
            b->force.z -= f * v.z;
            RR_vec3Copy(&r->body.ang_vel_next, &v);
            len = RR_vec3Normalize(&v);
            f = (g_physics.drag * len + g_physics.drag_sq * len * len);
            f *= b->params.drag_scale;
            b->torque.x -= f * v.x;
            b->torque.y -= f * v.y;
            b->torque.z -= f * v.z;
        }
        if (r->state != RIDER_STATE_AIR) {
            RR_riderGroundForces(r);
        }
    }
}

void RR_riderImpulsesToBike(Rider *r, Bike *k) {
    Vec3f d;
    Vec3f c;

    if (k->hop_step == 0) {
        RR_vec3Sub(&r->body.pos_next, &k->body.pos_next, &d);
        RR_vec3Cross(&d, &r->body.impulse, &c);
        RR_vec3AddMaxLength(&r->body.impulse, &k->body.impulse, &k->body.impulse);
        RR_vec3AddMaxLength(&r->body.ang_impulse, &k->body.ang_impulse, &k->body.ang_impulse);
        RR_vec3AddMaxLength(&c, &k->body.ang_impulse, &k->body.ang_impulse);
    }
}

// Rider update for one step. On the bike: throws him off if his speed and the bike's differ too much
// or health ran out, otherwise he copies the bike's body. Off it: integrates his own body, ground
// contacts and prediction. Then the heights of his feet and head, a torque that turns him flat on
// his back or front, and how he falls or lies (fall_pose).
void RR_riderUpdate(Rider *r) {
    Body *b;
    Bike *k;
    Vec3f lift;
    Vec3f d;
    Vec3f t;
    Vec3f c;
    AttackMove *data;
    f32 half;
    f32 f;
    f32 up;
    f32 pitch;
    f32 roll;

    b = &r->body;
    k = r->bike;
    half = 0.5f;
    if (r->on_bike) {
        RR_vec3Sub(&k->body.vel, &r->body.vel_next, &d);
        RR_vec3Scale(&k->body.axis_z, &t, RR_vec3Dot(&d, &k->body.axis_z) * half);
        RR_vec3Sub(&d, &t, &d);
        if (RR_vec3Normalize(&d) >= g_frame_vblanks * 20.0f) {
            r->launch_me = 1;
            RR_vec3Scale(&d, &d, r->body.params.mass * half * 20.0f);
            RR_vec3Add(&r->body.impulse, &d, &r->body.impulse);
            if (r->bike->blame.racer == NULL) {
                r->bike->blame.racer = r->racer;
                r->bike->blame.chain = 0;
            }
        }
    }
    if (r->health == 0.0f) {
        r->launch_me = 1;
    }
    if (r->on_bike) {
        if (r->launch_me) {
            RR_bikeRiderGetOff(r->bike, r);
        } else if (r->bike->state != BIKE_STATE_AIRBORNE && r->stun_time <= 0.0f && r->blind_time <= 0.0f &&
                   r->bike->slide_timer <= 0.0f) {
            RR_hitInfoTick(&r->bike->blame);
            RR_hitInfoTick(&r->blame);
        }
    }
    if (r->blind_time > 0.0f && r->daze_timer > r->blind_time) {
        r->blind_time = r->daze_timer = 0.0f;
    } else if (r->stun_time > 0.0f && r->daze_timer > r->stun_time) {
        r->stun_time = r->daze_timer = 0.0f;
    }
    if (r->on_bike && !r->launch_me) {
        RR_vec4Copy(&k->body.quat, &b->quat);
        RR_vec3Copy(&k->body.euler, &b->euler);
        RR_vec3Copy(&k->body.axis_x, &b->axis_x);
        RR_vec3Copy(&k->body.axis_z, &b->axis_z);
        RR_vec3Copy(&k->body.axis_y, &b->axis_y);
        RR_vec3Copy(&k->body.euler_next, &b->euler_next);
        RR_vec3Copy(&k->body.axis_x_next, &b->axis_x_next);
        RR_vec3Copy(&k->body.axis_z_next, &b->axis_z_next);
        RR_vec3Copy(&k->body.axis_y_next, &b->axis_y_next);
        RR_vec3Copy(&k->body.vel, &b->vel);
        RR_vec3Copy(&k->body.vel_next, &b->vel_next);
        RR_vec3Copy(&k->body.ang_vel, &b->ang_vel);
        RR_vec3Copy(&k->body.ang_vel_next, &b->ang_vel_next);
        b->pos.x = k->body.pos.x + half * (k->params.rider_height * k->body.axis_z.x) + k->params.rider_x * k->body.axis_x.x;
        b->pos.y = k->body.pos.y + half * (k->params.rider_height * k->body.axis_z.y) + k->params.rider_x * k->body.axis_x.y;
        b->pos.z = k->body.pos.z + half * (k->params.rider_height * k->body.axis_z.z) + k->params.rider_x * k->body.axis_x.z;
        b->pos_next.x = k->body.pos_next.x + half * (k->params.rider_height * k->body.axis_z_next.x) + k->params.rider_x * k->body.axis_x_next.x;
        b->pos_next.y = k->body.pos_next.y + half * (k->params.rider_height * k->body.axis_z_next.y) + k->params.rider_x * k->body.axis_x_next.y;
        b->pos_next.z = k->body.pos_next.z + half * (k->params.rider_height * k->body.axis_z_next.z) + k->params.rider_x * k->body.axis_x_next.z;
    } else {
        RR_bodyIntegrateLinear(b);
        RR_bodyIntegrateAngular(b);
        if (r->state != RIDER_STATE_AIR && b->speed < 2.0f) {
            f = 0.9f;
            RR_vec3Scale(&b->vel, &b->vel, f);
            RR_vec3Scale(&b->ang_vel, &b->ang_vel, f);
            RR_vec3Scale(&b->ang_mom, &b->ang_mom, f);
        } else {
            RR_vec3Scale(&b->vel, &b->vel, 0.99f);
        }
        if (r->state == RIDER_STATE_AIR) {
            f = 0.99f;
            RR_vec3Scale(&b->ang_vel, &b->ang_vel, f);
            RR_vec3Scale(&b->ang_mom, &b->ang_mom, f);
            RR_vec3Scale(&b->ang_vel_next, &b->ang_vel_next, f);
        } else {
            f = 0.98f;
            RR_vec3Scale(&b->ang_vel, &b->ang_vel, f);
            RR_vec3Scale(&b->ang_mom, &b->ang_mom, f);
            RR_vec3Scale(&b->ang_vel_next, &b->ang_vel_next, f);
        }
    }
    if (r->health < r->max_health && r->on_bike) {
        r->health += g_frame_dt * 25.0f;
    }
    if (r->power_up_time > 0.0f) {
        r->power_up_time -= g_frame_dt;
        if (r->power_up_time <= 0.0f) {
            r->power_up = POWER_UP_NONE;
            r->power_up_time = 0.0f;
        }
    }
    RR_bodyClearImpulses(b);
    if (!r->on_bike) {
        RR_riderGroundContacts(r);
        RR_vec3Scale(&b->axis_x, &lift, 0.24f);
        RR_vec3Add(&b->pos, &lift, &r->draw_pos);
        r->state = r->new_state;
        if (r->state == RIDER_STATE_AIR) {
            b->flags = BODY_FLAG_NO_REST;
        } else {
            b->flags &= ~BODY_FLAG_NO_REST;
        }
        RR_bodyPredictLinear(b);
        RR_bodyPredictAngular(b);
    } else {
        RR_vec3Copy(&b->pos, &r->draw_pos);
    }
    data = r->move;
    if (data->blinds) {
        if (r->attack_time >= data->hit_start - 0.1f) {
            RR_weaponBodyUpdate(r);
        }
    } else if (data->stuns) {
        if (r->attack_time >= data->hold_time) {
            RR_weaponBodyUpdate(r);
        }
    } else if (r->attacking) {
        if (r->attack_time >= data->hit_start - 0.25f) {
            RR_weaponBodyUpdate(r);
        }
    }
    RR_bodyStepDelta(b);
    RR_bodyClearForces(b);
    RR_riderGroundHeights(r);
    if (!r->on_bike) {
        up = RR_vec3Dot(&r->obj[1].normal, &b->axis_x_next);
        if (up > 0.0f) {
            if (up < 0.985f) {
                b->flags &= ~BODY_FLAG_AT_REST;
            }
            if (up > 0.9f) {
                f = (1.0f - up) * 10.0f;
            } else {
                f = 1.0f;
            }
            RR_vec3Cross(&b->axis_x_next, &r->obj[1].normal, &c);
            RR_vec3Scale(&c, &c, f * 72.0f);
            RR_vec3Add(&b->torque, &c, &b->torque);
        } else if (up < -0.0f) {
            if (up > -0.985f) {
                b->flags &= ~BODY_FLAG_AT_REST;
            }
            RR_vec3Cross(&b->axis_x_next, &r->obj[1].normal, &c);
            RR_vec3Scale(&c, &c, -64.0f);
            RR_vec3Add(&b->torque, &c, &b->torque);
        }
        if (b->flags & BODY_FLAG_AT_REST) {
            if (!r->lying) {
                r->fall_pose = FALL_POSE_AT_REST;
            }
        } else if (b->flags & BODY_FLAG_NO_REST) {
            r->fall_pose = FALL_POSE_FLYING;
        } else if (RR_vec3Dot(&b->axis_x_next, &b->ang_vel_next) > 3.15f) {
            r->fall_pose = FALL_POSE_FLYING;
        } else if (r->fall_pose < FALL_POSE_SLIDING_1 || r->fall_pose > FALL_POSE_SLIDING_3) {
            roll = fabsf(RR_vec3Dot(&b->axis_z_next, &b->ang_vel_next));
            pitch = fabsf(RR_vec3Dot(&b->axis_y_next, &b->ang_vel_next));
            if (r->lying || roll < pitch) {
                r->fall_pose = FALL_POSE_SLIDING_3;
                if (!r->lying) {
                    r->lying = 1;
                    RR_riderSpheresLying(b);
                }
            } else {
                r->fall_pose = RR_randI(2) + FALL_POSE_SLIDING_1;
            }
        }
    }
}

void RR_bikeRiderSplitMass(Bike *k, Rider *r) {
    f32 s;

    s = 1.0f / r->body.params.mass;
    RR_riderBodyParams(&r->body, r->kind);
    s *= r->body.params.mass;
    r->body.params.spheres.count = 3;
    r->body.params.spheres.p[0].x = 0.0f;
    r->body.params.spheres.r[0] = 0.32f;
    r->body.params.spheres.p[0].y = 0.0f;
    r->body.params.spheres.p[0].z = 0.0f;
    r->body.params.spheres.p[1].x = 0.0f;
    r->body.params.spheres.p[1].z = 0.6f;
    r->body.params.spheres.p[1].y = 0.0f;
    r->body.params.spheres.p[2].x = 0.0f;
    r->body.params.spheres.r[1] = 0.3f;
    r->body.params.spheres.p[2].z = -0.6f;
    r->body.params.spheres.p[2].y = 0.0f;
    r->body.params.spheres.r[2] = 0.28f;
    RR_vec3Scale(&r->body.force, &r->body.force, s);
    RR_vec3Scale(&r->body.impulse, &r->body.impulse, s);
    RR_vec3Scale(&r->body.torque, &r->body.torque, s);
    RR_vec3Scale(&r->body.ang_impulse, &r->body.ang_impulse, s);
    s = 1.0f / k->body.params.mass;
    RR_bodyLoadParams(&k->body, k->kind);
    s *= k->body.params.mass;
    RR_vec3Scale(&k->body.force, &k->body.force, s);
    RR_vec3Scale(&k->body.impulse, &k->body.impulse, s);
    RR_vec3Scale(&k->body.torque, &k->body.torque, s);
    RR_vec3Scale(&k->body.ang_impulse, &k->body.ang_impulse, s);
}

// The rider comes off: each gets its own mass back, and the rider gets the bike's spin.
void RR_bikeRiderGetOff(Bike *k, Rider *r) {
    Vec3f off;
    Vec3f t;
    f32 h;
    f32 a;
    f32 half;
    s32 n;

    RR_bikeRiderSplitMass(k, r);
    r->bike->health -= 19.0f;
    half = 0.5f;
    h = k->params.rider_height * half;
    a = k->params.rider_x;
    off.x = h * k->body.axis_z.x + a * k->body.axis_x.x;
    off.y = h * k->body.axis_z.y + a * k->body.axis_x.y;
    off.z = h * k->body.axis_z.z + a * k->body.axis_x.z;
    RR_vec3Cross(&k->body.ang_vel, &off, &t);
    RR_vec3Add(&r->body.vel, &t, &r->body.vel);
    r->body.vel.x += r->body.impulse.x / r->body.params.mass;
    r->body.vel.y += r->body.impulse.y / r->body.params.mass;
    r->body.vel.z += r->body.impulse.z / r->body.params.mass;
    RR_vec3Copy(&r->body.vel, &r->body.vel_next);
    RR_vec3Copy(&k->body.ang_vel, &r->body.ang_vel);
    RR_vec3Copy(&r->body.ang_vel, &r->body.ang_vel_next);
    r->body.ang_mom.x = r->body.params.inertia.x * r->body.ang_vel.x;
    r->body.ang_mom.y = r->body.params.inertia.y * r->body.ang_vel.y;
    r->body.ang_mom.z = r->body.params.inertia.z * r->body.ang_vel.z;
    RR_vec3Add(&r->body.ang_impulse, &r->body.ang_mom, &r->body.ang_mom);
    r->body.ang_vel.x = r->body.ang_vel.x * r->body.params.inv_inertia.x;
    r->body.ang_vel.y = r->body.ang_vel.y * r->body.params.inv_inertia.y;
    r->body.ang_vel.z = r->body.ang_vel.z * r->body.params.inv_inertia.z;
    RR_vec4Copy(&k->body.quat, &r->body.quat);
    RR_vec4Copy(&k->body.quat_next, &r->body.quat_next);
    k->tumbling = 1;
    k->rider_on = 0;
    r->on_bike = 0;
    RR_bodyClearForces(&r->body);
    RR_bodyClearImpulses(&r->body);
    r->attacking = 0;
    r->can_attack = 0;
    r->blow_live = 0;
    r->attack_time = 0.0f;
    r->attack_anim_time = 0.0f;
    r->state = RIDER_STATE_AIR;
    r->new_state = RIDER_STATE_AIR;
    r->body.flags = BODY_FLAG_NO_REST;
    r->health = 0.0f;
    if (r->racer->view >= 0) {
        n = RR_randI(350) / 100;
        if (n == 0) {
            g_camera_mode[r->racer->view] = CAMERA_MODE_RIDER_TO_BIKE;
        } else if (n == 1) {
            g_camera_mode[r->racer->view] = CAMERA_MODE_ORBIT_SLOW;
        } else {
            g_camera_mode[r->racer->view] = CAMERA_MODE_BIKE_TO_RIDER;
        }
    }
}

void RR_bikeRiderMergeMass(Bike *k, Rider *r) {
    f32 m;
    f32 total;

    m = k->body.params.mass;
    total = m + r->body.params.mass;
    k->body.params.mass = total;
    m = total / m;
    RR_vec3Scale(&k->body.params.inertia, &k->body.params.inertia, m);
    RR_vec3Scale(&k->body.params.inv_inertia, &k->body.params.inv_inertia, 1.0f / m);
    r->body.params.mass = k->body.params.mass;
    RR_vec3Copy(&k->body.params.inertia, &r->body.params.inertia);
    RR_vec3Copy(&k->body.params.inv_inertia, &r->body.params.inv_inertia);
}

void RR_bikeRiderGetOn(Bike *k, Rider *r) {
    k->rider_on = 1;
    k->rider = r;
    r->on_bike = 1;
    r->bike = k;
    r->launch_me = 0;
    RR_hitInfoClear(&r->blame);
    RR_bikeRiderMergeMass(k, r);
    RR_vec3Copy(&k->body.vel, &r->body.vel_next);
    RR_riderUpdate(r);
}

s32 RR_riderAddWeapon(Rider *r, s32 n) {
    Bike *k = r->bike;

    if (k->weapon_count[n] < WEAPON_MAX_CARRIED) {
        k->weapon_count[n] = k->weapon_count[n] + 1;
        r->weapon_selected = n;
        return 1;
    }
    return 0;
}

s32 RR_riderEvent(Rider *r, s32 event) {
    s32 n = WEAPON_NONE;
    s32 ok;

    switch (event) {
        case PICKUP_DOUBLE_DAMAGE:
            r->power_up = POWER_UP_DOUBLE_DAMAGE;
            r->power_up_time = s_damage_x2_time.v;
            break;
        case PICKUP_QUAD_DAMAGE:
            r->power_up = POWER_UP_QUAD_DAMAGE;
            r->power_up_time = s_damage_x4_time.v;
            break;
        case PICKUP_REPAIR:
            r->bike->health += 38.0f;
            if (r->bike->health > r->bike->max_health) {
                r->bike->health = r->bike->max_health;
            }
            break;
        case PICKUP_BANANA:
            n = WEAPON_BANANA;
            break;
        case PICKUP_BASEBALL_BAT:
            n = WEAPON_BASEBALL_BAT;
            break;
        case PICKUP_BATON:
            n = WEAPON_BATON;
            break;
        case PICKUP_CATTLE_PROD:
            n = WEAPON_CATTLE_PROD;
            break;
        case PICKUP_CHAIN:
            n = WEAPON_CHAIN;
            break;
        case PICKUP_HAMMER:
            n = WEAPON_HAMMER;
            break;
        case PICKUP_LEAD_PIPE:
            n = WEAPON_LEAD_PIPE;
            break;
        case PICKUP_NUNCHAKU:
            n = WEAPON_NUNCHAKU;
            break;
        case PICKUP_PIPE_WRENCH:
            n = WEAPON_PIPE_WRENCH;
            break;
        case PICKUP_POOL_CUE:
            n = WEAPON_POOL_CUE;
            break;
        case PICKUP_MACE_SPRAY:
            n = WEAPON_MACE_SPRAY;
            break;
        case PICKUP_TAZER:
            n = WEAPON_TAZER;
            break;
        case PICKUP_SPIKED_CLUB:
            n = WEAPON_SPIKED_CLUB;
            break;
    }
    if (n != WEAPON_NONE) {
        ok = RR_riderAddWeapon(r, n);
    } else {
        ok = 1;
    }
    if (ok) {
        RR_sfxWeaponGet(WEAPON_GET_FOUND, r);
    }
    return ok;
}
