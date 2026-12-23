#ifndef EVENT_H
#define EVENT_H

// Timed events: a list sorted by time, each entry sets a value or calls a function when it's due.
#include "common.h"

typedef struct Event {
    f32 time;               // on the D_800A1818 clock
    struct Event *next;
    s32 kind;               // 4: call target(arg)
    void *target;
    s32 arg;
} Event;

extern Event *D_800A658C;   // the first one due

Event *func_80079190(void);                    // takes a free event
Event *func_800791B0(Event *e, Event *list);   // files e by its time; returns the new list head

#endif
