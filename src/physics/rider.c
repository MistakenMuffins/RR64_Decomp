// Riders (0x80034F60 - 0x80037AB0): setting up a rider's rigid body and the ground under his feet and
// head, gravity and drag, the ground forces, getting on and off the bike, and rider events.
#include "common.h"
#include "audio/sfx.h"
#include "core/util.h"
#include "core/vec.h"
#include "gfx/camera.h"
#include "gfx/video.h"
#include "physics/attack.h"
#include "physics/bike.h"
#include "physics/body.h"
#include "physics/collide.h"
#include "physics/contact.h"
#include "physics/rider.h"
#include "race/race_event.h"
#include "race/race_load.h"
#include "world/obj.h"
#include "world/particle.h"

s32 g_racer_skins[SKIN_COP_LAST + 1] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9,
    10, 11, 12, 13, 14, 15, 16, 17, 18, 19,
    20, 21, 22, 23, 24, 25, 26, 27, 28, 29,
    30, 31, 32, 33, 34, 35, 36, 37, 38, 39,
    40, 41, 42, 43, 44,
};

// Where the ground is looked for: below his feet and his head, this far from his middle along axis_z. Obj coordinates
// are in quarters, hence the 4.0 and 0.25 below.
#define RIDER_END_OFFSET 0.6f
#define RIDER_END_RADIUS 0.3f

// Index in Rider.obj and Rider.depth.
enum {
    FEET = 0,
    HEAD = 1
};

// By PICKUP_: the seconds it lasts. Only the two damage ones are read.
static f32 s_pickup_time[PICKUP_CHAIN + 1] = {
    0.0f,
    25.0f, // PICKUP_DOUBLE_DAMAGE
    25.0f, // PICKUP_QUAD_DAMAGE
    25.0f, // PICKUP_REPAIR
    0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, // the weapons
};

void RR_bikeRiderGetOff(Bike *bike, Rider *rider);

// Fills in the body of a rider off the bike: 40 of mass, inertia, friction and drag, and two spheres (hips and upper
// body), placed for the way he sits on his kind of bike (RIDER_KIND_).
void RR_riderBodyParams(Body *body, s32 kind) {
    body->params.mass = 40.0f;
    body->params.radius = 0.3f;
    body->params.max_radius = 0.9f;
    body->params.inertia.x = 28.0f;
    body->params.inertia.y = 28.0f;
    body->params.inertia.z = 7.0f;
    body->params.inv_inertia.x = 0.035714287f;
    body->params.inv_inertia.y = 0.035714287f;
    body->params.inv_inertia.z = 0.14285715f;
    body->params.friction_kind = FRICTION_KIND_PERSON;
    body->params.drag_scale = 0.25f;
    if (kind == RIDER_KIND_SPORT) {
        body->params.spheres.count = 2;
        body->params.spheres.p[0].y = 0.0f;
        body->params.spheres.p[0].z = 0.0f;
        body->params.spheres.r[0] = 0.3f;
        body->params.spheres.p[1].y = 0.0f;
        body->params.spheres.r[1] = 0.25f;
        body->params.spheres.p[0].x = -0.01f;
        body->params.spheres.p[1].x = 0.22f;
        body->params.spheres.p[1].z = 0.32f;
    } else if (kind == RIDER_KIND_CRUISER) {
        body->params.spheres.count = 2;
        body->params.spheres.p[0].y = 0.0f;
        body->params.spheres.r[0] = 0.3f;
        body->params.spheres.p[1].y = 0.0f;
        body->params.spheres.r[1] = 0.25f;
        body->params.spheres.p[0].x = -0.06f;
        body->params.spheres.p[0].z = 0.08f;
        body->params.spheres.p[1].x = 0.11f;
        body->params.spheres.p[1].z = 0.42f;
    }
}

// Makes such a body (RR_riderBodyParams) that stands upright at the origin without any motion: places, speeds, forces
// and impulses are 0, the axes are the world's, and that for now and for the next step alike.
void RR_riderBodyReset(Body *body, s32 kind) {
    RR_riderBodyParams(body, kind);
    body->flags = 0;
    RR_vec3Zero(&body->pos);
    RR_vec3Zero(&body->vel);
    body->speed = 0.0f;
    RR_vec3Zero(&body->accel);
    RR_vec3Zero(&body->pos_next);
    RR_vec3Zero(&body->vel_next);
    body->speed_next = 0.0f;
    RR_vec3Zero(&body->ang_vel_next);
    RR_vec3Zero(&body->euler_next);
    body->axis_x_next.x = 1.0f;
    body->axis_x_next.y = 0.0f;
    body->axis_x_next.z = 0.0f;
    body->axis_z_next.x = 0.0f;
    body->axis_z_next.y = 0.0f;
    body->axis_z_next.z = 1.0f;
    body->axis_y_next.x = 0.0f;
    body->axis_y_next.y = 1.0f;
    body->axis_y_next.z = 0.0f;
    body->quat_next.x = 0.0f;
    body->quat_next.y = 0.0f;
    body->quat_next.z = 0.0f;
    body->quat_next.w = 1.0f;
    RR_vec3Zero(&body->force);
    RR_vec3Zero(&body->impulse);
    RR_vec3Zero(&body->euler);
    body->axis_x.x = 1.0f;
    body->axis_x.y = 0.0f;
    body->axis_x.z = 0.0f;
    body->axis_z.x = 0.0f;
    body->axis_z.y = 0.0f;
    body->axis_z.z = 1.0f;
    body->axis_y.x = 0.0f;
    body->axis_y.y = 1.0f;
    body->axis_y.z = 0.0f;
    body->quat.x = 0.0f;
    body->quat.y = 0.0f;
    body->quat.z = 0.0f;
    body->quat.w = 1.0f;
    RR_vec3Zero(&body->ang_vel);
    RR_vec3Zero(&body->ang_mom);
    RR_vec3Zero(&body->torque);
    RR_vec3Zero(&body->ang_impulse);
    RR_vec3Zero(&body->step);
    body->spheres_ready = 0;
}

// Makes a rider ready for a race or after a crash: full health, doing nothing and off the bike. Who he is and his
// power-up stay.
// His body, ground, attack, nearest racers, daze and pose go back to their start, his two collision nodes point to him,
// and a weapon's effect still on show is hidden. RR_bikeRiderGetOn comes after it.
void RR_riderReset(Rider *rider) {
    rider->state = RIDER_STATE_AIR;
    rider->new_state = RIDER_STATE_AIR;
    RR_riderBodyReset(&rider->body, rider->kind);
    rider->ground_normal.x = 0.0f;
    rider->ground_normal.y = 0.0f;
    rider->ground_normal.z = 1.0f;
    rider->depth[FEET] = 0.0f;
    rider->depth[HEAD] = 0.0f;
    RR_objInit(&rider->obj[FEET]);
    RR_objInit(&rider->obj[HEAD]);
    rider->off_world = 0;
    rider->health = rider->max_health;
    rider->nearest = NULL;
    rider->nearest_dist = FLT_MAX;
    rider->next_nearest = NULL;
    rider->next_nearest_dist = FLT_MAX;
    RR_vec3Zero(&rider->blow_dir);
    rider->blow_speed = 30.0f;
    rider->attack_side = 1.0f;
    rider->hold_from = 0.0f;
    rider->attack_timer = 0.0f;
    rider->attack_time = 0.0f;
    rider->attack_anim_time = 0.0f;
    rider->move = &g_attack_moves[rider->kind][ATTACK_MOVE_PUNCH_TAP];
    rider->combo_window = 0.2f;
    rider->attacking = 0;
    rider->can_attack = 1;
    rider->blow_released = 0;
    rider->blow_live = 0;
    rider->has_hit = 0;
    rider->blow_done = 0;
    rider->on_bike = 0;
    rider->launch_me = 0;
    rider->bike = NULL;
    rider->link[0].type = COLLIDE_TYPE_RIDER;
    rider->link[0].owner = rider;
    rider->link[0].next = 0;
    rider->link[1].type = COLLIDE_TYPE_RIDER;
    rider->link[1].owner = rider;
    rider->link[1].next = 0;
    rider->show_weapon = 0;
    rider->weapon_posed = 0;
    rider->weapon_model = -1;
    rider->daze_timer = 0.0f;
    rider->blind_time = 0.0f;
    rider->stun_time = 0.0f;
    rider->fall_pose = FALL_POSE_FLYING;
    rider->lying = 0;
    RR_vec3Zero(&rider->draw_pos);
    RR_effectHide(rider->weapon_effect);
    rider->weapon_effect = NULL;
}

