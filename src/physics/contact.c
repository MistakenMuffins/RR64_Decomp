// Bike contact forces (0x800415E0 - 0x8004602C, one original file): what the ground does to a bike in a step, by
// Bike.state. RR_bikeForces adds it to the body's force and torque.
//
// A wheel's force has three parts: force.x forward, force.y sideways, force.z along the ground's normal. The unknown
// ones are those with which the bike keeps its balance on the ground. Each condition is a linear equation, and the few
// of them are solved with Cramer's rule (det, inv_det). The names in all these functions:
//  X_by_Y        what one unit of the wheel force Y adds to equation X.
//  X_rhs         the right-hand side of equation X, from the forces and torques known already.
//                X is normal, side or forward (forces along the bike's axes) or roll, pitch or yaw (torques about
//                forward_axis, side_axis and normal_axis). With one wheel down, normal and forward are for the wheel's
//                contact point, the turning of the bike included.
//  arm_x_normal  cross product: here the torque of one unit of force along the normal.
//  arm_normal    dot product. arm_sq: the arm times itself.
//  spring        the force that holds a wheel at the ground's height (RR_groundSpringForce).
//  slip          the way the tire moves over the ground.
//  spike_prob    how likely a sliding wheel or part catches on the ground for a step, which also makes its friction
//                spike_prob * 10 times as strong.
// BikeWheel.torque is set by most of them, but RR_bikeWheelSpinUpdate sets it anew before it reads it.
#include "common.h"
#include "ultra.h"
#include "core/util.h"
#include "core/vec.h"
#include "gfx/video.h"
#include "physics/bike.h"
#include "physics/body.h"
#include "physics/collide.h"
#include "physics/contact.h"
#include "race/race_event.h"

#define MAX_WHEEL_FORCE 100000.0f   // more is taken for a system that has no good solution

// Contact forces for a crashed bike that lies on one point (BIKE_STATE_DOWN_...: its front end, its rear end or its
// body).
// First the point it lies on: the normal force that stops this point from moving into the ground, with the turning of
// the body included (never a pull), and friction against the way the point slides, at most what stops the bike in this
// step. When the surface has just changed, the friction is up to 8 times as strong by chance. Then each of the three
// points that is less than 0.3 above the ground gets the spring force of RR_groundSpringForce, and friction for it if
// it pushes up. All of it is added to the body's force and torque.
void RR_bikeForcesDown(Bike *bike) {
    SurfaceInfo *surfaces = g_surface_props;
    Body *body = &bike->body;
    Vec3f normal, arm, vel, torque_x_arm, arm_x_vel, arm_x_normal, spin_vel, push, drag, push_torque, drag_torque;
    f32 friction = 0.0f;
    f32 spike_prob = 0.0f;
    f32 mass_per_inertia, torque_inertia, arm_normal, arm_sq, normal_by_normal, normal_force, friction_force,
        normal_speed;

    // The point it lies on: its normal, arm, friction and velocity.
    if (bike->state == BIKE_STATE_DOWN_FRONT) {
        RR_vec3Copy(&bike->obj[BIKE_POINT_FRONT_END].normal, &normal);
        friction = surfaces[bike->obj[BIKE_POINT_FRONT_END].surface].friction[FRICTION_SLIDE] *
            g_physics.slide_friction[body->params.friction_kind];
        RR_vec3Copy(&bike->front_arm, &arm);
        RR_vec3Copy(&bike->body.vel_next, &vel);
        if (bike->prev_surface[BIKE_POINT_FRONT_END] != bike->obj[BIKE_POINT_FRONT_END].surface) {
            spike_prob = 0.8f;
        }
    } else if (bike->state == BIKE_STATE_DOWN_REAR) {
        RR_vec3Copy(&bike->obj[BIKE_POINT_REAR_END].normal, &normal);
        friction = surfaces[bike->obj[BIKE_POINT_REAR_END].surface].friction[FRICTION_SLIDE] *
            g_physics.slide_friction[body->params.friction_kind];
        RR_vec3Copy(&bike->rear_arm, &arm);
        RR_vec3Copy(&bike->body.vel_next, &vel);
        if (bike->prev_surface[BIKE_POINT_REAR_END] != bike->obj[BIKE_POINT_REAR_END].surface) {
            spike_prob = 0.8f;
        }
    } else if (bike->state == BIKE_STATE_DOWN_BODY) {
        RR_vec3Copy(&bike->normal_axis, &normal);
        arm.x = -body->params.radius * bike->normal_axis.x;
        arm.y = -body->params.radius * bike->normal_axis.y;
        arm.z = -body->params.radius * bike->normal_axis.z;
        friction = surfaces[bike->obj[BIKE_POINT_BODY].surface].friction[FRICTION_SLIDE] *
            g_physics.slide_friction[body->params.friction_kind];
        RR_vec3Copy(&bike->body.vel_next, &vel);
        if (bike->prev_surface[BIKE_POINT_BODY] != bike->obj[BIKE_POINT_BODY].surface) {
            spike_prob = 0.8f;
        }
    }
    // The velocity of the point along the ground.
    RR_vec3Cross(&body->ang_vel_next, &arm, &spin_vel);
    RR_vec3Add(&vel, &spin_vel, &vel);
    RR_vec3Cross(&body->torque, &arm, &torque_x_arm);
    normal_speed = RR_vec3Dot(&vel, &normal);
    vel.x -= normal_speed * normal.x;
    vel.y -= normal_speed * normal.y;
    vel.z -= normal_speed * normal.z;
    RR_vec3Cross(&arm, &vel, &arm_x_vel); // UNUSED: arm_x_vel is never read
    RR_vec3Cross(&arm, &normal, &arm_x_normal);
    // The normal force that keeps the point from moving into the ground, never a pull.
    mass_per_inertia = body->params.mass / RR_bodyInertiaAbout(body, &arm_x_normal, 1);
    torque_inertia = RR_bodyInertiaAbout(body, &body->torque, 1);
    arm_normal = RR_vec3Dot(&arm, &normal);
    arm_sq = RR_vec3Dot(&arm, &arm);
    RR_vec3Normalize(&vel);
    normal_by_normal = mass_per_inertia * (arm_sq - arm_normal * arm_normal) + 1.0f;
    normal_force = -RR_vec3Dot(&body->force, &bike->normal_axis) -
        body->params.mass / torque_inertia * RR_vec3Dot(&torque_x_arm, &bike->normal_axis);
    if (normal_by_normal != 0.0f) {
        normal_force /= normal_by_normal;
    }
    if (normal_force < 0.0f) {
        normal_force = 0.0f;
    }
    // Friction, at most what stops the bike in this step.
    friction_force = friction * normal_force;
    if (body->params.mass * body->speed_next < fabsf(friction_force * g_frame_dt)) {
        if (0.0f < friction_force) {
            friction_force = body->params.mass * body->speed_next * g_frame_rate;
        } else {
            friction_force = -body->params.mass * body->speed_next * g_frame_rate;
        }
    }
    if (RR_rand01() < spike_prob) {
        if (body->speed < 10.0f) {
            spike_prob *= body->speed * 0.1f;
        }
        friction_force *= spike_prob * 10.0f;
    }
    // Both act on the body at the point.
    RR_vec3Scale(&normal, &push, normal_force);
    RR_vec3Add(&body->force, &push, &body->force);
    RR_vec3Cross(&arm, &push, &push_torque);
    RR_vec3Add(&body->torque, &push_torque, &body->torque);
    RR_vec3Scale(&vel, &drag, -friction_force);
    RR_vec3Add(&body->force, &drag, &body->force);
    RR_vec3Cross(&arm, &drag, &drag_torque);
    RR_vec3Add(&body->torque, &drag_torque, &body->torque);
    // Each point in the ground is pushed out, with friction of its own.
    if (GROUND_DEPTH_AIR < bike->depth[BIKE_POINT_FRONT_END]) {
        normal_force = bike->gravity_scale *
            RR_groundSpringForce(bike->depth[BIKE_POINT_FRONT_END], &bike->obj[BIKE_POINT_FRONT_END].normal,
                                 body->params.mass);
        RR_vec3Scale(&bike->obj[BIKE_POINT_FRONT_END].normal, &push, normal_force);
        RR_vec3Cross(&bike->front_arm, &push, &push_torque);
        RR_vec3Add(&body->force, &push, &body->force);
        RR_vec3Add(&body->torque, &push_torque, &body->torque);
        if (0.0f < normal_force) {
            RR_vec3Copy(&bike->front_arm, &arm);
            RR_vec3Copy(&body->vel_next, &vel);
            RR_vec3Copy(&bike->obj[BIKE_POINT_FRONT_END].normal, &normal);
            RR_vec3Cross(&body->ang_vel_next, &arm, &spin_vel);
            vel.x += spin_vel.x;
            vel.y += spin_vel.y;
            vel.z += spin_vel.z;
            friction_force = friction * normal_force;
            normal_speed = RR_vec3Dot(&vel, &normal);
            vel.x -= normal_speed * normal.x;
            vel.y -= normal_speed * normal.y;
            vel.z -= normal_speed * normal.z;
            RR_vec3Normalize(&vel);
            RR_vec3Scale(&vel, &drag, -friction_force);
            RR_vec3Add(&body->force, &drag, &body->force);
            RR_vec3Cross(&arm, &drag, &drag_torque);
            RR_vec3Add(&body->torque, &drag_torque, &body->torque);
        }
    }
    if (GROUND_DEPTH_AIR < bike->depth[BIKE_POINT_REAR_END]) {
        normal_force = bike->gravity_scale *
            RR_groundSpringForce(bike->depth[BIKE_POINT_REAR_END], &bike->obj[BIKE_POINT_REAR_END].normal,
                                 body->params.mass);
        RR_vec3Scale(&bike->obj[BIKE_POINT_REAR_END].normal, &push, normal_force);
        RR_vec3Cross(&bike->rear_arm, &push, &push_torque);
        RR_vec3Add(&body->force, &push, &body->force);
        RR_vec3Add(&body->torque, &push_torque, &body->torque);
        if (0.0f < normal_force) {
            RR_vec3Copy(&bike->rear_arm, &arm);
            RR_vec3Copy(&body->vel_next, &vel);
            RR_vec3Copy(&bike->obj[BIKE_POINT_REAR_END].normal, &normal);
            RR_vec3Cross(&body->ang_vel_next, &arm, &spin_vel);
            vel.x += spin_vel.x;
            vel.y += spin_vel.y;
            vel.z += spin_vel.z;
            friction_force = friction * normal_force;
            normal_speed = RR_vec3Dot(&vel, &normal);
            vel.x -= normal_speed * normal.x;
            vel.y -= normal_speed * normal.y;
            vel.z -= normal_speed * normal.z;
            RR_vec3Normalize(&vel);
            RR_vec3Scale(&vel, &drag, -friction_force);
            RR_vec3Add(&body->force, &drag, &body->force);
            RR_vec3Cross(&arm, &drag, &drag_torque);
            RR_vec3Add(&body->torque, &drag_torque, &body->torque);
        }
    }
    if (GROUND_DEPTH_AIR < bike->depth[BIKE_POINT_BODY]) {
        normal_force = bike->gravity_scale *
            RR_groundSpringForce(bike->depth[BIKE_POINT_BODY], &bike->obj[BIKE_POINT_BODY].normal, body->params.mass);
        RR_vec3Scale(&bike->obj[BIKE_POINT_BODY].normal, &push, normal_force);
        RR_vec3Add(&body->force, &push, &body->force);
        if (0.0f < normal_force) {
            arm.x = -body->params.radius * bike->normal_axis.x;
            arm.y = -body->params.radius * bike->normal_axis.y;
            arm.z = -body->params.radius * bike->normal_axis.z;
            RR_vec3Copy(&body->vel_next, &vel);
            RR_vec3Copy(&bike->obj[BIKE_POINT_BODY].normal, &normal);
            RR_vec3Cross(&body->ang_vel_next, &arm, &spin_vel);
            vel.x += spin_vel.x;
            vel.y += spin_vel.y;
            vel.z += spin_vel.z;
            friction_force = friction * normal_force;
            normal_speed = RR_vec3Dot(&vel, &normal);
            vel.x -= normal_speed * normal.x;
            vel.y -= normal_speed * normal.y;
            vel.z -= normal_speed * normal.z;
            RR_vec3Normalize(&vel);
            RR_vec3Scale(&vel, &drag, -friction_force);
            RR_vec3Add(&body->force, &drag, &body->force);
            RR_vec3Cross(&arm, &drag, &drag_torque);
            RR_vec3Add(&body->torque, &drag_torque, &body->torque);
        }
    }
}

