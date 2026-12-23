#ifndef SOUND_H
#define SOUND_H

// Playing sounds and music (sound_event.c, music.c, sound_util.c) on top of the music library.
#include "common.h"
#include "bike.h"
#include "road.h"

// A sound to play later: a list sorted by time, from a pool of 5 (sound_event.c).
typedef struct SoundEvent {
    f32 time;               // on g_clock
    struct SoundEvent *next;
    s32 (*play)(s32 sound, s32 vol, s32 pan, s32 restart, s32 priority);
    s32 sound;              // -1: stop the songs
    s32 vol;
    s32 pan;
    s32 restart;
    s32 priority;
    f32 freq;               // frequency offset, 0: none
} SoundEvent;

// A song in the ROM (D_800A4840[], ends with a NULL).
typedef struct Song {
    void *data;
    f32 unk4;
} Song;

// The music player (g_music).
typedef struct Music {
    Song *songs[16];        // in playing order, ends with a NULL
    Song *unk40[16];        // a second list, shuffled too but always empty
    Song **cur;             // the one playing, in songs[]
    s32 handle;
    s32 playing;
    s32 muted;              // > 0: target is 0
    s32 shuffled;
    f32 levels[5];          // volumes a state can ask for; 1-3 follow the options
    f32 volume;
    f32 target;             // what volume moves towards
} Music;

// The music level a state wants (g_music_state_levels[]).
typedef struct StateVolume {
    s16 state;
    s16 level;              // index in Music.levels
} StateVolume;

// Sound numbers to pick from, for one voice (D_800A4D98[]).
typedef struct VoiceSounds {
    s16 count0;
    s16 count1;
    s16 count2;
    s16 count4;             // goes with sounds4
    s16 count3;             // goes with sounds3; can be 0
    s16 *sounds0;
    s16 *sounds1;
    s16 *sounds2;
    s16 *sounds3;
    s16 *sounds4;
} VoiceSounds;

// A sound a racer keeps going, or when it last made one (0x10 bytes, by racer and slot).
typedef struct SfxSlot {
    s32 handle;             // -1: not playing
    s32 id;
    f32 time;               // when it started (g_clock)
    u32 frame;              // last frame it was wanted
} SfxSlot;

typedef char SfxSlot_size_check[(sizeof(SfxSlot) == 0x10) ? 1 : -1];
typedef char SoundEvent_size_check[(sizeof(SoundEvent) == 0x24) ? 1 : -1];
typedef char Music_size_check[(sizeof(Music) == 0xB0) ? 1 : -1];
typedef char VoiceSounds_size_check[(sizeof(VoiceSounds) == 0x20) ? 1 : -1];

extern SoundEvent *g_sound_events;
extern Music *g_music_ptr;
extern SfxSlot D_800D5C70[][13];    // per racer

// The music library. The first two return a handle, the others how many channels had it.
s32 MusStartSong(void *song);
s32 func_80080450(s32 sound, s32 vol, s32 pan, s32 restart, s32 priority);
s32 func_80080568(s32 flags, s32 speed);
s32 func_800806B4(s32 handle, s32 speed);   // stop
s32 func_80080768(s32 handle);              // still playing?
s32 func_800807C0(s32 handle, s32 vol);
s32 func_80080890(s32 handle, f32 freq);

s32 RR_soundPlay(s32 sound, f32 vol, f32 pan, s32 restart, s32 priority);
s32 RR_soundPlayFreq(s32 sound, f32 vol, f32 pan, s32 restart, s32 priority, f32 freq);
void RR_soundPlayLater(f32 delay, s32 sound, s32 vol, s32 pan, s32 restart, s32 priority);
void RR_soundPlayLaterFreq(f32 delay, s32 sound, s32 vol, s32 pan, s32 restart, s32 priority, f32 freq);
void RR_soundEventPoolInit(void);
SoundEvent *RR_soundEventListInit(void);
SoundEvent *RR_soundEventAlloc(void);
SoundEvent *RR_soundEventInsert(SoundEvent *e, SoundEvent *list);
void RR_soundEventFree(SoundEvent *e);
void RR_soundEventRun(SoundEvent *e);
SoundEvent *RR_soundEventsUpdate(f32 now, SoundEvent *list);

void RR_musicInit(Music *m, Song *song);
void RR_musicPlay(void);
void RR_musicShuffle(void);
void RR_musicStop(void);
void RR_musicNext(void);
void RR_musicUpdate(void);
void RR_musicSetTarget(Music *m);

// Pick a sound, by voice where there's an argument.
s32 func_80059010(void);
s32 func_80059040(void);
s32 func_80059070(s32 voice);
s32 func_800590C4(s32 kind);
s32 func_8005912C(void);
s32 func_8005915C(void);
s32 func_8005918C(void);
s32 func_800591BC(void);
s32 func_800591EC(void);
s32 func_8005921C(void);
s32 func_8005924C(s32 voice);
s32 func_80059294(s32 voice);
s32 func_800592DC(s32 voice);

// Volume, pan and priority by the distance to player 1.
void func_80059324(Bike *a, Bike *b, f32 *vol, f32 *pan, s32 *priority);
void func_800593F0(Bike *a, Rider *b, f32 *vol, f32 *pan, s32 *priority);
void func_800594BC(Rider *a, Rider *b, f32 *vol, f32 *pan, s32 *priority);
void RR_bikeSoundVolume(Bike *k, f32 *vol, f32 *pan, s32 *priority);
void RR_riderSoundVolume(Rider *r, f32 *vol, f32 *pan, s32 *priority);
void RR_trafficSoundVolume(Traffic *v, f32 *vol, f32 *pan, s32 *priority);
void RR_riderSoundsReset(Rider *r);
void RR_riderSoundsUpdate(Rider *r);
s32 RR_racerSoundReady(s32 racer, s32 slot, f32 gap);

#endif