// Sets a rider up for place racer in g_racers at the start of a race: who he is, no power-up, 1100 of health; the rest
// is RR_riderReset.
void RR_riderInit(Rider *rider, s32 racer, s32 character) {
    rider->character = character;
    rider->racer = &g_racers[racer];
    rider->power_up = POWER_UP_NONE;
    rider->power_up_time = 0.0f;
    rider->weapon_node = NULL;
    rider->weapon_effect = NULL;
    rider->max_health = 1100.0f;
    RR_riderReset(rider);
}

// Wider spheres for a rider who lies on the ground: two of 0.35, a little in front of his middle. Their heights along
// his body stay.
void RR_riderSpheresLying(Body *body) {
    body->params.spheres.count = 2;
    body->params.spheres.r[0] = 0.35f;
    body->params.spheres.r[1] = 0.35f;
    body->params.spheres.p[0].x = 0.04f;
    body->params.spheres.p[1].x = 0.04f;
}

// A rider off the bike meets the ground: pushes him off it where his feet or head are too deep in, lifts him out, and
// sets new_state.
// The ground is looked up under both ends, 0.6 from his middle. An end more than 0.15 deep gets an impulse that stops
// it (RR_bodyContactImpulse), with a quarter of its turn, and spray near a camera; when it is the head he lies from now
// on. Then he is moved by the deeper end: up by all but 0.15 of it, or by half if it is less (down if he is just above
// the ground). Higher than GROUND_DEPTH_AIR he is in the air; he is on the ground again when an end is in it.
// off_world: neither end found ground, then 0 is the ground's height.
void RR_riderGroundContacts(Rider *rider) {
    Body *body;
    Vec3f feet;
    Vec3f head;
    Vec3f impulse_vec;
    Vec3f normal;
    Vec3f turn;
    Vec3f arm;
    f32 feet_depth;
    f32 head_depth;
    f32 max_impulse;
    f32 depth;

    body = &rider->body;
    // How deep are his feet and his head in the ground?
    RR_vec3Copy(&rider->body.pos, &feet);
    feet.x += body->axis_z.x * -RIDER_END_OFFSET;
    feet.y += body->axis_z.y * -RIDER_END_OFFSET;
    feet.z += body->axis_z.z * -RIDER_END_OFFSET;
    rider->obj[FEET].x = feet.x * 4.0f;
    rider->obj[FEET].y = feet.y * 4.0f;
    rider->obj[FEET].z = (feet.z + body->params.max_radius) * 4.0f;
    if (RR_objUpdateGround(&rider->obj[FEET])) {
        feet_depth = rider->obj[FEET].z * 0.25f - (feet.z - RIDER_END_RADIUS);
        rider->off_world = 0;
    } else {
        feet_depth = 0.0f - (feet.z - RIDER_END_RADIUS);
        rider->off_world = 1;
    }
    RR_vec3Copy(&body->pos, &head);
    head.x += body->axis_z.x * RIDER_END_OFFSET;
    head.y += body->axis_z.y * RIDER_END_OFFSET;
    head.z += body->axis_z.z * RIDER_END_OFFSET;
    rider->obj[HEAD].x = head.x * 4.0f;
    rider->obj[HEAD].y = head.y * 4.0f;
    rider->obj[HEAD].z = (head.z + body->params.max_radius) * 4.0f;
    if (RR_objUpdateGround(&rider->obj[HEAD])) {
        if (rider->off_world) {
            feet_depth = 0.0f;
        }
        head_depth = rider->obj[HEAD].z * 0.25f - (head.z - RIDER_END_RADIUS);
        rider->off_world = 0;
    } else if (rider->off_world) {
        head_depth = 0.0f - (head.z - RIDER_END_RADIUS);
    } else {
        head_depth = 0.0f;
    }
    // Push him off where they are too deep, first the feet, then the head.
    max_impulse = 0.0f;
    if (feet_depth > 0.15f) {
        f32 impulse;

        RR_vec3Sub(&feet, &body->pos, &arm);
        RR_vec3Copy(&rider->obj[FEET].normal, &normal);
        impulse = RR_bodyContactImpulse(body, &normal, &arm, 0.85f, 0);
        max_impulse = (max_impulse < impulse) ? impulse : max_impulse;
        RR_vec3Scale(&normal, &impulse_vec, impulse);
        RR_vec3AddMaxLength(&body->impulse, &impulse_vec, &body->impulse);
        RR_vec3Cross(&arm, &impulse_vec, &turn);
        RR_vec3Scale(&turn, &turn, 0.25f);
        RR_vec3AddMaxLength(&body->ang_impulse, &turn, &body->ang_impulse);
        if (RR_instNearView(rider->inst)) {
            RR_wheelSprayAdd(&feet, &body->vel, &normal, rider->obj[FEET].surface, rider->racer->is_cpu);
        }
    }
    if (head_depth > 0.15f) {
        f32 impulse;

        RR_vec3Sub(&head, &body->pos, &arm);
        RR_vec3Copy(&rider->obj[HEAD].normal, &normal);
        impulse = RR_bodyContactImpulse(body, &normal, &arm, 0.85f, 0);
        max_impulse = (max_impulse < impulse) ? impulse : max_impulse;
        RR_vec3Scale(&normal, &impulse_vec, impulse);
        RR_vec3AddMaxLength(&body->impulse, &impulse_vec, &body->impulse);
        RR_vec3Cross(&arm, &impulse_vec, &turn);
        RR_vec3Scale(&turn, &turn, 0.25f);
        RR_vec3AddMaxLength(&body->ang_impulse, &turn, &body->ang_impulse);
        if (RR_instNearView(rider->inst)) {
            RR_wheelSprayAdd(&head, &body->vel, &normal, rider->obj[HEAD].surface, rider->racer->is_cpu);
        }
        rider->lying = 1;
        RR_riderSpheresLying(body);
    }
    if (max_impulse > 20.0f) {
        RR_sfxRiderImpact(rider, max_impulse);
    }
    // One end far below the ground and the other not: that ground is above him, do not lift him onto it.
    if (feet_depth > 10.0f && head_depth < 8.0f) {
        feet_depth = 0.0f;
    } else if (head_depth > 10.0f && feet_depth < 8.0f) {
        head_depth = 0.0f;
    }
    // Lift him by the deeper of the two.
    depth = (feet_depth > head_depth) ? feet_depth : head_depth;
    if (depth < GROUND_DEPTH_AIR) {
        depth = 0.0f;
        rider->new_state = RIDER_STATE_AIR;
    } else if (rider->state == RIDER_STATE_AIR && depth > 0.0f) {
        rider->new_state = RIDER_STATE_GROUND;
    }
    if (depth < 0.15f) {
        depth *= 0.5f;
        body->pos.z += depth;
    } else {
        depth -= 0.15f;
        body->pos.z += depth;
    }
}

