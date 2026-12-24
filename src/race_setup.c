// The race (0x8006B740 - 0x800721D0). First its setup: takes the racers and puts them on the grid,
// decides how many cops, vehicles, pedestrians and things to pick up there will be, and puts those on
// the road ahead of the leader as the race goes on. Then the state hooks: the race's frame, the
// screens after it, the statistics, the attract mode.
#include "common.h"
#include "bike.h"
#include "body.h"
#include "event.h"
#include "link.h"
#include "load.h"
#include "menu.h"
#include "obj.h"
#include "pad.h"
#include "path.h"
#include "race.h"
#include "racer.h"
#include "road.h"
#include "scenery.h"
#include "sfx.h"
#include "state.h"
#include "text.h"
#include "view.h"

extern s32 D_8009E128;
extern f32 D_8009E13C[4];
extern f32 D_8009E14C[4];
extern u8 D_8009E208[4];
extern s32 D_8009EAE4;          // race mode picked for several players
extern s32 D_8009EF28;          // vs. setup page
extern s32 D_8009F05C;          // which cop picture (1 or 2), 0 = pick one
extern u16 D_8009F248;          // the pause menu page adjusts the camera
extern s32 D_8009F400[];        // per player: skin
extern u16 D_8009F5C0;
extern u16 D_8009F5C2;
extern s32 D_8009F5D8[];        // per player: bike
extern u16 D_800A2192;          // paused
extern s32 D_800A2194;
extern s32 D_800A21E0;          // race type of the attract mode
extern s32 D_800A4F24;          // view layout (0: one view, 1: two, 2: four)
extern s32 D_800A4FA0[];        // camera mode per view (index in D_800A5270)
extern Vec3f D_800A4FB0;        // middle of the racers
extern f32 D_800A4FBC;          // weight of D_800A4FB0 so far
extern s32 D_800A4FC0;          // index in D_800A4FC4
extern s32 D_800A4FC4[];        // camera modes of the attract mode
extern Vec4f D_800A5198[];
extern Vec4f D_800A51D8[];
extern u16 D_800A5268[];
extern s32 D_800A6410;          // things to pick up on the road at the start (D_800A640C)
extern s32 D_800A6418;          // speed class
extern s32 D_800A641C[];        // by level
extern s32 D_800A64D8;          // track
extern s32 D_800A64DC;
extern u32 D_800A6570;          // cops
extern u32 D_800A6574;          // racers
extern s32 D_800A657C[];        // racer shown in each view
extern u16 D_800A6594;
extern f32 D_800A65F8;
extern f32 D_800A65FC;          // share of police cars among the vehicles
extern s32 D_800A6620[][2];     // weapon a player starts with, by speed class and kind of bike
extern s32 D_800A6660;          // vehicles set up so far
extern s32 D_800A6668;          // and props
extern f32 D_800A6670;          // seconds per line
extern char D_800A6674[];       // "."
extern char D_800A6678[];       // "s!"
extern s32 D_800A6680;          // race of the level
extern s32 D_800A6694;          // racers side by side on the grid
extern s32 D_800A7420[];        // races per level
extern char D_800A74F0[][12];   // "Player 1" ...
extern u16 D_800A7520[4];       // per controller: takes part
extern u32 D_800BC9C0;          // Rider and Bike count
extern RacerF0 D_800D5448[];
extern RacerEC D_800D5678[];
extern char D_800D7DB0[][40];   // place at the finish, by racer
extern char D_800D7FE0[][40];   // time at the finish, by racer
extern u8 D_800D8470[20];       // lines of the statistics that have been shown
extern RepeatEvent D_800D8488;  // things to pick up
extern RepeatEvent D_800D84A8;  // pedestrians
extern RepeatEvent D_800D84C8;  // cops
extern RepeatEvent D_800D84E8;  // vehicles
extern Racer D_800D8570[];
extern u16 g_intro_skip;
extern u8 g_pulse_color[4];
extern s32 g_screen_height;
extern s32 g_screen_width;
extern s32 g_title_frames;

#define FLT_MAX 3.4028235e38f

