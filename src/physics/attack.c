// Attacks (0x80064470 - 0x80066038): the move a rider makes, the weapon's own body for its collisions, and what a blow
// does. A move is a windup, which may last as long as the button is held, and then the blow, which can hit something
// (Rider.blow_live) for a part of its time. RR_collideBikeRider and the like in collide_game.c find what it hits.
#include "common.h"
#include "ai/fight.h"
#include "audio/sfx.h"
#include "core/state.h"
#include "core/util.h"
#include "core/vec.h"
#include "gfx/video.h"
#include "physics/attack.h"
#include "physics/bike.h"
#include "physics/body.h"
#include "race/race.h"
#include "race/race_frame.h"
#include "world/particle.h"

static s32 s_unused_800A54D0 = 0;   // UNUSED: never read or set
static s32 s_unused_800A54D4 = 0;   // UNUSED: never read or set
s32 g_buttons_next_weapon = RACE_BUTTON_NEXT_WEAPON;
s32 g_buttons_brake = RACE_BUTTONS_BRAKE;
s32 g_buttons_special = RACE_BUTTONS_WHEEL_JAM;
static char *s_unused_800A54E4[2] = {"Sport", "Cruiser"};    // UNUSED: never read. By RIDER_KIND_

// RiderAttack.model, by weapon. Only whether it is -1 (none) matters: the model comes from g_weapon_model_ids.
static s16 s_weapon_model_numbers[WEAPON_COUNT] = {
    -1, // WEAPON_NONE
    -1, // WEAPON_HANDS
    6,  // WEAPON_SPIKED_CLUB
    4,  // WEAPON_LEAD_PIPE
    1,  // WEAPON_BASEBALL_BAT
    2,  // WEAPON_BATON
    5,  // WEAPON_HAMMER
    3,  // WEAPON_POOL_CUE
    0,  // WEAPON_PIPE_WRENCH
    0,  // WEAPON_BANANA
    9,  // WEAPON_CATTLE_PROD
    8,  // WEAPON_TAZER
    8,  // WEAPON_MACE_SPRAY
    7,  // WEAPON_NUNCHAKU
    7,  // WEAPON_CHAIN
};

// RiderAttack.push, by weapon.
static f32 s_weapon_push[WEAPON_COUNT] = {
    0.0f,    // WEAPON_NONE
    0.0f,    // WEAPON_HANDS
    580.0f,  // WEAPON_SPIKED_CLUB
    600.0f,  // WEAPON_LEAD_PIPE
    620.0f,  // WEAPON_BASEBALL_BAT
    660.0f,  // WEAPON_BATON
    740.0f,  // WEAPON_HAMMER
    560.0f,  // WEAPON_POOL_CUE
    700.0f,  // WEAPON_PIPE_WRENCH
    700.0f,  // WEAPON_BANANA
    100.0f,  // WEAPON_CATTLE_PROD
    0.0f,    // WEAPON_TAZER
    0.0f,    // WEAPON_MACE_SPRAY
    1000.0f, // WEAPON_NUNCHAKU
    1000.0f, // WEAPON_CHAIN
};

// RiderAttack.damage, by weapon: health, but seconds for the ones that stun or blind.
static f32 s_weapon_damage[WEAPON_COUNT] = {
    0.0f,   // WEAPON_NONE
    0.0f,   // WEAPON_HANDS
    336.0f, // WEAPON_SPIKED_CLUB
    360.0f, // WEAPON_LEAD_PIPE
    384.0f, // WEAPON_BASEBALL_BAT
    436.0f, // WEAPON_BATON
    548.0f, // WEAPON_HAMMER
    313.0f, // WEAPON_POOL_CUE
    490.0f, // WEAPON_PIPE_WRENCH
    490.0f, // WEAPON_BANANA
    1.5f,   // WEAPON_CATTLE_PROD
    3.0f,   // WEAPON_TAZER
    3.0f,   // WEAPON_MACE_SPRAY
    700.0f, // WEAPON_NUNCHAKU
    700.0f, // WEAPON_CHAIN
};