// Works out how deep his feet and head will be in the ground after this step (Rider.depth, < 0: above it), for the
// ground forces of the next one.
// The ground is looked up under both ends at pos_next. If one end finds ground far above it and the other does not, the
// first is taken for both and both look afresh next time.
void RR_riderGroundHeights(Rider *rider) {
    Body *body;
    Vec3f feet;
    Vec3f head;

    body = &rider->body;
    RR_vec3Copy(&rider->body.pos_next, &feet);
    feet.x += body->axis_z_next.x * -RIDER_END_OFFSET;
    feet.y += body->axis_z_next.y * -RIDER_END_OFFSET;
    feet.z += body->axis_z_next.z * -RIDER_END_OFFSET;
    rider->obj[FEET].x = feet.x * 4.0f;
    rider->obj[FEET].y = feet.y * 4.0f;
    rider->obj[FEET].z = (feet.z + body->params.max_radius) * 4.0f;
    RR_objUpdateGround(&rider->obj[FEET]);
    RR_vec3Copy(&rider->obj[FEET].normal, &rider->ground_normal);
    rider->depth[FEET] = rider->obj[FEET].z * 0.25f - (feet.z - RIDER_END_RADIUS);
    RR_vec3Copy(&rider->body.pos_next, &head);
    head.x += body->axis_z_next.x * RIDER_END_OFFSET;
    head.y += body->axis_z_next.y * RIDER_END_OFFSET;
    head.z += body->axis_z_next.z * RIDER_END_OFFSET;
    rider->obj[HEAD].x = head.x * 4.0f;
    rider->obj[HEAD].y = head.y * 4.0f;
    rider->obj[HEAD].z = (head.z + body->params.max_radius) * 4.0f;
    RR_objUpdateGround(&rider->obj[HEAD]);
    rider->depth[HEAD] = rider->obj[HEAD].z * 0.25f - (head.z - RIDER_END_RADIUS);
    if (rider->depth[FEET] > 8.0f && rider->depth[HEAD] < 2.0f) {
        rider->depth[HEAD] = rider->depth[FEET];
        rider->obj[FEET].same_cell = 0;
        rider->obj[FEET].prev_tri[0] = NULL;
        rider->obj[HEAD].same_cell = 0;
        rider->obj[HEAD].prev_tri[0] = NULL;
    } else if (rider->depth[HEAD] > 8.0f && rider->depth[FEET] < 2.0f) {
        rider->depth[FEET] = rider->depth[HEAD];
        rider->obj[FEET].same_cell = 0;
        rider->obj[FEET].prev_tri[0] = NULL;
        rider->obj[HEAD].same_cell = 0;
        rider->obj[HEAD].prev_tri[0] = NULL;
    }
}

