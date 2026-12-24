#ifndef ATTACK_H
#define ATTACK_H

// Attacks: the moves, the weapon's own body and what a blow does (attack.c).
#include "common.h"
#include "physics/bike.h"
#include "world/particle.h"

extern AttackMove g_attack_moves[][ATTACK_MOVE_COUNT];  // by RIDER_KIND_ and ATTACK_MOVE_
extern s32 g_weapon_model_ids[];            // the model in the hand, by weapon (-1: none)

// Buttons in a race.
extern s32 g_buttons_next_weapon;   // picks the next weapon
extern s32 g_buttons_brake;
extern s32 g_buttons_special;       // held together for a special move

void RR_riderAttackControls(Racer *racer, u16 held, u16 changed, f32 steer_x);
void RR_weaponBodyUpdate(Rider *rider);
f32 RR_attackPushBody(Rider *rider, Body *weapon_body, Body *target, Hit *hit);
void RR_effectHide(Emitter *effect);

#endif
