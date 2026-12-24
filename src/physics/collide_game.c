// Finds everything that collides in a frame (0x8005F570 - 0x800635B0). Bikes, riders and props are filed into squares
// (CollideNode), twice: the moving grid is for tests against each other and vehicles, by a handler for the two types
// (s_collide_handlers); the static grid is for tests against scenery, walls and what was placed on the track.
// Also what a hit does to the racers: health, events and who is to blame.
#include "common.h"
#include "ai/draft.h"
#include "ai/fight.h"
#include "ai/route.h"
#include "audio/sfx.h"
#include "core/pad.h"
#include "core/quat.h"
#include "core/vec.h"
#include "gfx/inst.h"
#include "gfx/video.h"
#include "menu/cheat.h"
#include "menu/menu.h"
#include "physics/attack.h"
#include "physics/bike.h"
#include "physics/body.h"
#include "physics/collide.h"
#include "physics/collide_game.h"
#include "physics/rider.h"
#include "race/race_event.h"
#include "race/race_frame.h"
#include "race/race_load.h"
#include "world/spawn.h"
#include "world/world.h"

#define SQUARES_PER_CELL 8          // across a track cell, in the static grid
#define SQUARE_SIZE 31.25f          // of the static grid; the moving grid's squares are 8 wide
#define OBJECT_REACH 10.0f          // placed objects are tested in the squares this near

#define HARD_HIT 100.0f             // from this impulse on a bike or rider crashes into something
#define BLAME_TIME 2.0f             // seconds a racer is to blame for what happens to the one he hit
// ORIGINAL BUG: g_rumble has one entry per player, but this file sets it by Racer.view for the computer racers too,
// whose view is -1. That writes to the variable before it, g_has_controller_pak[3]: the fourth controller seems to have
// a Controller Pak, so its Rumble Pak is not looked for in a pause. Meant: only for players, as RR_attackHitRacer does
// in one of its two places.
#define RUMBLE_HIT 10               // frames (g_rumble)
#define RUMBLE_BLOW 15

// A square of a grid and what is in it (0x10 bytes).
typedef struct CollideSquare {
    s32 cell;               // the track grid's cell (static grid only)
    s32 x;                  // the square: in the cell (static grid) or in the world
    s32 y;
    CollideNode *head;
} CollideSquare;

// Wall.kind, index in WallList.
enum {
    WALL_KIND_SHEET = 0,    // upright, without thickness; the bottom may slope
    WALL_KIND_BOX = 1,      // upright, with thickness
    WALL_KIND_TRIANGLE = 2,
    WALL_KIND_COUNT = 3
};

// A wall. The coordinates are in quarters from the cell's origin, heights in eighths; their order depends on the kind.
typedef struct Wall {
    f32 thickness;               // WALL_KIND_BOX only
    union {
        struct { s16 x0, y0, x1, y1, z0, z1, h; } edge;     // WALL_KIND_SHEET
        struct { s16 x0, y0, x1, y1, z, h; } box;           // WALL_KIND_BOX
        struct { s16 x0, y0, z0, x1, y1, z1, x2, y2, z2; } tri;     // WALL_KIND_TRIANGLE
    } u;
    s16 kind;               // WALL_KIND_
} Wall;

// The walls of one 8 x 8 sub-square, one list per WALL_KIND_. Each list holds offsets that count back
// from themselves to a Wall; the lists' own offsets are from here.
typedef struct WallList {
    s16 count[WALL_KIND_COUNT];
    s16 lists[WALL_KIND_COUNT];
} WallList;

static s32 s_moving_square_count = 0; // squares used in s_moving_squares
static s32 s_static_square_count = 0; // and in s_static_squares
static f32 s_jam_push_forward = 0.4f;    // times mass and speed: what a jammed front wheel does to the bike
static f32 s_jam_push_up = 0.165f;
static f32 s_jam_pitch = 0.125f;
static f32 s_bump_min_impulse = 100.0f; // weakest hit that counts between racers
static f32 s_attack_impulse_scale = 0.15f; // of a blow's impulse, for RR_racerRamRider
static CollideSquare s_static_squares[36];
static CollideSquare s_moving_squares[133];

void RR_attackHitRacer(Racer *attacker, Racer *victim, f32 damage);
void RR_racerRamRider(Racer *attacker, Racer *victim, f32 impulse);
void RR_racerNoteBump(Racer *attacker, Racer *victim, f32 impulse);
void RR_racerNoteBikeBlow(Racer *attacker, Racer *victim, f32 impulse);

// Does nothing: the handler table needs a function for two types that never touch each other.
// UNUSED: a, b (never read).
void RR_collideNone(void *a, void *b) {
}

// The attacker puts his weapon in the front wheel of the victim's bike: the wheel stops, and a riding bike is thrown
// forward over it.
// The front wheel is marked as jammed, stops turning and slides, the rear wheel leaves the ground. If the bike rides,
// it gets a push forward and up and a turn about its side axis, all by its mass and speed and stronger with a damage
// power-up or cheat. The blame for a crash in the next BLAME_TIME seconds is started. See ORIGINAL BUG below.
void RR_racerJamWheel(Racer *attacker, Racer *victim) {
    Bike *bike = victim->bike;
    Rider *attacker_rider = attacker->rider;
    Body *body = &bike->body;
    Vec3f impulse;
    f32 power;

    RR_racerEventAdd(&attacker->events, RACER_EVENT_JAMMED, victim->name, 0);
    RR_racerEventAdd(&victim->events, RACER_EVENT_WAS_JAMMED, attacker->name, 0);
    bike->wheel[WHEEL_FRONT].jammed = 1;
    bike->wheel[WHEEL_FRONT].jam_timer = 0.0f;
    bike->wheel[WHEEL_FRONT].omega = 0.0f;
    if (bike->wheel[WHEEL_FRONT].state == WHEEL_STATE_ROLLING) {
        RR_bikeWheelStartSlide(&bike->wheel[WHEEL_FRONT]);
    }
    bike->wheel[WHEEL_REAR].new_state = WHEEL_STATE_AIR;
    if (bike->state == BIKE_STATE_RIDING) {
        if (attacker_rider->power_up == POWER_UP_DOUBLE_DAMAGE || g_damage_x2_all) {
            power = 1.25f;
        } else if (attacker_rider->power_up == POWER_UP_QUAD_DAMAGE || g_damage_x4_all) {
            power = 1.5f;
        } else {
            power = 1.0f;
        }
        RR_vec3Scale(&bike->forward_axis, &impulse, power * s_jam_push_forward * body->params.mass * body->speed);
        RR_vec3AddMaxLength(&body->impulse, &impulse, &body->impulse);
        RR_vec3Scale(&bike->normal_axis, &impulse, power * s_jam_push_up * body->params.mass * body->speed);
        RR_vec3AddMaxLength(&body->impulse, &impulse, &body->impulse);
        RR_vec3Scale(&bike->side_axis, &impulse, power * s_jam_pitch * body->params.mass * body->speed);
        RR_vec3AddMaxLength(&body->ang_impulse, &impulse, &body->ang_impulse);
        RR_sfxWheelJam(attacker->bike, bike);
        g_rumble[bike->racer->view] = RUMBLE_HIT;
    }
    // ORIGINAL BUG (likely): last_hitter is not set to the attacker, as every other hit does. He gets no points if the
    // jam makes the victim crash; and if nobody had hit the victim before, a knockout by another racer in this time
    // counts a RACER_EVENT_TAG_TEAM for last_hitter NULL, which writes to an address near 0. Clearing blame.racer has
    // the same danger if the bike lies already: RR_collideBikeProp then uses it as a racer.
    victim->rider->blame.time = BLAME_TIME;
    victim->rider->blame.racer = NULL;
    victim->rider->blame.chain = 0;
    victim->bike->blame.time = BLAME_TIME;
    victim->bike->blame.racer = NULL;
    victim->bike->blame.chain = 0;
}

// Two bikes near each other: they push each other away, ride in each other's slipstream, and bump.
// The one further back is kept off a little (within 50, two players within 75), and within 25 one may draft (less
// drag). If they can touch, they are pushed apart; when just one has crashed the other may hop over it
// (RR_bikeHitBody). A bump over s_bump_min_impulse is noted for the grudges and the blame of both, and heard. See
// ORIGINAL BUG below.
void RR_collideBikeBike(Bike *a, Bike *b) {
    Vec3f dir;
    Vec3f old_impulse_a;
    Vec3f old_impulse_b;
    Vec3f diff_a;
    Vec3f diff_b;
    f32 dist;
    f32 impulse;

    RR_vec3Sub(&a->body.pos, &b->body.pos, &dir);
    dist = RR_vec3Normalize(&dir);
    if (g_player_count >= 2 && !a->racer->is_cpu && !b->racer->is_cpu) {
        if (dist < 75.0f) {
            RR_playersRepel(a->racer, b->racer, &dir, dist);
        }
    } else if (dist < 50.0f) {
        RR_racersRepel(a->racer, b->racer, &dir, dist);
    }
    if (dist < 25.0f) {
        RR_racersDraft(a->racer, b->racer, &dir, dist);
    }
    if (RR_bikeNearBike(&a->body, &b->body, &dir, dist)) {
        if (b->tumbling && !a->tumbling) {
            impulse = RR_bikeHitBody(a, &b->body);
        } else if (a->tumbling && !b->tumbling) {
            impulse = RR_bikeHitBody(b, &a->body);
        } else {
            RR_vec3Copy(&a->body.impulse, &old_impulse_a);
            RR_vec3Copy(&b->body.impulse, &old_impulse_b);
            impulse = RR_bodyHitBody(&a->body, &b->body);
            // ORIGINAL BUG: hit_impulse gets the added impulses with the wrong sign (old - new). No effect, because
            // nothing reads it. Meant: new - old, as in RR_bikeHitWall.
            RR_vec3Sub(&old_impulse_a, &a->body.impulse, &diff_a);
            RR_vec3Sub(&old_impulse_b, &b->body.impulse, &diff_b);
            RR_vec3Add(&a->hit_impulse, &diff_a, &a->hit_impulse);
            RR_vec3Add(&b->hit_impulse, &diff_b, &b->hit_impulse);
        }
        if (impulse > s_bump_min_impulse) {
            RR_grudgeBump(a->racer, b->racer);
            RR_racerNoteBump(a->racer, b->racer, impulse);
            RR_racerNoteBump(b->racer, a->racer, impulse);
            RR_sfxBikesBump(a, b, impulse);
        }
    }
}

