// Playing a sound now or a little later (0x80058600 - 0x80058A68). Sounds below a volume of 18
// aren't played at all. The ones for later wait in g_sound_events, sorted by time; RR_gameFrame
// runs the due ones through RR_soundEventsUpdate.
#include "common.h"
#include "libmus.h"
#include "audio/sfx.h"
#include "audio/sound.h"
#include "core/state.h"

static SoundEvent *s_sound_event_free = NULL;
SoundEvent *g_sound_events = NULL;
static SoundEvent s_sound_event_pool[5];

SoundEvent *RR_soundEventAlloc(void);
SoundEvent *RR_soundEventInsert(SoundEvent *e, SoundEvent *list);

s32 RR_soundPlay(s32 sound, f32 vol, f32 pan, s32 restart, s32 priority) {
    if (18.0f < vol) {
        return MusStartEffect2(sound, vol, pan, restart, priority);
    }
    return -1;
}

s32 RR_soundPlayFreq(s32 sound, f32 vol, f32 pan, s32 restart, s32 priority, f32 freq) {
    s32 handle;

    if (18.0f < vol) {
        handle = MusStartEffect2(sound, vol, pan, restart, priority);
        if (freq != 0.0f) {
            MusHandleSetFreqOffset(handle, freq);
        }
        return 1;
    }
    return 0;
}

void RR_soundPlayLater(f32 delay, s32 sound, s32 vol, s32 pan, s32 restart, s32 priority) {
    SoundEvent *e;

    if (18.0f < vol) {
        e = RR_soundEventAlloc();
        if (e != NULL) {
            e->time = delay + g_clock;
            e->play = MusStartEffect2;
            e->sound = sound;
            e->vol = vol;
            e->pan = pan;
            e->restart = restart;
            e->priority = priority;
            e->freq = 0.0f;
            g_sound_events = RR_soundEventInsert(e, g_sound_events);
        }
    }
}

void RR_soundPlayLaterFreq(f32 delay, s32 sound, s32 vol, s32 pan, s32 restart, s32 priority, f32 freq) {
    SoundEvent *e;

    if (18.0f < vol) {
        e = RR_soundEventAlloc();
        if (e != NULL) {
            e->time = delay + g_clock;
            e->play = MusStartEffect2;
            e->sound = sound;
            e->vol = vol;
            e->pan = pan;
            e->restart = restart;
            e->priority = priority;
            e->freq = freq;
            g_sound_events = RR_soundEventInsert(e, g_sound_events);
        }
    }
}

void RR_soundEventPoolInit(void) {
    s32 i;

    for (i = 0; i < 5; i++) {
        if (i != 4) {
            s_sound_event_pool[i].next = &s_sound_event_pool[i + 1];
        } else {
            s_sound_event_pool[i].next = NULL;
        }
    }
    s_sound_event_free = s_sound_event_pool;
}

SoundEvent *RR_soundEventListInit(void) {
    return NULL;
}

SoundEvent *RR_soundEventAlloc(void) {
    SoundEvent *e = s_sound_event_free;

    if (e != NULL) {
        s_sound_event_free = e->next;
    }
    return e;
}

// Files e by its time; returns the new list head.
SoundEvent *RR_soundEventInsert(SoundEvent *e, SoundEvent *list) {
    SoundEvent *head = list;
    SoundEvent *next;

    if (head == NULL || e->time <= head->time) {
        head = e;
        head->next = list;
        return head;
    }
    next = list->next;
    while (next != NULL && next->time < e->time) {
        list = next;
        next = next->next;
    }
    e->next = next;
    list->next = e;
    return head;
}

void RR_soundEventFree(SoundEvent *e) {
    e->next = s_sound_event_free;
    s_sound_event_free = e;
}

void RR_soundEventRun(SoundEvent *e) {
    s32 handle;

    if (e->sound == SOUND_NONE) {
        RR_soundStopEffects(0);
    } else {
        handle = e->play(e->sound, e->vol, e->pan, e->restart, e->priority);
        if (e->freq != 0.0f) {
            MusHandleSetFreqOffset(handle, e->freq);
        }
    }
}

// Runs the due events and returns the new list head. Events more than an hour ahead are dropped:
// g_clock has wrapped.
SoundEvent *RR_soundEventsUpdate(f32 now, SoundEvent *list) {
    SoundEvent *e = list;

    while (e != NULL && e->time < now) {
        RR_soundEventRun(e);
        list = e->next;
        RR_soundEventFree(e);
        e = list;
    }
    while (e != NULL && 3600.0f < list->time - now) {
        list = list->next;
        RR_soundEventFree(e);
        e = list;
    }
    return list;
}
