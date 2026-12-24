#ifndef EVENT_H
#define EVENT_H

// Timed events: a list sorted by time, each entry sets a value or calls a function when it's due.
#include "common.h"

typedef struct Event {
    f32 time;               // on the D_800A1818 clock
    struct Event *next;
    s32 kind;               // 1: *target = arg.i, 2: *target = arg.f, 3: call target(), 4: target(arg.i), 5: target(arg.f)
    void *target;
    union {
        s32 i;
        f32 f;
    } arg;
} Event;

// An event that comes back every so often (func_80079334): the event, due next at its time.
typedef struct RepeatEvent {
    Event event;            // its arg.f grows by the clock's value for each call
    f32 step;               // time (or distance) from one to the next
    s32 count;              // times done
    s32 max;                // and at most
} RepeatEvent;

typedef char Event_size_check[(sizeof(Event) == 0x14) ? 1 : -1];
typedef char RepeatEvent_size_check[(sizeof(RepeatEvent) == 0x20) ? 1 : -1];

extern Event *D_800A658C;   // the first one due
extern Event *D_800A6604;   // the same by distance along the track: of the first racer that is no cop (RacerInfo.unk4A)
extern Event *D_800A6608;   // and of the leader (RaceState.leader)

void func_80079130(void);                      // puts all events on the free list
Event *RR_eventListInit(void);                 // an empty list (NULL)
Event *func_80079190(void);                    // takes a free event
Event *func_800791B0(Event *e, Event *list);   // files e by its time; returns the new list head
Event *func_800792C4(f32 now, Event *list);    // does and frees those due before now; returns the new list head
void func_80079334(RepeatEvent *e, f32 now);   // does what is due, up to three times

#endif
