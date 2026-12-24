#ifndef EVENT_H
#define EVENT_H

// Timed events: a list sorted by time, each entry sets a value or calls a function when it's due.
#include "common.h"

typedef struct Event {
    f32 time;               // on the g_state_time clock
    struct Event *next;
    s32 kind;               // 1: *target = arg.i, 2: *target = arg.f, 3: call target(), 4: target(arg.i), 5: target(arg.f)
    void *target;
    union {
        s32 i;
        f32 f;
    } arg;
} Event;

// An event that comes back every so often (RR_eventRepeat): the event, due next at its time.
typedef struct RepeatEvent {
    Event event;            // its arg.f grows by the clock's value for each call
    f32 step;               // time (or distance) from one to the next
    s32 count;              // times done
    s32 max;                // and at most
} RepeatEvent;

typedef char Event_size_check[(sizeof(Event) == 0x14) ? 1 : -1];
typedef char RepeatEvent_size_check[(sizeof(RepeatEvent) == 0x20) ? 1 : -1];

extern Event *g_time_events;   // the first one due
extern Event *s_front_events;   // the same by distance along the track: of the first racer that is no cop (RacerInfo.is_cop)
extern Event *s_leader_events;   // and of the leader (RaceState.leader)

void RR_eventPoolReset(void);                      // puts all events on the free list
Event *RR_eventListInit(void);                 // an empty list (NULL)
Event *RR_eventAlloc(void);                    // takes a free event
Event *RR_eventInsert(Event *e, Event *list);   // files e by its time; returns the new list head
Event *RR_eventsRun(f32 now, Event *list);    // does and frees those due before now; returns the new list head
void RR_eventRepeat(RepeatEvent *e, f32 now);   // does what is due, up to three times

#endif
