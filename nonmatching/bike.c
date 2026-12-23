// Attempts for the parked functions of src/bike.c (Bike, Rider structs there).
//
// func_80036B78, func_80035AF0 and func_80036218 are long float/vector sequences (0x728-0x878
// bytes) with the ROM spilling %hi values to the stack; not attempted yet.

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