// Contact forces with both wheels gripping, the normal way to ride.
// Takes the brake's and the engine's force as known (above speed 10 up to 80% of the brake's acts on the body instead
// of the front wheel), then solves five equations for the normal (force.z) and sideways (force.y) forces of both
// wheels that keep the bike in balance; see ORIGINAL BUG below. RR_bikeWheelGrip says if the tires hold that: if one
// doesn't, the two normal forces are solved again with this wheel's friction in proportion to its load. Forces above
// MAX_WHEEL_FORCE are thrown away and the bike crashes. Last, the turned front wheel (turn_angle) pushes the bike
// sideways.
void RR_bikeForcesRiding(Bike *bike) {
    Body *body = &bike->body;
    Vec3f front_arm_x_normal, front_arm_x_side, front_arm_x_forward, rear_arm_x_normal, rear_arm_x_side,
        rear_arm_x_forward, body_brake_force, front_spring_torque, rear_spring_torque;
    f32 rear_force, rear_limit, front_force, front_limit;
    f32 forward_per_normal, side_per_normal, normal_rhs, pitch_rhs, roll_rhs, pitch_by_front_normal,
        roll_by_front_normal, pitch_by_rear_normal, roll_by_rear_normal, roll_by_front_side, roll_by_rear_side,
        normal_by_turn, side_by_turn, pitch_diff;
    SurfaceInfo *surfaces = g_surface_props;
    f32 front_spring, rear_spring, brake_force, body_brake, drive_force, rear_friction, steer_force,
        pitch_by_front_forward, yaw_diff, pitch_by_rear, pitch_by_front, yaw_by_front_side, yaw_by_rear_side, side_rhs,
        yaw_rhs, normal_det, side_det, det, inv_det;

    if (GROUND_DEPTH_AIR < bike->depth[BIKE_POINT_FRONT_WHEEL]) {
        front_spring = bike->gravity_scale *
            RR_groundSpringForce(bike->depth[BIKE_POINT_FRONT_WHEEL], &bike->wheel[WHEEL_FRONT].normal_axis,
                                 bike->body.params.mass);
    } else {
        front_spring = 0.0f;
    }
    if (front_spring < 0.0f && 0.0f < bike->wheelie_timer) {
        front_spring = 0.0f;
    }
    if (GROUND_DEPTH_AIR < bike->depth[BIKE_POINT_REAR_WHEEL]) {
        rear_spring = bike->gravity_scale *
            RR_groundSpringForce(bike->depth[BIKE_POINT_REAR_WHEEL], &bike->wheel[WHEEL_REAR].normal_axis,
                                 body->params.mass);
    } else {
        rear_spring = 0.0f;
    }
    RR_vec3Cross(&bike->wheel[WHEEL_FRONT].arm_next, &bike->normal_axis, &front_arm_x_normal);
    RR_vec3Cross(&bike->wheel[WHEEL_FRONT].arm_next, &bike->side_axis, &front_arm_x_side);
    RR_vec3Cross(&bike->wheel[WHEEL_FRONT].arm_next, &bike->forward_axis, &front_arm_x_forward);
    RR_vec3Cross(&bike->wheel[WHEEL_REAR].arm_next, &bike->normal_axis, &rear_arm_x_normal);
    RR_vec3Cross(&bike->wheel[WHEEL_REAR].arm_next, &bike->side_axis, &rear_arm_x_side);
    RR_vec3Cross(&bike->wheel[WHEEL_REAR].arm_next, &bike->forward_axis, &rear_arm_x_forward);
    RR_vec3Scale(&front_arm_x_normal, &front_spring_torque, front_spring);
    RR_vec3Scale(&rear_arm_x_normal, &rear_spring_torque, rear_spring);
    // Braking and driving forces.
    brake_force = RR_bikeBrakeTorque(bike) / bike->wheel[WHEEL_FRONT].radius;
    if (10.0f < body->speed) {
        body_brake = (body->speed_next - 10.0f) * 0.01f;
        if (0.8f < body_brake) {
            body_brake = 0.8f;
        }
        body_brake *= brake_force;
        brake_force -= body_brake;
    } else {
        body_brake = 0.0f;
    }
    RR_vec3Scale(&bike->forward_axis, &body_brake_force, -body_brake);
    bike->wheel[WHEEL_FRONT].force.x -= brake_force;
    bike->wheel[WHEEL_FRONT].torque = -brake_force * bike->wheel[WHEEL_FRONT].radius;
    drive_force = RR_bikeDriveForce(bike);
    bike->wheel[WHEEL_REAR].force.x += drive_force;
    bike->wheel[WHEEL_REAR].torque = -drive_force * bike->wheel[WHEEL_REAR].radius;
    // Five equations: normal, side, pitch, roll and yaw. The fifth unknown is the force of the turn along level_side
    // (_by_turn).
    normal_by_turn = -RR_vec3Dot(&bike->level_side, &bike->normal_axis);
    normal_rhs = -RR_vec3Dot(&body->force, &bike->normal_axis) + front_spring + rear_spring;
    side_by_turn = -RR_vec3Dot(&bike->level_side, &bike->side_axis);
    side_rhs = -RR_vec3Dot(&body->force, &bike->side_axis);
    pitch_by_front_normal = RR_vec3Dot(&front_arm_x_normal, &bike->side_axis);
    pitch_by_rear_normal = RR_vec3Dot(&rear_arm_x_normal, &bike->side_axis);
    pitch_by_front_forward = RR_vec3Dot(&front_arm_x_forward, &bike->side_axis);
    pitch_rhs = (-bike->wheel[WHEEL_FRONT].force.x * pitch_by_front_forward -
                 bike->wheel[WHEEL_REAR].force.x * RR_vec3Dot(&rear_arm_x_forward, &bike->side_axis)) * 0.5f -
        RR_vec3Dot(&body->torque, &bike->side_axis) + RR_vec3Dot(&front_spring_torque, &bike->side_axis) +
        RR_vec3Dot(&rear_spring_torque, &bike->side_axis);
    RR_bodyInertiaAbout(body, &bike->side_axis, 1); // UNUSED: the result is thrown away
    roll_by_front_normal = RR_vec3Dot(&front_arm_x_normal, &bike->forward_axis);
    roll_by_rear_normal = RR_vec3Dot(&rear_arm_x_normal, &bike->forward_axis);
    roll_by_front_side = RR_vec3Dot(&front_arm_x_side, &bike->forward_axis);
    roll_by_rear_side = RR_vec3Dot(&rear_arm_x_side, &bike->forward_axis);
    roll_rhs = -RR_vec3Dot(&body->torque, &bike->forward_axis) + RR_vec3Dot(&front_spring_torque, &bike->forward_axis) +
        RR_vec3Dot(&rear_spring_torque, &bike->forward_axis);
    yaw_by_front_side = -pitch_by_front_normal;
    yaw_by_rear_side = -pitch_by_rear_normal;
    yaw_rhs = (-bike->wheel[WHEEL_FRONT].force.x * -roll_by_front_normal -
               bike->wheel[WHEEL_REAR].force.x * -roll_by_rear_normal) * 0.5f -
        RR_vec3Dot(&body->torque, &bike->normal_axis);
    side_det = roll_by_rear_side * yaw_by_front_side - yaw_by_rear_side * roll_by_front_side;
    normal_det = roll_by_front_normal * pitch_by_rear_normal - pitch_by_front_normal * roll_by_rear_normal;
    yaw_diff = yaw_by_front_side - yaw_by_rear_side;
    pitch_diff = pitch_by_rear_normal - pitch_by_front_normal;
    det = normal_by_turn * normal_det * yaw_diff + side_by_turn * side_det * pitch_diff;
    if (det != 0.0f) {
        inv_det = 1.0f / det;
        // ORIGINAL BUG: the sign of the side_rhs * pitch_by_rear_normal * side_det term is wrong. The front wheel gets
        // a wrong normal force on ground that tilts sideways (on level ground normal_by_turn is 0 and the term is
        // gone). Meant was -side_rhs, as solving the five equations gives; the other three forces are right.
        bike->wheel[WHEEL_FRONT].force.z =
            (side_by_turn * (normal_rhs * pitch_by_rear_normal - pitch_rhs) * side_det +
             normal_by_turn * (side_rhs * pitch_by_rear_normal * side_det +
                               yaw_diff * (roll_rhs * pitch_by_rear_normal - pitch_rhs * roll_by_rear_normal) +
                               pitch_by_rear_normal * yaw_rhs * (roll_by_rear_side - roll_by_front_side))) * inv_det;
        bike->wheel[WHEEL_REAR].force.z =
            (side_by_turn * (pitch_rhs - pitch_by_front_normal * normal_rhs) * side_det +
             normal_by_turn * (pitch_by_front_normal * side_rhs * side_det +
                               yaw_diff * (pitch_rhs * roll_by_front_normal - pitch_by_front_normal * roll_rhs) +
                               pitch_by_front_normal * yaw_rhs * (roll_by_front_side - roll_by_rear_side))) * inv_det;
        bike->wheel[WHEEL_FRONT].force.y =
            (side_by_turn * (yaw_by_rear_side * normal_rhs * normal_det +
                             pitch_diff * (yaw_rhs * roll_by_rear_side - roll_rhs * yaw_by_rear_side) +
                             pitch_rhs * yaw_by_rear_side * (roll_by_rear_normal - roll_by_front_normal)) +
             normal_by_turn * (yaw_rhs - yaw_by_rear_side * side_rhs) * normal_det) * inv_det;
        bike->wheel[WHEEL_REAR].force.y =
            (side_by_turn * (pitch_by_front_normal * normal_rhs * normal_det +
                             pitch_diff * (yaw_by_front_side * roll_rhs - yaw_rhs * roll_by_front_side) +
                             pitch_rhs * yaw_by_front_side * (roll_by_front_normal - roll_by_rear_normal)) +
             normal_by_turn * (yaw_by_front_side * side_rhs - yaw_rhs) * normal_det) * inv_det;
    } else {
        bike->wheel[WHEEL_REAR].force.z = bike->wheel[WHEEL_FRONT].force.z = normal_rhs * 0.5f;
    }
    // No good solution: shares the weight, drops the other forces and crashes.
    if (MAX_WHEEL_FORCE < fabsf(bike->wheel[WHEEL_FRONT].force.z) ||
        MAX_WHEEL_FORCE < fabsf(bike->wheel[WHEEL_REAR].force.z)) {
        u16 was_tumbling = bike->tumbling;
        Racer *racer = bike->racer;

        bike->wheel[WHEEL_REAR].force.z = bike->wheel[WHEEL_FRONT].force.z = normal_rhs * 0.5f;
        bike->wheel[WHEEL_FRONT].force.y = 0.0f;
        bike->wheel[WHEEL_REAR].force.y = 0.0f;
        bike->wheel[WHEEL_FRONT].force.x = 0.0f;
        bike->wheel[WHEEL_REAR].force.x = 0.0f;
        if (was_tumbling == 0) {
            RR_racerCrashCount(racer);
            RR_bikeCrash(bike);
        }
    }
    // Do the tires hold that?
    rear_friction = RR_bikeWheelGrip(bike, &bike->wheel[WHEEL_REAR], &rear_force, &rear_limit);
    RR_bikeWheelGrip(bike, &bike->wheel[WHEEL_FRONT], &front_force, &front_limit);
    if (bike->wheel[WHEEL_REAR].force.z < 0.0f) {
        bike->wheel[WHEEL_REAR].force.x = bike->wheel[WHEEL_REAR].force.y = 0.0f;
    }
    if (bike->wheel[WHEEL_FRONT].force.z < 0.0f) {
        bike->wheel[WHEEL_FRONT].force.x = bike->wheel[WHEEL_FRONT].force.y = 0.0f;
    }
    // The rear wheel slides: its forward and sideways forces are fixed parts of its normal force. The front wheel's
    // sideways force is cut to its limit.
    if (rear_force > rear_limit) {
        // Two variables are used again for something else, as in the ROM: side_rhs is now the right-hand side of the
        // pitch equation, and brake_force the 1.0f that both wheels have in the normal one (inferred from its
        // register).
        side_per_normal = rear_friction * bike->wheel[WHEEL_REAR].force.y / rear_force;
        forward_per_normal = bike->wheel[WHEEL_REAR].grip_friction *
            surfaces[bike->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_GRIP] *
            bike->wheel[WHEEL_REAR].force.x / rear_force;
        pitch_by_rear = pitch_by_rear_normal + RR_vec3Dot(&rear_arm_x_forward, &bike->side_axis) * forward_per_normal;
        side_rhs = -RR_vec3Dot(&body->torque, &bike->side_axis) + RR_vec3Dot(&front_spring_torque, &bike->side_axis) +
            RR_vec3Dot(&rear_spring_torque, &bike->side_axis);
        pitch_by_front = pitch_by_front_normal;
        brake_force = 1.0f;
        det = pitch_by_rear * brake_force - pitch_by_front * brake_force;
        if (det != 0.0f) {
            inv_det = 1.0f / det;
            bike->wheel[WHEEL_FRONT].force.z = (pitch_by_rear * normal_rhs - side_rhs) * inv_det;
            bike->wheel[WHEEL_REAR].force.z = (side_rhs - pitch_by_front * normal_rhs) * inv_det;
            front_force = fabsf(bike->wheel[WHEEL_FRONT].force.y);
            front_limit = bike->wheel[WHEEL_FRONT].grip_friction *
                RR_maxF(bike->wheel[WHEEL_FRONT].force.z, bike->wheel[WHEEL_REAR].force.z) *
                surfaces[bike->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_GRIP];
            if (front_limit < 0.0f) {
                front_limit = 0.0f;
            }
            if (front_limit < front_force) {
                bike->wheel[WHEEL_FRONT].force.y /= front_force;
                bike->wheel[WHEEL_FRONT].force.y *= front_limit;
            }
            bike->wheel[WHEEL_REAR].force.y = side_per_normal * bike->wheel[WHEEL_REAR].force.z;
            bike->wheel[WHEEL_REAR].force.x = forward_per_normal * bike->wheel[WHEEL_REAR].force.z;
        }
    } else {
        // The same for a front wheel that slides.
        front_limit = RR_maxF(front_limit,
                              bike->wheel[WHEEL_FRONT].grip_friction *
                                  surfaces[bike->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_GRIP] *
                                  bike->wheel[WHEEL_REAR].force.z);
        if (front_limit < front_force) {
            side_per_normal = bike->wheel[WHEEL_FRONT].grip_friction *
                surfaces[bike->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_GRIP] *
                bike->wheel[WHEEL_FRONT].force.y / front_force;
            forward_per_normal = bike->wheel[WHEEL_FRONT].grip_friction *
                surfaces[bike->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_GRIP] *
                bike->wheel[WHEEL_FRONT].force.x / front_force;
            pitch_by_front = pitch_by_front_normal +
                RR_vec3Dot(&front_arm_x_forward, &bike->side_axis) * forward_per_normal;
            side_rhs = -RR_vec3Dot(&body->torque, &bike->side_axis) +
                RR_vec3Dot(&front_spring_torque, &bike->side_axis) + RR_vec3Dot(&rear_spring_torque, &bike->side_axis);
            pitch_by_rear = pitch_by_rear_normal;
            brake_force = 1.0f;
            det = pitch_by_rear * brake_force - pitch_by_front * brake_force;
            if (det != 0.0f) {
                inv_det = 1.0f / det;
                bike->wheel[WHEEL_FRONT].force.z = (pitch_by_rear * normal_rhs - side_rhs) * inv_det;
                bike->wheel[WHEEL_REAR].force.z = (side_rhs - pitch_by_front * normal_rhs) * inv_det;
                bike->wheel[WHEEL_FRONT].force.y = side_per_normal * bike->wheel[WHEEL_FRONT].force.z;
                bike->wheel[WHEEL_FRONT].force.x = forward_per_normal * bike->wheel[WHEEL_FRONT].force.z;
            }
        }
    }
    if (MAX_WHEEL_FORCE < RR_vec3Length(&bike->wheel[WHEEL_FRONT].force) ||
        MAX_WHEEL_FORCE < RR_vec3Length(&bike->wheel[WHEEL_REAR].force)) {
        Racer *racer;
        u16 was_tumbling;

        RR_vec3Zero(&bike->wheel[WHEEL_FRONT].force);
        RR_vec3Zero(&bike->wheel[WHEEL_REAR].force);
        was_tumbling = bike->tumbling;
        racer = bike->racer;
        if (was_tumbling == 0) {
            RR_racerCrashCount(racer);
            RR_bikeCrash(bike);
        }
    }
    RR_vec3Add(&body->force, &body_brake_force, &body->force);
    // The turned front wheel pushes the bike sideways.
    steer_force = -body->params.mass * RR_vec3Dot(&bike->body.vel, &bike->forward_axis) * tanf(bike->turn_angle);
    body->force.x += steer_force * bike->level_side.x;
    body->force.y += steer_force * bike->level_side.y;
    body->force.z += steer_force * bike->level_side.z;
    bike->wheel_force.x += steer_force * bike->level_side.x;
    bike->wheel_force.y += steer_force * bike->level_side.y;
    bike->wheel_force.z += steer_force * bike->level_side.z;
}