// Ground forces on a rider who is off the bike and has at most one end near the ground: called by RR_riderGroundForces.
// At his deeper end a force along the ground's normal is worked out that, together with its friction and the turning it
// causes, just cancels the downward force there; it never pulls. Then each end within 0.3 of the ground gets a spring
// force (RR_groundSpringForce) and its friction against the way it slides. All are added to force and torque. See
// ORIGINAL BUG below.
void RR_riderGroundForcesOneEnd(Rider *rider) {
    Body *body;
    Vec3f normal;
    Vec3f arm;
    Vec3f slide_dir;
    Vec3f torque_x_arm;
    Vec3f spin_vel;
    Vec3f push;
    Vec3f drag;
    Vec3f push_torque;
    Vec3f drag_torque;
    f32 friction_factor;
    f32 mass_over_inertia;
    f32 arm_sq;
    f32 normal_arm;
    f32 slide_arm;
    f32 denom;
    f32 load;
    f32 friction;

    body = &rider->body;
    // The deeper end: normal, arm from the middle of the body, friction.
    if (rider->depth[FEET] > rider->depth[HEAD]) {
        RR_vec3Copy(&rider->obj[FEET].normal, &normal);
        arm.x = rider->obj[FEET].x * 0.25f - rider->body.pos_next.x;
        arm.y = rider->obj[FEET].y * 0.25f - rider->body.pos_next.y;
        arm.z = rider->obj[FEET].z * 0.25f - rider->body.pos_next.z;
        friction_factor = g_surface_props[rider->obj[FEET].surface].friction[FRICTION_SLIDE] *
            g_physics.slide_friction[body->params.friction_kind];
        RR_vec3Copy(&rider->body.vel_next, &slide_dir);
    } else {
        RR_vec3Copy(&rider->obj[HEAD].normal, &normal);
        arm.x = rider->obj[HEAD].x * 0.25f - rider->body.pos_next.x;
        arm.y = rider->obj[HEAD].y * 0.25f - rider->body.pos_next.y;
        arm.z = rider->obj[HEAD].z * 0.25f - rider->body.pos_next.z;
        friction_factor = g_surface_props[rider->obj[HEAD].surface].friction[FRICTION_SLIDE] *
            g_physics.slide_friction[body->params.friction_kind];
        RR_vec3Copy(&rider->body.vel_next, &slide_dir);
    }
    // The direction it slides in.
    RR_vec3Cross(&body->ang_vel_next, &arm, &spin_vel);
    RR_vec3Add(&slide_dir, &spin_vel, &slide_dir);
    RR_vec3Cross(&body->torque, &arm, &torque_x_arm);
    RR_vec3Reject(&slide_dir, &normal, &slide_dir);
    RR_vec3Normalize(&slide_dir);
    // The force along the normal that, with its friction, keeps the end from being pushed down.
    mass_over_inertia = body->params.mass * body->params.inv_inertia.y;
    arm_sq = mass_over_inertia * RR_vec3Dot(&arm, &arm);
    normal_arm = RR_vec3Dot(&normal, &arm);
    slide_arm = RR_vec3Dot(&slide_dir, &arm);
    denom = normal.z - friction_factor * slide_dir.z + arm_sq * normal.z - mass_over_inertia * normal_arm * arm.z -
        arm_sq * friction_factor * slide_dir.z + mass_over_inertia * friction_factor * slide_arm * arm.z;
    load = -body->force.z - mass_over_inertia * torque_x_arm.z;
    if (denom != 0.0f) {
        load /= denom;
    }
    if (load < 0.0f) {
        load = 0.0f;
    }
    push.x = load * normal.x;
    push.y = load * normal.y;
    push.z = load * normal.z;
    // ORIGINAL BUG (likely): the load was worked out for friction_factor, but the surface's part of it is left out
    // here. He is slowed down as on the road: too much on dirt and grass, too little in water. Probably meant:
    // friction_factor * load, as the spring force's friction below.
    friction = g_physics.slide_friction[body->params.friction_kind] * load;
    RR_vec3Add(&body->force, &push, &body->force);
    RR_vec3Cross(&arm, &push, &push_torque);
    RR_vec3Add(&body->torque, &push_torque, &body->torque);
    drag.x = -friction * slide_dir.x;
    drag.y = -friction * slide_dir.y;
    drag.z = -friction * slide_dir.z;
    RR_vec3Add(&body->force, &drag, &body->force);
    RR_vec3Cross(&arm, &drag, &drag_torque);
    RR_vec3Add(&body->torque, &drag_torque, &body->torque);
    // The spring force and its friction, at the feet.
    if (rider->depth[FEET] > GROUND_DEPTH_AIR) {
        arm.x = rider->obj[FEET].x * 0.25f - rider->body.pos_next.x;
        arm.y = rider->obj[FEET].y * 0.25f - rider->body.pos_next.y;
        arm.z = rider->obj[FEET].z * 0.25f - rider->body.pos_next.z;
        load = RR_groundSpringForce(rider->depth[FEET], &rider->obj[FEET].normal, body->params.mass);
        RR_vec3Scale(&rider->obj[FEET].normal, &push, load);
        RR_vec3Cross(&arm, &push, &push_torque);
        RR_vec3Add(&body->force, &push, &body->force);
        RR_vec3Add(&body->torque, &push_torque, &body->torque);
        if (load > 0.0f) {
            RR_vec3Copy(&body->vel_next, &slide_dir);
            RR_vec3Copy(&rider->obj[FEET].normal, &normal);
            RR_vec3Cross(&body->ang_vel_next, &arm, &spin_vel);
            RR_vec3Add(&slide_dir, &spin_vel, &slide_dir);
            RR_vec3Reject(&slide_dir, &normal, &slide_dir);
            RR_vec3Normalize(&slide_dir);
            friction = g_surface_props[rider->obj[FEET].surface].friction[FRICTION_SLIDE] *
                g_physics.slide_friction[body->params.friction_kind] * load;
            RR_vec3Scale(&slide_dir, &drag, -friction);
            RR_vec3Add(&body->force, &drag, &body->force);
            RR_vec3Cross(&arm, &drag, &drag_torque);
            RR_vec3Add(&body->torque, &drag_torque, &body->torque);
        }
    }
    // And at the head.
    if (rider->depth[HEAD] > GROUND_DEPTH_AIR) {
        arm.x = rider->obj[HEAD].x * 0.25f - rider->body.pos_next.x;
        arm.y = rider->obj[HEAD].y * 0.25f - rider->body.pos_next.y;
        arm.z = rider->obj[HEAD].z * 0.25f - rider->body.pos_next.z;
        load = RR_groundSpringForce(rider->depth[HEAD], &rider->obj[HEAD].normal, body->params.mass);
        RR_vec3Scale(&rider->obj[HEAD].normal, &push, load);
        RR_vec3Cross(&arm, &push, &push_torque);
        RR_vec3Add(&body->force, &push, &body->force);
        RR_vec3Add(&body->torque, &push_torque, &body->torque);
        if (load > 0.0f) {
            // No effect: copies arm onto itself.
            RR_vec3Copy(&arm, &arm);
            RR_vec3Copy(&body->vel_next, &slide_dir);
            RR_vec3Copy(&rider->obj[HEAD].normal, &normal);
            RR_vec3Cross(&body->ang_vel_next, &arm, &spin_vel);
            RR_vec3Add(&slide_dir, &spin_vel, &slide_dir);
            RR_vec3Reject(&slide_dir, &normal, &slide_dir);
            RR_vec3Normalize(&slide_dir);
            friction = g_surface_props[rider->obj[HEAD].surface].friction[FRICTION_SLIDE] *
                g_physics.slide_friction[body->params.friction_kind] * load;
            RR_vec3Scale(&slide_dir, &drag, -friction);
            RR_vec3Add(&body->force, &drag, &body->force);
            RR_vec3Cross(&arm, &drag, &drag_torque);
            RR_vec3Add(&body->torque, &drag_torque, &body->torque);
        }
    }
}

