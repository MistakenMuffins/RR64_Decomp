// Timed events (0x80079130 - 0x800793F8): a pool of 20 and lists sorted by time (event.h).
#include "common.h"
#include "event.h"

extern Event g_event_pool[20];
extern Event *g_event_free;

void RR_eventPoolReset(void) {
    s32 i;

    for (i = 0; i < 20; i++) {
        g_event_pool[i].kind = 0;
        if (i != 19) {
            g_event_pool[i].next = &g_event_pool[i + 1];
        } else {
            g_event_pool[19].next = NULL;
        }
    }
    g_event_free = g_event_pool;
}

Event *RR_eventListInit(void) {
    return NULL;
}

Event *RR_eventAlloc(void) {
    Event *e = g_event_free;

    if (e != NULL) {
        g_event_free = e->next;
    }
    return e;
}

Event *RR_eventInsert(Event *e, Event *list) {
    Event *head = list;
    Event *next;

    if (head == NULL || e->time <= head->time) {
        head = e;
        head->next = list;
        return head;
    }
    next = head->next;
    while (next != NULL && next->time < e->time) {
        list = next;
        next = list->next;
    }
    e->next = next;
    list->next = e;
    return head;
}

void RR_eventFree(Event *e) {
    Event *old = g_event_free;

    g_event_free = e;
    e->kind = 0;
    e->next = old;
}

void RR_eventFire(Event *e) {
    switch (e->kind) {
        case 0:
            break;
        case 1:
            *(s32 *)e->target = e->arg.i;
            break;
        case 2:
            *(f32 *)e->target = e->arg.f;
            break;
        case 3:
            ((void (*)(void))e->target)();
            break;
        case 4:
            ((void (*)(s32))e->target)(e->arg.i);
            break;
        case 5:
            ((void (*)(f32))e->target)(e->arg.f);
            break;
    }
}

Event *RR_eventsRun(f32 now, Event *list) {
    Event *e = list;
    Event *next;

    while (list != NULL) {
        if (!(list->time < now)) {
            return list;
        }
        RR_eventFire(list);
        list = list->next;
        RR_eventFree(e);
        e = list;
    }
    return list;
}

void RR_eventRepeat(RepeatEvent *e, f32 now) {
    s32 n = 0;
    f32 arg;

    while (e->event.time < now && e->count < e->max) {
        arg = e->event.arg.f;
        e->event.arg.f = arg + now;
        RR_eventFire(&e->event);
        e->event.arg.f = arg;
        n++;
        e->event.time += e->step;
        e->count++;
        if (n == 3) {
            e->event.time = now + e->step;
        }
    }
}
