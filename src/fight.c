// Computer riders fighting (0x80053FF0 - 0x80055658). RR_cpuAttack runs after the rider has picked
// a line: it keeps two racers in view (Racer104.unk1C, unk20), decides now and
// then whether to hit each (unk60, from the rider's character in RacerFC and what the other one
// did before in RacerEC), picks a move and holds its buttons down while the target is in reach.
// The functions after it record collisions and blows between racers, a bit per racer and per gang.
// RR_bendSide (called by lane.c only) may be a small file of its own: its code and its rodata
// both start 16-aligned.
#include "common.h"
#include "bike.h"
#include "race.h"
#include "racer.h"

extern f32 g_clock;
extern u32 g_frame_count;
extern s32 D_800A234C[][9];
extern f32 D_800A24D0;

f32 RR_rand01(void);
s32 RR_randI(s32 n);
f32 RR_randF(f32 max);
f32 RR_vec2DistanceSq(Vec2f *a, Vec2f *b);
f32 RR_vec3Distance(Vec3f *a, Vec3f *b);
f32 RR_vec3DistanceSq(Vec3f *a, Vec3f *b);
void RR_vec3Transform(Vec3f *v, Vec3f *a, Vec3f *b, Vec3f *c, Vec3f *out);
void func_8004F20C(Racer *r, Vec3f *in, f32 t, Vec3f *out);
f32 func_8004F2F4(Racer *a, Racer *b);
void func_80054C6C(Racer *r, u16 *held);
void func_80054DB4(Racer *r, u16 *held);
void RR_attackPoint(Vec3f *out, Racer *r, s32 move);
Racer *func_80055574(Racer *r);
Racer *RR_racerNearest(Racer *r);