// Ground forces on a rider who is off the bike. With one end more than 0.15 above the ground,
// RR_riderGroundForcesOneEnd does it.
// With feet and head both near the ground the downward force is shared between the two ends (two equations: the sum of
// the loads, and their pitching torque), neither below 0. Each load gives a push along the normal and friction against
// the way that end slides, then each end within 0.3 of the ground gets a spring force and that one's friction. All are
// added to force and torque. See ORIGINAL BUG below.
void RR_riderGroundForces(Rider *rider) {
    Body *body;
    Vec3f normal[2];
    Vec3f arm[2];
    Vec3f slide_dir[2];
    Vec3f torque_x_arm[2];
    Vec3f unit_torque[2];
    Vec3f spin_vel[2];
    Vec3f push[2];
    Vec3f drag[2];
    Vec3f push_torque[2];
    Vec3f drag_torque[2];
    Vec3f side;
    Vec3f up;
    f32 speed[2];       // UNUSED: set, never read
    f32 load[2];
    f32 friction[2];
    f32 arm_sq[2];      // UNUSED: set, never read
    f32 mass_over_inertia;
    f32 total_load;
    f32 pitch_arm_feet;
    f32 pitch_arm_head;
    f32 pitch_torque;
    f32 denom;
    f32 inv_denom;
    s32 i;
    Obj *ground;
    f32 *surface_friction;
    f32 *body_friction;

    body = &rider->body;
    if (rider->depth[FEET] < -0.15f || rider->depth[HEAD] < -0.15f) {
        RR_riderGroundForcesOneEnd(rider);
        return;
    }
    // Each end's normal, arm from the middle of the body, and torque per unit of force.
    RR_vec3Copy(&rider->obj[FEET].normal, &normal[FEET]);
    arm[FEET].x = rider->obj[FEET].x * 0.25f - rider->body.pos_next.x;
    arm[FEET].y = rider->obj[FEET].y * 0.25f - rider->body.pos_next.y;
    arm[FEET].z = rider->obj[FEET].z * 0.25f - rider->body.pos_next.z;
    RR_vec3Copy(&rider->body.vel_next, &slide_dir[FEET]);
    RR_vec3Cross(&rider->body.axis_z_next, &normal[FEET], &unit_torque[FEET]);
    RR_vec3Scale(&unit_torque[FEET], &unit_torque[FEET], RIDER_END_OFFSET);
    RR_vec3Copy(&rider->obj[HEAD].normal, &normal[HEAD]);
    arm[HEAD].x = rider->obj[HEAD].x * 0.25f - rider->body.pos_next.x;
    arm[HEAD].y = rider->obj[HEAD].y * 0.25f - rider->body.pos_next.y;
    arm[HEAD].z = rider->obj[HEAD].z * 0.25f - rider->body.pos_next.z;
    RR_vec3Copy(&rider->body.vel_next, &slide_dir[HEAD]);
    // ORIGINAL BUG: the ground's normal at the feet. Where the slope changes between feet and head, the head's share is
    // a little wrong. Meant: normal[HEAD].
    RR_vec3Cross(&rider->body.axis_z_next, &normal[FEET], &unit_torque[HEAD]);
    RR_vec3Scale(&unit_torque[HEAD], &unit_torque[HEAD], -RIDER_END_OFFSET);
    RR_vec3Add(&normal[FEET], &normal[HEAD], &up);
    RR_vec3Normalize(&up);
    RR_vec3Cross(&up, &rider->body.axis_z_next, &side);
    // The directions they slide in.
    RR_vec3Cross(&rider->body.ang_vel_next, &arm[FEET], &spin_vel[FEET]);
    RR_vec3Cross(&rider->body.ang_vel_next, &arm[HEAD], &spin_vel[HEAD]);
    RR_vec3Add(&slide_dir[FEET], &spin_vel[FEET], &slide_dir[FEET]);
    RR_vec3Add(&slide_dir[HEAD], &spin_vel[HEAD], &slide_dir[HEAD]);
    // UNUSED: torque_x_arm is worked out for both ends, never read.
    RR_vec3Cross(&rider->body.torque, &arm[FEET], &torque_x_arm[FEET]);
    RR_vec3Cross(&rider->body.torque, &arm[HEAD], &torque_x_arm[HEAD]);
    RR_vec3Reject(&slide_dir[FEET], &normal[FEET], &slide_dir[FEET]);
    RR_vec3Reject(&slide_dir[HEAD], &normal[HEAD], &slide_dir[HEAD]);
    mass_over_inertia = body->params.mass * body->params.inv_inertia.y;
    arm_sq[FEET] = mass_over_inertia * RR_vec3Dot(&arm[FEET], &arm[FEET]);
    arm_sq[HEAD] = mass_over_inertia * RR_vec3Dot(&arm[HEAD], &arm[HEAD]);
    speed[FEET] = RR_vec3Normalize(&slide_dir[FEET]);
    speed[HEAD] = RR_vec3Normalize(&slide_dir[HEAD]);
    // Two equations for the two loads: their sum is total_load, their torque pitch_torque.
    total_load = -RR_vec3Dot(&rider->body.force, &up);
    pitch_arm_feet = RR_vec3Dot(&unit_torque[FEET], &side);
    pitch_arm_head = RR_vec3Dot(&unit_torque[HEAD], &side);
    // ORIGINAL BUG: the feet are at -axis_z, so both unit_torques are the opposite of what a load really does, and with
    // this sign the loads double the pitching torque instead of cancelling it. He pitches harder on the ground than
    // meant. Meant: no minus here, or the opposite unit_torques.
    pitch_torque = -RR_vec3Dot(&rider->body.torque, &side);
    denom = pitch_arm_head - pitch_arm_feet;
    if (denom != 0.0f) {
        inv_denom = 1.0f / denom;
        load[FEET] = (pitch_arm_head * total_load - pitch_torque) * inv_denom;
        load[HEAD] = (pitch_torque - pitch_arm_feet * total_load) * inv_denom;
    } else {
        load[HEAD] = load[FEET] = total_load * 0.5f;
    }
    // The loads and their friction.
    for (i = 0; i < 2; i++) {
        if (load[i] < 0.0f) {
            load[i] = 0.0f;
        }
        // ORIGINAL BUG (likely): without the surface's friction, as in RR_riderGroundForcesOneEnd.
        friction[i] = g_physics.slide_friction[body->params.friction_kind] * load[i];
        push[i].x = load[i] * normal[i].x;
        push[i].y = load[i] * normal[i].y;
        push[i].z = load[i] * normal[i].z;
        RR_vec3Add(&body->force, &push[i], &body->force);
        RR_vec3Cross(&arm[i], &push[i], &push_torque[i]);
        RR_vec3Add(&body->torque, &push_torque[i], &body->torque);
        drag[i].x = -friction[i] * slide_dir[i].x;
        drag[i].y = -friction[i] * slide_dir[i].y;
        drag[i].z = -friction[i] * slide_dir[i].z;
        RR_vec3Add(&body->force, &drag[i], &body->force);
        RR_vec3Cross(&arm[i], &drag[i], &drag_torque[i]);
        RR_vec3Add(&body->torque, &drag_torque[i], &body->torque);
    }
    // The spring forces and theirs.
    for (i = 0; i < 2; i++) {
        if (rider->depth[i] > GROUND_DEPTH_AIR) {
            arm[i].x = rider->obj[i].x * 0.25f - rider->body.pos_next.x;
            arm[i].y = rider->obj[i].y * 0.25f - rider->body.pos_next.y;
            arm[i].z = rider->obj[i].z * 0.25f - rider->body.pos_next.z;
            load[i] = RR_groundSpringForce(rider->depth[i], &rider->obj[i].normal, body->params.mass);
            RR_vec3Scale(&rider->obj[i].normal, &push[i], load[i]);
            RR_vec3Add(&body->force, &push[i], &body->force);
            RR_vec3Cross(&arm[i], &push[i], &push_torque[i]);
            RR_vec3Add(&body->torque, &push_torque[i], &body->torque);
            if (load[i] > 0.0f) {
                ground = &rider->obj[i];
                surface_friction = &g_surface_props[ground->surface].friction[FRICTION_SLIDE];
                body_friction = &g_physics.slide_friction[body->params.friction_kind];
                friction[i] = *surface_friction * *body_friction * load[i];
                RR_vec3Scale(&slide_dir[i], &drag[i], -friction[i]);
                RR_vec3Add(&body->force, &drag[i], &body->force);
                RR_vec3Cross(&arm[i], &drag[i], &drag_torque[i]);
                RR_vec3Add(&body->torque, &drag_torque[i], &body->torque);
            }
        }
    }
}

// Adds up the forces of a rider off the bike. On it, the bike's are used (RR_bikeForces) and this does nothing.
// In the air there is only air_gravity. On the ground: gravity, drag against his speed and his spin (drag * speed +
// drag_sq * speed^2, times drag_scale), and the ground forces.
void RR_riderGravityDrag(Rider *rider) {
    Body *body;
    Vec3f dir;
    f32 speed;
    f32 drag;

    body = &rider->body;
    if (rider->on_bike == 0) {
        if (rider->state == RIDER_STATE_AIR) {
            body->force.z -= rider->body.params.mass * g_physics.air_gravity;
        } else {
            body->force.z -= rider->body.params.mass * g_physics.gravity;
            RR_vec3Copy(&rider->body.vel_next, &dir);
            speed = RR_vec3Normalize(&dir);
            drag = (g_physics.drag * speed + g_physics.drag_sq * speed * speed);
            drag *= body->params.drag_scale;
            body->force.x -= drag * dir.x;
            body->force.y -= drag * dir.y;
            body->force.z -= drag * dir.z;
            RR_vec3Copy(&rider->body.ang_vel_next, &dir);
            speed = RR_vec3Normalize(&dir);
            drag = (g_physics.drag * speed + g_physics.drag_sq * speed * speed);
            drag *= body->params.drag_scale;
            body->torque.x -= drag * dir.x;
            body->torque.y -= drag * dir.y;
            body->torque.z -= drag * dir.z;
        }
        if (rider->state != RIDER_STATE_AIR) {
            RR_riderGroundForces(rider);
        }
    }
}