// Contact forces with only the rear wheel on the ground, gripping.
// The engine's force is known. Two equations give the wheel's normal (force.z) and sideways (force.y) forces: the bike
// must not roll, and the wheel must not move into the ground, the turning of the body included. RR_bikeWheelGrip then
// only sets how far the tires slide (sliding_fract, slide_timer): its limit isn't applied to the forces here.
void RR_bikeForcesWheelie(Bike *bike) {
    Body *body = &bike->body;
    Vec3f arm_x_normal, arm_x_side, arm_x_forward, torque_x_arm, spring_torque, spring_torque_x_arm, mass_per_inertia;
    f32 force, limit;
    f32 spring_force, torque_inertia, roll_by_normal, arm_normal, arm_side, arm_sq, roll_by_side, roll_rhs,
        normal_by_normal, normal_rhs, det, inv_det, drive_force, normal_by_side;

    RR_vec3Cross(&body->torque, &bike->wheel[WHEEL_REAR].arm_next, &torque_x_arm);
    RR_vec3Cross(&bike->wheel[WHEEL_REAR].arm_next, &bike->normal_axis, &arm_x_normal);
    RR_vec3Cross(&bike->wheel[WHEEL_REAR].arm_next, &bike->side_axis, &arm_x_side);
    // UNUSED: arm_x_forward is never read
    RR_vec3Cross(&bike->wheel[WHEEL_REAR].arm_next, &bike->forward_axis, &arm_x_forward);
    if (GROUND_DEPTH_AIR < bike->depth[BIKE_POINT_REAR_WHEEL]) {
        spring_force = bike->gravity_scale *
            RR_groundSpringForce(bike->depth[BIKE_POINT_REAR_WHEEL], &bike->wheel[WHEEL_REAR].normal_axis,
                                 body->params.mass);
    } else {
        spring_force = 0.0f;
    }
    RR_vec3Scale(&arm_x_normal, &spring_torque, spring_force);
    RR_vec3Cross(&spring_torque, &bike->wheel[WHEEL_REAR].arm_next, &spring_torque_x_arm);
    arm_normal = RR_vec3Dot(&bike->wheel[WHEEL_REAR].arm_next, &bike->normal_axis);
    arm_side = RR_vec3Dot(&bike->wheel[WHEEL_REAR].arm_next, &bike->side_axis);
    RR_vec3Dot(&bike->wheel[WHEEL_REAR].arm_next, &bike->forward_axis); // UNUSED: thrown away
    arm_sq = RR_vec3Dot(&bike->wheel[WHEEL_REAR].arm_next, &bike->wheel[WHEEL_REAR].arm_next);
    mass_per_inertia.z = body->params.mass / RR_bodyInertiaAbout(body, &arm_x_normal, 1);
    mass_per_inertia.y = body->params.mass / RR_bodyInertiaAbout(body, &arm_x_side, 1);
    torque_inertia = RR_bodyInertiaAbout(body, &body->torque, 1);
    drive_force = RR_bikeDriveForce(bike);
    bike->wheel[WHEEL_REAR].force.x += drive_force;
    bike->wheel[WHEEL_REAR].torque = -drive_force * bike->wheel[WHEEL_REAR].radius;
    roll_by_normal = RR_vec3Dot(&arm_x_normal, &bike->forward_axis);
    roll_by_side = RR_vec3Dot(&arm_x_side, &bike->forward_axis);
    roll_rhs = -RR_vec3Dot(&body->torque, &bike->forward_axis) + RR_vec3Dot(&spring_torque, &bike->forward_axis);
    normal_by_normal = mass_per_inertia.z * (arm_sq - arm_normal * arm_normal) + 1.0f;
    normal_by_side = -mass_per_inertia.y * arm_normal * arm_side;
    normal_rhs = -RR_vec3Dot(&body->force, &bike->normal_axis) -
        body->params.mass / torque_inertia * RR_vec3Dot(&torque_x_arm, &bike->normal_axis) + spring_force +
        body->params.mass / torque_inertia * RR_vec3Dot(&spring_torque_x_arm, &bike->normal_axis);
    det = roll_by_normal * normal_by_side - roll_by_side * normal_by_normal;
    if (det != 0.0f) {
        inv_det = 1.0f / det;
        bike->wheel[WHEEL_REAR].force.z = (normal_by_side * roll_rhs - roll_by_side * normal_rhs) * inv_det;
        bike->wheel[WHEEL_REAR].force.y = (roll_by_normal * normal_rhs - normal_by_normal * roll_rhs) * inv_det;
    } else {
        // ORIGINAL BUG: a torque is used as the normal force. Hardly any effect: det is almost never exactly 0. Meant
        // was normal_rhs, which RR_bikeForcesStoppie has here.
        bike->wheel[WHEEL_REAR].force.z = roll_rhs;
    }
    RR_bikeWheelGrip(bike, &bike->wheel[WHEEL_FRONT], &force, &limit);
    RR_bikeWheelGrip(bike, &bike->wheel[WHEEL_REAR], &force, &limit);
}

// RR_bikeForcesWheelie without the grip check: the engine's force is known, two equations (no roll, the wheel doesn't
// move into the ground) give the rear wheel's normal and sideways forces.
// UNUSED: nothing calls it
void RR_bikeForcesWheelie2(Bike *bike) {
    Body *body = &bike->body;
    Vec3f arm_x_normal, arm_x_side, torque_x_arm, spring_torque, spring_torque_x_arm, mass_per_inertia;
    f32 spring_force, torque_inertia, roll_by_normal, arm_normal, arm_side, arm_sq, roll_by_side, roll_rhs,
        normal_by_normal, normal_rhs, det, inv_det, drive_force, normal_by_side;

    RR_vec3Cross(&body->torque, &bike->wheel[WHEEL_REAR].arm_next, &torque_x_arm);
    RR_vec3Cross(&bike->wheel[WHEEL_REAR].arm_next, &bike->normal_axis, &arm_x_normal);
    RR_vec3Cross(&bike->wheel[WHEEL_REAR].arm_next, &bike->side_axis, &arm_x_side);
    if (GROUND_DEPTH_AIR < bike->depth[BIKE_POINT_REAR_WHEEL]) {
        spring_force = bike->gravity_scale *
            RR_groundSpringForce(bike->depth[BIKE_POINT_REAR_WHEEL], &bike->wheel[WHEEL_REAR].normal_axis,
                                 body->params.mass);
    } else {
        spring_force = 0.0f;
    }
    RR_vec3Scale(&arm_x_normal, &spring_torque, spring_force);
    RR_vec3Cross(&spring_torque, &bike->wheel[WHEEL_REAR].arm_next, &spring_torque_x_arm);
    arm_normal = RR_vec3Dot(&bike->wheel[WHEEL_REAR].arm_next, &bike->normal_axis);
    arm_side = RR_vec3Dot(&bike->wheel[WHEEL_REAR].arm_next, &bike->side_axis);
    RR_vec3Dot(&bike->wheel[WHEEL_REAR].arm_next, &bike->forward_axis); // UNUSED: thrown away
    arm_sq = RR_vec3Dot(&bike->wheel[WHEEL_REAR].arm_next, &bike->wheel[WHEEL_REAR].arm_next);
    mass_per_inertia.z = body->params.mass / RR_bodyInertiaAbout(body, &arm_x_normal, 1);
    mass_per_inertia.y = body->params.mass / RR_bodyInertiaAbout(body, &arm_x_side, 1);
    torque_inertia = RR_bodyInertiaAbout(body, &body->torque, 1);
    drive_force = RR_bikeDriveForce(bike);
    bike->wheel[WHEEL_REAR].force.x += drive_force;
    bike->wheel[WHEEL_REAR].torque = -drive_force * bike->wheel[WHEEL_REAR].radius;
    roll_by_normal = RR_vec3Dot(&arm_x_normal, &bike->forward_axis);
    roll_by_side = RR_vec3Dot(&arm_x_side, &bike->forward_axis);
    roll_rhs = -RR_vec3Dot(&body->torque, &bike->forward_axis) + RR_vec3Dot(&spring_torque, &bike->forward_axis);
    normal_by_normal = mass_per_inertia.z * (arm_sq - arm_normal * arm_normal) + 1.0f;
    normal_by_side = -mass_per_inertia.y * arm_normal * arm_side;
    normal_rhs = -RR_vec3Dot(&body->force, &bike->normal_axis) -
        body->params.mass / torque_inertia * RR_vec3Dot(&torque_x_arm, &bike->normal_axis) + spring_force +
        body->params.mass / torque_inertia * RR_vec3Dot(&spring_torque_x_arm, &bike->normal_axis);
    det = roll_by_normal * normal_by_side - roll_by_side * normal_by_normal;
    if (det != 0.0f) {
        inv_det = 1.0f / det;
        bike->wheel[WHEEL_REAR].force.z = (normal_by_side * roll_rhs - roll_by_side * normal_rhs) * inv_det;
        bike->wheel[WHEEL_REAR].force.y = (roll_by_normal * normal_rhs - normal_by_normal * roll_rhs) * inv_det;
    } else {
        // ORIGINAL BUG: a torque is used as the normal force, as in RR_bikeForcesWheelie. No effect: never called.
        // Meant was normal_rhs.
        bike->wheel[WHEEL_REAR].force.z = roll_rhs;
    }
}

