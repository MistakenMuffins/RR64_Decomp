// Bikes (0x80034F60 - 0x80037AB0): setting up a bike's rigid body and its two wheel contacts,
// gravity and drag, the wheel/ground forces, the rider getting on and off, and bike events.
#include "common.h"
#include "include_asm.h"
#include "body.h"
#include "obj.h"

struct Rider;

typedef struct BikeModel {
    u8 pad0[8];
    s32 unk8;
    u8 padC[0x1A];
    u16 unk26;
    u8 pad28[0xF0];
} BikeModel;   // 0x118 bytes

typedef struct Bike {
    s32 unk0;
    BikeModel *model;
    s32 unk8;
    s32 kind;
    u8 unk10[0x10];
    s32 unk20;
    s32 unk24;
    Body body;
    u8 pad1B4[0x68];
    Vec3f unk21C;
    f32 unk228;
    f32 unk22C;
    Obj wheel[2];
    u16 unk308;
    u8 pad30A[2];
    f32 unk30C;
    f32 unk310;
    f32 unk314;
    f32 unk318;
    f32 unk31C;
    f32 unk320;
    u8 pad324[0x214];
    void *unk538;
    Vec3f unk53C;
    f32 unk548;
    f32 unk54C;
    f32 unk550;
    f32 unk554;
    f32 unk558;
    f32 unk55C;
    u8 pad560[8];
    void *unk568;
    f32 unk56C;
    u16 unk570;
    u16 unk572;
    u16 unk574;
    u16 unk576;
    u16 unk578;
    u16 unk57A;
    u16 unk57C;
    u16 unk57E;
    u16 unk580;
    u8 pad582[2];
    struct Rider *rider;
    u8 pad588[0x10];
    s32 unk598;
    struct Bike *unk59C;
    s32 unk5A0;
    s32 unk5A4;
    struct Bike *unk5A8;
    s32 unk5AC;
    s32 unk5B0;
    u16 unk5B4;
    u16 unk5B6;
    s32 unk5B8;
    s32 unk5BC;
    u8 pad5C0[4];
    s32 unk5C4;
    s32 unk5C8;
    s32 unk5CC;
    s32 unk5D0;
    s32 unk5D4;
    f32 unk5D8;
    Vec3f unk5DC;
} Bike;

typedef struct Rider {
    s32 unk0;
    u8 pad4[0x3C];
    f32 unk40;
    u8 pad44[4];
    f32 unk48;
    u8 pad4C[0xBC];
    Body body;
    u8 pad294[0x264];
    f32 unk4F8;
    f32 unk4FC;
    u8 pad500[0x2F6];
    u16 unk7F6;
    u16 unk7F8;
    u8 pad7FA[6];
    Bike *bike;
    u8 pad804[0x14];
    u16 unk818;
    u8 pad81A[0x1E];
    s16 unk838[16];
} Rider;

typedef struct BikeData {
    u8 pad0[0x720];
} BikeData;

extern BikeModel D_800D8570[];
extern BikeData D_800A55D0[];
extern f32 D_8009F260[4];
extern f32 D_8009F4B8;
extern f32 D_8009F4BC;
extern s32 D_800A4FA0[];

void RR_vec4Copy(Vec4f *src, Vec4f *dst);
void RR_vec3AddMaxLength(Vec3f *a, Vec3f *b, Vec3f *out);
void RR_bodyClearForces(Body *b);
void RR_bodyClearImpulses(Body *b);
s32 RR_randI(s32 n);
void func_80065240(void *p);
void func_80063654(void *p);
void func_8003EAAC(Body *b, s32 kind);
void func_80056144(s32 a, Bike *k);
void RR_bikeReset(Bike *k);
void func_80036218(Bike *k);
void func_80036B78(Bike *k);
f32 func_8003DFB4(Body *b, Vec3f *n, Vec3f *d, f32 e, s32 a4);
s32 func_800784B4(s32 id);
void func_800786A8(Vec3f *p, Vec3f *v, Vec3f *n, u16 surface, u16 a4);
void func_800565BC(Bike *k, f32 hit);