// The pushes a rider got on his bike also move the bike, unless it is hopping over something.
// His impulse and angular impulse are joined with the bike's (RR_vec3AddMaxLength), and so is the turn that his impulse
// gives the bike because he sits off its middle.
void RR_riderImpulsesToBike(Rider *rider, Bike *bike) {
    Vec3f offset;
    Vec3f turn;

    if (bike->hop_step == 0) {
        RR_vec3Sub(&rider->body.pos_next, &bike->body.pos_next, &offset);
        RR_vec3Cross(&offset, &rider->body.impulse, &turn);
        RR_vec3AddMaxLength(&rider->body.impulse, &bike->body.impulse, &bike->body.impulse);
        RR_vec3AddMaxLength(&rider->body.ang_impulse, &bike->body.ang_impulse, &bike->body.ang_impulse);
        RR_vec3AddMaxLength(&turn, &bike->body.ang_impulse, &bike->body.ang_impulse);
    }
}

// Moves a rider by one step, on the bike or off it.
// On the bike: throws him off if his speed and the bike's differ too much or health ran out, otherwise he copies the
// bike's body and his place follows from where he sits. Off it: moves his own body (with extra slowing down), meets the
// ground and predicts the next step.
// In between health comes back on the bike (25 a second), and stuns, power-ups and blame run out. Then the weapon's
// body, the heights of his feet and head, a torque that turns him flat on his back or front, and how he falls or lies
// (fall_pose).
void RR_riderUpdate(Rider *rider) {
    Body *body;
    Bike *bike;
    Vec3f lift;
    Vec3f diff_vel;
    Vec3f up_vel;
    Vec3f turn;
    AttackMove *move;
    f32 half;
    f32 scale;
    f32 up;
    f32 pitch;
    f32 roll;

    body = &rider->body;
    bike = rider->bike;
    half = 0.5f;
    // Does he fly off? Up and down the difference in speed counts for half.
    if (rider->on_bike) {
        RR_vec3Sub(&bike->body.vel, &rider->body.vel_next, &diff_vel);
        RR_vec3Scale(&bike->body.axis_z, &up_vel, RR_vec3Dot(&diff_vel, &bike->body.axis_z) * half);
        RR_vec3Sub(&diff_vel, &up_vel, &diff_vel);
        if (RR_vec3Normalize(&diff_vel) >= g_frame_vblanks * 20.0f) {
            rider->launch_me = 1;
            RR_vec3Scale(&diff_vel, &diff_vel, rider->body.params.mass * half * 20.0f);
            RR_vec3Add(&rider->body.impulse, &diff_vel, &rider->body.impulse);
            if (rider->bike->blame.racer == NULL) {
                rider->bike->blame.racer = rider->racer;
                rider->bike->blame.chain = 0;
            }
        }
    }
    if (rider->health == 0.0f) {
        rider->launch_me = 1;
    }
    if (rider->on_bike) {
        if (rider->launch_me) {
            RR_bikeRiderGetOff(rider->bike, rider);
        } else if (rider->bike->state != BIKE_STATE_AIRBORNE && rider->stun_time <= 0.0f && rider->blind_time <= 0.0f &&
                   rider->bike->slide_timer <= 0.0f) {
            RR_hitInfoTick(&rider->bike->blame);
            RR_hitInfoTick(&rider->blame);
        }
    }
    // Stunned or blinded long enough?
    if (rider->blind_time > 0.0f && rider->daze_timer > rider->blind_time) {
        rider->blind_time = rider->daze_timer = 0.0f;
    } else if (rider->stun_time > 0.0f && rider->daze_timer > rider->stun_time) {
        rider->stun_time = rider->daze_timer = 0.0f;
    }
    // Moves with the bike, or on his own.
    if (rider->on_bike && !rider->launch_me) {
        RR_vec4Copy(&bike->body.quat, &body->quat);
        RR_vec3Copy(&bike->body.euler, &body->euler);
        RR_vec3Copy(&bike->body.axis_x, &body->axis_x);
        RR_vec3Copy(&bike->body.axis_z, &body->axis_z);
        RR_vec3Copy(&bike->body.axis_y, &body->axis_y);
        RR_vec3Copy(&bike->body.euler_next, &body->euler_next);
        RR_vec3Copy(&bike->body.axis_x_next, &body->axis_x_next);
        RR_vec3Copy(&bike->body.axis_z_next, &body->axis_z_next);
        RR_vec3Copy(&bike->body.axis_y_next, &body->axis_y_next);
        RR_vec3Copy(&bike->body.vel, &body->vel);
        RR_vec3Copy(&bike->body.vel_next, &body->vel_next);
        RR_vec3Copy(&bike->body.ang_vel, &body->ang_vel);
        RR_vec3Copy(&bike->body.ang_vel_next, &body->ang_vel_next);
        body->pos.x = bike->body.pos.x + half * (bike->params.rider_height * bike->body.axis_z.x) +
            bike->params.rider_x * bike->body.axis_x.x;
        body->pos.y = bike->body.pos.y + half * (bike->params.rider_height * bike->body.axis_z.y) +
            bike->params.rider_x * bike->body.axis_x.y;
        body->pos.z = bike->body.pos.z + half * (bike->params.rider_height * bike->body.axis_z.z) +
            bike->params.rider_x * bike->body.axis_x.z;
        body->pos_next.x = bike->body.pos_next.x + half * (bike->params.rider_height * bike->body.axis_z_next.x) +
            bike->params.rider_x * bike->body.axis_x_next.x;
        body->pos_next.y = bike->body.pos_next.y + half * (bike->params.rider_height * bike->body.axis_z_next.y) +
            bike->params.rider_x * bike->body.axis_x_next.y;
        body->pos_next.z = bike->body.pos_next.z + half * (bike->params.rider_height * bike->body.axis_z_next.z) +
            bike->params.rider_x * bike->body.axis_x_next.z;
    } else {
        RR_bodyIntegrateLinear(body);
        RR_bodyIntegrateAngular(body);
        if (rider->state != RIDER_STATE_AIR && body->speed < 2.0f) {
            scale = 0.9f;
            RR_vec3Scale(&body->vel, &body->vel, scale);
            RR_vec3Scale(&body->ang_vel, &body->ang_vel, scale);
            RR_vec3Scale(&body->ang_mom, &body->ang_mom, scale);
        } else {
            RR_vec3Scale(&body->vel, &body->vel, 0.99f);
        }
        if (rider->state == RIDER_STATE_AIR) {
            scale = 0.99f;
            RR_vec3Scale(&body->ang_vel, &body->ang_vel, scale);
            RR_vec3Scale(&body->ang_mom, &body->ang_mom, scale);
            RR_vec3Scale(&body->ang_vel_next, &body->ang_vel_next, scale);
        } else {
            scale = 0.98f;
            RR_vec3Scale(&body->ang_vel, &body->ang_vel, scale);
            RR_vec3Scale(&body->ang_mom, &body->ang_mom, scale);
            RR_vec3Scale(&body->ang_vel_next, &body->ang_vel_next, scale);
        }
    }
    // Gets better on the bike; what he picked up wears off.
    if (rider->health < rider->max_health && rider->on_bike) {
        rider->health += g_frame_dt * 25.0f;
    }
    if (rider->power_up_time > 0.0f) {
        rider->power_up_time -= g_frame_dt;
        if (rider->power_up_time <= 0.0f) {
            rider->power_up = POWER_UP_NONE;
            rider->power_up_time = 0.0f;
        }
    }
    RR_bodyClearImpulses(body);
    if (!rider->on_bike) {
        RR_riderGroundContacts(rider);
        RR_vec3Scale(&body->axis_x, &lift, 0.24f);
        RR_vec3Add(&body->pos, &lift, &rider->draw_pos);
        rider->state = rider->new_state;
        if (rider->state == RIDER_STATE_AIR) {
            body->flags = BODY_FLAG_NO_REST;
        } else {
            body->flags &= ~BODY_FLAG_NO_REST;
        }
        RR_bodyPredictLinear(body);
        RR_bodyPredictAngular(body);
    } else {
        RR_vec3Copy(&body->pos, &rider->draw_pos);
    }
    // The weapon's body, shortly before the blow is live and after.
    move = rider->move;
    if (move->blinds) {
        if (rider->attack_time >= move->hit_start - 0.1f) {
            RR_weaponBodyUpdate(rider);
        }
    } else if (move->stuns) {
        if (rider->attack_time >= move->hold_time) {
            RR_weaponBodyUpdate(rider);
        }
    } else if (rider->attacking) {
        if (rider->attack_time >= move->hit_start - 0.25f) {
            RR_weaponBodyUpdate(rider);
        }
    }
    RR_bodyStepDelta(body);
    RR_bodyClearForces(body);
    RR_riderGroundHeights(rider);
    if (!rider->on_bike) {
        // Turn him flat on his back (up > 0) or his front.
        up = RR_vec3Dot(&rider->obj[HEAD].normal, &body->axis_x_next);
        if (up > 0.0f) {
            if (up < 0.985f) {
                body->flags &= ~BODY_FLAG_AT_REST;
            }
            if (up > 0.9f) {
                scale = (1.0f - up) * 10.0f;
            } else {
                scale = 1.0f;
            }
            RR_vec3Cross(&body->axis_x_next, &rider->obj[HEAD].normal, &turn);
            RR_vec3Scale(&turn, &turn, scale * 72.0f);
            RR_vec3Add(&body->torque, &turn, &body->torque);
        } else if (up < -0.0f) {
            if (up > -0.985f) {
                body->flags &= ~BODY_FLAG_AT_REST;
            }
            RR_vec3Cross(&body->axis_x_next, &rider->obj[HEAD].normal, &turn);
            RR_vec3Scale(&turn, &turn, -64.0f);
            RR_vec3Add(&body->torque, &turn, &body->torque);
        }
        // Which way he falls or lies.
        if (body->flags & BODY_FLAG_AT_REST) {
            if (!rider->lying) {
                rider->fall_pose = FALL_POSE_AT_REST;
            }
        } else if (body->flags & BODY_FLAG_NO_REST) {
            rider->fall_pose = FALL_POSE_FLYING;
        } else if (RR_vec3Dot(&body->axis_x_next, &body->ang_vel_next) > 3.15f) {
            rider->fall_pose = FALL_POSE_FLYING;
        } else if (rider->fall_pose < FALL_POSE_SLIDING_1 || rider->fall_pose > FALL_POSE_SLIDING_3) {
            roll = fabsf(RR_vec3Dot(&body->axis_z_next, &body->ang_vel_next));
            pitch = fabsf(RR_vec3Dot(&body->axis_y_next, &body->ang_vel_next));
            if (rider->lying || roll < pitch) {
                rider->fall_pose = FALL_POSE_SLIDING_3;
                if (!rider->lying) {
                    rider->lying = 1;
                    RR_riderSpheresLying(body);
                }
            } else {
                rider->fall_pose = RR_randI(2) + FALL_POSE_SLIDING_1;
            }
        }
    }
}

