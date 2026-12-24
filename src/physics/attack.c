// Attacks: the move a rider makes, the weapon's own body for its collisions, and what a blow does.
// (0x80064470 - 0x80066038)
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

static s32 s_unused_800A54D0 = 0;
static s32 s_unused_800A54D4 = 0;
s32 g_buttons_next_weapon = RACE_BUTTON_NEXT_WEAPON; // buttons that pick the next weapon
s32 g_buttons_brake = RACE_BUTTONS_BRAKE;
s32 g_buttons_special = RACE_BUTTONS_WHEEL_JAM; // buttons held together for a special move
static char *s_unused_800A54E4[2] = {"Sport", "Cruiser"};    // ! unnamed
static s16 s_weapon_model_numbers[15] = {-1, -1, 6, 4, 1, 2, 5, 3, 0, 0, 9, 8, 8, 7, 7}; // the weapon's model, by weapon (-1: none)
static f32 s_weapon_push[15] = {
    0.0f, 0.0f, 580.0f, 600.0f, 620.0f, 660.0f, 740.0f, 560.0f, 700.0f, 700.0f, 100.0f, 0.0f, 0.0f,
    1000.0f, 1000.0f,
}; // by weapon
static f32 s_weapon_damage[15] = {
    0.0f, 0.0f, 336.0f, 360.0f, 384.0f, 436.0f, 548.0f, 313.0f, 490.0f, 490.0f, 1.5f, 3.0f, 3.0f,
    700.0f, 700.0f,
}; // damage, by weapon
AttackMove g_attack_moves[2][24] = {
    {
        {
            0, 0, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0, 0, {0, 0}, {0.0f, 0.0f, 0.0f}, 0.0f, 0.0f,
            0.66f, -1, 0, 0, 0, 0.0f, 0, 0,
        },
        {
            1, 6, 2.5f, 0.0f, 0.75f, 0.29f, 0.75f, 0, 0, {0, 0}, {0.1f, 0.28f, 0.25f}, -0.261f,
            -0.261f, 0.4f, -1, 0, 1, 0, 0.0f, 0, 0,
        },
        {
            2, 12, 2.5f, 0.0f, 0.9f, 0.34f, 0.75f, 0, 0, {0, 0}, {-0.1f, 0.16f, 0.15f}, 0.0f, 0.5f,
            0.4f, -1, 0, 1, 0, 0.0f, 0, 0,
        },
        {
            3, 7, 2.0f, 0.2f, 0.75f, 0.4f, 0.75f, 1, 1, {0, 0}, {0.1f, 0.3f, 0.38f}, 0.261f,
            -1.147f, 0.4f, -1, 0, 1, 0, 0.2f, 0, 0,
        },
        {
            4, 8, 2.5f, 0.18f, 1.0f, 0.42f, 0.8f, 2, 1, {0, 0}, {0.0f, 0.3f, 0.25f}, -0.261f,
            1.047f, 0.4f, -1, 0, 1, 0, 0.18f, 0, 0,
        },
        {
            5, 10, 2.5f, 0.0f, 1.0f, 0.31f, 0.6f, 0, 0, {0, 0}, {0.19f, 0.24f, -0.12f}, 0.0f, 0.0f,
            0.4f, -1, 1, 0, 0, 0.0f, 0, 0,
        },
        {
            6, 11, 2.0f, 0.15f, 1.0f, 0.5f, 0.8f, 5, 1, {0, 0}, {0.1f, 0.32f, 0.2f}, 0.0f, 0.0f,
            0.4f, -1, 0, 1, 0, 0.15f, 0, 0,
        },
        {
            7, 15, 2.0f, 0.2f, 0.75f, 0.4f, 0.75f, 1, 1, {0, 0}, {0.1f, 0.3f, 0.38f}, 0.261f,
            -1.22f, 0.4f, 0, 0, 1, 0, 0.2f, 0, 0,
        },
        {
            8, 17, 2.5f, 0.18f, 1.0f, 0.42f, 0.76f, 2, 1, {0, 0}, {0.0f, 0.3f, 0.25f}, -0.261f,
            1.22f, 0.4f, 1, 0, 1, 0, 0.18f, 0, 0,
        },
        {
            9, 18, 2.5f, 0.19f, 1.0f, 0.4f, 0.6f, 0, 1, {0, 0}, {0.28f, 0.4f, -0.12f}, 0.0f, 0.0f,
            0.4f, 2, 1, 0, 0, 0.19f, 0, 0,
        },
        {
            10, 21, 1.5f, 0.6f, 0.75f, 0.8f, 0.95f, 0, 1, {0, 0}, {0.0f, 0.3f, 0.38f}, 0.261f,
            -1.047f, 0.6f, 22, 0, 1, 0, 0.2f, 0, 0,
        },
        {
            11, 21, 1.5f, 0.6f, 0.75f, 0.8f, 0.95f, 0, 1, {0, 0}, {0.0f, 0.3f, 0.38f}, 0.261f,
            -1.047f, 0.6f, 22, 0, 1, 0, 0.2f, 0, 0,
        },
        {
            12, 21, 1.5f, 0.6f, 0.75f, 0.8f, 0.95f, 0, 1, {0, 0}, {0.0f, 0.3f, 0.38f}, 0.261f,
            -1.047f, 0.6f, 22, 0, 1, 0, 0.2f, 0, 0,
        },
        {
            13, 21, 1.5f, 0.6f, 0.75f, 0.8f, 0.95f, 0, 1, {0, 0}, {0.0f, 0.3f, 0.38f}, 0.261f,
            -1.047f, 0.6f, 22, 0, 1, 0, 0.2f, 0, 0,
        },
        {
            14, 22, 0.75f, 1.0f, 1.0f, 1.0f, 1.0f, 0, 0, {0, 0}, {0.28f, 0.24f, -0.12f}, 0.261f,
            -1.047f, 0.4f, 8, 0, 0, 0, 0.0f, 0, 0,
        },
        {
            15, 23, 0.75f, 1.0f, 1.0f, 1.0f, 1.0f, 0, 0, {0, 0}, {0.28f, 0.24f, -0.12f}, 0.261f,
            -1.047f, 0.4f, 9, 0, 0, 0, 0.0f, 0, 0,
        },
        {
            16, 24, 0.75f, 1.0f, 1.0f, 1.0f, 1.0f, 0, 0, {0, 0}, {0.28f, 0.24f, -0.12f}, 0.261f,
            -1.047f, 0.4f, 10, 0, 0, 0, 0.0f, 0, 0,
        },
        {
            17, 25, 0.75f, 1.0f, 1.0f, 1.0f, 1.0f, 0, 0, {0, 0}, {0.28f, 0.24f, -0.12f}, 0.261f,
            -1.047f, 0.4f, 11, 0, 0, 0, 0.0f, 0, 0,
        },
        {
            18, 19, 2.0f, 0.15f, 0.6f, 0.4f, 0.6f, 1, 1, {0, 0}, {0.0f, 0.3f, 0.38f}, -0.67f,
            -0.67f, 0.4f, 18, 0, 1, 0, 0.15f, 1, 0,
        },
        {
            19, 20, 2.0f, 0.15f, 0.6f, 0.4f, 0.6f, 1, 1, {0, 0}, {0.0f, 0.3f, 0.38f}, 0.261f,
            0.261f, 0.4f, 19, 0, 1, 0, 0.15f, 1, 0,
        },
        {
            20, 19, 2.0f, 0.15f, 0.6f, 0.4f, 0.6f, 1, 1, {0, 0}, {0.0f, 0.3f, 0.38f}, -0.67f,
            -0.67f, 0.4f, 18, 0, 1, 0, 0.15f, 1, 0,
        },
        {
            21, 20, 2.0f, 0.15f, 0.6f, 0.4f, 0.6f, 1, 1, {0, 0}, {0.0f, 0.3f, 0.38f}, 0.261f,
            0.261f, 0.4f, 19, 0, 1, 0, 0.15f, 1, 0,
        },
        {
            22, 19, 2.0f, 0.15f, 0.6f, 0.4f, 0.6f, 1, 1, {0, 0}, {0.0f, 0.38f, 0.4f}, -0.62f,
            -0.52f, 0.4f, 18, 0, 1, 0, 0.15f, 0, 1,
        },
        {
            23, 20, 2.0f, 0.15f, 0.6f, 0.4f, 0.6f, 1, 1, {0, 0}, {0.0f, 0.38f, 0.4f}, 0.261f,
            0.261f, 0.4f, 19, 0, 1, 0, 0.15f, 0, 1,
        },
    },
    {
        {
            0, 0, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0, 0, {0, 0}, {0.0f, 0.0f, 0.0f}, 0.0f, 0.0f, 0.4f,
            -1, 0, 0, 0, 0.0f, 0, 0,
        },
        {
            1, 47, 2.5f, 0.0f, 0.75f, 0.29f, 0.75f, 0, 0, {0, 0}, {0.1f, 0.28f, 0.25f}, 0.0f, 0.0f,
            0.4f, -1, 0, 1, 0, 0.0f, 0, 0,
        },
        {
            2, 52, 2.5f, 0.0f, 0.9f, 0.4f, 0.9f, 0, 0, {0, 0}, {-0.1f, 0.16f, 0.15f}, -0.261f,
            1.047f, 0.4f, -1, 0, 1, 0, 0.0f, 0, 0,
        },
        {
            3, 48, 2.5f, 0.2f, 0.75f, 0.4f, 0.75f, 1, 1, {0, 0}, {0.0f, 0.3f, 0.38f}, 0.261f,
            -1.147f, 0.4f, -1, 0, 1, 0, 0.2f, 0, 0,
        },
        {
            4, 49, 2.5f, 0.18f, 1.0f, 0.58f, 0.8f, 2, 1, {0, 0}, {0.1f, 0.3f, 0.25f}, -0.261f,
            1.047f, 0.4f, -1, 0, 1, 0, 0.18f, 0, 0,
        },
        {
            5, 50, 2.5f, 0.0f, 1.0f, 0.31f, 0.6f, 0, 0, {0, 0}, {0.19f, 0.24f, -0.12f}, 0.0f, 0.0f,
            0.4f, -1, 1, 0, 0, 0.0f, 0, 0,
        },
        {
            6, 51, 2.0f, 0.18f, 1.0f, 0.51f, 0.8f, 5, 1, {0, 0}, {0.1f, 0.32f, 0.2f}, 0.0f, 0.0f,
            0.4f, -1, 0, 1, 0, 0.18f, 0, 0,
        },
        {
            7, 54, 2.0f, 0.24f, 0.75f, 0.4f, 0.75f, 1, 1, {0, 0}, {0.1f, 0.3f, 0.38f}, 0.261f,
            -1.22f, 0.4f, 4, 0, 1, 0, 0.24f, 0, 0,
        },
        {
            8, 56, 2.5f, 0.2f, 1.0f, 0.42f, 0.76f, 2, 1, {0, 0}, {0.0f, 0.3f, 0.25f}, -0.261f,
            1.047f, 0.4f, 5, 0, 1, 0, 0.2f, 0, 0,
        },
        {
            9, 57, 2.5f, 0.19f, 1.0f, 0.4f, 0.6f, 0, 1, {0, 0}, {0.28f, 0.4f, -0.12f}, 0.0f, 0.0f,
            0.4f, 6, 1, 0, 0, 0.19f, 0, 0,
        },
        {
            10, 58, 1.5f, 0.58f, 0.75f, 0.8f, 0.95f, 0, 1, {0, 0}, {0.0f, 0.3f, 0.38f}, 0.261f,
            -1.047f, 0.6f, 16, 0, 1, 0, 0.2f, 0, 0,
        },
        {
            11, 58, 1.5f, 0.58f, 0.75f, 0.8f, 0.95f, 0, 1, {0, 0}, {0.0f, 0.3f, 0.38f}, 0.261f,
            -1.047f, 0.6f, 16, 0, 1, 0, 0.2f, 0, 0,
        },
        {
            12, 58, 1.5f, 0.58f, 0.75f, 0.8f, 0.95f, 0, 1, {0, 0}, {0.0f, 0.3f, 0.38f}, 0.261f,
            -1.047f, 0.6f, 16, 0, 1, 0, 0.15f, 0, 0,
        },
        {
            13, 58, 1.5f, 0.58f, 0.75f, 0.8f, 0.95f, 0, 1, {0, 0}, {0.0f, 0.3f, 0.38f}, 0.261f,
            -1.047f, 0.6f, 16, 0, 1, 0, 0.15f, 0, 0,
        },
        {
            14, 59, 0.75f, 1.0f, 1.0f, 1.0f, 1.0f, 0, 0, {0, 0}, {0.28f, 0.24f, -0.12f}, 0.261f,
            -1.047f, 0.4f, 12, 0, 0, 0, 0.0f, 0, 0,
        },
        {
            15, 60, 0.75f, 1.0f, 1.0f, 1.0f, 1.0f, 0, 0, {0, 0}, {0.28f, 0.24f, -0.12f}, 0.261f,
            -1.047f, 0.4f, 13, 0, 0, 0, 0.0f, 0, 0,
        },
        {
            16, 61, 0.75f, 1.0f, 1.0f, 1.0f, 1.0f, 0, 0, {0, 0}, {0.28f, 0.24f, -0.12f}, 0.261f,
            -1.047f, 0.4f, 15, 0, 0, 0, 0.0f, 0, 0,
        },
        {
            17, 62, 0.75f, 1.0f, 1.0f, 1.0f, 1.0f, 0, 0, {0, 0}, {0.28f, 0.24f, -0.12f}, 0.261f,
            -1.047f, 0.4f, 14, 0, 0, 0, 0.0f, 0, 0,
        },
        {
            18, 63, 2.0f, 0.15f, 0.6f, 0.4f, 0.6f, 1, 1, {0, 0}, {0.0f, 0.3f, 0.38f}, -0.261f,
            -0.261f, 0.4f, 20, 0, 1, 0, 0.15f, 1, 0,
        },
        {
            19, 64, 2.0f, 0.15f, 0.6f, 0.4f, 0.6f, 1, 1, {0, 0}, {0.0f, 0.3f, 0.38f}, 0.261f,
            0.261f, 0.4f, 21, 0, 1, 0, 0.15f, 1, 0,
        },
        {
            20, 63, 2.0f, 0.15f, 0.6f, 0.4f, 0.6f, 1, 1, {0, 0}, {0.0f, 0.3f, 0.38f}, -0.261f,
            -0.261f, 0.4f, 20, 0, 1, 0, 0.15f, 1, 0,
        },
        {
            21, 64, 2.0f, 0.15f, 0.6f, 0.4f, 0.6f, 1, 1, {0, 0}, {0.0f, 0.3f, 0.38f}, 0.261f,
            0.261f, 0.4f, 21, 0, 1, 0, 0.15f, 1, 0,
        },
        {
            22, 63, 2.0f, 0.15f, 0.6f, 0.4f, 0.6f, 1, 1, {0, 0}, {0.0f, 0.38f, 0.38f}, -0.42f,
            -0.52f, 0.4f, 20, 0, 1, 0, 0.15f, 0, 1,
        },
        {
            23, 64, 2.0f, 0.15f, 0.6f, 0.4f, 0.6f, 1, 1, {0, 0}, {0.0f, 0.38f, 0.38f}, 0.261f,
            0.261f, 0.4f, 21, 0, 1, 0, 0.15f, 0, 1,
        },
    },
};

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