void RR_bikeBodyParams(Body *b, s32 kind) {
    b->mass = 40.0f;
    b->unk4 = 0.3f;
    b->unk8 = 0.9f;
    b->inertia.x = 28.0f;
    b->inertia.y = 28.0f;
    b->inertia.z = 7.0f;
    b->inv_inertia.x = 0.035714287f;
    b->inv_inertia.y = 0.035714287f;
    b->inv_inertia.z = 0.14285715f;
    b->unk24 = 1;
    b->unk28 = 0.25f;
    if (kind == 0) {
        b->unk2C = 2;
        b->unk34 = 0.0f;
        b->unk38 = 0.0f;
        b->unk54 = 0.3f;
        b->unk40 = 0.0f;
        b->unk58 = 0.25f;
        b->unk30 = -0.01f;
        b->unk3C = 0.22f;
        b->unk44 = 0.32f;
    } else if (kind == 1) {
        b->unk2C = 2;
        b->unk34 = 0.0f;
        b->unk54 = 0.3f;
        b->unk40 = 0.0f;
        b->unk58 = 0.25f;
        b->unk30 = -0.06f;
        b->unk38 = 0.08f;
        b->unk3C = 0.11f;
        b->unk44 = 0.42f;
    }
}

void RR_bikeBodyReset(Body *b, s32 kind) {
    RR_bikeBodyParams(b, kind);
    b->flags = 0;
    RR_vec3Zero(&b->pos);
    RR_vec3Zero(&b->vel);
    b->speed = 0.0f;
    RR_vec3Zero(&b->accel);
    RR_vec3Zero(&b->pos_next);
    RR_vec3Zero(&b->vel_next);
    b->speed_next = 0.0f;
    RR_vec3Zero(&b->ang_vel_next);
    RR_vec3Zero(&b->euler_next);
    b->axis_x_next.x = 1.0f;
    b->axis_x_next.y = 0.0f;
    b->axis_x_next.z = 0.0f;
    b->axis_z_next.x = 0.0f;
    b->axis_z_next.y = 0.0f;
    b->axis_z_next.z = 1.0f;
    b->axis_y_next.x = 0.0f;
    b->axis_y_next.y = 1.0f;
    b->axis_y_next.z = 0.0f;
    b->quat_next.x = 0.0f;
    b->quat_next.y = 0.0f;
    b->quat_next.z = 0.0f;
    b->quat_next.w = 1.0f;
    RR_vec3Zero(&b->force);
    RR_vec3Zero(&b->impulse);
    RR_vec3Zero(&b->euler);
    b->axis_x.x = 1.0f;
    b->axis_x.y = 0.0f;
    b->axis_x.z = 0.0f;
    b->axis_z.x = 0.0f;
    b->axis_z.y = 0.0f;
    b->axis_z.z = 1.0f;
    b->axis_y.x = 0.0f;
    b->axis_y.y = 1.0f;
    b->axis_y.z = 0.0f;
    b->quat.x = 0.0f;
    b->quat.y = 0.0f;
    b->quat.z = 0.0f;
    b->quat.w = 1.0f;
    RR_vec3Zero(&b->ang_vel);
    RR_vec3Zero(&b->ang_mom);
    RR_vec3Zero(&b->torque);
    RR_vec3Zero(&b->ang_impulse);
    RR_vec3Zero(&b->step);
    b->unk188 = 0;
}

// Not matching yet (register choice), attempt in nonmatching/bike.c. Its constants:
const f32 D_800042F0 = 3.4028235e38f;
const f32 D_800042F4 = 1.0f;
const f32 D_800042F8 = 30.0f;
const f32 D_800042FC = 0.2f;
INCLUDE_ASM("asm/nonmatchings/bike", RR_bikeReset);