// Undoes RR_bikeRiderMergeMass when the rider comes off: rider and bike get their own masses back.
// The forces and impulses both collected in this step are scaled by new mass / old mass, so that they still give the
// same acceleration. The rider also gets a third sphere: they now cover his whole length.
void RR_bikeRiderSplitMass(Bike *bike, Rider *rider) {
    f32 scale;

    // scale: new mass / old mass.
    scale = 1.0f / rider->body.params.mass;
    RR_riderBodyParams(&rider->body, rider->kind);
    scale *= rider->body.params.mass;
    rider->body.params.spheres.count = 3;
    rider->body.params.spheres.p[0].x = 0.0f;
    rider->body.params.spheres.r[0] = 0.32f;
    rider->body.params.spheres.p[0].y = 0.0f;
    rider->body.params.spheres.p[0].z = 0.0f;
    rider->body.params.spheres.p[1].x = 0.0f;
    rider->body.params.spheres.p[1].z = 0.6f;
    rider->body.params.spheres.p[1].y = 0.0f;
    rider->body.params.spheres.p[2].x = 0.0f;
    rider->body.params.spheres.r[1] = 0.3f;
    rider->body.params.spheres.p[2].z = -0.6f;
    rider->body.params.spheres.p[2].y = 0.0f;
    rider->body.params.spheres.r[2] = 0.28f;
    RR_vec3Scale(&rider->body.force, &rider->body.force, scale);
    RR_vec3Scale(&rider->body.impulse, &rider->body.impulse, scale);
    RR_vec3Scale(&rider->body.torque, &rider->body.torque, scale);
    RR_vec3Scale(&rider->body.ang_impulse, &rider->body.ang_impulse, scale);
    scale = 1.0f / bike->body.params.mass;
    RR_bodyLoadParams(&bike->body, bike->kind);
    scale *= bike->body.params.mass;
    RR_vec3Scale(&bike->body.force, &bike->body.force, scale);
    RR_vec3Scale(&bike->body.impulse, &bike->body.impulse, scale);
    RR_vec3Scale(&bike->body.torque, &bike->body.torque, scale);
    RR_vec3Scale(&bike->body.ang_impulse, &bike->body.ang_impulse, scale);
}