// Contact forces with only the front wheel on the ground, gripping.
// Three equations give its normal (force.z), sideways (force.y) and forward (force.x) forces: the bike must not roll,
// and the wheel's contact point must move neither into the ground nor forward, the turning of the body included. The
// forward force is then limited to what the brake gives, in both directions.
void RR_bikeForcesStoppie(Bike *bike) {
    Body *body = &bike->body;
    Vec3f arm_x_normal, arm_x_side, arm_x_forward, torque_x_arm, spring_torque, spring_torque_x_arm, mass_per_inertia;
    f32 normal_force, sum;
    f32 brake_force, arm_side, spring_force, torque_inertia, roll_by_normal, normal_by_normal, roll_by_side,
        normal_by_side, forward_by_side, normal_by_forward, roll_rhs, normal_rhs, forward_by_normal, inv_det,
        forward_rhs, det, arm_sq, arm_forward, arm_normal, forward_by_forward, roll_by_forward;

    RR_vec3Cross(&body->torque, &bike->wheel[WHEEL_FRONT].arm_next, &torque_x_arm);
    RR_vec3Cross(&bike->wheel[WHEEL_FRONT].arm_next, &bike->normal_axis, &arm_x_normal);
    RR_vec3Cross(&bike->wheel[WHEEL_FRONT].arm_next, &bike->side_axis, &arm_x_side);
    RR_vec3Cross(&bike->wheel[WHEEL_FRONT].arm_next, &bike->forward_axis, &arm_x_forward);
    if (GROUND_DEPTH_AIR < bike->depth[BIKE_POINT_FRONT_WHEEL]) {
        spring_force = bike->gravity_scale *
            RR_groundSpringForce(bike->depth[BIKE_POINT_FRONT_WHEEL], &bike->wheel[WHEEL_FRONT].normal_axis,
                                 bike->body.params.mass);
    } else {
        spring_force = 0.0f;
    }
    RR_vec3Scale(&arm_x_normal, &spring_torque, spring_force);
    RR_vec3Cross(&spring_torque, &bike->wheel[WHEEL_FRONT].arm_next, &spring_torque_x_arm);
    arm_normal = RR_vec3Dot(&bike->wheel[WHEEL_FRONT].arm_next, &bike->normal_axis);
    arm_side = RR_vec3Dot(&bike->wheel[WHEEL_FRONT].arm_next, &bike->side_axis);
    arm_forward = RR_vec3Dot(&bike->wheel[WHEEL_FRONT].arm_next, &bike->forward_axis);
    arm_sq = RR_vec3Dot(&bike->wheel[WHEEL_FRONT].arm_next, &bike->wheel[WHEEL_FRONT].arm_next);
    mass_per_inertia.z = body->params.mass / RR_bodyInertiaAbout(body, &arm_x_normal, 1);
    mass_per_inertia.y = body->params.mass / RR_bodyInertiaAbout(body, &arm_x_side, 1);
    mass_per_inertia.x = body->params.mass / RR_bodyInertiaAbout(body, &arm_x_forward, 1);
    torque_inertia = RR_bodyInertiaAbout(body, &body->torque, 1);
    brake_force = RR_bikeBrakeTorque(bike) / bike->wheel[WHEEL_FRONT].radius;
    // A forward force has no torque about forward_axis.
    roll_by_forward = 0.0f;
    roll_by_normal = RR_vec3Dot(&arm_x_normal, &bike->forward_axis);
    roll_by_side = RR_vec3Dot(&arm_x_side, &bike->forward_axis);
    roll_rhs = -RR_vec3Dot(&body->torque, &bike->forward_axis) + RR_vec3Dot(&spring_torque, &bike->forward_axis);
    normal_by_normal = mass_per_inertia.z * (arm_sq - arm_normal * arm_normal) + 1.0f;
    normal_by_side = -mass_per_inertia.y * arm_normal * arm_side;
    normal_by_forward = -mass_per_inertia.x * arm_normal * arm_forward;
    normal_rhs = -RR_vec3Dot(&body->force, &bike->normal_axis) -
        body->params.mass / torque_inertia * RR_vec3Dot(&torque_x_arm, &bike->normal_axis) + spring_force +
        body->params.mass / torque_inertia * RR_vec3Dot(&spring_torque_x_arm, &bike->normal_axis);
    forward_by_normal = -mass_per_inertia.z * arm_forward * arm_normal;
    forward_by_side = -mass_per_inertia.y * arm_forward * arm_side;
    forward_by_forward = mass_per_inertia.x * (arm_sq - arm_forward * arm_forward) + 1.0f;
    forward_rhs = -RR_vec3Dot(&body->force, &bike->forward_axis) -
        body->params.mass / torque_inertia * RR_vec3Dot(&torque_x_arm, &bike->forward_axis) +
        body->params.mass / torque_inertia * RR_vec3Dot(&spring_torque_x_arm, &bike->forward_axis);
    det = roll_by_normal * (forward_by_side * normal_by_forward - normal_by_side * forward_by_forward) +
        normal_by_normal * (roll_by_side * forward_by_forward - forward_by_side * roll_by_forward) +
        forward_by_normal * (normal_by_side * roll_by_forward - roll_by_side * normal_by_forward);
    if (det != 0.0f) {
        inv_det = 1.0f / det;
        sum = roll_rhs * (forward_by_side * normal_by_forward - normal_by_side * forward_by_forward);
        sum += normal_rhs * (roll_by_side * forward_by_forward - forward_by_side * roll_by_forward);
        sum += forward_rhs * (normal_by_side * roll_by_forward - roll_by_side * normal_by_forward);
        normal_force = sum;
        normal_force *= inv_det;
        bike->wheel[WHEEL_FRONT].force.z = normal_force;
        bike->wheel[WHEEL_FRONT].force.y =
            (roll_rhs * (normal_by_normal * forward_by_forward - normal_by_forward * forward_by_normal) +
             normal_rhs * (forward_by_normal * roll_by_forward - roll_by_normal * forward_by_forward) +
             forward_rhs * (roll_by_normal * normal_by_forward - normal_by_normal * roll_by_forward)) * inv_det;
        bike->wheel[WHEEL_FRONT].force.x =
            (roll_rhs * (normal_by_side * forward_by_normal - normal_by_normal * forward_by_side) +
             normal_rhs * (roll_by_normal * forward_by_side - roll_by_side * forward_by_normal) +
             forward_rhs * (normal_by_normal * roll_by_side - roll_by_normal * normal_by_side)) * inv_det;
    } else {
        bike->wheel[WHEEL_FRONT].force.z = normal_rhs;
        bike->wheel[WHEEL_FRONT].force.x = bike->wheel[WHEEL_FRONT].force.y = 0.0f;
    }
    if (brake_force < bike->wheel[WHEEL_FRONT].force.x) {
        bike->wheel[WHEEL_FRONT].force.x = brake_force;
    } else if (bike->wheel[WHEEL_FRONT].force.x < -brake_force) {
        bike->wheel[WHEEL_FRONT].force.x = -brake_force;
    }
    bike->wheel[WHEEL_FRONT].torque = bike->wheel[WHEEL_FRONT].force.x * bike->wheel[WHEEL_FRONT].radius;
}

// Contact forces in the air: there are none, so it does nothing. RR_bikeForces has a case for every state.
// UNUSED: bike (never read).
void RR_bikeForcesAir(Bike *bike) {
}

// Contact forces with both wheels sliding.
// Works out which way each tire slips over the ground: the wheel's velocity less that of the turning tire. Friction
// works against the slip in proportion to the normal force, so only the two normal forces are unknown, and two
// equations (normal and pitch) give them. Then the friction is added to force.x and force.y. On a wheel whose surface
// has just changed it may catch for this step (spike_prob), more likely the more it moves sideways.
void RR_bikeForcesSliding(Bike *bike) {
    Body *body = &bike->body;
    Vec3f front_arm_x_normal, rear_arm_x_normal, front_arm_x_slip, rear_arm_x_slip, front_slip, rear_slip,
        rear_spring_torque, front_spring_torque;
    f32 front_spring, rear_spring, normal_rhs, pitch_by_front_normal, pitch_by_rear_normal, body_pitch,
        rear_spring_pitch, front_spring_pitch, friction_force, det, inv_det, spike_prob;

    RR_vec3Cross(&bike->wheel[WHEEL_FRONT].arm_next, &bike->normal_axis, &front_arm_x_normal);
    RR_vec3Cross(&bike->wheel[WHEEL_REAR].arm_next, &bike->normal_axis, &rear_arm_x_normal);
    if (GROUND_DEPTH_AIR < bike->depth[BIKE_POINT_FRONT_WHEEL]) {
        front_spring = bike->gravity_scale *
            RR_groundSpringForce(bike->depth[BIKE_POINT_FRONT_WHEEL], &bike->wheel[WHEEL_FRONT].normal_axis,
                                 bike->body.params.mass);
    } else {
        front_spring = 0.0f;
    }
    if (GROUND_DEPTH_AIR < bike->depth[BIKE_POINT_REAR_WHEEL]) {
        rear_spring = bike->gravity_scale *
            RR_groundSpringForce(bike->depth[BIKE_POINT_REAR_WHEEL], &bike->wheel[WHEEL_REAR].normal_axis,
                                 body->params.mass);
    } else {
        rear_spring = 0.0f;
    }
    RR_vec3Scale(&front_arm_x_normal, &front_spring_torque, front_spring);
    RR_vec3Scale(&rear_arm_x_normal, &rear_spring_torque, rear_spring);
    // Which way each tire slips: the wheel's velocity less the tire's own.
    front_slip.x = bike->wheel[WHEEL_FRONT].vel_next.x -
        bike->wheel[WHEEL_FRONT].omega * bike->speed_scale * bike->wheel[WHEEL_FRONT].radius * bike->forward_axis.x;
    front_slip.y = bike->wheel[WHEEL_FRONT].vel_next.y -
        bike->wheel[WHEEL_FRONT].omega * bike->speed_scale * bike->wheel[WHEEL_FRONT].radius * bike->forward_axis.y;
    front_slip.z = bike->wheel[WHEEL_FRONT].vel_next.z -
        bike->wheel[WHEEL_FRONT].omega * bike->speed_scale * bike->wheel[WHEEL_FRONT].radius * bike->forward_axis.z;
    RR_vec3Reject(&front_slip, &bike->normal_axis, &front_slip);
    RR_vec3Normalize(&front_slip);
    RR_vec3Cross(&bike->wheel[WHEEL_FRONT].arm_next, &front_slip, &front_arm_x_slip);
    rear_slip.x = bike->wheel[WHEEL_REAR].vel_next.x -
        bike->wheel[WHEEL_REAR].omega * bike->speed_scale * bike->wheel[WHEEL_REAR].radius * bike->forward_axis.x;
    rear_slip.y = bike->wheel[WHEEL_REAR].vel_next.y -
        bike->wheel[WHEEL_REAR].omega * bike->speed_scale * bike->wheel[WHEEL_REAR].radius * bike->forward_axis.y;
    rear_slip.z = bike->wheel[WHEEL_REAR].vel_next.z -
        bike->wheel[WHEEL_REAR].omega * bike->speed_scale * bike->wheel[WHEEL_REAR].radius * bike->forward_axis.z;
    RR_vec3Reject(&rear_slip, &bike->normal_axis, &rear_slip);
    RR_vec3Normalize(&rear_slip);
    RR_vec3Cross(&bike->wheel[WHEEL_REAR].arm_next, &rear_slip, &rear_arm_x_slip);
    normal_rhs = -RR_vec3Dot(&body->force, &bike->normal_axis) + rear_spring + front_spring;
    pitch_by_front_normal = RR_vec3Dot(&front_arm_x_normal, &bike->side_axis) -
        g_surface_props[bike->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_SLIDE] *
            bike->wheel[WHEEL_FRONT].slide_friction * RR_vec3Dot(&front_arm_x_slip, &bike->side_axis);
    pitch_by_rear_normal = RR_vec3Dot(&rear_arm_x_normal, &bike->side_axis) -
        g_surface_props[bike->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_SLIDE] *
            bike->wheel[WHEEL_REAR].slide_friction * RR_vec3Dot(&rear_arm_x_slip, &bike->side_axis);
    body_pitch = RR_vec3Dot(&body->torque, &bike->side_axis);
    rear_spring_pitch = RR_vec3Dot(&rear_spring_torque, &bike->side_axis);
    front_spring_pitch = RR_vec3Dot(&front_spring_torque, &bike->side_axis);
    // friction_force is the pitch equation's right-hand side until both normal forces are known, as in the ROM.
    friction_force = -body_pitch + rear_spring_pitch + front_spring_pitch;
    det = pitch_by_rear_normal - pitch_by_front_normal;
    if (det != 0.0f) {
        inv_det = 1.0f / det;
        bike->wheel[WHEEL_FRONT].force.z = (pitch_by_rear_normal * normal_rhs - friction_force) * inv_det;
        bike->wheel[WHEEL_REAR].force.z = (friction_force - pitch_by_front_normal * normal_rhs) * inv_det;
        // ORIGINAL BUG (likely): the sign is lost, a pull (< -MAX_WHEEL_FORCE) becomes the strongest push. The bike
        // could be thrown up instead of held, but forces this large are rare. Probably meant to keep the sign.
        if (MAX_WHEEL_FORCE < fabsf(bike->wheel[WHEEL_FRONT].force.z)) {
            bike->wheel[WHEEL_FRONT].force.z = MAX_WHEEL_FORCE;
        }
        if (MAX_WHEEL_FORCE < fabsf(bike->wheel[WHEEL_REAR].force.z)) {
            bike->wheel[WHEEL_REAR].force.z = MAX_WHEEL_FORCE;
        }
        // Friction against the slip.
        friction_force = g_surface_props[bike->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_SLIDE] *
            bike->wheel[WHEEL_FRONT].slide_friction * bike->wheel[WHEEL_FRONT].force.z;
        if (bike->obj[BIKE_POINT_FRONT_WHEEL].surface != bike->prev_surface[BIKE_POINT_FRONT_WHEEL]) {
            spike_prob = fabsf(RR_vec3Dot(&bike->wheel[WHEEL_FRONT].vel_next, &bike->side_axis));
            if (0.0f < spike_prob) {
                spike_prob /= bike->wheel[WHEEL_FRONT].speed_next;
            }
            if (RR_rand01() < spike_prob) {
                if (body->speed < 10.0f) {
                    spike_prob *= body->speed * 0.1f;
                }
                friction_force *= spike_prob * 10.0f;
            }
        }
        friction_force = -friction_force;
        bike->wheel[WHEEL_FRONT].force.x += friction_force * RR_vec3Dot(&front_slip, &bike->forward_axis);
        friction_force *= RR_vec3Dot(&front_slip, &bike->side_axis);
        bike->wheel[WHEEL_FRONT].force.y += friction_force;
        friction_force = g_surface_props[bike->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_SLIDE] *
            bike->wheel[WHEEL_REAR].slide_friction * bike->wheel[WHEEL_REAR].force.z;
        if (bike->obj[BIKE_POINT_REAR_WHEEL].surface != bike->prev_surface[BIKE_POINT_REAR_WHEEL]) {
            spike_prob = fabsf(RR_vec3Dot(&bike->wheel[WHEEL_REAR].vel_next, &bike->side_axis));
            if (0.0f < spike_prob) {
                spike_prob /= bike->wheel[WHEEL_REAR].speed_next;
            }
            if (RR_rand01() < spike_prob) {
                if (body->speed < 10.0f) {
                    spike_prob *= body->speed * 0.1f;
                }
                friction_force *= spike_prob * 10.0f;
            }
        }
        friction_force = -friction_force;
        bike->wheel[WHEEL_REAR].force.x += friction_force * RR_vec3Dot(&rear_slip, &bike->forward_axis);
        friction_force *= RR_vec3Dot(&rear_slip, &bike->side_axis);
        bike->wheel[WHEEL_REAR].force.y += friction_force;
    } else {
        bike->wheel[WHEEL_REAR].force.z = bike->wheel[WHEEL_FRONT].force.z = normal_rhs * 0.5f;
    }
}