void RR_bikeInit(Bike *k, s32 model, s32 a2) {
    k->unk0 = a2;
    k->model = &D_800D8570[model];
    k->unk5D4 = 0;
    k->unk5D8 = 0.0f;
    k->unk5BC = 0;
    k->unk538 = NULL;
    k->unk30C = 1100.0f;
    RR_bikeReset(k);
}

void func_80035354(Body *b) {
    b->unk2C = 2;
    b->unk54 = 0.35f;
    b->unk58 = 0.35f;
    b->unk30 = 0.04f;
    b->unk3C = 0.04f;
}

const f32 D_8000430C = -0.6f;
const f32 D_80004310 = 4.0f;
const f32 D_80004314 = 0.25f;
const f32 D_80004318 = 0.3f;
const f32 D_8000431C = 0.3f;
const f32 D_80004320 = 0.6f;
const f32 D_80004324 = 4.0f;
const f32 D_80004328 = 0.25f;
const f32 D_8000432C = 0.3f;
const f32 D_80004330 = 0.3f;
const f32 D_80004334 = 0.15f;
const f32 D_80004338 = 0.15f;
const f32 D_8000433C = 20.0f;
const f32 D_80004340 = 10.0f;
const f32 D_80004344 = 8.0f;
const f32 D_80004348 = 10.0f;
const f32 D_8000434C = 8.0f;
const f32 D_80004350 = -0.3f;
const f32 D_80004354 = 0.15f;
const f32 D_80004358 = 0.5f;
INCLUDE_ASM("asm/nonmatchings/bike", RR_bikeWheelContacts);

void RR_bikeWheelHeights(Bike *k) {
    Body *b;
    Vec3f p;
    Vec3f q;

    b = &k->body;
    RR_vec3Copy(&k->body.pos_next, &p);
    p.x += b->axis_z_next.x * -0.6f;
    p.y += b->axis_z_next.y * -0.6f;
    p.z += b->axis_z_next.z * -0.6f;
    k->wheel[0].x = p.x * 4.0f;
    k->wheel[0].y = p.y * 4.0f;
    k->wheel[0].z = (p.z + b->unk8) * 4.0f;
    RR_objUpdateGround(&k->wheel[0]);
    RR_vec3Copy(&k->wheel[0].normal, &k->unk21C);
    k->unk228 = k->wheel[0].z * 0.25f - (p.z - 0.3f);
    RR_vec3Copy(&k->body.pos_next, &q);
    q.x += b->axis_z_next.x * 0.6f;
    q.y += b->axis_z_next.y * 0.6f;
    q.z += b->axis_z_next.z * 0.6f;
    k->wheel[1].x = q.x * 4.0f;
    k->wheel[1].y = q.y * 4.0f;
    k->wheel[1].z = (q.z + b->unk8) * 4.0f;
    RR_objUpdateGround(&k->wheel[1]);
    k->unk22C = k->wheel[1].z * 0.25f - (q.z - 0.3f);
    if (k->unk228 > 8.0f && k->unk22C < 2.0f) {
        k->unk22C = k->unk228;
        k->wheel[0].unk18 = 0;
        k->wheel[0].prev_tri[0] = NULL;
        k->wheel[1].unk18 = 0;
        k->wheel[1].prev_tri[0] = NULL;
    } else if (k->unk22C > 8.0f && k->unk228 < 2.0f) {
        k->unk228 = k->unk22C;
        k->wheel[0].unk18 = 0;
        k->wheel[0].prev_tri[0] = NULL;
        k->wheel[1].unk18 = 0;
        k->wheel[1].prev_tri[0] = NULL;
    }
}