// By RIDER_KIND_ and ATTACK_MOVE_. Each move has three lines:
//  id, anim, speed, windup_end, next_from, hit_start, hit_end,
//  combo_move, can_hold, {padding}, {reach}, angle_start, angle_end, radius,
//  weapon_anim, jams_wheel, hits_rider, unused, hold_time, stuns, blinds
AttackMove g_attack_moves[2][ATTACK_MOVE_COUNT] = {
    { // RIDER_KIND_SPORT
        {
            ATTACK_MOVE_NONE, 0, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f,
            ATTACK_MOVE_NONE, 0, {0, 0}, {0.0f, 0.0f, 0.0f}, 0.0f, 0.0f, 0.66f,
            -1, 0, 0, 0, 0.0f, 0, 0,
        },
        {
            ATTACK_MOVE_PUNCH_TAP, 6, 2.5f, 0.0f, 0.75f, 0.29f, 0.75f,
            ATTACK_MOVE_NONE, 0, {0, 0}, {0.1f, 0.28f, 0.25f}, -0.261f, -0.261f, 0.4f,
            -1, 0, 1, 0, 0.0f, 0, 0,
        },
        {
            ATTACK_MOVE_BACKHAND_TAP, 12, 2.5f, 0.0f, 0.9f, 0.34f, 0.75f,
            ATTACK_MOVE_NONE, 0, {0, 0}, {-0.1f, 0.16f, 0.15f}, 0.0f, 0.5f, 0.4f,
            -1, 0, 1, 0, 0.0f, 0, 0,
        },
        {
            ATTACK_MOVE_PUNCH, 7, 2.0f, 0.2f, 0.75f, 0.4f, 0.75f,
            ATTACK_MOVE_PUNCH_TAP, 1, {0, 0}, {0.1f, 0.3f, 0.38f}, 0.261f, -1.147f, 0.4f,
            -1, 0, 1, 0, 0.2f, 0, 0,
        },
        {
            ATTACK_MOVE_BACKHAND, 8, 2.5f, 0.18f, 1.0f, 0.42f, 0.8f,
            ATTACK_MOVE_BACKHAND_TAP, 1, {0, 0}, {0.0f, 0.3f, 0.25f}, -0.261f, 1.047f, 0.4f,
            -1, 0, 1, 0, 0.18f, 0, 0,
        },
        {
            ATTACK_MOVE_KICK_TAP, 10, 2.5f, 0.0f, 1.0f, 0.31f, 0.6f,
            ATTACK_MOVE_NONE, 0, {0, 0}, {0.19f, 0.24f, -0.12f}, 0.0f, 0.0f, 0.4f,
            -1, 1, 0, 0, 0.0f, 0, 0,
        },
        {
            ATTACK_MOVE_KICK, 11, 2.0f, 0.15f, 1.0f, 0.5f, 0.8f,
            ATTACK_MOVE_KICK_TAP, 1, {0, 0}, {0.1f, 0.32f, 0.2f}, 0.0f, 0.0f, 0.4f,
            -1, 0, 1, 0, 0.15f, 0, 0,
        },
        {
            ATTACK_MOVE_WEAPON, 15, 2.0f, 0.2f, 0.75f, 0.4f, 0.75f,
            ATTACK_MOVE_PUNCH_TAP, 1, {0, 0}, {0.1f, 0.3f, 0.38f}, 0.261f, -1.22f, 0.4f,
            0, 0, 1, 0, 0.2f, 0, 0,
        },
        {
            ATTACK_MOVE_WEAPON_BACK, 17, 2.5f, 0.18f, 1.0f, 0.42f, 0.76f,
            ATTACK_MOVE_BACKHAND_TAP, 1, {0, 0}, {0.0f, 0.3f, 0.25f}, -0.261f, 1.22f, 0.4f,
            1, 0, 1, 0, 0.18f, 0, 0,
        },
        {
            ATTACK_MOVE_WHEEL_JAM, 18, 2.5f, 0.19f, 1.0f, 0.4f, 0.6f,
            ATTACK_MOVE_NONE, 1, {0, 0}, {0.28f, 0.4f, -0.12f}, 0.0f, 0.0f, 0.4f,
            2, 1, 0, 0, 0.19f, 0, 0,
        },
        {
            ATTACK_MOVE_NUNCHAKU, 21, 1.5f, 0.6f, 0.75f, 0.8f, 0.95f,
            ATTACK_MOVE_NONE, 1, {0, 0}, {0.0f, 0.3f, 0.38f}, 0.261f, -1.047f, 0.6f,
            22, 0, 1, 0, 0.2f, 0, 0,
        },
        {
            ATTACK_MOVE_NUNCHAKU_BACK, 21, 1.5f, 0.6f, 0.75f, 0.8f, 0.95f,
            ATTACK_MOVE_NONE, 1, {0, 0}, {0.0f, 0.3f, 0.38f}, 0.261f, -1.047f, 0.6f,
            22, 0, 1, 0, 0.2f, 0, 0,
        },
        {
            ATTACK_MOVE_CHAIN, 21, 1.5f, 0.6f, 0.75f, 0.8f, 0.95f,
            ATTACK_MOVE_NONE, 1, {0, 0}, {0.0f, 0.3f, 0.38f}, 0.261f, -1.047f, 0.6f,
            22, 0, 1, 0, 0.2f, 0, 0,
        },
        {
            ATTACK_MOVE_CHAIN_BACK, 21, 1.5f, 0.6f, 0.75f, 0.8f, 0.95f,
            ATTACK_MOVE_NONE, 1, {0, 0}, {0.0f, 0.3f, 0.38f}, 0.261f, -1.047f, 0.6f,
            22, 0, 1, 0, 0.2f, 0, 0,
        },
        {
            ATTACK_MOVE_TAUNT_1, 22, 0.75f, 1.0f, 1.0f, 1.0f, 1.0f,
            ATTACK_MOVE_NONE, 0, {0, 0}, {0.28f, 0.24f, -0.12f}, 0.261f, -1.047f, 0.4f,
            8, 0, 0, 0, 0.0f, 0, 0,
        },
        {
            ATTACK_MOVE_TAUNT_2, 23, 0.75f, 1.0f, 1.0f, 1.0f, 1.0f,
            ATTACK_MOVE_NONE, 0, {0, 0}, {0.28f, 0.24f, -0.12f}, 0.261f, -1.047f, 0.4f,
            9, 0, 0, 0, 0.0f, 0, 0,
        },
        {
            ATTACK_MOVE_TAUNT_3, 24, 0.75f, 1.0f, 1.0f, 1.0f, 1.0f,
            ATTACK_MOVE_NONE, 0, {0, 0}, {0.28f, 0.24f, -0.12f}, 0.261f, -1.047f, 0.4f,
            10, 0, 0, 0, 0.0f, 0, 0,
        },
        {
            ATTACK_MOVE_TAUNT_4, 25, 0.75f, 1.0f, 1.0f, 1.0f, 1.0f,
            ATTACK_MOVE_NONE, 0, {0, 0}, {0.28f, 0.24f, -0.12f}, 0.261f, -1.047f, 0.4f,
            11, 0, 0, 0, 0.0f, 0, 0,
        },
        {
            ATTACK_MOVE_CATTLE_PROD, 19, 2.0f, 0.15f, 0.6f, 0.4f, 0.6f,
            ATTACK_MOVE_PUNCH_TAP, 1, {0, 0}, {0.0f, 0.3f, 0.38f}, -0.67f, -0.67f, 0.4f,
            18, 0, 1, 0, 0.15f, 1, 0,
        },
        {
            ATTACK_MOVE_CATTLE_PROD_BACK, 20, 2.0f, 0.15f, 0.6f, 0.4f, 0.6f,
            ATTACK_MOVE_PUNCH_TAP, 1, {0, 0}, {0.0f, 0.3f, 0.38f}, 0.261f, 0.261f, 0.4f,
            19, 0, 1, 0, 0.15f, 1, 0,
        },
        {
            ATTACK_MOVE_TAZER, 19, 2.0f, 0.15f, 0.6f, 0.4f, 0.6f,
            ATTACK_MOVE_PUNCH_TAP, 1, {0, 0}, {0.0f, 0.3f, 0.38f}, -0.67f, -0.67f, 0.4f,
            18, 0, 1, 0, 0.15f, 1, 0,
        },
        {
            ATTACK_MOVE_TAZER_BACK, 20, 2.0f, 0.15f, 0.6f, 0.4f, 0.6f,
            ATTACK_MOVE_PUNCH_TAP, 1, {0, 0}, {0.0f, 0.3f, 0.38f}, 0.261f, 0.261f, 0.4f,
            19, 0, 1, 0, 0.15f, 1, 0,
        },
        {
            ATTACK_MOVE_MACE_SPRAY, 19, 2.0f, 0.15f, 0.6f, 0.4f, 0.6f,
            ATTACK_MOVE_PUNCH_TAP, 1, {0, 0}, {0.0f, 0.38f, 0.4f}, -0.62f, -0.52f, 0.4f,
            18, 0, 1, 0, 0.15f, 0, 1,
        },
        {
            ATTACK_MOVE_MACE_SPRAY_BACK, 20, 2.0f, 0.15f, 0.6f, 0.4f, 0.6f,
            ATTACK_MOVE_PUNCH_TAP, 1, {0, 0}, {0.0f, 0.38f, 0.4f}, 0.261f, 0.261f, 0.4f,
            19, 0, 1, 0, 0.15f, 0, 1,
        },
    },
    { // RIDER_KIND_CRUISER
        {
            ATTACK_MOVE_NONE, 0, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f,
            ATTACK_MOVE_NONE, 0, {0, 0}, {0.0f, 0.0f, 0.0f}, 0.0f, 0.0f, 0.4f,
            -1, 0, 0, 0, 0.0f, 0, 0,
        },
        {
            ATTACK_MOVE_PUNCH_TAP, 47, 2.5f, 0.0f, 0.75f, 0.29f, 0.75f,
            ATTACK_MOVE_NONE, 0, {0, 0}, {0.1f, 0.28f, 0.25f}, 0.0f, 0.0f, 0.4f,
            -1, 0, 1, 0, 0.0f, 0, 0,
        },
        {
            ATTACK_MOVE_BACKHAND_TAP, 52, 2.5f, 0.0f, 0.9f, 0.4f, 0.9f,
            ATTACK_MOVE_NONE, 0, {0, 0}, {-0.1f, 0.16f, 0.15f}, -0.261f, 1.047f, 0.4f,
            -1, 0, 1, 0, 0.0f, 0, 0,
        },
        {
            ATTACK_MOVE_PUNCH, 48, 2.5f, 0.2f, 0.75f, 0.4f, 0.75f,
            ATTACK_MOVE_PUNCH_TAP, 1, {0, 0}, {0.0f, 0.3f, 0.38f}, 0.261f, -1.147f, 0.4f,
            -1, 0, 1, 0, 0.2f, 0, 0,
        },
        {
            ATTACK_MOVE_BACKHAND, 49, 2.5f, 0.18f, 1.0f, 0.58f, 0.8f,
            ATTACK_MOVE_BACKHAND_TAP, 1, {0, 0}, {0.1f, 0.3f, 0.25f}, -0.261f, 1.047f, 0.4f,
            -1, 0, 1, 0, 0.18f, 0, 0,
        },
        {
            ATTACK_MOVE_KICK_TAP, 50, 2.5f, 0.0f, 1.0f, 0.31f, 0.6f,
            ATTACK_MOVE_NONE, 0, {0, 0}, {0.19f, 0.24f, -0.12f}, 0.0f, 0.0f, 0.4f,
            -1, 1, 0, 0, 0.0f, 0, 0,
        },
        {
            ATTACK_MOVE_KICK, 51, 2.0f, 0.18f, 1.0f, 0.51f, 0.8f,
            ATTACK_MOVE_KICK_TAP, 1, {0, 0}, {0.1f, 0.32f, 0.2f}, 0.0f, 0.0f, 0.4f,
            -1, 0, 1, 0, 0.18f, 0, 0,
        },
        {
            ATTACK_MOVE_WEAPON, 54, 2.0f, 0.24f, 0.75f, 0.4f, 0.75f,
            ATTACK_MOVE_PUNCH_TAP, 1, {0, 0}, {0.1f, 0.3f, 0.38f}, 0.261f, -1.22f, 0.4f,
            4, 0, 1, 0, 0.24f, 0, 0,
        },
        {
            ATTACK_MOVE_WEAPON_BACK, 56, 2.5f, 0.2f, 1.0f, 0.42f, 0.76f,
            ATTACK_MOVE_BACKHAND_TAP, 1, {0, 0}, {0.0f, 0.3f, 0.25f}, -0.261f, 1.047f, 0.4f,
            5, 0, 1, 0, 0.2f, 0, 0,
        },
        {
            ATTACK_MOVE_WHEEL_JAM, 57, 2.5f, 0.19f, 1.0f, 0.4f, 0.6f,
            ATTACK_MOVE_NONE, 1, {0, 0}, {0.28f, 0.4f, -0.12f}, 0.0f, 0.0f, 0.4f,
            6, 1, 0, 0, 0.19f, 0, 0,
        },
        {
            ATTACK_MOVE_NUNCHAKU, 58, 1.5f, 0.58f, 0.75f, 0.8f, 0.95f,
            ATTACK_MOVE_NONE, 1, {0, 0}, {0.0f, 0.3f, 0.38f}, 0.261f, -1.047f, 0.6f,
            16, 0, 1, 0, 0.2f, 0, 0,
        },
        {
            ATTACK_MOVE_NUNCHAKU_BACK, 58, 1.5f, 0.58f, 0.75f, 0.8f, 0.95f,
            ATTACK_MOVE_NONE, 1, {0, 0}, {0.0f, 0.3f, 0.38f}, 0.261f, -1.047f, 0.6f,
            16, 0, 1, 0, 0.2f, 0, 0,
        },
        {
            ATTACK_MOVE_CHAIN, 58, 1.5f, 0.58f, 0.75f, 0.8f, 0.95f,
            ATTACK_MOVE_NONE, 1, {0, 0}, {0.0f, 0.3f, 0.38f}, 0.261f, -1.047f, 0.6f,
            16, 0, 1, 0, 0.15f, 0, 0,
        },
        {
            ATTACK_MOVE_CHAIN_BACK, 58, 1.5f, 0.58f, 0.75f, 0.8f, 0.95f,
            ATTACK_MOVE_NONE, 1, {0, 0}, {0.0f, 0.3f, 0.38f}, 0.261f, -1.047f, 0.6f,
            16, 0, 1, 0, 0.15f, 0, 0,
        },
        {
            ATTACK_MOVE_TAUNT_1, 59, 0.75f, 1.0f, 1.0f, 1.0f, 1.0f,
            ATTACK_MOVE_NONE, 0, {0, 0}, {0.28f, 0.24f, -0.12f}, 0.261f, -1.047f, 0.4f,
            12, 0, 0, 0, 0.0f, 0, 0,
        },
        {
            ATTACK_MOVE_TAUNT_2, 60, 0.75f, 1.0f, 1.0f, 1.0f, 1.0f,
            ATTACK_MOVE_NONE, 0, {0, 0}, {0.28f, 0.24f, -0.12f}, 0.261f, -1.047f, 0.4f,
            13, 0, 0, 0, 0.0f, 0, 0,
        },
        {
            ATTACK_MOVE_TAUNT_3, 61, 0.75f, 1.0f, 1.0f, 1.0f, 1.0f,
            ATTACK_MOVE_NONE, 0, {0, 0}, {0.28f, 0.24f, -0.12f}, 0.261f, -1.047f, 0.4f,
            15, 0, 0, 0, 0.0f, 0, 0,
        },
        {
            ATTACK_MOVE_TAUNT_4, 62, 0.75f, 1.0f, 1.0f, 1.0f, 1.0f,
            ATTACK_MOVE_NONE, 0, {0, 0}, {0.28f, 0.24f, -0.12f}, 0.261f, -1.047f, 0.4f,
            14, 0, 0, 0, 0.0f, 0, 0,
        },
        {
            ATTACK_MOVE_CATTLE_PROD, 63, 2.0f, 0.15f, 0.6f, 0.4f, 0.6f,
            ATTACK_MOVE_PUNCH_TAP, 1, {0, 0}, {0.0f, 0.3f, 0.38f}, -0.261f, -0.261f, 0.4f,
            20, 0, 1, 0, 0.15f, 1, 0,
        },
        {
            ATTACK_MOVE_CATTLE_PROD_BACK, 64, 2.0f, 0.15f, 0.6f, 0.4f, 0.6f,
            ATTACK_MOVE_PUNCH_TAP, 1, {0, 0}, {0.0f, 0.3f, 0.38f}, 0.261f, 0.261f, 0.4f,
            21, 0, 1, 0, 0.15f, 1, 0,
        },
        {
            ATTACK_MOVE_TAZER, 63, 2.0f, 0.15f, 0.6f, 0.4f, 0.6f,
            ATTACK_MOVE_PUNCH_TAP, 1, {0, 0}, {0.0f, 0.3f, 0.38f}, -0.261f, -0.261f, 0.4f,
            20, 0, 1, 0, 0.15f, 1, 0,
        },
        {
            ATTACK_MOVE_TAZER_BACK, 64, 2.0f, 0.15f, 0.6f, 0.4f, 0.6f,
            ATTACK_MOVE_PUNCH_TAP, 1, {0, 0}, {0.0f, 0.3f, 0.38f}, 0.261f, 0.261f, 0.4f,
            21, 0, 1, 0, 0.15f, 1, 0,
        },
        {
            ATTACK_MOVE_MACE_SPRAY, 63, 2.0f, 0.15f, 0.6f, 0.4f, 0.6f,
            ATTACK_MOVE_PUNCH_TAP, 1, {0, 0}, {0.0f, 0.38f, 0.38f}, -0.42f, -0.52f, 0.4f,
            20, 0, 1, 0, 0.15f, 0, 1,
        },
        {
            ATTACK_MOVE_MACE_SPRAY_BACK, 64, 2.0f, 0.15f, 0.6f, 0.4f, 0.6f,
            ATTACK_MOVE_PUNCH_TAP, 1, {0, 0}, {0.0f, 0.38f, 0.38f}, 0.261f, 0.261f, 0.4f,
            21, 0, 1, 0, 0.15f, 0, 1,
        },
    },
};