f32 RR_bezier2LengthRough(Vec2f *a, Vec2f *b, Vec2f *c);
void RR_bezier2Point(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
void RR_bezier2Tangent(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
void RR_bezier2Normal(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
f32 RR_angleWrap(f32 a);
f32 RR_atan2Fast(f32 y, f32 x);
void RR_vec2Copy(Vec2f *src, Vec2f *dst);
void func_80012A44(Vec2f *src, Vec2f *dst);
void RR_vec2Add(Vec2f *a, Vec2f *b, Vec2f *out);
void RR_vec2Rotate(Vec2f *v, Vec2f *out, f32 angle);
void RR_eulerToQuat(Vec3f *e, Vec4f *q);
f32 RR_minF(f32 a, f32 b);
s32 RR_minI(s32 a, s32 b);
s32 RR_randI(s32 n);
f32 RR_rand01(void);
f32 RR_randF(f32 max);
s32 RR_strCopy(char *dst, char *src);
void RR_instSetViewPos(Vec4f *pos);
void RR_objInit(Obj *o);
void RR_bikeInit(Bike *k, s32 model, s32 a2);
void RR_bikeReset(Bike *k);
void RR_bikeRiderGetOn(Rider *r, Bike *k);
void RR_riderInit(Rider *r, s32 idx, s32 kind);
void func_8003EBC0(Rider *r);
void func_80040500(Racer *p, u16 *pressed, u16 *held, f32 *throttle, f32 *brake, Vec3f *steer);
void func_800405E4(Racer *p, u16 *pressed, u16 *held, f32 *throttle, f32 *brake, Vec3f *steer);
void RR_racerNoControls(Racer *p, u16 *pressed, u16 *held, f32 *throttle, f32 *brake, Vec3f *steer);
void func_8004090C(Racer *p, u16 pressed, u16 held, f32 throttle, f32 brake, Vec3f *steer);
void func_80041090(Rider *r, Vec2f *pos, f32 yaw, f32 speed);
Rider *func_8004621C(void);
Bike *func_800462DC(void);
Prop *func_800463AC(void);
Traffic *func_80046488(void);
void func_8004674C(Rider *o, s32 arg1, u32 kind);
void func_80046C24(Bike *o, s32 arg1, s32 a2, u32 kind);
void func_800474CC(Prop *o, s32 arg1);
void func_80047668(Traffic *o, s32 arg1);
Link *RR_linkAlloc(void);
void func_800479B4(Link *o, SpawnPoint *p);
void func_8004EB6C(Racer *r);
s32 func_8004F650(Racer *r, s32 seg);
s32 RR_pathCross(Racer *unused, Vec2f *p, s32 *idx, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir);
void RR_cpuReadControls(Racer *r, u16 *a, u16 *b, f32 *c, f32 *d, Vec3f *v);
void func_80051150(Racer *r, Vec3f *start);
void func_80051268(Racer *r);
void func_800512C8(Racer *r, Vec3f *start);
void func_80051428(Racer *r);
void func_800516B8(RaceSetup *s, f32 a, f32 b, f32 c, s32 n);
void func_80051F00(Racer *r, s32 type);
void func_800635D0(RacerEvents *e, s32 view);
void func_8006361C(RacerEvents *e);
void func_80067070(f32 dist, PathNode *nodes, RacerInfo *info, s32 *node, f32 *t);
f32 func_800674C4(PathNode *nodes, RacerInfo *info, s32 node, f32 t);
void func_80068C70(RacerInfo *info);
f32 func_80068D0C(RacerInfo *info);
void RR_racePlayersTake(void);
s32 sprintf(char *buf, const char *fmt, ...);
s32 RR_wrapI(s32 x, s32 lo, s32 hi);
void RR_colorPulse(f32 *a, f32 *b);
void RR_buttonHintsDraw(char *a, char *b, char *c);
void RR_stateRequest(s32 state);
void RR_cameraButtons(void);
void func_80040558(Racer *p, u16 *pressed, u16 *held, f32 *throttle, f32 *brake, Vec3f *steer);
void func_8004EAD0(Racer *r);
void func_8005264C(Racer *r);
void func_8005818C(void);
void func_8005820C(void);
void func_80058284(void);
void func_800582F4(void);
void func_8005833C(void);
void func_80058358(void);
void func_8005842C(void);
void func_800584BC(void);
void func_800584D8(void);
void func_8005850C(void);
void func_80063B50(RacerEvents *e, s32 event, char *name, s32 kind);
void func_8006A254(Racer *p);
void func_8006A380(Racer *p);
void RR_raceLoadEnter(void);
s32 func_800740A0(void);
u16 func_80074200(void);

// Puts a racer (a cop) at the edge of the road at a distance along the track. Returns 0 if the
// path node there won't do (its type and flags; see RR_roadSpotFind).
s32 RR_racerPlaceRoadside(Racer *r, f32 dist) {
    Vec2f pos;
    Vec2f tan;
    Vec2f norm;
    Vec2f out;
    s32 node;
    f32 t;
    Bike *k = r->bike;
    RacerF0 *f0 = r->unkF0;
    Rider *rd = r->rider;
    RacerEC *ec = r->unkEC;
    RacerInfo *info = r->info;
    PathNode *a;
    PathNode *b;
    PathNode *c;
    f32 w;

    RR_bikeReset(k);
    func_80068C70(info);
    func_80067070(dist, D_800A6544, info, &node, &t);
    func_800674C4(D_800A6544, info, node, t);
    D_800D77A0[info->unk40].dist = func_80068D0C(info);
    if (D_800A6544[node + 2].type != 1 && D_800A6544[node].type != 1) {
        return 0;
    }
    if (D_800A6544[node + 1].flags & 2) {
        return 0;
    }
    a = &D_800A6544[node];
    b = &D_800A6544[node + 2];
    c = &D_800A6544[node + 1];
    RR_bezier2Point(&a->pos, &b->pos, &c->pos, &pos, t);
    RR_bezier2Tangent(&a->pos, &b->pos, &c->pos, &tan, t);
    RR_bezier2Normal(&a->pos, &b->pos, &c->pos, &norm, t);
    w = D_800A6544[node].unk5 * 0.15f + 0.5f;
    pos.x -= w * norm.x;
    pos.y -= w * norm.y;
    func_8003EBC0(rd);
    func_80041090(rd, &pos, RR_angleWrap(RR_angleWrap(RR_atan2Fast(tan.y, tan.x)) + 0.17453292f), 0.0f);
    RR_bikeRiderGetOn(rd, k);
    if (r->unk26) {
        func_80051428(r);
    }
    func_80051268(r);
    ec->unk0 = info->unk0;
    f0->seg = func_8004F650(r, info->unk0);
    RR_pathCross(r, (Vec2f *)&rd->body.pos, &f0->seg, &f0->dist, &f0->t, &out, &f0->dir);
    return 1;
}

// Finds the place at a distance along the track; is it on an ordinary road?
s32 RR_roadSpotFind(f32 dist, s32 *node, f32 *t) {
    RacerInfo info;

    func_80068C70(&info);
    func_80067070(dist, D_800A6544, &info, node, t);
    if (D_800A6544[*node + 2].type != 1 && D_800A6544[*node].type != 1) {
        return 0;
    }
    if (D_800A6544[*node + 1].flags & 2) {
        return 0;
    }
    return 1;
}

// Puts a vehicle on the road at a path node, in the lane that goes its way.
void RR_trafficPlace(Traffic *car, s32 node, f32 t) {
    RacerInfo info;
    Vec2f pos;
    Vec2f tan;
    Vec2f norm;
    PathNode *a;
    PathNode *b;
    PathNode *c;

    func_80068C70(&info);
    func_800674C4(D_800A6544, &info, node, t);
    a = &D_800A6544[node];
    b = &D_800A6544[node + 2];
    c = &D_800A6544[node + 1];
    RR_bezier2Point(&a->pos, &b->pos, &c->pos, &pos, t);
    RR_bezier2Tangent(&a->pos, &b->pos, &c->pos, &tan, t);
    RR_bezier2Normal(&a->pos, &b->pos, &c->pos, &norm, t);
    car->unk14 = info.unk0;
    car->unk18 = info.unk8;
    car->unk1C = info.unkC;
    car->unk20 = info.unk20;
    car->dist = info.unk20 + info.unk8 * info.unkC;
    D_800D76E0[D_800A6528] = car;
    car->unk28 = D_800A6528++;
    D_800A652C++;
    car->unkC = 1.0f;
    if (car->unk0 != 4 && RR_randI(100) < 50) {
        car->unkC = -1.0f;
        tan.x = -tan.x;
        tan.y = -tan.y;
    }
    pos.x -= norm.x * 2.75f * car->unkC;
    pos.y -= norm.y * 2.75f * car->unkC;
    func_800775E8(car, &pos, &tan);
}

// Puts a pedestrian beside the road, on either side or (1 in 5) in the middle.
void RR_propPlace(Prop *p, f32 dist) {
    RacerInfo info;
    Vec2f pos;
    Vec2f tan;
    Vec2f norm;
    s32 node;
    f32 t;
    PathNode *a;
    PathNode *b;
    PathNode *c;
    s32 r;
    f32 w;
    f32 yaw;

    func_80068C70(&info);
    func_80067070(dist, D_800A6544, &info, &node, &t);
    a = &D_800A6544[node];
    b = &D_800A6544[node + 2];
    c = &D_800A6544[node + 1];
    RR_bezier2Point(&a->pos, &b->pos, &c->pos, &pos, t);
    RR_bezier2Tangent(&a->pos, &b->pos, &c->pos, &tan, t);
    RR_bezier2Normal(&a->pos, &b->pos, &c->pos, &norm, t);
    // from here on dist is the side of the road
    r = RR_randI(100);
    if (r < 40) {
        w = D_800A6544[node + 1].unk5 * 0.15f + RR_minF(0.5f, (D_800A6544[node + 1].unk7 & 0x1F) * 0.3f * 0.5f);
        dist = 1.0f;
        p->unk14 = 3;
    } else if (r < 80) {
        w = D_800A6544[node + 1].unk4 * 0.15f + RR_minF(0.5f, (D_800A6544[node + 1].unk6 & 0x1F) * 0.3f * 0.5f);
        dist = -1.0f;
        p->unk14 = 3;
    } else {
        dist = 1.0f;
        w = 0.0f;
        p->unk14 = 3;
    }
    pos.x -= dist * w * norm.x;
    pos.y -= dist * w * norm.y;
    yaw = RR_angleWrap(RR_atan2Fast(tan.y, tan.x));
    func_80012A44(&tan, (Vec2f *)&p->unk2F8);
    p->unk2F8.z = 0.0f;
    func_80012A44(&pos, (Vec2f *)&p->unk2EC);
    p->unk2EC.z = 0.0f;
    RR_vec3Copy(&p->unk2EC, &p->body.pos);
    p->body.euler.z = yaw;
}

// Puts the first cop that isn't out on the road, or has been off the bike for a while, at a
// distance along the track.
void RR_copSpawn(f32 dist) {
    s32 i;

    for (i = 0; i < D_800A656C; i++) {
        if (D_800D8570[i].unk20 == 7 &&
            (!D_800D8570[i].unk24 || (D_800D8570[i].rider->unk7F6 && D_800D8570[i].rider->unk4CC > 5.0f))) {
            if (RR_racerPlaceRoadside(&D_800D8570[i], dist)) {
                D_800D8570[i].unk10C = func_800405E4;
                D_800D8570[i].rider->unk81C = 1;
                D_800D8570[i].unk24 = 1;
            }
            return;
        }
    }
}

// Puts a vehicle on the road at a distance along the track, if there's room for one more.
void RR_trafficSpawn(f32 dist) {
    s32 node;
    f32 t;
    Traffic *car;
    s32 police;

    if (dist > D_800D7620.unkC - 100.0f || D_800A6528 == 20) {
        return;
    }
    if (RR_roadSpotFind(dist, &node, &t)) {
        police = 0;
        if (RR_rand01() < D_800A65FC) {
            police = 1;
        }
        if (!police || D_800A652C < 3) {
            car = func_80046488();
            if (car != NULL) {
                if (police) {
                    func_80077498(car, D_800A6660++, 4);
                    func_80047668(car, 4);
                } else {
                    func_80077498(car, D_800A6660++, 0);
                    func_80047668(car, 0);
                }
                car->unk334 = 1;
                car->unk336 = 0;
                RR_trafficPlace(car, node, t);
            }
        }
    }
}

// Puts a pedestrian at a distance along the track.
void RR_propSpawn(f32 dist) {
    Prop *p = func_800463AC();

    if (p != NULL) {
        func_80075DE0(p, D_800A6668++, 0);
        func_800474CC(p, 0);
        RR_propPlace(p, dist);
        p->unk8 = 1;
    }
}

// Picks a place on the road at a distance along the track, a little above the ground.
void RR_pickupSpot(Vec3f *out, f32 dist) {
    RacerInfo info;
    Vec2f pos;
    Vec2f norm;
    Obj o;
    s32 node;
    f32 t;
    PathNode *a;
    PathNode *b;
    PathNode *c;
    f32 w;

    func_80068C70(&info);
    func_80067070(dist, D_800A6544, &info, &node, &t);
    a = &D_800A6544[node];
    b = &D_800A6544[node + 2];
    c = &D_800A6544[node + 1];
    RR_bezier2Point(&a->pos, &b->pos, &c->pos, &pos, t);
    RR_bezier2Normal(&a->pos, &b->pos, &c->pos, &norm, t);
    w = RR_randF(11.0f) - 5.5f;
    pos.x += w * norm.x;
    pos.y += w * norm.y;
    RR_objInit(&o);
    o.x = pos.x * 4.0f;
    o.y = pos.y * 4.0f;
    o.z = -1000.0f;
    RR_objUpdateGround(&o);
    out->x = pos.x;
    out->y = pos.y;
    out->z = o.z * 0.25f + 1.0f;
}

// Puts up one more thing to pick up at a distance along the track.
void RR_pickupSpawn(f32 dist) {
    SpawnPoint p;

    if (D_800A640C < D_800A6410) {
        RR_pickupSpot(&p.pos, dist);
        if (D_8009F5C2) {
            p.kind = RR_randI(14) + 3;
        } else if (D_8009F5C0) {
            p.kind = RR_randI(15) + 2;
        } else {
            p.kind = RR_randI(16) + 1;
            if (p.kind == 3.0f && D_800D8520.mode - 5 < 4) {
                p.kind = 2.0f;
            }
        }
        func_800479B4(RR_linkAlloc(), &p);
        D_800A640C++;
    }
}

// Divides the racers over the grid's columns.
#define GRID_COLUMNS(n)                                                                            \
    if (D_800A6694 == 2) {                                                                         \
        D_800D8520.count[0] = ((n) + 1) / 2;                                                       \
        D_800D8520.count[1] = (n) / 2;                                                             \
        D_800D8520.count[2] = 0;                                                                   \
        D_800D8520.count[3] = 0;                                                                   \
    } else if (D_800A6694 == 3) {                                                                  \
        D_800D8520.count[0] = ((n) + 2) / 3;                                                       \
        D_800D8520.count[1] = ((n) + 1) / 3;                                                       \
        D_800D8520.count[2] = 0;                                                                   \
        D_800D8520.count[3] = (n) / 3;                                                             \
    } else if (D_800A6694 == 4) {                                                                  \
        D_800D8520.count[0] = ((n) + 3) / 4;                                                       \
        D_800D8520.count[1] = ((n) + 2) / 4;                                                       \
        D_800D8520.count[2] = ((n) + 1) / 4;                                                       \
        D_800D8520.count[3] = (n) / 4;                                                             \
    }                                                                                              \
    D_800D8520.count[6] = D_800A6570;                                                              \
    D_800D8520.count[7] = 0

// A player's gang goes by the bike.
#define GANG_BY_BIKE(r)                                                                            \
    if ((r).unk18 >= 0 && (r).unk18 < 12) {                                                        \
        (r).unk20 = 5;                                                                             \
    } else if ((r).unk18 >= 12 && (r).unk18 < 24) {                                                \
        (r).unk20 = 6;                                                                             \
    } else {                                                                                       \
        (r).unk20 = 8;                                                                             \
    }

// Sets up a race for one player.
void RR_raceSetupSingle(void) {
    s32 i;
    s32 n;

    D_800A6414 = 0;
    if (D_800D8520.mode == 8) {
        D_800A6414 = 3;
        D_800A6410 += 3;
    }
    D_800A2194 = 15;
    D_800A6578 = 1;
    D_800A656C = D_800A6574 + D_800A6570;
    D_800D8520.unk0 = D_800A6418 = D_800A641C[D_800A6690];
    func_8006CB8C();
    RR_cameraResetModes();
    RR_strCopy(D_800D8570[0].name, "Player 1");
    for (i = 0; i < 8; i++) {
        D_800D8520.unkC[i] = 0;
    }
    if (D_800A77C8[CHEAT_12]) {
        if (D_800A6574 >= 3) {
            D_800A6574 = 2;
        }
        D_800A6570 = D_800A656C - D_800A6574;
        if (D_800D8520.unk3C < 1.0f) {
            D_800D8520.unk3C = 1.0f;
        }
    }
    n = D_800A6574;
    GRID_COLUMNS(n);
    GANG_BY_BIKE(D_800D8570[0]);
    func_8006CF60();
}

// Fills in the players that take part, and with three of them who the fourth view shows.
void RR_racePlayersTake(void) {
    s32 i;
    s32 j;
    s32 n = 0;

    for (i = 0; i < 4; i++) {
        if (D_800A7520[i]) {
            D_800D8570[n].unk18 = D_8009F5D8[i];
            D_800D8570[n].unk1C = D_8009F400[i];
            D_800D8570[n].port = i;
            RR_strCopy(D_800D8570[n].name, D_800A74F0[i]);
            n++;
        }
    }
    if (D_800A6578 == 3) {
        for (i = 0; i < 4; i++) {
            for (j = 0; j < D_800A656C; j++) {
                if (D_800D8570[j].port == i) {
                    D_800A657C[i] = j;
                    D_800D8570[j].unk8 = i;
                    break;
                }
            }
            if (j == D_800A656C) {
                if (j == 3) {
                    D_800A657C[i] = RR_randI(3);
                } else {
                    D_800A657C[i] = 3;
                    D_800D8570[3].unk8 = i;
                }
            }
        }
    }
}

// Sets up a race for several players.
void RR_raceSetupMulti(void) {
    s32 i;
    s32 n;
    f32 len;

    n = D_800A6574 < D_800A6578 ? D_800A6578 : D_800A6574;
    D_800A6414 = 3;
    D_800A6410 += 3;
    D_800A2194 = 15;
    D_800A656C = n + D_800A6570;
    func_8006CB8C();
    RR_racePlayersTake();
    RR_cameraResetModes();
    D_800D8520.mode = D_8009EAE4;
    D_800D8520.unk0 = D_800A6418 = D_800A641C[D_800A6690];
    D_800D8520.type = D_800D8520.unk0 + 1;
    for (i = 0; i < 8; i++) {
        D_800D8520.unkC[i] = 0;
    }
    GRID_COLUMNS(n);
    for (i = 0; i < D_800A6578; i++) {
        GANG_BY_BIKE(D_800D8570[i]);
    }
    func_8006CF60();
    len = RR_bezier2LengthRough(&D_800A6544[0].pos, &D_800A6544[2].pos, &D_800A6544[1].pos);
    if (D_800D8520.mode == 5) {
        RR_propSpawn(len + 20.0f);
        RR_propSpawn(len + 21.0f);
        RR_propSpawn(len + 22.0f);
        RR_propSpawn(len + 23.0f);
    }
}

// Takes a rider and a bike for every racer and clears the racers left over.
void func_8006CB8C(void) {
    s32 i;

    for (i = 0; i < D_800A656C; i++) {
        D_800D8570[i].unk0 = i;
        D_800D8570[i].unk18 = D_8009F5D8[i];
        D_800D8570[i].unk1C = D_8009F400[i];
        D_800D8570[i].unk24 = 1;
        if (i < 4) {
            D_800A657C[i] = i;
            D_800D8570[i].unk8 = i;
        } else {
            D_800D8570[i].unk8 = -1;
        }
        if (i < D_800A6578) {
            D_800D8570[i].port = i;
            D_800D8570[i].unk26 = 0;
            D_800D8570[i].unk108 = RR_cpuFollowPath;
            D_800D8570[i].unk10C = func_80040500;
        } else {
            D_800D8570[i].port = -1;
            D_800D8570[i].unk26 = 1;
            D_800D8570[i].unk108 = func_8004EB6C;
            D_800D8570[i].unk10C = RR_cpuReadControls;
        }
        D_800D8570[i].rider = func_8004621C();
        D_800D8570[i].bike = func_800462DC();
        D_800D8570[i].info = &D_800D7810[i];
        D_800D8570[i].unkF0 = &D_800D5448[i];
        D_800D8570[i].unkEC = &D_800D5678[i];
        D_800D8570[i].unk28 = 0;
        func_8006361C(&D_800D8570[i].events);
        if ((i <= 0 || !D_800D8570[i].unk26) && i < 2) {
            func_800635D0(&D_800D8570[i].events, i);
        }
        D_800D8570[i].unk110 = func_8004090C;
        D_800D8570[i].unk114 = 0;
    }
    if (D_800A4F24 < 2) {
        D_800D8570[3].unk8 = -1;
        D_800D8570[2].unk8 = -1;
        if (D_800A4F24 <= 0) {
            D_800D8570[1].unk8 = -1;
        }
    }
    for (i = D_800A656C; i < 14; i++) {
        if (i < 4) {
            D_800A657C[i] = i % D_800A656C;
        }
        D_800D8570[i].unk8 = -1;
        D_800D8570[i].unk0 = i;
        D_800D8570[i].port = -1;
        D_800D8570[i].unk24 = 0;
        D_800D8570[i].rider = NULL;
        D_800D8570[i].bike = NULL;
    }
}

// Files an event; needs an Event *e.
#define ADD_EVENT(list, when, what, where, val)                                                    \
    e = func_80079190();                                                                           \
    e->kind = what;                                                                                \
    e->time = when;                                                                                \
    e->target = where;                                                                             \
    e->arg.val;                                                                                    \
    list = func_800791B0(e, list)

#define EVENTS_RESET()                                                                             \
    func_80079130();                                                                               \
    D_800A658C = RR_eventListInit();                                                               \
    D_800A6608 = RR_eventListInit();                                                               \
    D_800A6604 = RR_eventListInit()

// Picks the computer racers, resets everybody's standing, puts the racers on the grid and starts
// the countdown.
void func_8006CF60(void) {
    Event *e;
    Vec3f start;
    Vec3f look;
    Vec3f eye;
    Vec2f place;
    Vec2f pos;
    Vec4f view;
    s32 i;
    s32 j;
    s32 front;
    s32 back;

    view.x = view.y = 5.0f;
    view.z = view.w = 0.0f;
    if (D_800A77C8[CHEAT_11]) {
        D_8009F5C2 = 1;
        D_8009F5C0 = 0;
    } else if (D_800A77C8[CHEAT_10]) {
        D_8009F5C2 = 0;
        D_8009F5C0 = 1;
    } else {
        D_8009F5C2 = 0;
        D_8009F5C0 = 0;
    }
    RR_instSetViewPos(&view);
    D_800A6600 = -1;
    func_800516B8(&D_800D8520, D_800A65F8 - 0.5f, D_800A65F8 + 0.5f, 1.0f, 2);
    for (i = 0; i < D_800A656C && i < 4; i++) {
        if (!D_800D8570[i].unk26) {
            func_80051F00(&D_800D8570[i], i + 8);
            D_800D8570[i].unkF4->unkA = D_800D8570[i].unk18;
            D_800D8570[i].unkF4->unkB = D_800D8570[i].unk1C;
        }
    }
    if (D_800D8520.mode == 8) {
        D_800D8570[0].unk20 = 7;
        if (D_800A1574[D_800D8570[0].unk1C].unk0) {
            D_8009F05C = 1;
        } else {
            D_8009F05C = 2;
        }
    }
    for (i = 0; i < D_800A656C; i++) {
        D_800D7810[i].unk54 = 0;
        D_800D7810[i].score = 0;
        if (D_800D8570[i].unk20 == 7) {
            if (D_800D8570[i].unk26) {
                D_800D8570[i].unk24 = 0;
            }
            D_800D7810[i].unk48 = 0;
            D_800D7810[i].unk4A = 1;
            D_800D7620.unk30++;
        } else {
            D_800D7620.perps++;
            if (!D_800D8570[i].unk26) {
                D_800D7620.unk28++;
            }
            D_800D7810[i].unk48 = 1;
            D_800D7810[i].unk4A = 0;
        }
        D_800D7730[i].racer = &D_800D8570[i];
        D_800D7730[i].score = 0;
        D_800D77A0[i].unk0 = &D_800D8570[i];
        if (i < D_800A656C) {
            D_800D77A0[i].dist = (i / 3) * -3.25f;
        } else {
            D_800D77A0[i].dist = -999.0f;
        }
        func_80068C70(&D_800D7810[i]);
    }
    D_800A65F4 = -1.0f;
    D_8009F5C2 = D_800A77C8[CHEAT_11];
    if (D_800D8520.mode == 7) {
        D_800D7810[RR_randI(D_800A656C)].unk54 = 1;
        D_8009F5C2 = 1;
    } else if (D_800D8520.mode == 8) {
        D_800D7810[0].score = 0;
    }
    for (i = 0; i < 20; i++) {
        D_800D76E0[i] = NULL;
    }
    front = 0;
    back = D_800D7620.perps - 1;
    if (D_800D8520.mode == 8) {
        back = D_800D7620.perps;
    }
    for (i = 0; i < D_800A656C; i++) {
        RR_riderInit(D_800D8570[i].rider, i, D_800D8570[i].unkF4->unkA);
        RR_bikeInit(D_800D8570[i].bike, i, D_800D8570[i].unkF4->unkB);
        func_8004674C(D_800D8570[i].rider, i, D_800D8570[i].unkF4->unkA);
        func_80046C24(D_800D8570[i].bike, i, D_800D8570[i].unkF4->unkB, D_800D8570[i].unkF4->unkA);
        if (D_800D8570[i].unk26) {
            D_800D8570[i].bike->unk5B0 = D_800D8570[i].unkF4->unkC;
            D_800D8570[i].rider->unk838[D_800D8570[i].bike->unk5B0] = 1;
            D_800D8570[i].rider->unk4FC *= 1.5f;
            D_800D8570[i].rider->unk4F8 *= 1.5f;
        } else {
            if (D_800A6578 >= 2) {
                D_800D8570[i].bike->unk30C *= 1.0f;
                D_800D8570[i].rider->unk4FC *= 2.0f;
                D_800D8570[i].rider->unk4F8 *= 2.0f;
            }
            if (g_state == 24) {
                if (D_800A77C8[CHEAT_9]) {
                    for (j = 0; j < 15; j++) {
                        D_800D8570[i].rider->unk838[j] = RR_minI(1, D_800D6A40.unk54[j]);
                    }
                    D_800D8570[i].bike->unk5B0 = 2;
                } else {
                    for (j = 0; j < 15; j++) {
                        D_800D8570[i].rider->unk838[j] = D_800D6A40.unk54[j];
                    }
                    if (D_800D8570[i].rider->unk838[D_800D6A40.unk24] > 0) {
                        D_800D8570[i].bike->unk5B0 = D_800D6A40.unk24;
                    } else {
                        D_800D8570[i].bike->unk5B0 = 1;
                    }
                }
            } else if (D_800A77C8[CHEAT_9]) {
                for (j = 0; j < 15; j++) {
                    D_800D8570[i].rider->unk838[j] = 1;
                }
                D_800D8570[i].bike->unk5B0 = 2;
            } else if (D_800D8520.mode == 7) {
                D_800D8570[i].rider->unk838[6] = 1;
                D_800D8570[i].bike->unk5B0 = 6;
            } else if (D_800D8520.mode == 6) {
                D_800D8570[i].rider->unk838[8] = 1;
                D_800D8570[i].bike->unk5B0 = 8;
            } else {
                D_800D8570[i].rider->unk838[D_800A6620[D_800A6418][D_800D8570[i].bike->kind]] = 1;
                D_800D8570[i].bike->unk5B0 = D_800A6620[D_800A6418][D_800D8570[i].bike->kind];
            }
        }
        RR_bikeReset(D_800D8570[i].bike);
        if (D_800D8570[i].unk24) {
            if (i >= 5) {
                place.x = (front / 3) * -7.0f;
                place.y = 2.5f - (front % 3) * 2.5f;
                front++;
            } else {
                place.x = (back / 3) * -7.0f;
                place.y = 2.5f - (back % 3) * 2.5f;
                back--;
            }
        }
        if (D_800D7620.reverse) {
            RR_vec2Copy((Vec2f *)&D_800D7620.unk0->finish, (Vec2f *)&start);
            start.z = RR_angleWrap(D_800D7620.unk0->finish.z + PI);
        } else {
            RR_vec2Copy((Vec2f *)&D_800D7620.unk0->start, (Vec2f *)&start);
            start.z = D_800D7620.unk0->start.z;
        }
        RR_vec2Rotate(&place, &place, start.z);
        RR_vec2Add((Vec2f *)&start, &place, &pos);
        func_80041090(D_800D8570[i].rider, &pos, start.z, 0.0f);
        RR_bikeRiderGetOn(D_800D8570[i].rider, D_800D8570[i].bike);
        if (D_800D8570[i].unk26) {
            func_800512C8(&D_800D8570[i], &start);
        } else {
            func_80051150(&D_800D8570[i], &start);
        }
        if (D_800D8570[i].unk8 >= 0) {
            eye.x = 0.0f;
            eye.y = -1.4660766f;
            eye.z = RR_angleWrap(start.z + PI);
            RR_eulerToQuat(&eye, &D_800A5198[D_800D8570[i].unk8]);
            look.x = 0.0f;
            look.y = D_800D8570[i].rider->unk4AC + look.x;
            look.z = start.z;
            RR_eulerToQuat(&look, &D_800A51D8[D_800D8570[i].unk8]);
        }
        D_800D8570[i].rider->unk81C = 1;
    }
    EVENTS_RESET();
    ADD_EVENT(D_800A658C, 0.01f, 1, &D_800A6600, i = 0);
    ADD_EVENT(D_800A658C, 2 * 0.85f, 1, &D_800A6600, i = 2);
    ADD_EVENT(D_800A658C, 0.85f, 1, &D_800A6600, i = 1);
    ADD_EVENT(D_800A658C, 3 * 0.85f, 1, &D_800A6600, i = 3);
    ADD_EVENT(D_800A658C, 3 * 0.85f, 4, RR_stateSetNext, i = g_state_links[g_state].next);
}

// Keeps the weapons the player has at the end of a race.
void RR_raceKeepWeapons(void) {
    s32 i;

    D_800D6A40.unk24 = D_800D8570[0].bike->unk5B0;
    for (i = 0; i < 15; i++) {
        D_800D6A40.unk54[i] = D_800D8570[0].rider->unk838[i];
    }
}

// Has func(dist) called n times over the length of the race; never, if n is 0. The event's time is
// a distance along the track.
#define REPEAT(ev, n, first, func, spread, dist)                                                   \
    if (n) {                                                                                       \
        ev.step = D_800D7620.unkC / (n + 1);                                                       \
        ev.count = 0;                                                                              \
        ev.max = 1000;                                                                             \
        ev.event.kind = 5;                                                                         \
        ev.event.time = RR_randF(spread) + first;                                                  \
        ev.event.target = func;                                                                    \
        ev.event.arg.f = dist;                                                                     \
    } else {                                                                                       \
        REPEAT_NEVER(ev);                                                                          \
    }

#define REPEAT_NEVER(ev)                                                                           \
    ev.step = 0.0f;                                                                                \
    ev.count = 0;                                                                                  \
    ev.max = 0;                                                                                    \
    ev.event.time = FLT_MAX

// The race starts: gives the players their controls and works out where cops, vehicles,
// pedestrians and things to pick up will appear.
void RR_raceStart(void) {
    Event *e;
    Vec4f view;
    s32 i;
    u32 cars;
    u32 people;
    u32 cops;

    view.x = view.y = view.z = view.w = 0.0f;
    RR_instSetViewPos(&view);
    D_800D7620.unk50 = 0.0f;
    D_800A6600 = 3;
    for (i = 0; i < D_800A656C; i++) {
        D_800D8570[i].unk10C = NULL;
        D_800D8570[i].rider->unk81C = 0;
    }
    if (D_800A4FC0 >= 0) {
        D_800A4FA0[0] = D_800A4FC4[D_800A4FC0];
    }
    EVENTS_RESET();
    cars = D_800D7620.unkC * 0.001f * (D_800D8520.unk40 + D_800D8520.unk3C);
    people = D_800D7620.unkC * 0.001f * D_800D8520.unk44;
    cops = D_800D7620.unkC * 0.001f * D_800D8520.unk3C;
    REPEAT(D_800D84C8, cops, 333.0f, RR_copSpawn, 150.0f, 333.0f);
    REPEAT(D_800D84A8, people, 350.0f, RR_propSpawn, 150.0f, 350.0f);
    if (D_800A6414 > 0) {
        D_800D8488.step = 1000.0f;
        D_800D8488.count = 0;
        D_800D8488.max = 1000;
        D_800D8488.event.kind = 5;
        D_800D8488.event.time = RR_randF(100.0f) + 350.0f;
        D_800D8488.event.target = RR_pickupSpawn;
        D_800D8488.event.arg.f = 350.0f;
    } else {
        REPEAT_NEVER(D_800D8488);
    }
    if (D_800D8520.mode == 5) {
        ADD_EVENT(D_800A6604, D_800D7620.unkC - 400.0f, 5, RR_propSpawn, f = D_800D7620.unkC);
        ADD_EVENT(D_800A6604, D_800D7620.unkC - 400.0f, 5, RR_propSpawn, f = D_800D7620.unkC);
        ADD_EVENT(D_800A6604, D_800D7620.unkC - 400.0f, 5, RR_propSpawn, f = D_800D7620.unkC);
        ADD_EVENT(D_800A6604, D_800D7620.unkC - 400.0f, 5, RR_propSpawn, f = D_800D7620.unkC);
    }
    for (i = 0; i < 20; i++) {
        D_800D76E0[i] = NULL;
    }
    D_800A6528 = 0;
    D_800A652C = 0;
    if (cars) {
        D_800A65FC = D_800D8520.unk3C * 0.25f / (D_800D8520.unk40 + D_800D8520.unk3C * 0.25f);
    }
    REPEAT(D_800D84E8, cars, 400.0f, RR_trafficSpawn, 200.0f, 350.0f);
    ADD_EVENT(D_800A658C, 1.5f, 1, &D_800A6600, i = -1);
}

// A state that goes on to the next one after 4 seconds.
void func_8006E194(void) {
    Event *e;
    Vec4f view;

    view.x = view.y = 5.0f;
    view.z = view.w = 0.0f;
    RR_instSetViewPos(&view);
    EVENTS_RESET();
    ADD_EVENT(D_800A658C, 4.0f, 4, RR_stateSetNext, i = g_state_links[g_state].next);
}

// The end of the race: stops the events and changes the cameras.
void RR_raceFinish(void) {
    Vec4f view;
    s32 i;

    EVENTS_RESET();
    view.x = view.y = 5.0f;
    view.z = view.w = 0.0f;
    RR_instSetViewPos(&view);
    if (D_800D8520.mode == 8) {
        D_800D8570[0].unk10C = RR_racerNoControls;
    }
    for (i = 0; i < D_800A656C; i++) {
        if (D_800D8570[i].unk8 >= 0) {
            D_800A4FA0[D_800D8570[i].unk8] = 5;
        }
    }
}

// A state that goes on to the next one after 10 seconds.
void func_8006E334(void) {
    Event *e;
    Vec4f view;

    view.x = view.y = 5.0f;
    view.z = view.w = 0.0f;
    RR_instSetViewPos(&view);
    ADD_EVENT(D_800A658C, 10.0f, 4, RR_stateSetNext, i = g_state_links[g_state].next);
}

// Closes the gaps in the list of vehicles, counts them and sorts them, the furthest first.
void func_8006E3D4(void) {
    Traffic **list = D_800D76E0;
    s32 i;
    s32 j;
    s32 swaps;
    Traffic *car;
    Traffic *a;
    Traffic *b;

    D_800A652C = 0;
    D_800A6528 = 0;
    for (i = 0; i < 20; i++) {
        car = list[i];
        if (car != NULL) {
            if (car->unk0 == 4) {
                D_800A652C++;
            }
            if (D_800A6528 != i) {
                list[D_800A6528] = car;
                car->unk28 = D_800A6528;
                list[i] = NULL;
            }
            D_800A6528++;
        }
    }
    swaps = 1;
    for (i = 0; swaps > 0 && i < D_800A6528; i++) {
        swaps = 0;
        for (j = D_800A6528 - 2; j >= i; j--) {
            a = list[j];
            b = list[j + 1];
            if (a->dist < b->dist) {
                list[j + 1] = a;
                a->unk28 = j + 1;
                list[j] = b;
                b->unk28 = j;
                swaps++;
            }
        }
    }
}

// Sorts the racers by score, the best first.
void func_8006E4EC(void) {
    s32 i;
    s32 j;
    s32 n;
    s32 swaps;
    Racer *r;
    s32 score;

    n = D_800A656C;
    if (D_800D7620.unk58) {
        return;
    }
    for (i = 0; i < n; i++) {
        D_800D7730[i].score = D_800D7730[i].racer->info->score;
    }
    swaps = 1;
    for (i = 0; swaps > 0 && i < n - 1; i++) {
        swaps = 0;
        for (j = n - 2; j >= i; j--) {
            if (D_800D7730[j].score < D_800D7730[j + 1].score) {
                r = D_800D7730[j + 1].racer;
                score = D_800D7730[j + 1].score;
                D_800D7730[j + 1].racer = D_800D7730[j].racer;
                D_800D7730[j + 1].score = D_800D7730[j].score;
                D_800D7730[j].racer = r;
                D_800D7730[j].score = score;
                swaps++;
            }
        }
    }
}

// Runs the race for a frame: the racers' order, the events that are due, who has finished.
void RR_raceTick(void) {
    char str[40];
    s32 cheaters;
    s32 count;
    Racer *racers = D_800D8570;
    s32 n = D_800A656C;
    TrackPos *order = D_800D77A0;
    s32 i;
    s32 j;
    s32 k;
    s32 swaps;
    s32 finished;
    s32 place;
    f32 dist;
    RacerInfo *info;
    Racer *r;

    count = RR_minI(4, n);
    func_8006E3D4();
    if (D_800D7620.unk5C) {
        func_8006E4EC();
    }
    for (i = 0; i < n; i++) {
        order[i].dist = func_80068D0C(order[i].unk0->info);
    }
    RR_vec3Zero(&D_800A4FB0);
    D_800A4FBC = 0.0f;
    for (i = 0; i < D_800A656C; i++) {
        if (!(racers[i].info->unk4C || racers[i].info->unk4E) && racers[i].unk24) {
            RR_vec3Scale(&D_800A4FB0, &D_800A4FB0, D_800A4FBC);
            RR_vec3Add(&D_800A4FB0, &racers[i].rider->body.pos, &D_800A4FB0);
            D_800A4FBC += 1.0f;
            if (racers[i].info->unk48) {
                RR_vec3Add(&D_800A4FB0, &racers[i].rider->body.pos, &D_800A4FB0);
                D_800A4FBC += 1.0f;
            }
            RR_vec3Scale(&D_800A4FB0, &D_800A4FB0, 1.0f / D_800A4FBC);
        }
    }
    swaps = 1;
    for (i = 0; swaps > 0 && i < n - 1; i++) {
        swaps = 0;
        for (j = n - 2; j >= i; j--) {
            if (order[j].dist < order[j + 1].dist && order[j].unk0->info->unk50 == 0) {
                r = order[j + 1].unk0;
                dist = order[j + 1].dist;
                order[j + 1].unk0 = order[j].unk0;
                order[j + 1].dist = order[j].dist;
                order[j].unk0 = r;
                order[j].dist = dist;
                swaps++;
            }
        }
    }
    D_800A658C = func_800792C4(D_800A1818, D_800A658C);
    for (i = 0; i < D_800A656C; i++) {
        if (order[i].unk0->info->unk4A == 0) {
            D_800A6604 = func_800792C4(order[i].dist, D_800A6604);
            break;
        }
    }
    D_800A6608 = func_800792C4(order[D_800D7620.leader].dist, D_800A6608);
    func_80079334(&D_800D8488, order[D_800D7620.leader].dist);
    func_80079334(&D_800D84A8, order[D_800D7620.leader].dist);
    func_80079334(&D_800D84E8, order[D_800D7620.leader].dist);
    func_80079334(&D_800D84C8, order[D_800D7620.leader].dist);
    for (i = 0; i < 4; i++) {
        if (i >= D_800A656C) {
            break;
        }
        if (racers[i].unk8 >= 0) {
            if (racers[i].unkF0->unk0 >= 0.0f) {
                func_8006A254(&racers[i]);
            } else if (racers[i].info->unk24) {
                func_8006A380(&racers[i]);
            }
        }
    }
    finished = 0;
    cheaters = 0;
    for (i = 0; i < n; i++) {
        if (order[i].unk0->info->unk50) {
            finished++;
            if (order[i].unk0->events.count[43]) {
                cheaters++;
            }
        }
    }
    D_800D7620.unk44 = -1;
    D_800D7620.leader = -1;
    D_800D7620.unk4C = 0.0f;
    for (i = 0; i < n; i++) {
        info = order[i].unk0->info;
        if (info->unk50 || info->unk52) {
            continue;
        }
        place = finished - cheaters;
        if (info->unk48 && D_800D7620.unk44 == -1) {
            D_800D7620.unk44 = i;
        }
        if (info->unk48 && D_800D7620.leader == -1 && order[i].unk0->unk26 == 0) {
            D_800D7620.leader = i;
        }
        if (info->unk48 && order[i].unk0->unk26 == 0) {
            D_800D7620.unk4C += i;
        }
        if (i == 0) {
            if (n > 1) {
                info->unk3C = order[1].dist - order[0].dist;
                info->unk30 = order[1].unk0;
                info->nearest_gap = info->unk3C;
                info->nearest = info->unk30;
            } else {
                info->unk3C = 3.40282347e+38f;
                info->unk30 = NULL;
                info->nearest_gap = 3.40282347e+38f;
                info->nearest = NULL;
            }
        } else if (i == n - 1) {
            info->unk38 = order[i - 1].dist - order[i].dist;
            info->unk2C = order[i - 1].unk0;
            info->nearest_gap = info->unk38;
            info->nearest = info->unk2C;
        } else {
            info->unk38 = order[i - 1].dist - order[i].dist;
            info->unk2C = order[i - 1].unk0;
            info->unk3C = order[i + 1].dist - order[i].dist;
            info->unk30 = order[i + 1].unk0;
            if (info->unk38 < -info->unk3C) {
                info->nearest_gap = info->unk38;
                info->nearest = info->unk2C;
            } else {
                info->nearest_gap = info->unk3C;
                info->nearest = info->unk30;
            }
        }
        info->unk40 = i;
        info->place = place;
        if (info->unk48) {
            finished++;
            if (D_800D7620.unk58 || (order[i].dist >= D_800D7620.unk14 && info->lap > D_800D7620.laps)) {
                f32 t;
                f32 time;

                info->unk50 = 1;
                info->unk48 = 0;
                if (order[i].unk0->rider->unk7F6 && place < 3) {
                    func_80063B50(&order[i].unk0->events, 44, order[i].unk0->name, place);
                }
                if (order[i].unk0->unk8 >= 0) {
                    D_800A4FA0[order[i].unk0->unk8] = 4;
                }
                order[i].unk0->unk10C = func_80040558;
                order[i].unk0->rider->unk81C = 1;
                if (order[i].unk0->unk26) {
                    order[i].unk0->unk108 = func_8004EAD0;
                } else {
                    order[i].unk0->unk108 = func_8005264C;
                }
                if (order[i].unk0->unk26 == 0) {
                    D_800D7620.unk28--;
                }
                D_800A65F4 = g_clock;
                D_800D7620.perps--;
                D_800D7620.unk3C++;
                info->unk60 = -1;
                if (D_800A6578 >= 2) {
                    if (D_800D7620.unk3C == 1 || D_800D7620.unk28 == D_800A6578 - 1) {
                        info->unk60 = 1;
                    }
                } else if (info->unk40 < 2) {
                    info->unk60 = RR_randI(2) + 1;
                }
                if (D_800D7620.unk3C >= 2 && D_800D7620.perps == 0) {
                    info->unk60 = RR_randI(2) + 4;
                    sprintf(D_800D7DB0[order[i].unk0->unk0], "%s", D_800A6490[13]);
                } else {
                    if (D_800D7620.perps == 1 && D_800D7620.unk3C >= 6) {
                        info->unk60 = RR_randI(2) + 4;
                    }
                    sprintf(D_800D7DB0[order[i].unk0->unk0], "%s", D_800A6490[order[i].unk0->info->place]);
                }
                time = D_800D7620.unk50;
                t = (order[i].dist - D_800D7620.unk14) * 0.01f;
                if (i == 0) {
                    t += 0.01f;
                }
                if (t > g_frame_dt) {
                    t = g_frame_dt;
                }
                t = g_frame_dt - t;
                time += t;
                sprintf(D_800D7FE0[order[i].unk0->unk0], "%ld:%2.2ld:%2.2ld", (s32)time / 60, (s32)time % 60,
                        (s32)((time - (s32)time) * 100.0f));
                order[i].unk0->unk28 += (u32)(time * 100.0f);
            }
        } else if (!(info->unk50 || info->unk52) && order[i].dist >= D_800D7620.unk14) {
            info->unk52 = 1;
            D_800D7620.unk40++;
            if (order[i].unk0->unk26) {
                order[i].unk0->unk108 = func_8004EAD0;
            } else {
                order[i].unk0->unk108 = func_8005264C;
            }
        }
    }
    if (D_800D7620.unk44 == -1) {
        D_800D7620.unk44 = 0;
    }
    if (D_800D7620.leader == -1) {
        D_800D7620.leader = D_800D7620.unk44;
    }
    if (D_800D7620.unk28 > 0) {
        D_800D7620.unk4C /= D_800D7620.unk28;
    } else {
        D_800D7620.unk4C = 0.0f;
    }
    if (D_800D7620.unk60 == 0) {
        D_800D7620.leader = 0;
        for (i = 0; i < count; i++) {
            k = (i + 1) % count;
            dist = order[racers[k].info->unk40].dist - order[racers[i].info->unk40].dist;
            if (dist < 0.0f) {
                dist += D_800D7620.unkC;
            }
            if (dist > D_800D7620.unkC * 0.23f) {
                D_800D7620.leader = racers[i].info->unk40;
                break;
            }
        }
        for (i = 0; i < D_800A656C; i++) {
            k = (D_800D7620.leader + i) % D_800A656C;
            dist = order[k].dist - order[D_800D7620.leader].dist;
            if (dist < 0.0f) {
                dist += D_800D7620.unkC;
            }
            if (dist < D_800D7620.unkC * 0.23f) {
                D_800D7620.unk44 = k;
            } else {
                break;
            }
        }
    }
    if (D_800A77C8[CHEAT_0] && D_800A6578 < 3) {
        sprintf(str, "%ld %ld", (s32)racers[0].rider->body.pos.x, (s32)racers[0].rider->body.pos.y);
        RR_textDrawEx(str, g_screen_width >> 1, 40.0f, 240, 40, 40, 220, 0, 0, 0, 0, 0, 0, 0, 1.0f);
    }
}

void RR_racePost(void) {
    D_800A65A8 = func_80074200();
    if (D_800A2192 == 0) {
        D_800D7620.unk50 += g_frame_dt;
        if (D_800D7620.unk58) {
            D_800D7620.unk54 += g_frame_dt;
            if ((D_800D7620.perps == 0 && D_800D7620.unk54 > 2.0f) ||
                (D_800D7620.unk28 == 0 && D_800D7620.unk54 > 8.0f)) {
                if (g_state == 23 && D_800D8570[0].info->unk4C) {
                    RR_stateRequest(50);
                } else {
                    RR_stateRequest(g_state_links[g_state].next);
                }
            }
        } else {
            D_800D7620.unk58 = func_800740A0();
        }
        D_800A5268[0] = 0;
        D_800A5268[1] = 0;
        D_800A5268[2] = 0;
        D_800A5268[3] = 0;
    } else if (D_8009F248) {
        RR_cameraButtons();
    }
}

void RR_raceIntroPost(void) {
    D_800A65A8 = func_80074200();
    if (D_8009F248) {
        RR_cameraButtons();
    } else {
        D_800A5268[0] = 0;
        D_800A5268[1] = 0;
        D_800A5268[2] = 0;
        D_800A5268[3] = 0;
    }
}

// Lists the racers after a race, the players' lines brighter; past the end of the list only players.
void RR_raceResultsDraw(void) {
    char str[40];
    s32 total;
    s32 n = 0;
    s16 x = 72;
    s16 y = 36;
    u8 a = 240;
    s32 players = D_800A6578;
    s32 i;
    u8 g;
    u8 b;
    f32 sx;
    f32 sy;

    total = D_800D7620.unk3C + D_800D7620.unk38 + D_800D7620.unk34;
    sx = g_screen_width / 320.0f;
    sy = g_screen_height / 240.0f;
    // The reset in here is inferred: it changes nothing (n is already 0), but the ROM tests n < total - players
    // on entry as if n were unknown, and egcs only does that when n is set again on this path.
    if (total > 10) {
        total = 10;
        n = i = 0;
    }
    i = 0;
    while (n < total - players) {
        if (D_800D77A0[i].unk0->unk26 == 0) {
            players--;
            g = 100;
            b = 0;
        } else {
            g = 255;
            b = 50;
        }
        if (D_800D77A0[i].unk0->info->unk50) {
            if (D_800D77A0[i].unk0->events.count[43]) {
                sprintf(str, "Cheater   %s", D_800D77A0[i].unk0->name);
                n++;
            } else {
                sprintf(str, "%s   %s   %s", D_800A6490[n], D_800D7FE0[D_800D77A0[i].unk0->unk0],
                        D_800D77A0[i].unk0->name);
                n++;
            }
            RR_textDrawEx(str, x * sx, y * sy, 255, g, b, a, 0, 0, 0, 0, 2, 0, 1, 1.0f);
            y += 15;
        } else if (D_800D77A0[i].unk0->info->unk4C) {
            sprintf(str, "Busted    %s", D_800D77A0[i].unk0->name);
            RR_textDrawEx(str, x * sx, y * sy, 255, g, b, a, 0, 0, 0, 0, 2, 0, 1, 1.0f);
            n++;
            y += 15;
        } else if (D_800D77A0[i].unk0->info->unk4E) {
            sprintf(str, "Wrecked   %s", D_800D77A0[i].unk0->name);
            RR_textDrawEx(str, x * sx, y * sy, 255, g, b, a, 0, 0, 0, 0, 2, 0, 1, 1.0f);
            n++;
            y += 15;
        } else if (D_800D77A0[i].unk0->info->unk48) {
            sprintf(str, "Missing   %s", D_800D77A0[i].unk0->name);
            RR_textDrawEx(str, x * sx, y * sy, 255, g, b, a, 0, 0, 0, 0, 2, 0, 1, 1.0f);
            n++;
            y += 15;
        }
        i++;
    }
    for (; i < D_800A656C; i++) {
        g = 100;
        b = 0;
        if (D_800D77A0[i].unk0->unk26 == 0) {
            if (D_800D77A0[i].unk0->info->unk50) {
                if (D_800D77A0[i].unk0->events.count[43]) {
                    sprintf(str, "Cheater   %s", D_800D77A0[i].unk0->name);
                } else {
                    sprintf(str, "%s   %s   %s", D_800A6490[D_800D77A0[i].unk0->info->place],
                            D_800D7FE0[D_800D77A0[i].unk0->unk0], D_800D77A0[i].unk0->name);
                }
                RR_textDrawEx(str, x * sx, y * sy, 255, g, b, a, 0, 0, 0, 0, 2, 0, 1, 1.0f);
                y += 15;
            } else if (D_800D77A0[i].unk0->info->unk4C) {
                sprintf(str, "Busted    %s", D_800D77A0[i].unk0->name);
                RR_textDrawEx(str, x * sx, y * sy, 255, g, b, a, 0, 0, 0, 0, 2, 0, 1, 1.0f);
                y += 15;
            } else if (D_800D77A0[i].unk0->info->unk4E) {
                sprintf(str, "Wrecked   %s", D_800D77A0[i].unk0->name);
                RR_textDrawEx(str, x * sx, y * sy, 255, g, b, a, 0, 0, 0, 0, 2, 0, 1, 1.0f);
                y += 15;
            }
        }
    }
}

// The same in the mode where the player is a cop.
void RR_copResultsDraw(void) {
    char str[40];
    s32 total;
    s32 n = 0;
    s16 x = 72;
    s16 y = 36;
    u8 a = 240;
    s32 i;
    s32 g;
    s32 b;
    f32 sx;
    f32 sy;

    total = D_800D7620.unk3C + D_800D7620.unk38 + D_800D7620.unk34;
    sx = g_screen_width / 320.0f;
    sy = g_screen_height / 240.0f;
    if (total > 11) {
        total = 11;
    }
    for (i = 0; n < total; i++) {
        g = 255;
        b = 50;
        if (D_800D77A0[i].unk0->info->unk50) {
            sprintf(str, "Escaped   %s", D_800D77A0[i].unk0->name);
            RR_textDrawEx(str, x * sx, y * sy, 255, g, b, a, 0, 0, 0, 0, 2, 0, 1, 1.0f);
            n++;
            y += 15;
        } else if (D_800D77A0[i].unk0->info->unk4C) {
            sprintf(str, "Busted    %s", D_800D77A0[i].unk0->name);
            RR_textDrawEx(str, x * sx, y * sy, 255, g, b, a, 0, 0, 0, 0, 2, 0, 1, 1.0f);
            n++;
            y += 15;
        } else if (D_800D77A0[i].unk0->info->unk4E) {
            sprintf(str, "Busted    %s", D_800D77A0[i].unk0->name);
            RR_textDrawEx(str, x * sx, y * sy, 255, g, b, a, 0, 0, 0, 0, 2, 0, 1, 1.0f);
            n++;
            y += 15;
        } else if (D_800D77A0[i].unk0->info->unk48) {
            sprintf(str, "Escaped   %s", D_800D77A0[i].unk0->name);
            RR_textDrawEx(str, x * sx, y * sy, 255, g, b, a, 0, 0, 0, 0, 2, 0, 1, 1.0f);
            n++;
            y += 15;
        }
    }
}

// The same in the modes with a score.
void RR_scoreResultsDraw(void) {
    char str[40];
    s32 total;
    s32 n = 0;
    s16 x = 72;
    s16 y = 36;
    u8 a = 240;
    s32 players = D_800A6578;
    s32 i;
    u8 g;
    u8 b;
    f32 sx;
    f32 sy;

    total = D_800A656C;
    sx = g_screen_width / 320.0f;
    sy = g_screen_height / 240.0f;
    if (total > 10) {
        total = 10;
    }
    for (i = 0; n < total - players; i++) {
        if (D_800D7730[i].racer->unk26 == 0) {
            players--;
            g = 100;
            b = 0;
        } else {
            g = 255;
            b = 50;
        }
        sprintf(str, "%s   %ld   %s", D_800A6490[n], D_800D7730[i].score, D_800D7730[i].racer->name);
        RR_textDrawEx(str, x * sx, y * sy, 255, g, b, a, 0, 0, 0, 0, 2, 0, 1, 1.0f);
        y += 15;
        n++;
    }
    g = 100;
    b = 0;
    for (; i < D_800A656C; i++) {
        if (D_800D7730[i].racer->unk26 == 0) {
            if (n == total - 1) {
                sprintf(str, "Lame   %ld   %s", D_800D7730[i].score, D_800D7730[i].racer->name);
            } else {
                sprintf(str, "%s   %ld   %s", D_800A6490[n], D_800D7730[i].score, D_800D7730[i].racer->name);
            }
            RR_textDrawEx(str, x * sx, y * sy, 255, g, b, a, 0, 0, 0, 0, 2, 0, 1, 1.0f);
            y += 15;
            n++;
        }
    }
}

void RR_raceResultsPost(void) {
    if (D_800A65A8 == 0) {
        if (D_800D7620.unk5C) {
            if (D_800D8520.mode == 8) {
                RR_copResultsDraw();
            } else {
                RR_scoreResultsDraw();
            }
        } else {
            RR_raceResultsDraw();
        }
    }
    RR_buttonHintsDraw(NULL, NULL, " CONTINUE");
    if (g_menu_buttons[0] & 0x9000) {
        RR_stateRequest(g_state_links[g_state].next);
    }
}

// The racer event a (and b, if not 0) happened to most often, and the next one after him.
// Returns how often; -1: nobody.
s32 RR_statTop(s32 a, s32 b, s32 *who, s32 *second, s32 *second_who) {
    s32 i;
    s32 n;
    s32 best = 0;

    *who = -1;
    *second = 0;
    *second_who = -1;
    for (i = 0; i < D_800A656C; i++) {
        if (b) {
            n = D_800D8570[i].events.count[a] + D_800D8570[i].events.count[b];
        } else {
            n = D_800D8570[i].events.count[a];
        }
        if (n > best) {
            *second = best;
            *second_who = *who;
            best = n;
            *who = i;
        } else if (n > *second) {
            *second = n;
            *second_who = i;
        }
    }
    return best;
}

// 1 until it is the line's turn to appear.
s32 RR_statLineHidden(s32 line) {
    if ((line + 0.2f) * D_800A6670 < D_800A1818) {
        return 0;
    }
    return 1;
}

// 1 the first time a line is shown.
s32 RR_statLineIsNew(s32 line) {
    if (line >= 20) {
        return 0;
    }
    if (D_800D8470[line] == 0) {
        D_800D8470[line] = 1;
        return 1;
    }
    return 0;
}

void RR_statLinesReset(void) {
    s32 i;

    for (i = 0; i < 20; i++) {
        D_800D8470[i] = 0;
    }
}

#define DRAW_STAT_LINE(str, font)                                                                  \
    RR_textDrawEx(str, *x, *y, D_8009E208[0], D_8009E208[1], D_8009E208[2], D_8009E208[3], 0, 0, 0, 0, \
                  font, 0, 1, D_800A666C);                                                         \
    *y += D_800A666C * 24.0f * sy

// Statistics of the mode where the player is a cop.
void RR_statsCopDraw(f32 *x, f32 *y, s32 *line) {
    char str[60];
    s32 n;
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    *x *= sx;
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = D_800D7620.unk34 + D_800D7620.unk38;
    if (n > 0) {
        (*line)++;
        sprintf(str, "Perps busted: %ld", n);
        DRAW_STAT_LINE(str, 3);
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = D_800D8570[0].info->score;
    (*line)++;
    if (n > 0) {
        sprintf(str, "You got %ld of them!", n);
    } else {
        sprintf(str, "You did not get any of them.");
    }
    DRAW_STAT_LINE(str, 3);
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = D_800D7620.unk3C + D_800D7620.perps;
    if (n > 0) {
        (*line)++;
        sprintf(str, "Suspects at large: %ld", n);
        DRAW_STAT_LINE(str, 2);
    }
    if (n == 0) {
        (*line)++;
        sprintf(str, "You have laid down the law!");
        DRAW_STAT_LINE(str, 2);
    }
}

// Statistics of a race with several players: who did it most.
void RR_statsMultiDraw(f32 *x, f32 *y, s32 *line) {
    char str[60];
    s32 who;
    s32 second;
    s32 second_who;
    s32 n;
    s32 total = 0;
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    *x *= sx;
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = RR_statTop(1, 0, &who, &second, &second_who);
    if (n > 0 && who < D_800A6578) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            func_8005818C();
        }
        total += n;
        sprintf(str, "Batteries: %ld by %s", n, D_800D8570[who].name);
        DRAW_STAT_LINE(str, 3);
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = RR_statTop(5, 3, &who, &second, &second_who);
    if (n > 0 && who < D_800A6578) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            func_8005820C();
        }
        sprintf(str, "Accidents caused: %ld by %s", n, D_800D8570[who].name);
        DRAW_STAT_LINE(str, 3);
        total += n;
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = RR_statTop(23, 24, &who, &second, &second_who);
    if (n > 0 && who < D_800A6578) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            func_80058284();
        }
        sprintf(str, "Hit and runs: %ld by %s", n, D_800D8570[who].name);
        DRAW_STAT_LINE(str, 3);
        total += n;
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = RR_statTop(31, 0, &who, &second, &second_who);
    if (n > 0 && who < D_800A6578) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            func_800582F4();
        }
        sprintf(str, "Resisted arrest: %ld by %s", n, D_800D8570[who].name);
        DRAW_STAT_LINE(str, 3);
        total += n;
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = RR_statTop(30, 0, &who, &second, &second_who);
    if (n > 0 && who < D_800A6578) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            func_8005833C();
        }
        sprintf(str, "Assaulted officer: %ld by %s", n, D_800D8570[who].name);
        DRAW_STAT_LINE(str, 3);
        total += n;
    }
    if (total == 0) {
        (*line)++;
        sprintf(str, "Nothing of interest");
        DRAW_STAT_LINE(str, 3);
    }
}

