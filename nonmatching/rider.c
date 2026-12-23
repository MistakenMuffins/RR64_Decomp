// Attempts for the parked functions of src/rider.c (Rider and RiderPoint in include/bike.h).
// The logic below is believed right; only register choice / scheduling differs.

// 2 of 76 differ: the ROM compares speed < lo with the constant's register and keeps the copy
// of speed for the later test the other way round.
f32 func_80037B24(Rider *r) {
    f32 s;
    f32 speed;
    f32 lo;
    f32 rpm;
    f32 v;
    f32 base;

    s = 1.0f;
    if (r->unk81C != 0) {
        return 0.0f;
    }
    lo = 1000.0f;
    speed = r->unk490;
    rpm = lo;
    if (!(speed < lo)) {
        rpm = speed;
    }
    if (rpm <= r->unk10) {
        base = r->unk18 + (rpm - lo) * (r->unk14 - r->unk18) / (r->unk10 - lo);
    } else {
        base = r->unk14 + (rpm - r->unk10) * (r->unk1C - r->unk14) / (r->unkC - r->unk10);
    }
    v = r->unk494;
    if (speed <= v) {
        s = 1.0f;
        if (!(r->unkC < v)) {
            s = v / r->unkC;
        }
    } else if (v < r->unk490) {
        s = r->unk490 * -0.28f / r->unkC;
    }
    if (0.0f < r->unk4C8) {
        s *= 1.15f;
    }
    s *= r->unk9C;
    return base * s;
}

