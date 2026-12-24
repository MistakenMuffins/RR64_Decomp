#ifndef BIKE_H
#define BIKE_H

// Bikes and riders.
#include "common.h"
#include "body.h"
#include "obj.h"

struct Inst;
struct Node;
struct Bike;
struct Traffic;
struct Rider;
struct PoolF;
struct RacerInfo;
struct RacerEC;
struct Racer104;
struct RacerF4;
struct RacerF8;
struct RacerFC;
struct Racer100;

// Where a racer is on the track path (Racer.unkF0; see path.c).
typedef struct RacerF0 {
    f32 unk0;               // < 0: not on the path
    f32 unk4;
    s32 seg;                // path segment
    f32 dist;
    f32 t;
    Vec2f dir;
    Vec2f unk1C;
    u16 unk24;
} RacerF0;

// Something func_80063E88 draws over the view when unk0 is set: two pairs of coordinates,
// shown while unk4C / unk50 are above a threshold.
typedef struct RacerUnk88 {
    u16 unk0;
    s16 unk2;
    s16 unk4;
    s16 unk6;
    s16 unk8;
    char unkA[0x20];
    char unk2A[0x20];
    f32 unk4C;
    f32 unk50;
    u8 pad54[4];
} RacerUnk88;

// What has happened to a racer (0xB4 bytes): how often, by event number, and the message about the last one.
typedef struct RacerEvents {
    u16 count[45];
    RacerUnk88 msg;
} RacerEvents;

// One attack move (0x4C bytes, D_800A5584[rider kind][move]).
typedef struct AttackMove {
    s32 id;
    s32 unk4;
    f32 unk8;               // speed of the animation
    f32 unkC;
    f32 unk10;
    f32 unk14;
    f32 unk18;
    s32 unk1C;
    u16 unk20;
    u8 pad22[2];
    Vec3f reach;            // where the blow lands, in the rider's axes
    f32 unk30;
    f32 unk34;
    f32 unk38;              // radius of the blow
    s16 unk3C;              // animation of the weapon's model
    u16 unk3E;
    u16 unk40;
    u16 unk42;
    f32 unk44;
    u16 unk48;
    u16 unk4A;
} AttackMove;

// A racer's looks, by Racer.unk1C.
typedef struct SkinRef {
    u16 unk0;               // which of two builds
    s32 unk4;
} SkinRef;

extern SkinRef D_800A1574[];

// A racer (0x118 bytes, D_800D8570[]): the rider, the bike and the controls (who drives it).
typedef struct Racer {
    s32 unk0;
    s32 port;               // controller
    s32 unk8;
    char name[0xC];
    s32 unk18;
    s32 unk1C;
    s32 unk20;              // gang (D_800A222C's rows, RacerF4.unk9)
    u16 unk24;              // set for a slot in use
    u16 unk26;
    s32 unk28;
    RacerEvents events;
    struct Bike *bike;
    struct Rider *rider;
    struct RacerInfo *info;
    struct RacerEC *unkEC;
    RacerF0 *unkF0;
    struct RacerF4 *unkF4;
    struct RacerF8 *unkF8;
    struct RacerFC *unkFC;
    struct Racer100 *unk100;
    struct Racer104 *unk104;
    void (*unk108)(struct Racer *r);    // moves the racer along the path (RR_cpuFollowPath, func_8004EB6C and others)
    // Control hooks: unk10C reads the controls (NULL: none), unk110 applies them.
    void (*unk10C)(struct Racer *r, u16 *a, u16 *b, f32 *c, f32 *d, Vec3f *v);
    void (*unk110)(struct Racer *r, u16 a, u16 b, f32 c, f32 d, Vec3f *v);
    s32 unk114;
} Racer;

// A racer and a timer; all cleared when the timer runs out (func_80063668).
typedef struct HitInfo {
    Racer *unk0;            // who hit last
    Racer *racer;
    f32 time;
    s32 unkC;
} HitInfo;

// The attack a rider is making (0x210 bytes).
typedef struct RiderAttack {
    u32 move;               // in D_800A5584[rider kind]
    Body weapon;            // the weapon held, for its collisions
    Vec3f prev_pos;         // the weapon's pos of the last step
    s16 model;              // < 0: no weapon model shown
    u8 pad206[2];
    f32 damage;             // damage of a blow
    f32 push;               // the most it can push a body with
} RiderAttack;

