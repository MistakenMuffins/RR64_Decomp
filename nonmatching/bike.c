// Attempts for the parked functions of src/bike.c (Bike, Rider structs there).
//
// func_80036B78, func_80035AF0 and func_80036218 are long float/vector sequences (0x728-0x878
// bytes) with the ROM spilling %hi values to the stack; not attempted yet.

// 2 of 90 differ: the ROM puts the %hi of the FLT_MAX constant in $v0, egcs picks $v1.
// Statement order, chains and a local didn't move it (reorder.py: no gain).
void RR_bikeReset(Bike *k) {
    k->unk20 = 3;
    k->unk24 = 3;
    RR_bikeBodyReset(&k->body, k->kind);
    k->unk21C.x = 0.0f;
    k->unk21C.y = 0.0f;
    k->unk21C.z = 1.0f;
    k->unk228 = 0.0f;
    k->unk22C = 0.0f;
    RR_objInit(&k->wheel[0]);
    RR_objInit(&k->wheel[1]);
    k->unk308 = 0;
    k->unk310 = k->unk30C;
    k->unk314 = 0.0f;
    k->unk318 = 3.4028235e38f;
    k->unk31C = 0.0f;
    k->unk320 = 3.4028235e38f;
    RR_vec3Zero(&k->unk53C);
    k->unk548 = 30.0f;
    k->unk54C = 1.0f;
    k->unk550 = 0.0f;
    k->unk554 = 0.0f;
    k->unk558 = 0.0f;
    k->unk55C = 0.0f;
    k->unk568 = &D_800A55D0[k->kind];
    k->unk56C = 0.2f;
    k->unk570 = 0;
    k->unk572 = 1;
    k->unk574 = 0;
    k->unk576 = 0;
    k->unk57A = 0;
    k->unk578 = 0;
    k->unk57C = 0;
    k->unk57E = 0;
    k->rider = NULL;
    k->unk598 = 2;
    k->unk59C = k;
    k->unk5A0 = 0;
    k->unk5A4 = 2;
    k->unk5A8 = k;
    k->unk5AC = 0;
    k->unk5B4 = 0;
    k->unk5B6 = 0;
    k->unk5B8 = -1;
    k->unk5C4 = 0;
    k->unk5C8 = 0;
    k->unk5CC = 0;
    k->unk5D0 = 0;
    k->unk580 = 0;
    RR_vec3Zero(&k->unk5DC);
    func_80065240(k->unk538);
    k->unk538 = NULL;
}

// 2 of 173 differ: the ROM loads 0.5f into $f6, egcs reuses $f2 (19.0f's register).
void RR_bikeRiderGetOff(Rider *r, Bike *k) {
    Vec3f off;
    Vec3f t;
    f32 h;
    f32 a;
    s32 n;

    func_800373F0(r, k);
    k->rider->unk4F8 -= 19.0f;
    h = r->unk48 * 0.5f;
    a = r->unk40;
    off.x = h * r->body.axis_z.x + a * r->body.axis_x.x;
    off.y = h * r->body.axis_z.y + a * r->body.axis_x.y;
    off.z = h * r->body.axis_z.z + a * r->body.axis_x.z;
    RR_vec3Cross(&r->body.ang_vel, &off, &t);
    RR_vec3Add(&k->body.vel, &t, &k->body.vel);
    k->body.vel.x += k->body.impulse.x / k->body.mass;
    k->body.vel.y += k->body.impulse.y / k->body.mass;
    k->body.vel.z += k->body.impulse.z / k->body.mass;
    RR_vec3Copy(&k->body.vel, &k->body.vel_next);
    RR_vec3Copy(&r->body.ang_vel, &k->body.ang_vel);
    RR_vec3Copy(&k->body.ang_vel, &k->body.ang_vel_next);
    k->body.ang_mom.x = k->body.inertia.x * k->body.ang_vel.x;
    k->body.ang_mom.y = k->body.inertia.y * k->body.ang_vel.y;
    k->body.ang_mom.z = k->body.inertia.z * k->body.ang_vel.z;
    RR_vec3Add(&k->body.ang_impulse, &k->body.ang_mom, &k->body.ang_mom);
    k->body.ang_vel.x = k->body.ang_vel.x * k->body.inv_inertia.x;
    k->body.ang_vel.y = k->body.ang_vel.y * k->body.inv_inertia.y;
    k->body.ang_vel.z = k->body.ang_vel.z * k->body.inv_inertia.z;
    RR_vec4Copy(&r->body.quat, &k->body.quat);
    RR_vec4Copy(&r->body.quat_next, &k->body.quat_next);
    r->unk7F6 = 1;
    r->unk7F8 = 0;
    k->unk57C = 0;
    RR_bodyClearForces(&k->body);
    RR_bodyClearImpulses(&k->body);
    k->unk570 = 0;
    k->unk572 = 0;
    k->unk576 = 0;
    k->unk558 = 0.0f;
    k->unk55C = 0.0f;
    k->unk20 = 3;
    k->unk24 = 3;
    k->body.flags = 2;
    k->unk310 = 0.0f;
    if (k->racer->unk8 >= 0) {
        n = RR_randI(350) / 100;
        if (n == 0) {
            D_800A4FA0[k->racer->unk8] = 8;
        } else if (n == 1) {
            D_800A4FA0[k->racer->unk8] = 6;
        } else {
            D_800A4FA0[k->racer->unk8] = 7;
        }
    }
}

