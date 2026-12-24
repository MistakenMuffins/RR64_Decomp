#ifndef RACE_EVENT_H
#define RACE_EVENT_H

// What the racers do to each other: events, messages, blame and scores (race_event.c).
#include "common.h"
#include "physics/bike.h"

void RR_racerEventsClear(RacerEvents *events);
void RR_racerEventAdd(RacerEvents *events, s32 event, char *name, s32 value);    // value: see RR_eventMessageSet
void RR_racerEventRaise(RacerEvents *events, s32 event, s32 count);              // raises an event's count to count
void RR_eventMessageOn(RacerEvents *events, s32 view);
void RR_eventMessageDraw(EventMessage *msg);
void RR_hitInfoClear(HitInfo *blame);
void RR_hitInfoTick(HitInfo *blame);
void RR_racerCrashCount(Racer *racer);

// The scores of the game modes.
void RR_scoreKnockout(Racer *hitter, Racer *victim);
void RR_scorePedHit(Racer *racer);
void RR_tagPass(Racer *from, Racer *to);    // one passes "it" on to another

#endif
