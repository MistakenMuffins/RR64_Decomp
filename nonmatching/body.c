// Attempts for the parked functions of src/body.c (Body struct there).
//
// All three are long float sequences where the ROM keeps loads in source order and holds more
// values in registers at once (one more callee-saved float, frame 8 bytes bigger); egcs's
// scheduler regroups the loads. Reading everything into locals first got closest, and the
// RR_bodyIntegrateLinear "at rest" branch shows the ROM moving struct-field loads above
// stores to other fields (the known alias difference). Logic below is believed right.

#define BODY_MAX_SPEED 350.0f

// 53 of 137 differ (frame 0x40 vs 0x48).
s32 RR_bodyPredictLinear(Body *b) {
    f32 dt, dt_sq;
    f32 vx, vy, vz;
    f32 ax, ay, az;
    f32 dx, dy, dz;
    f32 hx, hy, hz;
    f32 px, py, pz;
    s32 ok;

    ok = 1;
    dt = g_frame_dt;
    vx = b->vel.x;
    dx = vx * dt;
    ax = b->accel.x;
    hx = ax * 0.5f;
    ay = b->accel.y;
    hy = ay * 0.5f;
    vy = b->vel.y;
    dy = vy * dt;
    az = b->accel.z;
    hz = az * 0.5f;
    vz = b->vel.z;
    dz = vz * dt;
    ax *= dt;
    ay *= dt;
    az *= dt;
    dt_sq = g_frame_dt_sq;
    hx *= dt_sq;
    hy *= dt_sq;
    hz *= dt_sq;
    px = b->pos.x + dx;
    vx += ax;
    vy += ay;
    vz += az;
    pz = b->pos.z + dz;
    py = b->pos.y + dy;
    px += hx;
    py += hy;
    pz += hz;
    b->vel_next.x = vx;
    b->vel_next.y = vy;
    b->vel_next.z = vz;
    b->pos_next.x = px;
    b->pos_next.y = py;
    b->pos_next.z = pz;
    b->speed_next = RR_vec3Length(&b->vel_next);
    if (b->speed_next > BODY_MAX_SPEED) {
        RR_vec3Scale(&b->vel_next, &b->vel_next, BODY_MAX_SPEED / b->speed_next);
        ok = 0;
        b->speed_next = BODY_MAX_SPEED;
    }
    if (b->pos_next.x > 8700.0f) {
        b->pos_next.x = 8700.0f;
        ok = 0;
    }
    if (b->pos_next.y > 8700.0f) {
        b->pos_next.y = 8700.0f;
        ok = 0;
    }
    if (b->pos_next.z > 4350.0f) {
        b->pos_next.z = 4350.0f;
        ok = 0;
    }
    if (b->pos_next.x < -8700.0f) {
        b->pos_next.x = -8700.0f;
        ok = 0;
    }
    if (b->pos_next.y < -8700.0f) {
        b->pos_next.y = -8700.0f;
        ok = 0;
    }
    if (b->pos_next.z < -4350.0f) {
        b->pos_next.z = -4350.0f;
        ok = 0;
    }
    return ok;
}


