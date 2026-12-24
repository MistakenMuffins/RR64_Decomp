#ifndef ATTACK_H
#define ATTACK_H

// Attacks: the moves, the weapon's own body and what a blow does (attack.c).
#include "common.h"
#include "physics/bike.h"
#include "world/particle.h"

extern AttackMove g_attack_moves[][24];     // by Rider.kind, then ATTACK_ number
extern s32 g_weapon_model_ids[];            // the model in the hand, by weapon (-1: none)

// Buttons in a race.
extern s32 g_buttons_next_weapon;   // picks the next weapon
extern s32 g_buttons_brake;
extern s32 g_buttons_special;       // held together for a special move

void RR_riderAttackControls(Racer *p, u16 held, u16 pressed, f32 x);
void RR_weaponBodyUpdate(Rider *r);
f32 RR_attackPushBody(Rider *r, Body *a, Body *b, Hit *h);
void RR_effectHide(Emitter *p);

#endif