// A bike against a rider: it runs into him (never into its own rider while he is on it), and his blow may land on it.
// First bike against body (RR_bikeHitBody). Only a bike in the air or on its rear wheel hurts him by that
// (RR_racerRamRider); one who is on foot also gets the tag. Then his blow, if it can hit now and has not yet: a short
// kick pushes the bike and makes him to blame for a crash; a move that jams wheels must touch the front wheel, and
// costs him the weapon. If that was his last of the kind, the next weapon he has is picked.
void RR_collideBikeRider(Bike *bike, Rider *rider) {
    Hit hit;
    Vec3f dir;
    f32 dist;
    f32 impulse;
    Bike *same_bike = bike;

    if (rider->bike != bike || !rider->on_bike) {
        RR_vec3Sub(&bike->body.pos, &rider->body.pos, &dir);
        dist = RR_vec3Normalize(&dir);
        if (RR_bikeNearRider(&bike->body, &rider->body, &dir, dist)) {
            impulse = RR_bikeHitBody(bike, &rider->body);
            if (bike->state != BIKE_STATE_AIRBORNE && bike->state != BIKE_STATE_WHEELIE) {
                impulse = 0.0f;
            }
            if (impulse > 40.0f) {
                RR_racerRamRider(bike->racer, rider->racer, impulse);
                if (impulse > s_bump_min_impulse) {
                    RR_racerNoteBump(rider->racer, bike->racer, impulse);
                }
                if (!rider->on_bike) {
                    RR_tagPass(bike->racer, rider->racer);
                }
            }
        }
    }
    if (rider->bike != same_bike && rider->blow_live && !rider->has_hit) {
        if (rider->move->id == ATTACK_MOVE_KICK_TAP) {
            dist = RR_vec3Distance(&rider->attack.weapon.pos, &bike->body.pos);
            if (RR_bodyNearBody(&rider->attack.weapon, &bike->body, dist) &&
                RR_bodyFindHit(&rider->attack.weapon, &bike->body, &hit)) {
                impulse = RR_bodyPairImpulse(&rider->attack.weapon, &bike->body, &hit);
                impulse += RR_attackPushBody(rider, &rider->attack.weapon, &bike->body, &hit);
                RR_racerNoteBikeBlow(rider->racer, bike->racer, impulse);
                rider->has_hit = 1;
                RR_sfxBikeStruck(rider, bike);
                g_rumble[bike->racer->view] = RUMBLE_HIT;
            }
        } else if (rider->move->jams_wheel) {
            dist = RR_vec3Distance(&rider->attack.weapon.pos, &bike->body.pos);
            if (RR_bodyNearBody(&rider->attack.weapon, &bike->body, dist) &&
                RR_bodyFindHit(&rider->attack.weapon, &bike->body, &hit)) {
                if (hit.j == BIKE_SPHERE_FRONT_WHEEL) {
                    RR_racerJamWheel(rider->racer, bike->racer);
                    rider->has_hit = 1;
                    rider->bike->weapon_count[rider->weapon]--;
                    while (rider->bike->weapon_count[rider->weapon_selected] == 0) {
                        rider->weapon_selected++;
                        if (rider->weapon_selected >= (u32)WEAPON_COUNT) {
                            rider->weapon_selected = WEAPON_HANDS;
                            break;
                        }
                    }
                }
            }
        }
    }
}

// A racer's blow lands on a prop: it falls over, and if it was still alive and the blow does damage it counts as a
// pedestrian hit (event and score). Any damage is enough: its health goes to 0.
void RR_attackHitProp(Racer *racer, Prop *prop, f32 damage) {
    prop->new_state = PROP_STATE_DOWN;
    if (damage > 0.0f && prop->health > 0.0f) {
        RR_racerEventAdd(&racer->events, RACER_EVENT_PED_HIT, racer->name, racer->rider->weapon);
        RR_scorePedHit(racer);
        prop->health = 0.0f;
    }
}

// A racer runs a prop over: if it was still alive it falls, its health goes to 0, and it counts as a pedestrian run
// over (event and score). Nothing happens the second time.
void RR_racerRunOverProp(Racer *racer, Prop *prop) {
    if (prop->health > 0.0f) {
        RR_racerEventAdd(&racer->events, RACER_EVENT_PED_RUN_OVER, racer->name, 0);
        RR_scorePedHit(racer);
        prop->health = 0.0f;
        prop->new_state = PROP_STATE_DOWN;
    }
}

// A bike against a prop, which is an upright cylinder while it stands or walks and a body with spheres when it is down.
// Only a hit stronger than the prop's mass runs it over. If the bike has crashed, whoever is to blame for that
// (blame.racer) gets the points, else its own racer. A standing prop that is hit is also heard and felt.
void RR_collideBikeProp(Bike *bike, Prop *prop) {
    Vec3f dir;
    f32 dist;
    f32 impulse;

    RR_vec3Sub(&bike->body.pos, &prop->body.pos, &dir);
    dir.z = 0.0f;
    dist = RR_vec3Normalize(&dir);
    if (RR_bikeNearProp(&bike->body, prop, &dir, dist)) {
        if (prop->state == PROP_STATE_STANDING || prop->state == PROP_STATE_WALKING) {
            impulse = RR_bikeHitProp(bike, prop);
            if (impulse > 0.0f) {
                RR_sfxBikeHitProp(bike, prop, impulse);
                g_rumble[bike->racer->view] = RUMBLE_HIT;
            }
        } else {
            impulse = RR_bikeHitBody(bike, &prop->body);
        }
        if (bike->tumbling) {
            if (impulse > prop->body.params.mass) {
                RR_racerRunOverProp(bike->blame.racer, prop);
            }
        } else if (impulse > prop->body.params.mass) {
            RR_racerRunOverProp(bike->racer, prop);
        }
    }
}

// A bike against a vehicle, which is a box: v0 - v1 is the bottom edge of its right side, and its width the box's
// thickness.
// The two corners come from the vehicle's middle, its axes, length and width. RR_bikeHitVehicle does the rest. From
// HARD_HIT on it is a crash: hit_hard is set for the bike's update, with sound and rumble.
void RR_collideBikeTraffic(Bike *bike, Traffic *traffic) {
    Vec3f v0;
    Vec3f v1;
    f32 impulse;

    v0.x = traffic->body.pos.x - traffic->width * 0.5f * traffic->body.axis_y.x -
        traffic->length * 0.5f * traffic->body.axis_x.x;
    v0.y = traffic->body.pos.y - traffic->width * 0.5f * traffic->body.axis_y.y -
        traffic->length * 0.5f * traffic->body.axis_x.y;
    v0.z = traffic->body.pos.z;
    v1.x = traffic->body.pos.x - traffic->width * 0.5f * traffic->body.axis_y.x +
        traffic->length * 0.5f * traffic->body.axis_x.x;
    v1.y = traffic->body.pos.y - traffic->width * 0.5f * traffic->body.axis_y.y +
        traffic->length * 0.5f * traffic->body.axis_x.y;
    v1.z = traffic->body.pos.z;
    impulse = RR_bikeHitVehicle(bike, traffic, &v0, &v1, traffic->height, traffic->width);
    if (impulse > HARD_HIT) {
        bike->hit_hard = 1;
        RR_sfxCrash(bike, impulse);
        g_rumble[bike->racer->view] = RUMBLE_HIT;
    }
}