const f32 D_80004380 = 0.25f;
const f32 D_80004384 = 0.25f;
const f32 D_80004388 = -0.3f;
const f32 D_8000438C = 0.25f;
const f32 D_80004390 = -0.3f;
const f32 D_80004394 = 0.25f;
const f32 D_80004398 = -0.15f;
const f32 D_8000439C = 0.25f;
const f32 D_800043A0 = 1.0f;
const f32 D_800043A4 = 0.5f;
const f32 D_800043A8 = 0.25f;
const f32 D_800043AC = -0.3f;
INCLUDE_ASM("asm/nonmatchings/bike", func_80035AF0);

INCLUDE_ASM("asm/nonmatchings/bike", func_80036218);

void RR_bikeGravityDrag(Bike *k) {
    Body *b;
    Vec3f v;
    f32 len;
    f32 f;

    b = &k->body;
    if (k->unk57C == 0) {
        if (k->unk20 == 3) {
            b->force.z -= k->body.mass * D_8009F260[1];
        } else {
            b->force.z -= k->body.mass * D_8009F260[0];
            RR_vec3Copy(&k->body.vel_next, &v);
            len = RR_vec3Normalize(&v);
            f = (D_8009F260[2] * len + D_8009F260[3] * len * len);
            f *= b->unk28;
            b->force.x -= f * v.x;
            b->force.y -= f * v.y;
            b->force.z -= f * v.z;
            RR_vec3Copy(&k->body.ang_vel_next, &v);
            len = RR_vec3Normalize(&v);
            f = (D_8009F260[2] * len + D_8009F260[3] * len * len);
            f *= b->unk28;
            b->torque.x -= f * v.x;
            b->torque.y -= f * v.y;
            b->torque.z -= f * v.z;
        }
        if (k->unk20 != 3) {
            func_80036218(k);
        }
    }
}

void func_80036AD8(Bike *k, Rider *r) {
    Vec3f d;
    Vec3f c;

    if (r->unk818 == 0) {
        RR_vec3Sub(&k->body.pos_next, &r->body.pos_next, &d);
        RR_vec3Cross(&d, &k->body.impulse, &c);
        RR_vec3AddMaxLength(&k->body.impulse, &r->body.impulse, &r->body.impulse);
        RR_vec3AddMaxLength(&k->body.ang_impulse, &r->body.ang_impulse, &r->body.ang_impulse);
        RR_vec3AddMaxLength(&c, &r->body.ang_impulse, &r->body.ang_impulse);
    }
}

const f32 D_800043B0 = -0.0f;
const f32 D_800043B4 = 0.5f;
const f32 D_800043B8 = 20.0f;
const f32 D_800043BC = 2.0f;
const f32 D_800043C0 = 0.9f;
const f32 D_800043C4 = 0.99f;
const f32 D_800043C8 = 0.98f;
const f32 D_800043CC = 25.0f;
const f32 D_800043D0 = 0.1f;
const f32 D_800043D4 = 0.25f;
const f32 D_800043D8 = 0.985f;
const f32 D_800043DC = 0.9f;
const f32 D_800043E0 = 1.0f;
const f32 D_800043E4 = 10.0f;
const f32 D_800043E8 = 1.0f;
const f32 D_800043EC = 72.0f;
const f32 D_800043F0 = -0.985f;
const f32 D_800043F4 = 3.15f;
INCLUDE_ASM("asm/nonmatchings/bike", func_80036B78);

