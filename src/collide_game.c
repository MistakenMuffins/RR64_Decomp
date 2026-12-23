// Collisions between racers, props and vehicles (0x8005F570 - 0x800635B0). Everything that can be
// hit is filed into two sets of squares each frame (CollideNode); whatever shares a square is tested
// by a handler for the two types, from the table D_800A537C[type][type].
#include "common.h"
#include "bike.h"
#include "link.h"
#include "model.h"
#include "obj.h"
#include "pad.h"
#include "race.h"
#include "racer.h"
#include "road.h"
#include "sfx.h"

// A square of a grid and what is in it (0x10 bytes).
typedef struct CollideCell {
    s32 cell;               // the track grid's cell (static grid only)
    s32 x;
    s32 y;
    CollideNode *head;
} CollideCell;

// A roadside object that never moves (SceneryList).
typedef struct SceneryItem {
    Vec4f rot;
    Vec3f pos;              // 0x10
    f32 unk1C;
    f32 height;             // 0x20
    u8 pad24[4];
    u16 kind;               // 0x28, index into D_800DF210
} SceneryItem;

// The scenery of one 8 x 8 sub-square. Each offset counts back from itself to a SceneryItem.
typedef struct SceneryList {
    u16 count;
    u8 pad2[6];
    u16 items[1];
} SceneryList;

typedef struct SceneryBlock {
    u8 pad0[8];
    u16 lists[8 * 8];       // offset from here to the SceneryList, 0 = none
} SceneryBlock;

// The scenery of a track cell, loaded when it is needed.
typedef struct SceneryCell {
    SceneryBlock *data;
    void *rom;
    s32 state;
    s32 size;
} SceneryCell;

