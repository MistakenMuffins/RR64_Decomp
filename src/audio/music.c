// The music player (0x80058A70 - 0x80059010): plays the songs in a shuffled order, one after the
// other, and moves the volume towards the level the current game state wants.
#include "common.h"
#include "libmus.h"
#include "audio/audio.h"
#include "audio/sound.h"
#include "core/state.h"
#include "core/util.h"
#include "gfx/video.h"

// In the order before the shuffle. The second number is never read.
Song g_songs[] = {
    {g_song_data1, 20.0f},
    {g_song_data2, 20.0f},
    {g_song_data4, 20.0f},
    {g_song_data3, 20.0f},
    {g_song_data5, 20.0f},
    {g_song_data6, 20.0f},
    {g_song_data7, 20.0f},
    {NULL, -1.0f},
};

// What the target volume was last worked out for.
static StateVolume s_music_state_levels[58] = {
    {0, 4},
    {GAME_STATE_TITLE, MUSIC_LEVEL_INTRO},
    {2, 4},
    {3, 4},
    {4, 4},
    {5, 4},
    {6, 4},
    {7, 4},
    {GAME_STATE_ATTRACT_LOAD, MUSIC_LEVEL_INTRO},
    {GAME_STATE_ATTRACT_RACE, MUSIC_LEVEL_INTRO},
    {GAME_STATE_ATTRACT_COUNTDOWN, MUSIC_LEVEL_INTRO},
    {GAME_STATE_ATTRACT_FINISH, MUSIC_LEVEL_INTRO},
    {12, MUSIC_LEVEL_MENU},
    {13, MUSIC_LEVEL_RACE},
    {14, MUSIC_LEVEL_RACE},
    {15, MUSIC_LEVEL_MENU},
    {16, 4},
    {GAME_STATE_SINGLE_LOAD, MUSIC_LEVEL_MENU},
    {GAME_STATE_SINGLE_RACE, MUSIC_LEVEL_RACE},
    {GAME_STATE_SINGLE_COUNTDOWN, MUSIC_LEVEL_RACE},
    {GAME_STATE_SINGLE_FINISH, MUSIC_LEVEL_MENU},
    {GAME_STATE_SINGLE_STATS, 4},
    {GAME_STATE_LEVEL_LOAD, MUSIC_LEVEL_MENU},
    {GAME_STATE_LEVEL_RACE, MUSIC_LEVEL_RACE},
    {GAME_STATE_LEVEL_COUNTDOWN, MUSIC_LEVEL_RACE},
    {GAME_STATE_LEVEL_FINISH, MUSIC_LEVEL_MENU},
    {GAME_STATE_LEVEL_STATS, 4},
    {GAME_STATE_MULTI_LOAD, MUSIC_LEVEL_MENU},
    {GAME_STATE_MULTI_RACE, MUSIC_LEVEL_RACE},
    {GAME_STATE_MULTI_COUNTDOWN, MUSIC_LEVEL_RACE},
    {GAME_STATE_MULTI_FINISH, MUSIC_LEVEL_MENU},
    {GAME_STATE_MULTI_STATS, 4},
    {GAME_STATE_MAIN_MENU, MUSIC_LEVEL_INTRO},
    {GAME_STATE_RACE_SETUP, MUSIC_LEVEL_MENU},
    {GAME_STATE_GAME_SELECT, MUSIC_LEVEL_MENU},
    {GAME_STATE_MULTI_SETUP, MUSIC_LEVEL_MENU},
    {36, 4},
    {37, 4},
    {38, 4},
    {39, 4},
    {40, 4},
    {41, 4},
    {42, 4},
    {43, 4},
    {GAME_STATE_NAME_ENTRY, MUSIC_LEVEL_MENU},
    {GAME_STATE_GANG_SHOP, MUSIC_LEVEL_MENU},
    {GAME_STATE_BIKE_SHOP, MUSIC_LEVEL_MENU},
    {GAME_STATE_RACE_SELECT, MUSIC_LEVEL_MENU},
    {GAME_STATE_WRECKED_BILL, 4},
    {GAME_STATE_WRECKED_CARD, 4},
    {GAME_STATE_BUSTED_FINE, 4},
    {GAME_STATE_BUSTED_CARD, 4},
    {GAME_STATE_NOT_QUALIFIED, MUSIC_LEVEL_MENU},
    {GAME_STATE_QUALIFIED, MUSIC_LEVEL_MENU},
    {GAME_STATE_GAME_OVER, 4},
    {GAME_STATE_LEVEL_WELCOME, MUSIC_LEVEL_MENU},
    {GAME_STATE_CODE_REWARD, MUSIC_LEVEL_MENU},
    {GAME_STATE_COUNT, 4},
};
static s32 s_music_last_state = 58; // g_state
static s32 s_music_last_in_game = -1; // g_music_volume_race
static s32 s_music_last_elsewhere = -1; // g_music_volume_menu
static s32 s_music_last_muted = -1; // Music.muted
static Music *s_music_ptr;
Music g_music;
s32 g_music_volume_menu;
s32 g_music_volume_race;

void RR_musicSetTarget(Music *m);

void RR_musicInit(Music *m, Song *song) {
    s32 n;

    for (n = 0; song[n].data != NULL; n++) {
        m->songs[n] = &song[n];
    }
    m->songs[n] = NULL;
    m->cur = &m->songs[n - 1];
    m->songs_2[0] = NULL;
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
    for (n = 0; m->songs_2[n] != NULL; n++) {
    }
    for (i = 0; i < n; i++) {
        j = RR_randI(n);
        tmp = m->songs_2[i];
        m->songs_2[i] = m->songs_2[j];
        m->songs_2[j] = tmp;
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
