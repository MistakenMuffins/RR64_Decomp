// Collisions between racers, props and vehicles (0x8005F570 - 0x800635B0). Everything that can be
// hit is filed into two sets of squares each frame (CollideNode); whatever shares a square is tested
// by a handler for the two types, from the table s_collide_handlers[type][type].
#include "common.h"
#include "bike.h"
#include "link.h"
#include "model.h"
#include "obj.h"
#include "pad.h"
#include "race.h"
#include "racer.h"
#include "road.h"
#include "scenery.h"
#include "sfx.h"

// A square of a grid and what is in it (0x10 bytes).
typedef struct CollideCell {
    s32 cell;               // the track grid's cell (static grid only)
    s32 x;
    s32 y;
    CollideNode *head;
} CollideCell;

// A wall. The coordinates are in quarters, heights in eighths; their order depends on the kind.
typedef struct Wall {
    f32 thickness;               // thickness (kind 1)
    union {
        struct { s16 x0, y0, x1, y1, z0, z1, h; } edge;     // kind 0: a sheet, the bottom may slope
        struct { s16 x0, y0, x1, y1, z, h; } box;           // kind 1
        struct { s16 x0, y0, z0, x1, y1, z1, x2, y2, z2; } tri;     // kind 2
    } u;
    s16 kind;               // 0x16
} Wall;

// The walls of one 8 x 8 sub-square, one list per kind. Each list holds offsets that count back
// from themselves to a Wall; the lists' own offsets are from here.
typedef struct WallList {
    s16 count[3];
    s16 lists[3];
} WallList;

extern Racer g_racers[];
extern u16 g_damage_x2_all;
extern u16 g_damage_x4_all;
extern s32 g_cop_picture;      // which cop picture (1 or 2), 0 = pick one
extern s32 s_moving_cell_count;      // squares used in s_moving_cells
extern s32 s_static_cell_count;      // and in s_static_cells
extern f32 s_jam_push_forward;
extern f32 s_jam_push_up;
extern f32 s_jam_pitch;
extern f32 s_bump_min_impulse;      // weakest hit that counts between racers
extern f32 s_attack_impulse_scale;
extern void (*s_collide_handlers[][8])(void *a, void *b);
extern CollideCell s_moving_cells[];
extern CollideCell s_static_cells[];
extern DfSub s_pickup_size;    // for the ones that set off a rider event: 4 across, 12 high

f32 RR_vec3Distance(Vec3f *a, Vec3f *b);
void RR_quatRotate(Vec4f *q, Vec3f *v, Vec3f *out);
void RR_instListFreeHead(Inst **list);
void RR_vec3AddMaxLength(Vec3f *a, Vec3f *b, Vec3f *out);
s32 RR_riderAddWeapon(Rider *r, s32 n);
void RR_riderImpulsesToBike(Rider *r, Bike *k);
void RR_bikeWheelStartSlide(BikeWheel *p);
s32 RR_bodyNearBody(Body *a, Body *b, f32 d);
s32 RR_bikeNearBike(Body *a, Body *b, Vec3f *n, f32 d);
s32 RR_bikeNearRider(Body *a, Body *b, Vec3f *n, f32 d);
s32 RR_bikeNearProp(Body *a, Prop *p, Vec3f *n, f32 d);
s32 RR_bodyFindHit(Body *a, Body *b, Hit *h);
f32 RR_bodyHitBody(Body *a, Body *b);
f32 RR_bikeHitProp(Bike *bk, Prop *p);
f32 RR_bodyPairImpulse(Body *a, Body *b, Hit *h);
f32 RR_bodyHitPost(Body *a, Vec3f *p, f32 r, f32 hgt, f32 k);
f32 RR_bikeHitPost(Bike *bk, Vec3f *p, f32 r, f32 hgt, f32 k);
s32 RR_riderTouchPickup(Rider *rd, Vec3f *p, f32 r, f32 h, s32 event);
f32 RR_bodyHitWall(Body *a, Vec3f *v0, Vec3f *v1, f32 hgt);
f32 RR_bikeHitWall(Bike *bk, Vec3f *v0, Vec3f *v1, f32 hgt);
f32 RR_bodyHitTri(Body *a, Vec3f *v0, Vec3f *v1, Vec3f *v2);
f32 RR_bodyHitBox(Body *a, Vec3f *v0, Vec3f *v1, f32 hgt, f32 k);
f32 RR_bikeHitWallBox(Bike *bk, Vec3f *v0, Vec3f *v1, f32 hgt, f32 k);
f32 RR_bikeHitBox(Bike *bk, Vec3f *v0, Vec3f *v1, f32 hgt, f32 k);
f32 RR_bodyHitVehicle(Body *a, Traffic *v, Vec3f *v0, Vec3f *v1, f32 hgt, f32 k);
f32 RR_bikeHitVehicle(Bike *bk, Traffic *v, Vec3f *v0, Vec3f *v1, f32 hgt, f32 k);
f32 RR_bikeHitBody(Bike *bk, Body *b);
void RR_grudgeBump(Racer *a, Racer *b);
void RR_grudgeHit(Racer *a, Racer *b);
void RR_grudgeKnockout(Racer *a, Racer *b);
void RR_sfxWeaponGet(s32 kind, Rider *r);
void RR_sfxRiderStruck(Rider *a, Rider *r);
void RR_sfxPropStruck(Rider *r, Prop *p);
s32 RR_sfxBikeStruck(Rider *r, Bike *k);
void RR_sfxRiderImpact(Rider *r, f32 hit);
void RR_sfxBikesBump(Bike *a, Bike *b, f32 hit);
s32 RR_sfxWheelJam(Bike *a, Bike *b);
void RR_sfxCowHit(Bike *k, f32 hit);
void RR_sfxHorseHit(Bike *k, f32 hit);
s32 RR_sfxCrashWall(Bike *k, f32 hit);
s32 RR_sfxCrashScenery(Bike *k, f32 hit);
s32 RR_sfxBikeHitProp(Bike *k, Prop *p, f32 hit);
void RR_racerEventRaise(RacerEvents *e, s32 event, s32 n);
void RR_racerEventAdd(RacerEvents *e, s32 event, char *name, s32 kind);
void RR_scoreKnockout(Racer *a, Racer *b);
void RR_tagPass(Racer *a, Racer *b);
void RR_scorePedHit(Racer *r);
f32 RR_attackPushBody(Rider *r, Body *a, Body *b, Hit *h);
void RR_racersDraft(Racer *a, Racer *b, Vec3f *n, f32 d);
void RR_racersRepel(Racer *a, Racer *b, Vec3f *n, f32 d);
void RR_playersRepel(Racer *a, Racer *b, Vec3f *n, f32 d);
void RR_racerRunOverProp(Racer *r, Prop *p);
void RR_attackHitRacer(Racer *a, Racer *b, f32 hit);
void RR_racerRamRider(Racer *a, Racer *b, f32 hit);
void RR_racerNoteBump(Racer *a, Racer *b, f32 hit);
void RR_racerNoteBikeBlow(Racer *a, Racer *b, f32 hit);
void RR_collideStaticRun(void);

void RR_collideNone(void *a, void *b) {
}