// The model in the hand, by weapon (-1: none).
s32 g_weapon_model_ids[WEAPON_COUNT] = {
    -1, // none
    -1, // hands
    6,  // spiked club
    4,  // lead pipe
    1,  // baseball bat
    2,  // baton
    5,  // hammer
    3,  // pool cue
    0,  // pipe wrench
    12, // banana
    9,  // cattle prod
    8,  // tazer
    10, // mace spray
    11, // nunchaku
    7,  // chain
};

void RR_weaponBodySetup(Rider *rider, s32 weapon, s32 move);

// Sets how hard the current move hits: damage (health, or seconds for the weapons that stun or blind) and push. Blows
// with hands and feet have fixed values by move, the longer ones harder; from ATTACK_MOVE_WEAPON on they come from the
// tables by weapon. Taunts get values too, but never hit.
void RR_attackSetDamage(Rider *rider) {
    RiderAttack *attack = &rider->attack;

    if (attack->move < ATTACK_MOVE_WEAPON) {
        if (attack->move == ATTACK_MOVE_PUNCH_TAP) {
            attack->damage = 160.0f;
            attack->push = 400.0f;
        } else if (attack->move == ATTACK_MOVE_BACKHAND_TAP) {
            attack->damage = 180.0f;
            attack->push = 425.0f;
        } else if (attack->move == ATTACK_MOVE_PUNCH) {
            attack->damage = 240.0f;
            attack->push = 490.0f;
        } else if (attack->move == ATTACK_MOVE_BACKHAND) {
            attack->damage = 260.0f;
            attack->push = 510.0f;
        } else if (attack->move == ATTACK_MOVE_KICK_TAP) {
            attack->damage = 250.0f;
            attack->push = 2000.0f;
        } else if (attack->move == ATTACK_MOVE_KICK) {
            attack->damage = 250.0f;
            attack->push = 1500.0f;
        }
    } else {
        attack->damage = s_weapon_damage[rider->weapon];
        attack->push = s_weapon_push[rider->weapon];
    }
}