// Contact forces with the rear wheel sliding and the front one gripping.
// The brake's force on the front wheel is known, and the rear wheel's friction works against its slip in proportion to
// its normal force. Three equations (normal, pitch and roll) give both normal forces and the front wheel's sideways
// force. Then the rear wheel's friction is added to its force.x and force.y; it may catch on the ground for this step.
void RR_bikeForcesRearSlide(Bike *bike) {
    Body *body = &bike->body;
    Vec3f front_arm_x_normal, front_arm_x_side, front_arm_x_forward, rear_arm_x_normal, rear_arm_x_slip, rear_slip,
        rear_spring_torque, front_spring_torque;
    f32 front_spring, rear_spring, brake_force, pitch_by_front_normal, roll_by_front_normal, pitch_by_rear_normal,
        normal_rhs, pitch_rhs, roll_by_rear_normal, pitch_by_front_side, roll_by_front_side, roll_rhs, det, inv_det,
        friction_force;

    RR_vec3Cross(&bike->wheel[WHEEL_FRONT].arm_next, &bike->normal_axis, &front_arm_x_normal);
    RR_vec3Cross(&bike->wheel[WHEEL_FRONT].arm_next, &bike->side_axis, &front_arm_x_side);
    RR_vec3Cross(&bike->wheel[WHEEL_FRONT].arm_next, &bike->forward_axis, &front_arm_x_forward);
    brake_force = RR_bikeBrakeTorque(bike) / bike->wheel[WHEEL_FRONT].radius;
    bike->wheel[WHEEL_FRONT].force.x -= brake_force;
    bike->wheel[WHEEL_FRONT].torque = -brake_force * bike->wheel[WHEEL_FRONT].radius;
    RR_vec3Cross(&bike->wheel[WHEEL_REAR].arm_next, &bike->normal_axis, &rear_arm_x_normal);
    if (GROUND_DEPTH_AIR < bike->depth[BIKE_POINT_FRONT_WHEEL]) {
        front_spring = bike->gravity_scale *
            RR_groundSpringForce(bike->depth[BIKE_POINT_FRONT_WHEEL], &bike->wheel[WHEEL_FRONT].normal_axis,
                                 bike->body.params.mass);
    } else {
        front_spring = 0.0f;
    }
    if (GROUND_DEPTH_AIR < bike->depth[BIKE_POINT_REAR_WHEEL]) {
        rear_spring = bike->gravity_scale *
            RR_groundSpringForce(bike->depth[BIKE_POINT_REAR_WHEEL], &bike->wheel[WHEEL_REAR].normal_axis,
                                 body->params.mass);
    } else {
        rear_spring = 0.0f;
    }
    RR_vec3Scale(&front_arm_x_normal, &front_spring_torque, front_spring);
    RR_vec3Scale(&rear_arm_x_normal, &rear_spring_torque, rear_spring);
    rear_slip.x = bike->wheel[WHEEL_REAR].vel_next.x -
        bike->wheel[WHEEL_REAR].omega * bike->wheel[WHEEL_REAR].radius * bike->speed_scale * bike->forward_axis.x;
    rear_slip.y = bike->wheel[WHEEL_REAR].vel_next.y -
        bike->wheel[WHEEL_REAR].omega * bike->wheel[WHEEL_REAR].radius * bike->speed_scale * bike->forward_axis.y;
    rear_slip.z = bike->wheel[WHEEL_REAR].vel_next.z -
        bike->wheel[WHEEL_REAR].omega * bike->wheel[WHEEL_REAR].radius * bike->speed_scale * bike->forward_axis.z;
    RR_vec3Reject(&rear_slip, &bike->normal_axis, &rear_slip);
    RR_vec3Normalize(&rear_slip);
    RR_vec3Cross(&bike->wheel[WHEEL_REAR].arm_next, &rear_slip, &rear_arm_x_slip);
    normal_rhs = -RR_vec3Dot(&body->force, &bike->normal_axis) + rear_spring + front_spring;
    pitch_by_front_normal = RR_vec3Dot(&front_arm_x_normal, &bike->side_axis);
    pitch_by_rear_normal = RR_vec3Dot(&rear_arm_x_normal, &bike->side_axis) -
        g_surface_props[bike->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_SLIDE] *
            bike->wheel[WHEEL_REAR].slide_friction * RR_vec3Dot(&rear_arm_x_slip, &bike->side_axis);
    pitch_rhs = -RR_vec3Dot(&body->torque, &bike->side_axis) -
        bike->wheel[WHEEL_FRONT].force.x * RR_vec3Dot(&front_arm_x_forward, &bike->side_axis) +
        RR_vec3Dot(&rear_spring_torque, &bike->side_axis) + RR_vec3Dot(&front_spring_torque, &bike->side_axis);
    roll_by_front_normal = RR_vec3Dot(&front_arm_x_normal, &bike->forward_axis);
    roll_by_rear_normal = RR_vec3Dot(&rear_arm_x_normal, &bike->forward_axis) -
        g_surface_props[bike->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_SLIDE] *
            bike->wheel[WHEEL_REAR].slide_friction * RR_vec3Dot(&rear_arm_x_slip, &bike->forward_axis);
    roll_by_front_side = RR_vec3Dot(&front_arm_x_side, &bike->forward_axis);
    roll_rhs = -RR_vec3Dot(&body->torque, &bike->forward_axis) -
        bike->wheel[WHEEL_FRONT].force.x * RR_vec3Dot(&front_arm_x_forward, &bike->forward_axis) +
        RR_vec3Dot(&rear_spring_torque, &bike->forward_axis) + RR_vec3Dot(&front_spring_torque, &bike->forward_axis);
    pitch_by_front_side = 0.0f;
    det = roll_by_rear_normal * pitch_by_front_side - pitch_by_rear_normal * roll_by_front_side +
        pitch_by_front_normal * roll_by_front_side - roll_by_front_normal * pitch_by_front_side;
    if (det != 0.0f) {
        inv_det = 1.0f / det;
        bike->wheel[WHEEL_FRONT].force.z =
            (normal_rhs * (roll_by_rear_normal * pitch_by_front_side - pitch_by_rear_normal * roll_by_front_side) +
             pitch_rhs * roll_by_front_side - roll_rhs * pitch_by_front_side) * inv_det;
        bike->wheel[WHEEL_REAR].force.z =
            (normal_rhs * pitch_by_front_normal * roll_by_front_side -
             normal_rhs * pitch_by_front_side * roll_by_front_normal -
             pitch_rhs * roll_by_front_side + roll_rhs * pitch_by_front_side) * inv_det;
        bike->wheel[WHEEL_FRONT].force.y =
            (normal_rhs * (pitch_by_rear_normal * roll_by_front_normal - pitch_by_front_normal * roll_by_rear_normal) +
             pitch_rhs * (roll_by_rear_normal - roll_by_front_normal) +
             roll_rhs * (pitch_by_front_normal - pitch_by_rear_normal)) * inv_det;
        // Friction against the slip. front_spring is the spike_prob from here on, as in the ROM.
        friction_force = g_surface_props[bike->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_SLIDE] *
            bike->wheel[WHEEL_REAR].slide_friction * bike->wheel[WHEEL_REAR].force.z;
        // ORIGINAL BUG (likely): no test whether the surface has just changed, which RR_bikeForcesSliding and
        // RR_bikeGroundContacts have. The sliding wheel can catch in any step, on an even road too. Probably meant to
        // have the test.
        front_spring = fabsf(RR_vec3Dot(&bike->wheel[WHEEL_REAR].vel_next, &bike->side_axis));
        if (0.0f < front_spring) {
            front_spring /= bike->wheel[WHEEL_REAR].speed_next;
        }
        if (RR_rand01() < front_spring) {
            if (body->speed < 10.0f) {
                front_spring *= body->speed * 0.1f;
            }
            friction_force *= front_spring * 10.0f;
        }
        friction_force = -friction_force;
        bike->wheel[WHEEL_REAR].force.x += friction_force * RR_vec3Dot(&rear_slip, &bike->forward_axis);
        friction_force *= RR_vec3Dot(&rear_slip, &bike->side_axis);
        bike->wheel[WHEEL_REAR].force.y += friction_force;
    } else {
        bike->wheel[WHEEL_FRONT].force.y = 0.0f;
        bike->wheel[WHEEL_REAR].force.z = bike->wheel[WHEEL_FRONT].force.z = normal_rhs * 0.5f;
    }
}