// a jams the front wheel of b's bike (RACER_EVENT_JAMMED).
void RR_racerJamWheel(Racer *a, Racer *b) {
    Bike *k = b->bike;
    Rider *r = a->rider;
    Body *body = &k->body;
    Vec3f v;
    f32 s;

    RR_racerEventAdd(&a->events, RACER_EVENT_JAMMED, b->name, 0);
    RR_racerEventAdd(&b->events, RACER_EVENT_WAS_JAMMED, a->name, 0);
    k->wheel[WHEEL_FRONT].jammed = 1;
    k->wheel[WHEEL_FRONT].jam_timer = 0.0f;
    k->wheel[WHEEL_FRONT].omega = 0.0f;
    if (k->wheel[WHEEL_FRONT].state == WHEEL_STATE_ROLLING) {
        RR_bikeWheelStartSlide(&k->wheel[WHEEL_FRONT]);
    }
    k->wheel[WHEEL_REAR].new_state = WHEEL_STATE_AIR;
    if (k->state == BIKE_STATE_RIDING) {
        if (r->power_up == POWER_UP_DOUBLE_DAMAGE || g_damage_x2_all) {
            s = 1.25f;
        } else if (r->power_up == POWER_UP_QUAD_DAMAGE || g_damage_x4_all) {
            s = 1.5f;
        } else {
            s = 1.0f;
        }
        RR_vec3Scale(&k->forward_axis, &v, s * s_jam_push_forward * body->params.mass * body->speed);
        RR_vec3AddMaxLength(&body->impulse, &v, &body->impulse);
        RR_vec3Scale(&k->normal_axis, &v, s * s_jam_push_up * body->params.mass * body->speed);
        RR_vec3AddMaxLength(&body->impulse, &v, &body->impulse);
        RR_vec3Scale(&k->side_axis, &v, s * s_jam_pitch * body->params.mass * body->speed);
        RR_vec3AddMaxLength(&body->ang_impulse, &v, &body->ang_impulse);
        RR_sfxWheelJam(a->bike, k);
        g_rumble[k->racer->view] = 10;
    }
    b->rider->blame.time = 2.0f;
    b->rider->blame.racer = NULL;
    b->rider->blame.chain = 0;
    b->bike->blame.time = 2.0f;
    b->bike->blame.racer = NULL;
    b->bike->blame.chain = 0;
}

void RR_collideBikeBike(Bike *a, Bike *b) {
    Vec3f n;
    Vec3f old_a;
    Vec3f old_b;
    Vec3f da;
    Vec3f db;
    f32 d;
    f32 hit;

    RR_vec3Sub(&a->body.pos, &b->body.pos, &n);
    d = RR_vec3Normalize(&n);
    if (g_player_count >= 2 && !a->racer->is_cpu && !b->racer->is_cpu) {
        if (d < 75.0f) {
            RR_playersRepel(a->racer, b->racer, &n, d);
        }
    } else if (d < 50.0f) {
        RR_racersRepel(a->racer, b->racer, &n, d);
    }
    if (d < 25.0f) {
        RR_racersDraft(a->racer, b->racer, &n, d);
    }
    if (RR_bikeNearBike(&a->body, &b->body, &n, d)) {
        if (b->tumbling && !a->tumbling) {
            hit = RR_bikeHitBody(a, &b->body);
        } else if (a->tumbling && !b->tumbling) {
            hit = RR_bikeHitBody(b, &a->body);
        } else {
            RR_vec3Copy(&a->body.impulse, &old_a);
            RR_vec3Copy(&b->body.impulse, &old_b);
            hit = RR_bodyHitBody(&a->body, &b->body);
            RR_vec3Sub(&old_a, &a->body.impulse, &da);
            RR_vec3Sub(&old_b, &b->body.impulse, &db);
            RR_vec3Add(&a->hit_impulse, &da, &a->hit_impulse);
            RR_vec3Add(&b->hit_impulse, &db, &b->hit_impulse);
        }
        if (hit > s_bump_min_impulse) {
            RR_grudgeBump(a->racer, b->racer);
            RR_racerNoteBump(a->racer, b->racer, hit);
            RR_racerNoteBump(b->racer, a->racer, hit);
            RR_sfxBikesBump(a, b, hit);
        }
    }
}

void RR_collideBikeRider(Bike *k, Rider *r) {
    Hit h;
    Vec3f n;
    f32 d;
    f32 hit;
    Bike *self = k;

    if (r->bike != k || !r->on_bike) {
        RR_vec3Sub(&k->body.pos, &r->body.pos, &n);
        d = RR_vec3Normalize(&n);
        if (RR_bikeNearRider(&k->body, &r->body, &n, d)) {
            hit = RR_bikeHitBody(k, &r->body);
            if (k->state != BIKE_STATE_AIRBORNE && k->state != BIKE_STATE_WHEELIE) {
                hit = 0.0f;
            }
            if (hit > 40.0f) {
                RR_racerRamRider(k->racer, r->racer, hit);
                if (hit > s_bump_min_impulse) {
                    RR_racerNoteBump(r->racer, k->racer, hit);
                }
                if (!r->on_bike) {
                    RR_tagPass(k->racer, r->racer);
                }
            }
        }
    }
    if (r->bike != self && r->blow_live && !r->has_hit) {
        if (r->move->id == ATTACK_MOVE_KICK_TAP) {
            d = RR_vec3Distance(&r->attack.weapon.pos, &k->body.pos);
            if (RR_bodyNearBody(&r->attack.weapon, &k->body, d) && RR_bodyFindHit(&r->attack.weapon, &k->body, &h)) {
                hit = RR_bodyPairImpulse(&r->attack.weapon, &k->body, &h);
                hit += RR_attackPushBody(r, &r->attack.weapon, &k->body, &h);
                RR_racerNoteBikeBlow(r->racer, k->racer, hit);
                r->has_hit = 1;
                RR_sfxBikeStruck(r, k);
                g_rumble[k->racer->view] = 10;
            }
        } else if (r->move->jams_wheel) {
            d = RR_vec3Distance(&r->attack.weapon.pos, &k->body.pos);
            if (RR_bodyNearBody(&r->attack.weapon, &k->body, d) && RR_bodyFindHit(&r->attack.weapon, &k->body, &h)) {
                if (h.j == 1) {
                    RR_racerJamWheel(r->racer, k->racer);
                    r->has_hit = 1;
                    r->bike->weapon_count[r->weapon]--;
                    while (r->bike->weapon_count[r->weapon_selected] == 0) {
                        r->weapon_selected++;
                        if (r->weapon_selected >= (u32)WEAPON_COUNT) {
                            r->weapon_selected = WEAPON_HANDS;
                            break;
                        }
                    }
                }
            }
        }
    }
}

// A racer's blow lands on a prop.
void RR_attackHitProp(Racer *r, Prop *p, f32 hit) {
    p->new_state = PROP_STATE_DOWN;
    if (hit > 0.0f && p->health > 0.0f) {
        RR_racerEventAdd(&r->events, RACER_EVENT_PED_HIT, r->name, r->rider->weapon);
        RR_scorePedHit(r);
        p->health = 0.0f;
    }
}

// A racer runs a prop over.
void RR_racerRunOverProp(Racer *r, Prop *p) {
    if (p->health > 0.0f) {
        RR_racerEventAdd(&r->events, RACER_EVENT_PED_RUN_OVER, r->name, 0);
        RR_scorePedHit(r);
        p->health = 0.0f;
        p->new_state = PROP_STATE_DOWN;
    }
}

void RR_collideBikeProp(Bike *k, Prop *p) {
    Vec3f n;
    f32 d;
    f32 hit;

    RR_vec3Sub(&k->body.pos, &p->body.pos, &n);
    n.z = 0.0f;
    d = RR_vec3Normalize(&n);
    if (RR_bikeNearProp(&k->body, p, &n, d)) {
        if (p->state == PROP_STATE_STANDING || p->state == PROP_STATE_WALKING) {
            hit = RR_bikeHitProp(k, p);
            if (hit > 0.0f) {
                RR_sfxBikeHitProp(k, p, hit);
                g_rumble[k->racer->view] = 10;
            }
        } else {
            hit = RR_bikeHitBody(k, &p->body);
        }
        if (k->tumbling) {
            if (hit > p->body.params.mass) {
                RR_racerRunOverProp(k->blame.racer, p);
            }
        } else if (hit > p->body.params.mass) {
            RR_racerRunOverProp(k->racer, p);
        }
    }
}