// Sets or clears the attack buttons (the low three bits) in *held.
void RR_cpuAttack(Racer *r, u16 *held) {
    f32 now = D_800D7620.unk50;
    Rider *rd = r->rider;
    RacerFC *c = r->unkFC;
    Racer104 *q = r->unk104;
    Vec3f hit;
    Vec3f at;
    RacerEC *e;
    Racer *o;
    Racer *a;
    Racer *b;
    s32 i;
    s32 done;
    s32 bit;
    u16 gang;
    f32 chance;
    f32 sum;
    f32 t;
    f32 d;

    if (D_800D7620.unk0 == NULL) {
        q->unk20 = NULL;
        q->unk1C = NULL;
        return;
    }
    if (q->unk70 < now) {
        if (q->unk1C == NULL || q->unk60[q->unk1C->unk0] == 0 || fabsf(func_8004F2F4(r, q->unk1C)) > D_800A24D0) {
            q->unk1C = func_80055574(r);
        }
        if (q->unk20 == NULL || q->unk60[q->unk20->unk0] == 0 || fabsf(func_8004F2F4(r, q->unk20)) > D_800A24D0) {
            q->unk20 = RR_racerNearest(r);
        }
        q->unk70 = now + c->unk4;
    }
    if ((g_frame_count & 0xF) == (r->unk0 & 0xF)) {
        func_80054C6C(r, held);
        func_80054DB4(r, held);
    }
    for (i = 0; i < 2; i++) {
        if (i == 0) {
            o = q->unk1C;
            chance = c->unk18;
        } else {
            o = q->unk20;
            chance = c->unk24;
        }
        if (o != NULL && q->unk28[o->unk0] < now) {
            e = o->unkEC;
            bit = 1 << r->unk0;
            gang = 1 << r->unk20;
            chance *= c->unk40[D_800A234C[r->unk20][o->unk20]];
            chance *= (o->unk26 != 0) ? c->unk64 : c->unk60;
            sum = 0.0f;
            if (e->unkC & bit) {
                sum += c->unk6C;
            }
            if (e->unk10 & bit) {
                sum += c->unk70;
            }
            if (e->unk14 & bit) {
                sum += c->unk74;
            }
            if (e->unk18 & bit) {
                sum += c->unk78;
            }
            if (e->unk1C & bit) {
                sum += c->unk7C;
            }
            if (e->unk20 & bit) {
                sum += c->unk80;
            }
            if (e->unk24 & bit) {
                sum += c->unk84;
            }
            sum += e->unk28[r->unk0] * c->unk88;
            if (e->unk36 & gang) {
                sum += c->unk8C;
            }
            if (e->unk38 & gang) {
                sum += c->unk90;
            }
            if (e->unk3A & gang) {
                sum += c->unk94;
            }
            if (e->unk3C & bit) {
                sum += c->unk98;
            }
            if (e->unk3E & bit) {
                sum += c->unk9C;
            }
            sum += e->unk40[r->unk0] * c->unkA0;  // counted by gang, but read by racer
            sum *= chance;
            chance += sum;
            if (q->unk14 != NULL) {
                if (o != q->unk14 && r->info->unk40 > q->unk14->info->unk40) {
                    q->unk60[o->unk0] = RR_rand01() < c->unk38 * chance;
                } else {
                    q->unk60[o->unk0] = RR_rand01() < c->unk3C * chance;
                }
            } else {
                q->unk60[o->unk0] = RR_rand01() < chance;
            }
            q->unk28[o->unk0] = now + RR_randF(c->unkC - c->unk8) + c->unk8;
        }
    }
    if (q->unk24 == NULL) {
        if (D_800D77A0[r->info->unk40].dist / D_800D7620.unk14 > c->unkA4 && RR_rand01() < c->unkA8) {
            q->unk24 = &D_800A2490[6];
        } else {
            q->unk24 = &D_800A2490[RR_randI(6)];
        }
    }
    if (q->unkA0 & 7) {
        if (q->unk24->unk4 != 0) {
            if (rd->unk554 <= rd->unk56C) {
                *held |= q->unk24->buttons;
                return;
            }
            a = q->unk1C;
            b = q->unk20;
            if (rd->unk54C < 0.0f) {
                if ((a == NULL || r->unkF0->dist > a->unkF0->dist + 0.15f)
                    && (b == NULL || r->unkF0->dist > b->unkF0->dist + 0.15f)) {
                    *held &= 0xFFF8;
                    return;
                }
            } else {
                if ((a == NULL || r->unkF0->dist < a->unkF0->dist - 0.15f)
                    && (b == NULL || r->unkF0->dist < b->unkF0->dist - 0.15f)) {
                    *held &= 0xFFF8;
                    return;
                }
            }
            if (b != NULL && q->unk60[b->unk0] != 0) {
                *held &= 0xFFF8;
                q->unk24 = NULL;
                return;
            }
            if (rd->unk568 == NULL) {
                t = 0.12f;
            } else {
                t = (rd->unk568->unkC - rd->unk568->unk14) / rd->unk568->unk8;
            }
            done = 0;
            if (a != NULL && q->unk60[a->unk0] != 0
                && RR_vec2DistanceSq((Vec2f *)&a->rider->body.pos, (Vec2f *)&rd->body.pos) < 36.0f) {
                RR_attackPoint(&hit, r, q->unk24->move);
                func_8004F20C(r, &hit, t, &hit);
                func_8004F20C(r, &q->unk1C->rider->body.pos, t, &at);
                if (RR_vec3Distance(&hit, &at) < D_800A5584[rd->kind][q->unk24->move].unk38 + q->unk1C->rider->body.params.unk8) {
                    *held &= 0xFFF8;
                    q->unk24 = NULL;
                    done = 1;
                }
            }
            if (done) {
                return;
            }
            if (q->unk20 != NULL && q->unk60[q->unk20->unk0] != 0
                && RR_vec2DistanceSq((Vec2f *)&q->unk20->rider->body.pos, (Vec2f *)&rd->body.pos) < 36.0f) {
                RR_attackPoint(&hit, r, q->unk24->move);
                func_8004F20C(r, &hit, t, &hit);
                func_8004F20C(r, &q->unk20->rider->body.pos, t, &at);
                d = RR_vec3Distance(&hit, &at);
                if (d < D_800A5584[rd->kind][q->unk24->move].unk38 + q->unk20->rider->body.params.unk8) {
                    *held &= 0xFFF8;
                    q->unk24 = NULL;
                    done = 1;
                } else if (d > 3.5f) {
                    *held &= 0xFFF8;
                    done = 1;
                }
            }
            if (!done) {
                *held |= q->unk24->buttons;
            }
            return;
        }
        *held &= 0xFFF8;
        q->unk24 = NULL;
        return;
    }
    if (rd->unk572 != 0 && (q->unk90 < g_clock || q->unk90 > g_clock + 80000.0f)) {
        if (q->unk24->unk4 != 0) {
            done = 0;
            if (q->unk1C != NULL && q->unk60[q->unk1C->unk0] != 0
                && RR_vec2DistanceSq((Vec2f *)&q->unk1C->rider->body.pos, (Vec2f *)&rd->body.pos) < 9.0f) {
                *held |= q->unk24->buttons;
                done = 1;
            }
            if (!done && q->unk20 != NULL && q->unk60[q->unk20->unk0] != 0
                && RR_vec2DistanceSq((Vec2f *)&q->unk20->rider->body.pos, (Vec2f *)&rd->body.pos) < 9.0f) {
                *held |= q->unk24->buttons;
                done = 1;
            }
        } else {
            if (rd->unk568 == NULL) {
                t = 0.12f;
            } else {
                t = rd->unk568->unk14 / rd->unk568->unk8;
            }
            done = 0;
            if (q->unk1C != NULL && q->unk60[q->unk1C->unk0] != 0
                && RR_vec2DistanceSq((Vec2f *)&q->unk1C->rider->body.pos, (Vec2f *)&rd->body.pos) < 36.0f) {
                RR_attackPoint(&hit, r, q->unk24->move);
                func_8004F20C(r, &hit, t, &hit);
                func_8004F20C(r, &q->unk1C->rider->body.pos, t, &at);
                if (RR_vec3Distance(&hit, &at) < D_800A5584[rd->kind][q->unk24->move].unk38 + q->unk1C->rider->body.params.unk8) {
                    *held |= q->unk24->buttons;
                    done = 1;
                }
            }
            if (!done && q->unk20 != NULL && q->unk60[q->unk20->unk0] != 0
                && RR_vec2DistanceSq((Vec2f *)&q->unk20->rider->body.pos, (Vec2f *)&rd->body.pos) < 36.0f) {
                RR_attackPoint(&hit, r, q->unk24->move);
                func_8004F20C(r, &hit, 0.12f, &hit);
                func_8004F20C(r, &q->unk20->rider->body.pos, 0.12f, &at);
                if (RR_vec3Distance(&hit, &at) < D_800A5584[rd->kind][q->unk24->move].unk38 + q->unk20->rider->body.params.unk8) {
                    *held |= q->unk24->buttons;
                    done = 1;
                }
            }
        }
        if (done) {
            q->unk90 = g_clock + c->unk10 + RR_randF(c->unk14 - c->unk10);
        }
    }
}