// Contact forces with the front wheel sliding and the rear one gripping: RR_bikeForcesRearSlide with the wheels
// swapped.
// The engine's force on the rear wheel is known, and the front wheel's friction works against its slip. Three
// equations (normal, pitch and roll) give both normal forces and the rear wheel's sideways force. Then the front
// wheel's friction is added; it may catch on the ground for this step. While wheelie_timer runs, the ground doesn't
// pull the front wheel down.
void RR_bikeForcesFrontSlide(Bike *bike) {
    Body *body = &bike->body;
    Vec3f rear_arm_x_normal, rear_arm_x_side, rear_arm_x_forward, front_arm_x_normal, front_arm_x_slip, front_slip,
        rear_spring_torque, front_spring_torque;
    f32 front_spring, rear_spring, drive_force, pitch_by_rear_normal, roll_by_rear_normal, pitch_by_front_normal,
        normal_rhs, pitch_rhs, roll_by_front_normal, pitch_by_rear_side, roll_by_rear_side, roll_rhs, det, inv_det,
        friction_force;

    RR_vec3Cross(&bike->wheel[WHEEL_REAR].arm_next, &bike->normal_axis, &rear_arm_x_normal);
    RR_vec3Cross(&bike->wheel[WHEEL_REAR].arm_next, &bike->side_axis, &rear_arm_x_side);
    RR_vec3Cross(&bike->wheel[WHEEL_REAR].arm_next, &bike->forward_axis, &rear_arm_x_forward);
    drive_force = RR_bikeDriveForce(bike);
    bike->wheel[WHEEL_REAR].force.x += drive_force;
    bike->wheel[WHEEL_REAR].torque = -drive_force * bike->wheel[WHEEL_REAR].radius;
    RR_vec3Cross(&bike->wheel[WHEEL_FRONT].arm_next, &bike->normal_axis, &front_arm_x_normal);
    if (GROUND_DEPTH_AIR < bike->depth[BIKE_POINT_FRONT_WHEEL]) {
        front_spring = bike->gravity_scale *
            RR_groundSpringForce(bike->depth[BIKE_POINT_FRONT_WHEEL], &bike->wheel[WHEEL_FRONT].normal_axis,
                                 bike->body.params.mass);
    } else {
        front_spring = 0.0f;
    }
    if (front_spring < 0.0f && 0.0f < bike->wheelie_timer) {
        front_spring = 0.0f;
    }
    if (GROUND_DEPTH_AIR < bike->depth[BIKE_POINT_REAR_WHEEL]) {
        rear_spring = bike->gravity_scale *
            RR_groundSpringForce(bike->depth[BIKE_POINT_REAR_WHEEL], &bike->wheel[WHEEL_REAR].normal_axis,
                                 body->params.mass);
    } else {
        rear_spring = 0.0f;
    }
    RR_vec3Scale(&front_arm_x_normal, &front_spring_torque, front_spring);
    RR_vec3Scale(&rear_arm_x_normal, &rear_spring_torque, rear_spring);
    front_slip.x = bike->wheel[WHEEL_FRONT].vel_next.x -
        bike->wheel[WHEEL_FRONT].omega * bike->speed_scale * bike->wheel[WHEEL_FRONT].radius * bike->forward_axis.x;
    front_slip.y = bike->wheel[WHEEL_FRONT].vel_next.y -
        bike->wheel[WHEEL_FRONT].omega * bike->speed_scale * bike->wheel[WHEEL_FRONT].radius * bike->forward_axis.y;
    front_slip.z = bike->wheel[WHEEL_FRONT].vel_next.z -
        bike->wheel[WHEEL_FRONT].omega * bike->speed_scale * bike->wheel[WHEEL_FRONT].radius * bike->forward_axis.z;
    RR_vec3Reject(&front_slip, &bike->normal_axis, &front_slip);
    RR_vec3Normalize(&front_slip);
    RR_vec3Cross(&bike->wheel[WHEEL_FRONT].arm_next, &front_slip, &front_arm_x_slip);
    normal_rhs = -RR_vec3Dot(&body->force, &bike->normal_axis) + rear_spring + front_spring;
    pitch_by_rear_normal = RR_vec3Dot(&rear_arm_x_normal, &bike->side_axis);
    pitch_by_front_normal = RR_vec3Dot(&front_arm_x_normal, &bike->side_axis) -
        g_surface_props[bike->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_SLIDE] *
            bike->wheel[WHEEL_FRONT].slide_friction * RR_vec3Dot(&front_arm_x_slip, &bike->side_axis);
    pitch_rhs = -RR_vec3Dot(&body->torque, &bike->side_axis) -
        bike->wheel[WHEEL_REAR].force.x * RR_vec3Dot(&rear_arm_x_forward, &bike->side_axis) +
        RR_vec3Dot(&rear_spring_torque, &bike->side_axis) + RR_vec3Dot(&front_spring_torque, &bike->side_axis);
    roll_by_rear_normal = RR_vec3Dot(&rear_arm_x_normal, &bike->forward_axis);
    roll_by_front_normal = RR_vec3Dot(&front_arm_x_normal, &bike->forward_axis) -
        g_surface_props[bike->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_SLIDE] *
            bike->wheel[WHEEL_FRONT].slide_friction * RR_vec3Dot(&front_arm_x_slip, &bike->forward_axis);
    roll_by_rear_side = RR_vec3Dot(&rear_arm_x_side, &bike->forward_axis);
    roll_rhs = -RR_vec3Dot(&body->torque, &bike->forward_axis) -
        bike->wheel[WHEEL_REAR].force.x * RR_vec3Dot(&rear_arm_x_forward, &bike->forward_axis) +
        RR_vec3Dot(&rear_spring_torque, &bike->forward_axis) + RR_vec3Dot(&front_spring_torque, &bike->forward_axis);
    pitch_by_rear_side = 0.0f;
    det = roll_by_front_normal * pitch_by_rear_side - pitch_by_front_normal * roll_by_rear_side +
        pitch_by_rear_normal * roll_by_rear_side - roll_by_rear_normal * pitch_by_rear_side;
    if (det != 0.0f) {
        inv_det = 1.0f / det;
        bike->wheel[WHEEL_REAR].force.z =
            (normal_rhs * (roll_by_front_normal * pitch_by_rear_side - pitch_by_front_normal * roll_by_rear_side) +
             pitch_rhs * roll_by_rear_side - roll_rhs * pitch_by_rear_side) * inv_det;
        bike->wheel[WHEEL_FRONT].force.z =
            (normal_rhs * pitch_by_rear_normal * roll_by_rear_side -
             normal_rhs * pitch_by_rear_side * roll_by_rear_normal -
             pitch_rhs * roll_by_rear_side + roll_rhs * pitch_by_rear_side) * inv_det;
        bike->wheel[WHEEL_REAR].force.y =
            (normal_rhs * (pitch_by_front_normal * roll_by_rear_normal - pitch_by_rear_normal * roll_by_front_normal) +
             pitch_rhs * (roll_by_front_normal - roll_by_rear_normal) +
             roll_rhs * (pitch_by_rear_normal - pitch_by_front_normal)) * inv_det;
        // Friction against the slip. rear_spring is the spike_prob from here on, as in the ROM.
        friction_force = g_surface_props[bike->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_SLIDE] *
            bike->wheel[WHEEL_FRONT].slide_friction * bike->wheel[WHEEL_FRONT].force.z;
        // ORIGINAL BUG (likely): no test whether the surface has just changed, which RR_bikeForcesSliding and
        // RR_bikeGroundContacts have. The sliding wheel can catch in any step, on an even road too. Probably meant to
        // have the test.
        rear_spring = fabsf(RR_vec3Dot(&bike->wheel[WHEEL_FRONT].vel_next, &bike->side_axis));
        if (0.0f < rear_spring) {
            rear_spring /= bike->wheel[WHEEL_FRONT].speed_next;
        }
        if (RR_rand01() < rear_spring) {
            if (body->speed < 10.0f) {
                rear_spring *= body->speed * 0.1f;
            }
            friction_force *= rear_spring * 10.0f;
        }
        friction_force = -friction_force;
        bike->wheel[WHEEL_FRONT].force.x += friction_force * RR_vec3Dot(&front_slip, &bike->forward_axis);
        friction_force *= RR_vec3Dot(&front_slip, &bike->side_axis);
        bike->wheel[WHEEL_FRONT].force.y += friction_force;
    } else {
        bike->wheel[WHEEL_FRONT].force.y = 0.0f;
        bike->wheel[WHEEL_FRONT].force.z = bike->wheel[WHEEL_REAR].force.z = normal_rhs * 0.5f;
    }
}

// Contact forces with only the front wheel on the ground, sliding.
// One equation gives its normal force: the wheel must not move into the ground, the turning of the body included.
// Friction in proportion to it works against the direction in which the wheel moves.
void RR_bikeForcesStoppieSlide(Bike *bike) {
    Body *body = &bike->body;
    Vec3f arm_x_normal, torque_x_arm, spin_vel, slip, mass_per_inertia, spring_torque, spring_torque_x_arm;
    f32 spring_force, arm_normal, arm_sq, mass_per_torque_inertia, torque_inertia, normal_by_normal, normal_rhs,
        body_force_normal, torque_normal, spring_normal, friction_force;

    RR_vec3Cross(&body->torque, &bike->wheel[WHEEL_FRONT].arm_next, &torque_x_arm);
    RR_vec3Cross(&bike->wheel[WHEEL_FRONT].arm_next, &bike->normal_axis, &arm_x_normal);
    if (GROUND_DEPTH_AIR < bike->depth[BIKE_POINT_FRONT_WHEEL]) {
        spring_force = bike->gravity_scale *
            RR_groundSpringForce(bike->depth[BIKE_POINT_FRONT_WHEEL], &bike->wheel[WHEEL_FRONT].normal_axis,
                                 body->params.mass);
    } else {
        spring_force = 0.0f;
    }
    RR_vec3Scale(&arm_x_normal, &spring_torque, spring_force);
    RR_vec3Cross(&spring_torque, &bike->wheel[WHEEL_FRONT].arm_next, &spring_torque_x_arm);
    arm_normal = RR_vec3Dot(&bike->wheel[WHEEL_FRONT].arm_next, &bike->normal_axis);
    arm_sq = RR_vec3Dot(&bike->wheel[WHEEL_FRONT].arm_next, &bike->wheel[WHEEL_FRONT].arm_next);
    mass_per_inertia.z = body->params.mass / RR_bodyInertiaAbout(body, &arm_x_normal, 1);
    torque_inertia = RR_bodyInertiaAbout(body, &body->torque, 1);
    normal_by_normal = mass_per_inertia.z * (arm_sq - arm_normal * arm_normal) + 1.0f;
    body_force_normal = RR_vec3Dot(&body->force, &bike->normal_axis);
    torque_normal = RR_vec3Dot(&torque_x_arm, &bike->normal_axis);
    spring_normal = RR_vec3Dot(&spring_torque_x_arm, &bike->normal_axis);
    mass_per_torque_inertia = body->params.mass / torque_inertia;
    normal_rhs = -body_force_normal - mass_per_torque_inertia * torque_normal + spring_force +
        mass_per_torque_inertia * spring_normal;
    if (normal_by_normal != 0.0f) {
        bike->wheel[WHEEL_FRONT].force.z = normal_rhs / normal_by_normal;
    } else {
        bike->wheel[WHEEL_FRONT].force.z = normal_rhs;
    }
    friction_force = g_surface_props[bike->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_SLIDE] *
        bike->wheel[WHEEL_FRONT].slide_friction * bike->wheel[WHEEL_FRONT].force.z;
    // The velocity of the wheel, then its direction.
    RR_vec3Cross(&body->ang_vel, &bike->wheel[WHEEL_FRONT].arm, &spin_vel);
    RR_vec3Add(&spin_vel, &body->vel_next, &slip);
    RR_vec3Normalize(&slip);
    friction_force = -friction_force;
    bike->wheel[WHEEL_FRONT].force.x += friction_force * RR_vec3Dot(&slip, &bike->forward_axis);
    bike->wheel[WHEEL_FRONT].force.y += friction_force * RR_vec3Dot(&slip, &bike->side_axis);
    bike->wheel[WHEEL_FRONT].torque = bike->wheel[WHEEL_FRONT].force.x * bike->wheel[WHEEL_FRONT].radius;
}

// Contact forces with only the rear wheel on the ground, sliding: RR_bikeForcesStoppieSlide for the other wheel.
// One equation gives its normal force: the wheel must not move into the ground, the turning of the body included.
// Friction in proportion to it works against the direction in which the wheel moves; how fast the wheel turns doesn't
// matter.
void RR_bikeForcesWheelieSlide(Bike *bike) {
    Body *body = &bike->body;
    Vec3f arm_x_normal, torque_x_arm, spin_vel, slip, mass_per_inertia, spring_torque, spring_torque_x_arm;
    f32 spring_force, arm_normal, arm_sq, mass_per_torque_inertia, torque_inertia, normal_by_normal, normal_rhs,
        body_force_normal, torque_normal, spring_normal, friction_force;

    RR_vec3Cross(&body->torque, &bike->wheel[WHEEL_REAR].arm_next, &torque_x_arm);
    RR_vec3Cross(&bike->wheel[WHEEL_REAR].arm_next, &bike->normal_axis, &arm_x_normal);
    if (GROUND_DEPTH_AIR < bike->depth[BIKE_POINT_REAR_WHEEL]) {
        spring_force = bike->gravity_scale *
            RR_groundSpringForce(bike->depth[BIKE_POINT_REAR_WHEEL], &bike->wheel[WHEEL_REAR].normal_axis,
                                 body->params.mass);
    } else {
        spring_force = 0.0f;
    }
    RR_vec3Scale(&arm_x_normal, &spring_torque, spring_force);
    RR_vec3Cross(&spring_torque, &bike->wheel[WHEEL_REAR].arm_next, &spring_torque_x_arm);
    arm_normal = RR_vec3Dot(&bike->wheel[WHEEL_REAR].arm_next, &bike->normal_axis);
    arm_sq = RR_vec3Dot(&bike->wheel[WHEEL_REAR].arm_next, &bike->wheel[WHEEL_REAR].arm_next);
    mass_per_inertia.z = body->params.mass / RR_bodyInertiaAbout(body, &arm_x_normal, 1);
    torque_inertia = RR_bodyInertiaAbout(body, &body->torque, 1);
    normal_by_normal = mass_per_inertia.z * (arm_sq - arm_normal * arm_normal) + 1.0f;
    body_force_normal = RR_vec3Dot(&body->force, &bike->normal_axis);
    torque_normal = RR_vec3Dot(&torque_x_arm, &bike->normal_axis);
    spring_normal = RR_vec3Dot(&spring_torque_x_arm, &bike->normal_axis);
    mass_per_torque_inertia = body->params.mass / torque_inertia;
    normal_rhs = -body_force_normal - mass_per_torque_inertia * torque_normal + spring_force +
        mass_per_torque_inertia * spring_normal;
    if (normal_by_normal != 0.0f) {
        bike->wheel[WHEEL_REAR].force.z = normal_rhs / normal_by_normal;
    } else {
        bike->wheel[WHEEL_REAR].force.z = normal_rhs;
    }
    friction_force = g_surface_props[bike->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_SLIDE] *
        bike->wheel[WHEEL_REAR].slide_friction * bike->wheel[WHEEL_REAR].force.z;
    // The velocity of the wheel, then its direction.
    RR_vec3Cross(&body->ang_vel, &bike->wheel[WHEEL_REAR].arm, &spin_vel);
    RR_vec3Add(&spin_vel, &body->vel_next, &slip);
    RR_vec3Normalize(&slip);
    friction_force = -friction_force;
    bike->wheel[WHEEL_REAR].force.x += friction_force * RR_vec3Dot(&slip, &bike->forward_axis);
    bike->wheel[WHEEL_REAR].force.y += friction_force * RR_vec3Dot(&slip, &bike->side_axis);
    // ORIGINAL BUG: the front wheel's radius for the rear wheel's torque. No effect: RR_bikeWheelSpinUpdate sets the
    // torque anew before it reads it. Meant was the rear wheel's radius.
    bike->wheel[WHEEL_REAR].torque = bike->wheel[WHEEL_REAR].force.x * bike->wheel[WHEEL_FRONT].radius;
}