void RR_collideBikeTraffic(Bike *k, Traffic *v) {
    Vec3f v0;
    Vec3f v1;
    f32 hit;

    v0.x = v->body.pos.x - v->width * 0.5f * v->body.axis_y.x - v->length * 0.5f * v->body.axis_x.x;
    v0.y = v->body.pos.y - v->width * 0.5f * v->body.axis_y.y - v->length * 0.5f * v->body.axis_x.y;
    v0.z = v->body.pos.z;
    v1.x = v->body.pos.x - v->width * 0.5f * v->body.axis_y.x + v->length * 0.5f * v->body.axis_x.x;
    v1.y = v->body.pos.y - v->width * 0.5f * v->body.axis_y.y + v->length * 0.5f * v->body.axis_x.y;
    v1.z = v->body.pos.z;
    hit = RR_bikeHitVehicle(k, v, &v0, &v1, v->height, v->width);
    if (hit > 100.0f) {
        k->hit_hard = 1;
        RR_sfxCrash(k, hit);
        g_rumble[k->racer->view] = 10;
    }
}

void RR_collideRiderTraffic(Rider *r, Traffic *v) {
    Vec3f v0;
    Vec3f v1;
    f32 width = v->width;
    f32 height;
    f32 w = width * 0.5f;
    f32 l = v->length * 0.5f;
    f32 hit;

    v0.x = v->body.pos.x - w * v->body.axis_y.x - l * v->body.axis_x.x;
    v0.y = v->body.pos.y - w * v->body.axis_y.y - l * v->body.axis_x.y;
    v0.z = v->body.pos.z;
    v1.x = v->body.pos.x - w * v->body.axis_y.x + l * v->body.axis_x.x;
    v1.y = v->body.pos.y - w * v->body.axis_y.y + l * v->body.axis_x.y;
    v1.z = v->body.pos.z;
    height = v->height;
    hit = RR_bodyHitVehicle(&r->body, v, &v0, &v1, height, width);
    if (!r->on_bike && hit > 100.0f) {
        RR_racerEventAdd(&r->racer->events, RACER_EVENT_ROADKILL, r->racer->name, v->kind);
        RR_sfxRiderImpact(r, hit);
    }
    if (r->blow_live && !r->has_hit) {
        if (RR_bodyHitVehicle(&r->attack.weapon, v, &v0, &v1, height, width) != 0.0f) {
            RR_racerEventAdd(&r->racer->events, RACER_EVENT_HIT_VEHICLE, r->racer->name, v->kind);
            r->has_hit = 1;
        }
    }
}

void RR_collidePropTraffic(Prop *p, Traffic *v) {
    Vec3f v0;
    Vec3f v1;
    f32 hit;

    v0.x = v->body.pos.x - v->width * 0.5f * v->body.axis_y.x - v->length * 0.5f * v->body.axis_x.x;
    v0.y = v->body.pos.y - v->width * 0.5f * v->body.axis_y.y - v->length * 0.5f * v->body.axis_x.y;
    v0.z = v->body.pos.z;
    v1.x = v->body.pos.x - v->width * 0.5f * v->body.axis_y.x + v->length * 0.5f * v->body.axis_x.x;
    v1.y = v->body.pos.y - v->width * 0.5f * v->body.axis_y.y + v->length * 0.5f * v->body.axis_x.y;
    v1.z = v->body.pos.z;
    hit = RR_bodyHitVehicle(&p->body, v, &v0, &v1, v->height, v->width);
    if (hit > 0.0f && hit > p->body.params.mass) {
        p->health = 0.0f;
        p->new_state = PROP_STATE_DOWN;
    }
}

// a takes weapon n from b.
void RR_riderTakeWeapon(Rider *a, Rider *b, s32 n) {
    RR_riderAddWeapon(a, n);
    RR_sfxWeaponGet(WEAPON_GET_STOLEN, a);
    a->has_hit = 1;
    b->bike->weapon_count[n]--;
    while (b->bike->weapon_count[b->weapon_selected] == 0) {
        b->weapon_selected++;
        if (b->weapon_selected >= (u32)WEAPON_COUNT) {
            b->weapon_selected = WEAPON_HANDS;
            break;
        }
    }
    b->has_hit = 1;
    RR_racerEventAdd(&a->racer->events, RACER_EVENT_STOLE_WEAPON, b->racer->name, n);
    RR_racerEventAdd(&b->racer->events, RACER_EVENT_LOST_WEAPON, a->racer->name, n);
}

// The parameters are copied first and used once more themselves; the ROM's address reuse shows the two apart.
void RR_collideRiderRider(Rider *first, Rider *second) {
    Rider *a = first;
    Rider *b = second;
    Hit h;
    f32 d;
    f32 hit;
    f32 s;

    d = RR_vec3Distance(&first->body.pos, &second->body.pos);
    if (d < a->nearest_dist) {
        a->next_nearest_dist = a->nearest_dist;
        a->nearest_dist = d;
        a->next_nearest = a->nearest;
        a->nearest = b->racer;
    } else if (d < a->next_nearest_dist) {
        a->next_nearest_dist = d;
        a->next_nearest = b->racer;
    }
    if (d < b->nearest_dist) {
        b->next_nearest_dist = b->nearest_dist;
        b->nearest_dist = d;
        b->next_nearest = b->nearest;
        b->nearest = a->racer;
    } else if (d < b->next_nearest_dist) {
        b->next_nearest_dist = d;
        b->next_nearest = a->racer;
    }
    if (RR_bodyNearBody(&a->body, &b->body, d)) {
        a->body.params.mass *= 0.25f;
        b->body.params.mass *= 0.25f;
        hit = RR_bodyHitBody(&a->body, &b->body);
        if (hit > 0.0f) {
            if (hit > s_bump_min_impulse) {
                RR_racerNoteBump(a->racer, b->racer, hit);
                RR_racerNoteBump(b->racer, a->racer, hit);
            }
            RR_racerRamRider(a->racer, b->racer, 0.0f);
            RR_racerRamRider(b->racer, a->racer, 0.0f);
        }
        a->body.params.mass *= 4.0f;
        b->body.params.mass *= 4.0f;
    }
    if (a->blow_live && !a->has_hit && b->blow_live && !b->has_hit &&
        (a->weapon_selected == WEAPON_HANDS || b->weapon_selected == WEAPON_HANDS)) {
        d = RR_vec3Distance(&b->attack.weapon.pos, &a->attack.weapon.pos);
        if (RR_bodyNearBody(&b->attack.weapon, &a->attack.weapon, d) && RR_bodyFindHit(&b->attack.weapon, &a->attack.weapon, &h)) {
            if (a->weapon_selected == WEAPON_HANDS &&
                (a->attack.move == ATTACK_MOVE_PUNCH_TAP || a->attack.move == ATTACK_MOVE_PUNCH) &&
                b->attack.move >= ATTACK_MOVE_WEAPON) {
                RR_riderTakeWeapon(a, b, b->weapon);
            } else if (b->weapon_selected == WEAPON_HANDS &&
                       (b->attack.move == ATTACK_MOVE_PUNCH_TAP || b->attack.move == ATTACK_MOVE_PUNCH) &&
                       a->attack.move >= ATTACK_MOVE_WEAPON) {
                RR_riderTakeWeapon(b, a, a->weapon);
            }
        }
    }
    if (a->blow_live && !a->has_hit && a->move->hits_rider) {
        d = RR_vec3Distance(&a->attack.weapon.pos, &b->body.pos);
        if (RR_bodyNearBody(&a->attack.weapon, &b->body, d) && RR_bodyFindHit(&a->attack.weapon, &b->body, &h)) {
            RR_racerRamRider(a->racer, b->racer, s_attack_impulse_scale * RR_bodyPairImpulse(&a->attack.weapon, &b->body, &h));
            RR_attackPushBody(a, &a->attack.weapon, &b->body, &h);
            if (a->power_up == POWER_UP_DOUBLE_DAMAGE || g_damage_x2_all) {
                s = 2.0f;
            } else if (a->power_up == POWER_UP_QUAD_DAMAGE || g_damage_x4_all) {
                s = 4.0f;
            } else {
                s = 1.0f;
            }
            if (g_player_count >= 2 && a->racer->is_cpu && !b->racer->is_cpu) {
                RR_attackHitRacer(a->racer, b->racer, s * 0.75f * a->attack.damage);
            } else {
                RR_attackHitRacer(a->racer, b->racer, s * a->attack.damage);
            }
            a->has_hit = 1;
        }
    }
    if (b->blow_live && !b->has_hit && b->move->hits_rider) {
        d = RR_vec3Distance(&b->attack.weapon.pos, &a->body.pos);
        if (RR_bodyNearBody(&b->attack.weapon, &a->body, d) && RR_bodyFindHit(&b->attack.weapon, &a->body, &h)) {
            RR_racerRamRider(b->racer, a->racer, s_attack_impulse_scale * RR_bodyPairImpulse(&b->attack.weapon, &a->body, &h));
            RR_attackPushBody(b, &b->attack.weapon, &a->body, &h);
            if (b->power_up == POWER_UP_DOUBLE_DAMAGE || g_damage_x2_all) {
                s = 2.0f;
            } else if (b->power_up == POWER_UP_QUAD_DAMAGE || g_damage_x4_all) {
                s = 4.0f;
            } else {
                s = 1.0f;
            }
            if (g_player_count >= 2 && b->racer->is_cpu && !a->racer->is_cpu) {
                RR_attackHitRacer(b->racer, a->racer, s * 0.75f * b->attack.damage);
            } else {
                RR_attackHitRacer(b->racer, a->racer, s * b->attack.damage);
            }
            b->has_hit = 1;
        }
    }
}

