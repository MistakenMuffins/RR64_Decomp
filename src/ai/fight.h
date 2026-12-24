#ifndef FIGHT_H
#define FIGHT_H

// Whom a computer rider attacks, how, and what it holds against others (fight.c).
#include "common.h"
#include "ai/racer.h"

extern AttackPick g_cpu_attacks[];

void RR_cpuAttack(Racer *r, u16 *held);
f32 RR_bendSide(f32 x);     // 1 or -1, 0 if it is nearly straight

// What a did to b (RacerStatus).
void RR_grudgeBump(Racer *a, Racer *b);
void RR_grudgeAttack(Racer *a, Racer *b);
void RR_grudgeHit(Racer *a, Racer *b);
void RR_grudgeKnockout(Racer *a, Racer *b);

#endif