// The attack move a weapon starts with (punch button): all swung ones share ATTACK_MOVE_WEAPON, the others have their
// own, and hands punch. The move after it goes to the other side (backhand button).
s32 RR_attackFirstMove(s32 weapon) {
    switch (weapon) {
    case WEAPON_SPIKED_CLUB:
    case WEAPON_LEAD_PIPE:
    case WEAPON_BASEBALL_BAT:
    case WEAPON_BATON:
    case WEAPON_HAMMER:
    case WEAPON_POOL_CUE:
    case WEAPON_PIPE_WRENCH:
    case WEAPON_BANANA:
        return ATTACK_MOVE_WEAPON;
    case WEAPON_CHAIN:
        return ATTACK_MOVE_CHAIN;
    case WEAPON_NUNCHAKU:
        return ATTACK_MOVE_NUNCHAKU;
    case WEAPON_CATTLE_PROD:
        return ATTACK_MOVE_CATTLE_PROD;
    case WEAPON_MACE_SPRAY:
        return ATTACK_MOVE_MACE_SPRAY;
    case WEAPON_TAZER:
        return ATTACK_MOVE_TAZER;
    case WEAPON_NONE:
    case WEAPON_HANDS:
    default:
        return ATTACK_MOVE_PUNCH;
    }
}