// Logic believed right, but the ROM keeps more addresses in saved registers ($s7 = &b->pos,
// $fp = &q, &d in $s3 for the whole block; frame 0xB8 vs 0xB0).
void RR_bikeWheelContacts(Bike *k) {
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
    f32 t;

    b = &k->body;
    RR_vec3Copy(&k->body.pos, &p);
    p.x += b->axis_z.x * -0.6f;
    p.y += b->axis_z.y * -0.6f;
    p.z += b->axis_z.z * -0.6f;
    k->wheel[0].x = p.x * 4.0f;
    k->wheel[0].y = p.y * 4.0f;
    k->wheel[0].z = (p.z + b->unk8) * 4.0f;
    if (RR_objUpdateGround(&k->wheel[0])) {
        h0 = k->wheel[0].z * 0.25f - (p.z - 0.3f);
        k->unk308 = 0;
    } else {
        h0 = 0.0f - (p.z - 0.3f);
        k->unk308 = 1;
    }
    RR_vec3Copy(&b->pos, &q);
    q.x += b->axis_z.x * 0.6f;
    q.y += b->axis_z.y * 0.6f;
    q.z += b->axis_z.z * 0.6f;
    k->wheel[1].x = q.x * 4.0f;
    k->wheel[1].y = q.y * 4.0f;
    k->wheel[1].z = (q.z + b->unk8) * 4.0f;
    if (RR_objUpdateGround(&k->wheel[1])) {
        if (k->unk308) {
            h0 = 0.0f;
        }
        h1 = k->wheel[1].z * 0.25f - (q.z - 0.3f);
        k->unk308 = 0;
    } else if (k->unk308) {
        h1 = 0.0f - (q.z - 0.3f);
    } else {
        h1 = 0.0f;
    }
    hit = 0.0f;
    if (h0 > 0.15f) {
        RR_vec3Sub(&p, &b->pos, &d);
        RR_vec3Copy(&k->wheel[0].normal, &n);
        t = RR_bodyContactImpulse(b, &n, &d, 0.85f, 0);
        hit = (hit < t) ? t : hit;
        RR_vec3Scale(&n, &s, t);
        RR_vec3AddMaxLength(&b->impulse, &s, &b->impulse);
        RR_vec3Cross(&d, &s, &c);
        RR_vec3Scale(&c, &c, 0.25f);
        RR_vec3AddMaxLength(&b->ang_impulse, &c, &b->ang_impulse);
        if (func_800784B4(k->unk8)) {
            func_800786A8(&p, &b->vel, &n, k->wheel[0].surface, k->model->unk26);
        }
    }
    if (h1 > 0.15f) {
        RR_vec3Sub(&q, &b->pos, &d);
        RR_vec3Copy(&k->wheel[1].normal, &n);
        t = RR_bodyContactImpulse(b, &n, &d, 0.85f, 0);
        hit = (hit < t) ? t : hit;
        RR_vec3Scale(&n, &s, t);
        RR_vec3AddMaxLength(&b->impulse, &s, &b->impulse);
        RR_vec3Cross(&d, &s, &c);
        RR_vec3Scale(&c, &c, 0.25f);
        RR_vec3AddMaxLength(&b->ang_impulse, &c, &b->ang_impulse);
        if (func_800784B4(k->unk8)) {
            func_800786A8(&q, &b->vel, &n, k->wheel[1].surface, k->model->unk26);
        }
        k->unk580 = 1;
        func_80035354(b);
    }
    if (hit > 20.0f) {
        func_800565BC(k, hit);
    }
    if (h0 > 10.0f && h1 < 8.0f) {
        h0 = 0.0f;
    } else if (h1 > 10.0f && h0 < 8.0f) {
        h1 = 0.0f;
    }
    t = h1;
    if (h1 < h0) {
        t = h0;
    }
    if (t < -0.3f) {
        t = 0.0f;
        k->unk24 = 3;
    } else if (k->unk20 == 3 && t > 0.0f) {
        k->unk24 = 2;
    }
    if (t < 0.15f) {
        t *= 0.5f;
    } else {
        t -= 0.15f;
    }
    b->pos.z += t;
}
