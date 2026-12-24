// The music player (0x80058A70 - 0x80059010): plays the songs in a shuffled order, one after the
// other, and moves the volume towards the level the current game state wants.
#include "common.h"
#include "sound.h"
#include "state.h"

s32 RR_randI(s32 n);

extern StateVolume s_music_state_levels[];
extern s32 g_music_volume_menu;      // option "Elsewhere", 0 - 10: MUSIC_LEVEL_MENU and _INTRO
extern s32 g_music_volume_race;      // option "In Game", 0 - 10: MUSIC_LEVEL_RACE
// What the target volume was last worked out for.
extern s32 s_music_last_state;      // g_state
extern s32 s_music_last_in_game;      // g_music_volume_race
extern s32 s_music_last_elsewhere;      // g_music_volume_menu
extern s32 s_music_last_muted;      // Music.muted

void RR_musicInit(Music *m, Song *song) {
    s32 n;

    for (n = 0; song[n].data != NULL; n++) {
        m->songs[n] = &song[n];
    }
    m->songs[n] = NULL;
    m->cur = &m->songs[n - 1];
    m->unk40[0] = NULL;
    m->handle = 0;
    m->playing = 0;
    m->muted = 0;
    m->shuffled = 0;
    m->levels[MUSIC_LEVEL_RACE] = 0.7f;
    m->levels[MUSIC_LEVEL_MENU] = 1.0f;
    m->levels[MUSIC_LEVEL_INTRO] = 1.0f;
    m->levels[4] = 0.0f;
    g_music_volume_race = 7;
    g_music_volume_menu = 10;
    m->volume = 0.0f;
    m->target = 0.0f;
    s_music_ptr = m;
}

void RR_musicPlay(void) {
    Music *m = s_music_ptr;

    if (m->playing == 0) {
        m->volume = 0.0f;
        m->playing = 1;
        m->target = 1.0f;
    }
}

void RR_musicShuffle(void) {
    Music *m = s_music_ptr;
    Song *cur = *m->cur;
    Song *tmp;
    s32 n;
    s32 i;
    s32 j;

    for (n = 0; m->songs[n] != NULL; n++) {
    }
    for (i = 0; i < n; i++) {
        j = RR_randI(n);
        tmp = m->songs[i];
        m->songs[i] = m->songs[j];
        m->songs[j] = tmp;
    }
    for (i = 0; i < n; i++) {
        if (m->songs[i] == cur) {
            m->cur = &m->songs[i];
            break;
        }
    }
    for (n = 0; m->unk40[n] != NULL; n++) {
    }
    for (i = 0; i < n; i++) {
        j = RR_randI(n);
        tmp = m->unk40[i];
        m->unk40[i] = m->unk40[j];
        m->unk40[j] = tmp;
    }
}

// Shuffles the first time only.
void RR_musicShuffleOnce(void) {
    Music *m = s_music_ptr;

    if (m->shuffled == 0) {
        RR_musicShuffle();
        m->shuffled++;
    }
}

void RR_musicStop(void) {
    Music *m = s_music_ptr;

    MusHandleStop(m->handle, 0);
    m->playing = 0;
}

// Mutes the music: fading out here, at once in RR_musicMute.
void RR_musicFadeOut(void) {
    Music *m = s_music_ptr;

    m->target = 0.0f;
    m->muted++;
}

void RR_musicMute(void) {
    Music *m = s_music_ptr;

    m->target = 0.0f;
    m->volume = 0.0f;
    m->muted++;
}

// Back to the state's volume, fading in.
void RR_musicFadeIn(void) {
    Music *m = s_music_ptr;

    RR_musicSetTarget(m);
    m->muted = 0;
}

void RR_musicUnmute(void) {
    Music *m = s_music_ptr;

    RR_musicSetTarget(m);
    m->muted = 0;
    m->volume = m->target;
}

void RR_musicNext(void) {
    Music *m = s_music_ptr;

    MusHandleStop(m->handle, 0);
}

void RR_musicUpdate(void) {
    Music *m = s_music_ptr;
    s32 changed = 0;

    if (m->playing != 0) {
        if (MusHandleAsk(m->handle) == 0) {
            m->cur++;
            if (*m->cur == NULL) {
                m->cur = m->songs;
            }
            m->handle = MusStartSong((*m->cur)->data);
            changed = 1;
        }
        m->levels[MUSIC_LEVEL_RACE] = g_music_volume_race / 10.0f;
        m->levels[MUSIC_LEVEL_MENU] = m->levels[MUSIC_LEVEL_INTRO] = g_music_volume_menu / 10.0f;
        if (g_state != s_music_last_state || s_music_last_in_game != g_music_volume_race || s_music_last_elsewhere != g_music_volume_menu || s_music_last_muted != m->muted) {
            RR_musicSetTarget(m);
            changed++;
        }
        s_music_last_state = g_state;
        s_music_last_in_game = g_music_volume_race;
        s_music_last_elsewhere = g_music_volume_menu;
        s_music_last_muted = m->muted;
        if (m->muted != 0) {
            m->target = 0.0f;
            changed++;
        }
        if (m->volume < m->target) {
            m->volume += g_frame_dt * 0.75f;
            if (m->target < m->volume) {
                m->volume = m->target;
            }
            changed++;
        } else if (m->target < m->volume) {
            m->volume -= g_frame_dt * 0.75f;
            if (m->volume < m->target) {
                m->volume = m->target;
            }
            changed++;
        }
        if (changed != 0) {
            MusHandleSetVolume(m->handle, m->volume * 105.0f);
        }
    }
}

// Sets the target volume from the current state's level.
void RR_musicSetTarget(Music *m) {
    s32 i = 0;

    while (s_music_state_levels[i].state != GAME_STATE_COUNT && s_music_state_levels[i].state != g_state) {
        i++;
    }
    m->target = m->levels[s_music_state_levels[i].level];
}