// 7 of 452 differ: the ROM moves `k` from $f0 in the RR_vec3Copy delay slot and multiplies
// axis_y.z into $f20 in place; every split/reuse of k tried moves one or the other.
void func_80037C90(Rider *r) {
    Body *b = &r->body;
    f32 cy, sy, cx, sx, cz, sz;
    f32 cb, sb;
    f32 x1, z1, x2, z2, x3, z3, x4, z4, x5, z5, x6;
    f32 k;
    f32 len;
    f32 dz;
    Vec3f dir;
    Vec3f v;

    cy = __cosf(r->unk4AC);
    sy = __sinf(r->unk4AC);
    cx = __cosf(b->euler_next.x);
    sx = __sinf(b->euler_next.x);
    cz = __cosf(b->euler_next.y);
    sz = __sinf(b->euler_next.y);
    cb = __cosf(b->euler_next.z);
    sb = __sinf(b->euler_next.z);
    r->unkB8.x = cb * cy;
    r->unkB8.y = sb * cy;
    r->unkB8.z = -sy;
    r->unkDC.x = -(sb * cy);
    r->unkDC.y = cb * cy;
    r->unkDC.z = 0.0f;
    RR_vec3Normalize(&r->unkDC);
    RR_vec3Add(&r->point[0].unk98, &r->point[1].unk98, &dir);
    RR_vec3Normalize(&dir);
    dz = dir.z;
    r->unk4B8 = -RR_angleWrap(RR_atan2Fast(RR_vec3Dot(&dir, &r->unkDC), dz));
    r->unk4C0 = __cosf(r->unk4B8);
    r->unk4BC = __sinf(r->unk4B8);
    r->unkC4.x = cb * sy * r->unk4C0 + r->unk4BC * sb;
    r->unkC4.y = sb * sy * r->unk4C0 - r->unk4BC * cb;
    r->unkC4.z = cy * r->unk4C0;
    RR_vec3Cross(&r->unkC4, &r->unkB8, &r->unkD0);
    RR_vec3Copy(&r->unkC4, &r->point[0].unk98);
    RR_vec3Copy(&r->unkC4, &r->point[1].unk98);
    func_80037C54(r, &r->point[0]);
    func_80037C54(r, &r->point[1]);

    x1 = r->unk3C * 0.5f;
    z1 = r->unk28;
    r->point[0].unk58.x = x1 * b->axis_x.x - z1 * b->axis_z.x;
    r->point[0].unk58.y = x1 * b->axis_x.y - z1 * b->axis_z.y;
    r->point[0].unk58.z = x1 * b->axis_x.z - z1 * b->axis_z.z;
    r->point[0].unk64.x = x1 * b->axis_x_next.x - z1 * b->axis_z_next.x;
    r->point[0].unk64.y = x1 * b->axis_x_next.y - z1 * b->axis_z_next.y;
    r->point[0].unk64.z = x1 * b->axis_x_next.z - z1 * b->axis_z_next.z;
    RR_vec3Add(&b->pos, &r->point[0].unk58, &r->point[0].unk40);
    RR_vec3Add(&b->pos_next, &r->point[0].unk64, &r->point[0].unk4C);

    x2 = r->unk3C * 0.5f;
    z2 = r->unk2C;
    r->unk50C.x = x2 * b->axis_x_next.x + z2 * b->axis_z_next.x;
    r->unk50C.y = x2 * b->axis_x_next.y + z2 * b->axis_z_next.y;
    r->unk50C.z = x2 * b->axis_x_next.z + z2 * b->axis_z_next.z;
    RR_vec3Add(&b->pos_next, &r->unk50C, &r->unk524);

    x3 = r->unk3C * -0.5f;
    z3 = r->unk30;
    r->unk518.x = x3 * b->axis_x_next.x + z3 * b->axis_z_next.x;
    r->unk518.y = x3 * b->axis_x_next.y + z3 * b->axis_z_next.y;
    r->unk518.z = x3 * b->axis_x_next.z + z3 * b->axis_z_next.z;
    RR_vec3Add(&b->pos_next, &r->unk518, &r->unk530);

    RR_vec3Cross(&b->ang_vel, &r->point[0].unk58, &r->point[0].unk70);
    RR_vec3Add(&r->point[0].unk70, &b->vel, &r->point[0].unk70);
    RR_vec3Cross(&b->ang_vel_next, &r->point[0].unk64, &r->point[0].unk7C);
    RR_vec3Add(&r->point[0].unk7C, &b->vel_next, &r->point[0].unk7C);
    r->point[0].unk88 = RR_vec3Length(&r->point[0].unk7C);

    x4 = r->unk3C * -0.5f;
    z4 = r->unk28;
    r->point[1].unk58.x = x4 * b->axis_x.x - z4 * b->axis_z.x;
    r->point[1].unk58.y = x4 * b->axis_x.y - z4 * b->axis_z.y;
    r->point[1].unk58.z = x4 * b->axis_x.z - z4 * b->axis_z.z;
    RR_vec3Add(&b->pos, &r->point[1].unk58, &r->unk53C);
    r->unk53C.z -= r->point[1].unk8;
    if (r->unk100 == 9) {
        r->unk548 = r->unk28 * __sinf(RR_angleDiff(r->unk4AC, b->euler.y));
        r->unk54C = r->unk28 * __cosf(RR_angleDiff(r->unk4AC, b->euler.y));
    } else {
        r->unk548 = 0.0f;
        r->unk54C = r->unk28;
    }

    x5 = r->unk3C * -0.5f - r->unk548;
    z5 = r->unk54C;
    r->point[1].unk58.x = x5 * b->axis_x.x - z5 * b->axis_z.x;
    r->point[1].unk58.y = x5 * b->axis_x.y - z5 * b->axis_z.y;
    r->point[1].unk58.z = x5 * b->axis_x.z - z5 * b->axis_z.z;
    r->point[1].unk64.x = x5 * b->axis_x_next.x - z5 * b->axis_z_next.x;
    r->point[1].unk64.y = x5 * b->axis_x_next.y - z5 * b->axis_z_next.y;
    r->point[1].unk64.z = x5 * b->axis_x_next.z - z5 * b->axis_z_next.z;
    RR_vec3Add(&b->pos, &r->point[1].unk58, &r->point[1].unk40);
    RR_vec3Add(&b->pos_next, &r->point[1].unk64, &r->point[1].unk4C);
    RR_vec3Cross(&b->ang_vel, &r->point[1].unk58, &r->point[1].unk70);
    RR_vec3Add(&r->point[1].unk70, &b->vel, &r->point[1].unk70);
    RR_vec3Cross(&b->ang_vel_next, &r->point[1].unk64, &r->point[1].unk7C);
    RR_vec3Add(&r->point[1].unk7C, &b->vel_next, &r->point[1].unk7C);
    r->point[1].unk88 = RR_vec3Length(&r->point[1].unk7C);

    if (2.0f < b->speed_next) {
        k = RR_vec3Dot(&r->body.ang_vel_next, &b->axis_x);
        RR_vec3Copy(&b->vel_next, &v);
        k *= r->unk28;
        v.x += k * b->axis_y.x;
        v.y += k * b->axis_y.y;
        v.z += k * b->axis_y.z;
        x6 = RR_vec3Dot(&v, &r->unkD0);
        k = RR_vec3Dot(&v, &r->unkB8);
        len = sqrtf(k * k + x6 * x6);
        if (len != 0.0f) {
            r->unk4B0 = x6 / len;
            r->unk4B4 = k / len;
        } else {
            r->unk4B0 = 0.0f;
            r->unk4B4 = 1.0f;
        }
    } else {
        r->unk4B0 = 0.0f;
        r->unk4B4 = 1.0f;
    }
}