// The same box against a rider, on his bike or not, and against his blow.
// His body is pushed off. If he is on foot and the hit is hard it counts as roadkill, with a sound. A blow that can hit
// now and touches the vehicle counts as RACER_EVENT_HIT_VEHICLE and is used up (has_hit); the vehicle feels nothing.
void RR_collideRiderTraffic(Rider *rider, Traffic *traffic) {
    Vec3f v0;
    Vec3f v1;
    f32 width = traffic->width;
    f32 height;
    f32 half_width = width * 0.5f;
    f32 half_length = traffic->length * 0.5f;
    f32 impulse;

    v0.x = traffic->body.pos.x - half_width * traffic->body.axis_y.x - half_length * traffic->body.axis_x.x;
    v0.y = traffic->body.pos.y - half_width * traffic->body.axis_y.y - half_length * traffic->body.axis_x.y;
    v0.z = traffic->body.pos.z;
    v1.x = traffic->body.pos.x - half_width * traffic->body.axis_y.x + half_length * traffic->body.axis_x.x;
    v1.y = traffic->body.pos.y - half_width * traffic->body.axis_y.y + half_length * traffic->body.axis_x.y;
    v1.z = traffic->body.pos.z;
    height = traffic->height;
    impulse = RR_bodyHitVehicle(&rider->body, traffic, &v0, &v1, height, width);
    if (!rider->on_bike && impulse > HARD_HIT) {
        RR_racerEventAdd(&rider->racer->events, RACER_EVENT_ROADKILL, rider->racer->name, traffic->kind);
        RR_sfxRiderImpact(rider, impulse);
    }
    if (rider->blow_live && !rider->has_hit) {
        if (RR_bodyHitVehicle(&rider->attack.weapon, traffic, &v0, &v1, height, width) != 0.0f) {
            RR_racerEventAdd(&rider->racer->events, RACER_EVENT_HIT_VEHICLE, rider->racer->name, traffic->kind);
            rider->has_hit = 1;
        }
    }
}

// The same box against a prop, which is pushed off. A hit stronger than its mass knocks it over and takes its health;
// nobody gets points for it.
void RR_collidePropTraffic(Prop *prop, Traffic *traffic) {
    Vec3f v0;
    Vec3f v1;
    f32 impulse;

    v0.x = traffic->body.pos.x - traffic->width * 0.5f * traffic->body.axis_y.x -
        traffic->length * 0.5f * traffic->body.axis_x.x;
    v0.y = traffic->body.pos.y - traffic->width * 0.5f * traffic->body.axis_y.y -
        traffic->length * 0.5f * traffic->body.axis_x.y;
    v0.z = traffic->body.pos.z;
    v1.x = traffic->body.pos.x - traffic->width * 0.5f * traffic->body.axis_y.x +
        traffic->length * 0.5f * traffic->body.axis_x.x;
    v1.y = traffic->body.pos.y - traffic->width * 0.5f * traffic->body.axis_y.y +
        traffic->length * 0.5f * traffic->body.axis_x.y;
    v1.z = traffic->body.pos.z;
    impulse = RR_bodyHitVehicle(&prop->body, traffic, &v0, &v1, traffic->height, traffic->width);
    if (impulse > 0.0f && impulse > prop->body.params.mass) {
        prop->health = 0.0f;
        prop->new_state = PROP_STATE_DOWN;
    }
}

// The taker catches the loser's weapon with his empty hand.
// The taker gets one of the kind (RR_riderAddWeapon) and the loser has one less; if that was the last of the one he has
// selected, he picks the next weapon he has, or his hands. Both blows are used up (has_hit), and both racers get an
// event.
void RR_riderTakeWeapon(Rider *taker, Rider *loser, s32 weapon) {
    RR_riderAddWeapon(taker, weapon);
    RR_sfxWeaponGet(WEAPON_GET_STOLEN, taker);
    taker->has_hit = 1;
    loser->bike->weapon_count[weapon]--;
    while (loser->bike->weapon_count[loser->weapon_selected] == 0) {
        loser->weapon_selected++;
        if (loser->weapon_selected >= (u32)WEAPON_COUNT) {
            loser->weapon_selected = WEAPON_HANDS;
            break;
        }
    }
    loser->has_hit = 1;
    RR_racerEventAdd(&taker->racer->events, RACER_EVENT_STOLE_WEAPON, loser->racer->name, weapon);
    RR_racerEventAdd(&loser->racer->events, RACER_EVENT_LOST_WEAPON, taker->racer->name, weapon);
}