// 127 of 209 differ.
s32 RR_bodyIntegrateLinear(Body *b) {
    Vec3f accel;
    f32 inv_mass;
    f32 dt, dt_sq;
    f32 dx, dy, dz;
    f32 hx, hy, hz;
    f32 vx, vy, vz;
    s32 ok;

    inv_mass = 1.0f / b->mass;
    RR_vec3Scale(&b->impulse, &b->impulse, inv_mass * g_frame_rate);
    RR_vec3Scale(&b->force, &accel, inv_mass);
    ok = 1;
    if (b->flags & 1) {
        hx = b->impulse.x * 0.5f;
        hy = b->impulse.y * 0.5f;
        hz = b->impulse.z * 0.5f;
        dt_sq = g_frame_dt_sq;
        hx *= dt_sq;
        hy *= dt_sq;
        hz *= dt_sq;
        b->pos.x += hx;
        b->pos.y += hy;
        b->pos.z += hz;
        RR_vec3Scale(&b->impulse, &b->vel, g_frame_dt);
    } else {
        dt = g_frame_dt;
        dx = b->vel.x * dt;
        hx = accel.x * 0.5f;
        hy = accel.y * 0.5f;
        hz = accel.z * 0.5f;
        dy = b->vel.y * dt;
        dz = b->vel.z * dt;
        hx = (hx + b->impulse.x) * g_frame_dt_sq;
        hy = (hy + b->impulse.y) * g_frame_dt_sq;
        hz = (hz + b->impulse.z) * g_frame_dt_sq;
        vx = (accel.x + b->impulse.x) * dt;
        vy = (accel.y + b->impulse.y) * dt;
        vz = (accel.z + b->impulse.z) * dt;
        b->vel.x += vx;
        b->vel.y += vy;
        b->vel.z += vz;
        b->pos.x += dx + hx;
        b->pos.y += dy + hy;
        b->pos.z += dz + hz;
    }
    b->speed = RR_vec3Length(&b->vel);
    if (b->speed > 0.375f) {
        b->flags &= ~1;
    }
    if (b->speed > BODY_MAX_SPEED) {
        RR_vec3Scale(&b->vel, &b->vel, BODY_MAX_SPEED / b->speed);
        ok = 0;
        b->speed = BODY_MAX_SPEED;
    }
    if (b->pos.x > 8700.0f) {
        b->pos.x = 8700.0f;
        ok = 0;
    }
    if (b->pos.y > 8700.0f) {
        b->pos.y = 8700.0f;
        ok = 0;
    }
    if (b->pos.z > 4350.0f) {
        b->pos.z = 4350.0f;
        ok = 0;
    }
    if (b->pos.x < -8700.0f) {
        b->pos.x = -8700.0f;
        ok = 0;
    }
    if (b->pos.y < -8700.0f) {
        b->pos.y = -8700.0f;
        ok = 0;
    }
    if (b->pos.z < -4350.0f) {
        b->pos.z = -4350.0f;
        ok = 0;
    }
    RR_vec3Copy(&accel, &b->accel);
    return ok;
}


// 71 of 156 differ with the products split out like this (78 with one expression per axis).
void RR_bodyPredictAngular(Body *b) {
    Vec4f spin;
    Vec4f dq;
    Vec3f local;
    Vec3f w;
    Vec3f dmom;
    f32 wx, wy, wz;
    f32 x1, x2, x3, y1, y2, y3, z1, z2, z3;
    f32 h;

    RR_vec3Scale(&b->torque, &dmom, g_frame_dt);
    local.x = RR_vec3Dot(&b->ang_mom, &b->axis_x);
    local.y = RR_vec3Dot(&b->ang_mom, &b->axis_y);
    local.z = RR_vec3Dot(&b->ang_mom, &b->axis_z);
    local.x += RR_vec3Dot(&dmom, &b->axis_x);
    local.y += RR_vec3Dot(&dmom, &b->axis_y);
    local.z += RR_vec3Dot(&dmom, &b->axis_z);
    w.x = local.x * b->inv_inertia.x;
    w.y = local.y * b->inv_inertia.y;
    h = g_frame_dt * 0.5f;
    w.z = local.z * b->inv_inertia.z;
    x1 = w.x * b->axis_x.x;
    y1 = w.y * b->axis_y.x;
    x2 = w.x * b->axis_x.y;
    y2 = w.y * b->axis_y.y;
    x3 = w.x * b->axis_x.z;
    y3 = w.y * b->axis_y.z;
    h *= 0.5f;
    z1 = w.z * b->axis_z.x;
    z2 = w.z * b->axis_z.y;
    z3 = w.z * b->axis_z.z;
    wx = x1 + y1 + z1;
    wy = x2 + y2 + z2;
    wz = x3 + y3 + z3;
    spin.w = 0.0f;
    b->ang_vel_next.x = wx;
    b->ang_vel_next.y = wy;
    b->ang_vel_next.z = wz;
    spin.x = h * (b->ang_vel.x + wx);
    spin.y = h * (b->ang_vel.y + wy);
    spin.z = h * (b->ang_vel.z + wz);
    RR_quatMul(&spin, &b->quat, &dq);
    RR_quatAdd(&dq, &b->quat, &b->quat_next);
    RR_quatNormalize(&b->quat_next, &b->quat_next);
    RR_quatToAxes(&b->quat_next, &b->axis_x_next, &b->axis_y_next, &b->axis_z_next);
    RR_axesToEuler(&b->axis_x_next, &b->axis_y_next, &b->axis_z_next, &b->euler_next);
}