// Statistics of a race with one player.
void RR_statsSoloDraw(f32 *x, f32 *y, s32 *line) {
    char str[60];
    s32 n;
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    *x *= sx;
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = D_800D8570[0].events.count[1];
    if (n > 0) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            func_8005818C();
        }
        sprintf(str, "Batteries: %ld", n);
        DRAW_STAT_LINE(str, 3);
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = D_800D8570[0].events.count[5];
    n += D_800D8570[0].events.count[3];
    if (n > 0) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            func_8005820C();
        }
        sprintf(str, "Accidents caused: %ld", n);
        DRAW_STAT_LINE(str, 3);
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = D_800D8570[0].events.count[23];
    n += D_800D8570[0].events.count[24];
    if (n > 0) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            func_80058284();
        }
        sprintf(str, "Hit and runs: %ld", n);
        DRAW_STAT_LINE(str, 3);
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = D_800D8570[0].events.count[31];
    if (n > 0) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            func_800582F4();
        }
        sprintf(str, "Resisted arrest: %ld", n);
        DRAW_STAT_LINE(str, 3);
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = D_800D8570[0].events.count[30];
    if (n > 0) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            func_8005833C();
        }
        sprintf(str, "Assaulted officer: %ld", n);
        DRAW_STAT_LINE(str, 3);
    }
}