// Contact forces of a bike that stands still (BIKE_STATE_STOPPED): does it start to move, or does it stay?
// Two equations (normal and pitch) give the load on each wheel, and from that the most its tire holds. The engine's
// and the brake's force are limited to it. If the engine's is the stronger one, both wheels roll, and the bike and its
// wheels get a speed of 1 at once, with the difference as force along the bike. Otherwise it stays, and all forces and
// torques are dropped.
void RR_bikeForcesStopped(Bike *bike) {
    Body *body = &bike->body;
    Vec3f front_arm_x_normal, rear_arm_x_normal, pitch_push;
    f32 normal_rhs, pitch_by_front_normal, pitch_by_rear_normal, pitch_rhs, det, inv_det, brake_force, drive_force,
        brake_torque, rear_limit, forward_force;

    RR_vec3Scale(&bike->side_axis, &pitch_push, 100.0f);
    RR_vec3Add(&body->torque, &pitch_push, &body->torque);
    RR_vec3Cross(&bike->wheel[WHEEL_FRONT].arm_next, &bike->normal_axis, &front_arm_x_normal);
    RR_vec3Cross(&bike->wheel[WHEEL_REAR].arm_next, &bike->normal_axis, &rear_arm_x_normal);
    normal_rhs = -RR_vec3Dot(&body->force, &bike->normal_axis);
    pitch_by_front_normal = RR_vec3Dot(&front_arm_x_normal, &bike->side_axis);
    pitch_by_rear_normal = RR_vec3Dot(&rear_arm_x_normal, &bike->side_axis);
    pitch_rhs = -RR_vec3Dot(&body->torque, &bike->side_axis);
    det = pitch_by_rear_normal - pitch_by_front_normal;
    if (det != 0.0f) {
        inv_det = 1.0f / det;
        bike->wheel[WHEEL_FRONT].force.z = (pitch_by_rear_normal * normal_rhs - pitch_rhs) * inv_det;
        bike->wheel[WHEEL_REAR].force.z = (pitch_rhs - pitch_by_front_normal * normal_rhs) * inv_det;
    }
    brake_torque = RR_bikeBrakeTorque(bike);
    brake_force = brake_torque / bike->wheel[WHEEL_FRONT].radius;
    if (g_surface_props[bike->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_GRIP] *
        bike->wheel[WHEEL_FRONT].grip_friction * bike->wheel[WHEEL_FRONT].force.z < brake_force ||
        bike->wheel[WHEEL_FRONT].jammed) {
        // ORIGINAL BUG (likely): the ground's sliding friction with the tire's gripping one. A held front wheel that
        // slides brakes up to half too hard. Probably meant was slide_friction, which goes with FRICTION_SLIDE
        // everywhere else.
        brake_force = g_surface_props[bike->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_SLIDE] *
            bike->wheel[WHEEL_FRONT].grip_friction * bike->wheel[WHEEL_FRONT].force.z;
        // ORIGINAL BUG: thrown away, here and for the rear wheel below: both ways out of this function set new_state
        // again. A bike that stands never goes straight into a burnout from here. Probably the last part was meant to
        // leave a sliding wheel alone.
        bike->wheel[WHEEL_FRONT].new_state = WHEEL_STATE_SLIDING;
    }
    drive_force = RR_bikeDriveForce(bike);
    rear_limit = g_surface_props[bike->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_GRIP] *
        bike->wheel[WHEEL_REAR].grip_friction * bike->wheel[WHEEL_REAR].force.z;
    if (rear_limit < drive_force) {
        drive_force = rear_limit;
        bike->wheel[WHEEL_REAR].new_state = WHEEL_STATE_SLIDING;
    }
    if (drive_force <= brake_force) {
        bike->wheel[WHEEL_FRONT].new_state = WHEEL_STATE_STOPPED;
        bike->wheel[WHEEL_REAR].new_state = WHEEL_STATE_STOPPED;
        RR_vec3Zero(&body->force);
        RR_vec3Zero(&body->torque);
        RR_vec3Zero(&bike->wheel[WHEEL_FRONT].force);
        RR_vec3Zero(&bike->wheel[WHEEL_REAR].force);
    } else {
        RR_vec3Zero(&bike->wheel[WHEEL_FRONT].force);
        RR_vec3Zero(&bike->wheel[WHEEL_REAR].force);
        forward_force = RR_vec3Dot(&body->force, &bike->forward_axis) + drive_force - brake_force;
        body->force.x = forward_force * bike->forward_axis.x;
        body->force.y = forward_force * bike->forward_axis.y;
        body->force.z = forward_force * bike->forward_axis.z;
        bike->wheel[WHEEL_FRONT].new_state = WHEEL_STATE_ROLLING;
        bike->wheel[WHEEL_REAR].new_state = WHEEL_STATE_ROLLING;
        RR_vec3Scale(&bike->forward_axis, &body->vel, 1.0f);
        RR_vec3Copy(&body->vel, &body->vel_next);
        RR_vec3Copy(&body->vel, &bike->wheel[WHEEL_FRONT].vel);
        RR_vec3Copy(&body->vel, &bike->wheel[WHEEL_FRONT].vel_next);
        RR_vec3Copy(&body->vel, &bike->wheel[WHEEL_REAR].vel);
        RR_vec3Copy(&body->vel, &bike->wheel[WHEEL_REAR].vel_next);
        body->speed = 1.0f;
        body->speed_next = 1.0f;
        bike->wheel[WHEEL_FRONT].speed_next = 1.0f;
        bike->wheel[WHEEL_REAR].speed_next = 1.0f;
        bike->body.flags &= ~BODY_FLAG_AT_REST;
        bike->wheel[WHEEL_FRONT].omega = 1.0f / (bike->wheel[WHEEL_FRONT].radius * bike->speed_scale);
        bike->wheel[WHEEL_REAR].omega = 1.0f / (bike->wheel[WHEEL_REAR].radius * bike->speed_scale);
    }
}

// Contact forces for a burnout: both wheels on the ground, the front one held by the brake and the rear one spinning.
// A sideways force that grows with the lean is added first. The rear wheel's friction works against its slip, in
// proportion to its load. Four equations (normal, pitch, forward and side) give both normal forces and the forward and
// sideways forces that hold the front wheel in place while the bike turns about it; see the ORIGINAL BUGs below. Then
// the friction of both wheels is added. If the brake is off (brake_timer 0), the front wheel gets no forward force and
// rolls again.
void RR_bikeForcesBurnout(Bike *bike) {
    Body *body = &bike->body;
    Vec3f torque_x_front_arm, front_arm_x_normal, front_arm_x_forward, rear_arm_x_normal, rear_friction_torque,
        friction_torque_x_front_arm, rear_slip, front_slip, front_friction, rear_friction, lean_force,
        front_spring_torque, rear_spring_torque;
    f32 front_spring, rear_spring, lean_pull;

    // A sideways force that grows with the lean.
    lean_pull = body->params.mass * g_physics.gravity;
    lean_pull *= __sinf(body->euler.x);
    RR_vec3Scale(&bike->side_axis, &lean_force, lean_pull);
    RR_vec3Add(&body->force, &lean_force, &body->force);
    RR_vec3Cross(&bike->wheel[WHEEL_FRONT].arm_next, &bike->normal_axis, &front_arm_x_normal);
    RR_vec3Cross(&bike->wheel[WHEEL_FRONT].arm_next, &bike->forward_axis, &front_arm_x_forward);
    RR_vec3Cross(&bike->wheel[WHEEL_REAR].arm_next, &bike->normal_axis, &rear_arm_x_normal);
    if (GROUND_DEPTH_AIR < bike->depth[BIKE_POINT_FRONT_WHEEL]) {
        front_spring = bike->gravity_scale *
            RR_groundSpringForce(bike->depth[BIKE_POINT_FRONT_WHEEL], &bike->wheel[WHEEL_FRONT].normal_axis,
                                 bike->body.params.mass);
    } else {
        front_spring = 0.0f;
    }
    if (GROUND_DEPTH_AIR < bike->depth[BIKE_POINT_REAR_WHEEL]) {
        rear_spring = bike->gravity_scale *
            RR_groundSpringForce(bike->depth[BIKE_POINT_REAR_WHEEL], &bike->wheel[WHEEL_REAR].normal_axis,
                                 body->params.mass);
    } else {
        rear_spring = 0.0f;
    }
    RR_vec3Scale(&front_arm_x_normal, &front_spring_torque, front_spring);
    RR_vec3Scale(&rear_arm_x_normal, &rear_spring_torque, rear_spring);
    front_slip.x = bike->wheel[WHEEL_FRONT].vel_next.x;
    front_slip.y = bike->wheel[WHEEL_FRONT].vel_next.y;
    front_slip.z = bike->wheel[WHEEL_FRONT].vel_next.z;
    RR_vec3Reject(&front_slip, &bike->normal_axis, &front_slip);
    RR_vec3Normalize(&front_slip);
    RR_vec3Scale(&front_slip, &front_friction,
                 -g_surface_props[bike->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_SLIDE] *
                     bike->wheel[WHEEL_FRONT].slide_friction);
    rear_slip.x = bike->wheel[WHEEL_REAR].vel_next.x -
        bike->wheel[WHEEL_REAR].omega * bike->wheel[WHEEL_REAR].radius * bike->speed_scale * bike->forward_axis.x;
    rear_slip.y = bike->wheel[WHEEL_REAR].vel_next.y -
        bike->wheel[WHEEL_REAR].omega * bike->wheel[WHEEL_REAR].radius * bike->speed_scale * bike->forward_axis.y;
    rear_slip.z = bike->wheel[WHEEL_REAR].vel_next.z -
        bike->wheel[WHEEL_REAR].omega * bike->wheel[WHEEL_REAR].radius * bike->speed_scale * bike->forward_axis.z;
    RR_vec3Reject(&rear_slip, &bike->normal_axis, &rear_slip);
    RR_vec3Normalize(&rear_slip);
    RR_vec3Scale(&rear_slip, &rear_friction,
                 -g_surface_props[bike->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_SLIDE] *
                     bike->wheel[WHEEL_REAR].slide_friction);
    RR_vec3Cross(&bike->wheel[WHEEL_REAR].arm_next, &rear_friction, &rear_friction_torque);
    {
        f32 pitch_by_front_normal, pitch_by_rear_normal, forward_by_rear_normal, side_by_front_side,
            pitch_by_front_forward, normal_rhs, forward_rhs;
        f32 yaw_rate, mass_per_inertia, front_arm_side, front_arm_forward, side_by_rear_normal, side_by_front_forward,
            pitch_rhs, side_rhs, det, inv_det;

        normal_rhs = -RR_vec3Dot(&body->force, &bike->normal_axis) + rear_spring + front_spring;
        pitch_by_front_normal = RR_vec3Dot(&front_arm_x_normal, &bike->side_axis);
        pitch_by_rear_normal = RR_vec3Dot(&rear_arm_x_normal, &bike->side_axis) +
            RR_vec3Dot(&rear_friction_torque, &bike->side_axis);
        pitch_by_front_forward = RR_vec3Dot(&front_arm_x_forward, &bike->side_axis);
        pitch_rhs = -RR_vec3Dot(&body->torque, &bike->side_axis) + RR_vec3Dot(&rear_spring_torque, &bike->side_axis) +
            RR_vec3Dot(&front_spring_torque, &bike->side_axis);
        yaw_rate = RR_vec3Dot(&body->ang_vel, &bike->normal_axis);
        // Squared, for the force that turns the bike about its front wheel.
        yaw_rate *= yaw_rate;
        forward_by_rear_normal = RR_vec3Dot(&rear_friction, &bike->forward_axis);
        // ORIGINAL BUG (likely): the last two terms are torques (of the springs, about forward_axis) in a sum of
        // forces. A leaning bike in a burnout gets a wrong forward force. Probably meant was what they do at the front
        // wheel, as with spring_torque_x_arm in RR_bikeForcesStoppie.
        forward_rhs = -RR_vec3Dot(&body->force, &bike->forward_axis) +
            body->params.mass * 0.5f * bike->params.wheelbase * yaw_rate +
            RR_vec3Dot(&rear_spring_torque, &bike->forward_axis) +
            RR_vec3Dot(&front_spring_torque, &bike->forward_axis);
        RR_vec3Cross(&rear_friction_torque, &bike->wheel[WHEEL_FRONT].arm_next, &friction_torque_x_front_arm);
        mass_per_inertia = body->params.mass * body->params.inv_inertia.z;
        front_arm_side = RR_vec3Dot(&bike->wheel[WHEEL_FRONT].arm_next, &bike->side_axis);
        front_arm_forward = RR_vec3Dot(&bike->wheel[WHEEL_FRONT].arm_next, &bike->forward_axis);
        RR_vec3Cross(&body->torque, &bike->wheel[WHEEL_FRONT].arm_next, &torque_x_front_arm);
        side_by_rear_normal = RR_vec3Dot(&rear_friction, &bike->side_axis) * 1.5f +
            mass_per_inertia * RR_vec3Dot(&friction_torque_x_front_arm, &bike->side_axis);
        side_by_front_side = mass_per_inertia *
            (RR_vec3Dot(&bike->wheel[WHEEL_FRONT].arm_next, &bike->wheel[WHEEL_FRONT].arm_next) -
             front_arm_side * front_arm_side) + 1.0f;
        // ORIGINAL BUG (likely): the sign. Terms of this kind (normal_by_side, forward_by_side) are negative in
        // RR_bikeForcesWheelie and RR_bikeForcesStoppie. The sideways force is wrong when the bike leans; upright,
        // front_arm_side is 0. Probably meant was -mass_per_inertia.
        side_by_front_forward = mass_per_inertia * front_arm_side * front_arm_forward;
        side_rhs = -RR_vec3Dot(&body->force, &bike->side_axis) -
            mass_per_inertia * RR_vec3Dot(&torque_x_front_arm, &bike->side_axis);
        det = pitch_by_front_forward * forward_by_rear_normal + pitch_by_front_normal - pitch_by_rear_normal;
        if (det != 0.0f) {
            inv_det = 1.0f / det;
            bike->wheel[WHEEL_FRONT].force.z =
                (normal_rhs * pitch_by_front_forward * forward_by_rear_normal - pitch_by_front_forward * forward_rhs +
                 pitch_rhs - normal_rhs * pitch_by_rear_normal) * inv_det;
            bike->wheel[WHEEL_REAR].force.z =
                (pitch_by_front_normal * normal_rhs - pitch_rhs + pitch_by_front_forward * forward_rhs) * inv_det;
            // ORIGINAL BUG: the two pitch_by_front_forward * forward_rhs * side_by_rear_normal terms cancel. The front
            // wheel's sideways force is wrong when the bike leans (side_by_front_forward is 0 when it is upright).
            // Meant was forward_rhs * pitch_by_rear_normal * side_by_front_forward for the first one, as solving the
            // four equations gives.
            bike->wheel[WHEEL_FRONT].force.y =
                (pitch_by_front_normal * normal_rhs * forward_by_rear_normal * side_by_front_forward -
                 pitch_by_front_normal * normal_rhs * side_by_rear_normal -
                 pitch_rhs * forward_by_rear_normal * side_by_front_forward +
                 pitch_rhs * side_by_rear_normal +
                 pitch_by_front_forward * forward_rhs * side_by_rear_normal -
                 pitch_by_front_forward * forward_rhs * side_by_rear_normal -
                 forward_rhs * pitch_by_front_normal * side_by_front_forward -
                 side_rhs * pitch_by_rear_normal +
                 side_rhs * pitch_by_front_forward * forward_by_rear_normal +
                 side_rhs * pitch_by_front_normal) / side_by_front_side * inv_det;
            bike->wheel[WHEEL_FRONT].force.x =
                (pitch_rhs * forward_by_rear_normal - forward_rhs * pitch_by_rear_normal +
                 forward_rhs * pitch_by_front_normal -
                 pitch_by_front_normal * normal_rhs * forward_by_rear_normal) * inv_det;
            bike->wheel[WHEEL_FRONT].force.x += bike->wheel[WHEEL_FRONT].force.z *
                RR_vec3Dot(&front_friction, &bike->forward_axis);
            bike->wheel[WHEEL_FRONT].force.y += bike->wheel[WHEEL_FRONT].force.z *
                RR_vec3Dot(&front_friction, &bike->side_axis);
            if (bike->brake_timer == 0.0f) {
                bike->wheel[WHEEL_FRONT].force.x = 0.0f;
                bike->wheel[WHEEL_FRONT].new_state = WHEEL_STATE_ROLLING;
            }
            // ORIGINAL BUG (likely): the sign is lost, a pull (< -MAX_WHEEL_FORCE) becomes the strongest push. The
            // bike could be thrown up instead of held, but forces this large are rare. Probably meant to keep the
            // sign.
            if (MAX_WHEEL_FORCE < fabsf(bike->wheel[WHEEL_FRONT].force.z)) {
                bike->wheel[WHEEL_FRONT].force.z = MAX_WHEEL_FORCE;
            }
            if (MAX_WHEEL_FORCE < fabsf(bike->wheel[WHEEL_REAR].force.z)) {
                bike->wheel[WHEEL_REAR].force.z = MAX_WHEEL_FORCE;
            }
            bike->wheel[WHEEL_REAR].force.x += bike->wheel[WHEEL_REAR].force.z *
                RR_vec3Dot(&rear_friction, &bike->forward_axis);
            bike->wheel[WHEEL_REAR].force.y += bike->wheel[WHEEL_REAR].force.z * 1.5f *
                RR_vec3Dot(&rear_friction, &bike->side_axis);
        } else {
            bike->wheel[WHEEL_REAR].force.z = bike->wheel[WHEEL_FRONT].force.z = normal_rhs * 0.5f;
        }
    }
}

