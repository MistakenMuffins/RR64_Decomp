// Attacks: the move a rider makes, the weapon's own body for its collisions, and what a blow does.
// (0x80064470 - 0x80066038)
#include "common.h"
#include "body.h"
#include "bike.h"
#include "obj.h"
#include "particle.h"
#include "race.h"
#include "racer.h"
#include "state.h"

extern u16 D_8009F5C0;
extern u16 D_8009F5C2;
extern s32 D_800A54D8;              // buttons that pick the next weapon
extern s32 D_800A54E0;              // buttons held together for a special move
extern s16 D_800A54EC[15];          // the weapon's model, by weapon (-1: none)
extern f32 D_800A550C[15];          // by weapon
extern f32 D_800A5548[15];          // damage, by weapon
extern u32 D_800A6578;              // players

f32 RR_clampF(f32 x, f32 min, f32 max);
f32 RR_randF(f32 max);
void RR_vec3AddMaxLength(Vec3f *a, Vec3f *b, Vec3f *out);
void RR_vec3Lerp(Vec3f *a, Vec3f *b, Vec3f *out, f32 t);
void RR_vec3Transform(Vec3f *v, Vec3f *a, Vec3f *b, Vec3f *c, Vec3f *out);
void RR_vec3RotateZ(Vec3f *v, Vec3f *out, f32 angle);
void RR_vec3RotateAxis(Vec3f *v, Vec3f *out, Vec3f *axis, f32 angle);
void RR_bodyStepDelta(Body *b);
void func_80055068(Racer *a, Racer *b);
void func_80056000(s32 weapon);
void func_80056084(Bike *k);
void func_80056208(Bike *k);
PoolF *func_80078E0C(void);
PoolF *func_80078EF0(void);
void func_80065240(PoolF *p);
void RR_weaponBodySetup(Bike *k, s32 weapon, s32 move);

// How hard the current move hits.
void RR_attackSetDamage(Bike *k) {
    BikeAttack *a = &k->attack;

    if (a->move < 7) {
        if (a->move == 1) {
            a->damage = 160.0f;
            a->push = 400.0f;
        } else if (a->move == 2) {
            a->damage = 180.0f;
            a->push = 425.0f;
        } else if (a->move == 3) {
            a->damage = 240.0f;
            a->push = 490.0f;
        } else if (a->move == 4) {
            a->damage = 260.0f;
            a->push = 510.0f;
        } else if (a->move == 5) {
            a->damage = 250.0f;
            a->push = 2000.0f;
        } else if (a->move == 6) {
            a->damage = 250.0f;
            a->push = 1500.0f;
        }
    } else {
        a->damage = D_800A5548[k->unk564];
        a->push = D_800A550C[k->unk564];
    }
}

// The attack move a weapon starts with.
s32 RR_attackFirstMove(s32 weapon) {
    switch (weapon) {
    case 2:
    case 3:
    case 4:
    case 5:
    case 6:
    case 7:
    case 8:
    case 9:
        return 7;
    case 14:
        return 12;
    case 13:
        return 10;
    case 10:
        return 18;
    case 12:
        return 22;
    case 11:
        return 20;
    case 0:
    case 1:
    default:
        return 3;
    }
}