// The race's records, as long as there is room for them.
void RR_statsAwardsDraw(f32 *x, f32 *y, s32 *line) {
    char str[60];
    s32 who;
    s32 second;
    s32 second_who;
    s32 n;
    char *end;
    f32 sy = g_screen_height / 240.0f;

    if (RR_statLineHidden(*line)) {
        return;
    }
    n = RR_statTop(32, 33, &who, &second, &second_who);
    if (n > 0 && who < D_800A6578 && *y < sy * 200.0f) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            func_80058358();
        }
        if (n == 1) {
            end = D_800A6674;
        } else {
            end = D_800A6678;
        }
        if (D_800A6578 >= 2) {
            sprintf(str, "Most wanted: %s. Crashed %ld cop%s", D_800D8570[who].name, n, end);
        } else {
            sprintf(str, "Most wanted: Crashed %ld cop%s", n, end);
        }
        DRAW_STAT_LINE(str, 3);
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = RR_statTop(2, 0, &who, &second, &second_who);
    if (n > 1 && who < D_800A6578 && *y < sy * 200.0f) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            func_8005842C();
        }
        if (D_800A6578 >= 2) {
            sprintf(str, "Punching bag: %s. Hit %ld times!", D_800D8570[who].name, n);
        } else {
            sprintf(str, "Punching bag: Hit %ld times!", n);
        }
        DRAW_STAT_LINE(str, 3);
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = RR_statTop(39, 0, &who, &second, &second_who);
    if (n > 0 && who < D_800A6578 && *y < sy * 200.0f) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            func_800584BC();
        }
        if (n == 1) {
            end = D_800A6674;
        } else {
            end = D_800A6678;
        }
        if (D_800A6578 >= 2) {
            sprintf(str, "Master thief: %s. Stole %ld weapon%s", D_800D8570[who].name, n, end);
        } else {
            sprintf(str, "Master thief: Stole %ld weapon%s", n, end);
        }
        DRAW_STAT_LINE(str, 3);
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = RR_statTop(27, 0, &who, &second, &second_who);
    if (n > 1 && who < D_800A6578 && *y < sy * 200.0f) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            func_800584D8();
        }
        if (D_800A6578 >= 2) {
            sprintf(str, "Cage rattler: %s. Damaged %ld cars!", D_800D8570[who].name, n);
        } else {
            sprintf(str, "Cage rattler: Damaged %ld cars!", n);
        }
        DRAW_STAT_LINE(str, 3);
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = RR_statTop(40, 0, &who, &second, &second_who);
    if (n > 0 && who < D_800A6578 && *y < sy * 200.0f) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            func_800584BC();
        }
        if (n == 1) {
            end = D_800A6674;
        } else {
            end = D_800A6678;
        }
        if (D_800A6578 >= 2) {
            sprintf(str, "Butterfingers: %s. Lost %ld weapon%s", D_800D8570[who].name, n, end);
        } else {
            sprintf(str, "Butterfingers: Lost %ld weapon%s", n, end);
        }
        DRAW_STAT_LINE(str, 3);
    }
    if (RR_statLineHidden(*line)) {
        return;
    }
    n = RR_statTop(36, 0, &who, &second, &second_who);
    if (n > 1 && who < D_800A6578 && *y < sy * 200.0f) {
        (*line)++;
        if (RR_statLineIsNew(*line)) {
            func_8005850C();
        }
        if (D_800A6578 >= 2) {
            sprintf(str, "Lightning rod: %s. Shocked %ld times!", D_800D8570[who].name, n);
        } else {
            sprintf(str, "Lightning rod: Shocked %ld times!", n);
        }
        DRAW_STAT_LINE(str, 3);
    }
}

