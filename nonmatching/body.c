// Attempts for the parked functions of src/body.c (Body struct there).
//
// All three are long float sequences where the ROM keeps loads in source order and holds more
// values in registers at once (one more callee-saved float, frame 8 bytes bigger); egcs's
// scheduler regroups the loads. Reading everything into locals first got closest, and the
// RR_bodyIntegrateLinear "at rest" branch shows the ROM moving struct-field loads above
// stores to other fields (the known alias difference). Logic below is believed right.

#define BODY_MAX_SPEED 350.0f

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
