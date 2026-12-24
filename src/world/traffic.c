// Things on the road that move by themselves (0x80074400 - 0x80077778, one original file): props
// that stand, walk and get knocked over, and the vehicles.
#include "common.h"
#include "ultra.h"
#include "ai/path.h"
#include "ai/route.h"
#include "audio/sfx.h"
#include "core/atan.h"
#include "core/bezier2.h"
#include "core/quat.h"
#include "core/util.h"
#include "core/vec.h"
#include "gfx/video.h"
#include "physics/bike.h"
#include "physics/body.h"
#include "physics/contact.h"
#include "world/obj.h"
#include "world/road.h"

// By Prop.walk_kind: speed in m/s, and how fast the animation runs. Nothing uses the last two of each.
static f32 s_walk_speeds[5] = {0.0f, 5.0f, 2.5f, 1.0f, 0.5f};
static f32 s_walk_anim_speeds[5] = {1.0f, 1.5f, 1.0f, 1.0f, 1.0f};

// The ground's forces on a prop (a pedestrian) that has been knocked over, added to its body's force and torque. First
// the end that is deeper in the ground: how hard the ground must push along its normal to keep that end from being
// pressed any deeper, worked out from the weight, the torque and the friction that the push itself causes; never less
// than 0. Friction then works against the end's slide over the ground.
// After that a spring for each end, feet and head, that is less than 0.3 m above the ground: it pushes the end to the
// ground's height (at most as if it were 0.15 m deep), and if it pushes up it causes friction too.
void RR_propContactForces(Prop *prop) {
    Body *body = &prop->body;
    Vec3f normal;
    Vec3f arm;
    Vec3f slide_vel;
    Vec3f torque_x_arm;
    Vec3f arm_x_vel;
    Vec3f spin_vel;
    Vec3f push;
    Vec3f drag;
    Vec3f push_torque;
    Vec3f drag_torque;
    f32 friction;
    f32 mass_over_inertia;
    f32 arm_sq_ratio;
    f32 normal_dot_arm;
    f32 slide_dot_arm;
    f32 divisor;
    f32 push_size;          // along the normal
    f32 drag_size;          // against slide_vel
    f32 normal_speed;

    // The deeper end: normal, friction, arm to it and its speed over the ground.
    if (prop->depth[0] > prop->depth[1]) {
        RR_vec3Copy(&prop->obj[0].normal, &normal);
        friction = g_surface_props[prop->obj[0].surface].friction[FRICTION_SLIDE]
            * g_physics.slide_friction[body->params.friction_kind];
        arm.x = prop->obj[0].x * 0.25f - body->pos_next.x;
        arm.y = prop->obj[0].y * 0.25f - body->pos_next.y;
        arm.z = prop->obj[0].z * 0.25f - body->pos_next.z;
        RR_vec3Copy(&prop->body.vel_next, &slide_vel);
    } else {
        RR_vec3Copy(&prop->obj[1].normal, &normal);
        friction = g_surface_props[prop->obj[1].surface].friction[FRICTION_SLIDE]
            * g_physics.slide_friction[body->params.friction_kind];
        arm.x = prop->obj[1].x * 0.25f - body->pos_next.x;
        arm.y = prop->obj[1].y * 0.25f - body->pos_next.y;
        arm.z = prop->obj[1].z * 0.25f - body->pos_next.z;
        RR_vec3Copy(&prop->body.vel_next, &slide_vel);
    }
    RR_vec3Cross(&body->ang_vel_next, &arm, &spin_vel);
    slide_vel.x += spin_vel.x;
    slide_vel.y += spin_vel.y;
    slide_vel.z += spin_vel.z;
    RR_vec3Cross(&body->torque, &arm, &torque_x_arm);
    normal_speed = RR_vec3Dot(&slide_vel, &normal);
    slide_vel.x -= normal_speed * normal.x;
    slide_vel.y -= normal_speed * normal.y;
    slide_vel.z -= normal_speed * normal.z;
    RR_vec3Cross(&arm, &slide_vel, &arm_x_vel); // UNUSED: nothing reads arm_x_vel
    // The push that keeps this end from getting any deeper, together with the friction it causes.
    mass_over_inertia = body->params.mass * body->params.inv_inertia.y;
    arm_sq_ratio = mass_over_inertia * RR_vec3Dot(&arm, &arm);
    RR_vec3Normalize(&slide_vel);
    normal_dot_arm = RR_vec3Dot(&normal, &arm);
    slide_dot_arm = RR_vec3Dot(&slide_vel, &arm);
    divisor = normal.z - friction * slide_vel.z + arm_sq_ratio * normal.z
        - mass_over_inertia * normal_dot_arm * arm.z - arm_sq_ratio * friction * slide_vel.z
        + mass_over_inertia * friction * slide_dot_arm * arm.z;
    push_size = -body->force.z - mass_over_inertia * torque_x_arm.z;
    if (divisor != 0.0f) {
        push_size /= divisor;
    }
    if (push_size < 0.0f) {
        push_size = 0.0f;
    }
    drag_size = friction * push_size;
    push.x = push_size * normal.x;
    push.y = push_size * normal.y;
    push.z = push_size * normal.z;
    body->force.x += push.x;
    body->force.y += push.y;
    body->force.z += push.z;
    RR_vec3Cross(&arm, &push, &push_torque);
    body->torque.x += push_torque.x;
    body->torque.y += push_torque.y;
    body->torque.z += push_torque.z;
    drag.x = -drag_size * slide_vel.x;
    drag.y = -drag_size * slide_vel.y;
    drag.z = -drag_size * slide_vel.z;
    body->force.x += drag.x;
    body->force.y += drag.y;
    body->force.z += drag.z;
    RR_vec3Cross(&arm, &drag, &drag_torque);
    body->torque.x += drag_torque.x;
    body->torque.y += drag_torque.y;
    body->torque.z += drag_torque.z;
    // The feet: a spring, as deep as they are in the ground.
    if (prop->depth[0] > -0.3f) {
        if (prop->depth[0] > 0.15f) {
            prop->depth[0] = 0.15f;
        }
        arm.x = prop->obj[0].x * 0.25f - prop->body.pos_next.x;
        arm.y = prop->obj[0].y * 0.25f - prop->body.pos_next.y;
        arm.z = prop->obj[0].z * 0.25f - prop->body.pos_next.z;
        push_size = RR_groundSpringForce(prop->depth[0], &prop->obj[0].normal, body->params.mass);
        RR_vec3Scale(&prop->obj[0].normal, &push, push_size);
        RR_vec3Cross(&arm, &push, &push_torque);
        RR_vec3Add(&body->force, &push, &body->force);
        RR_vec3Add(&body->torque, &push_torque, &body->torque);
        if (push_size > 0.0f) {
            RR_vec3Copy(&body->vel_next, &slide_vel);
            RR_vec3Copy(&prop->obj[0].normal, &normal);
            RR_vec3Cross(&body->ang_vel_next, &arm, &spin_vel);
            slide_vel.x += spin_vel.x;
            slide_vel.y += spin_vel.y;
            slide_vel.z += spin_vel.z;
            normal_speed = RR_vec3Dot(&slide_vel, &normal);
            slide_vel.x -= normal_speed * normal.x;
            slide_vel.y -= normal_speed * normal.y;
            slide_vel.z -= normal_speed * normal.z;
            RR_vec3Normalize(&slide_vel);
            drag_size = g_surface_props[prop->obj[0].surface].friction[FRICTION_SLIDE]
                * g_physics.slide_friction[body->params.friction_kind] * push_size;
            RR_vec3Scale(&slide_vel, &drag, -drag_size);
            RR_vec3Add(&body->force, &drag, &body->force);
            RR_vec3Cross(&arm, &drag, &drag_torque);
            RR_vec3Add(&body->torque, &drag_torque, &body->torque);
        }
    }
    // The head, the same way.
    if (prop->depth[1] > -0.3f) {
        if (prop->depth[1] > 0.15f) {
            prop->depth[1] = 0.15f;
        }
        arm.x = prop->obj[1].x * 0.25f - prop->body.pos_next.x;
        arm.y = prop->obj[1].y * 0.25f - prop->body.pos_next.y;
        arm.z = prop->obj[1].z * 0.25f - prop->body.pos_next.z;
        push_size = RR_groundSpringForce(prop->depth[1], &prop->obj[1].normal, body->params.mass);
        RR_vec3Scale(&prop->obj[1].normal, &push, push_size);
        RR_vec3Cross(&arm, &push, &push_torque);
        RR_vec3Add(&body->force, &push, &body->force);
        RR_vec3Add(&body->torque, &push_torque, &body->torque);
        if (push_size > 0.0f) {
            RR_vec3Copy(&arm, &arm);    // UNUSED: copies arm to itself, which does nothing
            RR_vec3Copy(&body->vel_next, &slide_vel);
            RR_vec3Copy(&prop->obj[1].normal, &normal);
            RR_vec3Cross(&body->ang_vel_next, &arm, &spin_vel);
            slide_vel.x += spin_vel.x;
            slide_vel.y += spin_vel.y;
            slide_vel.z += spin_vel.z;
            normal_speed = RR_vec3Dot(&slide_vel, &normal);
            slide_vel.x -= normal_speed * normal.x;
            slide_vel.y -= normal_speed * normal.y;
            slide_vel.z -= normal_speed * normal.z;
            RR_vec3Normalize(&slide_vel);
            drag_size = g_surface_props[prop->obj[1].surface].friction[FRICTION_SLIDE]
                * g_physics.slide_friction[body->params.friction_kind] * push_size;
            RR_vec3Scale(&slide_vel, &drag, -drag_size);
            RR_vec3Add(&body->force, &drag, &body->force);
            RR_vec3Cross(&arm, &drag, &drag_torque);
            RR_vec3Add(&body->torque, &drag_torque, &body->torque);
        }
    }
}