void RR_weaponBodySetup(Rider *r, s32 weapon, s32 move);

// How hard the current move hits.
void RR_attackSetDamage(Rider *r) {
    RiderAttack *a = &r->attack;

    if (a->move < ATTACK_MOVE_WEAPON) {
        if (a->move == ATTACK_MOVE_PUNCH_TAP) {
            a->damage = 160.0f;
            a->push = 400.0f;
        } else if (a->move == ATTACK_MOVE_BACKHAND_TAP) {
            a->damage = 180.0f;
            a->push = 425.0f;
        } else if (a->move == ATTACK_MOVE_PUNCH) {
            a->damage = 240.0f;
            a->push = 490.0f;
        } else if (a->move == ATTACK_MOVE_BACKHAND) {
            a->damage = 260.0f;
            a->push = 510.0f;
        } else if (a->move == ATTACK_MOVE_KICK_TAP) {
            a->damage = 250.0f;
            a->push = 2000.0f;
        } else if (a->move == ATTACK_MOVE_KICK) {
            a->damage = 250.0f;
            a->push = 1500.0f;
        }
    } else {
        a->damage = s_weapon_damage[r->weapon];
        a->push = s_weapon_push[r->weapon];
    }
}

// The attack move a weapon starts with.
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

// The controls of a rider on the bike: starts, holds and ends attack moves, and picks the weapon.
void RR_riderAttackControls(Racer *p, u16 held, u16 pressed, f32 x) {
    Rider *r = p->rider;
    Bike *bk = p->bike;
    AttackMove *m = r->move;
    Racer *near;
    Racer *second;
    Rider *o;
    Vec3f v;

    if (r->attack_time == 1.0f) {
        r->attacking = 0;
        r->can_attack = 1;
        r->blow_live = 0;
        r->attack_time = 0.0f;
        r->attack_anim_time = 0.0f;
        RR_effectHide(r->weapon_effect);
        r->weapon_effect = NULL;
    }
    if (r->attacking) {
        r->racer->info->pose = -1;
        r->attack_timer += g_frame_dt;
        if (r->has_hit) {
            r->blow_released = 1;
        } else {
            r->attack_anim_time = r->attack_time;
        }
        if (!r->move->can_hold) {
            r->blow_released = 1;
        }
        if (r->blow_released) {
            r->attack_time += m->speed * g_frame_dt;
            r->show_weapon = 1;
            if (r->has_hit) {
                r->attack_anim_time += m->speed * 0.5f * g_frame_dt;
            }
        } else {
            if (r->attack.move >= ATTACK_MOVE_NUNCHAKU && r->attack.move <= ATTACK_MOVE_CHAIN_BACK) {
                r->show_weapon = 1;
            }
            if (r->attack_timer <= r->combo_window && (~held & pressed & r->attack_button)) {
                s32 n = m->combo_move;

                if (n) {
                    r->weapon = WEAPON_HANDS;
                    r->attack.move = n;
                    m = r->move = &g_attack_moves[r->kind][n];
                    r->attack.model = s_weapon_model_numbers[WEAPON_HANDS];
                    RR_weaponBodySetup(r, WEAPON_HANDS, n);
                    RR_attackSetDamage(r);
                    r->weapon_placed = 0;
                }
                if (!m->can_hold) {
                    r->blow_released = 1;
                }
                if (r->attack_button & RACE_BUTTON_TAUNT) {
                    r->show_weapon = 1;
                }
            } else if (m->can_hold && r->attack_time >= m->windup_end) {
                if (r->attack_button & held) {
                    r->show_weapon = 1;
                    r->hold_from = m->windup_end;
                    r->attack_time = m->hold_time;
                } else {
                    r->hold_from = 0.0f;
                    r->show_weapon = 1;
                    r->blow_released = 1;
                    r->attack_time = m->windup_end;
                    if (r->weapon_effect == NULL) {
                        if (r->attack.move >= ATTACK_MOVE_MACE_SPRAY && r->attack.move <= ATTACK_MOVE_MACE_SPRAY_BACK) {
                            r->weapon_effect = RR_spraycanEffectNew();
                        }
                        if (r->attack.move >= ATTACK_MOVE_CATTLE_PROD && r->attack.move <= ATTACK_MOVE_TAZER_BACK) {
                            r->weapon_effect = RR_tazerEffectNew();
                        }
                    }
                    RR_sfxAttackSwing(r);
                }
            } else if (r->hold_from != 0.0f) {
                if (r->attack_button & held) {
                    r->show_weapon = 1;
                    r->attack_time += g_frame_dt;
                } else {
                    r->hold_from = 0.0f;
                    r->show_weapon = 1;
                    r->blow_released = 1;
                    RR_sfxAttackSwing(r);
                }
            } else {
                r->attack_time += g_frame_dt;
                if (r->attack_button & RACE_BUTTON_TAUNT) {
                    r->show_weapon = 1;
                }
            }
        }
        if (r->attack_time > m->next_from && r->blow_done) {
            r->can_attack = 1;
        }
        if (r->blow_live) {
            if (r->attack_time > m->hit_end) {
                r->blow_done = 1;
                r->blow_live = 0;
            }
        } else if (r->attack_time > m->hit_start && r->weapon_placed && !r->blow_done) {
            r->blow_live = 1;
            r->attack_time = m->hit_start;
        }
    }
    if (r->can_attack && (held & (g_buttons_special | RACE_BUTTONS_ATTACK))) {
        r->attacking = 1;
        r->has_hit = 0;
        r->blow_live = 0;
        r->blow_done = 0;
        r->blow_released = 0;
        r->can_attack = 0;
        r->hold_from = 0.0f;
        r->show_weapon = 0;
        RR_effectHide(r->weapon_effect);
        r->weapon_effect = NULL;
        r->combo_window = 0.2f;
        if ((held & g_buttons_special) == g_buttons_special) {
            r->weapon = r->weapon_selected;
            r->attack_button = g_buttons_special;
            switch ((u32)r->weapon) {   // the special move needs a swung weapon
            case WEAPON_SPIKED_CLUB:
            case WEAPON_LEAD_PIPE:
            case WEAPON_BASEBALL_BAT:
            case WEAPON_BATON:
            case WEAPON_HAMMER:
            case WEAPON_POOL_CUE:
            case WEAPON_PIPE_WRENCH:
            case WEAPON_BANANA:
                r->attack.move = ATTACK_MOVE_WHEEL_JAM;
                break;
            default:
                r->weapon = WEAPON_HANDS;
                r->attack.move = ATTACK_MOVE_KICK;
                r->attack_button = g_buttons_special;
                break;
            }
        } else if (held & RACE_BUTTON_TAUNT) {
            r->weapon = r->weapon_selected;
            if (r->weapon >= WEAPON_SWUNG_FIRST && r->weapon <= WEAPON_SWUNG_LAST && p->gang != GANG_COPS) {
                r->attack_button = RACE_BUTTON_TAUNT;
                r->attack.move = (g_frame_count & 3) + ATTACK_MOVE_TAUNT_1;
            } else {
                if (p->gang == GANG_COPS && (pressed & RACE_BUTTON_TAUNT)) {
                    RR_sfxPlayerCopShout(r);
                }
                r->can_attack = 1;
                r->blow_done = 0;
                r->attacking = 0;
                r->has_hit = 0;
                r->blow_live = 0;
                r->blow_released = 0;
                r->hold_from = 0.0f;
                r->show_weapon = 0;
                r->attack.model = -1;
                r->attack_time = 0.0f;
                r->attack_anim_time = 0.0f;
                r->attack.move = ATTACK_MOVE_NONE;
                r->attack_button = 0;
                RR_effectHide(r->weapon_effect);
                r->weapon_effect = NULL;
                return;
            }
        } else if (held & RACE_BUTTON_PUNCH) {
            r->weapon = r->weapon_selected;
            r->attack.move = RR_attackFirstMove(r->weapon);
            r->attack_button = RACE_BUTTON_PUNCH;
        } else if (held & RACE_BUTTON_BACKHAND) {
            r->weapon = r->weapon_selected;
            r->attack.move = RR_attackFirstMove(r->weapon) + 1;
            r->attack_button = RACE_BUTTON_BACKHAND;
        } else if (held & RACE_BUTTON_KICK) {
            r->weapon = WEAPON_HANDS;
            r->attack.move = ATTACK_MOVE_KICK;
            r->attack_button = RACE_BUTTON_KICK;
        }
        r->move = &g_attack_moves[r->kind][r->attack.move];
        r->attack_time = r->move->speed * g_frame_dt;
        r->attack_timer = g_frame_dt;
        near = r->nearest;
        if (near != NULL) {
            second = r->next_nearest;
            if (g_player_count >= 2 && !p->is_cpu && second != NULL && r->next_nearest_dist < 5.0f && near->is_cpu && !second->is_cpu) {
                o = second->rider;
                RR_grudgeAttack(p, second);
            } else if (second != NULL && r->next_nearest_dist < 3.0f && p->gang == near->gang && p->gang != second->gang) {
                o = second->rider;
                RR_grudgeAttack(p, second);
            } else {
                o = near->rider;
                RR_grudgeAttack(p, near);
            }
            if (fabsf(r->racer->status->offset) < 10.0f
                && p->path->normal.y * bk->forward_axis.x - p->path->normal.x * bk->forward_axis.y > 0.867f) {
                if (r->racer->status->offset <= o->racer->status->offset) {
                    r->attack_side = -1.0f;
                } else {
                    r->attack_side = 1.0f;
                }
            } else {
                RR_vec3Sub(&o->body.pos_next, &r->body.pos_next, &v);
                if (RR_vec3Dot(&v, &bk->side_axis) < 0.0f) {
                    r->attack_side = -1.0f;
                } else {
                    r->attack_side = 1.0f;
                }
            }
        } else if (x < 0.0f) {
            r->attack_side = 1.0f;
        } else {
            r->attack_side = -1.0f;
        }
        RR_effectHide(r->weapon_effect);
        r->weapon_effect = NULL;
        r->weapon_placed = 0;
        r->blow_speed = 30.0f;
        RR_weaponBodySetup(r, r->weapon, r->attack.move);
        RR_attackSetDamage(r);
        r->attack.model = s_weapon_model_numbers[r->weapon];
    } else if (held & pressed & g_buttons_next_weapon) {
        r->weapon_selected++;
        while (r->bike->weapon_count[r->weapon_selected] == 0) {
            r->weapon_selected++;
            if (r->weapon_selected >= (u32)WEAPON_COUNT) {
                r->weapon_selected = WEAPON_HANDS;
                break;
            }
        }
        RR_sfxWeaponSelect(r->weapon_selected);
    }
    if (r->attack_time > 1.0f) {
        r->attack_time = 1.0f;
    }
}

