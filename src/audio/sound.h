#ifndef SOUND_H
#define SOUND_H

// Playing sounds and music (sound_event.c, music.c, sound_util.c) on top of the music library.
#include "common.h"
#include "audio/sfx.h"
#include "physics/bike.h"
#include "world/road.h"

#define SOUND_VOLUME_MIN 18.0f      // a sound has to be louder than this to be played

// A sound to play later: a list sorted by time, from a small pool (sound_event.c).
typedef struct SoundEvent {
    f32 time;               // on g_clock
    struct SoundEvent *next;
    s32 (*play)(s32 sound, s32 vol, s32 pan, s32 restart, s32 priority);
    s32 sound;              // SOUND_...; SOUND_NONE: stop the effects
    s32 vol;
    s32 pan;
    s32 restart;
    s32 priority;
    f32 freq;               // frequency offset, 0: none
} SoundEvent;

// A song in the ROM (g_songs[], ends with a NULL).
typedef struct Song {
    void *data;
    f32 unused_value;       // UNUSED: 20, -1 at the end (never read)
} Song;

// The music player (g_music).
typedef struct Music {
    Song *songs[16];        // in playing order, ends with a NULL
    Song *songs_2[16];      // a second list, shuffled too but always empty
    Song **cur;             // the one playing, in songs[]
    s32 handle;
    s32 playing;
    s32 muted;              // > 0: target is 0
    s32 shuffled;
    f32 levels[MUSIC_LEVEL_COUNT]; // volumes a state can ask for (MUSIC_LEVEL_...), 0 - 1
    f32 volume;
    f32 target;             // what volume moves towards
} Music;

// The music level a state wants (s_music_state_levels[]).
typedef struct StateVolume {
    s16 state;              // GAME_STATE_...
    s16 level;              // MUSIC_LEVEL_...
} StateVolume;

// Sound numbers to pick from, for one voice (s_voice_sounds[]).
typedef struct VoiceSounds {
    s16 num_light;
    s16 num_hard;
    s16 num_ko;
    s16 num_unused;         // UNUSED: how many in unused (never read)
    s16 num_shouts;         // 0 unless a cop
    s16 *light;             // cries: a light blow, a crash
    s16 *hard;              // a hard blow
    s16 *ko;                // knocked out
    s16 *shouts;            // a cop's
    s16 *unused;            // UNUSED: a copy of hard, or of ko for characters 30 - 39 (never read)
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

// The sounds waiting to be played, and the ones that racers keep going.
extern SoundEvent *g_sound_events;
extern SfxSlot g_sfx_slots[MAX_RACERS][SFX_SLOTS];  // per racer, then SFX_ slot

// Playing a sound, now or later (sound_event.c). vol and pan go from 0 to 255, 128 is the middle; restart is always 0
// (MusStartEffect2's own); priority: SOUND_PRIORITY_...; freq in semitones.
s32 RR_soundPlay(s32 sound, f32 vol, f32 pan, s32 restart, s32 priority);
s32 RR_soundPlayFreq(s32 sound, f32 vol, f32 pan, s32 restart, s32 priority, f32 freq);
void RR_soundPlayLater(f32 delay, s32 sound, s32 vol, s32 pan, s32 restart, s32 priority);
void RR_soundPlayLaterFreq(f32 delay, s32 sound, s32 vol, s32 pan, s32 restart, s32 priority, f32 freq);
void RR_soundEventPoolInit(void);
SoundEvent *RR_soundEventListInit(void);
SoundEvent *RR_soundEventsUpdate(f32 now, SoundEvent *list);

// The music (music.c). The volumes are the options, 0 - 10.
extern s32 g_music_volume_menu;     // "Elsewhere": MUSIC_LEVEL_MENU and _INTRO
extern s32 g_music_volume_race;     // "In Game": MUSIC_LEVEL_RACE

extern Music g_music;
extern Song g_songs[];

void RR_musicInit(Music *music, Song *songs);
void RR_musicPlay(void);
void RR_musicStop(void);
void RR_musicMute(void);
void RR_musicFadeIn(void);
void RR_musicFadeOut(void);
void RR_musicShuffleOnce(void);
void RR_musicUpdate(void);

// Pick a sound at random (sound_util.c). voice: Rider.character, a SKIN_... number; kind: COP_PICTURE_...
s32 RR_sfxPickLand(void);
s32 RR_sfxPickCrash(void);
s32 RR_sfxPickCopShout(s32 voice);
s32 RR_sfxPickBusted(s32 kind);
s32 RR_sfxPickWrecked(void);
s32 RR_sfxPickBlow(void);
s32 RR_sfxPickSmack(void);
s32 RR_sfxPickSpray(void);
s32 RR_sfxPickZap(void);
s32 RR_sfxPickSwing(void);
s32 RR_sfxPickCryLight(s32 voice);
s32 RR_sfxPickCryHard(s32 voice);
s32 RR_sfxPickCryKo(s32 voice);

// Volume, pan and priority by the distance to player 1.
void RR_riderRiderSoundVolume(Rider *a, Rider *b, f32 *vol, f32 *pan, s32 *priority);
void RR_riderBikeSoundVolume(Rider *a, Bike *b, f32 *vol, f32 *pan, s32 *priority);
void RR_bikeBikeSoundVolume(Bike *a, Bike *b, f32 *vol, f32 *pan, s32 *priority);
void RR_riderSoundVolume(Rider *rider, f32 *vol, f32 *pan, s32 *priority);
void RR_bikeSoundVolume(Bike *bike, f32 *vol, f32 *pan, s32 *priority);
void RR_trafficSoundVolume(Traffic *traffic, f32 *vol, f32 *pan, s32 *priority);

// The sounds a racer keeps going.
void RR_bikeSoundsReset(Bike *bike);
void RR_bikeSoundsUpdate(Bike *bike);
s32 RR_racerSoundReady(s32 racer_id, s32 slot, f32 gap);

#endif