// Adds up the forces on a prop for this step: gravity, which has a value of its own in the air, and for one that lies
// on the ground also air drag (it grows with the speed and its square, for the movement and for the spin) and the
// ground's forces. Those standing, walking or in the air get gravity alone.
void RR_propForces(Prop *prop) {
    Body *body = &prop->body;
    Vec3f dir;
    f32 speed;
    f32 drag;

    if (prop->state == PROP_STATE_AIR) {
        body->force.z -= prop->body.params.mass * g_physics.air_gravity;
    } else {
        body->force.z -= prop->body.params.mass * g_physics.gravity;
    }
    if (prop->state == PROP_STATE_STANDING || prop->state == PROP_STATE_WALKING || prop->state == PROP_STATE_AIR) {
        return;
    }
    dir.x = body->vel_next.x;
    dir.y = body->vel_next.y;
    dir.z = body->vel_next.z;
    speed = RR_vec3Normalize(&dir);
    drag = g_physics.drag * speed + g_physics.drag_sq * speed * speed;
    drag *= body->params.drag_scale;
    body->force.x -= drag * dir.x;
    body->force.y -= drag * dir.y;
    body->force.z -= drag * dir.z;
    dir.x = body->ang_vel_next.x;
    dir.y = body->ang_vel_next.y;
    dir.z = body->ang_vel_next.z;
    speed = RR_vec3Normalize(&dir);
    drag = g_physics.drag * speed + g_physics.drag_sq * speed * speed;
    drag *= body->params.drag_scale;
    body->torque.x -= drag * dir.x;
    body->torque.y -= drag * dir.y;
    body->torque.z -= drag * dir.z;
    if (prop->state != PROP_STATE_AIR) {        // always true here
        RR_propContactForces(prop);
    }
}

