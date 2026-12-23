// Attempts for the parked functions of src/rider.c (Rider and RiderPoint in include/bike.h).
// The logic below is believed right; only register choice / scheduling differs.

// 16 of 76 differ, the max(speed, 1000.0f). Exact with an older egcs, see "older egcs" in nonmatching/util.c.
// Closest with ours (1 off): lo = 1000.0f and speed in locals, rpm = lo; if (!(speed < lo)) rpm = speed;
// and r->unk490 read again in the `<= v` test.
f32 func_80037B24(Rider *r) {
    f32 s;
    f32 rpm;
    f32 v;
    f32 base;

    s = 1.0f;
    if (r->unk81C != 0) {
        return 0.0f;
    }
    rpm = r->unk490 < 1000.0f ? 1000.0f : r->unk490;
    if (rpm <= r->unk10) {
        base = r->unk18 + (rpm - 1000.0f) * (r->unk14 - r->unk18) / (r->unk10 - 1000.0f);
    } else {
        base = r->unk14 + (rpm - r->unk10) * (r->unk1C - r->unk14) / (r->unkC - r->unk10);
    }
    v = r->unk494;
    if (r->unk490 <= v) {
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

// ---- The rest of the file (0x8003AD84 - 0x800415D4) ----

// RR_riderUpdate (0x2738 bytes, not attempted): the rider's main physics step. Frame 0x1A0, all
// saved registers. Uses r->body (s4 = r + 0x108) and the two RiderPoints, the ground objects
// at 0x5C0.. (RR_objReset/RR_objUpdateGround/RR_objCopy), collision impulses
// (RR_bodyContactImpulse, func_8003AC7C, RR_vec3AddMaxLength), state changes on r->unk100 (10 reads)
// and sounds (func_800784B4 and neighbours). Its 76 constants are D_800045CC - D_800046F8.
// Also not attempted yet: func_8003E0A4, func_8003EBC0 (the rider reset: copies 0x8C bytes
// from D_800A0800[r->unk0] to r + 0xC and clears most fields), func_8003F158, func_8003F4D4
// (jump table), func_8003FE48, func_8004090C (jump table), func_80041090.

// 98 of 134 differ. The ROM keeps dead code after `if (max < f)`: fabsf(unk8C.y), fabsf(unk8C.x)
// and max * 1.55f are computed and never used (func_8003D710 has the same test with a use).
// Our egcs deletes it. The ROM also computes &D_8009F2B0 once for both table reads.
// The contact point's grip: how far the sideways force is over the limit (p->unkB0) and the
// friction to use. *force gets the force, *limit the limit.
f32 func_8003D4F8(Rider *r, RiderPoint *p, f32 *force, f32 *limit) {
    f32 slide;
    f32 grip;
    f32 max;
    f32 f;
    f32 t;
    f32 ax;
    f32 az;
    f32 hi;

    slide = p->unk18 * D_8009F2B0[p->unk0 ? r->unk624 : r->unk690].unk0[1];
    grip = p->unk1C * D_8009F2B0[p->unk0 ? r->unk624 : r->unk690].unk0[0];
    max = grip * p->unk8C.z;
    if (max < r->body.mass) {
        max = r->body.mass;
    }
    *limit = max;
    f = sqrtf(p->unk8C.y * p->unk8C.y + p->unk8C.x * p->unk8C.x);
    *force = f;
    if (max < f) {
        ax = fabsf(p->unk8C.y);
        az = fabsf(p->unk8C.x);
        hi = max * 1.55f;
        if (ax > hi || az > hi) {
        }
        t = (f - max) / (max * 0.55f);
        p->unkB0 = t;
        if (p->unk0) {
            if (0.9f < t) {
                p->unkB0 = 0.9f;
            }
        } else {
            t += 0.01f;
            p->unkB0 = t;
            if (0.99f < t) {
                p->unkB0 = 0.99f;
            }
        }
        p->unkB4 += p->unkB0 * g_frame_dt;
        if (r->unk94 < p->unkB4) {
            p->unkB4 = r->unk94;
        }
        return p->unkB0 * slide + (1.0f - p->unkB0) * grip;
    }
    p->unkB4 -= g_frame_dt;
    if (p->unkB4 < 0.0f) {
        p->unkB4 = 0.0f;
    }
    p->unkB0 = 0.0f;
    return grip;
}

// 29 of 335 differ: the ROM keeps four saved float registers (roll's register is reused for the
// final factor). Writing the factor into `roll` gives the right count but permutes them (44); the
// declaration order doesn't change it. Also base+index addu operands swapped at the top.
// A contact point that is gripping or rolling (states 1 and 2): rolling resistance, braking
// and the sideways grip limit.
void func_8003D710(Rider *r, RiderPoint *p) {
    SurfaceInfo *tbl = D_8009F2B0;
    Body *b = &r->body;
    Vec3f d;
    Vec3f t;
    f32 roll;
    f32 slide;
    f32 f;
    f32 max;
    f32 grip;
    f32 ax;
    f32 az;
    f32 hi;
    f32 x;
    f32 lim;
    f32 s;

    roll = tbl[p->unk0 ? r->unk624 : r->unk690].unk0[2];
    slide = p->unk18 * tbl[p->unk0 ? r->unk624 : r->unk690].unk0[1];
    grip = p->unk1C * tbl[p->unk0 ? r->unk624 : r->unk690].unk0[0];
    RR_vec3Copy(&b->vel_next, &d);
    RR_vec3Normalize(&d);
    if (1.0f < b->speed && fabsf(r->unk504) < 0.017453292f) {
        if (p->unk10 < fabsf(r->unk4B0)) {
            func_80039FE8(p);
            b->force.x -= p->unkB8 * r->unk4B0 * r->unkD0.x;
            b->force.y -= p->unkB8 * r->unk4B0 * r->unkD0.y;
            b->force.z -= p->unkB8 * r->unk4B0 * r->unkD0.z;
        } else {
            if (0.0f < p->unkB0) {
                b->force.x -= d.x * 0.05f * p->unkB0 * p->unk8C.z * slide;
                b->force.y -= d.y * 0.05f * p->unkB0 * p->unk8C.z * slide;
                b->force.z -= d.z * 0.05f * p->unkB0 * p->unk8C.z * slide;
            } else {
                b->force.x -= p->unkBC * r->unk4B0 * r->unkD0.x;
                b->force.y -= p->unkBC * r->unk4B0 * r->unkD0.y;
                b->force.z -= p->unkBC * r->unk4B0 * r->unkD0.z;
            }
            b->force.x -= roll * d.x * p->unk8C.z;
            b->force.y -= roll * d.y * p->unk8C.z;
            b->force.z -= roll * d.z * p->unk8C.z;
        }
    }
    if (r->unk100 == 2 || r->unk100 == 9) {
        return;
    }
    max = grip * p->unk8C.z;
    if (max < b->mass) {
        max = b->mass;
    }
    f = sqrtf(p->unk8C.y * p->unk8C.y + p->unk8C.x * p->unk8C.x);
    if (max < f) {
        ax = fabsf(p->unk8C.y);
        az = fabsf(p->unk8C.x);
        hi = max * 1.55f;
        if (p->unkB4 > r->unk94 && (hi < ax || hi < az || hi * 1.5f - ax < az)) {
            func_80039FE8(p);
        } else if (0.0f < max) {
            x = (f - max) / (max * 0.55f);
            lim = 0.99f;
            p->unkB0 = x;
            if (p->unk0) {
                lim = 0.9f;
            }
            if (lim < x) {
                p->unkB0 = lim;
            }
            p->unkB4 += p->unkB0 * g_frame_dt;
            if (r->unk94 < p->unkB4) {
                p->unkB4 = r->unk94;
            }
        }
        s = slide * p->unk8C.z;
        s += (1.0f - p->unkB0) * (max - s);
        max /= f;
        s /= f;
        if (s < max) {
            RR_vec3Scale(&r->unkD0, &t, RR_signI(p->unk8C.y) * (max - s));
            RR_vec3Add(&r->unkE8, &t, &r->unkE8);
        }
        p->unk8C.y *= s;
        p->unk8C.x *= s;
        p->unk8C.z *= s;
        return;
    }
    p->unkB4 -= g_frame_dt;
    if (p->unkB4 < 0.0f) {
        p->unkB4 = 0.0f;
    }
    p->unkB0 = 0.0f;
}

// 20 of 60 differ. The ROM shares the third RR_vec3Dot call between both branches and keeps
// the second result in $f0 across the join (moved into the third call's delay slot), then does
// the fabsf()s at the end in place. Without fabsf in the branches the calls aren't merged (34).
// The body's moment of inertia about axis n (kind != 0: the next step's axes).
f32 RR_bodyInertiaAbout(Body *b, Vec3f *n, u16 kind) {
    Vec3f d;
    f32 dx;
    f32 dy;
    f32 dz;

    RR_vec3Copy(n, &d);
    if (RR_vec3Normalize(&d) < 0.0001f) {
        return b->inertia.z;
    }
    if (kind == 0) {
        dx = fabsf(RR_vec3Dot(&b->axis_x, &d));
        dy = fabsf(RR_vec3Dot(&b->axis_y, &d));
        dz = fabsf(RR_vec3Dot(&b->axis_z, &d));
    } else {
        dx = fabsf(RR_vec3Dot(&b->axis_x_next, &d));
        dy = fabsf(RR_vec3Dot(&b->axis_y_next, &d));
        dz = fabsf(RR_vec3Dot(&b->axis_z_next, &d));
    }
    return b->inertia.x * dx + b->inertia.y * dy + b->inertia.z * dz;
}

// 2 of 92 differ: the loop setup, `move $3, $0` comes before `addiu $4, r, 0x838` in the ROM. Needs
// D_800D8524 to be a struct member (a plain global's load moves above the unk94 store: 8 off).
// Tried 260 shapes: for/while/do-while, index vs pointer, the link setup before or after or as a loop, i set
// before p (right order, $3/$4 swapped).
// Sets up rider r for racer slot idx (kind: bit 0 adds 20 to unk4FC, bits 0-1 pick unkA0).
void RR_riderInit(Rider *r, s32 idx, s32 kind) {
    s16 *p;
    s32 i;

    r->unk0 = kind;
    r->racer = &D_800D8570[idx];
    func_8003EBC0(r);
    r->unk7F4 = 1;
    r->unk4FC = D_8009F500[D_800A6418];
    if (kind & 1) {
        r->unk4FC = r->unk4FC + 20.0f;
    }
    r->unk94 *= D_8009F560[D_800A6418];
    if (D_800D8524.v == 8 && r->racer->info->unk4A) {
        r->unk4F8 = r->unk4FC = 1.0f;
    } else {
        r->unk4F8 = r->unk4FC;
    }
    r->unk7EC = 0;
    r->link[0].unk0 = 1;
    r->link[0].owner = r;
    r->link[0].unk8 = 0;
    r->link[1].unk0 = 1;
    r->link[1].owner = r;
    r->link[1].unk8 = 0;
    for (p = r->unk838, i = 0; i < 15; i++, p++) {
        *p = 0;
    }
    if ((kind & 3) == 0) {
        r->unkA0 = 0.9f;
    } else if ((kind & 3) == 3) {
        r->unkA0 = 1.1f;
    } else {
        r->unkA0 = 1.0f;
    }
}

// 11 of 73 differ: float temporary registers in the denominator (order is right). The ROM puts
// c * c in $f8 and reuses c's $f0 for unk28; egcs computes c * c in place. The ROM's multiply
// order is (mass * unk28 * unk28) * (1 - c * c) (12 that way here). Declaration order (all 24),
// separate statements for the product or the denominator: no change.
void func_8003F3B0(Rider *r) {
    Body *b = &r->body;
    Vec3f imp;
    Vec3f ang;
    f32 m;
    f32 v;
    f32 c;
    f32 k;

    if (r->unk100 == 2) {
        v = RR_vec3Dot(&b->impulse, &r->unkD0);
        c = RR_vec3Dot(&b->axis_z, &r->unkD0);
        k = -v * 0.5f / ((1.0f - c * c) * (r->body.mass * r->unk28 * r->unk28) * b->inv_inertia.x + 1.0f);
        RR_vec3Scale(&r->unkD0, &imp, k);
        RR_vec3AddMaxLength(&b->impulse, &imp, &b->impulse);
        RR_vec3Cross(&imp, &b->axis_z, &ang);
        RR_vec3Scale(&ang, &ang, r->unk28);
        RR_vec3AddMaxLength(&b->ang_impulse, &ang, &b->ang_impulse);
    }
    RR_vec3Zero(&r->unkF4);
}