void RR_collideRiderProp(Rider *r, Prop *p) {
    Hit h;
    f32 d;

    d = RR_vec3Distance(&r->body.pos, &p->body.pos);
    if (r->blow_live && !r->has_hit && r->move->hits_rider) {
        d = RR_vec3Distance(&r->attack.weapon.pos, &p->body.pos);
        if (RR_bodyNearBody(&r->attack.weapon, &p->body, d) && RR_bodyFindHit(&r->attack.weapon, &p->body, &h)) {
            RR_bodyPairImpulse(&r->attack.weapon, &p->body, &h);
            RR_attackPushBody(r, &r->attack.weapon, &p->body, &h);
            RR_attackHitProp(r->racer, p, r->attack.damage);
            r->has_hit = 1;
            RR_sfxPropStruck(r, p);
        }
    }
    if (RR_bodyNearBody(&r->body, &p->body, d)) {
        if (RR_bodyHitBody(&r->body, &p->body) > p->body.params.mass) {
            RR_racerRunOverProp(r->racer, p);
        }
    }
}

void RR_collidePropProp(Prop *a, Prop *b) {
    f32 d;

    if (a->state != PROP_STATE_STANDING || b->state != PROP_STATE_STANDING) {
        d = RR_vec3Distance(&a->body.pos, &b->body.pos);
        if (RR_bodyNearBody(&a->body, &b->body, d)) {
            RR_bodyHitBody(&a->body, &b->body);
        }
    }
}

void RR_collideRiderBike(Rider *r, Bike *k) {
    RR_collideBikeRider(k, r);
}

void RR_collidePropRider(Prop *p, Rider *r) {
    RR_collideRiderProp(r, p);
}

void RR_collidePropBike(Prop *p, Bike *k) {
    RR_collideBikeProp(k, p);
}

void RR_collideTrafficBike(Traffic *v, Bike *k) {
    RR_collideBikeTraffic(k, v);
}

void RR_collideTrafficRider(Traffic *v, Rider *r) {
    RR_collideRiderTraffic(r, v);
}

void RR_collideTrafficProp(Traffic *v, Prop *p) {
    RR_collidePropTraffic(p, v);
}

void RR_collideGridsReset(void) {
    s_static_cell_count = 0;
    s_moving_cell_count = 0;
}

void RR_collideNodePush(CollideNode **head, CollideNode *n) {
    n->next = *head;
    *head = n;
}

void RR_collideMovingAdd(CollideNode *n, f32 x, f32 y) {
    f32 half = g_world_size * 0.5f;
    s32 gx = (s32)(x + half) >> 3;
    s32 gy = (s32)(y + half) >> 3;
    s32 i;

    for (i = 0; i < s_moving_cell_count; i++) {
        if (s_moving_cells[i].x == gx && s_moving_cells[i].y == gy) {
            RR_collideNodePush(&s_moving_cells[i].head, n);
            break;
        }
    }
    if (i == s_moving_cell_count) {
        s_moving_cells[i].x = gx;
        s_moving_cells[i].y = gy;
        s_moving_cells[i].head = NULL;
        RR_collideNodePush(&s_moving_cells[i].head, n);
        s_moving_cell_count++;
    }
}

void RR_collideStaticAdd(CollideNode *n, f32 x, f32 y) {
    f32 half = (g_grid_width * g_cell_size) >> 1;
    f32 fx = x * 4.0f + half;
    f32 fy = y * 4.0f + half;
    s32 cx = fx / g_cell_size;
    s32 sx = (s32)(fx - cx * g_cell_size) * 8 / g_cell_size;
    s32 cy = fy / g_cell_size;
    s32 sy = (s32)(fy - cy * g_cell_size) * 8 / g_cell_size;
    s32 cell = cx * g_grid_width + cy;
    s32 i;

    for (i = 0; i < s_static_cell_count; i++) {
        if (s_static_cells[i].cell == cell && s_static_cells[i].x == sx && s_static_cells[i].y == sy) {
            RR_collideNodePush(&s_static_cells[i].head, n);
            break;
        }
    }
    if (i == s_static_cell_count) {
        s_static_cells[i].cell = cell;
        s_static_cells[i].x = sx;
        s_static_cells[i].y = sy;
        s_static_cells[i].head = NULL;
        RR_collideNodePush(&s_static_cells[i].head, n);
        s_static_cell_count++;
    }
}

void RR_collideMovingRun(void) {
    s32 i;
    s32 j;
    CollideNode *a;
    CollideNode *b;

    for (i = 0; i < s_moving_cell_count; i++) {
        for (a = s_moving_cells[i].head; a != NULL; a = a->next) {
            for (b = a->next; b != NULL; b = b->next) {
                s_collide_handlers[a->type][b->type](a->owner, b->owner);
            }
        }
        for (j = 0; j < s_moving_cell_count; j++) {
            if (s_moving_cells[j].y == s_moving_cells[i].y && s_moving_cells[j].x + 1 == s_moving_cells[i].x) {
                for (a = s_moving_cells[i].head; a != NULL; a = a->next) {
                    for (b = s_moving_cells[j].head; b != NULL; b = b->next) {
                        s_collide_handlers[a->type][b->type](a->owner, b->owner);
                    }
                }
            }
            if (s_moving_cells[j].y + 1 == s_moving_cells[i].y && s_moving_cells[j].x + 1 >= s_moving_cells[i].x
                && s_moving_cells[j].x - 1 <= s_moving_cells[i].x) {
                for (a = s_moving_cells[i].head; a != NULL; a = a->next) {
                    for (b = s_moving_cells[j].head; b != NULL; b = b->next) {
                        s_collide_handlers[a->type][b->type](a->owner, b->owner);
                    }
                }
            }
        }
    }
}