// The statistics screen after a race; the text shrinks until it fits.
void RR_statsPost(void) {
    f32 x;
    f32 y;
    s32 line;
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    x = sx * 40.0f;
    y = sy * 55.0f;
    RR_colorPulse(D_8009E13C, D_8009E14C);
    line = 0;
    if (D_800D8520.mode == 8) {
        RR_statsCopDraw(&x, &y, &line);
    } else if (D_800A6578 >= 2) {
        RR_statsMultiDraw(&x, &y, &line);
    } else {
        RR_statsSoloDraw(&x, &y, &line);
    }
    if (D_800D8520.mode != 8) {
        RR_statsAwardsDraw(&x, &y, &line);
    }
    // The else is a dead store; it's inferred from the ROM working out D_800D8520's address again below.
    if (y >= sy * 200.0f) {
        D_800A666C -= 0.02f;
    } else {
        sx = 0.0f;
    }
    RR_buttonHintsDraw(NULL, NULL, " CONTINUE");
    if ((g_menu_buttons[0] & 0x9000) && D_800A1818 > 0.9f) {
        if (g_state == 21 && D_800D8520.mode != 8) {
            D_800A6680 = RR_wrapI(D_800A6680 + 1, 0, D_800A7420[D_800A6690] - 1);
        } else if (g_state == 31) {
            D_8009EF28 = 1;
        }
        RR_stateRequest(g_state_links[g_state].next);
    }
}