// The controls of a rider on the bike: starts, holds and ends attack moves, and picks the weapon. held and changed
// (pressed or let go since the last frame) are RACE_BUTTON_ bits, steer_x is the stick's x.
// attack_time runs from 0 to 1 through a move. First comes the windup. A button let go within combo_window (0.2
// seconds) turns the move into its short one with bare hands; one that is held keeps him at the end of the windup (from
// hold_time to windup_end, so a chain keeps swinging). Letting go starts the blow (blow_released), which can hit
// between hit_start and hit_end (blow_live).
// When no move runs, or the last is past next_from, an attack button starts a new one: the move and weapon by the
// button, the side by where the nearest racer is, or the next nearest if he is the better target. Otherwise the weapon
// button selects the next weapon he has. See ORIGINAL BUG below.
void RR_riderAttackControls(Racer *racer, u16 held, u16 changed, f32 steer_x) {
    Rider *rider = racer->rider;
    Bike *bike = racer->bike;
    AttackMove *move = rider->move;
    Racer *nearest;
    Racer *next_nearest;
    Rider *target;
    Vec3f offset;

    // The move is over.
    if (rider->attack_time == 1.0f) {
        rider->attacking = 0;
        rider->can_attack = 1;
        rider->blow_live = 0;
        rider->attack_time = 0.0f;
        rider->attack_anim_time = 0.0f;
        RR_effectHide(rider->weapon_effect);
        rider->weapon_effect = NULL;
    }
    // Go on with the current move.
    if (rider->attacking) {
        rider->racer->info->pose = FINISH_POSE_NONE;
        rider->attack_timer += g_frame_dt;
        if (rider->has_hit) {
            rider->blow_released = 1;
        } else {
            rider->attack_anim_time = rider->attack_time;
        }
        if (!rider->move->can_hold) {
            rider->blow_released = 1;
        }
        // The blow runs to its end; after a hit it is shown at half speed.
        if (rider->blow_released) {
            rider->attack_time += move->speed * g_frame_dt;
            rider->show_weapon = 1;
            if (rider->has_hit) {
                rider->attack_anim_time += move->speed * 0.5f * g_frame_dt;
            }
        } else {
            if (rider->attack.move >= ATTACK_MOVE_NUNCHAKU && rider->attack.move <= ATTACK_MOVE_CHAIN_BACK) {
                rider->show_weapon = 1;
            }
            // The windup. Let go at once and the move turns into its short one (a TAP).
            if (rider->attack_timer <= rider->combo_window && (~held & changed & rider->attack_button)) {
                s32 combo_move = move->combo_move;

                if (combo_move) {
                    rider->weapon = WEAPON_HANDS;
                    rider->attack.move = combo_move;
                    move = rider->move = &g_attack_moves[rider->kind][combo_move];
                    rider->attack.model = s_weapon_model_numbers[WEAPON_HANDS];
                    RR_weaponBodySetup(rider, WEAPON_HANDS, combo_move);
                    RR_attackSetDamage(rider);
                    rider->weapon_placed = 0;
                }
                if (!move->can_hold) {
                    rider->blow_released = 1;
                }
                if (rider->attack_button & RACE_BUTTON_TAUNT) {
                    rider->show_weapon = 1;
                }
            } else if (move->can_hold && rider->attack_time >= move->windup_end) {
                // Wound up: wait while the button is held.
                if (rider->attack_button & held) {
                    rider->show_weapon = 1;
                    rider->hold_from = move->windup_end;
                    rider->attack_time = move->hold_time;
                } else {
                    rider->hold_from = 0.0f;
                    rider->show_weapon = 1;
                    rider->blow_released = 1;
                    rider->attack_time = move->windup_end;
                    if (rider->weapon_effect == NULL) {
                        if (rider->attack.move >= ATTACK_MOVE_MACE_SPRAY &&
                            rider->attack.move <= ATTACK_MOVE_MACE_SPRAY_BACK) {
                            rider->weapon_effect = RR_spraycanEffectNew();
                        }
                        if (rider->attack.move >= ATTACK_MOVE_CATTLE_PROD &&
                            rider->attack.move <= ATTACK_MOVE_TAZER_BACK) {
                            rider->weapon_effect = RR_tazerEffectNew();
                        }
                    }
                    RR_sfxAttackSwing(rider);
                }
            } else if (rider->hold_from != 0.0f) {
                if (rider->attack_button & held) {
                    rider->show_weapon = 1;
                    rider->attack_time += g_frame_dt;
                } else {
                    rider->hold_from = 0.0f;
                    rider->show_weapon = 1;
                    rider->blow_released = 1;
                    RR_sfxAttackSwing(rider);
                }
            } else {
                rider->attack_time += g_frame_dt;
                if (rider->attack_button & RACE_BUTTON_TAUNT) {
                    rider->show_weapon = 1;
                }
            }
        }
        // When the next move may start, and when this one can hit.
        if (rider->attack_time > move->next_from && rider->blow_done) {
            rider->can_attack = 1;
        }
        if (rider->blow_live) {
            if (rider->attack_time > move->hit_end) {
                rider->blow_done = 1;
                rider->blow_live = 0;
            }
        } else if (rider->attack_time > move->hit_start && rider->weapon_placed && !rider->blow_done) {
            rider->blow_live = 1;
            rider->attack_time = move->hit_start;
        }
    }
    // Start a new one: which move and weapon the buttons ask for.
    if (rider->can_attack && (held & (g_buttons_special | RACE_BUTTONS_ATTACK))) {
        rider->attacking = 1;
        rider->has_hit = 0;
        rider->blow_live = 0;
        rider->blow_done = 0;
        rider->blow_released = 0;
        rider->can_attack = 0;
        rider->hold_from = 0.0f;
        rider->show_weapon = 0;
        RR_effectHide(rider->weapon_effect);
        rider->weapon_effect = NULL;
        rider->combo_window = 0.2f;
        if ((held & g_buttons_special) == g_buttons_special) {
            rider->weapon = rider->weapon_selected;
            rider->attack_button = g_buttons_special;
            switch ((u32)rider->weapon) {   // the special move needs a swung weapon
            case WEAPON_SPIKED_CLUB:
            case WEAPON_LEAD_PIPE:
            case WEAPON_BASEBALL_BAT:
            case WEAPON_BATON:
            case WEAPON_HAMMER:
            case WEAPON_POOL_CUE:
            case WEAPON_PIPE_WRENCH:
            case WEAPON_BANANA:
                rider->attack.move = ATTACK_MOVE_WHEEL_JAM;
                break;
            default:
                rider->weapon = WEAPON_HANDS;
                rider->attack.move = ATTACK_MOVE_KICK;
                rider->attack_button = g_buttons_special;
                break;
            }
        } else if (held & RACE_BUTTON_TAUNT) {
            rider->weapon = rider->weapon_selected;
            if (rider->weapon >= WEAPON_SWUNG_FIRST && rider->weapon <= WEAPON_SWUNG_LAST && racer->gang != GANG_COPS) {
                rider->attack_button = RACE_BUTTON_TAUNT;
                rider->attack.move = (g_frame_count & 3) + ATTACK_MOVE_TAUNT_1;
            } else {
                if (racer->gang == GANG_COPS && (changed & RACE_BUTTON_TAUNT)) {
                    RR_sfxPlayerCopShout(rider);
                }
                // Nothing to wave: no move at all.
                rider->can_attack = 1;
                rider->blow_done = 0;
                rider->attacking = 0;
                rider->has_hit = 0;
                rider->blow_live = 0;
                rider->blow_released = 0;
                rider->hold_from = 0.0f;
                rider->show_weapon = 0;
                rider->attack.model = -1;
                rider->attack_time = 0.0f;
                rider->attack_anim_time = 0.0f;
                rider->attack.move = ATTACK_MOVE_NONE;
                rider->attack_button = 0;
                RR_effectHide(rider->weapon_effect);
                rider->weapon_effect = NULL;
                return;
            }
        } else if (held & RACE_BUTTON_PUNCH) {
            rider->weapon = rider->weapon_selected;
            rider->attack.move = RR_attackFirstMove(rider->weapon);
            rider->attack_button = RACE_BUTTON_PUNCH;
        } else if (held & RACE_BUTTON_BACKHAND) {
            rider->weapon = rider->weapon_selected;
            rider->attack.move = RR_attackFirstMove(rider->weapon) + 1;
            rider->attack_button = RACE_BUTTON_BACKHAND;
        } else if (held & RACE_BUTTON_KICK) {
            rider->weapon = WEAPON_HANDS;
            rider->attack.move = ATTACK_MOVE_KICK;
            rider->attack_button = RACE_BUTTON_KICK;
        }
        rider->move = &g_attack_moves[rider->kind][rider->attack.move];
        rider->attack_time = rider->move->speed * g_frame_dt;
        rider->attack_timer = g_frame_dt;
        // At whom? The nearest racer. But the next one, if close, when only he is a player, or only he is of another
        // gang.
        nearest = rider->nearest;
        if (nearest != NULL) {
            next_nearest = rider->next_nearest;
            if (g_player_count >= 2 && !racer->is_cpu && next_nearest != NULL && rider->next_nearest_dist < 5.0f &&
                nearest->is_cpu && !next_nearest->is_cpu) {
                target = next_nearest->rider;
                RR_grudgeAttack(racer, next_nearest);
            } else if (next_nearest != NULL && rider->next_nearest_dist < 3.0f && racer->gang == nearest->gang &&
                racer->gang != next_nearest->gang) {
                target = next_nearest->rider;
                RR_grudgeAttack(racer, next_nearest);
            } else {
                target = nearest->rider;
                RR_grudgeAttack(racer, nearest);
            }
            // To which side: on the road by who is further right, else by where the target is.
            if (fabsf(rider->racer->status->offset) < 10.0f &&
                racer->path->normal.y * bike->forward_axis.x - racer->path->normal.x * bike->forward_axis.y > 0.867f) {
                if (rider->racer->status->offset <= target->racer->status->offset) {
                    rider->attack_side = -1.0f;
                } else {
                    rider->attack_side = 1.0f;
                }
            } else {
                RR_vec3Sub(&target->body.pos_next, &rider->body.pos_next, &offset);
                if (RR_vec3Dot(&offset, &bike->side_axis) < 0.0f) {
                    rider->attack_side = -1.0f;
                } else {
                    rider->attack_side = 1.0f;
                }
            }
        } else if (steer_x < 0.0f) {
            // Nobody near: the side he steers to.
            rider->attack_side = 1.0f;
        } else {
            rider->attack_side = -1.0f;
        }
        RR_effectHide(rider->weapon_effect);
        rider->weapon_effect = NULL;
        rider->weapon_placed = 0;
        rider->blow_speed = 30.0f;
        RR_weaponBodySetup(rider, rider->weapon, rider->attack.move);
        RR_attackSetDamage(rider);
        rider->attack.model = s_weapon_model_numbers[rider->weapon];
    } else if (held & changed & g_buttons_next_weapon) {
        // The next weapon he has any of.
        rider->weapon_selected++;
        // ORIGINAL BUG: after the last weapon (the chain) this first looks at weapon_count[WEAPON_COUNT], as the end is
        // only tested after another step. No effect as long as that spare entry is 0, and nothing sets it. Meant: test
        // for the end first.
        while (rider->bike->weapon_count[rider->weapon_selected] == 0) {
            rider->weapon_selected++;
            if (rider->weapon_selected >= (u32)WEAPON_COUNT) {
                rider->weapon_selected = WEAPON_HANDS;
                break;
            }
        }
        RR_sfxWeaponSelect(rider->weapon_selected);
    }
    if (rider->attack_time > 1.0f) {
        rider->attack_time = 1.0f;
    }
}