// a's blow lands on b.
void RR_attackHitRacer(Racer *a, Racer *b, f32 hit) {
    AttackMove *move = a->rider->move;
    Rider *r = b->rider;

    RR_racerEventAdd(&a->events, RACER_EVENT_HIT, b->name, a->rider->weapon);
    if (b->gang == GANG_COPS) {
        RR_racerEventAdd(&a->events, RACER_EVENT_HIT_COP, b->name, a->rider->weapon);
    }
    RR_racerEventAdd(&b->events, RACER_EVENT_WAS_HIT, a->name, a->rider->weapon);
    if (a->gang == GANG_COPS) {
        RR_racerEventAdd(&b->events, RACER_EVENT_HIT_BY_COP, a->name, a->rider->weapon);
    }
    if (!b->is_cpu) {
        g_rumble[b->view] = 15;
    }
    if (b->rider->on_bike && r->health > 0.0f) {
        if (move->stuns) {
            RR_racerEventAdd(&b->events, RACER_EVENT_STUNNED, a->name, a->rider->weapon);
            r->stun_time = hit;
            r->daze_timer = g_frame_dt;
            RR_sfxRiderStruck(a->rider, r);
            hit = 0.0f;
        }
        if (move->blinds) {
            RR_racerEventAdd(&b->events, RACER_EVENT_BLINDED, a->name, a->rider->weapon);
            r->blind_time = hit;
            r->daze_timer = g_frame_dt;
            RR_sfxRiderStruck(a->rider, r);
            hit = 0.0f;
        }
        if (hit < r->max_health) {
            r->health -= hit;
            if (r->health < 0.0f) {
                r->health = 0.0f;
            }
        } else {
            r->health = 0.0f;
        }
        if (r->health == 0.0f) {
            RR_racerEventAdd(&a->events, RACER_EVENT_KO, b->name, a->rider->weapon);
            RR_scoreKnockout(a, b);
            if (b->gang == GANG_COPS) {
                RR_racerEventAdd(&a->events, RACER_EVENT_KO_COP, b->name, a->rider->weapon);
            } else if (b->gang == a->gang) {
                RR_racerEventAdd(&a->events, RACER_EVENT_DOWNED_OWN_GANG, b->name, a->rider->weapon);
            } else {
                RR_racerEventAdd(&a->events, RACER_EVENT_DOWNED_OTHER_GANG, b->name, a->rider->weapon);
            }
            RR_racerEventAdd(&b->events, RACER_EVENT_WAS_KO, a->name, a->rider->weapon);
            RR_grudgeKnockout(a, b);
            if (a->gang == GANG_COPS) {
                RR_racerEventAdd(&b->events, RACER_EVENT_BUSTED, a->name, a->rider->weapon);
                if (b->info->racing) {
                    b->info->busted = 1;
                    b->info->racing = 0;
                    b->race_time += (u32)(g_race.time * 100.0f);
                    if (!b->is_cpu) {
                        g_race.players_left--;
                        if (g_skins[a->skin].is_male) {
                            g_cop_picture = COP_PICTURE_MALE;
                        } else {
                            g_cop_picture = COP_PICTURE_FEMALE;
                        }
                    }
                    g_race.racers_left--;
                    g_race.busted++;
                }
            }
            if (r->blame.time > 0.0f) {
                if (r->blame.last_hitter != a) {
                    RR_racerEventAdd(&r->blame.last_hitter->events, RACER_EVENT_TAG_TEAM, b->name, a->rider->weapon);
                }
            }
            b->bike->blame.racer = a;
            b->bike->blame.chain = 0;
            r->blame.racer = a;
            r->blame.chain = 0;
        } else {
            RR_grudgeHit(a, b);
            b->bike->blame.time = 2.0f;
            b->bike->blame.racer = NULL;
            b->bike->blame.chain = 0;
            r->blame.chain = 0;
            r->blame.time = 2.0f;
            r->blame.racer = NULL;
        }
        b->rider->blame.last_hitter = a;
        b->bike->blame.last_hitter = a;
        if (hit > 0.0f) {
            RR_sfxRiderStruck(a->rider, r);
            g_rumble[b->view] = 10;
        }
    }
}

// a runs into b's rider.
void RR_racerRamRider(Racer *a, Racer *b, f32 hit) {
    Rider *r = b->rider;
    s32 n;

    if (r->on_bike && r->health > 0.0f) {
        if (hit < r->max_health) {
            r->health -= hit * hit * 0.001f;
            if (r->health < 0.0f) {
                r->health = 0.0f;
            }
        } else {
            r->health = 0.0f;
        }
        if (r->health == 0.0f) {
            RR_racerEventAdd(&b->events, RACER_EVENT_WAS_KO, a->name, 0);
            RR_grudgeKnockout(a, b);
            if (b->rider->blame.time > 0.0f) {
                if (b->rider->blame.last_hitter != a) {
                    RR_racerEventAdd(&b->rider->blame.last_hitter->events, RACER_EVENT_TAG_TEAM, b->name, 0);
                }
            }
            b->bike->blame.last_hitter = a;
            b->rider->blame.last_hitter = a;
            if (a->bike->blame.racer != NULL) {
                if (a->bike->blame.racer != a) {
                    RR_racerEventAdd(&a->bike->blame.racer->events, RACER_EVENT_KO, b->name, 0);
                    RR_scoreKnockout(a, b);
                    RR_racerEventAdd(&a->bike->blame.racer->events, RACER_EVENT_CHAIN_KO, b->name, 0);
                    n = a->bike->blame.chain + 1;
                    RR_racerEventRaise(&a->bike->blame.racer->events, RACER_EVENT_CASCADE, n);
                    b->bike->blame.racer = a->bike->blame.racer;
                    b->bike->blame.chain = n;
                    b->rider->blame.racer = a->bike->blame.racer;
                    b->rider->blame.chain = n;
                } else {
                    RR_racerEventAdd(&a->events, RACER_EVENT_KO, b->name, 0);
                    RR_racerEventAdd(&a->events, RACER_EVENT_OUCH, b->name, 0);
                    RR_scoreKnockout(a, b);
                    b->bike->blame.racer = a;
                    b->bike->blame.chain = 0;
                    b->rider->blame.racer = a;
                    b->rider->blame.chain = 0;
                }
            } else {
                RR_racerEventAdd(&a->events, RACER_EVENT_KO, b->name, 0);
                RR_scoreKnockout(a, b);
                b->bike->blame.racer = a;
                b->bike->blame.chain = 0;
                b->rider->blame.racer = a;
                b->rider->blame.chain = 0;
            }
        } else {
            b->rider->blame.last_hitter = a;
            b->bike->blame.last_hitter = a;
            if (a->bike->blame.racer != NULL && a->bike->blame.racer != a && a->bike->blame.racer != b) {
                b->bike->blame.time = 2.0f;
                b->rider->blame.time = 2.0f;
                b->bike->blame.racer = a->bike->blame.racer;
                b->bike->blame.chain = a->bike->blame.chain + 1;
                b->rider->blame.racer = a->bike->blame.racer;
                b->rider->blame.chain = a->bike->blame.chain + 1;
            } else {
                b->rider->blame.time = 2.0f;
                b->rider->blame.racer = NULL;
                b->bike->blame.chain = 0;
                b->rider->blame.chain = 0;
                b->bike->blame.time = 2.0f;
                b->bike->blame.racer = NULL;
            }
        }
    }
}