void func_80071CD8(void) {
    RR_screenReset();
    func_80058084();
}

void func_80071CFC(void) {
    RR_screenReset();
    if (D_8009F05C == 0) {
        D_8009F05C = RR_randI(100) < 50 ? 1 : 2;
    }
    func_80058044(D_8009F05C);
}

void func_80071D50(void) {
}

void func_80071D58(void) {
}

// The attract mode's next track; the camera changes too.
s32 RR_attractNextTrack(s32 track) {
    D_800A4FC0 = (D_800A4FC0 + 1) % 2;
    track++;
    if (track >= 38) {
        track = 0;
    }
    return track;
}

void RR_attractLoadEnter(void) {
    D_800A21E0 = D_800A64D8 % 4 + 1;
    D_800A64D8 = D_800A64DC = RR_attractNextTrack(D_800A64D8);
    RR_raceLoadEnter();
}

void func_80071DF8(void) {
}

void RR_attractRacePost(void) {
    RR_colorPulse(D_8009E13C, D_8009E14C);
    D_800A6594 = D_800A77C8[CHEAT_14] == 0;
    if (D_800A6594) {
        RR_textDraw("Press Start", 115.0f, 200.0f, g_pulse_color, 2, 1.0f);
    }
    if (D_800A2192 == 0) {
        D_800D7620.unk50 += g_frame_dt;
        if (D_800D7620.unk58) {
            D_800D7620.unk54 += g_frame_dt;
            if (D_800D7620.unk54 > 2.0f) {
                RR_stateRequest(g_state_links[g_state].next);
            }
        } else {
            D_800D7620.unk58 = func_800740A0();
        }
    }
    if (D_800A1818 > 500.0f || (g_menu_buttons[0] & 0x1000)) {
        RR_stateRequest(32);
        D_8009E128 = 2;
    } else if (g_menu_buttons[0]) {
        D_800A4FC0 = (D_800A4FC0 + 1) % 2;
        D_800A4FA0[0] = D_800A4FC4[D_800A4FC0];
    }
}

