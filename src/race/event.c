// Timed events (0x80079130 - 0x800793F8): a pool of 20 and lists sorted by time (event.h).
#include "common.h"
#include "race/event.h"

#define EVENT_POOL_SIZE 20

static Event *s_event_free = NULL;  // the free list
static Event s_event_pool[EVENT_POOL_SIZE];

// Puts all events on the free list: chains the 20 of the pool one after the other and marks them EVENT_KIND_NONE.
// Lists they were in aren't told, so those must be started anew (RR_eventListInit).
void RR_eventPoolReset(void) {
    s32 i;

    for (i = 0; i < EVENT_POOL_SIZE; i++) {
        s_event_pool[i].kind = EVENT_KIND_NONE;
        if (i != EVENT_POOL_SIZE - 1) {
            s_event_pool[i].next = &s_event_pool[i + 1];
        } else {
            s_event_pool[EVENT_POOL_SIZE - 1].next = NULL;
        }
    }
    s_event_free = s_event_pool;
}

// Starts a list of events: returns the empty list, which is just NULL.
Event *RR_eventListInit(void) {
    return NULL;
}

// Takes the first event off the free list and returns it (NULL: none left). Its fields are left as they were; the
// caller fills them in.
Event *RR_eventAlloc(void) {
    Event *event = s_event_free;

    if (event != NULL) {
        s_event_free = event->next;
    }
    return event;
}

// Files an event in a list that is sorted by time, before those of the same time: walks along until the next one isn't
// earlier. Returns the list's head, which is the event itself if it comes first.
Event *RR_eventInsert(Event *event, Event *list) {
    Event *head = list;
    Event *next;

    if (head == NULL || event->time <= head->time) {
        head = event;
        head->next = list;
        return head;
    }
    next = head->next;
    while (next != NULL && next->time < event->time) {
        list = next;
        next = list->next;
    }
    event->next = next;
    list->next = event;
    return head;
}

// Gives an event back: marks it EVENT_KIND_NONE and puts it at the head of the free list.
void RR_eventFree(Event *event) {
    Event *old = s_event_free;

    s_event_free = event;
    event->kind = EVENT_KIND_NONE;
    event->next = old;
}

// Does what an event is for, by its kind: writes arg to the variable at target, or calls the function at target
// without an argument, with a whole number or with a float. The event stays in its list.
void RR_eventFire(Event *event) {
    switch (event->kind) {
        case EVENT_KIND_NONE:
            break;
        case EVENT_KIND_SET_S32:
            *(s32 *)event->target = event->arg.i;
            break;
        case EVENT_KIND_SET_F32:
            *(f32 *)event->target = event->arg.f;
            break;
        case EVENT_KIND_CALL:
            ((void (*)(void))event->target)();
            break;
        case EVENT_KIND_CALL_S32:
            ((void (*)(s32))event->target)(event->arg.i);
            break;
        case EVENT_KIND_CALL_F32:
            ((void (*)(f32))event->target)(event->arg.f);
            break;
    }
}

// Does the events of a list that are due (time before now) and frees them. The list is sorted, so it stops at the
// first one that isn't due. now is a clock or a distance along the track, whichever the list's times are. Returns the
// list's new head.
Event *RR_eventsRun(f32 now, Event *list) {
    Event *event = list;
    Event *next;                // UNUSED: never set or read

    while (list != NULL) {
        if (!(list->time < now)) {
            return list;
        }
        RR_eventFire(list);
        list = list->next;
        RR_eventFree(event);
        event = list;
    }
    return list;
}

// Does a repeated event as often as it has come due, up to repeat->max times in all: its time goes on by step after
// each. The function it calls gets arg.f + now; arg.f is put back afterwards. After three calls at once it drops what
// is left and goes on one step from now.
void RR_eventRepeat(RepeatEvent *repeat, f32 now) {
    s32 calls = 0;
    f32 arg;

    while (repeat->event.time < now && repeat->count < repeat->max) {
        arg = repeat->event.arg.f;
        repeat->event.arg.f = arg + now;
        RR_eventFire(&repeat->event);
        repeat->event.arg.f = arg;
        calls++;
        repeat->event.time += repeat->step;
        repeat->count++;
        if (calls == 3) {
            repeat->event.time = now + repeat->step;
        }
    }
}