// The rider comes off: each gets its own mass back, and the rider flies on by himself.
// He takes the bike's speed, that of its spin at his seat, the impulses he got and the bike's spin. The bike loses 19
// of health and tumbles, his attack ends, his health is 0 and he is in the air. A player's camera picks one of three
// ways to show the fall. See ORIGINAL BUG below.
void RR_bikeRiderGetOff(Bike *bike, Rider *rider) {
    Vec3f offset;
    Vec3f spin_vel;
    f32 up;
    f32 forward;
    f32 half;
    s32 choice;

    RR_bikeRiderSplitMass(bike, rider);
    rider->bike->health -= 19.0f;
    half = 0.5f;
    up = bike->params.rider_height * half;
    forward = bike->params.rider_x;
    // Where he sits, and how fast the bike's spin moves that place.
    offset.x = up * bike->body.axis_z.x + forward * bike->body.axis_x.x;
    offset.y = up * bike->body.axis_z.y + forward * bike->body.axis_x.y;
    offset.z = up * bike->body.axis_z.z + forward * bike->body.axis_x.z;
    RR_vec3Cross(&bike->body.ang_vel, &offset, &spin_vel);
    RR_vec3Add(&rider->body.vel, &spin_vel, &rider->body.vel);
    rider->body.vel.x += rider->body.impulse.x / rider->body.params.mass;
    rider->body.vel.y += rider->body.impulse.y / rider->body.params.mass;
    rider->body.vel.z += rider->body.impulse.z / rider->body.params.mass;
    RR_vec3Copy(&rider->body.vel, &rider->body.vel_next);
    RR_vec3Copy(&bike->body.ang_vel, &rider->body.ang_vel);
    RR_vec3Copy(&rider->body.ang_vel, &rider->body.ang_vel_next);
    // ORIGINAL BUG (likely): the inertia is along the body's axes, but ang_vel is in the world's. Unless he is upright,
    // his spin changes when he comes off, because the inertia about his length is a quarter of the others. Probably
    // meant: in his own axes, as RR_bodyIntegrateAngular does.
    rider->body.ang_mom.x = rider->body.params.inertia.x * rider->body.ang_vel.x;
    rider->body.ang_mom.y = rider->body.params.inertia.y * rider->body.ang_vel.y;
    rider->body.ang_mom.z = rider->body.params.inertia.z * rider->body.ang_vel.z;
    RR_vec3Add(&rider->body.ang_impulse, &rider->body.ang_mom, &rider->body.ang_mom);
    // ORIGINAL BUG: ang_vel is multiplied by the inverse inertia, but it is not the momentum. No effect, because
    // RR_bodyIntegrateAngular, next in RR_riderUpdate, works ang_vel out again from ang_mom. Meant: ang_mom times it.
    rider->body.ang_vel.x = rider->body.ang_vel.x * rider->body.params.inv_inertia.x;
    rider->body.ang_vel.y = rider->body.ang_vel.y * rider->body.params.inv_inertia.y;
    rider->body.ang_vel.z = rider->body.ang_vel.z * rider->body.params.inv_inertia.z;
    RR_vec4Copy(&bike->body.quat, &rider->body.quat);
    RR_vec4Copy(&bike->body.quat_next, &rider->body.quat_next);
    bike->tumbling = 1;
    bike->rider_on = 0;
    rider->on_bike = 0;
    RR_bodyClearForces(&rider->body);
    RR_bodyClearImpulses(&rider->body);
    rider->attacking = 0;
    rider->can_attack = 0;
    rider->blow_live = 0;
    rider->attack_time = 0.0f;
    rider->attack_anim_time = 0.0f;
    rider->state = RIDER_STATE_AIR;
    rider->new_state = RIDER_STATE_AIR;
    rider->body.flags = BODY_FLAG_NO_REST;
    rider->health = 0.0f;
    // A player's camera shows the fall: 0 and 1 have 100 chances in 350 each.
    if (rider->racer->view >= 0) {
        choice = RR_randI(350) / 100;
        if (choice == 0) {
            g_camera_mode[rider->racer->view] = CAMERA_MODE_RIDER_TO_BIKE;
        } else if (choice == 1) {
            g_camera_mode[rider->racer->view] = CAMERA_MODE_ORBIT_SLOW;
        } else {
            g_camera_mode[rider->racer->view] = CAMERA_MODE_BIKE_TO_RIDER;
        }
    }
}

// Bike and rider become one body with the mass of both; the inertia grows by the same ratio. The rider's body gets the
// same values, as he copies the bike's motion while he sits on it.
void RR_bikeRiderMergeMass(Bike *bike, Rider *rider) {
    f32 ratio;
    f32 total_mass;

    ratio = bike->body.params.mass;     // the bike's own mass for now
    total_mass = ratio + rider->body.params.mass;
    bike->body.params.mass = total_mass;
    ratio = total_mass / ratio;
    RR_vec3Scale(&bike->body.params.inertia, &bike->body.params.inertia, ratio);
    RR_vec3Scale(&bike->body.params.inv_inertia, &bike->body.params.inv_inertia, 1.0f / ratio);
    rider->body.params.mass = bike->body.params.mass;
    RR_vec3Copy(&bike->body.params.inertia, &rider->body.params.inertia);
    RR_vec3Copy(&bike->body.params.inv_inertia, &rider->body.params.inv_inertia);
}

// Puts a rider on a bike: links the two, forgets who was to blame, joins their masses, and gives him the bike's speed
// so that RR_riderUpdate, which places him on the seat, does not throw him off at once.
void RR_bikeRiderGetOn(Bike *bike, Rider *rider) {
    bike->rider_on = 1;
    bike->rider = rider;
    rider->on_bike = 1;
    rider->bike = bike;
    rider->launch_me = 0;
    RR_hitInfoClear(&rider->blame);
    RR_bikeRiderMergeMass(bike, rider);
    RR_vec3Copy(&bike->body.vel, &rider->body.vel_next);
    RR_riderUpdate(rider);
}

// Gives a rider one more weapon of a kind and selects it. Returns 1, or 0 if he has WEAPON_MAX_CARRIED of the kind
// already.
s32 RR_riderAddWeapon(Rider *rider, s32 weapon) {
    Bike *bike = rider->bike;

    if (bike->weapon_count[weapon] < WEAPON_MAX_CARRIED) {
        bike->weapon_count[weapon] = bike->weapon_count[weapon] + 1;
        rider->weapon_selected = weapon;
        return 1;
    }
    return 0;
}

// A rider picks something up (PICKUP_). Returns whether he could take it.
// The two damage ones start a power-up for 25 seconds, a repair gives the bike 38 of health up to its most, and the
// rest are weapons (RR_riderAddWeapon), which he can't take if he carries the most of that kind. With a sound if he
// took it.
s32 RR_riderTakePickup(Rider *rider, s32 pickup) {
    s32 weapon = WEAPON_NONE;
    s32 taken;

    switch (pickup) {
        case PICKUP_DOUBLE_DAMAGE:
            rider->power_up = POWER_UP_DOUBLE_DAMAGE;
            rider->power_up_time = s_pickup_time[PICKUP_DOUBLE_DAMAGE];
            break;
        case PICKUP_QUAD_DAMAGE:
            rider->power_up = POWER_UP_QUAD_DAMAGE;
            rider->power_up_time = s_pickup_time[PICKUP_QUAD_DAMAGE];
            break;
        case PICKUP_REPAIR:
            rider->bike->health += 38.0f;
            if (rider->bike->health > rider->bike->max_health) {
                rider->bike->health = rider->bike->max_health;
            }
            break;
        case PICKUP_BANANA:
            weapon = WEAPON_BANANA;
            break;
        case PICKUP_BASEBALL_BAT:
            weapon = WEAPON_BASEBALL_BAT;
            break;
        case PICKUP_BATON:
            weapon = WEAPON_BATON;
            break;
        case PICKUP_CATTLE_PROD:
            weapon = WEAPON_CATTLE_PROD;
            break;
        case PICKUP_CHAIN:
            weapon = WEAPON_CHAIN;
            break;
        case PICKUP_HAMMER:
            weapon = WEAPON_HAMMER;
            break;
        case PICKUP_LEAD_PIPE:
            weapon = WEAPON_LEAD_PIPE;
            break;
        case PICKUP_NUNCHAKU:
            weapon = WEAPON_NUNCHAKU;
            break;
        case PICKUP_PIPE_WRENCH:
            weapon = WEAPON_PIPE_WRENCH;
            break;
        case PICKUP_POOL_CUE:
            weapon = WEAPON_POOL_CUE;
            break;
        case PICKUP_MACE_SPRAY:
            weapon = WEAPON_MACE_SPRAY;
            break;
        case PICKUP_TAZER:
            weapon = WEAPON_TAZER;
            break;
        case PICKUP_SPIKED_CLUB:
            weapon = WEAPON_SPIKED_CLUB;
            break;
    }
    if (weapon != WEAPON_NONE) {
        taken = RR_riderAddWeapon(rider, weapon);
    } else {
        taken = 1;
    }
    if (taken) {
        RR_sfxWeaponGet(WEAPON_GET_FOUND, rider);
    }
    return taken;
}