// Keeps a prop out of the ground after it has moved. Its feet and head are 0.6 m below and above its middle, each a
// ball of 0.3 m; the ground under them gives their depth. Without ground there it counts as height 0 and off_world is
// set.
// Standing or walking, only the feet matter: it is moved to the ground's height. Knocked over, an end that is more than
// 0.15 m deep gets an impulse that throws it back a little, and the body is moved up until it is 0.15 m deep, or half
// of the way if it is less.
// More than 0.3 m above the ground it is in the air from now on; one in the air that touches the ground is down. Both
// take all of its health.
void RR_propKeepOnGround(Prop *prop) {
    Body *body = &prop->body;
    Vec3f feet;
    Vec3f head;
    Vec3f push;
    Vec3f normal;
    Vec3f twist;
    Vec3f arm;
    f32 feet_depth;
    f32 head_depth;
    f32 depth;
    u16 was_off_world = prop->off_world;

    prop->off_world = 0;
    // How deep the feet (0.6 below the middle) are in the ground; negative above it.
    RR_vec3Copy(&body->pos, &feet);
    feet.x += body->axis_z.x * -0.6f;
    feet.y += body->axis_z.y * -0.6f;
    feet.z += body->axis_z.z * -0.6f;
    prop->obj[0].x = feet.x * 4.0f;
    prop->obj[0].y = feet.y * 4.0f;
    prop->obj[0].z = (feet.z + body->params.max_radius) * 4.0f;
    if (RR_objUpdateGround(&prop->obj[0])) {
        feet_depth = prop->obj[0].z * 0.25f - (feet.z - 0.3f);
    } else {
        prop->off_world = 1;
        feet_depth = 0.0f - feet.z;
    }
    // On its feet: only they count. More than 0.3 above the ground it falls, deep in the ground it gets
    // a push up, and it is always put on the ground.
    if (prop->state == PROP_STATE_STANDING || prop->state == PROP_STATE_WALKING) {
        if (prop->off_world != was_off_world) {
            body->pos.z += feet_depth;
        } else {
            if (feet_depth < -0.3f) {
                feet_depth = 0.0f;
                prop->new_state = PROP_STATE_AIR;
                prop->health = 0.0f;
            }
            if (feet_depth > 0.15f) {
                f32 push_size;

                RR_vec3Sub(&feet, &body->pos, &arm);
                RR_vec3Copy(&prop->obj[0].normal, &normal);
                push_size = RR_bodyContactImpulse(body, &normal, &arm, 0.85f, 0);
                RR_vec3Scale(&normal, &push, push_size);
                RR_vec3AddMaxLength(&body->impulse, &push, &body->impulse);
                RR_vec3Cross(&arm, &push, &twist);
                RR_vec3Scale(&twist, &twist, 0.25f);
                RR_vec3AddMaxLength(&body->ang_impulse, &twist, &body->ang_impulse);
            }
            body->pos.z += feet_depth;
        }
        return;
    }
    // Lying or in the air: the same for the head.
    RR_vec3Copy(&body->pos, &head);
    head.x += body->axis_z.x * 0.6f;
    head.y += body->axis_z.y * 0.6f;
    head.z += body->axis_z.z * 0.6f;
    prop->obj[1].x = head.x * 4.0f;
    prop->obj[1].y = head.y * 4.0f;
    prop->obj[1].z = (head.z + body->params.max_radius) * 4.0f;
    if (RR_objUpdateGround(&prop->obj[1])) {
        head_depth = prop->obj[1].z * 0.25f - (head.z - 0.3f);
    } else {
        prop->off_world = 1;
        head_depth = 0.0f - head.z;
    }
    // Each end that is deep in the ground gets a push there, which also turns the body.
    if (feet_depth > 0.15f) {
        f32 push_size;

        RR_vec3Sub(&feet, &body->pos, &arm);
        RR_vec3Copy(&prop->obj[0].normal, &normal);
        push_size = RR_bodyContactImpulse(body, &normal, &arm, 0.85f, 0);
        RR_vec3Scale(&normal, &push, push_size);
        RR_vec3AddMaxLength(&body->impulse, &push, &body->impulse);
        RR_vec3Cross(&arm, &push, &twist);
        RR_vec3Scale(&twist, &twist, 0.25f);
        RR_vec3AddMaxLength(&body->ang_impulse, &twist, &body->ang_impulse);
    }
    if (head_depth > 0.15f) {
        f32 push_size;

        RR_vec3Sub(&head, &body->pos, &arm);
        RR_vec3Copy(&prop->obj[1].normal, &normal);
        push_size = RR_bodyContactImpulse(body, &normal, &arm, 0.85f, 0);
        RR_vec3Scale(&normal, &push, push_size);
        RR_vec3AddMaxLength(&body->impulse, &push, &body->impulse);
        RR_vec3Cross(&arm, &push, &twist);
        RR_vec3Scale(&twist, &twist, 0.25f);
        RR_vec3AddMaxLength(&body->ang_impulse, &twist, &body->ang_impulse);
    }
    // The deeper end decides: in the air, or landed.
    depth = (feet_depth > head_depth) ? feet_depth : head_depth;
    if (depth < -0.3f) {
        prop->health = 0.0f;
        depth = prop->health;
        prop->new_state = PROP_STATE_AIR;
    } else if (prop->state == PROP_STATE_AIR && depth > 0.0f) {
        prop->new_state = PROP_STATE_DOWN;
        prop->health = 0.0f;
    }
    // Moves it towards the ground: half of the way, or out until only 0.15 is left in it.
    if (depth < 0.15f) {
        depth *= 0.5f;
        body->pos.z += depth;
    } else {
        depth -= 0.15f;
        body->pos.z += depth;
    }
}

// Finds the ground under both ends of a prop at its next place and notes in depth how deep they are in it (0: a
// standing or walking one's head, which isn't looked at). A depth of more than 4 m can't be right: it is set to 0 and
// the remembered triangle is forgotten.
void RR_propFindGround(Prop *prop) {
    Body *body = &prop->body;
    Vec3f feet;
    Vec3f head;
    s32 i;

    RR_vec3Copy(&prop->body.pos_next, &feet);
    feet.x += body->axis_z_next.x * -0.6f;
    feet.y += body->axis_z_next.y * -0.6f;
    feet.z += body->axis_z_next.z * -0.6f;
    prop->obj[0].x = feet.x * 4.0f;
    prop->obj[0].y = feet.y * 4.0f;
    prop->obj[0].z = (feet.z + body->params.max_radius) * 4.0f;
    RR_objUpdateGround(&prop->obj[0]);
    prop->depth[0] = prop->obj[0].z * 0.25f - (feet.z - 0.3f);
    if (prop->state == PROP_STATE_STANDING || prop->state == PROP_STATE_WALKING) {
        prop->depth[1] = 0.0f;
        RR_objInit(&prop->obj[1]);
    } else {
        RR_vec3Copy(&prop->body.pos_next, &head);
        head.x += body->axis_z_next.x * 0.6f;
        head.y += body->axis_z_next.y * 0.6f;
        head.z += body->axis_z_next.z * 0.6f;
        prop->obj[1].x = head.x * 4.0f;
        prop->obj[1].y = head.y * 4.0f;
        prop->obj[1].z = (head.z + body->params.max_radius) * 4.0f;
        RR_objUpdateGround(&prop->obj[1]);
        prop->depth[1] = prop->obj[1].z * 0.25f - (head.z - 0.3f);
    }
    for (i = 0; i < 2; i++) {
        if (fabsf(prop->depth[i]) > 4.0f) {
            prop->depth[i] = 0.0f;
            prop->obj[i].same_cell = 0;
            prop->obj[i].prev_tri[0] = NULL;
        }
    }
}

// Makes a standing or walking prop tip over a little when it is knocked, as if its feet stuck to the ground: takes the
// part of the impulse along the ground, turns the impulse slightly against that (its size stays the same, see
// RR_vec3AddMaxLength) and adds the twist that such a force at the feet gives. How much depends on mass, height and
// inertia.
void RR_propStandUpright(Prop *prop) {
    Body *body = &prop->body;
    Vec3f along_normal;
    Vec3f across;
    Vec3f twist;
    f32 size;
    f32 tilt_factor;

    if (prop->state == PROP_STATE_STANDING || prop->state == PROP_STATE_WALKING) {
        RR_vec3Scale(&prop->obj[0].normal, &along_normal, RR_vec3Dot(&body->impulse, &prop->obj[0].normal));
        RR_vec3Sub(&body->impulse, &along_normal, &across);
        size = RR_vec3Normalize(&across);
        tilt_factor = prop->body.params.mass * 0.25f * prop->height * prop->height * body->params.inv_inertia.z;
        size = -size * 0.15f / (tilt_factor + 1.0f);
        RR_vec3Scale(&across, &across, size);
        RR_vec3AddMaxLength(&body->impulse, &across, &body->impulse);
        RR_vec3Cross(&across, &body->axis_z, &twist);
        RR_vec3Scale(&twist, &twist, prop->height * 0.5f);
        RR_vec3AddMaxLength(&body->ang_impulse, &twist, &body->ang_impulse);
    }
}