// Puts an effect's first particle at pos, without speed, for the mace's cloud. t is how far the blow is, 0 - 1, and
// becomes its age. Does nothing without an effect or particle.
void RR_effectPlaceParticle(Emitter *effect, Vec3f *pos, f32 t) {
    if (effect != NULL) {
        Particle *particle = effect->particles;

        if (particle != NULL) {
            RR_vec3Copy(pos, &particle->pos);
            RR_vec3Zero(&particle->vel);
            particle->age = t;
            particle->life = 1.0f;
        }
    }
}

// Runs an effect's first three particles from pos along dir (0.4 far), three times over while t goes from 0 to 1, for
// the sparks of the tazer and cattle prod. Each is a third of the way behind the one before; the second and third are
// also shaken about in place and age.
void RR_effectSpray(Emitter *effect, Vec3f *pos, Vec3f *dir, f32 t) {
    Particle *particle;
    Vec3f offset;
    f32 age;

    if (effect != NULL) {
        particle = effect->particles;
        if (particle != NULL) {
            age = t * 3.0f;
            while (age > 1.0f) {
                age -= 1.0f;
            }
            RR_vec3Scale(dir, &offset, age * 0.4f);
            RR_vec3Add(pos, &offset, &particle->pos);
            RR_vec3Zero(&particle->vel);
            particle->age = age;
            particle->life = 1.0f;
            particle = particle->next;
            if (particle != NULL) {
                age = t * 3.0f + 0.33f;
                while (age > 1.0f) {
                    age -= 1.0f;
                }
                RR_vec3Scale(dir, &offset, age * 0.4f);
                RR_vec3Add(pos, &offset, &particle->pos);
                RR_vec3Zero(&particle->vel);
                offset.x = 0.1f - RR_randF(0.2f);
                offset.y = 0.1f - RR_randF(0.2f);
                offset.z = 0.1f - RR_randF(0.2f);
                RR_vec3Add(&particle->pos, &offset, &particle->pos);
                particle->life = 1.0f;
                particle->age = RR_clampF(age - 0.125f + RR_randF(0.25f), 0.0f, 1.0f);
                particle = particle->next;
                if (particle != NULL) {
                    age = t * 3.0f + 0.66f;
                    while (age > 1.0f) {
                        age -= 1.0f;
                    }
                    RR_vec3Scale(dir, &offset, age * 0.4f);
                    RR_vec3Add(pos, &offset, &particle->pos);
                    RR_vec3Zero(&particle->vel);
                    offset.x = 0.05f - RR_randF(0.1f);
                    offset.y = 0.05f - RR_randF(0.1f);
                    offset.z = 0.05f - RR_randF(0.1f);
                    RR_vec3Add(&particle->pos, &offset, &particle->pos);
                    particle->life = 1.0f;
                    particle->age = RR_clampF(age - 0.1f + RR_randF(0.2f), 0.0f, 1.0f);
                }
            }
        }
    }
}

// Hides an effect's particles, when its blow is over: all become PARTICLE_HIDDEN, which is not drawn. NULL (no effect)
// is all right.
void RR_effectHide(Emitter *effect) {
    Particle *particle;

    if (effect != NULL) {
        for (particle = effect->particles; particle != NULL; particle = particle->next) {
            particle->kind = PARTICLE_HIDDEN;
        }
    }
}

// Moves the weapon's body (or fist, or foot) along with the current attack move, so that it can hit things. Called for
// the part of a move around the blow.
// t is how far the blow is between hit_start and hit_end. The place is the move's reach in the rider's axes, to the
// side he attacks, plus a piece along the blow's direction (blow_dir), which turns from angle_start to angle_end. That
// is done for now, with the direction of the last step, and for after this step. The body's speed is blow_speed along
// the blow plus the rider's, and its axes turn with the blow. The effect of a mace, tazer or cattle prod is placed at
// its tip. In the first call of a move (weapon_placed is 0) it starts from the rider's middle.
void RR_weaponBodyUpdate(Rider *rider) {
    Body *body = &rider->attack.weapon;
    s32 straight = 0;
    f32 reach = 0.3f;
    f32 tip = 0.0f;
    f32 t;
    f32 angle;
    Vec3f blow_pos;
    Vec3f offset;
    Vec3f axis_z;
    Vec3f axis_y;
    Vec3f axis_z_next;
    Vec3f axis_y_next;

    if (rider->move->hit_end != rider->move->hit_start) {
        if (rider->weapon_placed) {
            RR_vec3Copy(&rider->attack.weapon.pos, &rider->attack.prev_pos);
        }
        RR_vec3Copy(&rider->move->reach, &blow_pos);
        blow_pos.y *= rider->attack_side;
        // t: how far the blow is, 0 - 1.
        t = rider->attack_time - rider->move->hit_start;
        t = RR_clampF(t / (rider->move->hit_end - rider->move->hit_start), 0.0f, 1.0f);
        // tip: where the effect starts, beyond the weapon's middle.
        if (rider->attack.move >= ATTACK_MOVE_MACE_SPRAY && rider->attack.move <= ATTACK_MOVE_MACE_SPRAY_BACK) {
            tip = t * 0.6f + 0.15f;
            reach += 0.18f;
        } else if (rider->attack.move >= ATTACK_MOVE_CATTLE_PROD &&
            rider->attack.move <= ATTACK_MOVE_CATTLE_PROD_BACK) {
            tip = t * 0.2f + 0.55f;
            reach += 0.15f;
        } else if (rider->attack.move >= ATTACK_MOVE_TAZER && rider->attack.move <= ATTACK_MOVE_TAZER_BACK) {
            tip = t * 0.15f + 0.35f;
            reach += 0.15f;
        }
        if (rider->kind == RIDER_KIND_CRUISER && rider->attack.move == ATTACK_MOVE_WEAPON_BACK) {
            reach += t * 0.1f + 0.15f;
            straight = 1;
        }
        // Where it is now, and its effect.
        if (rider->weapon_placed) {
            RR_vec3Transform(&blow_pos, &rider->body.axis_x, &rider->body.axis_y, &rider->body.axis_z, &body->pos);
            RR_vec3Scale(&rider->blow_dir, &offset, reach);
            RR_vec3Add(&offset, &body->pos, &body->pos);
            RR_vec3Add(&rider->body.pos, &body->pos, &body->pos);
            if (rider->attack.move >= ATTACK_MOVE_MACE_SPRAY && rider->attack.move <= ATTACK_MOVE_MACE_SPRAY_BACK) {
                RR_vec3Scale(&rider->blow_dir, &offset, tip);
                RR_vec3Add(&offset, &body->pos, &offset);
                RR_effectPlaceParticle(rider->weapon_effect, &offset, t);
            } else if ((rider->attack.move >= ATTACK_MOVE_TAZER && rider->attack.move <= ATTACK_MOVE_TAZER_BACK) ||
                rider->attack.move == ATTACK_MOVE_CATTLE_PROD || rider->attack.move == ATTACK_MOVE_CATTLE_PROD_BACK) {
                RR_vec3Scale(&rider->blow_dir, &offset, tip);
                RR_vec3Add(&offset, &body->pos, &offset);
                RR_effectSpray(rider->weapon_effect, &offset, &rider->blow_dir, t);
            }
        } else {
            RR_vec3Copy(&rider->body.pos, &body->pos);
            RR_vec3Copy(&body->pos, &rider->attack.prev_pos);
        }
        // The direction of the blow, and where the weapon will be after this step. The up axis is half way between the
        // rider's own and the world's.
        offset.x = 0.0f;
        offset.y = 1.0f;
        offset.z = 0.0f;
        offset.y *= rider->attack_side;
        angle = rider->move->angle_start + t * (rider->move->angle_end - rider->move->angle_start);
        angle *= rider->attack_side;
        RR_vec3RotateZ(&offset, &offset, angle);
        RR_vec3Copy(&rider->body.axis_z_next, &axis_z_next);
        axis_z_next.z += 1.0f;
        RR_vec3Normalize(&axis_z_next);
        RR_vec3Cross(&axis_z_next, &rider->body.axis_x_next, &axis_y_next);
        RR_vec3Transform(&offset, &rider->body.axis_x_next, &axis_y_next, &axis_z_next, &rider->blow_dir);
        RR_vec3Transform(&blow_pos, &rider->body.axis_x_next, &axis_y_next, &axis_z_next, &body->pos_next);
        RR_vec3Scale(&rider->blow_dir, &offset, reach);
        RR_vec3Add(&offset, &body->pos_next, &body->pos_next);
        RR_vec3Add(&rider->body.pos_next, &body->pos_next, &body->pos_next);
        if (!rider->weapon_placed) {
            rider->weapon_placed = 1;
        }
        RR_vec3Scale(&rider->blow_dir, &body->vel_next, rider->blow_speed);
        RR_vec3Add(&body->vel_next, &rider->body.vel_next, &body->vel_next);
        RR_vec3Copy(&rider->body.ang_vel_next, &body->ang_vel_next);
        // Its axes, now and after the step.
        RR_vec3Copy(&rider->body.axis_z, &axis_z);
        axis_z.z += 1.0f;
        RR_vec3Normalize(&axis_z);
        RR_vec3Cross(&axis_z, &rider->body.axis_x, &axis_y);
        RR_vec3Copy(&rider->body.axis_x, &body->axis_x);
        RR_vec3Scale(&axis_z, &body->axis_z, rider->attack_side);
        RR_vec3Scale(&axis_y, &body->axis_y, rider->attack_side);
        if (!straight) {
            RR_vec3RotateAxis(&body->axis_y, &body->axis_y, &body->axis_z, rider->attack_side * angle);
            RR_vec3RotateAxis(&body->axis_x, &body->axis_x, &body->axis_z, rider->attack_side * angle);
        }
        RR_vec3Copy(&rider->body.axis_x_next, &body->axis_x_next);
        RR_vec3Scale(&axis_y_next, &body->axis_y_next, rider->attack_side);
        RR_vec3Scale(&axis_z_next, &body->axis_z_next, rider->attack_side);
        if (!straight) {
            RR_vec3RotateAxis(&body->axis_y_next, &body->axis_y_next, &body->axis_z_next, rider->attack_side * angle);
            RR_vec3RotateAxis(&body->axis_x_next, &body->axis_x_next, &body->axis_z_next, rider->attack_side * angle);
        }
        RR_bodyStepDelta(body);
        RR_vec3Zero(&body->impulse);
    }
}

