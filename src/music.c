// The music player (0x80058A70 - 0x80059010): plays the songs in a shuffled order, one after the
// other, and moves the volume towards the level the current game state wants.
#include "common.h"
#include "sound.h"
#include "state.h"

s32 RR_randI(s32 n);

extern StateVolume g_music_state_levels[];
extern s32 D_800D5C68;      // option "Elsewhere", 0 - 10: levels 2 (menus, before and after a race) and 3 (intro, demo)
extern s32 D_800D5C6C;      // option "In Game", 0 - 10: level 1 (races: states 18, 19, 23, 24, 28, 29)
// What the target volume was last worked out for.
extern s32 D_800A4968;      // g_state
extern s32 D_800A496C;      // D_800D5C6C
extern s32 D_800A4970;      // D_800D5C68
extern s32 D_800A4974;      // Music.muted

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
    m->levels[1] = 0.7f;
    m->levels[2] = 1.0f;
    m->levels[3] = 1.0f;
    m->levels[4] = 0.0f;
    D_800D5C6C = 7;
    D_800D5C68 = 10;
    m->volume = 0.0f;
    m->target = 0.0f;
    g_music_ptr = m;
}

void RR_musicPlay(void) {
    Music *m = g_music_ptr;

    if (m->playing == 0) {
        m->volume = 0.0f;
        m->playing = 1;
        m->target = 1.0f;
    }
}

void RR_musicShuffle(void) {
    Music *m = g_music_ptr;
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
void func_80058C78(void) {
    Music *m = g_music_ptr;

    if (m->shuffled == 0) {
        RR_musicShuffle();
        m->shuffled++;
    }
}

void RR_musicStop(void) {
    Music *m = g_music_ptr;

    func_800806B4(m->handle, 0);
    m->playing = 0;
}

// Mutes the music: fading out here, at once in the next one.
void func_80058CF0(void) {
    Music *m = g_music_ptr;

    m->target = 0.0f;
    m->muted++;
}

void func_80058D0C(void) {
    Music *m = g_music_ptr;

    m->target = 0.0f;
    m->volume = 0.0f;
    m->muted++;
}

// Back to the state's volume: fading in here, at once in the next one.
void func_80058D2C(void) {
    Music *m = g_music_ptr;

    RR_musicSetTarget(m);
    m->muted = 0;
}

void func_80058D5C(void) {
    Music *m = g_music_ptr;

    RR_musicSetTarget(m);
    m->muted = 0;
    m->volume = m->target;
}

void RR_musicNext(void) {
    Music *m = g_music_ptr;

    func_800806B4(m->handle, 0);
}

void RR_musicUpdate(void) {
    Music *m = g_music_ptr;
    s32 changed = 0;

    if (m->playing != 0) {
        if (func_80080768(m->handle) == 0) {
            m->cur++;
            if (*m->cur == NULL) {
                m->cur = m->songs;
            }
            m->handle = MusStartSong((*m->cur)->data);
            changed = 1;
        }
        m->levels[1] = D_800D5C6C / 10.0f;
        m->levels[2] = m->levels[3] = D_800D5C68 / 10.0f;
        if (g_state != D_800A4968 || D_800A496C != D_800D5C6C || D_800A4970 != D_800D5C68 || D_800A4974 != m->muted) {
            RR_musicSetTarget(m);
            changed++;
        }
        D_800A4968 = g_state;
        D_800A496C = D_800D5C6C;
        D_800A4970 = D_800D5C68;
        D_800A4974 = m->muted;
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
            func_800807C0(m->handle, m->volume * 105.0f);
        }
    }
}

// Sets the target volume from the current state's level.
void RR_musicSetTarget(Music *m) {
    s32 i = 0;

    while (g_music_state_levels[i].state != 58 && g_music_state_levels[i].state != g_state) {
        i++;
    }
    m->target = m->levels[g_music_state_levels[i].level];
}