// a bumps b: notes who is to blame if b crashes soon.
void RR_racerNoteBump(Racer *a, Racer *b, f32 hit) {
    if (b->rider->on_bike && b->rider->health > 0.0f && b->bike->blame.racer == NULL) {
        b->rider->blame.last_hitter = a;
        b->bike->blame.last_hitter = a;
        if (a->bike->blame.racer != NULL) {
            b->bike->blame.time = 2.0f;
            b->rider->blame.time = 2.0f;
            if (a->bike->blame.racer != a && a->bike->blame.racer != b) {
                b->bike->blame.racer = a->bike->blame.racer;
                b->bike->blame.chain = a->bike->blame.chain + 1;
                b->rider->blame.racer = a->bike->blame.racer;
                b->rider->blame.chain = a->bike->blame.chain + 1;
            } else {
                b->bike->blame.racer = a;
                b->bike->blame.chain = 0;
                b->rider->blame.racer = a;
                b->rider->blame.chain = 0;
            }
        } else {
            b->rider->blame.time = 2.0f;
            b->rider->blame.racer = NULL;
            b->rider->blame.chain = 0;
            b->bike->blame.time = 2.0f;
            b->bike->blame.racer = NULL;
            b->bike->blame.chain = 0;
        }
    }
}

void RR_racerNoteBikeBlow(Racer *a, Racer *b, f32 hit) {
    if (b->rider->on_bike && b->rider->health > 0.0f) {
        b->rider->blame.last_hitter = a;
        b->bike->blame.last_hitter = a;
        b->rider->blame.time = 2.0f;
        b->rider->blame.racer = a;
        b->rider->blame.chain = -1;
        b->bike->blame.time = 2.0f;
        b->bike->blame.racer = a;
        b->bike->blame.chain = -1;
    }
}

void RR_nearestRacersReset(void) {
    u32 i;
    Racer *racers = g_racers;
    Rider *r;

    for (i = 0; i < g_racer_count; i++) {
        if (racers[i].active) {
            r = racers[i].rider;
            r->nearest_dist = 10000.0f;
            r->nearest = NULL;
            r->next_nearest_dist = 11000.0f;
            r->next_nearest = NULL;
        }
    }
}

// Everything in the static grid against the placed objects of g_object_insts. One that sets off a rider
// event (RR_riderTouchPickup) does so once and is removed.
void RR_collidePlacedRun(void) {
    Vec3f v0;
    Vec3f v1;
    Inst *inst;
    Inst *next;
    s32 taken;
    DfSub *d;
    CollideNode *n;
    Bike *k;
    Rider *r;
    Prop *prop;
    f32 hgt;
    f32 depth;
    f32 hit;
    f32 x;
    f32 y;
    s32 cx;
    s32 cy;
    s32 cell;
    s32 i;

    inst = g_object_insts;
    while (inst != NULL) {
        cell = (s32)((inst->owner.link->pos.x * 4.0f + ((g_grid_width * g_cell_size) >> 1)) / g_cell_size) * g_grid_width
             + (s32)((inst->owner.link->pos.y * 4.0f + ((g_grid_width * g_cell_size) >> 1)) / g_cell_size);
        taken = 0;
        next = inst->next;
        if (g_grid_cells[cell].type != LOAD_STATE_LOADED) {
            inst = next;
            continue;
        }
        if (inst->type == INST_TYPE_SIGN) {
            d = &g_road_object_defs[inst->index]->sub;
        } else {
            d = &s_pickup_size;
        }
        if (d->is_box) {
            v0.x = -d->width * 0.005f;
            v0.y = -d->depth * 0.005f;
            v0.z = 0.0f;
            v1.x = d->width * 0.005f;
            v1.y = -d->depth * 0.005f;
            v1.z = 0.0f;
            RR_quatRotate(&inst->model->xform->rot, &v0, &v0);
            RR_quatRotate(&inst->model->xform->rot, &v1, &v1);
            RR_vec3Add(&v0, &inst->owner.link->pos, &v0);
            RR_vec3Add(&v1, &inst->owner.link->pos, &v1);
            hgt = d->height * 0.01f;
            depth = d->depth * 0.01f;
            for (i = 0; i < s_static_cell_count; i++) {
                cell = s_static_cells[i].cell;
                if (g_grid_cells[cell].type == LOAD_STATE_LOADED) {
                    cx = cell / g_grid_width;
                    cy = cell % g_grid_width;
                    x = g_cell_size * cx - ((g_grid_width * g_cell_size) >> 1);
                    y = g_cell_size * cy - ((g_grid_width * g_cell_size) >> 1);
                    x *= 0.25f;
                    y *= 0.25f;
                    x += s_static_cells[i].x * 31.25f;
                    y += s_static_cells[i].y * 31.25f;
                    if (!(inst->owner.link->pos.x + 10.0f < x) && !(inst->owner.link->pos.x - 10.0f > x + 31.25f)
                        && !(inst->owner.link->pos.y + 10.0f < y) && !(inst->owner.link->pos.y - 10.0f > y + 31.25f)) {
                        n = s_static_cells[i].head;
                        while (n != NULL) {
                            if (n->type == COLLIDE_TYPE_BIKE) {
                                k = n->owner;
                                hit = RR_bikeHitBox(k, &v0, &v1, hgt, depth);
                                if (hit > 100.0f) {
                                    k->hit_hard = 1;
                                    RR_sfxCrash(k, hit);
                                    g_rumble[k->racer->view] = 10;
                                }
                            } else if (n->type == COLLIDE_TYPE_RIDER) {
                                r = n->owner;
                                hit = RR_bodyHitBox(&r->body, &v0, &v1, hgt, depth);
                                if (r->blow_live && !r->has_hit && RR_bodyHitBox(&r->attack.weapon, &v0, &v1, hgt, depth) != 0.0f) {
                                    r->has_hit = 1;
                                    RR_sfxRiderImpact(r, hit);
                                }
                            } else if (n->type == COLLIDE_TYPE_PROP) {
                                prop = n->owner;
                                RR_bodyHitBox(&prop->body, &v0, &v1, hgt, depth);
                            }
                            n = n->next;
                        }
                    }
                }
            }
        } else {
            for (i = 0; i < s_static_cell_count; i++) {
                cell = s_static_cells[i].cell;
                if (g_grid_cells[cell].type == LOAD_STATE_LOADED) {
                    cx = cell / g_grid_width;
                    cy = cell % g_grid_width;
                    x = g_cell_size * cx - ((g_grid_width * g_cell_size) >> 1);
                    y = g_cell_size * cy - ((g_grid_width * g_cell_size) >> 1);
                    x *= 0.25f;
                    y *= 0.25f;
                    x += s_static_cells[i].x * 31.25f;
                    y += s_static_cells[i].y * 31.25f;
                    if (!(inst->owner.link->pos.x + 10.0f < x) && !(inst->owner.link->pos.x - 10.0f > x + 31.25f)
                        && !(inst->owner.link->pos.y + 10.0f < y) && !(inst->owner.link->pos.y - 10.0f > y + 31.25f)) {
                        n = s_static_cells[i].head;
                        while (n != NULL) {
                            if (n->type == COLLIDE_TYPE_BIKE) {
                                if (d->tag != ROAD_OBJECT_TAG_PICKUP) {
                                    k = n->owner;
                                    hit = RR_bikeHitPost(k, &inst->owner.link->pos, d->width * 0.005f, d->height * 0.01f, 1.0f);
                                    if (hit > 100.0f) {
                                        k->hit_hard = 1;
                                        RR_sfxCrashScenery(k, hit);
                                        g_rumble[k->racer->view] = 10;
                                    }
                                }
                            } else if (n->type == COLLIDE_TYPE_RIDER) {
                                if (d->tag != ROAD_OBJECT_TAG_PICKUP) {
                                    r = n->owner;
                                    RR_bodyHitPost(&r->body, &inst->owner.link->pos, d->width * 0.005f, d->height * 0.01f, 1.0f);
                                    if (r->blow_live && !r->has_hit && RR_bodyHitPost(&r->attack.weapon, &inst->owner.link->pos, d->width * 0.005f, d->height * 0.01f, 1.0f) != 0.0f) {
                                        r->has_hit = 1;
                                    }
                                } else {
                                    r = n->owner;
                                    if (RR_riderTouchPickup(r, &inst->owner.link->pos, d->width * 0.005f, d->height * 0.01f, inst->index)) {
                                        taken = 1;
                                    }
                                }
                            } else if (n->type == COLLIDE_TYPE_PROP) {
                                if (d->tag != ROAD_OBJECT_TAG_PICKUP) {
                                    prop = n->owner;
                                    RR_bodyHitPost(&prop->body, &inst->owner.link->pos, d->width * 0.005f, d->height * 0.01f, 1.02f);
                                }
                            }
                            n = n->next;
                        }
                    }
                }
            }
        }
        if (taken) {
            g_pickup_count--;
            if (inst == g_object_insts) {
                RR_instListFreeHead(&inst);
                g_object_insts = inst;
            } else {
                RR_instListFreeHead(&inst);
            }
        }
        inst = next;
    }
}