// The controls of a rider on the bike: starts, holds and ends attack moves, and picks the weapon.
void func_800645E4(Racer *p, u16 held, u16 pressed, f32 x) {
    Bike *k = p->bike;
    Rider *rd = p->rider;
    AttackMove *m = k->unk568;
    Racer *near;
    Racer *second;
    Bike *o;
    Vec3f v;

    if (k->unk558 == 1.0f) {
        k->unk570 = 0;
        k->unk572 = 1;
        k->unk576 = 0;
        k->unk558 = 0.0f;
        k->unk55C = 0.0f;
        func_80065240(k->unk538);
        k->unk538 = NULL;
    }
    if (k->unk570) {
        k->racer->info->unk60 = -1;
        k->unk554 += g_frame_dt;
        if (k->unk57A) {
            k->unk574 = 1;
        } else {
            k->unk55C = k->unk558;
        }
        if (!k->unk568->unk20) {
            k->unk574 = 1;
        }
        if (k->unk574) {
            k->unk558 += m->unk8 * g_frame_dt;
            k->unk5B4 = 1;
            if (k->unk57A) {
                k->unk55C += m->unk8 * 0.5f * g_frame_dt;
            }
        } else {
            if (k->attack.move >= 10 && k->attack.move <= 13) {
                k->unk5B4 = 1;
            }
            if (k->unk554 <= k->unk56C && (~held & pressed & k->unk560)) {
                s32 n = m->unk1C;

                if (n) {
                    k->unk564 = 1;
                    k->attack.move = n;
                    m = k->unk568 = &D_800A5584[k->kind][n];
                    k->attack.model = D_800A54EC[1];
                    RR_weaponBodySetup(k, 1, n);
                    RR_attackSetDamage(k);
                    k->unk534 = 0;
                }
                if (!m->unk20) {
                    k->unk574 = 1;
                }
                if (k->unk560 & 0x20) {
                    k->unk5B4 = 1;
                }
            } else if (m->unk20 && k->unk558 >= m->unkC) {
                if (k->unk560 & held) {
                    k->unk5B4 = 1;
                    k->unk550 = m->unkC;
                    k->unk558 = m->unk44;
                } else {
                    k->unk550 = 0.0f;
                    k->unk5B4 = 1;
                    k->unk574 = 1;
                    k->unk558 = m->unkC;
                    if (k->unk538 == NULL) {
                        if (k->attack.move >= 22 && k->attack.move <= 23) {
                            k->unk538 = func_80078E0C();
                        }
                        if (k->attack.move >= 18 && k->attack.move <= 21) {
                            k->unk538 = func_80078EF0();
                        }
                    }
                    func_80056208(k);
                }
            } else if (k->unk550 != 0.0f) {
                if (k->unk560 & held) {
                    k->unk5B4 = 1;
                    k->unk558 += g_frame_dt;
                } else {
                    k->unk550 = 0.0f;
                    k->unk5B4 = 1;
                    k->unk574 = 1;
                    func_80056208(k);
                }
            } else {
                k->unk558 += g_frame_dt;
                if (k->unk560 & 0x20) {
                    k->unk5B4 = 1;
                }
            }
        }
        if (k->unk558 > m->unk10 && k->unk578) {
            k->unk572 = 1;
        }
        if (k->unk576) {
            if (k->unk558 > m->unk18) {
                k->unk578 = 1;
                k->unk576 = 0;
            }
        } else if (k->unk558 > m->unk14 && k->unk534 && !k->unk578) {
            k->unk576 = 1;
            k->unk558 = m->unk14;
        }
    }
    if (k->unk572 && (held & (D_800A54E0 | 0x27))) {
        k->unk570 = 1;
        k->unk57A = 0;
        k->unk576 = 0;
        k->unk578 = 0;
        k->unk574 = 0;
        k->unk572 = 0;
        k->unk550 = 0.0f;
        k->unk5B4 = 0;
        func_80065240(k->unk538);
        k->unk538 = NULL;
        k->unk56C = 0.2f;
        if ((held & D_800A54E0) == D_800A54E0) {
            k->unk564 = k->unk5B0;
            k->unk560 = D_800A54E0;
            switch ((u32)k->unk564) {   // the special move needs a weapon: 2 - 9
            case 2:
            case 3:
            case 4:
            case 5:
            case 6:
            case 7:
            case 8:
            case 9:
                k->attack.move = 9;
                break;
            default:
                k->unk564 = 1;
                k->attack.move = 6;
                k->unk560 = D_800A54E0;
                break;
            }
        } else if (held & 0x20) {
            k->unk564 = k->unk5B0;
            if (k->unk564 >= 2 && k->unk564 <= 9 && p->unk20 != 7) {
                k->unk560 = 0x20;
                k->attack.move = (g_frame_count & 3) + 14;
            } else {
                if (p->unk20 == 7 && (pressed & 0x20)) {
                    func_80056084(k);
                }
                k->unk572 = 1;
                k->unk578 = 0;
                k->unk570 = 0;
                k->unk57A = 0;
                k->unk576 = 0;
                k->unk574 = 0;
                k->unk550 = 0.0f;
                k->unk5B4 = 0;
                k->attack.model = -1;
                k->unk558 = 0.0f;
                k->unk55C = 0.0f;
                k->attack.move = 0;
                k->unk560 = 0;
                func_80065240(k->unk538);
                k->unk538 = NULL;
                return;
            }
        } else if (held & 1) {
            k->unk564 = k->unk5B0;
            k->attack.move = RR_attackFirstMove(k->unk564);
            k->unk560 = 1;
        } else if (held & 4) {
            k->unk564 = k->unk5B0;
            k->attack.move = RR_attackFirstMove(k->unk564) + 1;
            k->unk560 = 4;
        } else if (held & 2) {
            k->unk564 = 1;
            k->attack.move = 6;
            k->unk560 = 2;
        }
        k->unk568 = &D_800A5584[k->kind][k->attack.move];
        k->unk558 = k->unk568->unk8 * g_frame_dt;
        k->unk554 = g_frame_dt;
        near = k->unk314;
        if (near != NULL) {
            second = k->unk31C;
            if (D_800A6578 >= 2 && !p->unk26 && second != NULL && k->unk320 < 5.0f && near->unk26 && !second->unk26) {
                o = second->bike;
                func_80055068(p, second);
            } else if (second != NULL && k->unk320 < 3.0f && p->unk20 == near->unk20 && p->unk20 != second->unk20) {
                o = second->bike;
                func_80055068(p, second);
            } else {
                o = near->bike;
                func_80055068(p, near);
            }
            if (fabsf(k->racer->unkEC->unk4) < 10.0f
                && p->unkF0->dir.y * rd->unkB8.x - p->unkF0->dir.x * rd->unkB8.y > 0.867f) {
                if (k->racer->unkEC->unk4 <= o->racer->unkEC->unk4) {
                    k->unk54C = -1.0f;
                } else {
                    k->unk54C = 1.0f;
                }
            } else {
                RR_vec3Sub(&o->body.pos_next, &k->body.pos_next, &v);
                if (RR_vec3Dot(&v, &rd->unkD0) < 0.0f) {
                    k->unk54C = -1.0f;
                } else {
                    k->unk54C = 1.0f;
                }
            }
        } else if (x < 0.0f) {
            k->unk54C = 1.0f;
        } else {
            k->unk54C = -1.0f;
        }
        func_80065240(k->unk538);
        k->unk538 = NULL;
        k->unk534 = 0;
        k->unk548 = 30.0f;
        RR_weaponBodySetup(k, k->unk564, k->attack.move);
        RR_attackSetDamage(k);
        k->attack.model = D_800A54EC[k->unk564];
    } else if (held & pressed & D_800A54D8) {
        k->unk5B0++;
        while (k->rider->unk838[k->unk5B0] == 0) {
            k->unk5B0++;
            if (k->unk5B0 >= 15u) {
                k->unk5B0 = 1;
                break;
            }
        }
        func_80056000(k->unk5B0);
    }
    if (k->unk558 > 1.0f) {
        k->unk558 = 1.0f;
    }
}