// Puts an effect's first particle at pos, at age t of 1.
void RR_effectPlaceParticle(Emitter *p, Vec3f *pos, f32 t) {
    if (p != NULL) {
        Particle *q = p->particles;

        if (q != NULL) {
            RR_vec3Copy(pos, &q->pos);
            RR_vec3Zero(&q->vel);
            q->age = t;
            q->life = 1.0f;
        }
    }
}

// Runs an effect's first three particles from pos along dir, three times over while t goes from 0 to 1.
void RR_effectSpray(Emitter *p, Vec3f *pos, Vec3f *dir, f32 t) {
    Particle *q;
    Vec3f v;
    f32 s;

    if (p != NULL) {
        q = p->particles;
        if (q != NULL) {
            s = t * 3.0f;
            while (s > 1.0f) {
                s -= 1.0f;
            }
            RR_vec3Scale(dir, &v, s * 0.4f);
            RR_vec3Add(pos, &v, &q->pos);
            RR_vec3Zero(&q->vel);
            q->age = s;
            q->life = 1.0f;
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
                q->life = 1.0f;
                q->age = RR_clampF(s - 0.125f + RR_randF(0.25f), 0.0f, 1.0f);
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
                    q->life = 1.0f;
                    q->age = RR_clampF(s - 0.1f + RR_randF(0.2f), 0.0f, 1.0f);
                }
            }
        }
    }
}