// Everything in the static grid against what never moves: the scenery and walls of its sub-square, then the
// placed objects.
void RR_collideStaticRun(void) {
    Vec3f v0;
    Vec3f v1;
    Vec3f v2;
    s32 i;
    s32 j;
    s32 sub;
    s32 cell;
    SceneryBlock *block;
    SceneryList *list;
    SceneryItem *item;
    DfEnt *ent;
    DfSub *d;
    GridCellData *data;
    WallList *walls;
    Wall *w;
    CollideNode *n;
    Bike *k;
    Rider *r;
    Prop *prop;
    u16 *e;
    u16 *e2;
    u16 *q;
    u16 *p0;
    u16 *p1;
    u16 *p2;
    f32 hgt;
    f32 depth;
    f32 hit;

    for (i = 0; i < s_static_cell_count; i++) {
        cell = s_static_cells[i].cell;
        if (g_grid_cells[cell].type != LOAD_STATE_LOADED) {
            continue;
        }
        sub = s_static_cells[i].x * 8 + s_static_cells[i].y;
        block = g_scenery_cells[cell].data;
        if (block != NULL) {
            e = block->lists;
            e += sub;
            if (*e != 0) {
                list = (SceneryList *)((u8 *)e + *e);
                q = list->items;
                for (j = 0; j < list->count; j++, q++) {
                    item = (SceneryItem *)((u8 *)q - *q);
                    ent = g_road_object_defs[item->kind];
                    d = &ent->sub;
                    if (d->is_box) {
                        v0.x = -d->width * 0.005f;
                        v0.y = -d->depth * 0.005f;
                        v0.z = 0.0f;
                        v1.x = d->width * 0.005f;
                        v1.y = -d->depth * 0.005f;
                        v1.z = 0.0f;
                        RR_quatRotate(&item->rot, &v0, &v0);
                        RR_quatRotate(&item->rot, &v1, &v1);
                        RR_vec3Add(&v0, &item->pos, &v0);
                        RR_vec3Add(&v1, &item->pos, &v1);
                        hgt = d->height * 0.01f;
                        depth = d->depth * 0.01f;
                        n = s_static_cells[i].head;
                        while (n != NULL) {
                            if (n->type == COLLIDE_TYPE_BIKE) {
                                k = n->owner;
                                hit = RR_bikeHitBox(k, &v0, &v1, hgt, depth);
                                if (hit > 100.0f) {
                                    k->hit_hard = 1;
                                    if (item->kind == ROAD_OBJECT_COW || item->kind == ROAD_OBJECT_COW_2) {
                                        RR_sfxCowHit(k, hit);
                                    } else if (item->kind == ROAD_OBJECT_HORSE) {
                                        RR_sfxHorseHit(k, hit);
                                    }
                                    RR_sfxCrash(k, hit);
                                    g_rumble[k->racer->view] = 10;
                                }
                            } else if (n->type == COLLIDE_TYPE_RIDER) {
                                r = n->owner;
                                hit = RR_bodyHitBox(&r->body, &v0, &v1, hgt, depth);
                                if (r->blow_live && !r->has_hit && RR_bodyHitBox(&r->attack.weapon, &v0, &v1, hgt, depth) != 0.0f) {
                                    r->has_hit = 1;
                                    RR_sfxRiderImpact(r, hit);
                                }
                            } else if (n->type == COLLIDE_TYPE_PROP) {
                                prop = n->owner;
                                RR_bodyHitBox(&prop->body, &v0, &v1, hgt, depth);
                            }
                            n = n->next;
                        }
                    } else {
                        depth = 1.0f;
                        if (ent->model_group == MODEL_GROUP_TREES && item->height < 2.0f) {
                            depth = 0.33f;
                        }
                        hgt = d->width * 1.41f * 0.005f;
                        n = s_static_cells[i].head;
                        while (n != NULL) {
                            if (n->type == COLLIDE_TYPE_BIKE) {
                                k = n->owner;
                                hit = RR_bikeHitPost(k, &item->pos, hgt, item->height, depth);
                                if (hit > 100.0f) {
                                    k->hit_hard = 1;
                                    RR_sfxCrashScenery(k, hit);
                                    g_rumble[k->racer->view] = 10;
                                }
                            } else if (n->type == COLLIDE_TYPE_RIDER) {
                                r = n->owner;
                                RR_bodyHitPost(&r->body, &item->pos, hgt, item->height, depth);
                                if (r->blow_live && !r->has_hit && RR_bodyHitPost(&r->attack.weapon, &item->pos, hgt, item->height, depth) != 0.0f) {
                                    r->has_hit = 1;
                                }
                            } else if (n->type == COLLIDE_TYPE_PROP) {
                                prop = n->owner;
                                RR_bodyHitPost(&prop->body, &item->pos, hgt, item->height, depth);
                            }
                            n = n->next;
                        }
                    }
                }
            }
        }
        data = g_grid_cells[cell].data;
        if (data->unkE != 0 && data->wall_offset != 0) {
            e2 = (u16 *)((u8 *)data + data->wall_offset) + sub;
            if (*e2 != 0) {
                walls = (WallList *)((u8 *)e2 + *e2);
                p0 = (u16 *)((u8 *)walls + walls->lists[0]);
                for (j = 0; j < walls->count[0]; p0++, j++) {
                    w = (Wall *)((u8 *)p0 - *p0);
                    n = s_static_cells[i].head;
                    if (w->kind == 0) {
                        v0.x = (w->u.edge.x0 + data->origin_x) * 0.25f;
                        v0.y = (w->u.edge.y0 + data->origin_y) * 0.25f;
                        v0.z = w->u.edge.z0 * 0.25f * 0.5f;
                        v1.x = (w->u.edge.x1 + data->origin_x) * 0.25f;
                        v1.y = (w->u.edge.y1 + data->origin_y) * 0.25f;
                        v1.z = w->u.edge.z1 * 0.25f * 0.5f;
                        hgt = w->u.edge.h * 0.25f * 0.5f;
                        while (n != NULL) {
                            if (n->type == COLLIDE_TYPE_BIKE) {
                                k = n->owner;
                                hit = RR_bikeHitWall(k, &v0, &v1, hgt);
                                if (hit > 100.0f) {
                                    k->hit_hard = 1;
                                    RR_sfxCrashWall(k, hit);
                                    g_rumble[k->racer->view] = 10;
                                }
                            } else if (n->type == COLLIDE_TYPE_RIDER) {
                                r = n->owner;
                                RR_bodyHitWall(&r->body, &v0, &v1, hgt);
                                if (r->blow_live && !r->has_hit && RR_bodyHitWall(&r->attack.weapon, &v0, &v1, hgt) != 0.0f) {
                                    r->has_hit = 1;
                                }
                            } else if (n->type == COLLIDE_TYPE_PROP) {
                                prop = n->owner;
                                RR_bodyHitWall(&prop->body, &v0, &v1, hgt);
                            }
                            n = n->next;
                        }
                    }
                }
                p1 = (u16 *)((u8 *)walls + walls->lists[1]);
                for (j = 0; j < walls->count[1]; p1++, j++) {
                    w = (Wall *)((u8 *)p1 - *p1);
                    n = s_static_cells[i].head;
                    if (w->kind == 1) {
                        v0.x = (w->u.box.x0 + data->origin_x) * 0.25f;
                        v0.y = (w->u.box.y0 + data->origin_y) * 0.25f;
                        v0.z = w->u.box.z * 0.25f * 0.5f;
                        v1.x = (w->u.box.x1 + data->origin_x) * 0.25f;
                        v1.y = (w->u.box.y1 + data->origin_y) * 0.25f;
                        v1.z = w->u.box.z * 0.25f * 0.5f;
                        hgt = w->u.box.h * 0.25f * 0.5f;
                        depth = w->thickness;
                        while (n != NULL) {
                            if (n->type == COLLIDE_TYPE_BIKE) {
                                k = n->owner;
                                hit = RR_bikeHitWallBox(k, &v0, &v1, hgt, depth);
                                if (hit > 100.0f) {
                                    k->hit_hard = 1;
                                    RR_sfxCrash(k, hit);
                                    g_rumble[k->racer->view] = 10;
                                }
                            } else if (n->type == COLLIDE_TYPE_RIDER) {
                                r = n->owner;
                                hit = RR_bodyHitBox(&r->body, &v0, &v1, hgt, depth);
                                if (r->blow_live && !r->has_hit && RR_bodyHitBox(&r->attack.weapon, &v0, &v1, hgt, depth) != 0.0f) {
                                    r->has_hit = 1;
                                    RR_sfxRiderImpact(r, hit);
                                }
                            } else if (n->type == COLLIDE_TYPE_PROP) {
                                prop = n->owner;
                                RR_bodyHitBox(&prop->body, &v0, &v1, hgt, depth);
                            }
                            n = n->next;
                        }
                    }
                }
                p2 = (u16 *)((u8 *)walls + walls->lists[2]);
                for (j = 0; j < walls->count[2]; p2++, j++) {
                    w = (Wall *)((u8 *)p2 - *p2);
                    n = s_static_cells[i].head;
                    if (w->kind == 2) {
                        v0.x = (w->u.tri.x0 + data->origin_x) * 0.25f;
                        v0.y = (w->u.tri.y0 + data->origin_y) * 0.25f;
                        v0.z = w->u.tri.z0 * 0.25f * 0.5f;
                        v1.x = (w->u.tri.x1 + data->origin_x) * 0.25f;
                        v1.y = (w->u.tri.y1 + data->origin_y) * 0.25f;
                        v1.z = w->u.tri.z1 * 0.25f * 0.5f;
                        v2.x = (w->u.tri.x2 + data->origin_x) * 0.25f;
                        v2.y = (w->u.tri.y2 + data->origin_y) * 0.25f;
                        v2.z = w->u.tri.z2 * 0.25f * 0.5f;
                        while (n != NULL) {
                            if (n->type == COLLIDE_TYPE_BIKE) {
                                k = n->owner;
                                hit = RR_bodyHitTri(&k->body, &v0, &v1, &v2);
                                if (hit > 100.0f) {
                                    k->hit_hard = 1;
                                    RR_sfxCrash(k, hit);
                                    g_rumble[k->racer->view] = 10;
                                }
                            } else if (n->type == COLLIDE_TYPE_RIDER) {
                                r = n->owner;
                                hit = RR_bodyHitTri(&r->body, &v0, &v1, &v2);
                                if (r->blow_live && !r->has_hit && RR_bodyHitTri(&r->attack.weapon, &v0, &v1, &v2) != 0.0f) {
                                    r->has_hit = 1;
                                    RR_sfxRiderImpact(r, hit);
                                }
                            } else if (n->type == COLLIDE_TYPE_PROP) {
                                prop = n->owner;
                                RR_bodyHitTri(&prop->body, &v0, &v1, &v2);
                            }
                            n = n->next;
                        }
                    }
                }
            }
        }
    }
    RR_collidePlacedRun();
}