// Puts an effect's first particle at pos, at age t of 1.
void func_80064EF0(PoolF *p, Vec3f *pos, f32 t) {
    if (p != NULL) {
        PoolG *q = p->unk8;

        if (q != NULL) {
            RR_vec3Copy(pos, &q->pos);
            RR_vec3Zero(&q->vel);
            q->unk1C = t;
            q->unk20 = 1.0f;
        }
    }
}

// Runs an effect's first three particles from pos along dir, three times over while t goes from 0 to 1.
void func_80064F4C(PoolF *p, Vec3f *pos, Vec3f *dir, f32 t) {
    PoolG *q;
    Vec3f v;
    f32 s;

    if (p != NULL) {
        q = p->unk8;
        if (q != NULL) {
            s = t * 3.0f;
            while (s > 1.0f) {
                s -= 1.0f;
            }
            RR_vec3Scale(dir, &v, s * 0.4f);
            RR_vec3Add(pos, &v, &q->pos);
            RR_vec3Zero(&q->vel);
            q->unk1C = s;
            q->unk20 = 1.0f;
            q = q->next;
            if (q != NULL) {
                s = t * 3.0f + 0.33f;
                while (s > 1.0f) {
                    s -= 1.0f;
                }
                RR_vec3Scale(dir, &v, s * 0.4f);
                RR_vec3Add(pos, &v, &q->pos);
                RR_vec3Zero(&q->vel);
                v.x = 0.1f - RR_randF(0.2f);
                v.y = 0.1f - RR_randF(0.2f);
                v.z = 0.1f - RR_randF(0.2f);
                RR_vec3Add(&q->pos, &v, &q->pos);
                q->unk20 = 1.0f;
                q->unk1C = RR_clampF(s - 0.125f + RR_randF(0.25f), 0.0f, 1.0f);
                q = q->next;
                if (q != NULL) {
                    s = t * 3.0f + 0.66f;
                    while (s > 1.0f) {
                        s -= 1.0f;
                    }
                    RR_vec3Scale(dir, &v, s * 0.4f);
                    RR_vec3Add(pos, &v, &q->pos);
                    RR_vec3Zero(&q->vel);
                    v.x = 0.05f - RR_randF(0.1f);
                    v.y = 0.05f - RR_randF(0.1f);
                    v.z = 0.05f - RR_randF(0.1f);
                    RR_vec3Add(&q->pos, &v, &q->pos);
                    q->unk20 = 1.0f;
                    q->unk1C = RR_clampF(s - 0.1f + RR_randF(0.2f), 0.0f, 1.0f);
                }
            }
        }
    }
}