// Hides an effect's particles.
void RR_effectHide(Emitter *p) {
    Particle *q;

    if (p != NULL) {
        for (q = p->particles; q != NULL; q = q->next) {
            q->kind = PARTICLE_HIDDEN;
        }
    }
}

// Moves the weapon's body along with the current attack move.
void RR_weaponBodyUpdate(Rider *r) {
    Body *w = &r->attack.weapon;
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

    if (r->move->hit_end != r->move->hit_start) {
        if (r->weapon_placed) {
            RR_vec3Copy(&r->attack.weapon.pos, &r->attack.prev_pos);
        }
        RR_vec3Copy(&r->move->reach, &blow);
        blow.y *= r->attack_side;
        t = r->attack_time - r->move->hit_start;
        t = RR_clampF(t / (r->move->hit_end - r->move->hit_start), 0.0f, 1.0f);
        if (r->attack.move >= ATTACK_MOVE_MACE_SPRAY && r->attack.move <= ATTACK_MOVE_MACE_SPRAY_BACK) {
            tip = t * 0.6f + 0.15f;
            reach += 0.18f;
        } else if (r->attack.move >= ATTACK_MOVE_CATTLE_PROD && r->attack.move <= ATTACK_MOVE_CATTLE_PROD_BACK) {
            tip = t * 0.2f + 0.55f;
            reach += 0.15f;
        } else if (r->attack.move >= ATTACK_MOVE_TAZER && r->attack.move <= ATTACK_MOVE_TAZER_BACK) {
            tip = t * 0.15f + 0.35f;
            reach += 0.15f;
        }
        if (r->kind == RIDER_KIND_CRUISER && r->attack.move == ATTACK_MOVE_WEAPON_BACK) {
            reach += t * 0.1f + 0.15f;
            straight = 1;
        }
        if (r->weapon_placed) {
            RR_vec3Transform(&blow, &r->body.axis_x, &r->body.axis_y, &r->body.axis_z, &w->pos);
            RR_vec3Scale(&r->blow_dir, &v, reach);
            RR_vec3Add(&v, &w->pos, &w->pos);
            RR_vec3Add(&r->body.pos, &w->pos, &w->pos);
            if (r->attack.move >= ATTACK_MOVE_MACE_SPRAY && r->attack.move <= ATTACK_MOVE_MACE_SPRAY_BACK) {
                RR_vec3Scale(&r->blow_dir, &v, tip);
                RR_vec3Add(&v, &w->pos, &v);
                RR_effectPlaceParticle(r->weapon_effect, &v, t);
            } else if ((r->attack.move >= ATTACK_MOVE_TAZER && r->attack.move <= ATTACK_MOVE_TAZER_BACK) ||
                       r->attack.move == ATTACK_MOVE_CATTLE_PROD || r->attack.move == ATTACK_MOVE_CATTLE_PROD_BACK) {
                RR_vec3Scale(&r->blow_dir, &v, tip);
                RR_vec3Add(&v, &w->pos, &v);
                RR_effectSpray(r->weapon_effect, &v, &r->blow_dir, t);
            }
        } else {
            RR_vec3Copy(&r->body.pos, &w->pos);
            RR_vec3Copy(&w->pos, &r->attack.prev_pos);
        }
        v.x = 0.0f;
        v.y = 1.0f;
        v.z = 0.0f;
        v.y *= r->attack_side;
        angle = r->move->angle_start + t * (r->move->angle_end - r->move->angle_start);
        angle *= r->attack_side;
        RR_vec3RotateZ(&v, &v, angle);
        RR_vec3Copy(&r->body.axis_z_next, &z_next);
        z_next.z += 1.0f;
        RR_vec3Normalize(&z_next);
        RR_vec3Cross(&z_next, &r->body.axis_x_next, &y_next);
        RR_vec3Transform(&v, &r->body.axis_x_next, &y_next, &z_next, &r->blow_dir);
        RR_vec3Transform(&blow, &r->body.axis_x_next, &y_next, &z_next, &w->pos_next);
        RR_vec3Scale(&r->blow_dir, &v, reach);
        RR_vec3Add(&v, &w->pos_next, &w->pos_next);
        RR_vec3Add(&r->body.pos_next, &w->pos_next, &w->pos_next);
        if (!r->weapon_placed) {
            r->weapon_placed = 1;
        }
        RR_vec3Scale(&r->blow_dir, &w->vel_next, r->blow_speed);
        RR_vec3Add(&w->vel_next, &r->body.vel_next, &w->vel_next);
        RR_vec3Copy(&r->body.ang_vel_next, &w->ang_vel_next);
        RR_vec3Copy(&r->body.axis_z, &z);
        z.z += 1.0f;
        RR_vec3Normalize(&z);
        RR_vec3Cross(&z, &r->body.axis_x, &y);
        RR_vec3Copy(&r->body.axis_x, &w->axis_x);
        RR_vec3Scale(&z, &w->axis_z, r->attack_side);
        RR_vec3Scale(&y, &w->axis_y, r->attack_side);
        if (!straight) {
            RR_vec3RotateAxis(&w->axis_y, &w->axis_y, &w->axis_z, r->attack_side * angle);
            RR_vec3RotateAxis(&w->axis_x, &w->axis_x, &w->axis_z, r->attack_side * angle);
        }
        RR_vec3Copy(&r->body.axis_x_next, &w->axis_x_next);
        RR_vec3Scale(&y_next, &w->axis_y_next, r->attack_side);
        RR_vec3Scale(&z_next, &w->axis_z_next, r->attack_side);
        if (!straight) {
            RR_vec3RotateAxis(&w->axis_y_next, &w->axis_y_next, &w->axis_z_next, r->attack_side * angle);
            RR_vec3RotateAxis(&w->axis_x_next, &w->axis_x_next, &w->axis_z_next, r->attack_side * angle);
        }
        RR_bodyStepDelta(w);
        RR_vec3Zero(&w->impulse);
    }
}

