// Playing a sound now or a little later (0x80058600 - 0x80058A68). Sounds below a volume of 18
// aren't played at all. The ones for later wait in g_sound_events, sorted by time; RR_gameFrame
// runs the due ones through RR_soundEventsUpdate.
#include "common.h"
#include "audio/music_library.h"
#include "audio/sfx.h"
#include "audio/sound.h"
#include "core/state.h"

#define SOUND_EVENT_COUNT 5         // in the pool: sounds that can wait at once

static SoundEvent *s_sound_event_free = NULL;
SoundEvent *g_sound_events = NULL;
static SoundEvent s_sound_event_pool[SOUND_EVENT_COUNT];

SoundEvent *RR_soundEventAlloc(void);
SoundEvent *RR_soundEventInsert(SoundEvent *event, SoundEvent *list);

// Plays a sound (SOUND_...) now, if vol is above 18; returns the music library's handle for it, -1 if it isn't played.
s32 RR_soundPlay(s32 sound, f32 vol, f32 pan, s32 restart, s32 priority) {
    if (SOUND_VOLUME_MIN < vol) {
        return MusStartEffect2(sound, vol, pan, restart, priority);
    }
    return -1;
}

// The same as RR_soundPlay with its pitch moved by freq semitones; returns only whether it is played (1 or 0).
s32 RR_soundPlayFreq(s32 sound, f32 vol, f32 pan, s32 restart, s32 priority, f32 freq) {
    s32 handle;

    if (SOUND_VOLUME_MIN < vol) {
        handle = MusStartEffect2(sound, vol, pan, restart, priority);
        if (freq != 0.0f) {
            MusHandleSetFreqOffset(handle, freq);
        }
        return 1;
    }
    return 0;
}

// Plays a sound in delay seconds: files an event in g_sound_events. Not if vol is 18 or less; if all 5 events are
// waiting already, the sound is lost. SOUND_NONE stops all effects then.
void RR_soundPlayLater(f32 delay, s32 sound, s32 vol, s32 pan, s32 restart, s32 priority) {
    SoundEvent *event;

    if (SOUND_VOLUME_MIN < vol) {
        event = RR_soundEventAlloc();
        if (event != NULL) {
            event->time = delay + g_clock;
            event->play = MusStartEffect2;
            event->sound = sound;
            event->vol = vol;
            event->pan = pan;
            event->restart = restart;
            event->priority = priority;
            event->freq = 0.0f;
            g_sound_events = RR_soundEventInsert(event, g_sound_events);
        }
    }
}

// The same as RR_soundPlayLater with the sound's pitch moved by freq semitones, for voices that shouldn't all sound
// alike.
void RR_soundPlayLaterFreq(f32 delay, s32 sound, s32 vol, s32 pan, s32 restart, s32 priority, f32 freq) {
    SoundEvent *event;

    if (SOUND_VOLUME_MIN < vol) {
        event = RR_soundEventAlloc();
        if (event != NULL) {
            event->time = delay + g_clock;
            event->play = MusStartEffect2;
            event->sound = sound;
            event->vol = vol;
            event->pan = pan;
            event->restart = restart;
            event->priority = priority;
            event->freq = freq;
            g_sound_events = RR_soundEventInsert(event, g_sound_events);
        }
    }
}

// Links all events of the pool into the free list, once at start-up.
void RR_soundEventPoolInit(void) {
    s32 i;

    for (i = 0; i < SOUND_EVENT_COUNT; i++) {
        if (i != SOUND_EVENT_COUNT - 1) {
            s_sound_event_pool[i].next = &s_sound_event_pool[i + 1];
        } else {
            s_sound_event_pool[i].next = NULL;
        }
    }
    s_sound_event_free = s_sound_event_pool;
}

// The empty list (NULL), what g_sound_events starts as.
SoundEvent *RR_soundEventListInit(void) {
    return NULL;
}

// Takes an event from the free list; NULL if all are in use.
SoundEvent *RR_soundEventAlloc(void) {
    SoundEvent *event = s_sound_event_free;

    if (event != NULL) {
        s_sound_event_free = event->next;
    }
    return event;
}

// Files event into list by its time, before the first one that isn't earlier; returns the new list head.
SoundEvent *RR_soundEventInsert(SoundEvent *event, SoundEvent *list) {
    SoundEvent *head = list;
    SoundEvent *next;

    if (head == NULL || event->time <= head->time) {
        head = event;
        head->next = list;
        return head;
    }
    next = list->next;
    while (next != NULL && next->time < event->time) {
        list = next;
        next = next->next;
    }
    event->next = next;
    list->next = event;
    return head;
}

// Puts an event back at the head of the free list.
void RR_soundEventFree(SoundEvent *event) {
    event->next = s_sound_event_free;
    s_sound_event_free = event;
}

// Does what a due event says: plays its sound, with its pitch if it has one, or stops all effects for SOUND_NONE.
void RR_soundEventRun(SoundEvent *event) {
    s32 handle;

    if (event->sound == SOUND_NONE) {
        RR_soundStopEffects(0);
    } else {
        handle = event->play(event->sound, event->vol, event->pan, event->restart, event->priority);
        if (event->freq != 0.0f) {
            MusHandleSetFreqOffset(handle, event->freq);
        }
    }
}

// Runs the events that are due at now, once a frame, and returns the new list head.
// The list is sorted by time, so it stops at the first one that isn't due. Events more than an hour ahead are dropped:
// g_clock has started again from 0.
SoundEvent *RR_soundEventsUpdate(f32 now, SoundEvent *list) {
    SoundEvent *event = list;

    while (event != NULL && event->time < now) {
        RR_soundEventRun(event);
        list = event->next;
        RR_soundEventFree(event);
        event = list;
    }
    while (event != NULL && 3600.0f < list->time - now) {
        list = list->next;
        RR_soundEventFree(event);
        event = list;
    }
    return list;
}