// Hides an effect's particles.
void func_80065240(PoolF *p) {
    PoolG *q;

    if (p != NULL) {
        for (q = p->unk8; q != NULL; q = q->next) {
            q->unk0 = 0;
        }
    }
}

// Moves the weapon's body along with the current attack move.
void func_8006526C(Bike *k) {
    Body *w = &k->attack.weapon;
    s32 straight = 0;
    f32 reach = 0.3f;
    f32 tip = 0.0f;
    f32 t;
    f32 angle;
    Vec3f blow;
    Vec3f v;
    Vec3f z;
    Vec3f y;
    Vec3f z_next;
    Vec3f y_next;

    if (k->unk568->unk18 != k->unk568->unk14) {
        if (k->unk534) {
            RR_vec3Copy(&k->attack.weapon.pos, &k->attack.prev_pos);
        }
        RR_vec3Copy(&k->unk568->reach, &blow);
        blow.y *= k->unk54C;
        t = k->unk558 - k->unk568->unk14;
        t = RR_clampF(t / (k->unk568->unk18 - k->unk568->unk14), 0.0f, 1.0f);
        if (k->attack.move >= 22 && k->attack.move <= 23) {
            tip = t * 0.6f + 0.15f;
            reach += 0.18f;
        } else if (k->attack.move >= 18 && k->attack.move <= 19) {
            tip = t * 0.2f + 0.55f;
            reach += 0.15f;
        } else if (k->attack.move >= 20 && k->attack.move <= 21) {
            tip = t * 0.15f + 0.35f;
            reach += 0.15f;
        }
        if (k->kind == 1 && k->attack.move == 8) {
            reach += t * 0.1f + 0.15f;
            straight = 1;
        }
        if (k->unk534) {
            RR_vec3Transform(&blow, &k->body.axis_x, &k->body.axis_y, &k->body.axis_z, &w->pos);
            RR_vec3Scale(&k->unk53C, &v, reach);
            RR_vec3Add(&v, &w->pos, &w->pos);
            RR_vec3Add(&k->body.pos, &w->pos, &w->pos);
            if (k->attack.move >= 22 && k->attack.move <= 23) {
                RR_vec3Scale(&k->unk53C, &v, tip);
                RR_vec3Add(&v, &w->pos, &v);
                func_80064EF0(k->unk538, &v, t);
            } else if ((k->attack.move >= 20 && k->attack.move <= 21) || k->attack.move == 18 || k->attack.move == 19) {
                RR_vec3Scale(&k->unk53C, &v, tip);
                RR_vec3Add(&v, &w->pos, &v);
                func_80064F4C(k->unk538, &v, &k->unk53C, t);
            }
        } else {
            RR_vec3Copy(&k->body.pos, &w->pos);
            RR_vec3Copy(&w->pos, &k->attack.prev_pos);
        }
        v.x = 0.0f;
        v.y = 1.0f;
        v.z = 0.0f;
        v.y *= k->unk54C;
        angle = k->unk568->unk30 + t * (k->unk568->unk34 - k->unk568->unk30);
        angle *= k->unk54C;
        RR_vec3RotateZ(&v, &v, angle);
        RR_vec3Copy(&k->body.axis_z_next, &z_next);
        z_next.z += 1.0f;
        RR_vec3Normalize(&z_next);
        RR_vec3Cross(&z_next, &k->body.axis_x_next, &y_next);
        RR_vec3Transform(&v, &k->body.axis_x_next, &y_next, &z_next, &k->unk53C);
        RR_vec3Transform(&blow, &k->body.axis_x_next, &y_next, &z_next, &w->pos_next);
        RR_vec3Scale(&k->unk53C, &v, reach);
        RR_vec3Add(&v, &w->pos_next, &w->pos_next);
        RR_vec3Add(&k->body.pos_next, &w->pos_next, &w->pos_next);
        if (!k->unk534) {
            k->unk534 = 1;
        }
        RR_vec3Scale(&k->unk53C, &w->vel_next, k->unk548);
        RR_vec3Add(&w->vel_next, &k->body.vel_next, &w->vel_next);
        RR_vec3Copy(&k->body.ang_vel_next, &w->ang_vel_next);
        RR_vec3Copy(&k->body.axis_z, &z);
        z.z += 1.0f;
        RR_vec3Normalize(&z);
        RR_vec3Cross(&z, &k->body.axis_x, &y);
        RR_vec3Copy(&k->body.axis_x, &w->axis_x);
        RR_vec3Scale(&z, &w->axis_z, k->unk54C);
        RR_vec3Scale(&y, &w->axis_y, k->unk54C);
        if (!straight) {
            RR_vec3RotateAxis(&w->axis_y, &w->axis_y, &w->axis_z, k->unk54C * angle);
            RR_vec3RotateAxis(&w->axis_x, &w->axis_x, &w->axis_z, k->unk54C * angle);
        }
        RR_vec3Copy(&k->body.axis_x_next, &w->axis_x_next);
        RR_vec3Scale(&y_next, &w->axis_y_next, k->unk54C);
        RR_vec3Scale(&z_next, &w->axis_z_next, k->unk54C);
        if (!straight) {
            RR_vec3RotateAxis(&w->axis_y_next, &w->axis_y_next, &w->axis_z_next, k->unk54C * angle);
            RR_vec3RotateAxis(&w->axis_x_next, &w->axis_x_next, &w->axis_z_next, k->unk54C * angle);
        }
        RR_bodyStepDelta(w);
        RR_vec3Zero(&w->impulse);
    }
}