// Sets up the weapon's body for a move: mass, inertia and up to three spheres along it.
void RR_weaponBodySetup(Rider *r, s32 weapon, s32 move) {
    Body *w = &r->attack.weapon;

    switch (weapon) {
    case WEAPON_HANDS:
        w->params.mass = 20.0f;
        w->params.radius = g_attack_moves[r->kind][move].radius;
        w->params.max_radius = g_attack_moves[r->kind][move].radius + 0.7f;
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
        w->params.spheres.r[1] = g_attack_moves[r->kind][move].radius;
        break;
    case WEAPON_SPIKED_CLUB:
    case WEAPON_LEAD_PIPE:
    case WEAPON_HAMMER:
    case WEAPON_PIPE_WRENCH:
    case WEAPON_CATTLE_PROD:
    case WEAPON_MACE_SPRAY:
    default:
        w->params.mass = 60.0f;
        w->params.radius = g_attack_moves[r->kind][move].radius;
        w->params.max_radius = g_attack_moves[r->kind][move].radius + 0.75f;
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
        w->params.spheres.r[1] = g_attack_moves[r->kind][move].radius;
        w->params.spheres.p[2].x = 0.0f;
        w->params.spheres.p[2].y = 0.5f;
        w->params.spheres.p[2].z = 0.0f;
        w->params.spheres.r[2] = 0.25f;
        break;
    case WEAPON_BASEBALL_BAT:
    case WEAPON_BATON:
    case WEAPON_NUNCHAKU:
    case WEAPON_CHAIN:
        w->params.mass = 60.0f;
        w->params.radius = g_attack_moves[r->kind][move].radius;
        w->params.max_radius = g_attack_moves[r->kind][move].radius + 0.9f;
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
        w->params.spheres.r[1] = g_attack_moves[r->kind][move].radius;
        w->params.spheres.p[2].x = 0.0f;
        w->params.spheres.p[2].y = 0.6f;
        w->params.spheres.p[2].z = 0.0f;
        w->params.spheres.r[2] = 0.3f;
        break;
    case WEAPON_TAZER:
        w->params.mass = 60.0f;
        w->params.radius = g_attack_moves[r->kind][move].radius;
        w->params.max_radius = g_attack_moves[r->kind][move].radius + 0.5f;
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
        w->params.spheres.r[1] = g_attack_moves[r->kind][move].radius;
        w->params.spheres.p[2].x = 0.0f;
        w->params.spheres.p[2].y = 0.3f;
        w->params.spheres.p[2].z = 0.0f;
        w->params.spheres.r[2] = 0.2f;
        break;
    case WEAPON_POOL_CUE:
    case WEAPON_BANANA:
        w->params.mass = 40.0f;
        w->params.radius = g_attack_moves[r->kind][move].radius;
        w->params.max_radius = g_attack_moves[r->kind][move].radius + 1.1f;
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
        w->params.spheres.r[0] = g_attack_moves[r->kind][move].radius;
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
    w->params.friction_kind = 7;
    w->params.drag_scale = 0.0f;
    RR_vec3Copy(&r->body.pos, &r->attack.prev_pos);
    RR_vec3Copy(&r->body.pos, &w->pos);
    RR_vec3Copy(&r->body.pos_next, &w->pos_next);
    RR_vec3Copy(&r->body.vel_next, &w->vel_next);
    RR_vec3Copy(&r->body.ang_vel_next, &w->ang_vel_next);
    RR_vec3Copy(&r->body.axis_x, &w->axis_x);
    RR_vec3Copy(&r->body.axis_y, &w->axis_y);
    RR_vec3Copy(&r->body.axis_z, &w->axis_z);
    RR_vec3Copy(&r->body.axis_x_next, &w->axis_x_next);
    RR_vec3Copy(&r->body.axis_y_next, &w->axis_y_next);
    RR_vec3Copy(&r->body.axis_z_next, &w->axis_z_next);
    w->flags = 0;
}

// The push a blow gives the body it hits, from the weapon's direction and power. Returns its size.
f32 RR_attackPushBody(Rider *r, Body *a, Body *b, Hit *h) {
    Vec3f push;
    Vec3f pos;
    Vec3f arm;
    Vec3f turn;
    Vec3f side;
    f32 f;

    RR_vec3Lerp(&b->pos, &b->pos_next, &pos, h->t);
    f = b->params.mass * 20.0f < r->attack.push ? b->params.mass * 20.0f : r->attack.push;
    if (r->power_up != POWER_UP_NONE) {
        if (r->power_up == POWER_UP_DOUBLE_DAMAGE || g_damage_x2_all) {
            f *= 3.0f;
        } else if (r->power_up == POWER_UP_QUAD_DAMAGE || g_damage_x4_all) {
            f *= 6.0f;
        }
    }
    switch (r->attack.move) {
    case ATTACK_MOVE_PUNCH:
    case ATTACK_MOVE_WEAPON:
    case ATTACK_MOVE_NUNCHAKU:
    case ATTACK_MOVE_NUNCHAKU_BACK:
    case ATTACK_MOVE_CHAIN:
    case ATTACK_MOVE_CHAIN_BACK:
        RR_vec3Scale(&r->body.axis_x, &side, 1.7f);
        break;
    case ATTACK_MOVE_BACKHAND:
    case ATTACK_MOVE_WEAPON_BACK:
        RR_vec3Scale(&r->body.axis_x, &side, -1.7f);
        break;
    default:
        RR_vec3Zero(&side);
        break;
    }
    RR_vec3Add(&r->blow_dir, &side, &push);
    RR_vec3Normalize(&push);
    RR_vec3Scale(&push, &push, f);
    RR_vec3AddMaxLength(&b->impulse, &push, &b->impulse);
    RR_vec3Sub(&h->pos, &pos, &arm);
    RR_vec3Cross(&arm, &push, &turn);
    RR_vec3AddMaxLength(&turn, &b->ang_impulse, &b->ang_impulse);
    return f;
}