// 112 of 168 differ, all float register numbers: the ROM keeps lo/hi in $f12/$f14 (the
// incoming argument registers) and *p in $f6; egcs picks $f2/$f12 and $f8. Same blocks.
void func_800383A0(f32 *p, f32 lo, f32 lo_step, f32 hi, f32 hi_step) {
    f32 t;
    f32 v;

    if (hi < lo) {
        RR_swapF(&lo, &hi);
        RR_swapF(&lo_step, &hi_step);
    }
    if (*p < lo) {
        t = (lo - *p) * 0.5f;
        if (t <= lo_step) {
            if (t <= hi_step) {
                lo_step -= t;
                hi_step -= t;
                *p = lo;
            } else {
                *p += hi_step;
                if (lo - *p < lo_step) {
                    *p = lo;
                } else {
                    *p += lo_step;
                }
                return;
            }
        } else if (t <= hi_step) {
            *p += lo_step;
            lo_step = 0.0f;
            v = lo - *p;
            if (v < hi_step) {
                hi_step -= v;
                *p = lo;
            } else {
                *p += hi_step;
                return;
            }
        } else {
            *p += lo_step;
            *p += hi_step;
            return;
        }
    }
    if (hi <= *p) {
        t = (*p - hi) * 0.5f;
        if (t <= lo_step) {
            if (t <= hi_step) {
                lo_step -= t;
                hi_step -= t;
                *p = hi;
            } else {
                *p -= hi_step;
                v = *p - hi;
                hi_step = 0.0f;
                if (v < lo_step) {
                    lo_step -= v;
                    *p = hi;
                } else {
                    *p -= lo_step;
                    return;
                }
            }
        } else if (t <= hi_step) {
            *p -= lo_step;
            if (*p - hi < hi_step) {
                *p = hi;
            } else {
                *p -= hi_step;
            }
            return;
        } else {
            *p -= lo_step;
            *p -= hi_step;
            return;
        }
    }
    if (lo_step <= hi_step) {
        hi_step -= lo_step;
        if (hi - *p <= hi_step) {
            *p = hi;
        } else {
            *p += hi_step;
        }
    } else {
        lo_step -= hi_step;
        if (*p - lo <= lo_step) {
            *p = lo;
        } else {
            *p -= lo_step;
        }
    }
}