// Two riders: notes who is near, pushes them apart, and lands their blows.
// Each keeps his nearest and next nearest racer, for aiming. Body against body is a bump that is only noted (no
// damage). Then the blows that can hit now (blow_live) and have not yet: weapon against weapon first, where an empty
// hand can take the other's weapon, then each against the other rider. A landed blow pushes him and takes health by the
// move's damage, times 2 or 4 with a power-up or cheat, and times 0.75 from a computer racer against a player when
// several play.
// The parameters are copied first and used once more themselves; the ROM's address reuse shows the two apart.
void RR_collideRiderRider(Rider *first, Rider *second) {
    Rider *a = first;
    Rider *b = second;
    Hit hit;
    f32 dist;
    f32 impulse;
    f32 power;

    // The two nearest racers of each.
    dist = RR_vec3Distance(&first->body.pos, &second->body.pos);
    if (dist < a->nearest_dist) {
        a->next_nearest_dist = a->nearest_dist;
        a->nearest_dist = dist;
        a->next_nearest = a->nearest;
        a->nearest = b->racer;
    } else if (dist < a->next_nearest_dist) {
        a->next_nearest_dist = dist;
        a->next_nearest = b->racer;
    }
    if (dist < b->nearest_dist) {
        b->next_nearest_dist = b->nearest_dist;
        b->nearest_dist = dist;
        b->next_nearest = b->nearest;
        b->nearest = a->racer;
    } else if (dist < b->next_nearest_dist) {
        b->next_nearest_dist = dist;
        b->next_nearest = a->racer;
    }
    // Body against body, with a quarter of their masses (on a bike a rider's mass is that of the bike and himself).
    if (RR_bodyNearBody(&a->body, &b->body, dist)) {
        a->body.params.mass *= 0.25f;
        b->body.params.mass *= 0.25f;
        impulse = RR_bodyHitBody(&a->body, &b->body);
        if (impulse > 0.0f) {
            if (impulse > s_bump_min_impulse) {
                RR_racerNoteBump(a->racer, b->racer, impulse);
                RR_racerNoteBump(b->racer, a->racer, impulse);
            }
            RR_racerRamRider(a->racer, b->racer, 0.0f);
            RR_racerRamRider(b->racer, a->racer, 0.0f);
        }
        a->body.params.mass *= 4.0f;
        b->body.params.mass *= 4.0f;
    }
    // Weapon against weapon: an empty hand that punches takes the other's weapon.
    if (a->blow_live && !a->has_hit && b->blow_live && !b->has_hit &&
        (a->weapon_selected == WEAPON_HANDS || b->weapon_selected == WEAPON_HANDS)) {
        dist = RR_vec3Distance(&b->attack.weapon.pos, &a->attack.weapon.pos);
        if (RR_bodyNearBody(&b->attack.weapon, &a->attack.weapon, dist) &&
            RR_bodyFindHit(&b->attack.weapon, &a->attack.weapon, &hit)) {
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
    // a's blow on b.
    if (a->blow_live && !a->has_hit && a->move->hits_rider) {
        dist = RR_vec3Distance(&a->attack.weapon.pos, &b->body.pos);
        if (RR_bodyNearBody(&a->attack.weapon, &b->body, dist) && RR_bodyFindHit(&a->attack.weapon, &b->body, &hit)) {
            RR_racerRamRider(
                a->racer, b->racer, s_attack_impulse_scale * RR_bodyPairImpulse(&a->attack.weapon, &b->body, &hit));
            RR_attackPushBody(a, &a->attack.weapon, &b->body, &hit);
            if (a->power_up == POWER_UP_DOUBLE_DAMAGE || g_damage_x2_all) {
                power = 2.0f;
            } else if (a->power_up == POWER_UP_QUAD_DAMAGE || g_damage_x4_all) {
                power = 4.0f;
            } else {
                power = 1.0f;
            }
            if (g_player_count >= 2 && a->racer->is_cpu && !b->racer->is_cpu) {
                RR_attackHitRacer(a->racer, b->racer, power * 0.75f * a->attack.damage);
            } else {
                RR_attackHitRacer(a->racer, b->racer, power * a->attack.damage);
            }
            a->has_hit = 1;
        }
    }
    // b's blow on a.
    if (b->blow_live && !b->has_hit && b->move->hits_rider) {
        dist = RR_vec3Distance(&b->attack.weapon.pos, &a->body.pos);
        if (RR_bodyNearBody(&b->attack.weapon, &a->body, dist) && RR_bodyFindHit(&b->attack.weapon, &a->body, &hit)) {
            RR_racerRamRider(
                b->racer, a->racer, s_attack_impulse_scale * RR_bodyPairImpulse(&b->attack.weapon, &a->body, &hit));
            RR_attackPushBody(b, &b->attack.weapon, &a->body, &hit);
            if (b->power_up == POWER_UP_DOUBLE_DAMAGE || g_damage_x2_all) {
                power = 2.0f;
            } else if (b->power_up == POWER_UP_QUAD_DAMAGE || g_damage_x4_all) {
                power = 4.0f;
            } else {
                power = 1.0f;
            }
            if (g_player_count >= 2 && b->racer->is_cpu && !a->racer->is_cpu) {
                RR_attackHitRacer(b->racer, a->racer, power * 0.75f * b->attack.damage);
            } else {
                RR_attackHitRacer(b->racer, a->racer, power * b->attack.damage);
            }
            b->has_hit = 1;
        }
    }
}

// A rider's blow against a prop, and his body against it.
// A blow that can hit now pushes the prop and knocks it down (RR_attackHitProp). Then the bodies push each other apart,
// and a push stronger than the prop's mass runs it over.
// ORIGINAL BUG: while a blow can hit, dist is still the one from the weapon in the second test. The prop then counts as
// near his body by where the weapon is: a touch can be missed for these few steps when the weapon is far from the prop.
// Probably meant: a distance of its own for each.
void RR_collideRiderProp(Rider *rider, Prop *prop) {
    Hit hit;
    f32 dist;

    dist = RR_vec3Distance(&rider->body.pos, &prop->body.pos);
    if (rider->blow_live && !rider->has_hit && rider->move->hits_rider) {
        dist = RR_vec3Distance(&rider->attack.weapon.pos, &prop->body.pos);
        if (RR_bodyNearBody(&rider->attack.weapon, &prop->body, dist) &&
            RR_bodyFindHit(&rider->attack.weapon, &prop->body, &hit)) {
            RR_bodyPairImpulse(&rider->attack.weapon, &prop->body, &hit);
            RR_attackPushBody(rider, &rider->attack.weapon, &prop->body, &hit);
            RR_attackHitProp(rider->racer, prop, rider->attack.damage);
            rider->has_hit = 1;
            RR_sfxPropStruck(rider, prop);
        }
    }
    if (RR_bodyNearBody(&rider->body, &prop->body, dist)) {
        if (RR_bodyHitBody(&rider->body, &prop->body) > prop->body.params.mass) {
            RR_racerRunOverProp(rider->racer, prop);
        }
    }
}

// Two props push each other apart if they touch, unless both just stand. Nothing else happens to them.
void RR_collidePropProp(Prop *a, Prop *b) {
    f32 dist;

    if (a->state != PROP_STATE_STANDING || b->state != PROP_STATE_STANDING) {
        dist = RR_vec3Distance(&a->body.pos, &b->body.pos);
        if (RR_bodyNearBody(&a->body, &b->body, dist)) {
            RR_bodyHitBody(&a->body, &b->body);
        }
    }
}

// RR_collideBikeRider with the two the other way round: the handler table is by the types of a and b.
void RR_collideRiderBike(Rider *rider, Bike *bike) {
    RR_collideBikeRider(bike, rider);
}

// RR_collideRiderProp with the two the other way round, for the handler table.
void RR_collidePropRider(Prop *prop, Rider *rider) {
    RR_collideRiderProp(rider, prop);
}

// RR_collideBikeProp with the two the other way round, for the handler table.
void RR_collidePropBike(Prop *prop, Bike *bike) {
    RR_collideBikeProp(bike, prop);
}

// RR_collideBikeTraffic with the two the other way round, for the handler table.
void RR_collideTrafficBike(Traffic *traffic, Bike *bike) {
    RR_collideBikeTraffic(bike, traffic);
}

// RR_collideRiderTraffic with the two the other way round, for the handler table.
void RR_collideTrafficRider(Traffic *traffic, Rider *rider) {
    RR_collideRiderTraffic(rider, traffic);
}

// RR_collidePropTraffic with the two the other way round, for the handler table.
void RR_collideTrafficProp(Traffic *traffic, Prop *prop) {
    RR_collidePropTraffic(prop, traffic);
}

// [type of a][type of b], by COLLIDE_TYPE_. 0 and 5 - 7 are not used.
static void (*s_collide_handlers[8][8])() = {
    {RR_collideNone, RR_collideNone, RR_collideNone,
     RR_collideNone, RR_collideNone},
    {RR_collideNone, RR_collideBikeBike, RR_collideBikeRider,
     RR_collideBikeProp, RR_collideBikeTraffic},
    {RR_collideNone, RR_collideRiderBike, RR_collideRiderRider,
     RR_collideRiderProp, RR_collideRiderTraffic},
    {RR_collideNone, RR_collidePropBike, RR_collidePropRider,
     RR_collidePropProp, RR_collidePropTraffic},
    {RR_collideNone, RR_collideTrafficBike, RR_collideTrafficRider,
     RR_collideTrafficProp, RR_collideNone},
};

// Empties both grids at the start of a frame's collisions, by setting their numbers of squares to 0.
void RR_collideGridsReset(void) {
    s_static_square_count = 0;
    s_moving_square_count = 0;
}

// Puts a node at the start of a list: it points to the old first one, and head to it.
void RR_collideNodePush(CollideNode **head, CollideNode *node) {
    node->next = *head;
    *head = node;
}

// Files a node into the square of the moving grid at x, y (metres).
// The squares are 8 wide and counted from the world's corner. The square is looked for in the list of used ones; a new
// one is made if it is not there. Nothing checks whether s_moving_squares is full.
void RR_collideMovingAdd(CollideNode *node, f32 x, f32 y) {
    f32 half = g_world_size * 0.5f;
    s32 square_x = (s32)(x + half) >> 3;
    s32 square_y = (s32)(y + half) >> 3;
    s32 i;

    for (i = 0; i < s_moving_square_count; i++) {
        if (s_moving_squares[i].x == square_x && s_moving_squares[i].y == square_y) {
            RR_collideNodePush(&s_moving_squares[i].head, node);
            break;
        }
    }
    if (i == s_moving_square_count) {
        s_moving_squares[i].x = square_x;
        s_moving_squares[i].y = square_y;
        s_moving_squares[i].head = NULL;
        RR_collideNodePush(&s_moving_squares[i].head, node);
        s_moving_square_count++;
    }
}

// The same for the static grid, whose squares belong to the track's cells: 8 x 8 in each, as the scenery and wall lists
// are.
// x and y are turned into quarters from the grid's corner, which give the cell and the square in it. Nothing checks
// whether s_static_squares is full.
void RR_collideStaticAdd(CollideNode *node, f32 x, f32 y) {
    f32 half = (g_grid_width * g_cell_size) >> 1;
    f32 grid_x = x * 4.0f + half;
    f32 grid_y = y * 4.0f + half;
    s32 cell_x = grid_x / g_cell_size;
    s32 square_x = (s32)(grid_x - cell_x * g_cell_size) * SQUARES_PER_CELL / g_cell_size;
    s32 cell_y = grid_y / g_cell_size;
    s32 square_y = (s32)(grid_y - cell_y * g_cell_size) * SQUARES_PER_CELL / g_cell_size;
    s32 cell = cell_x * g_grid_width + cell_y;
    s32 i;

    for (i = 0; i < s_static_square_count; i++) {
        if (s_static_squares[i].cell == cell && s_static_squares[i].x == square_x &&
            s_static_squares[i].y == square_y) {
            RR_collideNodePush(&s_static_squares[i].head, node);
            break;
        }
    }
    if (i == s_static_square_count) {
        s_static_squares[i].cell = cell;
        s_static_squares[i].x = square_x;
        s_static_squares[i].y = square_y;
        s_static_squares[i].head = NULL;
        RR_collideNodePush(&s_static_squares[i].head, node);
        s_static_square_count++;
    }
}

// Tests everything in the moving grid against what is in the same square and in the ones around it.
// Each pair goes to the handler for its two types (s_collide_handlers). Each pair of squares comes up once: a square
// looks to its left and at the three below it.
void RR_collideMovingRun(void) {
    s32 i;
    s32 j;
    CollideNode *a;
    CollideNode *b;

    for (i = 0; i < s_moving_square_count; i++) {
        for (a = s_moving_squares[i].head; a != NULL; a = a->next) {
            for (b = a->next; b != NULL; b = b->next) {
                s_collide_handlers[a->type][b->type](a->owner, b->owner);
            }
        }
        for (j = 0; j < s_moving_square_count; j++) {
            if (s_moving_squares[j].y == s_moving_squares[i].y && s_moving_squares[j].x + 1 == s_moving_squares[i].x) {
                for (a = s_moving_squares[i].head; a != NULL; a = a->next) {
                    for (b = s_moving_squares[j].head; b != NULL; b = b->next) {
                        s_collide_handlers[a->type][b->type](a->owner, b->owner);
                    }
                }
            }
            if (s_moving_squares[j].y + 1 == s_moving_squares[i].y && s_moving_squares[j].x + 1 >= s_moving_squares[i].x
                && s_moving_squares[j].x - 1 <= s_moving_squares[i].x) {
                for (a = s_moving_squares[i].head; a != NULL; a = a->next) {
                    for (b = s_moving_squares[j].head; b != NULL; b = b->next) {
                        s_collide_handlers[a->type][b->type](a->owner, b->owner);
                    }
                }
            }
        }
    }
}

// The attacker's blow lands on the victim's rider: takes health, stuns or blinds him, and counts who knocked out whom.
// damage has the power-ups in it already.
// Both racers get their events. If he is on his bike and not out yet: a move that stuns or blinds sets that time
// instead (damage is in seconds there), any other takes damage off his health. At 0 he is knocked out: score, grudge
// and gang events, the blame goes to the attacker, and if a cop did it the victim is busted and out of the race.
// Otherwise the blame for a crash in the next BLAME_TIME seconds is started.
// ORIGINAL BUG: for a computer racer this writes g_rumble[-1] (see RUMBLE_HIT).
void RR_attackHitRacer(Racer *attacker, Racer *victim, f32 damage) {
    AttackMove *move = attacker->rider->move;
    Rider *victim_rider = victim->rider;

    RR_racerEventAdd(&attacker->events, RACER_EVENT_HIT, victim->name, attacker->rider->weapon);
    if (victim->gang == GANG_COPS) {
        RR_racerEventAdd(&attacker->events, RACER_EVENT_HIT_COP, victim->name, attacker->rider->weapon);
    }
    RR_racerEventAdd(&victim->events, RACER_EVENT_WAS_HIT, attacker->name, attacker->rider->weapon);
    if (attacker->gang == GANG_COPS) {
        RR_racerEventAdd(&victim->events, RACER_EVENT_HIT_BY_COP, attacker->name, attacker->rider->weapon);
    }
    if (!victim->is_cpu) {
        g_rumble[victim->view] = RUMBLE_BLOW;
    }
    if (victim->rider->on_bike && victim_rider->health > 0.0f) {
        // These weapons take time instead of health: damage is in seconds.
        if (move->stuns) {
            RR_racerEventAdd(&victim->events, RACER_EVENT_STUNNED, attacker->name, attacker->rider->weapon);
            victim_rider->stun_time = damage;
            victim_rider->daze_timer = g_frame_dt;
            RR_sfxRiderStruck(attacker->rider, victim_rider);
            damage = 0.0f;
        }
        if (move->blinds) {
            RR_racerEventAdd(&victim->events, RACER_EVENT_BLINDED, attacker->name, attacker->rider->weapon);
            victim_rider->blind_time = damage;
            victim_rider->daze_timer = g_frame_dt;
            RR_sfxRiderStruck(attacker->rider, victim_rider);
            damage = 0.0f;
        }
        if (damage < victim_rider->max_health) {
            victim_rider->health -= damage;
            if (victim_rider->health < 0.0f) {
                victim_rider->health = 0.0f;
            }
        } else {
            victim_rider->health = 0.0f;
        }
        // Knocked out.
        if (victim_rider->health == 0.0f) {
            RR_racerEventAdd(&attacker->events, RACER_EVENT_KO, victim->name, attacker->rider->weapon);
            RR_scoreKnockout(attacker, victim);
            if (victim->gang == GANG_COPS) {
                RR_racerEventAdd(&attacker->events, RACER_EVENT_KO_COP, victim->name, attacker->rider->weapon);
            } else if (victim->gang == attacker->gang) {
                RR_racerEventAdd(&attacker->events, RACER_EVENT_DOWNED_OWN_GANG, victim->name, attacker->rider->weapon);
            } else {
                RR_racerEventAdd(
                    &attacker->events, RACER_EVENT_DOWNED_OTHER_GANG, victim->name, attacker->rider->weapon);
            }
            RR_racerEventAdd(&victim->events, RACER_EVENT_WAS_KO, attacker->name, attacker->rider->weapon);
            RR_grudgeKnockout(attacker, victim);
            // By a cop: busted, the race is over for him.
            if (attacker->gang == GANG_COPS) {
                RR_racerEventAdd(&victim->events, RACER_EVENT_BUSTED, attacker->name, attacker->rider->weapon);
                if (victim->info->racing) {
                    victim->info->busted = 1;
                    victim->info->racing = 0;
                    victim->race_time += (u32)(g_race.time * 100.0f);
                    if (!victim->is_cpu) {
                        g_race.players_left--;
                        if (g_skins[attacker->skin].is_male) {
                            g_cop_picture = COP_PICTURE_MALE;
                        } else {
                            g_cop_picture = COP_PICTURE_FEMALE;
                        }
                    }
                    g_race.racers_left--;
                    g_race.busted++;
                }
            }
            if (victim_rider->blame.time > 0.0f) {
                if (victim_rider->blame.last_hitter != attacker) {
                    RR_racerEventAdd(&victim_rider->blame.last_hitter->events, RACER_EVENT_TAG_TEAM, victim->name,
                        attacker->rider->weapon);
                }
            }
            victim->bike->blame.racer = attacker;
            victim->bike->blame.chain = 0;
            victim_rider->blame.racer = attacker;
            victim_rider->blame.chain = 0;
        } else {
            RR_grudgeHit(attacker, victim);
            victim->bike->blame.time = BLAME_TIME;
            victim->bike->blame.racer = NULL;
            victim->bike->blame.chain = 0;
            victim_rider->blame.chain = 0;
            victim_rider->blame.time = BLAME_TIME;
            victim_rider->blame.racer = NULL;
        }
        victim->rider->blame.last_hitter = attacker;
        victim->bike->blame.last_hitter = attacker;
        if (damage > 0.0f) {
            RR_sfxRiderStruck(attacker->rider, victim_rider);
            g_rumble[victim->view] = RUMBLE_HIT;
        }
    }
}

// The attacker runs into the victim's rider and takes some of his health: impulse^2 / 1000. An impulse of 0 only notes
// the hit.
// At 0 he is knocked out. If somebody else is to blame for the attacker being out of control, the knockout is that
// racer's (chain counts the racers in between); one the attacker caused by his own crash gets RACER_EVENT_OUCH too. If
// he stays on, the blame for a crash in the next BLAME_TIME seconds goes to the attacker, or to whoever is to blame for
// him. See ORIGINAL BUG below.
void RR_racerRamRider(Racer *attacker, Racer *victim, f32 impulse) {
    Rider *victim_rider = victim->rider;
    s32 chain;

    if (victim_rider->on_bike && victim_rider->health > 0.0f) {
        if (impulse < victim_rider->max_health) {
            victim_rider->health -= impulse * impulse * 0.001f;
            if (victim_rider->health < 0.0f) {
                victim_rider->health = 0.0f;
            }
        } else {
            victim_rider->health = 0.0f;
        }
        if (victim_rider->health == 0.0f) {
            RR_racerEventAdd(&victim->events, RACER_EVENT_WAS_KO, attacker->name, 0);
            RR_grudgeKnockout(attacker, victim);
            if (victim->rider->blame.time > 0.0f) {
                if (victim->rider->blame.last_hitter != attacker) {
                    RR_racerEventAdd(&victim->rider->blame.last_hitter->events, RACER_EVENT_TAG_TEAM, victim->name, 0);
                }
            }
            victim->bike->blame.last_hitter = attacker;
            victim->rider->blame.last_hitter = attacker;
            // Whose knockout is it?
            if (attacker->bike->blame.racer != NULL) {
                if (attacker->bike->blame.racer != attacker) {
                    RR_racerEventAdd(&attacker->bike->blame.racer->events, RACER_EVENT_KO, victim->name, 0);
                    // ORIGINAL BUG (likely): the event goes to the racer to blame, but the score to the attacker. In a
                    // deathmatch the wrong one gets the point. Probably meant: blame.racer, as in RR_racerCrashCount.
                    RR_scoreKnockout(attacker, victim);
                    RR_racerEventAdd(&attacker->bike->blame.racer->events, RACER_EVENT_CHAIN_KO, victim->name, 0);
                    chain = attacker->bike->blame.chain + 1;
                    RR_racerEventRaise(&attacker->bike->blame.racer->events, RACER_EVENT_CASCADE, chain);
                    victim->bike->blame.racer = attacker->bike->blame.racer;
                    victim->bike->blame.chain = chain;
                    victim->rider->blame.racer = attacker->bike->blame.racer;
                    victim->rider->blame.chain = chain;
                } else {
                    RR_racerEventAdd(&attacker->events, RACER_EVENT_KO, victim->name, 0);
                    RR_racerEventAdd(&attacker->events, RACER_EVENT_OUCH, victim->name, 0);
                    RR_scoreKnockout(attacker, victim);
                    victim->bike->blame.racer = attacker;
                    victim->bike->blame.chain = 0;
                    victim->rider->blame.racer = attacker;
                    victim->rider->blame.chain = 0;
                }
            } else {
                RR_racerEventAdd(&attacker->events, RACER_EVENT_KO, victim->name, 0);
                RR_scoreKnockout(attacker, victim);
                victim->bike->blame.racer = attacker;
                victim->bike->blame.chain = 0;
                victim->rider->blame.racer = attacker;
                victim->rider->blame.chain = 0;
            }
        } else {
            victim->rider->blame.last_hitter = attacker;
            victim->bike->blame.last_hitter = attacker;
            if (attacker->bike->blame.racer != NULL && attacker->bike->blame.racer != attacker &&
                attacker->bike->blame.racer != victim) {
                victim->bike->blame.time = BLAME_TIME;
                victim->rider->blame.time = BLAME_TIME;
                victim->bike->blame.racer = attacker->bike->blame.racer;
                victim->bike->blame.chain = attacker->bike->blame.chain + 1;
                victim->rider->blame.racer = attacker->bike->blame.racer;
                victim->rider->blame.chain = attacker->bike->blame.chain + 1;
            } else {
                victim->rider->blame.time = BLAME_TIME;
                victim->rider->blame.racer = NULL;
                victim->bike->blame.chain = 0;
                victim->rider->blame.chain = 0;
                victim->bike->blame.time = BLAME_TIME;
                victim->bike->blame.racer = NULL;
            }
        }
    }
}

// The attacker bumps the victim: notes who is to blame if the victim crashes in the next BLAME_TIME seconds.
// Only for a rider on his bike whom nobody is to blame for yet. last_hitter is the attacker. If the attacker himself is
// out of control because of a third racer, that one is to blame and the chain gets one longer; nothing is taken from
// the health.
// UNUSED: impulse (never read).
void RR_racerNoteBump(Racer *attacker, Racer *victim, f32 impulse) {
    if (victim->rider->on_bike && victim->rider->health > 0.0f && victim->bike->blame.racer == NULL) {
        victim->rider->blame.last_hitter = attacker;
        victim->bike->blame.last_hitter = attacker;
        if (attacker->bike->blame.racer != NULL) {
            victim->bike->blame.time = BLAME_TIME;
            victim->rider->blame.time = BLAME_TIME;
            if (attacker->bike->blame.racer != attacker && attacker->bike->blame.racer != victim) {
                victim->bike->blame.racer = attacker->bike->blame.racer;
                victim->bike->blame.chain = attacker->bike->blame.chain + 1;
                victim->rider->blame.racer = attacker->bike->blame.racer;
                victim->rider->blame.chain = attacker->bike->blame.chain + 1;
            } else {
                victim->bike->blame.racer = attacker;
                victim->bike->blame.chain = 0;
                victim->rider->blame.racer = attacker;
                victim->rider->blame.chain = 0;
            }
        } else {
            victim->rider->blame.time = BLAME_TIME;
            victim->rider->blame.racer = NULL;
            victim->rider->blame.chain = 0;
            victim->bike->blame.time = BLAME_TIME;
            victim->bike->blame.racer = NULL;
            victim->bike->blame.chain = 0;
        }
    }
}

// The attacker's kick lands on the victim's bike: he is to blame if the victim crashes in the next BLAME_TIME seconds.
// Sets last_hitter and racer to him, for the victim's rider and bike, with a chain of -1. Only if the rider is on the
// bike and has health left.
// UNUSED: impulse (never read).
void RR_racerNoteBikeBlow(Racer *attacker, Racer *victim, f32 impulse) {
    if (victim->rider->on_bike && victim->rider->health > 0.0f) {
        victim->rider->blame.last_hitter = attacker;
        victim->bike->blame.last_hitter = attacker;
        victim->rider->blame.time = BLAME_TIME;
        victim->rider->blame.racer = attacker;
        victim->rider->blame.chain = -1;
        victim->bike->blame.time = BLAME_TIME;
        victim->bike->blame.racer = attacker;
        victim->bike->blame.chain = -1;
    }
}

// Forgets every active rider's nearest and next nearest racer (NULL, 10000 and 11000 away) before RR_collideRiderRider
// looks for them again.
void RR_nearestRacersReset(void) {
    u32 i;
    Racer *racers = g_racers;
    Rider *rider;

    for (i = 0; i < g_racer_count; i++) {
        if (racers[i].active) {
            rider = racers[i].rider;
            rider->nearest_dist = 10000.0f;
            rider->nearest = NULL;
            rider->next_nearest_dist = 11000.0f;
            rider->next_nearest = NULL;
        }
    }
}

// The size of a pickup, in hundredths as all DfSubs: 4 across, 12 high.
static DfSub s_pickup_size = {{0}, 400, 400, 1200, 0, ROAD_OBJECT_TAG_PICKUP};

// Everything in the static grid against the objects placed on the track (g_object_insts): signs, and things to pick up.
// Each object in a loaded cell is a box or a post, by its DfSub; a pickup is a cylinder of s_pickup_size. It is tested
// against the bikes, riders, blows and props in every used square within OBJECT_REACH of it. A hard hit makes a bike
// crash (hit_hard). Only riders touch pickups; one that is taken (RR_riderTouchPickup) is removed from the list at the
// end.
void RR_collidePlacedRun(void) {
    Vec3f v0;
    Vec3f v1;
    Inst *inst;
    Inst *next;
    s32 taken;
    DfSub *shape;
    CollideNode *node;
    Bike *bike;
    Rider *rider;
    Prop *prop;
    f32 height;
    f32 depth;
    f32 impulse;
    f32 square_x;
    f32 square_y;
    s32 cell_x;
    s32 cell_y;
    s32 cell;
    s32 i;

    inst = g_object_insts;
    while (inst != NULL) {
        cell = GRID_CELL_AT(inst->owner.link->pos);
        taken = 0;
        next = inst->next;
        if (g_grid_cells[cell].type != LOAD_STATE_LOADED) {
            inst = next;
            continue;
        }
        if (inst->type == INST_TYPE_SIGN) {
            shape = &g_road_object_defs[inst->index]->sub;
        } else {
            shape = &s_pickup_size;
        }
        // The box: v0 - v1 is the bottom edge of its front side. Sizes are in hundredths, so 0.005 is half of one.
        if (shape->is_box) {
            v0.x = -shape->width * 0.005f;
            v0.y = -shape->depth * 0.005f;
            v0.z = 0.0f;
            v1.x = shape->width * 0.005f;
            v1.y = -shape->depth * 0.005f;
            v1.z = 0.0f;
            RR_quatRotate(&inst->model->xform->rot, &v0, &v0);
            RR_quatRotate(&inst->model->xform->rot, &v1, &v1);
            RR_vec3Add(&v0, &inst->owner.link->pos, &v0);
            RR_vec3Add(&v1, &inst->owner.link->pos, &v1);
            height = shape->height * 0.01f;
            depth = shape->depth * 0.01f;
            for (i = 0; i < s_static_square_count; i++) {
                cell = s_static_squares[i].cell;
                if (g_grid_cells[cell].type == LOAD_STATE_LOADED) {
                    cell_x = cell / g_grid_width;
                    cell_y = cell % g_grid_width;
                    // The corner of the square in the world.
                    square_x = g_cell_size * cell_x - ((g_grid_width * g_cell_size) >> 1);
                    square_y = g_cell_size * cell_y - ((g_grid_width * g_cell_size) >> 1);
                    square_x *= 0.25f;
                    square_y *= 0.25f;
                    square_x += s_static_squares[i].x * SQUARE_SIZE;
                    square_y += s_static_squares[i].y * SQUARE_SIZE;
                    if (!(inst->owner.link->pos.x + OBJECT_REACH < square_x) &&
                        !(inst->owner.link->pos.x - OBJECT_REACH > square_x + SQUARE_SIZE) &&
                        !(inst->owner.link->pos.y + OBJECT_REACH < square_y) &&
                        !(inst->owner.link->pos.y - OBJECT_REACH > square_y + SQUARE_SIZE)) {
                        node = s_static_squares[i].head;
                        while (node != NULL) {
                            if (node->type == COLLIDE_TYPE_BIKE) {
                                bike = node->owner;
                                impulse = RR_bikeHitBox(bike, &v0, &v1, height, depth);
                                if (impulse > HARD_HIT) {
                                    bike->hit_hard = 1;
                                    RR_sfxCrash(bike, impulse);
                                    g_rumble[bike->racer->view] = RUMBLE_HIT;
                                }
                            } else if (node->type == COLLIDE_TYPE_RIDER) {
                                rider = node->owner;
                                impulse = RR_bodyHitBox(&rider->body, &v0, &v1, height, depth);
                                if (rider->blow_live && !rider->has_hit &&
                                    RR_bodyHitBox(&rider->attack.weapon, &v0, &v1, height, depth) != 0.0f) {
                                    rider->has_hit = 1;
                                    // ORIGINAL BUG (likely): the sound goes by the impulse on his body, not the
                                    // weapon's (see RR_collideStaticRun).
                                    RR_sfxRiderImpact(rider, impulse);
                                }
                            } else if (node->type == COLLIDE_TYPE_PROP) {
                                prop = node->owner;
                                RR_bodyHitBox(&prop->body, &v0, &v1, height, depth);
                            }
                            node = node->next;
                        }
                    }
                }
            }
        } else {
            // A post, or a pickup.
            for (i = 0; i < s_static_square_count; i++) {
                cell = s_static_squares[i].cell;
                if (g_grid_cells[cell].type == LOAD_STATE_LOADED) {
                    cell_x = cell / g_grid_width;
                    cell_y = cell % g_grid_width;
                    // The corner of the square in the world.
                    square_x = g_cell_size * cell_x - ((g_grid_width * g_cell_size) >> 1);
                    square_y = g_cell_size * cell_y - ((g_grid_width * g_cell_size) >> 1);
                    square_x *= 0.25f;
                    square_y *= 0.25f;
                    square_x += s_static_squares[i].x * SQUARE_SIZE;
                    square_y += s_static_squares[i].y * SQUARE_SIZE;
                    if (!(inst->owner.link->pos.x + OBJECT_REACH < square_x) &&
                        !(inst->owner.link->pos.x - OBJECT_REACH > square_x + SQUARE_SIZE) &&
                        !(inst->owner.link->pos.y + OBJECT_REACH < square_y) &&
                        !(inst->owner.link->pos.y - OBJECT_REACH > square_y + SQUARE_SIZE)) {
                        node = s_static_squares[i].head;
                        while (node != NULL) {
                            if (node->type == COLLIDE_TYPE_BIKE) {
                                if (shape->tag != ROAD_OBJECT_TAG_PICKUP) {
                                    bike = node->owner;
                                    impulse = RR_bikeHitPost(bike, &inst->owner.link->pos, shape->width * 0.005f,
                                        shape->height * 0.01f, 1.0f);
                                    if (impulse > HARD_HIT) {
                                        bike->hit_hard = 1;
                                        RR_sfxCrashScenery(bike, impulse);
                                        g_rumble[bike->racer->view] = RUMBLE_HIT;
                                    }
                                }
                            } else if (node->type == COLLIDE_TYPE_RIDER) {
                                if (shape->tag != ROAD_OBJECT_TAG_PICKUP) {
                                    rider = node->owner;
                                    RR_bodyHitPost(&rider->body, &inst->owner.link->pos, shape->width * 0.005f,
                                        shape->height * 0.01f, 1.0f);
                                    if (rider->blow_live && !rider->has_hit &&
                                        RR_bodyHitPost(&rider->attack.weapon, &inst->owner.link->pos,
                                            shape->width * 0.005f, shape->height * 0.01f, 1.0f) != 0.0f) {
                                        rider->has_hit = 1;
                                    }
                                } else {
                                    rider = node->owner;
                                    if (RR_riderTouchPickup(rider, &inst->owner.link->pos, shape->width * 0.005f,
                                            shape->height * 0.01f, inst->index)) {
                                        taken = 1;
                                    }
                                }
                            } else if (node->type == COLLIDE_TYPE_PROP) {
                                if (shape->tag != ROAD_OBJECT_TAG_PICKUP) {
                                    prop = node->owner;
                                    RR_bodyHitPost(&prop->body, &inst->owner.link->pos, shape->width * 0.005f,
                                        shape->height * 0.01f, 1.02f);
                                }
                            }
                            node = node->next;
                        }
                    }
                }
            }
        }
        // Take it off the list.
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

// Everything in the static grid against what never moves: the scenery and walls of its square, then the placed objects.
// For each used square in a loaded cell the lists of the track data are walked: scenery items are boxes or posts (young
// trees are softer), walls come as sheets, boxes and triangles. List entries are offsets that count back from
// themselves. Their corners are turned into metres, and each is tested against every bike, rider, blow and prop in the
// square. A hit on a bike over HARD_HIT is a crash: hit_hard, a sound for what it hit, and rumble. A blow that touches
// something is used up (has_hit).
// ORIGINAL BUG: for a computer racer this writes g_rumble[-1] (see RUMBLE_HIT).
void RR_collideStaticRun(void) {
    Vec3f v0;
    Vec3f v1;
    Vec3f v2;
    s32 i;
    s32 j;
    s32 square;
    s32 cell;
    SceneryBlock *block;
    SceneryList *list;
    SceneryItem *item;
    DfEnt *ent;
    DfSub *shape;
    GridCellData *data;
    WallList *walls;
    Wall *wall;
    CollideNode *node;
    Bike *bike;
    Rider *rider;
    Prop *prop;
    u16 *scenery_table;
    u16 *wall_table;
    u16 *item_offset;
    u16 *sheet_offset;
    u16 *box_offset;
    u16 *tri_offset;
    f32 height;
    f32 depth;
    f32 impulse;

    for (i = 0; i < s_static_square_count; i++) {
        cell = s_static_squares[i].cell;
        if (g_grid_cells[cell].type != LOAD_STATE_LOADED) {
            continue;
        }
        square = s_static_squares[i].x * SQUARES_PER_CELL + s_static_squares[i].y;
        // The scenery of this square: boxes and posts.
        block = g_scenery_cells[cell].data;
        if (block != NULL) {
            scenery_table = block->lists;
            scenery_table += square;
            if (*scenery_table != 0) {
                list = (SceneryList *)((u8 *)scenery_table + *scenery_table);
                item_offset = list->items;
                for (j = 0; j < list->count; j++, item_offset++) {
                    item = (SceneryItem *)((u8 *)item_offset - *item_offset);
                    ent = g_road_object_defs[item->kind];
                    shape = &ent->sub;
                    // Sizes are in hundredths, so 0.005 is half of one.
                    if (shape->is_box) {
                        v0.x = -shape->width * 0.005f;
                        v0.y = -shape->depth * 0.005f;
                        v0.z = 0.0f;
                        v1.x = shape->width * 0.005f;
                        v1.y = -shape->depth * 0.005f;
                        v1.z = 0.0f;
                        RR_quatRotate(&item->rot, &v0, &v0);
                        RR_quatRotate(&item->rot, &v1, &v1);
                        RR_vec3Add(&v0, &item->pos, &v0);
                        RR_vec3Add(&v1, &item->pos, &v1);
                        height = shape->height * 0.01f;
                        depth = shape->depth * 0.01f;
                        node = s_static_squares[i].head;
                        while (node != NULL) {
                            if (node->type == COLLIDE_TYPE_BIKE) {
                                bike = node->owner;
                                impulse = RR_bikeHitBox(bike, &v0, &v1, height, depth);
                                if (impulse > HARD_HIT) {
                                    bike->hit_hard = 1;
                                    if (item->kind == ROAD_OBJECT_COW || item->kind == ROAD_OBJECT_COW_2) {
                                        RR_sfxCowHit(bike, impulse);
                                    } else if (item->kind == ROAD_OBJECT_HORSE) {
                                        RR_sfxHorseHit(bike, impulse);
                                    }
                                    RR_sfxCrash(bike, impulse);
                                    g_rumble[bike->racer->view] = RUMBLE_HIT;
                                }
                            } else if (node->type == COLLIDE_TYPE_RIDER) {
                                rider = node->owner;
                                impulse = RR_bodyHitBox(&rider->body, &v0, &v1, height, depth);
                                if (rider->blow_live && !rider->has_hit &&
                                    RR_bodyHitBox(&rider->attack.weapon, &v0, &v1, height, depth) != 0.0f) {
                                    rider->has_hit = 1;
                                    // ORIGINAL BUG (likely): impulse is the one on his body, not the weapon's. A blow
                                    // against a box or triangle is only heard if his body hits it hard too. Probably
                                    // meant: the impulse of the weapon's test.
                                    RR_sfxRiderImpact(rider, impulse);
                                }
                            } else if (node->type == COLLIDE_TYPE_PROP) {
                                prop = node->owner;
                                RR_bodyHitBox(&prop->body, &v0, &v1, height, depth);
                            }
                            node = node->next;
                        }
                    } else {
                        f32 radius;
                        f32 hardness;

                        hardness = 1.0f;
                        if (ent->model_group == MODEL_GROUP_TREES && item->height < 2.0f) {
                            hardness = 0.33f;    // a young tree
                        }
                        radius = shape->width * 1.41f * 0.005f;     // round its square
                        node = s_static_squares[i].head;
                        while (node != NULL) {
                            if (node->type == COLLIDE_TYPE_BIKE) {
                                bike = node->owner;
                                impulse = RR_bikeHitPost(bike, &item->pos, radius, item->height, hardness);
                                if (impulse > HARD_HIT) {
                                    bike->hit_hard = 1;
                                    RR_sfxCrashScenery(bike, impulse);
                                    g_rumble[bike->racer->view] = RUMBLE_HIT;
                                }
                            } else if (node->type == COLLIDE_TYPE_RIDER) {
                                rider = node->owner;
                                RR_bodyHitPost(&rider->body, &item->pos, radius, item->height, hardness);
                                if (rider->blow_live && !rider->has_hit &&
                                    RR_bodyHitPost(&rider->attack.weapon, &item->pos, radius, item->height, hardness) !=
                                        0.0f) {
                                    rider->has_hit = 1;
                                }
                            } else if (node->type == COLLIDE_TYPE_PROP) {
                                prop = node->owner;
                                RR_bodyHitPost(&prop->body, &item->pos, radius, item->height, hardness);
                            }
                            node = node->next;
                        }
                    }
                }
            }
        }
        // The walls of this square.
        data = g_grid_cells[cell].data;
        if (data->wall_count != 0 && data->wall_offset != 0) {
            wall_table = (u16 *)((u8 *)data + data->wall_offset) + square;
            if (*wall_table != 0) {
                walls = (WallList *)((u8 *)wall_table + *wall_table);
                sheet_offset = (u16 *)((u8 *)walls + walls->lists[WALL_KIND_SHEET]);
                for (j = 0; j < walls->count[WALL_KIND_SHEET]; sheet_offset++, j++) {
                    wall = (Wall *)((u8 *)sheet_offset - *sheet_offset);
                    node = s_static_squares[i].head;
                    if (wall->kind == WALL_KIND_SHEET) {
                        v0.x = (wall->u.edge.x0 + data->origin_x) * 0.25f;
                        v0.y = (wall->u.edge.y0 + data->origin_y) * 0.25f;
                        v0.z = wall->u.edge.z0 * 0.25f * 0.5f;
                        v1.x = (wall->u.edge.x1 + data->origin_x) * 0.25f;
                        v1.y = (wall->u.edge.y1 + data->origin_y) * 0.25f;
                        v1.z = wall->u.edge.z1 * 0.25f * 0.5f;
                        height = wall->u.edge.h * 0.25f * 0.5f;
                        while (node != NULL) {
                            if (node->type == COLLIDE_TYPE_BIKE) {
                                bike = node->owner;
                                impulse = RR_bikeHitWall(bike, &v0, &v1, height);
                                if (impulse > HARD_HIT) {
                                    bike->hit_hard = 1;
                                    RR_sfxCrashWall(bike, impulse);
                                    g_rumble[bike->racer->view] = RUMBLE_HIT;
                                }
                            } else if (node->type == COLLIDE_TYPE_RIDER) {
                                rider = node->owner;
                                RR_bodyHitWall(&rider->body, &v0, &v1, height);
                                if (rider->blow_live && !rider->has_hit &&
                                    RR_bodyHitWall(&rider->attack.weapon, &v0, &v1, height) != 0.0f) {
                                    rider->has_hit = 1;
                                }
                            } else if (node->type == COLLIDE_TYPE_PROP) {
                                prop = node->owner;
                                RR_bodyHitWall(&prop->body, &v0, &v1, height);
                            }
                            node = node->next;
                        }
                    }
                }
                box_offset = (u16 *)((u8 *)walls + walls->lists[WALL_KIND_BOX]);
                for (j = 0; j < walls->count[WALL_KIND_BOX]; box_offset++, j++) {
                    wall = (Wall *)((u8 *)box_offset - *box_offset);
                    node = s_static_squares[i].head;
                    if (wall->kind == WALL_KIND_BOX) {
                        v0.x = (wall->u.box.x0 + data->origin_x) * 0.25f;
                        v0.y = (wall->u.box.y0 + data->origin_y) * 0.25f;
                        v0.z = wall->u.box.z * 0.25f * 0.5f;
                        v1.x = (wall->u.box.x1 + data->origin_x) * 0.25f;
                        v1.y = (wall->u.box.y1 + data->origin_y) * 0.25f;
                        v1.z = wall->u.box.z * 0.25f * 0.5f;
                        height = wall->u.box.h * 0.25f * 0.5f;
                        depth = wall->thickness;
                        while (node != NULL) {
                            if (node->type == COLLIDE_TYPE_BIKE) {
                                bike = node->owner;
                                impulse = RR_bikeHitWallBox(bike, &v0, &v1, height, depth);
                                if (impulse > HARD_HIT) {
                                    bike->hit_hard = 1;
                                    RR_sfxCrash(bike, impulse);
                                    g_rumble[bike->racer->view] = RUMBLE_HIT;
                                }
                            } else if (node->type == COLLIDE_TYPE_RIDER) {
                                rider = node->owner;
                                impulse = RR_bodyHitBox(&rider->body, &v0, &v1, height, depth);
                                if (rider->blow_live && !rider->has_hit &&
                                    RR_bodyHitBox(&rider->attack.weapon, &v0, &v1, height, depth) != 0.0f) {
                                    rider->has_hit = 1;
                                    // ORIGINAL BUG (likely): the body's impulse again.
                                    RR_sfxRiderImpact(rider, impulse);
                                }
                            } else if (node->type == COLLIDE_TYPE_PROP) {
                                prop = node->owner;
                                RR_bodyHitBox(&prop->body, &v0, &v1, height, depth);
                            }
                            node = node->next;
                        }
                    }
                }
                tri_offset = (u16 *)((u8 *)walls + walls->lists[WALL_KIND_TRIANGLE]);
                for (j = 0; j < walls->count[WALL_KIND_TRIANGLE]; tri_offset++, j++) {
                    wall = (Wall *)((u8 *)tri_offset - *tri_offset);
                    node = s_static_squares[i].head;
                    if (wall->kind == WALL_KIND_TRIANGLE) {
                        v0.x = (wall->u.tri.x0 + data->origin_x) * 0.25f;
                        v0.y = (wall->u.tri.y0 + data->origin_y) * 0.25f;
                        v0.z = wall->u.tri.z0 * 0.25f * 0.5f;
                        v1.x = (wall->u.tri.x1 + data->origin_x) * 0.25f;
                        v1.y = (wall->u.tri.y1 + data->origin_y) * 0.25f;
                        v1.z = wall->u.tri.z1 * 0.25f * 0.5f;
                        v2.x = (wall->u.tri.x2 + data->origin_x) * 0.25f;
                        v2.y = (wall->u.tri.y2 + data->origin_y) * 0.25f;
                        v2.z = wall->u.tri.z2 * 0.25f * 0.5f;
                        while (node != NULL) {
                            if (node->type == COLLIDE_TYPE_BIKE) {
                                bike = node->owner;
                                impulse = RR_bodyHitTri(&bike->body, &v0, &v1, &v2);
                                if (impulse > HARD_HIT) {
                                    bike->hit_hard = 1;
                                    RR_sfxCrash(bike, impulse);
                                    g_rumble[bike->racer->view] = RUMBLE_HIT;
                                }
                            } else if (node->type == COLLIDE_TYPE_RIDER) {
                                rider = node->owner;
                                impulse = RR_bodyHitTri(&rider->body, &v0, &v1, &v2);
                                if (rider->blow_live && !rider->has_hit &&
                                    RR_bodyHitTri(&rider->attack.weapon, &v0, &v1, &v2) != 0.0f) {
                                    rider->has_hit = 1;
                                    // ORIGINAL BUG (likely): the body's impulse again.
                                    RR_sfxRiderImpact(rider, impulse);
                                }
                            } else if (node->type == COLLIDE_TYPE_PROP) {
                                prop = node->owner;
                                RR_bodyHitTri(&prop->body, &v0, &v1, &v2);
                            }
                            node = node->next;
                        }
                    }
                }
            }
        }
    }
    RR_collidePlacedRun();
}

// A bike is on top of nothing until the tests of this frame say so: clears vehicle_under and on_top for all its points.
void RR_bikeClearTops(Bike *bike) {
    s32 i;

    for (i = 0; i < BIKE_POINT_COUNT; i++) {
        bike->vehicle_under[i] = NULL;
        bike->on_top[i] = 0;
    }
}

// Files what can hit scenery and walls, and runs those tests: bikes, riders, and props that are down or in the air.
// Each goes into the static grid by its place after this step. Before that every bike's marks of the last frame are
// cleared, and its hop_step moves on (1, 2, 3, then 0, when it may hop again).
void RR_collideStaticAll(void) {
    Racer *racers = g_racers;
    u32 i;
    Bike *bike;
    Rider *rider;
    Inst *inst;
    Prop *prop;

    for (i = 0; i < g_racer_count; i++) {
        if (racers[i].active) {
            bike = racers[i].bike;
            rider = racers[i].rider;
            RR_bikeClearTops(bike);
            bike->hit_hard = 0;
            if (bike->hop_step == 1) {
                bike->hop_step = 2;
            } else if (bike->hop_step == 2) {
                bike->hop_step = 3;
            } else {
                bike->hop_step = 0;
            }
            RR_collideStaticAdd(&bike->link[1], bike->body.pos_next.x, bike->body.pos_next.y);
            RR_collideStaticAdd(&rider->link[1], rider->body.pos_next.x, rider->body.pos_next.y);
        }
    }
    for (inst = g_prop_insts; inst != NULL; inst = inst->next) {
        prop = inst->owner.prop;
        if (prop->can_be_hit && (prop->state == PROP_STATE_DOWN || prop->state == PROP_STATE_AIR)) {
            RR_collideStaticAdd(&prop->link[1], prop->body.pos_next.x, prop->body.pos_next.y);
        }
    }
    RR_collideStaticRun();
}

// Files everything that can hit each other and runs those tests: bikes, riders, props that can be hit, and driving
// vehicles.
// They go into the moving grid by their place after this step, vehicles by the present one. The riders' nearest racers
// are looked for afresh on the way.
void RR_collideMovingAll(void) {
    Racer *racers = g_racers;
    u32 i;
    Bike *bike;
    Rider *rider;
    Inst *inst;
    Prop *prop;
    Traffic *traffic;

    RR_nearestRacersReset();
    for (i = 0; i < g_racer_count; i++) {
        if (racers[i].active) {
            bike = racers[i].bike;
            rider = racers[i].rider;
            RR_collideMovingAdd(&bike->link[0], bike->body.pos_next.x, bike->body.pos_next.y);
            RR_collideMovingAdd(&rider->link[0], rider->body.pos_next.x, rider->body.pos_next.y);
        }
    }
    for (inst = g_prop_insts; inst != NULL; inst = inst->next) {
        prop = inst->owner.prop;
        if (prop->can_be_hit) {
            RR_collideMovingAdd(&prop->link[0], prop->body.pos_next.x, prop->body.pos_next.y);
        }
    }
    for (inst = g_traffic_insts; inst != NULL; inst = inst->next) {
        traffic = inst->owner.traffic;
        if (traffic->is_driving) {
            RR_collideMovingAdd(&traffic->link[0], traffic->body.pos.x, traffic->body.pos.y);
        }
    }
    RR_collideMovingRun();
}

// All collisions of a step: called before the forces are added up.
// First against what stands still, then against each other. The tests only collect impulses, the bodies move later. At
// the end the pushes a rider got on his bike are passed on to it.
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