// Sets up the weapon's body for a move: mass, inertia and up to three spheres along it.
void RR_weaponBodySetup(Bike *k, s32 weapon, s32 move) {
    Body *w = &k->attack.weapon;

    switch (weapon) {
    case 1:
        w->params.mass = 20.0f;
        w->params.unk4 = D_800A5584[k->kind][move].unk38;
        w->params.unk8 = D_800A5584[k->kind][move].unk38 + 0.7f;
        w->params.inertia.x = 14.0f;
        w->params.inertia.y = 14.0f;
        w->params.inertia.z = 14.0f;
        w->params.inv_inertia.x = 1.0f / 14.0f;
        w->params.inv_inertia.y = 1.0f / 14.0f;
        w->params.inv_inertia.z = 1.0f / 14.0f;
        w->params.spheres.count = 2;
        w->params.spheres.p[0].x = 0.0f;
        w->params.spheres.p[0].y = -0.4f;
        w->params.spheres.p[0].z = 0.0f;
        w->params.spheres.r[0] = 0.3f;
        w->params.spheres.p[1].x = 0.0f;
        w->params.spheres.p[1].y = 0.0f;
        w->params.spheres.p[1].z = 0.0f;
        w->params.spheres.r[1] = D_800A5584[k->kind][move].unk38;
        break;
    case 2:
    case 3:
    case 6:
    case 8:
    case 10:
    case 12:
    default:
        w->params.mass = 60.0f;
        w->params.unk4 = D_800A5584[k->kind][move].unk38;
        w->params.unk8 = D_800A5584[k->kind][move].unk38 + 0.75f;
        w->params.inertia.x = 42.0f;
        w->params.inertia.y = 42.0f;
        w->params.inertia.z = 42.0f;
        w->params.inv_inertia.x = 1.0f / 42.0f;
        w->params.inv_inertia.y = 1.0f / 42.0f;
        w->params.inv_inertia.z = 1.0f / 42.0f;
        w->params.spheres.count = 3;
        w->params.spheres.p[0].x = 0.0f;
        w->params.spheres.p[0].y = -0.4f;
        w->params.spheres.p[0].z = 0.0f;
        w->params.spheres.r[0] = 0.3f;
        w->params.spheres.p[1].x = 0.0f;
        w->params.spheres.p[1].y = 0.0f;
        w->params.spheres.p[1].z = 0.0f;
        w->params.spheres.r[1] = D_800A5584[k->kind][move].unk38;
        w->params.spheres.p[2].x = 0.0f;
        w->params.spheres.p[2].y = 0.5f;
        w->params.spheres.p[2].z = 0.0f;
        w->params.spheres.r[2] = 0.25f;
        break;
    case 4:
    case 5:
    case 13:
    case 14:
        w->params.mass = 60.0f;
        w->params.unk4 = D_800A5584[k->kind][move].unk38;
        w->params.unk8 = D_800A5584[k->kind][move].unk38 + 0.9f;
        w->params.inertia.x = 42.0f;
        w->params.inertia.y = 42.0f;
        w->params.inertia.z = 42.0f;
        w->params.inv_inertia.x = 1.0f / 42.0f;
        w->params.inv_inertia.y = 1.0f / 42.0f;
        w->params.inv_inertia.z = 1.0f / 42.0f;
        w->params.spheres.count = 3;
        w->params.spheres.p[0].x = 0.0f;
        w->params.spheres.p[0].y = -0.4f;
        w->params.spheres.p[0].z = 0.0f;
        w->params.spheres.r[0] = 0.3f;
        w->params.spheres.p[1].x = 0.0f;
        w->params.spheres.p[1].y = 0.0f;
        w->params.spheres.p[1].z = 0.0f;
        w->params.spheres.r[1] = D_800A5584[k->kind][move].unk38;
        w->params.spheres.p[2].x = 0.0f;
        w->params.spheres.p[2].y = 0.6f;
        w->params.spheres.p[2].z = 0.0f;
        w->params.spheres.r[2] = 0.3f;
        break;
    case 11:
        w->params.mass = 60.0f;
        w->params.unk4 = D_800A5584[k->kind][move].unk38;
        w->params.unk8 = D_800A5584[k->kind][move].unk38 + 0.5f;
        w->params.inertia.x = 42.0f;
        w->params.inertia.y = 42.0f;
        w->params.inertia.z = 42.0f;
        w->params.inv_inertia.x = 1.0f / 42.0f;
        w->params.inv_inertia.y = 1.0f / 42.0f;
        w->params.inv_inertia.z = 1.0f / 42.0f;
        w->params.spheres.count = 3;
        w->params.spheres.p[0].x = 0.0f;
        w->params.spheres.p[0].y = -0.4f;
        w->params.spheres.p[0].z = 0.0f;
        w->params.spheres.r[0] = 0.3f;
        w->params.spheres.p[1].x = 0.0f;
        w->params.spheres.p[1].y = 0.0f;
        w->params.spheres.p[1].z = 0.0f;
        w->params.spheres.r[1] = D_800A5584[k->kind][move].unk38;
        w->params.spheres.p[2].x = 0.0f;
        w->params.spheres.p[2].y = 0.3f;
        w->params.spheres.p[2].z = 0.0f;
        w->params.spheres.r[2] = 0.2f;
        break;
    case 7:
    case 9:
        w->params.mass = 40.0f;
        w->params.unk4 = D_800A5584[k->kind][move].unk38;
        w->params.unk8 = D_800A5584[k->kind][move].unk38 + 1.1f;
        w->params.inertia.x = 28.0f;
        w->params.inertia.y = 28.0f;
        w->params.inertia.z = 28.0f;
        w->params.inv_inertia.x = 1.0f / 28.0f;
        w->params.inv_inertia.y = 1.0f / 28.0f;
        w->params.inv_inertia.z = 1.0f / 28.0f;
        w->params.spheres.count = 3;
        w->params.spheres.p[0].x = 0.0f;
        w->params.spheres.p[0].y = 0.0f;
        w->params.spheres.p[0].z = 0.0f;
        w->params.spheres.r[0] = D_800A5584[k->kind][move].unk38;
        w->params.spheres.p[1].x = 0.0f;
        w->params.spheres.p[1].y = 0.5f;
        w->params.spheres.p[1].z = 0.0f;
        w->params.spheres.r[1] = 0.25f;
        w->params.spheres.p[2].x = 0.0f;
        w->params.spheres.p[2].y = 0.925f;
        w->params.spheres.p[2].z = 0.0f;
        w->params.spheres.r[2] = 0.175f;
        break;
    }
    w->params.unk24 = 7;
    w->params.unk28 = 0.0f;
    RR_vec3Copy(&k->body.pos, &k->attack.prev_pos);
    RR_vec3Copy(&k->body.pos, &w->pos);
    RR_vec3Copy(&k->body.pos_next, &w->pos_next);
    RR_vec3Copy(&k->body.vel_next, &w->vel_next);
    RR_vec3Copy(&k->body.ang_vel_next, &w->ang_vel_next);
    RR_vec3Copy(&k->body.axis_x, &w->axis_x);
    RR_vec3Copy(&k->body.axis_y, &w->axis_y);
    RR_vec3Copy(&k->body.axis_z, &w->axis_z);
    RR_vec3Copy(&k->body.axis_x_next, &w->axis_x_next);
    RR_vec3Copy(&k->body.axis_y_next, &w->axis_y_next);
    RR_vec3Copy(&k->body.axis_z_next, &w->axis_z_next);
    w->flags = 0;
}