void RR_bikeClearTops(Bike *k) {
    s32 i;

    for (i = 0; i < 5; i++) {
        k->vehicle_under[i] = NULL;
        k->on_top[i] = 0;
    }
}

// Files what is hit by standing things and runs the static tests.
void RR_collideStaticAll(void) {
    Racer *racers = g_racers;
    u32 i;
    Bike *k;
    Rider *r;
    Inst *p;
    Prop *q;

    for (i = 0; i < g_racer_count; i++) {
        if (racers[i].active) {
            k = racers[i].bike;
            r = racers[i].rider;
            RR_bikeClearTops(k);
            k->hit_hard = 0;
            if (k->hop_step == 1) {
                k->hop_step = 2;
            } else if (k->hop_step == 2) {
                k->hop_step = 3;
            } else {
                k->hop_step = 0;
            }
            RR_collideStaticAdd(&k->link[1], k->body.pos_next.x, k->body.pos_next.y);
            RR_collideStaticAdd(&r->link[1], r->body.pos_next.x, r->body.pos_next.y);
        }
    }
    for (p = g_prop_insts; p != NULL; p = p->next) {
        q = p->owner.prop;
        if (q->can_be_hit && (q->state == PROP_STATE_DOWN || q->state == PROP_STATE_AIR)) {
            RR_collideStaticAdd(&q->link[1], q->body.pos_next.x, q->body.pos_next.y);
        }
    }
    RR_collideStaticRun();
}

// Files everything that can hit each other and runs those tests.
void RR_collideMovingAll(void) {
    Racer *racers = g_racers;
    u32 i;
    Bike *k;
    Rider *r;
    Inst *p;
    Prop *q;
    Traffic *v;

    RR_nearestRacersReset();
    for (i = 0; i < g_racer_count; i++) {
        if (racers[i].active) {
            k = racers[i].bike;
            r = racers[i].rider;
            RR_collideMovingAdd(&k->link[0], k->body.pos_next.x, k->body.pos_next.y);
            RR_collideMovingAdd(&r->link[0], r->body.pos_next.x, r->body.pos_next.y);
        }
    }
    for (p = g_prop_insts; p != NULL; p = p->next) {
        q = p->owner.prop;
        if (q->can_be_hit) {
            RR_collideMovingAdd(&q->link[0], q->body.pos_next.x, q->body.pos_next.y);
        }
    }
    for (p = g_traffic_insts; p != NULL; p = p->next) {
        v = p->owner.traffic;
        if (v->is_driving) {
            RR_collideMovingAdd(&v->link[0], v->body.pos.x, v->body.pos.y);
        }
    }
    RR_collideMovingRun();
}

void RR_collideAll(void) {
    Racer *racers = g_racers;
    u32 i;

    RR_collideGridsReset();
    RR_collideStaticAll();
    RR_collideMovingAll();
    for (i = 0; i < g_racer_count; i++) {
        if (racers[i].active && racers[i].rider->on_bike) {
            RR_riderImpulsesToBike(racers[i].rider, racers[i].bike);
        }
    }
}