// Sets up the weapon's body at the start of a move: mass, inertia and two or three spheres along it, the one at the
// hand with the move's radius.
// Hands are light and short, a pool cue or banana light and long, a bat, baton, chain or nunchaku long, a tazer short,
// the rest in between. It starts where the rider is, and with his axes and speed.
void RR_weaponBodySetup(Rider *rider, s32 weapon, s32 move) {
    Body *body = &rider->attack.weapon;

    // Spheres along the weapon, from the forearm or the hand to the end; inertia goes with the mass (0.7 times it).
    switch (weapon) {
    case WEAPON_HANDS:
        // The lightest, and only two spheres: the forearm and the hand.
        body->params.mass = 20.0f;
        body->params.radius = g_attack_moves[rider->kind][move].radius;
        body->params.max_radius = g_attack_moves[rider->kind][move].radius + 0.7f;
        body->params.inertia.x = 14.0f;
        body->params.inertia.y = 14.0f;
        body->params.inertia.z = 14.0f;
        body->params.inv_inertia.x = 1.0f / 14.0f;
        body->params.inv_inertia.y = 1.0f / 14.0f;
        body->params.inv_inertia.z = 1.0f / 14.0f;
        body->params.spheres.count = 2;
        body->params.spheres.p[0].x = 0.0f;
        body->params.spheres.p[0].y = -0.4f;
        body->params.spheres.p[0].z = 0.0f;
        body->params.spheres.r[0] = 0.3f;
        body->params.spheres.p[1].x = 0.0f;
        body->params.spheres.p[1].y = 0.0f;
        body->params.spheres.p[1].z = 0.0f;
        body->params.spheres.r[1] = g_attack_moves[rider->kind][move].radius;
        break;
    case WEAPON_SPIKED_CLUB:
    case WEAPON_LEAD_PIPE:
    case WEAPON_HAMMER:
    case WEAPON_PIPE_WRENCH:
    case WEAPON_CATTLE_PROD:
    case WEAPON_MACE_SPRAY:
    default:
        // The usual weapon: forearm, hand, and the end 0.5 above the hand.
        body->params.mass = 60.0f;
        body->params.radius = g_attack_moves[rider->kind][move].radius;
        body->params.max_radius = g_attack_moves[rider->kind][move].radius + 0.75f;
        body->params.inertia.x = 42.0f;
        body->params.inertia.y = 42.0f;
        body->params.inertia.z = 42.0f;
        body->params.inv_inertia.x = 1.0f / 42.0f;
        body->params.inv_inertia.y = 1.0f / 42.0f;
        body->params.inv_inertia.z = 1.0f / 42.0f;
        body->params.spheres.count = 3;
        body->params.spheres.p[0].x = 0.0f;
        body->params.spheres.p[0].y = -0.4f;
        body->params.spheres.p[0].z = 0.0f;
        body->params.spheres.r[0] = 0.3f;
        body->params.spheres.p[1].x = 0.0f;
        body->params.spheres.p[1].y = 0.0f;
        body->params.spheres.p[1].z = 0.0f;
        body->params.spheres.r[1] = g_attack_moves[rider->kind][move].radius;
        body->params.spheres.p[2].x = 0.0f;
        body->params.spheres.p[2].y = 0.5f;
        body->params.spheres.p[2].z = 0.0f;
        body->params.spheres.r[2] = 0.25f;
        break;
    case WEAPON_BASEBALL_BAT:
    case WEAPON_BATON:
    case WEAPON_NUNCHAKU:
    case WEAPON_CHAIN:
        // Longer: the end is 0.6 above the hand, and thicker.
        body->params.mass = 60.0f;
        body->params.radius = g_attack_moves[rider->kind][move].radius;
        body->params.max_radius = g_attack_moves[rider->kind][move].radius + 0.9f;
        body->params.inertia.x = 42.0f;
        body->params.inertia.y = 42.0f;
        body->params.inertia.z = 42.0f;
        body->params.inv_inertia.x = 1.0f / 42.0f;
        body->params.inv_inertia.y = 1.0f / 42.0f;
        body->params.inv_inertia.z = 1.0f / 42.0f;
        body->params.spheres.count = 3;
        body->params.spheres.p[0].x = 0.0f;
        body->params.spheres.p[0].y = -0.4f;
        body->params.spheres.p[0].z = 0.0f;
        body->params.spheres.r[0] = 0.3f;
        body->params.spheres.p[1].x = 0.0f;
        body->params.spheres.p[1].y = 0.0f;
        body->params.spheres.p[1].z = 0.0f;
        body->params.spheres.r[1] = g_attack_moves[rider->kind][move].radius;
        body->params.spheres.p[2].x = 0.0f;
        body->params.spheres.p[2].y = 0.6f;
        body->params.spheres.p[2].z = 0.0f;
        body->params.spheres.r[2] = 0.3f;
        break;
    case WEAPON_TAZER:
        // Short: the end is only 0.3 above the hand.
        body->params.mass = 60.0f;
        body->params.radius = g_attack_moves[rider->kind][move].radius;
        body->params.max_radius = g_attack_moves[rider->kind][move].radius + 0.5f;
        body->params.inertia.x = 42.0f;
        body->params.inertia.y = 42.0f;
        body->params.inertia.z = 42.0f;
        body->params.inv_inertia.x = 1.0f / 42.0f;
        body->params.inv_inertia.y = 1.0f / 42.0f;
        body->params.inv_inertia.z = 1.0f / 42.0f;
        body->params.spheres.count = 3;
        body->params.spheres.p[0].x = 0.0f;
        body->params.spheres.p[0].y = -0.4f;
        body->params.spheres.p[0].z = 0.0f;
        body->params.spheres.r[0] = 0.3f;
        body->params.spheres.p[1].x = 0.0f;
        body->params.spheres.p[1].y = 0.0f;
        body->params.spheres.p[1].z = 0.0f;
        body->params.spheres.r[1] = g_attack_moves[rider->kind][move].radius;
        body->params.spheres.p[2].x = 0.0f;
        body->params.spheres.p[2].y = 0.3f;
        body->params.spheres.p[2].z = 0.0f;
        body->params.spheres.r[2] = 0.2f;
        break;
    case WEAPON_POOL_CUE:
    case WEAPON_BANANA:
        // Light and long: no forearm, but two spheres above the hand, up to 0.925.
        body->params.mass = 40.0f;
        body->params.radius = g_attack_moves[rider->kind][move].radius;
        body->params.max_radius = g_attack_moves[rider->kind][move].radius + 1.1f;
        body->params.inertia.x = 28.0f;
        body->params.inertia.y = 28.0f;
        body->params.inertia.z = 28.0f;
        body->params.inv_inertia.x = 1.0f / 28.0f;
        body->params.inv_inertia.y = 1.0f / 28.0f;
        body->params.inv_inertia.z = 1.0f / 28.0f;
        body->params.spheres.count = 3;
        body->params.spheres.p[0].x = 0.0f;
        body->params.spheres.p[0].y = 0.0f;
        body->params.spheres.p[0].z = 0.0f;
        body->params.spheres.r[0] = g_attack_moves[rider->kind][move].radius;
        body->params.spheres.p[1].x = 0.0f;
        body->params.spheres.p[1].y = 0.5f;
        body->params.spheres.p[1].z = 0.0f;
        body->params.spheres.r[1] = 0.25f;
        body->params.spheres.p[2].x = 0.0f;
        body->params.spheres.p[2].y = 0.925f;
        body->params.spheres.p[2].z = 0.0f;
        body->params.spheres.r[2] = 0.175f;
        break;
    }
    // It starts where the rider is, and moves with them.
    body->params.friction_kind = FRICTION_KIND_MACHINE;
    body->params.drag_scale = 0.0f;
    RR_vec3Copy(&rider->body.pos, &rider->attack.prev_pos);
    RR_vec3Copy(&rider->body.pos, &body->pos);
    RR_vec3Copy(&rider->body.pos_next, &body->pos_next);
    RR_vec3Copy(&rider->body.vel_next, &body->vel_next);
    RR_vec3Copy(&rider->body.ang_vel_next, &body->ang_vel_next);
    RR_vec3Copy(&rider->body.axis_x, &body->axis_x);
    RR_vec3Copy(&rider->body.axis_y, &body->axis_y);
    RR_vec3Copy(&rider->body.axis_z, &body->axis_z);
    RR_vec3Copy(&rider->body.axis_x_next, &body->axis_x_next);
    RR_vec3Copy(&rider->body.axis_y_next, &body->axis_y_next);
    RR_vec3Copy(&rider->body.axis_z_next, &body->axis_z_next);
    body->flags = 0;
}