// When unk88 is due: maybe presses 0x20, unless about to hit the nearest racer or leaning too far.
void func_80054C6C(Racer *r, u16 *held) {
    Racer104 *q = r->unk104;
    f32 d;

    if (q->unk88 < 0.0f) {
        return;
    }
    d = q->unk88 - g_clock;
    if (d > 0.0f) {
        if (d > 80000.0f) {
            q->unk88 = g_clock;
        }
        return;
    }
    if (RR_rand01() > r->unkFC->unkB4) {
        q->unk88 = -1.0f;
        return;
    }
    if (fabsf(r->info->nearest_gap) < r->unkFC->unkB8 && q->unk20 != NULL && q->unk60[q->unk20->unk0] != 0) {
        q->unk88 = -1.0f;
        return;
    }
    if (fabsf(r->bike->body.euler.x) > 0.3926991f) {
        q->unk88 = -1.0f;
        return;
    }
    *held |= 0x20;
    q->unk88 = -1.0f;
}

// The same for unk84, with its own chance; also sets the next unk88.
void func_80054DB4(Racer *r, u16 *held) {
    Racer104 *q = r->unk104;
    RacerFC *c;
    f32 d;

    if (q->unk84 < 0.0f) {
        return;
    }
    d = q->unk84 - g_clock;
    if (d > 0.0f) {
        if (d > 80000.0f) {
            q->unk84 = g_clock;
        }
        return;
    }
    c = r->unkFC;
    if (RR_rand01() > c->unkAC
        || (fabsf(r->info->nearest_gap) < r->unkFC->unkB8 && q->unk20 != NULL && q->unk60[q->unk20->unk0] != 0)
        || fabsf(r->bike->body.euler.x) > 0.3926991f) {
        q->unk84 = -1.0f;
        return;
    }
    *held |= 0x20;
    q->unk84 = -1.0f;
    q->unk88 = g_clock + c->unkB0 * 2.0f;
}

