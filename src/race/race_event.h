#ifndef RACE_EVENT_H
#define RACE_EVENT_H

// What the racers do to each other: events, messages, blame and scores (race_event.c).
#include "common.h"
#include "physics/bike.h"

void RR_racerEventsClear(RacerEvents *e);
void RR_racerEventAdd(RacerEvents *e, s32 event, char *name, s32 n);    // counts an event
void RR_racerEventRaise(RacerEvents *e, s32 event, s32 n);              // raises an event's count to n
void RR_eventMessageOn(RacerEvents *e, s32 view);
void RR_eventMessageDraw(EventMessage *p);
void RR_hitInfoClear(HitInfo *p);
void RR_hitInfoTick(HitInfo *p);
void RR_racerCrashCount(Racer *r);

// The scores of the game modes.
void RR_scoreKnockout(Racer *a, Racer *b);
void RR_scorePedHit(Racer *r);
void RR_tagPass(Racer *a, Racer *b);    // a passes "it" on to b

#endif