// The stall-timer test: the ROM jumps from the random branch straight to a shared `x < y`
// compare (cross-jumped); with this goto form the blocks match and only the int and float
// registers of the random branch differ (lo/hi of 0x66666667 and 0.05f vs D_800A1818).
void func_8003A000(Rider *r) {
    Body *b = &r->body;
    Vec3f push;
    f32 a;
    f32 c;

    func_80039DFC(r, &r->point[0]);
    func_80039DFC(r, &r->point[1]);
    if (!(2.0f < r->point[1].unk28 * r->point[1].unk4) && r->unk81C != 0) {
        if (0.0f < r->unk490) {
            r->unk490 = r->unk490 + (r->unk494 - r->unk490) * 0.1f;
        } else {
            r->unk490 = 0.0f;
        }
    } else {
        r->unk490 = r->unk4C * r->unk58[r->unk48C] * r->point[1].unk28 * 9.549296f;
    }
    if (r->unk490 < 0.0f) {
        r->unk490 = 0.0f;
    }
    if (r->unk490 == 0.0f && r->unk81C != 0) {
        if (r->unk85C == 0.0f) {
            if (r->model->unk26) {
                a = ((r->model->unk0 + 3) * 17 + RR_randI(3)) % 20 * 0.05f;
                c = D_800A1818;
            } else {
                c = D_800A1818;
                if (1.0f <= c) {
                    goto start;
                }
                c = r->unk494;
                a = 1000.0f;
            }
            if (a < c) {
            start:
                r->unk85C = g_frame_dt;
            }
        } else {
            r->unk85C += g_frame_dt;
            if (1.0f <= r->unk85C) {
                r->unk85C = 0.0f;
                r->unk490 = 1000.0f;
            }
        }
    }
    if (r->unk100 == 8) {
        r->unk7F0 = 1.0f;
    } else {
        r->unk7F0 = 1.0f - D_8009F2B0[r->unk690].unk0[2];
        r->unk7F0 *= __sinf(r->unk4AC) * 0.2f + 1.0f;
    }
    r->unk498 += D_800A1408 * RR_clampF(r->unk7F0 * r->unk490 - r->unk498, -D_800A140C, D_800A140C);
    if (r->unk7F6) {
        if (r->point[0].unk20 != 4) {
            r->point[0].unk20 = 3;
        }
        if (r->point[1].unk20 != 4) {
            r->point[1].unk20 = 3;
        }
        if (r->unk7FC) {
            r->unk100 = r->unk104;
            return;
        }
    }
    switch (r->point[0].unk20) {
        case 1:
            switch (r->point[1].unk20) {
                case 1:
                    r->unk104 = 1;
                    RR_vec3Zero(&r->body.vel);
                    RR_vec3Zero(&r->body.vel_next);
                    RR_vec3Zero(&r->point[0].unk70);
                    RR_vec3Zero(&r->point[1].unk70);
                    RR_vec3Zero(&r->point[0].unk7C);
                    RR_vec3Zero(&r->point[1].unk7C);
                    r->body.speed = 0.0f;
                    r->body.speed_next = 0.0f;
                    r->point[0].unk88 = 0.0f;
                    r->point[1].unk88 = 0.0f;
                    break;
                case 2:
                    r->unk104 = 2;
                    break;
                case 3:
                    r->unk104 = 6;
                    break;
                case 4:
                    r->unk104 = 10;
                    break;
            }
            break;
        case 2:
            switch (r->point[1].unk20) {
                case 1:
                    r->unk104 = 2;
                    break;
                case 2:
                    r->unk104 = 2;
                    break;
                case 3:
                    r->unk104 = 3;
                    break;
                case 4:
                    r->unk104 = 10;
                    break;
            }
            break;
        case 3:
            switch (r->point[1].unk20) {
                case 1:
                    r->unk104 = 4;
                    break;
                case 2:
                    r->unk104 = 4;
                    break;
                case 3:
                    r->unk104 = 5;
                    break;
                case 4:
                    r->unk104 = 12;
                    break;
            }
            break;
        case 4:
            switch (r->point[1].unk20) {
                case 1:
                    r->unk104 = 9;
                    break;
                case 2:
                    r->unk104 = 9;
                    break;
                case 3:
                    r->unk104 = 11;
                    break;
                case 4:
                    r->unk104 = 8;
                    break;
            }
            break;
    }
    r->unk100 = r->unk104;
    if (r->unk100 == 8) {
        r->body.flags |= 2;
    } else {
        r->body.flags &= ~2;
    }
    if (r->unk100 == 2) {
        if (RR_vec3Dot(&r->unkB8, &b->vel) < 1.0f) {
            RR_vec3Scale(&r->unkB8, &push, 1.0f);
            RR_vec3Add(&b->vel, &push, &b->vel);
            RR_vec3Add(&b->vel_next, &push, &b->vel_next);
        }
    }
}
