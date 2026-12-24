#ifndef EVENT_H
#define EVENT_H

// Timed events: a list sorted by time, each entry sets a value or calls a function when it's due.
#include "common.h"

typedef struct Event {
    f32 time;               // on the g_state_time clock
    struct Event *next;
    s32 kind;               // EVENT_KIND_...: whether target is set or called, and with which arg
    void *target;
    union {
        s32 i;
        f32 f;
    } arg;
} Event;

// An event that comes back every so often (RR_eventRepeat): the event, due next at its time.
typedef struct RepeatEvent {
    Event event;            // the function gets arg.f + the clock's value
    f32 step;               // time (or distance) from one to the next
    s32 count;              // times done
    s32 max;                // and at most
} RepeatEvent;

typedef char Event_size_check[(sizeof(Event) == 0x14) ? 1 : -1];
typedef char RepeatEvent_size_check[(sizeof(RepeatEvent) == 0x20) ? 1 : -1];

void RR_eventPoolReset(void);                           // puts all events on the free list
Event *RR_eventListInit(void);                          // an empty list (NULL)
Event *RR_eventAlloc(void);                             // takes a free event (NULL: none left)
Event *RR_eventInsert(Event *event, Event *list);       // files it by its time; returns the new list head
Event *RR_eventsRun(f32 now, Event *list);              // does and frees those due before now; returns the new head
void RR_eventRepeat(RepeatEvent *repeat, f32 now);      // does what is due, up to three times

#endif