// a and b ran into each other (called by RR_collideBikeBike).
// a's own time is tested and set by a's index, b's is tested by b's but set by a's.
void func_80054F08(Racer *a, Racer *b) {
    RacerEC *e;
    s32 bit;

    if (a != NULL && b != NULL) {
        bit = 1 << b->unk0;
        e = a->unkEC;
        e->unkC |= bit;
        e->unk1C |= bit;
        bit = 1 << a->unk0;
        e = b->unkEC;
        e->unkC |= bit;
        e->unk1C |= bit;
        if (a->unk26 != 0 && a->unk104->unk60[b->unk0] == 0
            && a->unk104->unk28[a->unk0] - D_800D7620.unk50 > a->unkFC->unk68) {
            a->unk104->unk28[a->unk0] = D_800D7620.unk50 + a->unkFC->unk68;
        }
        if (b->unk26 != 0 && b->unk104->unk60[a->unk0] == 0
            && b->unk104->unk28[b->unk0] - D_800D7620.unk50 > b->unkFC->unk68) {
            b->unk104->unk28[a->unk0] = D_800D7620.unk50 + b->unkFC->unk68;
        }
        a->unk104->unk88 = g_clock + a->unkFC->unkB0;
        b->unk104->unk88 = g_clock + b->unkFC->unkB0;
    }
}

// Like func_80054F08, only on a's side and only when the two are close (called by func_800645E4).
void func_80055068(Racer *a, Racer *b) {
    RacerEC *e;
    s32 bit;
    s32 gang;

    if (b == NULL) {
        return;
    }
    if (RR_vec3DistanceSq(&a->bike->body.pos, &b->bike->body.pos) > 5.0f) {
        return;
    }
    bit = 1 << b->unk0;
    gang = 1 << b->unk20;
    e = a->unkEC;
    e->unk10 |= bit;
    e->unk20 |= bit;
    e->unk36 |= gang;
    e->unk3C |= gang;
    if (b->unk26 != 0 && b->unk104->unk60[a->unk0] == 0) {
        b->unk104->unk28[b->unk0] = D_800D7620.unk50 + b->unkFC->unk68;
    }
    a->unk104->unk88 = g_clock + a->unkFC->unkB0;
    b->unk104->unk88 = g_clock + b->unkFC->unkB0;
}

// Another event between the two, recorded on a's side (called by func_80061224).
void func_80055184(Racer *a, Racer *b) {
    RacerEC *e = a->unkEC;
    s32 bit;
    s32 gang;

    if (b == NULL) {
        return;
    }
    bit = 1 << b->unk0;
    gang = 1 << b->unk20;
    e->unk14 |= bit;
    e->unk24 |= bit;
    e->unk38 |= gang;
    e->unk3E |= gang;
    if (b->unk26 != 0 && b->unk104->unk60[a->unk0] == 0) {
        b->unk104->unk28[b->unk0] = D_800D7620.unk50 + b->unkFC->unk68;
    }
}