// The push a blow gives the body it hits, on top of the impulse of the touch. Returns its size.
// The strength is the move's push, but at most 20 times the target's mass, and 3 or 6 times that with a damage
// power-up. The direction is the blow's; punches and swings also push forward, backhands back. The impulse and the turn
// it causes at the place of the hit are joined with the target's (RR_vec3AddMaxLength). See ORIGINAL BUG below.
// UNUSED: weapon_body (never read).
f32 RR_attackPushBody(Rider *rider, Body *weapon_body, Body *target, Hit *hit) {
    Vec3f push;
    Vec3f target_pos;
    Vec3f arm;
    Vec3f ang_impulse;
    Vec3f forward;
    f32 strength;

    RR_vec3Lerp(&target->pos, &target->pos_next, &target_pos, hit->t);
    strength = target->params.mass * 20.0f < rider->attack.push ? target->params.mass * 20.0f : rider->attack.push;
    // ORIGINAL BUG (likely): the damage cheats (g_damage_x2_all, g_damage_x4_all) only count here if he has a power-up
    // as well, so they make a blow hurt more but not push more. Probably meant: without this test, as everywhere else.
    if (rider->power_up != POWER_UP_NONE) {
        if (rider->power_up == POWER_UP_DOUBLE_DAMAGE || g_damage_x2_all) {
            strength *= 3.0f;
        } else if (rider->power_up == POWER_UP_QUAD_DAMAGE || g_damage_x4_all) {
            strength *= 6.0f;
        }
    }
    switch (rider->attack.move) {
    case ATTACK_MOVE_PUNCH:
    case ATTACK_MOVE_WEAPON:
    case ATTACK_MOVE_NUNCHAKU:
    case ATTACK_MOVE_NUNCHAKU_BACK:
    case ATTACK_MOVE_CHAIN:
    case ATTACK_MOVE_CHAIN_BACK:
        RR_vec3Scale(&rider->body.axis_x, &forward, 1.7f);
        break;
    case ATTACK_MOVE_BACKHAND:
    case ATTACK_MOVE_WEAPON_BACK:
        RR_vec3Scale(&rider->body.axis_x, &forward, -1.7f);
        break;
    default:
        RR_vec3Zero(&forward);
        break;
    }
    RR_vec3Add(&rider->blow_dir, &forward, &push);
    RR_vec3Normalize(&push);
    RR_vec3Scale(&push, &push, strength);
    RR_vec3AddMaxLength(&target->impulse, &push, &target->impulse);
    RR_vec3Sub(&hit->pos, &target_pos, &arm);
    RR_vec3Cross(&arm, &push, &ang_impulse);
    RR_vec3AddMaxLength(&ang_impulse, &target->ang_impulse, &target->ang_impulse);
    return strength;
}