typedef struct Rider {
    s32 unk0;
    Racer *racer;
    struct Inst *inst;
    s32 kind;
    HitInfo unk10;
    s32 unk20;
    u32 unk24;
    Body body;
    Vec3f unk21C;
    f32 unk228[2];          // how far his feet and head are into the ground (< 0: above it)
    Obj obj[2];             // ground under his feet, his head
    u16 unk308;
    u8 pad30A[2];
    f32 unk30C;
    f32 unk310;
    Racer *unk314;          // nearest racer to hit
    f32 unk318;             // and how far
    Racer *unk31C;          // the next nearest
    f32 unk320;
    RiderAttack attack;
    u16 unk534;
    u8 pad536[2];
    struct PoolF *unk538;   // the particles of the weapon's effect (NULL: none)
    Vec3f unk53C;
    f32 unk548;
    f32 unk54C;
    f32 unk550;
    f32 unk554;
    f32 unk558;
    f32 unk55C;
    u16 unk560;
    u8 pad562[2];
    s32 unk564;             // weapon held
    AttackMove *unk568;     // current move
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
    struct Bike *bike;
    u8 pad588[0x10];
    CollideNode link[2];    // in the moving grid, in the static grid
    s32 unk5B0;
    u16 unk5B4;
    u16 unk5B6;
    s32 unk5B8;
    struct Node *unk5BC;
    struct Rider *next;     // in the free list (pool.c)
    f32 unk5C4;
    f32 unk5C8;
    f32 unk5CC;
    s32 unk5D0;
    s32 unk5D4;
    f32 unk5D8;
    Vec3f unk5DC;
    u8 pad5E8[8];
} Rider; // 0x5F0

// A wheel of the bike and where it touches the ground (0xC8 bytes).
typedef struct BikeWheel {
    u16 unk0;
    u8 pad2[2];
    f32 unk4;
    f32 unk8;
    f32 unkC;
    f32 unk10;
    s32 unk14;
    f32 unk18;
    f32 unk1C;
    u32 unk20;
    u32 unk24;
    f32 unk28;
    f32 unk2C;
    f32 unk30;
    Vec3f unk34;            // unk40 of the last step
    Vec3f unk40;
    Vec3f unk4C;
    Vec3f unk58;
    Vec3f unk64;
    Vec3f unk70;
    Vec3f unk7C;
    f32 unk88;
    Vec3f unk8C;
    Vec3f unk98;
    Vec3f unkA4;
    f32 unkB0;
    f32 unkB4;
    f32 unkB8;
    f32 unkBC;
    f32 unkC0;
    u16 unkC4;
    u8 padC6[2];
} BikeWheel;

// What a bike starts from, one entry per kind (D_800A0800[Bike.unk0]).
typedef struct BikeParams {
    f32 unk0;
    f32 unk4;
    f32 unk8;
    f32 unkC;
    f32 unk10;
    f32 unk14;
    f32 unk18;
    f32 unk1C;
    f32 unk20;
    f32 unk24;
    f32 unk28;
    f32 unk2C;
    f32 unk30;
    f32 unk34;
    u8 pad38[4];
    f32 unk3C;
    f32 unk40;
    s32 unk44;
    s32 unk48;
    f32 unk4C[6];
    u8 pad64[4];
    f32 unk68;
    f32 unk6C;
    f32 unk70;
    f32 unk74;
    f32 unk78;
    f32 unk7C;
    f32 unk80;
    u8 pad84[4];
    f32 unk88;
} BikeParams; // 0x8C

typedef struct Bike {
    s32 unk0;
    Racer *racer;
    struct Inst *inst;
    BikeParams params;
    f32 unk98;
    f32 unk9C;
    f32 unkA0;
    f32 unkA4;
    HitInfo unkA8;
    Vec3f unkB8;
    Vec3f unkC4;
    Vec3f unkD0;
    Vec3f unkDC;
    Vec3f unkE8;
    Vec3f unkF4;
    s32 unk100;
    s32 unk104;
    Body body;
    BikeWheel wheel[2];
    s16 unk48C;
    u8 pad48E[2];
    f32 unk490;
    f32 unk494;
    f32 unk498;
    f32 unk49C;
    f32 unk4A0;
    f32 unk4A4;
    f32 unk4A8;
    f32 unk4AC;
    f32 unk4B0;
    f32 unk4B4;
    f32 unk4B8;
    f32 unk4BC;
    f32 unk4C0;
    u16 unk4C4;
    u8 pad4C6[2];
    f32 unk4C8;
    f32 unk4CC;
    f32 unk4D0;
    f32 unk4D4;
    f32 unk4D8;
    f32 unk4DC;
    s32 unk4E0;
    f32 unk4E4;
    Vec3f unk4E8;
    f32 unk4F4;
    f32 unk4F8;
    f32 unk4FC;
    f32 unk500;
    f32 unk504;
    f32 unk508;
    Vec3f unk50C;
    Vec3f unk518;
    Vec3f unk524;
    Vec3f unk530;
    Vec3f unk53C;
    f32 unk548;
    f32 unk54C;
    f32 unk550;
    f32 unk554;
    f32 unk558;
    f32 unk55C;
    f32 unk560;
    // The vehicle whose box each body sphere is inside of (func_8004DBCC): sphere 1, 2, 0, 1, 2.
    struct Traffic *unk564[5];
    u16 unk578[5];
    u8 pad582[2];
    f32 unk584;
    f32 unk588;
    f32 unk58C;
    f32 unk590;
    f32 unk594;
    f32 unk598[5];          // how far each of obj[] is into the ground (< 0: above it)
    f32 unk5AC[5];          // the obj[]s' surfaces in the last step
    Obj obj[5];
    Vec3f unk7DC;
    f32 unk7E8;
    f32 unk7EC;
    f32 unk7F0;
    u16 unk7F4;
    u16 unk7F6;
    u16 unk7F8;
    u16 unk7FA;
    u16 unk7FC;
    u8 pad7FE[2];
    Rider *rider;
    f32 unk804;
    u8 pad808[0x10];
    u16 unk818;
    u16 unk81A;
    u16 unk81C;
    u8 pad81E[2];
    CollideNode link[2];    // in the moving grid, in the static grid
    s16 unk838[16];
    f32 unk858;
    f32 unk85C;
    struct Bike *next;      // in the free list (pool.c)
    s32 unk864;
} Bike; // 0x868