// The push a blow gives the body it hits, from the weapon's direction and power. Returns its size.
f32 func_80065E98(Bike *k, Body *a, Body *b, Hit *h) {
    Vec3f push;
    Vec3f pos;
    Vec3f arm;
    Vec3f turn;
    Vec3f side;
    f32 f;

    RR_vec3Lerp(&b->pos, &b->pos_next, &pos, h->t);
    f = b->params.mass * 20.0f < k->attack.push ? b->params.mass * 20.0f : k->attack.push;
    if (k->unk5D4 != 0) {
        if (k->unk5D4 == 1 || D_8009F5C0) {
            f *= 3.0f;
        } else if (k->unk5D4 == 2 || D_8009F5C2) {
            f *= 6.0f;
        }
    }
    switch (k->attack.move) {
    case 3:
    case 7:
    case 10:
    case 11:
    case 12:
    case 13:
        RR_vec3Scale(&k->body.axis_x, &side, 1.7f);
        break;
    case 4:
    case 8:
        RR_vec3Scale(&k->body.axis_x, &side, -1.7f);
        break;
    default:
        RR_vec3Zero(&side);
        break;
    }
    RR_vec3Add(&k->unk53C, &side, &push);
    RR_vec3Normalize(&push);
    RR_vec3Scale(&push, &push, f);
    RR_vec3AddMaxLength(&b->impulse, &push, &b->impulse);
    RR_vec3Sub(&h->pos, &pos, &arm);
    RR_vec3Cross(&arm, &push, &turn);
    RR_vec3AddMaxLength(&turn, &b->ang_impulse, &b->ang_impulse);
    return f;
}