// One step of a prop (a pedestrian), called each step of the race. Adds up its forces, then by its state: walking, it
// goes straight on at the speed of its walk_kind until its time is up, then stands; standing, it waits, then walks
// again, mostly at walking speed, now and then (3 in 50) running. Once it is knocked over it moves as a rigid body.
// Then the body takes the step, slowing down a little, is kept out of the ground, changes to its new state, and works
// out where it will be next. One that is down gets a twist that lays it flat on its back or its face. One that has left
// the world can't be hit any more, which lets the race take it away.
void RR_propUpdate(Prop *prop) {
    Body *body = &prop->body;
    Vec3f twist;
    f32 face_up;
    s32 state;

    RR_propForces(prop);
    RR_propStandUpright(prop);
    // Walks for state_time seconds, then stands.
    if (prop->state == PROP_STATE_WALKING) {
        prop->walk_timer += g_frame_dt;
        prop->anim_time += g_frame_dt * s_walk_anim_speeds[prop->walk_kind];
        if (prop->anim_time > 1.0f) {
            prop->anim_time -= 1.0f;
        }
        body->vel.x = body->axis_x.x * s_walk_speeds[prop->walk_kind];
        body->vel.y = body->axis_x.y * s_walk_speeds[prop->walk_kind];
        body->vel.z = body->axis_x.z * s_walk_speeds[prop->walk_kind];
        RR_vec3Scale(&body->ang_vel, &body->ang_vel, 0.5f);
        RR_vec3Scale(&body->ang_mom, &body->ang_mom, 0.5f);
        body->euler.x *= 0.5f;
        body->euler.y *= 0.5f;
        RR_eulerToQuat(&body->euler, &body->quat);
        if (prop->walk_timer > prop->state_time) {
            RR_vec3Scale(&body->vel, &body->vel, 0.25f);
            prop->anim_time = 0.0f;
            prop->new_state = PROP_STATE_STANDING;
            prop->state_time = RR_randF(2.0f) + 2.0f;
            body->flags |= BODY_FLAG_AT_REST;
        }
    } else {
        prop->walk_timer = 0.0f;
    }
    // Stands for state_time seconds, then walks: back if it began by walking, else in any direction.
    if (prop->state == PROP_STATE_STANDING) {
        prop->stand_timer += g_frame_dt;
        prop->anim_time += g_frame_dt * 0.4f;
        if (prop->anim_time > 1.0f) {
            prop->anim_time -= 1.0f;
        }
        RR_vec3Scale(&body->vel, &body->vel, 0.5f);
        RR_vec3Scale(&body->ang_vel, &body->ang_vel, 0.5f);
        RR_vec3Scale(&body->ang_mom, &body->ang_mom, 0.5f);
        if (prop->stand_timer > prop->state_time) {
            if (RR_randI(50) < 3) {
                prop->walk_kind = WALK_KIND_RUN;
            } else {
                prop->walk_kind = WALK_KIND_WALK;
            }
            body->flags &= ~BODY_FLAG_AT_REST;
            prop->new_state = PROP_STATE_WALKING;
            prop->anim_time = 0.0f;
            body->euler.x *= 0.5f;
            body->euler.y *= 0.5f;
            if (prop->start_state == PROP_STATE_WALKING) {
                prop->state_time = RR_randF(1.0f) + 2.0f;
                body->euler.z = RR_angleWrap(body->euler.z + 3.1415927f);
            } else {
                prop->state_time = RR_randF(2.0f) + 2.0f;
                body->euler.z = RR_randF(6.2831855f);
            }
            RR_eulerToQuat(&body->euler, &body->quat);
        }
    } else {
        prop->stand_timer = 0.0f;
    }
    // Moves the body and slows it down.
    RR_bodyIntegrateLinear(body);
    RR_bodyIntegrateAngular(body);
    if (prop->state != PROP_STATE_AIR) {
        RR_vec3Scale(&body->vel, &body->vel, 0.99f);
    }
    state = prop->state;
    if (state == PROP_STATE_AIR) {
        RR_vec3Scale(&body->ang_vel, &body->ang_vel, 0.99f);
        RR_vec3Scale(&body->ang_mom, &body->ang_mom, 0.99f);
        RR_vec3Scale(&body->ang_vel_next, &body->ang_vel_next, 0.99f);
    } else if (state == PROP_STATE_DOWN) {
        RR_vec3Scale(&body->ang_vel, &body->ang_vel, 0.96f);
        RR_vec3Scale(&body->ang_mom, &body->ang_mom, 0.96f);
        RR_vec3Scale(&body->ang_vel_next, &body->ang_vel_next, 0.96f);
    }
    RR_bodyClearImpulses(body);
    if (body->flags & BODY_FLAG_AT_REST) {
        RR_vec3Scale(&body->vel, &body->vel, 0.25f);
        RR_vec3Scale(&body->ang_vel, &body->ang_vel, 0.25f);
        RR_vec3Scale(&body->ang_mom, &body->ang_mom, 0.25f);
    }
    RR_propKeepOnGround(prop);
    prop->state = prop->new_state;
    if (prop->state == PROP_STATE_WALKING) {
        body->flags &= ~BODY_FLAG_AT_REST;
    } else if (prop->state == PROP_STATE_STANDING) {
        body->flags |= BODY_FLAG_AT_REST;
    }
    // Where it will be next, and the ground there. One lying down is turned flat on its back or its face.
    RR_bodyPredictLinear(body);
    RR_bodyPredictAngular(body);
    RR_bodyStepDelta(body);
    RR_bodyClearForces(body);
    RR_propFindGround(prop);
    if (prop->state == PROP_STATE_DOWN) {
        face_up = RR_vec3Dot(&prop->obj[1].normal, &body->axis_x_next);
        if (face_up > 0.0f) {
            if (face_up < 0.985f) {
                body->flags &= ~BODY_FLAG_AT_REST;
            }
            RR_vec3Cross(&body->axis_x_next, &prop->obj[1].normal, &twist);
            RR_vec3Scale(&twist, &twist, 64.0f);
            RR_vec3Add(&body->torque, &twist, &body->torque);
        } else if (face_up < -0.0f) {
            if (face_up > -0.985f) {
                body->flags &= ~BODY_FLAG_AT_REST;
            }
            RR_vec3Cross(&body->axis_x_next, &prop->obj[1].normal, &twist);
            RR_vec3Scale(&twist, &twist, -48.0f);
            RR_vec3Add(&body->torque, &twist, &body->torque);
        }
    }
    if (prop->off_world) {
        prop->can_be_hit = 0;
    }
}