void func_800373F0(Rider *r, Bike *k) {
    f32 s;

    s = 1.0f / k->body.mass;
    RR_bikeBodyParams(&k->body, k->kind);
    s *= k->body.mass;
    k->body.unk2C = 3;
    k->body.unk30 = 0.0f;
    k->body.unk54 = 0.32f;
    k->body.unk34 = 0.0f;
    k->body.unk38 = 0.0f;
    k->body.unk3C = 0.0f;
    k->body.unk44 = 0.6f;
    k->body.unk40 = 0.0f;
    k->body.unk48 = 0.0f;
    k->body.unk58 = 0.3f;
    k->body.unk50 = -0.6f;
    k->body.unk4C = 0.0f;
    k->body.unk5C = 0.28f;
    RR_vec3Scale(&k->body.force, &k->body.force, s);
    RR_vec3Scale(&k->body.impulse, &k->body.impulse, s);
    RR_vec3Scale(&k->body.torque, &k->body.torque, s);
    RR_vec3Scale(&k->body.ang_impulse, &k->body.ang_impulse, s);
    s = 1.0f / r->body.mass;
    func_8003EAAC(&r->body, r->unk0);
    s *= r->body.mass;
    RR_vec3Scale(&r->body.force, &r->body.force, s);
    RR_vec3Scale(&r->body.impulse, &r->body.impulse, s);
    RR_vec3Scale(&r->body.torque, &r->body.torque, s);
    RR_vec3Scale(&r->body.ang_impulse, &r->body.ang_impulse, s);
}

// The rider gets off: the bike gets its own mass back and the rider's spin. Not matching yet
// (register choice), attempt in nonmatching/bike.c. Its constants:
const f32 D_80004410 = 19.0f;
const f32 D_80004414 = 0.5f;
INCLUDE_ASM("asm/nonmatchings/bike", RR_bikeRiderGetOff);

void RR_bikeRiderMergeMass(Rider *r, Bike *k) {
    f32 m;
    f32 total;

    m = r->body.mass;
    total = m + k->body.mass;
    r->body.mass = total;
    m = total / m;
    RR_vec3Scale(&r->body.inertia, &r->body.inertia, m);
    RR_vec3Scale(&r->body.inv_inertia, &r->body.inv_inertia, 1.0f / m);
    k->body.mass = r->body.mass;
    RR_vec3Copy(&r->body.inertia, &k->body.inertia);
    RR_vec3Copy(&r->body.inv_inertia, &k->body.inv_inertia);
}

void RR_bikeRiderGetOn(Rider *r, Bike *k) {
    r->unk7F8 = 1;
    r->bike = k;
    k->unk57C = 1;
    k->rider = r;
    k->unk57E = 0;
    func_80063654(k->unk10);
    RR_bikeRiderMergeMass(r, k);
    RR_vec3Copy(&r->body.vel, &k->body.vel_next);
    func_80036B78(k);
}

s32 func_80037920(Bike *k, s32 n) {
    Rider *r = k->rider;

    if (r->unk838[n] < 4) {
        r->unk838[n] = r->unk838[n] + 1;
        k->unk5B0 = n;
        return 1;
    }
    return 0;
}

s32 RR_bikeEvent(Bike *k, s32 event) {
    s32 n = 0;
    s32 ok;

    switch (event) {
        case 1:
            k->unk5D4 = 1;
            k->unk5D8 = D_8009F4B8;
            break;
        case 2:
            k->unk5D4 = 2;
            k->unk5D8 = D_8009F4BC;
            break;
        case 3:
            k->rider->unk4F8 += 38.0f;
            if (k->rider->unk4F8 > k->rider->unk4FC) {
                k->rider->unk4F8 = k->rider->unk4FC;
            }
            break;
        case 11:
            n = 9;
            break;
        case 6:
            n = 4;
            break;
        case 7:
            n = 5;
            break;
        case 12:
            n = 10;
            break;
        case 16:
            n = 14;
            break;
        case 8:
            n = 6;
            break;
        case 5:
            n = 3;
            break;
        case 15:
            n = 13;
            break;
        case 10:
            n = 8;
            break;
        case 9:
            n = 7;
            break;
        case 14:
            n = 12;
            break;
        case 13:
            n = 11;
            break;
        case 4:
            n = 2;
            break;
    }
    if (n != 0) {
        ok = func_80037920(k, n);
    } else {
        ok = 1;
    }
    if (ok) {
        func_80056144(0, k);
    }
    return ok;
}