// Compile-time offset checks.
#define BIKE_ASSERT_OFFSET(T, f, o) typedef char T##_##f##_check[((u32)&((T *)0)->f == (o)) ? 1 : -1]
BIKE_ASSERT_OFFSET(Rider, unk228, 0x228);
BIKE_ASSERT_OFFSET(Rider, obj, 0x230);
BIKE_ASSERT_OFFSET(AttackMove, unk4A, 0x4A);
BIKE_ASSERT_OFFSET(BikeWheel, unkC4, 0xC4);
BIKE_ASSERT_OFFSET(Bike, unk98, 0x98);
BIKE_ASSERT_OFFSET(Bike, body, 0x108);
BIKE_ASSERT_OFFSET(Bike, wheel, 0x2FC);
BIKE_ASSERT_OFFSET(Bike, unk48C, 0x48C);
BIKE_ASSERT_OFFSET(Bike, unk4F8, 0x4F8);
BIKE_ASSERT_OFFSET(Bike, unk54C, 0x54C);
BIKE_ASSERT_OFFSET(Bike, obj, 0x5C0);
BIKE_ASSERT_OFFSET(Bike, unk7F0, 0x7F0);
BIKE_ASSERT_OFFSET(Bike, unk7FC, 0x7FC);
BIKE_ASSERT_OFFSET(Bike, rider, 0x800);
BIKE_ASSERT_OFFSET(Bike, unk85C, 0x85C);
BIKE_ASSERT_OFFSET(Bike, unk4D4, 0x4D4);
BIKE_ASSERT_OFFSET(Bike, unk4DC, 0x4DC);
BIKE_ASSERT_OFFSET(Bike, unk4F4, 0x4F4);
BIKE_ASSERT_OFFSET(Bike, unk508, 0x508);
BIKE_ASSERT_OFFSET(Bike, unk564, 0x564);
BIKE_ASSERT_OFFSET(Bike, unk578, 0x578);
BIKE_ASSERT_OFFSET(Bike, unk584, 0x584);
BIKE_ASSERT_OFFSET(Bike, unk598, 0x598);
BIKE_ASSERT_OFFSET(Bike, params, 0xC);
BIKE_ASSERT_OFFSET(Bike, unk838, 0x838);
BIKE_ASSERT_OFFSET(Bike, unk4A4, 0x4A4);
BIKE_ASSERT_OFFSET(Bike, unk7EC, 0x7EC);
BIKE_ASSERT_OFFSET(Bike, link, 0x820);
BIKE_ASSERT_OFFSET(Bike, unkA0, 0xA0);
BIKE_ASSERT_OFFSET(Bike, unk858, 0x858);
BIKE_ASSERT_OFFSET(BikeWheel, unk18, 0x18);
BIKE_ASSERT_OFFSET(Bike, unk500, 0x500);
BIKE_ASSERT_OFFSET(Bike, unk804, 0x804);
BIKE_ASSERT_OFFSET(Racer, events, 0x2C);
BIKE_ASSERT_OFFSET(RacerEvents, msg, 0x5C);
BIKE_ASSERT_OFFSET(Rider, attack, 0x324);
BIKE_ASSERT_OFFSET(RiderAttack, damage, 0x208);
BIKE_ASSERT_OFFSET(Rider, unk534, 0x534);
BIKE_ASSERT_OFFSET(Racer, bike, 0xE0);
BIKE_ASSERT_OFFSET(Racer, unk10C, 0x10C);
BIKE_ASSERT_OFFSET(Racer, unk104, 0x104);
extern AttackMove D_800A5584[][24];

BIKE_ASSERT_OFFSET(Rider, unk568, 0x568);
BIKE_ASSERT_OFFSET(Rider, link, 0x598);
BIKE_ASSERT_OFFSET(Rider, next, 0x5C0);
BIKE_ASSERT_OFFSET(Rider, unk5C4, 0x5C4);
BIKE_ASSERT_OFFSET(Bike, next, 0x860);
typedef char AttackMove_size_check[(sizeof(AttackMove) == 0x4C) ? 1 : -1];
typedef char Rider_size_check[(sizeof(Rider) == 0x5F0) ? 1 : -1];
typedef char BikeParams_size_check[(sizeof(BikeParams) == 0x8C) ? 1 : -1];
typedef char Bike_size_check[(sizeof(Bike) == 0x868) ? 1 : -1];
typedef char Racer_size_check[(sizeof(Racer) == 0x118) ? 1 : -1];

extern BikeParams *D_800A0800;   // by Bike.unk0

#endif