// The force along the ground's normal that moves a mass back to the ground's height: up when it is in the ground
// (depth > 0), down when it is above it. Bikes, riders and props use it.
// In proportion to the depth (limited to -0.6 .. GROUND_DEPTH_MAX) divided by normal->z, which turns the height into
// more on a slope, and to the mass, gravity and the frame rate.
f32 RR_groundSpringForce(f32 depth, Vec3f *normal, f32 mass) {
    f32 stiffness = g_physics.gravity * 0.06667f;

    if (GROUND_DEPTH_MAX < depth) {
        depth = GROUND_DEPTH_MAX;
    }
    if (depth < -0.6f) {
        depth = -0.6f;
    }
    return -(stiffness * mass * g_frame_rate) * (-depth / normal->z);
}

// All forces on a bike for this step, called once per physics step before the controls and RR_bikeUpdate.
// Adds gravity (in the air it changes to the weaker air_gravity within a second) and, on the ground, drag against
// speed and turning. Critically damped springs lift the front to wheelie_angle while wheelie_timer runs, bring it down
// again afterwards, and end a stoppie. Then the function for Bike.state works out the wheels' contact forces, and
// RR_bikeWheelUpdateGrip what the tires hold of them. They go to the body's force and torque; when riding, the roll
// torque is kept as it was, so that the wheels don't tip the bike over. Last, how fast the wheels turn (omega).
void RR_bikeForces(Bike *bike) {
    Body *body = &bike->body;
    Vec3f dir;
    Vec3f roll_torque_vec;
    f32 roll_torque = 0.0f;
    f32 speed, drag, spring, damping, pitch_vel, pitch_torque, diff_pitch;

    RR_vec3Zero(&bike->wheel_force);
    // Gravity. In the air it goes over to air_gravity within a second.
    if (bike->state == BIKE_STATE_AIRBORNE) {
        if (1.0f <= bike->airborne_timer) {
            body->force.z -= bike->body.params.mass * bike->air_gravity_scale * g_physics.air_gravity;
        } else {
            body->force.z -= bike->body.params.mass *
                (bike->airborne_timer * bike->air_gravity_scale * g_physics.air_gravity +
                 (1.0f - bike->airborne_timer) * g_physics.gravity);
        }
    } else {
        body->force.z -= bike->body.params.mass * bike->gravity_scale * g_physics.gravity;
        // Drag against the speed, then against the turning.
        RR_vec3Copy(&bike->body.vel_next, &dir);
        speed = RR_vec3Normalize(&dir);
        drag = (g_physics.drag * speed + g_physics.drag_sq * speed * speed);
        drag *= body->params.drag_scale;
        drag *= bike->drag_factor;
        body->force.x -= drag * dir.x;
        body->force.y -= drag * dir.y;
        body->force.z -= drag * dir.z;
        RR_vec3Copy(&bike->body.ang_vel_next, &dir);
        speed = RR_vec3Normalize(&dir);
        drag = (g_physics.drag * speed + g_physics.drag_sq * speed * speed);
        drag *= body->params.drag_scale;
        body->torque.x -= drag * dir.x;
        body->torque.y -= drag * dir.y;
        body->torque.z -= drag * dir.z;
    }
    // A wheelie: a critically damped spring turns the bike to wheelie_angle while the timer runs, afterwards back to
    // the ground's pitch. After 1.25 seconds it pulls evenly, whatever the angle.
    if (bike->state == BIKE_STATE_WHEELIE || bike->state == BIKE_STATE_RIDING) {
        if (0.0f < bike->wheelie_timer) {
            spring = bike->params.wheelie_spring;
            damping = 2.0f * sqrtf(spring * body->params.inertia.y);
            pitch_vel = RR_vec3Dot(&body->ang_vel_next, &bike->side_axis);
            if (1.25f < bike->wheelie_timer) {
                diff_pitch = 0.185f;
            } else {
                diff_pitch = RR_angleDiff(body->euler_next.y, bike->terrain_pitch * 0.5f - bike->params.wheelie_angle);
            }
            pitch_torque = -spring * diff_pitch - damping * pitch_vel;
            body->torque.x += pitch_torque * bike->side_axis.x;
            body->torque.y += pitch_torque * bike->side_axis.y;
            body->torque.z += pitch_torque * bike->side_axis.z;
            RR_vec3Scale(&body->ang_mom, &body->ang_mom, 0.99f);
            RR_vec3Scale(&body->ang_vel, &body->ang_vel, 0.99f);
            RR_vec3Scale(&body->ang_vel_next, &body->ang_vel_next, 0.99f);
        } else if (bike->state == BIKE_STATE_WHEELIE) {
            spring = bike->params.wheelie_spring * 0.25f;
            damping = 2.0f * sqrtf(spring * body->params.inertia.y);
            pitch_vel = RR_vec3Dot(&body->ang_vel_next, &bike->side_axis);
            pitch_torque = -spring * RR_angleDiff(body->euler_next.y, bike->terrain_pitch) - damping * pitch_vel;
            body->torque.x += pitch_torque * bike->side_axis.x;
            body->torque.y += pitch_torque * bike->side_axis.y;
            body->torque.z += pitch_torque * bike->side_axis.z;
        }
    }
    // A stoppie: a spring turns it back down to stoppie_angle.
    if (bike->state == BIKE_STATE_STOPPIE || bike->state == BIKE_STATE_RIDING) {
        if (body->euler_next.y > bike->params.stoppie_angle) {
            spring = bike->params.stoppie_spring;
            damping = 2.0f * sqrtf(spring * body->params.inertia.y);
            pitch_vel = RR_vec3Dot(&body->ang_vel_next, &bike->side_axis);
            pitch_torque = -spring * RR_angleDiff(body->euler_next.y, bike->params.stoppie_angle) - damping * pitch_vel;
            body->torque.x += pitch_torque * bike->side_axis.x;
            body->torque.y += pitch_torque * bike->side_axis.y;
            body->torque.z += pitch_torque * bike->side_axis.z;
        }
    }
    switch (bike->state) {
        case BIKE_STATE_RIDING:
            RR_bikeForcesRiding(bike);
            break;
        case BIKE_STATE_WHEELIE:
            RR_bikeForcesWheelie(bike);
            break;
        case BIKE_STATE_STOPPIE:
            RR_bikeForcesStoppie(bike);
            break;
        case BIKE_STATE_DOWN_BODY:
        case BIKE_STATE_DOWN_FRONT:
        case BIKE_STATE_DOWN_REAR:
            RR_bikeForcesDown(bike);
            break;
        case BIKE_STATE_SLIDING:
            RR_bikeForcesSliding(bike);
            break;
        case BIKE_STATE_AIRBORNE:
            RR_bikeForcesAir(bike);
            break;
        case BIKE_STATE_REAR_SLIDE:
            RR_bikeForcesRearSlide(bike);
            break;
        case BIKE_STATE_FRONT_SLIDE:
            RR_bikeForcesFrontSlide(bike);
            break;
        case BIKE_STATE_STOPPIE_SLIDE:
            RR_bikeForcesStoppieSlide(bike);
            break;
        case BIKE_STATE_WHEELIE_SLIDE:
            RR_bikeForcesWheelieSlide(bike);
            break;
        case BIKE_STATE_BURNOUT:
            RR_bikeForcesBurnout(bike);
            break;
        case BIKE_STATE_STOPPED:
            RR_bikeForcesStopped(bike);
            break;
    }
    // The wheels' forces and torques go to the body. When riding, the roll torque is kept as it was.
    RR_bikeWheelUpdateGrip(bike, &bike->wheel[WHEEL_FRONT]);
    RR_bikeWheelUpdateGrip(bike, &bike->wheel[WHEEL_REAR]);
    if (0.0f < bike->wheelie_timer && bike->wheel[WHEEL_FRONT].force.z < 0.0f) {
        RR_vec3Zero(&bike->wheel[WHEEL_FRONT].force);
    }
    RR_bikeWheelAddForce(bike, &bike->wheel[WHEEL_FRONT]);
    RR_bikeWheelAddForce(bike, &bike->wheel[WHEEL_REAR]);
    if (bike->state == BIKE_STATE_RIDING) {
        roll_torque = RR_vec3Dot(&body->torque, &bike->forward_axis);
    }
    RR_bikeWheelAddTorque(bike, &bike->wheel[WHEEL_FRONT]);
    RR_bikeWheelAddTorque(bike, &bike->wheel[WHEEL_REAR]);
    if (bike->state == BIKE_STATE_RIDING) {
        RR_vec3Reject(&body->torque, &bike->forward_axis, &body->torque);
        RR_vec3Scale(&bike->forward_axis, &roll_torque_vec, roll_torque);
        RR_vec3Add(&body->torque, &roll_torque_vec, &body->torque);
    }
    RR_bikeWheelSpinUpdate(bike, &bike->wheel[WHEEL_FRONT]);
    RR_bikeWheelSpinUpdate(bike, &bike->wheel[WHEEL_REAR]);
}