// Sets up the rigid body of a prop, a person of 50 kg: three balls of 0.3 m in a row (middle, feet, head) to collide
// with, and inertia to match. It is at rest at the origin, upright, not turned, without any forces.
void RR_propBodyInit(Body *body) {
    body->params.mass = 50.0f;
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
    body->params.spheres.count = 3;
    body->params.spheres.p[0].x = 0.0f;
    body->params.spheres.p[0].y = 0.0f;
    body->params.spheres.p[0].z = 0.0f;
    body->params.spheres.r[0] = 0.3f;
    body->params.spheres.p[1].x = 0.0f;
    body->params.spheres.p[1].y = 0.0f;
    body->params.spheres.p[1].z = -0.6f;
    body->params.spheres.r[1] = 0.3f;
    body->params.spheres.p[2].x = 0.0f;
    body->params.spheres.p[2].y = 0.0f;
    body->params.spheres.p[2].z = 0.6f;
    body->params.spheres.r[2] = 0.3f;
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

// Sets up a new prop: standing at the origin with full health, 1.8 m tall, ground not looked for yet, and its links for
// the collision grids. RR_propPlace then puts it beside the road.
void RR_propInit(Prop *prop, s32 number, s32 kind) {
    prop->kind = kind;
    prop->number = number;
    prop->state = PROP_STATE_STANDING;
    prop->new_state = PROP_STATE_STANDING;
    prop->start_state = PROP_STATE_STANDING;
    RR_propBodyInit(&prop->body);
    prop->depth[0] = 0.0f;
    prop->depth[1] = 0.0f;
    RR_objInit(&prop->obj[0]);
    RR_objInit(&prop->obj[1]);
    RR_vec3Zero(&prop->home_pos);
    RR_vec3Zero(&prop->road_dir);
    prop->walk_kind = WALK_KIND_NONE;
    prop->walk_timer = 0.0f;
    prop->stand_timer = 0.0f;
    prop->anim_time = 0.0f;
    prop->state_time = 1.0f;
    prop->off_world = 0;
    prop->max_health = 100.0f;
    prop->health = 100.0f;
    prop->height = 1.8f;
    prop->link[0].type = COLLIDE_TYPE_PROP;
    prop->link[0].owner = prop;
    prop->link[0].next = NULL;
    prop->link[1].type = COLLIDE_TYPE_PROP;
    prop->link[1].owner = prop;
    prop->link[1].next = NULL;
}

// Puts a vehicle on the ground at its next place and tilts it to match. Finds the ground under two points half a
// wheelbase before and behind its middle; the back starts from the triangle of the front. If either has none, both
// count as height 0 and off_world is set.
// The heights of front and back give the pitch, and the mean of the two normals gives the roll. It is lifted until the
// deeper end is 0.15 m in the ground, or moved half of the way if it is less. The body turns only a fifth of the way to
// the new angles in each step, which makes it smooth.
void RR_trafficFollowGround(Traffic *car) {
    Body *body = &car->body;
    Vec4f rot;
    Vec3f front;
    Vec3f back;
    Vec3f normal;
    Vec3f gap;              // height of the ground over the front (x) and the back (y), z: the greater of the two
    f32 front_z;
    f32 back_z;
    f32 normal_z;

    car->off_world = 0;
    RR_vec3Copy(&car->body.pos_next, &front);
    front.x += car->wheelbase * 0.5f * body->axis_x_next.x;
    front.y += car->wheelbase * 0.5f * body->axis_x_next.y;
    front.z += car->wheelbase * 0.5f * body->axis_x_next.z;
    RR_vec3Copy(&car->body.pos_next, &back);
    back.x += car->wheelbase * -0.5f * body->axis_x_next.x;
    back.y += car->wheelbase * -0.5f * body->axis_x_next.y;
    back.z += car->wheelbase * -0.5f * body->axis_x_next.z;
    car->obj[0].x = front.x * 4.0f;
    car->obj[0].y = front.y * 4.0f;
    car->obj[0].z = (body->pos_next.z + body->params.max_radius) * 4.0f;
    if (RR_objUpdateGround(&car->obj[0])) {
        front_z = car->obj[0].z * 0.25f;
        gap.x = front_z - front.z;
    } else {
        front_z = 0.0f;
        gap.x = front_z - front.z;
        car->off_world = 1;
    }
    if (car->off_world) {
        car->obj[1].prev_tri[0] = NULL;
    } else {
        car->obj[1].prev_block = car->obj[0].block;
        car->obj[1].prev_cell = car->obj[0].cell;
        car->obj[1].prev_key = car->obj[0].key;
        car->obj[1].prev_item = car->obj[0].item;
        car->obj[1].prev_surface = car->obj[0].surface;
        car->obj[1].prev_tri[0] = car->obj[0].tri[0];
        car->obj[1].prev_tri[1] = car->obj[0].tri[1];
        car->obj[1].prev_tri[2] = car->obj[0].tri[2];
        RR_vec3Copy(&car->obj[0].normal, &car->obj[1].prev_normal);
    }
    car->obj[1].x = back.x * 4.0f;
    car->obj[1].y = back.y * 4.0f;
    car->obj[1].z = (body->pos_next.z + body->params.max_radius) * 4.0f;
    if (!car->off_world && RR_objUpdateGround(&car->obj[1])) {
        back_z = car->obj[1].z * 0.25f;
        gap.y = back_z - back.z;
    } else {
        front_z = 0.0f;
        back_z = 0.0f;
        gap.y = back_z - back.z;
        gap.x = front_z - front.z;
        car->off_world = 1;
    }
    body->euler_next.y = -RR_angleWrap(RR_atan2Fast(
        front_z - back_z, sqrtf((front.x - back.x) * (front.x - back.x) + (front.y - back.y) * (front.y - back.y))));
    gap.z = RR_maxF(gap.x, gap.y);
    if (gap.z < 0.15f) {
        gap.z *= 0.5f;
        body->pos_next.z += gap.z;
        front.z += gap.z;
        back.z += gap.z;
    } else {
        gap.z -= 0.15f;
        body->pos_next.z += gap.z;
        front.z += gap.z;
        back.z += gap.z;
    }
    normal.x = car->obj[0].normal.x + car->obj[1].normal.x;
    normal.y = car->obj[0].normal.y + car->obj[1].normal.y;
    normal.z = car->obj[0].normal.z + car->obj[1].normal.z;
    RR_vec3Normalize(&normal);
    normal_z = normal.z;
    body->euler_next.x = -RR_angleWrap(RR_atan2Fast(RR_vec3Dot(&normal, &car->level_side), normal_z));
    RR_vec3Copy(&normal, &car->ground_normal);
    RR_eulerToQuat(&body->euler_next, &rot);
    RR_quatSlerp(0.2f, &body->quat, &rot, &body->quat_next);
    RR_quatToAxes(&body->quat_next, &body->axis_x_next, &body->axis_y_next, &body->axis_z_next);
}

// One step of a vehicle, called each step of the race; one that isn't driving does nothing. In order: take over the
// last step's result; the speed it would like, by its drive_mode (lane 30 m/s, overtaking 50, at the edge 15); the
// vehicles ahead of it, nearest first: it stops for one in its way and shares speeds with one that it would run into;
// the police car's chase; stops at junctions and the ends of the path.
// Then it speeds up or brakes, moves on along the path's curves, picks its place across the road by drive_mode and goes
// there bit by bit, turns to the road and is put on the ground. offset counts to the right of the middle of the road.
// At last the engine's sound. A vehicle that has left the world stops driving, which lets the race take it away. See
// ORIGINAL BUG below.
void RR_trafficUpdate(Traffic *car) {
    Body *body = &car->body;
    RacerInfo info;
    Vec3f pos;
    Vec2f point;
    Vec2f tangent;
    Vec2f normal;
    Vec2f to;
    Vec2f control;
    Vec2f from;
    Vec2f crossing;
    Vec2f across;
    s32 node;
    f32 offset;
    f32 t;
    f32 right_limit;
    f32 left_limit;
    f32 turn = 0.0f;
    f32 brake_dist;
    f32 gap;                // distance to another vehicle
    f32 new_offset;         // the place across the road it is going to
    f32 left_width;
    f32 right_width;
    f32 lane_width;
    s32 lanes;
    s32 i;
    Traffic *other;
    f32 other_dist;
    s32 lanes_left;
    s32 lanes_right;

    left_limit = -8.0f;
    right_limit = 8.0f;
    if (!car->is_driving) {
        return;
    }
    // The last step's result is where it is now.
    RR_vec3Copy(&car->body.pos_next, &car->body.pos);
    RR_vec3Copy(&car->body.euler_next, &car->body.euler);
    RR_vec3Copy(&car->body.axis_x_next, &car->body.axis_x);
    RR_vec3Copy(&car->body.axis_y_next, &car->body.axis_y);
    RR_vec3Copy(&car->body.axis_z_next, &car->body.axis_z);
    RR_vec4Copy(&car->body.quat_next, &car->body.quat);
    RR_vec3Scale(&car->body.axis_x, &car->body.vel, body->speed);
    RR_vec3Copy(&car->body.vel, &car->body.vel_next);
    body->speed_next = body->speed;
    car->drive_mode = car->new_drive_mode;
    RR_racerInfoReset(&info);
    info.node = car->node;
    info.t = car->t;
    info.node_length = car->node_length;
    info.node_dist = car->node_dist;
    // The speed it would like to have.
    switch (car->drive_mode) {
        case DRIVE_MODE_EDGE:
            car->target_speed = 15.0f;
            break;
        case DRIVE_MODE_OVERTAKE:
            car->target_speed = 50.0f;
            break;
        case DRIVE_MODE_LANE:
        default:
            car->target_speed = 30.0f;
            break;
    }
    if (car->target_speed > body->speed) {
        brake_dist = car->target_speed * 0.65f * car->target_speed / car->accel;
    } else {
        brake_dist = body->speed * 0.65f * body->speed / car->accel;
    }
    // Those ahead of it: too near and in the way, it stops, and closer still the two share their speeds. One that
    // overtakes sends the others to the edge. left_limit and right_limit are the room between the others.
    if (car->dir > 0.0f) {
        left_limit = -5.5f;
        right_limit = 5.5f;
        for (i = car->index - 1; i >= 0; i--) {
            other = g_traffic_order[i];
            other_dist = other->dist;
            gap = other_dist - car->dist;
            if (gap < 2.0f * brake_dist + car->length * 0.5f + other->length * 0.5f + 3.0f) {
                if (gap < brake_dist + car->length * 0.5f + other->length * 0.5f + 2.0f) {
                    if (car->drive_mode == DRIVE_MODE_OVERTAKE && other->drive_mode == DRIVE_MODE_OVERTAKE) {
                        car->target_speed = other->body.speed * 0.5f;
                        if (gap < car->length * 0.5f + other->length * 0.5f + 10.0f) {
                            f32 closing_speed = car->body.speed - other->dir * other->body.speed;

                            if (closing_speed > 0.0f) {
                                other->body.speed += other->dir * 0.5f * closing_speed;
                                car->body.speed -= closing_speed * 0.5f;
                                if (other->body.speed < 0.0f) {
                                    other->body.speed = 0.0f;
                                }
                                if (car->body.speed < 0.0f) {
                                    car->body.speed = 0.0f;
                                }
                            } else {
                                other->body.speed += g_frame_dt * other->dir * other->accel;
                                car->body.speed -= g_frame_dt * car->accel;
                                if (other->body.speed < 0.0f) {
                                    other->body.speed = 0.0f;
                                }
                                if (car->body.speed < 0.0f) {
                                    car->body.speed = 0.0f;
                                }
                            }
                        }
                    }
                    if (!(other->offset + other->width * 0.5f < car->offset - (car->width * 0.5f + 0.5f))
                        && !(other->offset - other->width * 0.5f > car->offset + (car->width * 0.5f + 0.5f))) {
                        car->target_speed = 0.0f;
                        if (gap < car->length * 0.5f + other->length * 0.5f + 1.0f) {
                            f32 closing_speed = car->body.speed - other->dir * other->body.speed;

                            if (closing_speed > 0.0f) {
                                other->body.speed += other->dir * 0.5f * closing_speed;
                                car->body.speed -= closing_speed * 0.5f;
                                if (other->body.speed < 0.0f) {
                                    other->body.speed = 0.0f;
                                }
                                if (car->body.speed < 0.0f) {
                                    car->body.speed = 0.0f;
                                }
                            } else {
                                other->body.speed += g_frame_dt * other->dir * other->accel;
                                car->body.speed -= g_frame_dt * car->accel;
                                if (other->body.speed < 0.0f) {
                                    other->body.speed = 0.0f;
                                }
                                if (car->body.speed < 0.0f) {
                                    car->body.speed = 0.0f;
                                }
                            }
                        }
                    }
                }
                if (car->drive_mode == DRIVE_MODE_OVERTAKE &&
                    (other->kind != TRAFFIC_KIND_POLICE_CAR || !(other->dir > 0.0f))) {
                    other->new_drive_mode = DRIVE_MODE_EDGE;    // for good: nothing sends it back to its lane
                }
                if (other->offset < car->offset) {
                    left_limit = RR_maxF(left_limit, other->offset + 1.0f + (car->width + other->width) * 0.5f);
                }
                if (car->offset < other->offset) {
                    right_limit = RR_minF(right_limit, other->offset - ((car->width + other->width) * 0.5f + 1.0f));
                }
            }
        }
        // The police car chases the first racer until it is 30 ahead of him or its time is up.
        // ORIGINAL BUG (likely): when its time is up nothing sets DRIVE_MODE_LANE, so it goes on overtaking, with its
        // siren, at 50 m/s instead of the leader's speed. Probably meant: back to DRIVE_MODE_LANE when chase_time is 0.
        if (car->kind == TRAFFIC_KIND_POLICE_CAR && car->chase_time > 0.0f) {
            if (car->dist - 10.0f < g_race_order[g_race.front].dist) {
                if (car->new_drive_mode != DRIVE_MODE_OVERTAKE) {
                    car->new_drive_mode = DRIVE_MODE_OVERTAKE;
                }
            } else if (g_race_order[g_race.front].dist < car->dist - 30.0f) {
                car->new_drive_mode = DRIVE_MODE_LANE;
            }
            if (car->new_drive_mode == DRIVE_MODE_OVERTAKE) {
                car->target_speed = g_race_order[g_race.front].racer->bike->body.speed + 5.0f;
                if (car->target_speed > g_class_top_speed[g_speed_class] + 10.0f) {
                    car->target_speed = g_class_top_speed[g_speed_class] + 10.0f;
                }
                if (car->target_speed < 30.0f) {
                    car->target_speed = 30.0f;
                }
                car->chase_time -= g_frame_dt;
                if (car->chase_time < 0.0f) {
                    car->chase_time = 0.0f;
                }
            }
        }
    } else {
        // Coming the other way: only keeps its distance.
        for (i = car->index + 1; i <= g_traffic_count - 1; i++) {
            other = g_traffic_order[i];
            other_dist = other->dist;
            gap = car->dist - other_dist;
            if (gap < brake_dist + car->length * 0.5f + other->length * 0.5f + 2.0f) {
                if (!(other->offset + (other->width * 0.5f + 0.5f) < car->offset - (car->width * 0.5f + 0.5f))
                    && !(other->offset - (other->width * 0.5f + 0.5f) > car->offset + (car->width * 0.5f + 0.5f))) {
                    car->target_speed = 0.0f;
                    if (gap < car->length * 0.5f + other->length * 0.5f + 1.0f) {
                        f32 closing_speed = car->body.speed + other->dir * other->body.speed;

                        if (closing_speed > 0.0f) {
                            other->body.speed -= other->dir * 0.5f * closing_speed;
                            car->body.speed -= closing_speed * 0.5f;
                            if (other->body.speed < 0.0f) {
                                other->body.speed = 0.0f;
                            }
                            if (car->body.speed < 0.0f) {
                                car->body.speed = 0.0f;
                            }
                        } else {
                            other->body.speed -= g_frame_dt * other->dir * other->accel;
                            if (other->body.speed < 0.0f) {
                                other->body.speed = 0.0f;
                            }
                            car->body.speed -= g_frame_dt * car->accel;
                            if (other->body.speed < 0.0f) {
                                other->body.speed = 0.0f;
                            }
                            if (car->body.speed < 0.0f) {
                                car->body.speed = 0.0f;
                            }
                        }
                    }
                }
            }
        }
    }
    // Stops at junctions and where a road ends (one that overtakes only slows down), and at both ends of the path.
    if (car->dir > 0.0f) {
        if (g_path_nodes[info.node].type != PATH_NODE_POINT) {
            if (car->drive_mode == DRIVE_MODE_OVERTAKE) {
                car->target_speed = 30.0f;
            } else {
                car->target_speed = 0.0f;
            }
        }
    } else {
        if (g_path_nodes[info.node].type != PATH_NODE_POINT && g_path_nodes[info.node + 2].type != PATH_NODE_POINT) {
            car->target_speed = 0.0f;
        }
    }
    if (info.node < 3) {
        car->target_speed = 0.0f;
    }
    if (info.node >= g_path_node_count - 5) {
        car->target_speed = 0.0f;
        if (info.node >= g_path_node_count - 3) {
            car->target_speed = 0.0f;
            body->speed = 0.0f;
        }
    }
    // Speeds up or, four times as fast, brakes.
    if (body->speed < car->target_speed) {
        body->speed += g_frame_dt * 0.25f * car->accel;
        if (body->speed > car->target_speed) {
            body->speed = car->target_speed;
        }
    } else if (body->speed > car->target_speed) {
        body->speed -= g_frame_dt * car->accel;
        if (body->speed < car->target_speed) {
            body->speed = car->target_speed;
        }
    }
    if (body->speed < 0.0f) {
        body->speed = 0.0f;
    }
    if (body->speed > 0.0f) {
        pos.x = car->body.pos.x + g_frame_dt * car->body.vel.x;
        pos.y = car->body.pos.y + g_frame_dt * car->body.vel.y;
        pos.z = car->body.pos.z + g_frame_dt * car->body.vel.z;
        RR_vec3ToVec2(&car->level_side, &across);
        if (car->dir < 0.0f) {
            across.x = -across.x;
            across.y = -across.y;
        }
        // Its new place along the path.
        node = car->node;
        offset = car->offset;
        t = car->t;
        if (car->dir > 0.0f) {
            if (RR_pathNodesCrossAhead((Vec2f *)&pos, &node, &offset, &t, &crossing, &across)) {
                RR_racerInfoMove(g_path_nodes, &info, node, t);
            } else {
                RR_racerInfoPlaceAt(info.t * info.node_length + g_frame_dt * body->speed * car->dir, g_path_nodes,
                                    &info, &node, &t);
                offset = car->offset;
            }
        } else {
            if (RR_pathNodesCrossBothWays((Vec2f *)&pos, &node, &offset, &t, &crossing, &across)) {
                RR_racerInfoMove(g_path_nodes, &info, node, t);
            } else {
                RR_racerInfoPlaceAt(info.t * info.node_length + g_frame_dt * body->speed * car->dir, g_path_nodes,
                                    &info, &node, &t);
                offset = car->offset;
            }
        }
        car->node = info.node;
        car->t = info.t;
        car->node_length = info.node_length;
        car->node_dist = info.node_dist;
        car->dist = car->node_dist + RR_clampF(car->t, 0.0f, 1.0f) * car->node_length;
        RR_vec2Copy(&g_path_nodes[node].pos, &from);
        RR_vec2Copy(&g_path_nodes[node + 1].pos, &control);
        RR_vec2Copy(&g_path_nodes[node + 2].pos, &to);
        RR_bezier2Point(&from, &to, &control, &point, t);
        RR_bezier2Normal(&from, &to, &control, &normal, t);
        // Its new place across the road, by the way it drives.
        lanes_left = (g_path_nodes[node].lanes >> PATH_LANES_LEFT_SHIFT) & PATH_LANES_MASK;
        lanes_right = (g_path_nodes[node].lanes & PATH_LANES_MASK) + 2;
        lanes = lanes_left + lanes_right;
        if (g_path_nodes[node].lanes & PATH_LANES_EXTRA) {
            lanes++;
        }
        left_width = g_path_nodes[node].left_width * 0.15f;
        right_width = g_path_nodes[node].right_width * 0.15f;
        lane_width = left_width + right_width;
        lane_width /= lanes;
        if (car->drive_mode == DRIVE_MODE_LANE) {
            if (car->dir > 0.0f) {
                car->lane_side = 1.0f;
            } else {
                car->lane_side = -1.0f;
            }
            new_offset = lane_width * car->lane_side;
            if (g_path_nodes[node].lanes & PATH_LANES_EXTRA) {
                new_offset += lane_width * 0.5f * car->dir;
            }
            new_offset -= lane_width * 0.5f * car->dir;
        } else if (car->drive_mode == DRIVE_MODE_OVERTAKE) {
            new_offset = (left_limit + right_limit - 1.5f + (car->number % 3) * 1.5f) * 0.1f + offset * 0.5f;
            if (new_offset > right_width - (car->width * 0.5f + 0.5f)) {
                new_offset = right_width - (car->width * 0.5f + 0.5f);
            } else if (new_offset < -left_width + (car->width * 0.5f + 0.5f)) {
                new_offset = -left_width + (car->width * 0.5f + 0.5f);
            }
        } else if (car->drive_mode == DRIVE_MODE_MIDDLE) {
            new_offset = 0.0f;
        } else if (car->drive_mode == DRIVE_MODE_EDGE) {
            if (car->dir > 0.0f) {
                new_offset = right_width - (car->width * 0.5f + 0.5f);
            } else {
                new_offset = -left_width + (car->width * 0.5f + 0.5f);
            }
        } else {
            new_offset = car->offset;
        }
        // Goes there a little each step, and turns a little towards it.
        if (new_offset > offset) {
            turn = new_offset - offset;
            if (turn > 0.32f) {
                new_offset = offset + 0.32f;
            }
            if (turn > 0.16f) {
                turn = 0.16f;
            }
        } else if (new_offset < offset) {
            turn = new_offset - offset;
            if (turn < -0.32f) {
                new_offset = offset - 0.32f;
            }
            if (turn < -0.16f) {
                turn = -0.16f;
            }
        } else {
            car->offset = new_offset;
        }
        if (car->body.speed > 0.0f) {
            car->offset = offset * 0.97f + new_offset * 0.03f;
        } else {
            car->offset = offset;
        }
        body->pos_next.x = point.x - car->offset * normal.x;
        body->pos_next.y = point.y - car->offset * normal.y;
        RR_bezier2Tangent(&from, &to, &control, &tangent, t);
        tangent.x *= car->dir;
        tangent.y *= car->dir;
        tangent.x -= normal.x * turn * 0.36f;
        tangent.y -= normal.y * turn * 0.36f;
        body->euler_next.x = 0.0f;
        body->euler_next.y = 0.0f;
        body->euler_next.z = RR_angleWrap(RR_atan2Fast(tangent.y, tangent.x));
    }
    RR_trafficFollowGround(car);
    RR_bodyStepDelta(body);
    RR_bodyClearForces(body);
    RR_vec3Copy(&car->body.axis_y, &car->level_side);
    car->level_side.z = 0.0f;
    RR_vec3Normalize(&car->level_side);
    RR_sfxTraffic(car);
    if (car->off_world) {
        if (car->is_driving && car->kind == TRAFFIC_KIND_POLICE_CAR) {
            g_police_car_count--;
            if (g_police_car_count < 0) {
                g_police_car_count = 0;
            }
        }
        car->is_driving = 0;
    }
}

// Sets up the rigid body of a vehicle: 2000 kg, no balls to collide with (it collides as a box of its own size). It is
// at rest at the origin, not turned, without any forces.
void RR_trafficBodyInit(Body *body) {
    body->params.mass = 2000.0f;
    body->params.radius = 1.0f;
    body->params.max_radius = 4.0f;
    body->params.inertia.x = 1400.0f;
    body->params.inertia.y = 1400.0f;
    body->params.inertia.z = 1400.0f;
    body->params.inv_inertia.x = 0.0007142857f;
    body->params.inv_inertia.y = 0.0007142857f;
    body->params.inv_inertia.z = 0.0007142857f;
    body->params.friction_kind = FRICTION_KIND_MACHINE;
    body->params.drag_scale = 5.0f;
    body->params.spheres.count = 0;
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

// Sets up a new vehicle of a kind: at the start of the path, in its lane, standing still, with a size that
// RR_instAddTraffic replaces by the real one, ground not looked for yet and links for the collision grid. Only the
// police car gets time to chase, 60 seconds.
// 3 in 10 vehicles get a random distance (up to 100 m) within which they make a sound when they pass the first player;
// for the others it can't be reached.
void RR_trafficInit(Traffic *car, s32 number, s32 kind) {
    f32 dist;

    car->kind = kind;
    car->number = number;
    car->offset = 0.0f;
    car->dir = 1.0f;
    car->lane_side = 0.0f;
    car->node = 0;
    car->t = 0.0f;
    car->node_length = 0.0f;
    car->node_dist = 0.0f;
    car->dist = 0.0f;
    car->index = 0;
    car->wheelbase = 3.0f;
    car->height = 1.0f;
    car->width = 3.0f;
    car->length = 6.0f;
    car->drive_mode = DRIVE_MODE_LANE;
    car->new_drive_mode = DRIVE_MODE_LANE;
    RR_trafficBodyInit(&car->body);
    car->ground_normal.x = 0.0f;
    car->ground_normal.y = 0.0f;
    car->ground_normal.z = 1.0f;
    car->level_side.x = 0.0f;
    car->level_side.y = 1.0f;
    car->level_side.z = 0.0f;
    car->target_speed = 0.0f;
    car->accel = 0.0f;
    if (kind == TRAFFIC_KIND_POLICE_CAR) {
        car->chase_time = 60.0f;
    } else {
        car->chase_time = 0.0f;
    }
    car->off_world = 0;
    RR_objInit(&car->obj[0]);
    RR_objInit(&car->obj[1]);
    car->link[0].type = COLLIDE_TYPE_TRAFFIC;
    car->link[0].owner = car;
    car->link[0].next = NULL;
    car->link[1].type = COLLIDE_TYPE_TRAFFIC;
    car->link[1].owner = car;
    car->link[1].next = NULL;
    car->engine_sound = -1;
    car->engine_sound_id = SOUND_NONE;
    if (RR_randI(100) < 30) {
        dist = RR_randF(100.0f);
        car->pass_dist_sq = dist * dist;
    } else {
        car->pass_dist_sq = -100.0f;
    }
}

// Puts a vehicle on the road at pos, driving along dir (length 1) at 30 m/s in its lane, 2.75 m from the middle of the
// road. Now and next place, speed and axes are all set to match; its height is 0 until RR_trafficFollowGround finds the
// ground. car->dir must be set: 1 rides with the race, -1 comes the other way.
void RR_trafficPlaceAt(Traffic *car, Vec2f *pos, Vec2f *dir) {
    Body *body = &car->body;

    car->drive_mode = DRIVE_MODE_LANE;
    car->new_drive_mode = DRIVE_MODE_LANE;
    body->speed = 30.0f;
    body->speed_next = 30.0f;
    body->vel.x = dir->x * 30.0f;
    body->vel.y = dir->y * 30.0f;
    body->vel.z = 0.0f;
    RR_vec3Copy(&car->body.vel, &car->body.vel_next);
    RR_vec3SetXy(pos, (Vec2f *)&car->body.pos);
    body->pos.z = 0.0f;
    RR_vec3SetXy(pos, (Vec2f *)&car->body.pos_next);
    body->pos_next.z = 0.0f;
    car->lane_side = car->dir;
    car->offset = car->dir * 2.75f;
    car->level_side.x = -dir->y;
    car->level_side.y = dir->x;
    car->level_side.z = 0.0f;
    body->axis_x.x = dir->x;
    body->axis_x.y = dir->y;
    body->axis_x.z = 0.0f;
    RR_vec3Copy(&car->level_side, &car->body.axis_y);
    RR_vec3Copy(&car->ground_normal, &car->body.axis_z);
    RR_vec3Copy(&car->body.axis_x, &car->body.axis_x_next);
    RR_vec3Copy(&car->body.axis_y, &car->body.axis_y_next);
    RR_vec3Copy(&car->body.axis_z, &car->body.axis_z_next);
    body->euler.x = 0.0f;
    body->euler.y = 0.0f;
    body->euler.z = RR_angleWrap(RR_atan2Fast(dir->y, dir->x));
    RR_vec3Copy(&car->body.euler, &car->body.euler_next);
    RR_eulerToQuat(&car->body.euler, &car->body.quat);
    RR_eulerToQuat(&car->body.euler_next, &car->body.quat_next);
    car->accel = g_physics.gravity;
}