// And the one that is counted too, per racer and per gang.
void func_80055224(Racer *a, Racer *b) {
    RacerEC *e = a->unkEC;
    s32 bit = 1 << b->unk0;
    s32 gang = 1 << b->unk20;

    e->unk18 |= bit;
    e->unk28[b->unk0]++;
    e->unk3A |= gang;
    e->unk40[b->unk20]++;
    if (a->rider->unk314 != NULL && a->rider->unk314->unk26 != 0 && a->rider->unk314->unk104->unk60[a->unk0] == 0) {
        a->rider->unk314->unk104->unk28[a->unk0] = D_800D7620.unk50 + a->rider->unk314->unkFC->unk68;
    }
    if (a->rider->unk31C != NULL && a->rider->unk31C->unk26 != 0 && a->rider->unk31C->unk104->unk60[a->unk0] == 0) {
        a->rider->unk31C->unk104->unk28[a->unk0] = D_800D7620.unk50 + a->rider->unk31C->unkFC->unk68;
    }
    a->unk104->unk84 = g_clock + 0.5f;
}

// Which side to hit on: 1 or -1, towards the nearest racer (the second one if the first is in the
// same gang), at random if there is none.
f32 RR_attackSide(Racer *r) {
    Rider *rd = r->rider;
    Racer *near = rd->unk314;
    Racer *next;
    Rider *o;
    Vec3f d;

    if (near != NULL) {
        next = rd->unk31C;
        if (next != NULL && rd->unk320 < 3.0f && r->unk20 == near->unk20 && r->unk20 != next->unk20) {
            o = next->rider;
        } else {
            o = near->rider;
        }
        if (fabsf(rd->racer->unkEC->unk4) < 10.0f
            && r->unkF0->dir.y * r->bike->unkB8.x - r->unkF0->dir.x * r->bike->unkB8.y > 0.867f) {
            if (rd->racer->unkEC->unk4 <= o->racer->unkEC->unk4) {
                return -1.0f;
            }
            return 1.0f;
        }
        RR_vec3Sub(&o->body.pos, &rd->body.pos, &d);
        if (RR_vec3Dot(&d, &r->bike->unkD0) < 0.0f) {
            return -1.0f;
        }
        return 1.0f;
    }
    if (RR_rand01() < 0.5f) {
        return 1.0f;
    }
    return -1.0f;
}

// Where the blow of a move lands.
void RR_attackPoint(Vec3f *out, Racer *r, s32 move) {
    Rider *rd = r->rider;
    Vec3f v;

    RR_vec3Copy(&D_800A5584[rd->kind][move].reach, &v);
    v.y *= RR_attackSide(r);
    RR_vec3Transform(&v, &rd->body.axis_x, &rd->body.axis_y, &rd->body.axis_z, out);
    RR_vec3Add(&rd->body.pos, out, out);
}

// The first target: the racer at D_800D7620.unk3C, else the nearest one.
Racer *func_80055574(Racer *r) {
    RacerInfo *info = r->info;

    if (info->unk40 != D_800D7620.unk3C && D_800D7620.perps > 0) {
        return D_800D77A0[D_800D7620.unk3C].unk0;
    }
    if (D_800D7620.perps >= 2 && info->nearest != NULL && info->nearest->info->unk50 == 0) {
        return info->nearest;
    }
    return NULL;
}

Racer *RR_racerNearest(Racer *r) {
    return r->info->nearest;
}

// Which way the path bends, from its signed radius: 1 or -1, 0 if it is nearly straight.
f32 RR_bendSide(f32 x) {
    if (x < -500.0f) {
        return 0.0f;
    }
    if (x < 0.0f) {
        return 1.0f;
    }
    if (x < 500.0f) {
        return -1.0f;
    }
    return 0.0f;
}