void RR_titlePost(void) {
    if (g_title_frames && g_intro_skip == 0) {
        if (!(g_cont_pattern & 1)) {
            g_title_frames = 0;
        } else {
            RR_colorPulse(D_8009E13C, D_8009E14C);
            RR_textDraw("Press Start", 115.0f, 200.0f, g_pulse_color, 2, 1.0f);
            if (D_800A1818 > 500.0f || (g_menu_buttons[0] & 0x1000)) {
                RR_stateRequest(32);
                D_8009E128 = 2;
            }
        }
    }
}

void RR_attractRaceEnter(void) {
    s32 i;

    D_800A6414 = 0;
    D_800A2194 = 15;
    D_800A6410 += D_800A6414;   // inferred: the ROM loads D_800A6410 here and does nothing with it
    D_800A6578 = 0;
    if (D_800A6574 + D_800A6570 > D_800BC9C0) {
        D_800A6570 = D_800BC9C0 - D_800A6574;
    }
    D_800A656C = D_800A6574 + D_800A6570;
    D_8009EAE4 = 1;
    D_800D8520.mode = 1;
    func_8006CB8C();
    D_800D8520.unk0 = 0;
    D_800D8520.mode = 1;
    D_800D8520.track = D_800A64DC;
    for (i = 0; i < 8; i++) {
        D_800D8520.unkC[i] = 0;
    }
    D_800D8520.type = D_800A21E0;
    D_800A6418 = D_800A21E0 - 1;
    D_800D8520.unk3C = 0.175f;
    D_800D8520.unk40 = 3.0f;
    D_800D8520.unk44 = 2.0f;
    D_800D8520.count[0] = (D_800A6574 + 1) / 2;
    D_800D8520.count[1] = D_800A6574 / 2;
    D_800D8520.count[2] = 0;
    D_800D8520.count[3] = 0;
    D_800D8520.count[7] = 0;
    D_800D8520.count[6] = D_800A6570;
    D_800D8570[0].unk20 = 1;
    func_8006CF60();
}