// A wall. The coordinates are in quarters, heights in eighths; their order depends on the kind.
typedef struct Wall {
    f32 unk0;               // thickness (kind 1)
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

extern Racer D_800D8570[];
extern u32 D_800A656C;      // racer count
extern u32 D_800A6578;      // players
extern u16 D_8009F5C0;
extern u16 D_8009F5C2;
extern s32 D_8009F05C;      // which cop picture (1 or 2), 0 = pick one
extern s32 D_800A5360;      // squares used in D_800D6D80
extern s32 D_800A5364;      // and in D_800D6B40
extern f32 D_800A5368;
extern f32 D_800A536C;
extern f32 D_800A5370;
extern f32 D_800A5374;      // weakest hit that counts between racers
extern f32 D_800A5378;
extern void (*D_800A537C[][8])(void *a, void *b);
extern CollideCell D_800D6D80[];
extern CollideCell D_800D6B40[];
extern SceneryCell *D_800DDE98;
extern DfSub D_800A547C;    // for the ones that set off a bike event: 4 across, 12 high
extern s32 D_800A640C;      // how many of those are left

f32 RR_vec3Distance(Vec3f *a, Vec3f *b);
void RR_quatRotate(Vec4f *q, Vec3f *v, Vec3f *out);
void RR_instListFreeHead(Inst **list);
void RR_vec3AddMaxLength(Vec3f *a, Vec3f *b, Vec3f *out);
s32 func_80037920(Bike *k, s32 n);
void func_80036AD8(Bike *k, Rider *r);
void func_80039FE8(RiderPoint *p);
s32 func_80049118(Body *a, Body *b, f32 d);
s32 func_8004918C(Body *a, Body *b, Vec3f *n, f32 d);
s32 func_80049294(Body *a, Body *b, Vec3f *n, f32 d);
s32 func_80049358(Body *a, Prop *p, Vec3f *n, f32 d);
s32 func_8004940C(Body *a, Body *b, Hit *h);
f32 func_800496B0(Body *a, Body *b);
f32 func_80049D80(Rider *rd, Prop *p);
f32 RR_bodyPairImpulse(Body *a, Body *b, Hit *h);
f32 func_8004A378(Body *a, Vec3f *p, f32 r, f32 hgt, f32 k);
f32 func_8004A6E8(Rider *rd, Vec3f *p, f32 r, f32 hgt, f32 k);
s32 func_8004AB98(Bike *k, Vec3f *p, f32 r, f32 h, s32 event);
f32 func_8004B2E4(Body *a, Vec3f *v0, Vec3f *v1, f32 hgt);
f32 func_8004B758(Rider *rd, Vec3f *v0, Vec3f *v1, f32 hgt);
f32 func_8004BF5C(Body *a, Vec3f *v0, Vec3f *v1, Vec3f *v2);
f32 func_8004C8F4(Body *a, Vec3f *v0, Vec3f *v1, f32 hgt, f32 k);
f32 func_8004CBFC(Rider *rd, Vec3f *v0, Vec3f *v1, f32 hgt, f32 k);
f32 func_8004D168(Rider *rd, Vec3f *v0, Vec3f *v1, f32 hgt, f32 k);
f32 func_8004D75C(Body *a, Traffic *v, Vec3f *v0, Vec3f *v1, f32 hgt, f32 k);
f32 func_8004DBCC(Rider *rd, Traffic *v, Vec3f *v0, Vec3f *v1, f32 hgt, f32 k);
f32 func_8004E2D8(Rider *rd, Body *b);
void func_80054F08(Racer *a, Racer *b);
void func_80055184(Racer *a, Racer *b);
void func_80055224(Racer *a, Racer *b);
void func_80056144(s32 kind, Bike *k);
void func_80056330(Bike *a, Bike *k);
void func_800564E0(Bike *k, Prop *p);
s32 func_8005656C(Bike *k, Rider *r);
void func_800565BC(Bike *k, f32 hit);
void func_800569AC(Rider *a, Rider *b, f32 hit);
s32 func_80056C4C(Rider *a, Rider *b);
void func_80056B04(Rider *r, f32 hit);
void func_80056BA8(Rider *r, f32 hit);
s32 func_80056F10(Rider *r, f32 hit);
s32 func_80056F2C(Rider *r, f32 hit);
s32 func_80056CFC(Rider *r, Prop *p, f32 hit);
void func_80063B14(RacerEvents *e, s32 event, s32 n);
void func_80063B50(RacerEvents *e, s32 event, char *name, s32 kind);
void func_800642A8(Racer *a, Racer *b);
void func_800643E8(Racer *a, Racer *b);
void func_80064430(Racer *r);
f32 func_80065E98(Bike *k, Body *a, Body *b, Hit *h);
void func_80079D10(Racer *a, Racer *b, Vec3f *n, f32 d);
void func_80079E38(Racer *a, Racer *b, Vec3f *n, f32 d);
void func_80079F38(Racer *a, Racer *b, Vec3f *n, f32 d);
void func_8005FD80(Racer *r, Prop *p);
void func_80061224(Racer *a, Racer *b, f32 hit);
void func_800616BC(Racer *a, Racer *b, f32 hit);
void func_800619B0(Racer *a, Racer *b, f32 hit);
void func_80061AD8(Racer *a, Racer *b, f32 hit);
void RR_collideStaticRun(void);

void RR_collideNone(void *a, void *b) {
}

// a's blow knocks b's rider off balance.
void func_8005F578(Racer *a, Racer *b) {
    Rider *r = b->rider;
    Bike *k = a->bike;
    Body *body = &r->body;
    Vec3f v;
    f32 s;

    func_80063B50(&a->events, 0x19, b->name, 0);
    func_80063B50(&b->events, 0x1A, a->name, 0);
    r->point[0].unkC4 = 1;
    r->point[0].unkC0 = 0.0f;
    r->point[0].unk28 = 0.0f;
    if (r->point[0].unk20 == 2) {
        func_80039FE8(&r->point[0]);
    }
    r->point[1].unk24 = 4;
    if (r->unk100 == 2) {
        if (k->unk5D4 == 1 || D_8009F5C0) {
            s = 1.25f;
        } else if (k->unk5D4 == 2 || D_8009F5C2) {
            s = 1.5f;
        } else {
            s = 1.0f;
        }
        RR_vec3Scale(&r->unkB8, &v, s * D_800A5368 * body->params.mass * body->speed);
        RR_vec3AddMaxLength(&body->impulse, &v, &body->impulse);
        RR_vec3Scale(&r->unkC4, &v, s * D_800A536C * body->params.mass * body->speed);
        RR_vec3AddMaxLength(&body->impulse, &v, &body->impulse);
        RR_vec3Scale(&r->unkD0, &v, s * D_800A5370 * body->params.mass * body->speed);
        RR_vec3AddMaxLength(&body->ang_impulse, &v, &body->ang_impulse);
        func_80056C4C(a->rider, r);
        D_800B0AA8[r->racer->unk8] = 10;
    }
    b->bike->unk10.time = 2.0f;
    b->bike->unk10.racer = NULL;
    b->bike->unk10.unkC = 0;
    b->rider->unkA8.time = 2.0f;
    b->rider->unkA8.racer = NULL;
    b->rider->unkA8.unkC = 0;
}

void RR_collideRiderRider(Rider *a, Rider *b) {
    Vec3f n;
    Vec3f old_a;
    Vec3f old_b;
    Vec3f da;
    Vec3f db;
    f32 d;
    f32 hit;

    RR_vec3Sub(&a->body.pos, &b->body.pos, &n);
    d = RR_vec3Normalize(&n);
    if (D_800A6578 >= 2 && !a->racer->unk26 && !b->racer->unk26) {
        if (d < 75.0f) {
            func_80079F38(a->racer, b->racer, &n, d);
        }
    } else if (d < 50.0f) {
        func_80079E38(a->racer, b->racer, &n, d);
    }
    if (d < 25.0f) {
        func_80079D10(a->racer, b->racer, &n, d);
    }
    if (func_8004918C(&a->body, &b->body, &n, d)) {
        if (b->unk7F6 && !a->unk7F6) {
            hit = func_8004E2D8(a, &b->body);
        } else if (a->unk7F6 && !b->unk7F6) {
            hit = func_8004E2D8(b, &a->body);
        } else {
            RR_vec3Copy(&a->body.impulse, &old_a);
            RR_vec3Copy(&b->body.impulse, &old_b);
            hit = func_800496B0(&a->body, &b->body);
            RR_vec3Sub(&old_a, &a->body.impulse, &da);
            RR_vec3Sub(&old_b, &b->body.impulse, &db);
            RR_vec3Add(&a->unkF4, &da, &a->unkF4);
            RR_vec3Add(&b->unkF4, &db, &b->unkF4);
        }
        if (hit > D_800A5374) {
            func_80054F08(a->racer, b->racer);
            func_800619B0(a->racer, b->racer, hit);
            func_800619B0(b->racer, a->racer, hit);
            func_800569AC(a, b, hit);
        }
    }
}

void RR_collideRiderBike(Rider *r, Bike *k) {
    Hit h;
    Vec3f n;
    f32 d;
    f32 hit;
    Rider *self = r;

    if (k->rider != r || !k->unk57C) {
        RR_vec3Sub(&r->body.pos, &k->body.pos, &n);
        d = RR_vec3Normalize(&n);
        if (func_80049294(&r->body, &k->body, &n, d)) {
            hit = func_8004E2D8(r, &k->body);
            if (r->unk100 != 8 && r->unk100 != 9) {
                hit = 0.0f;
            }
            if (hit > 40.0f) {
                func_800616BC(r->racer, k->racer, hit);
                if (hit > D_800A5374) {
                    func_800619B0(k->racer, r->racer, hit);
                }
                if (!k->unk57C) {
                    func_800643E8(r->racer, k->racer);
                }
            }
        }
    }
    if (k->rider != self && k->unk576 && !k->unk57A) {
        if (k->unk568->id == 5) {
            d = RR_vec3Distance(&k->attack.weapon.pos, &r->body.pos);
            if (func_80049118(&k->attack.weapon, &r->body, d) && func_8004940C(&k->attack.weapon, &r->body, &h)) {
                hit = RR_bodyPairImpulse(&k->attack.weapon, &r->body, &h);
                hit += func_80065E98(k, &k->attack.weapon, &r->body, &h);
                func_80061AD8(k->racer, r->racer, hit);
                k->unk57A = 1;
                func_8005656C(k, r);
                D_800B0AA8[r->racer->unk8] = 10;
            }
        } else if (k->unk568->unk3E) {
            d = RR_vec3Distance(&k->attack.weapon.pos, &r->body.pos);
            if (func_80049118(&k->attack.weapon, &r->body, d) && func_8004940C(&k->attack.weapon, &r->body, &h)) {
                if (h.j == 1) {
                    func_8005F578(k->racer, r->racer);
                    k->unk57A = 1;
                    k->rider->unk838[k->unk564]--;
                    while (k->rider->unk838[k->unk5B0] == 0) {
                        k->unk5B0++;
                        if (k->unk5B0 >= 15u) {
                            k->unk5B0 = 1;
                            break;
                        }
                    }
                }
            }
        }
    }
}

// A racer's blow lands on a prop.
void func_8005FCFC(Racer *r, Prop *p, f32 hit) {
    p->unk10 = 2;
    if (hit > 0.0f && p->unk320 > 0.0f) {
        func_80063B50(&r->events, 0x17, r->name, r->bike->unk564);
        func_80064430(r);
        p->unk320 = 0.0f;
    }
}

// A racer runs a prop over.
void func_8005FD80(Racer *r, Prop *p) {
    if (p->unk320 > 0.0f) {
        func_80063B50(&r->events, 0x18, r->name, 0);
        func_80064430(r);
        p->unk320 = 0.0f;
        p->unk10 = 2;
    }
}

void RR_collideRiderProp(Rider *r, Prop *p) {
    Vec3f n;
    f32 d;
    f32 hit;

    RR_vec3Sub(&r->body.pos, &p->body.pos, &n);
    n.z = 0.0f;
    d = RR_vec3Normalize(&n);
    if (func_80049358(&r->body, p, &n, d)) {
        if (p->unkC == 1 || p->unkC == 3) {
            hit = func_80049D80(r, p);
            if (hit > 0.0f) {
                func_80056CFC(r, p, hit);
                D_800B0AA8[r->racer->unk8] = 10;
            }
        } else {
            hit = func_8004E2D8(r, &p->body);
        }
        if (r->unk7F6) {
            if (hit > p->body.params.mass) {
                func_8005FD80(r->unkA8.racer, p);
            }
        } else if (hit > p->body.params.mass) {
            func_8005FD80(r->racer, p);
        }
    }
}

void RR_collideRiderTraffic(Rider *r, Traffic *v) {
    Vec3f v0;
    Vec3f v1;
    f32 hit;

    v0.x = v->body.pos.x - v->unk34 * 0.5f * v->body.axis_y.x - v->unk38 * 0.5f * v->body.axis_x.x;
    v0.y = v->body.pos.y - v->unk34 * 0.5f * v->body.axis_y.y - v->unk38 * 0.5f * v->body.axis_x.y;
    v0.z = v->body.pos.z;
    v1.x = v->body.pos.x - v->unk34 * 0.5f * v->body.axis_y.x + v->unk38 * 0.5f * v->body.axis_x.x;
    v1.y = v->body.pos.y - v->unk34 * 0.5f * v->body.axis_y.y + v->unk38 * 0.5f * v->body.axis_x.y;
    v1.z = v->body.pos.z;
    hit = func_8004DBCC(r, v, &v0, &v1, v->unk30, v->unk34);
    if (hit > 100.0f) {
        r->unk81A = 1;
        RR_sfxCrash(r, hit);
        D_800B0AA8[r->racer->unk8] = 10;
    }
}

void RR_collideBikeTraffic(Bike *k, Traffic *v) {
    Vec3f v0;
    Vec3f v1;
    f32 width = v->unk34;
    f32 height;
    f32 w = width * 0.5f;
    f32 l = v->unk38 * 0.5f;
    f32 hit;

    v0.x = v->body.pos.x - w * v->body.axis_y.x - l * v->body.axis_x.x;
    v0.y = v->body.pos.y - w * v->body.axis_y.y - l * v->body.axis_x.y;
    v0.z = v->body.pos.z;
    v1.x = v->body.pos.x - w * v->body.axis_y.x + l * v->body.axis_x.x;
    v1.y = v->body.pos.y - w * v->body.axis_y.y + l * v->body.axis_x.y;
    v1.z = v->body.pos.z;
    height = v->unk30;
    hit = func_8004D75C(&k->body, v, &v0, &v1, height, width);
    if (!k->unk57C && hit > 100.0f) {
        func_80063B50(&k->racer->events, 0x1C, k->racer->name, v->unk0);
        func_800565BC(k, hit);
    }
    if (k->unk576 && !k->unk57A) {
        if (func_8004D75C(&k->attack.weapon, v, &v0, &v1, height, width) != 0.0f) {
            func_80063B50(&k->racer->events, 0x1B, k->racer->name, v->unk0);
            k->unk57A = 1;
        }
    }
}

void RR_collidePropTraffic(Prop *p, Traffic *v) {
    Vec3f v0;
    Vec3f v1;
    f32 hit;

    v0.x = v->body.pos.x - v->unk34 * 0.5f * v->body.axis_y.x - v->unk38 * 0.5f * v->body.axis_x.x;
    v0.y = v->body.pos.y - v->unk34 * 0.5f * v->body.axis_y.y - v->unk38 * 0.5f * v->body.axis_x.y;
    v0.z = v->body.pos.z;
    v1.x = v->body.pos.x - v->unk34 * 0.5f * v->body.axis_y.x + v->unk38 * 0.5f * v->body.axis_x.x;
    v1.y = v->body.pos.y - v->unk34 * 0.5f * v->body.axis_y.y + v->unk38 * 0.5f * v->body.axis_x.y;
    v1.z = v->body.pos.z;
    hit = func_8004D75C(&p->body, v, &v0, &v1, v->unk30, v->unk34);
    if (hit > 0.0f && hit > p->body.params.mass) {
        p->unk320 = 0.0f;
        p->unk10 = 2;
    }
}

// a knocks the weapon (number n) out of b's hand.
void func_8006026C(Bike *a, Bike *b, s32 n) {
    func_80037920(a, n);
    func_80056144(2, a);
    a->unk57A = 1;
    b->rider->unk838[n]--;
    while (b->rider->unk838[b->unk5B0] == 0) {
        b->unk5B0++;
        if (b->unk5B0 >= 15u) {
            b->unk5B0 = 1;
            break;
        }
    }
    b->unk57A = 1;
    func_80063B50(&a->racer->events, 0x27, b->racer->name, n);
    func_80063B50(&b->racer->events, 0x28, a->racer->name, n);
}

// The parameters are copied first and used once more themselves; the ROM's address reuse shows the two apart.
void RR_collideBikeBike(Bike *first, Bike *second) {
    Bike *a = first;
    Bike *b = second;
    Hit h;
    f32 d;
    f32 hit;
    f32 s;

    d = RR_vec3Distance(&first->body.pos, &second->body.pos);
    if (d < a->unk318) {
        a->unk320 = a->unk318;
        a->unk318 = d;
        a->unk31C = a->unk314;
        a->unk314 = b->racer;
    } else if (d < a->unk320) {
        a->unk320 = d;
        a->unk31C = b->racer;
    }
    if (d < b->unk318) {
        b->unk320 = b->unk318;
        b->unk318 = d;
        b->unk31C = b->unk314;
        b->unk314 = a->racer;
    } else if (d < b->unk320) {
        b->unk320 = d;
        b->unk31C = a->racer;
    }
    if (func_80049118(&a->body, &b->body, d)) {
        a->body.params.mass *= 0.25f;
        b->body.params.mass *= 0.25f;
        hit = func_800496B0(&a->body, &b->body);
        if (hit > 0.0f) {
            if (hit > D_800A5374) {
                func_800619B0(a->racer, b->racer, hit);
                func_800619B0(b->racer, a->racer, hit);
            }
            func_800616BC(a->racer, b->racer, 0.0f);
            func_800616BC(b->racer, a->racer, 0.0f);
        }
        a->body.params.mass *= 4.0f;
        b->body.params.mass *= 4.0f;
    }
    if (a->unk576 && !a->unk57A && b->unk576 && !b->unk57A && (a->unk5B0 == 1 || b->unk5B0 == 1)) {
        d = RR_vec3Distance(&b->attack.weapon.pos, &a->attack.weapon.pos);
        if (func_80049118(&b->attack.weapon, &a->attack.weapon, d) && func_8004940C(&b->attack.weapon, &a->attack.weapon, &h)) {
            if (a->unk5B0 == 1 && (a->attack.move == 1 || a->attack.move == 3) && b->attack.move >= 7) {
                func_8006026C(a, b, b->unk564);
            } else if (b->unk5B0 == 1 && (b->attack.move == 1 || b->attack.move == 3) && a->attack.move >= 7) {
                func_8006026C(b, a, a->unk564);
            }
        }
    }
    if (a->unk576 && !a->unk57A && a->unk568->unk40) {
        d = RR_vec3Distance(&a->attack.weapon.pos, &b->body.pos);
        if (func_80049118(&a->attack.weapon, &b->body, d) && func_8004940C(&a->attack.weapon, &b->body, &h)) {
            func_800616BC(a->racer, b->racer, D_800A5378 * RR_bodyPairImpulse(&a->attack.weapon, &b->body, &h));
            func_80065E98(a, &a->attack.weapon, &b->body, &h);
            if (a->unk5D4 == 1 || D_8009F5C0) {
                s = 2.0f;
            } else if (a->unk5D4 == 2 || D_8009F5C2) {
                s = 4.0f;
            } else {
                s = 1.0f;
            }
            if (D_800A6578 >= 2 && a->racer->unk26 && !b->racer->unk26) {
                func_80061224(a->racer, b->racer, s * 0.75f * a->attack.damage);
            } else {
                func_80061224(a->racer, b->racer, s * a->attack.damage);
            }
            a->unk57A = 1;
        }
    }
    if (b->unk576 && !b->unk57A && b->unk568->unk40) {
        d = RR_vec3Distance(&b->attack.weapon.pos, &a->body.pos);
        if (func_80049118(&b->attack.weapon, &a->body, d) && func_8004940C(&b->attack.weapon, &a->body, &h)) {
            func_800616BC(b->racer, a->racer, D_800A5378 * RR_bodyPairImpulse(&b->attack.weapon, &a->body, &h));
            func_80065E98(b, &b->attack.weapon, &a->body, &h);
            if (b->unk5D4 == 1 || D_8009F5C0) {
                s = 2.0f;
            } else if (b->unk5D4 == 2 || D_8009F5C2) {
                s = 4.0f;
            } else {
                s = 1.0f;
            }
            if (D_800A6578 >= 2 && b->racer->unk26 && !a->racer->unk26) {
                func_80061224(b->racer, a->racer, s * 0.75f * b->attack.damage);
            } else {
                func_80061224(b->racer, a->racer, s * b->attack.damage);
            }
            b->unk57A = 1;
        }
    }
}

void RR_collideBikeProp(Bike *k, Prop *p) {
    Hit h;
    f32 d;

    d = RR_vec3Distance(&k->body.pos, &p->body.pos);
    if (k->unk576 && !k->unk57A && k->unk568->unk40) {
        d = RR_vec3Distance(&k->attack.weapon.pos, &p->body.pos);
        if (func_80049118(&k->attack.weapon, &p->body, d) && func_8004940C(&k->attack.weapon, &p->body, &h)) {
            RR_bodyPairImpulse(&k->attack.weapon, &p->body, &h);
            func_80065E98(k, &k->attack.weapon, &p->body, &h);
            func_8005FCFC(k->racer, p, k->attack.damage);
            k->unk57A = 1;
            func_800564E0(k, p);
        }
    }
    if (func_80049118(&k->body, &p->body, d)) {
        if (func_800496B0(&k->body, &p->body) > p->body.params.mass) {
            func_8005FD80(k->racer, p);
        }
    }
}

void RR_collidePropProp(Prop *a, Prop *b) {
    f32 d;

    if (a->unkC != 1 || b->unkC != 1) {
        d = RR_vec3Distance(&a->body.pos, &b->body.pos);
        if (func_80049118(&a->body, &b->body, d)) {
            func_800496B0(&a->body, &b->body);
        }
    }
}

void RR_collideBikeRider(Bike *k, Rider *r) {
    RR_collideRiderBike(r, k);
}

void RR_collidePropBike(Prop *p, Bike *k) {
    RR_collideBikeProp(k, p);
}

void RR_collidePropRider(Prop *p, Rider *r) {
    RR_collideRiderProp(r, p);
}

void RR_collideTrafficRider(Traffic *v, Rider *r) {
    RR_collideRiderTraffic(r, v);
}

void RR_collideTrafficBike(Traffic *v, Bike *k) {
    RR_collideBikeTraffic(k, v);
}

void RR_collideTrafficProp(Traffic *v, Prop *p) {
    RR_collidePropTraffic(p, v);
}

void RR_collideGridsReset(void) {
    D_800A5364 = 0;
    D_800A5360 = 0;
}

void RR_collideNodePush(CollideNode **head, CollideNode *n) {
    n->next = *head;
    *head = n;
}

void RR_collideMovingAdd(CollideNode *n, f32 x, f32 y) {
    f32 half = D_800DF080 * 0.5f;
    s32 gx = (s32)(x + half) >> 3;
    s32 gy = (s32)(y + half) >> 3;
    s32 i;

    for (i = 0; i < D_800A5360; i++) {
        if (D_800D6D80[i].x == gx && D_800D6D80[i].y == gy) {
            RR_collideNodePush(&D_800D6D80[i].head, n);
            break;
        }
    }
    if (i == D_800A5360) {
        D_800D6D80[i].x = gx;
        D_800D6D80[i].y = gy;
        D_800D6D80[i].head = NULL;
        RR_collideNodePush(&D_800D6D80[i].head, n);
        D_800A5360++;
    }
}

void RR_collideStaticAdd(CollideNode *n, f32 x, f32 y) {
    f32 half = (D_800DEA8C * D_800DACD0) >> 1;
    f32 fx = x * 4.0f + half;
    f32 fy = y * 4.0f + half;
    s32 cx = fx / D_800DACD0;
    s32 sx = (s32)(fx - cx * D_800DACD0) * 8 / D_800DACD0;
    s32 cy = fy / D_800DACD0;
    s32 sy = (s32)(fy - cy * D_800DACD0) * 8 / D_800DACD0;
    s32 cell = cx * D_800DEA8C + cy;
    s32 i;

    for (i = 0; i < D_800A5364; i++) {
        if (D_800D6B40[i].cell == cell && D_800D6B40[i].x == sx && D_800D6B40[i].y == sy) {
            RR_collideNodePush(&D_800D6B40[i].head, n);
            break;
        }
    }
    if (i == D_800A5364) {
        D_800D6B40[i].cell = cell;
        D_800D6B40[i].x = sx;
        D_800D6B40[i].y = sy;
        D_800D6B40[i].head = NULL;
        RR_collideNodePush(&D_800D6B40[i].head, n);
        D_800A5364++;
    }
}

void RR_collideMovingRun(void) {
    s32 i;
    s32 j;
    CollideNode *a;
    CollideNode *b;

    for (i = 0; i < D_800A5360; i++) {
        for (a = D_800D6D80[i].head; a != NULL; a = a->next) {
            for (b = a->next; b != NULL; b = b->next) {
                D_800A537C[a->type][b->type](a->owner, b->owner);
            }
        }
        for (j = 0; j < D_800A5360; j++) {
            if (D_800D6D80[j].y == D_800D6D80[i].y && D_800D6D80[j].x + 1 == D_800D6D80[i].x) {
                for (a = D_800D6D80[i].head; a != NULL; a = a->next) {
                    for (b = D_800D6D80[j].head; b != NULL; b = b->next) {
                        D_800A537C[a->type][b->type](a->owner, b->owner);
                    }
                }
            }
            if (D_800D6D80[j].y + 1 == D_800D6D80[i].y && D_800D6D80[j].x + 1 >= D_800D6D80[i].x
                && D_800D6D80[j].x - 1 <= D_800D6D80[i].x) {
                for (a = D_800D6D80[i].head; a != NULL; a = a->next) {
                    for (b = D_800D6D80[j].head; b != NULL; b = b->next) {
                        D_800A537C[a->type][b->type](a->owner, b->owner);
                    }
                }
            }
        }
    }
}

// a's blow lands on b.
void func_80061224(Racer *a, Racer *b, f32 hit) {
    AttackMove *move = a->bike->unk568;
    Bike *k = b->bike;

    func_80063B50(&a->events, 1, b->name, a->bike->unk564);
    if (b->unk20 == 7) {
        func_80063B50(&a->events, 0x1E, b->name, a->bike->unk564);
    }
    func_80063B50(&b->events, 2, a->name, a->bike->unk564);
    if (a->unk20 == 7) {
        func_80063B50(&b->events, 0x1F, a->name, a->bike->unk564);
    }
    if (!b->unk26) {
        D_800B0AA8[b->unk8] = 15;
    }
    if (b->bike->unk57C && k->unk310 > 0.0f) {
        if (move->unk48) {
            func_80063B50(&b->events, 0x24, a->name, a->bike->unk564);
            k->unk5CC = hit;
            k->unk5C4 = g_frame_dt;
            func_80056330(a->bike, k);
            hit = 0.0f;
        }
        if (move->unk4A) {
            func_80063B50(&b->events, 0x25, a->name, a->bike->unk564);
            k->unk5C8 = hit;
            k->unk5C4 = g_frame_dt;
            func_80056330(a->bike, k);
            hit = 0.0f;
        }
        if (hit < k->unk30C) {
            k->unk310 -= hit;
            if (k->unk310 < 0.0f) {
                k->unk310 = 0.0f;
            }
        } else {
            k->unk310 = 0.0f;
        }
        if (k->unk310 == 0.0f) {
            func_80063B50(&a->events, 3, b->name, a->bike->unk564);
            func_800642A8(a, b);
            if (b->unk20 == 7) {
                func_80063B50(&a->events, 0x20, b->name, a->bike->unk564);
            } else if (b->unk20 == a->unk20) {
                func_80063B50(&a->events, 0x22, b->name, a->bike->unk564);
            } else {
                func_80063B50(&a->events, 0x23, b->name, a->bike->unk564);
            }
            func_80063B50(&b->events, 4, a->name, a->bike->unk564);
            func_80055224(a, b);
            if (a->unk20 == 7) {
                func_80063B50(&b->events, 0x16, a->name, a->bike->unk564);
                if (b->info->unk48) {
                    b->info->unk4C = 1;
                    b->info->unk48 = 0;
                    b->unk28 += (u32)(D_800D7620.unk50 * 100.0f);
                    if (!b->unk26) {
                        D_800D7620.unk28--;
                        if (D_800A1574[a->unk1C].unk0) {
                            D_8009F05C = 1;
                        } else {
                            D_8009F05C = 2;
                        }
                    }
                    D_800D7620.perps--;
                    D_800D7620.unk34++;
                }
            }
            if (k->unk10.time > 0.0f) {
                if (k->unk10.unk0 != a) {
                    func_80063B50(&k->unk10.unk0->events, 8, b->name, a->bike->unk564);
                }
            }
            b->rider->unkA8.racer = a;
            b->rider->unkA8.unkC = 0;
            k->unk10.racer = a;
            k->unk10.unkC = 0;
        } else {
            func_80055184(a, b);
            b->rider->unkA8.time = 2.0f;
            b->rider->unkA8.racer = NULL;
            b->rider->unkA8.unkC = 0;
            k->unk10.unkC = 0;
            k->unk10.time = 2.0f;
            k->unk10.racer = NULL;
        }
        b->bike->unk10.unk0 = a;
        b->rider->unkA8.unk0 = a;
        if (hit > 0.0f) {
            func_80056330(a->bike, k);
            D_800B0AA8[b->unk8] = 10;
        }
    }
}

// a runs into b's bike.
void func_800616BC(Racer *a, Racer *b, f32 hit) {
    Bike *k = b->bike;
    s32 n;

    if (k->unk57C && k->unk310 > 0.0f) {
        if (hit < k->unk30C) {
            k->unk310 -= hit * hit * 0.001f;
            if (k->unk310 < 0.0f) {
                k->unk310 = 0.0f;
            }
        } else {
            k->unk310 = 0.0f;
        }
        if (k->unk310 == 0.0f) {
            func_80063B50(&b->events, 4, a->name, 0);
            func_80055224(a, b);
            if (b->bike->unk10.time > 0.0f) {
                if (b->bike->unk10.unk0 != a) {
                    func_80063B50(&b->bike->unk10.unk0->events, 8, b->name, 0);
                }
            }
            b->rider->unkA8.unk0 = a;
            b->bike->unk10.unk0 = a;
            if (a->rider->unkA8.racer != NULL) {
                if (a->rider->unkA8.racer != a) {
                    func_80063B50(&a->rider->unkA8.racer->events, 3, b->name, 0);
                    func_800642A8(a, b);
                    func_80063B50(&a->rider->unkA8.racer->events, 9, b->name, 0);
                    n = a->rider->unkA8.unkC + 1;
                    func_80063B14(&a->rider->unkA8.racer->events, 0xB, n);
                    b->rider->unkA8.racer = a->rider->unkA8.racer;
                    b->rider->unkA8.unkC = n;
                    b->bike->unk10.racer = a->rider->unkA8.racer;
                    b->bike->unk10.unkC = n;
                } else {
                    func_80063B50(&a->events, 3, b->name, 0);
                    func_80063B50(&a->events, 0xC, b->name, 0);
                    func_800642A8(a, b);
                    b->rider->unkA8.racer = a;
                    b->rider->unkA8.unkC = 0;
                    b->bike->unk10.racer = a;
                    b->bike->unk10.unkC = 0;
                }
            } else {
                func_80063B50(&a->events, 3, b->name, 0);
                func_800642A8(a, b);
                b->rider->unkA8.racer = a;
                b->rider->unkA8.unkC = 0;
                b->bike->unk10.racer = a;
                b->bike->unk10.unkC = 0;
            }
        } else {
            b->bike->unk10.unk0 = a;
            b->rider->unkA8.unk0 = a;
            if (a->rider->unkA8.racer != NULL && a->rider->unkA8.racer != a && a->rider->unkA8.racer != b) {
                b->rider->unkA8.time = 2.0f;
                b->bike->unk10.time = 2.0f;
                b->rider->unkA8.racer = a->rider->unkA8.racer;
                b->rider->unkA8.unkC = a->rider->unkA8.unkC + 1;
                b->bike->unk10.racer = a->rider->unkA8.racer;
                b->bike->unk10.unkC = a->rider->unkA8.unkC + 1;
            } else {
                b->bike->unk10.time = 2.0f;
                b->bike->unk10.racer = NULL;
                b->rider->unkA8.unkC = 0;
                b->bike->unk10.unkC = 0;
                b->rider->unkA8.time = 2.0f;
                b->rider->unkA8.racer = NULL;
            }
        }
    }
}

// a bumps b: notes who is to blame if b crashes soon.
void func_800619B0(Racer *a, Racer *b, f32 hit) {
    if (b->bike->unk57C && b->bike->unk310 > 0.0f && b->rider->unkA8.racer == NULL) {
        b->bike->unk10.unk0 = a;
        b->rider->unkA8.unk0 = a;
        if (a->rider->unkA8.racer != NULL) {
            b->rider->unkA8.time = 2.0f;
            b->bike->unk10.time = 2.0f;
            if (a->rider->unkA8.racer != a && a->rider->unkA8.racer != b) {
                b->rider->unkA8.racer = a->rider->unkA8.racer;
                b->rider->unkA8.unkC = a->rider->unkA8.unkC + 1;
                b->bike->unk10.racer = a->rider->unkA8.racer;
                b->bike->unk10.unkC = a->rider->unkA8.unkC + 1;
            } else {
                b->rider->unkA8.racer = a;
                b->rider->unkA8.unkC = 0;
                b->bike->unk10.racer = a;
                b->bike->unk10.unkC = 0;
            }
        } else {
            b->bike->unk10.time = 2.0f;
            b->bike->unk10.racer = NULL;
            b->bike->unk10.unkC = 0;
            b->rider->unkA8.time = 2.0f;
            b->rider->unkA8.racer = NULL;
            b->rider->unkA8.unkC = 0;
        }
    }
}

void func_80061AD8(Racer *a, Racer *b, f32 hit) {
    if (b->bike->unk57C && b->bike->unk310 > 0.0f) {
        b->bike->unk10.unk0 = a;
        b->rider->unkA8.unk0 = a;
        b->bike->unk10.time = 2.0f;
        b->bike->unk10.racer = a;
        b->bike->unk10.unkC = -1;
        b->rider->unkA8.time = 2.0f;
        b->rider->unkA8.racer = a;
        b->rider->unkA8.unkC = -1;
    }
}

void RR_nearestRacersReset(void) {
    u32 i;
    Racer *racers = D_800D8570;
    Bike *k;

    for (i = 0; i < D_800A656C; i++) {
        if (racers[i].unk24) {
            k = racers[i].bike;
            k->unk318 = 10000.0f;
            k->unk314 = NULL;
            k->unk320 = 11000.0f;
            k->unk31C = NULL;
        }
    }
}

// Everything in the static grid against the placed objects of D_800A1460. One that sets off a bike
// event (func_8004AB98) does so once and is removed.
void RR_collidePlacedRun(void) {
    Vec3f v0;
    Vec3f v1;
    Inst *inst;
    Inst *next;
    s32 taken;
    DfSub *d;
    CollideNode *n;
    Rider *r;
    Bike *k;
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

    inst = D_800A1460;
    while (inst != NULL) {
        cell = (s32)((inst->owner.link->pos.x * 4.0f + ((D_800DEA8C * D_800DACD0) >> 1)) / D_800DACD0) * D_800DEA8C
             + (s32)((inst->owner.link->pos.y * 4.0f + ((D_800DEA8C * D_800DACD0) >> 1)) / D_800DACD0);
        taken = 0;
        next = inst->next;
        if (D_800DDEA4[cell].type != 5) {
            inst = next;
            continue;
        }
        if (inst->type == 5) {
            d = &D_800DF210[inst->unk40]->sub;
        } else {
            d = &D_800A547C;
        }
        if (d->unkC) {
            v0.x = -d->unk6 * 0.005f;
            v0.y = -d->unk8 * 0.005f;
            v0.z = 0.0f;
            v1.x = d->unk6 * 0.005f;
            v1.y = -d->unk8 * 0.005f;
            v1.z = 0.0f;
            RR_quatRotate(&inst->model->xform->rot, &v0, &v0);
            RR_quatRotate(&inst->model->xform->rot, &v1, &v1);
            RR_vec3Add(&v0, &inst->owner.link->pos, &v0);
            RR_vec3Add(&v1, &inst->owner.link->pos, &v1);
            hgt = d->unkA * 0.01f;
            depth = d->unk8 * 0.01f;
            for (i = 0; i < D_800A5364; i++) {
                cell = D_800D6B40[i].cell;
                if (D_800DDEA4[cell].type == 5) {
                    cx = cell / D_800DEA8C;
                    cy = cell % D_800DEA8C;
                    x = D_800DACD0 * cx - ((D_800DEA8C * D_800DACD0) >> 1);
                    y = D_800DACD0 * cy - ((D_800DEA8C * D_800DACD0) >> 1);
                    x *= 0.25f;
                    y *= 0.25f;
                    x += D_800D6B40[i].x * 31.25f;
                    y += D_800D6B40[i].y * 31.25f;
                    if (!(inst->owner.link->pos.x + 10.0f < x) && !(inst->owner.link->pos.x - 10.0f > x + 31.25f)
                        && !(inst->owner.link->pos.y + 10.0f < y) && !(inst->owner.link->pos.y - 10.0f > y + 31.25f)) {
                        n = D_800D6B40[i].head;
                        while (n != NULL) {
                            if (n->type == 1) {
                                r = n->owner;
                                hit = func_8004D168(r, &v0, &v1, hgt, depth);
                                if (hit > 100.0f) {
                                    r->unk81A = 1;
                                    RR_sfxCrash(r, hit);
                                    D_800B0AA8[r->racer->unk8] = 10;
                                }
                            } else if (n->type == 2) {
                                k = n->owner;
                                hit = func_8004C8F4(&k->body, &v0, &v1, hgt, depth);
                                if (k->unk576 && !k->unk57A && func_8004C8F4(&k->attack.weapon, &v0, &v1, hgt, depth) != 0.0f) {
                                    k->unk57A = 1;
                                    func_800565BC(k, hit);
                                }
                            } else if (n->type == 3) {
                                prop = n->owner;
                                func_8004C8F4(&prop->body, &v0, &v1, hgt, depth);
                            }
                            n = n->next;
                        }
                    }
                }
            }
        } else {
            for (i = 0; i < D_800A5364; i++) {
                cell = D_800D6B40[i].cell;
                if (D_800DDEA4[cell].type == 5) {
                    cx = cell / D_800DEA8C;
                    cy = cell % D_800DEA8C;
                    x = D_800DACD0 * cx - ((D_800DEA8C * D_800DACD0) >> 1);
                    y = D_800DACD0 * cy - ((D_800DEA8C * D_800DACD0) >> 1);
                    x *= 0.25f;
                    y *= 0.25f;
                    x += D_800D6B40[i].x * 31.25f;
                    y += D_800D6B40[i].y * 31.25f;
                    if (!(inst->owner.link->pos.x + 10.0f < x) && !(inst->owner.link->pos.x - 10.0f > x + 31.25f)
                        && !(inst->owner.link->pos.y + 10.0f < y) && !(inst->owner.link->pos.y - 10.0f > y + 31.25f)) {
                        n = D_800D6B40[i].head;
                        while (n != NULL) {
                            if (n->type == 1) {
                                if (d->unkE != 0xDEAD) {
                                    r = n->owner;
                                    hit = func_8004A6E8(r, &inst->owner.link->pos, d->unk6 * 0.005f, d->unkA * 0.01f, 1.0f);
                                    if (hit > 100.0f) {
                                        r->unk81A = 1;
                                        func_80056F2C(r, hit);
                                        D_800B0AA8[r->racer->unk8] = 10;
                                    }
                                }
                            } else if (n->type == 2) {
                                if (d->unkE != 0xDEAD) {
                                    k = n->owner;
                                    func_8004A378(&k->body, &inst->owner.link->pos, d->unk6 * 0.005f, d->unkA * 0.01f, 1.0f);
                                    if (k->unk576 && !k->unk57A && func_8004A378(&k->attack.weapon, &inst->owner.link->pos, d->unk6 * 0.005f, d->unkA * 0.01f, 1.0f) != 0.0f) {
                                        k->unk57A = 1;
                                    }
                                } else {
                                    k = n->owner;
                                    if (func_8004AB98(k, &inst->owner.link->pos, d->unk6 * 0.005f, d->unkA * 0.01f, inst->unk40)) {
                                        taken = 1;
                                    }
                                }
                            } else if (n->type == 3) {
                                if (d->unkE != 0xDEAD) {
                                    prop = n->owner;
                                    func_8004A378(&prop->body, &inst->owner.link->pos, d->unk6 * 0.005f, d->unkA * 0.01f, 1.02f);
                                }
                            }
                            n = n->next;
                        }
                    }
                }
            }
        }
        if (taken) {
            D_800A640C--;
            if (inst == D_800A1460) {
                RR_instListFreeHead(&inst);
                D_800A1460 = inst;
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
    Rider *r;
    Bike *k;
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

    for (i = 0; i < D_800A5364; i++) {
        cell = D_800D6B40[i].cell;
        if (D_800DDEA4[cell].type != 5) {
            continue;
        }
        sub = D_800D6B40[i].x * 8 + D_800D6B40[i].y;
        block = D_800DDE98[cell].data;
        if (block != NULL) {
            e = block->lists;
            e += sub;
            if (*e != 0) {
                list = (SceneryList *)((u8 *)e + *e);
                q = list->items;
                for (j = 0; j < list->count; j++, q++) {
                    item = (SceneryItem *)((u8 *)q - *q);
                    ent = D_800DF210[item->kind];
                    d = &ent->sub;
                    if (d->unkC) {
                        v0.x = -d->unk6 * 0.005f;
                        v0.y = -d->unk8 * 0.005f;
                        v0.z = 0.0f;
                        v1.x = d->unk6 * 0.005f;
                        v1.y = -d->unk8 * 0.005f;
                        v1.z = 0.0f;
                        RR_quatRotate(&item->rot, &v0, &v0);
                        RR_quatRotate(&item->rot, &v1, &v1);
                        RR_vec3Add(&v0, &item->pos, &v0);
                        RR_vec3Add(&v1, &item->pos, &v1);
                        hgt = d->unkA * 0.01f;
                        depth = d->unk8 * 0.01f;
                        n = D_800D6B40[i].head;
                        while (n != NULL) {
                            if (n->type == 1) {
                                r = n->owner;
                                hit = func_8004D168(r, &v0, &v1, hgt, depth);
                                if (hit > 100.0f) {
                                    r->unk81A = 1;
                                    if (item->kind == 0x7D || item->kind == 0x83) {
                                        func_80056B04(r, hit);
                                    } else if (item->kind == 0x82) {
                                        func_80056BA8(r, hit);
                                    }
                                    RR_sfxCrash(r, hit);
                                    D_800B0AA8[r->racer->unk8] = 10;
                                }
                            } else if (n->type == 2) {
                                k = n->owner;
                                hit = func_8004C8F4(&k->body, &v0, &v1, hgt, depth);
                                if (k->unk576 && !k->unk57A && func_8004C8F4(&k->attack.weapon, &v0, &v1, hgt, depth) != 0.0f) {
                                    k->unk57A = 1;
                                    func_800565BC(k, hit);
                                }
                            } else if (n->type == 3) {
                                prop = n->owner;
                                func_8004C8F4(&prop->body, &v0, &v1, hgt, depth);
                            }
                            n = n->next;
                        }
                    } else {
                        depth = 1.0f;
                        if (ent->unk4 == 1 && item->height < 2.0f) {
                            depth = 0.33f;
                        }
                        hgt = d->unk6 * 1.41f * 0.005f;
                        n = D_800D6B40[i].head;
                        while (n != NULL) {
                            if (n->type == 1) {
                                r = n->owner;
                                hit = func_8004A6E8(r, &item->pos, hgt, item->height, depth);
                                if (hit > 100.0f) {
                                    r->unk81A = 1;
                                    func_80056F2C(r, hit);
                                    D_800B0AA8[r->racer->unk8] = 10;
                                }
                            } else if (n->type == 2) {
                                k = n->owner;
                                func_8004A378(&k->body, &item->pos, hgt, item->height, depth);
                                if (k->unk576 && !k->unk57A && func_8004A378(&k->attack.weapon, &item->pos, hgt, item->height, depth) != 0.0f) {
                                    k->unk57A = 1;
                                }
                            } else if (n->type == 3) {
                                prop = n->owner;
                                func_8004A378(&prop->body, &item->pos, hgt, item->height, depth);
                            }
                            n = n->next;
                        }
                    }
                }
            }
        }
        data = D_800DDEA4[cell].data;
        if (data->unkE != 0 && data->wall_offset != 0) {
            e2 = (u16 *)((u8 *)data + data->wall_offset) + sub;
            if (*e2 != 0) {
                walls = (WallList *)((u8 *)e2 + *e2);
                p0 = (u16 *)((u8 *)walls + walls->lists[0]);
                for (j = 0; j < walls->count[0]; p0++, j++) {
                    w = (Wall *)((u8 *)p0 - *p0);
                    n = D_800D6B40[i].head;
                    if (w->kind == 0) {
                        v0.x = (w->u.edge.x0 + data->origin_x) * 0.25f;
                        v0.y = (w->u.edge.y0 + data->origin_y) * 0.25f;
                        v0.z = w->u.edge.z0 * 0.25f * 0.5f;
                        v1.x = (w->u.edge.x1 + data->origin_x) * 0.25f;
                        v1.y = (w->u.edge.y1 + data->origin_y) * 0.25f;
                        v1.z = w->u.edge.z1 * 0.25f * 0.5f;
                        hgt = w->u.edge.h * 0.25f * 0.5f;
                        while (n != NULL) {
                            if (n->type == 1) {
                                r = n->owner;
                                hit = func_8004B758(r, &v0, &v1, hgt);
                                if (hit > 100.0f) {
                                    r->unk81A = 1;
                                    func_80056F10(r, hit);
                                    D_800B0AA8[r->racer->unk8] = 10;
                                }
                            } else if (n->type == 2) {
                                k = n->owner;
                                func_8004B2E4(&k->body, &v0, &v1, hgt);
                                if (k->unk576 && !k->unk57A && func_8004B2E4(&k->attack.weapon, &v0, &v1, hgt) != 0.0f) {
                                    k->unk57A = 1;
                                }
                            } else if (n->type == 3) {
                                prop = n->owner;
                                func_8004B2E4(&prop->body, &v0, &v1, hgt);
                            }
                            n = n->next;
                        }
                    }
                }
                p1 = (u16 *)((u8 *)walls + walls->lists[1]);
                for (j = 0; j < walls->count[1]; p1++, j++) {
                    w = (Wall *)((u8 *)p1 - *p1);
                    n = D_800D6B40[i].head;
                    if (w->kind == 1) {
                        v0.x = (w->u.box.x0 + data->origin_x) * 0.25f;
                        v0.y = (w->u.box.y0 + data->origin_y) * 0.25f;
                        v0.z = w->u.box.z * 0.25f * 0.5f;
                        v1.x = (w->u.box.x1 + data->origin_x) * 0.25f;
                        v1.y = (w->u.box.y1 + data->origin_y) * 0.25f;
                        v1.z = w->u.box.z * 0.25f * 0.5f;
                        hgt = w->u.box.h * 0.25f * 0.5f;
                        depth = w->unk0;
                        while (n != NULL) {
                            if (n->type == 1) {
                                r = n->owner;
                                hit = func_8004CBFC(r, &v0, &v1, hgt, depth);
                                if (hit > 100.0f) {
                                    r->unk81A = 1;
                                    RR_sfxCrash(r, hit);
                                    D_800B0AA8[r->racer->unk8] = 10;
                                }
                            } else if (n->type == 2) {
                                k = n->owner;
                                hit = func_8004C8F4(&k->body, &v0, &v1, hgt, depth);
                                if (k->unk576 && !k->unk57A && func_8004C8F4(&k->attack.weapon, &v0, &v1, hgt, depth) != 0.0f) {
                                    k->unk57A = 1;
                                    func_800565BC(k, hit);
                                }
                            } else if (n->type == 3) {
                                prop = n->owner;
                                func_8004C8F4(&prop->body, &v0, &v1, hgt, depth);
                            }
                            n = n->next;
                        }
                    }
                }
                p2 = (u16 *)((u8 *)walls + walls->lists[2]);
                for (j = 0; j < walls->count[2]; p2++, j++) {
                    w = (Wall *)((u8 *)p2 - *p2);
                    n = D_800D6B40[i].head;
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
                            if (n->type == 1) {
                                r = n->owner;
                                hit = func_8004BF5C(&r->body, &v0, &v1, &v2);
                                if (hit > 100.0f) {
                                    r->unk81A = 1;
                                    RR_sfxCrash(r, hit);
                                    D_800B0AA8[r->racer->unk8] = 10;
                                }
                            } else if (n->type == 2) {
                                k = n->owner;
                                hit = func_8004BF5C(&k->body, &v0, &v1, &v2);
                                if (k->unk576 && !k->unk57A && func_8004BF5C(&k->attack.weapon, &v0, &v1, &v2) != 0.0f) {
                                    k->unk57A = 1;
                                    func_800565BC(k, hit);
                                }
                            } else if (n->type == 3) {
                                prop = n->owner;
                                func_8004BF5C(&prop->body, &v0, &v1, &v2);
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

void func_80063234(Rider *r) {
    s32 i;

    for (i = 0; i < 5; i++) {
        r->unk564[i] = NULL;
        r->unk578[i] = 0;
    }
}

// Files what is hit by standing things and runs the static tests.
void func_80063264(void) {
    Racer *racers = D_800D8570;
    u32 i;
    Rider *r;
    Bike *k;
    Inst *p;
    Prop *q;

    for (i = 0; i < D_800A656C; i++) {
        if (racers[i].unk24) {
            r = racers[i].rider;
            k = racers[i].bike;
            func_80063234(r);
            r->unk81A = 0;
            if (r->unk818 == 1) {
                r->unk818 = 2;
            } else if (r->unk818 == 2) {
                r->unk818 = 3;
            } else {
                r->unk818 = 0;
            }
            RR_collideStaticAdd(&r->link[1], r->body.pos_next.x, r->body.pos_next.y);
            RR_collideStaticAdd(&k->link[1], k->body.pos_next.x, k->body.pos_next.y);
        }
    }
    for (p = D_800A1458; p != NULL; p = p->next) {
        q = p->owner.prop;
        if (q->unk8 && (q->unkC == 2 || q->unkC == 4)) {
            RR_collideStaticAdd(&q->link[1], q->body.pos_next.x, q->body.pos_next.y);
        }
    }
    RR_collideStaticRun();
}

// Files everything that can hit each other and runs those tests.
void func_800633C8(void) {
    Racer *racers = D_800D8570;
    u32 i;
    Rider *r;
    Bike *k;
    Inst *p;
    Prop *q;
    Traffic *v;

    RR_nearestRacersReset();
    for (i = 0; i < D_800A656C; i++) {
        if (racers[i].unk24) {
            r = racers[i].rider;
            k = racers[i].bike;
            RR_collideMovingAdd(&r->link[0], r->body.pos_next.x, r->body.pos_next.y);
            RR_collideMovingAdd(&k->link[0], k->body.pos_next.x, k->body.pos_next.y);
        }
    }
    for (p = D_800A1458; p != NULL; p = p->next) {
        q = p->owner.prop;
        if (q->unk8) {
            RR_collideMovingAdd(&q->link[0], q->body.pos_next.x, q->body.pos_next.y);
        }
    }
    for (p = D_800A145C; p != NULL; p = p->next) {
        v = p->owner.traffic;
        if (v->unk334) {
            RR_collideMovingAdd(&v->link, v->body.pos.x, v->body.pos.y);
        }
    }
    RR_collideMovingRun();
}

void RR_collideAll(void) {
    Racer *racers = D_800D8570;
    u32 i;

    RR_collideGridsReset();
    func_80063264();
    func_800633C8();
    for (i = 0; i < D_800A656C; i++) {
        if (racers[i].unk24 && racers[i].bike->unk57C) {
            func_80036AD8(racers[i].bike, racers[i].rider);
        }
    }
}
