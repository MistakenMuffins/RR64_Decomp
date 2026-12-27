// The music player (0x80058A70 - 0x80059010): plays the songs in a shuffled order, one after the
// other, and moves the volume towards the level the current game state wants.
#include "common.h"
#include "audio/music_library.h"
#include "audio/audio.h"
#include "audio/sound.h"
#include "core/state.h"
#include "core/util.h"
#include "gfx/video.h"

// In the order before the shuffle.
// UNUSED: the second number (never read).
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

// The music level each game state wants. The numbers are states without a name (constants.h).
static StateVolume s_music_state_levels[GAME_STATE_COUNT] = {
    {0, MUSIC_LEVEL_OFF},
    {GAME_STATE_TITLE, MUSIC_LEVEL_INTRO},
    {2, MUSIC_LEVEL_OFF},
    {3, MUSIC_LEVEL_OFF},
    {4, MUSIC_LEVEL_OFF},
    {5, MUSIC_LEVEL_OFF},
    {6, MUSIC_LEVEL_OFF},
    {7, MUSIC_LEVEL_OFF},
    {GAME_STATE_ATTRACT_LOAD, MUSIC_LEVEL_INTRO},
    {GAME_STATE_ATTRACT_RACE, MUSIC_LEVEL_INTRO},
    {GAME_STATE_ATTRACT_COUNTDOWN, MUSIC_LEVEL_INTRO},
    {GAME_STATE_ATTRACT_FINISH, MUSIC_LEVEL_INTRO},
    {12, MUSIC_LEVEL_MENU},
    {13, MUSIC_LEVEL_RACE},
    {14, MUSIC_LEVEL_RACE},
    {15, MUSIC_LEVEL_MENU},
    {16, MUSIC_LEVEL_OFF},
    {GAME_STATE_SINGLE_LOAD, MUSIC_LEVEL_MENU},
    {GAME_STATE_SINGLE_RACE, MUSIC_LEVEL_RACE},
    {GAME_STATE_SINGLE_COUNTDOWN, MUSIC_LEVEL_RACE},
    {GAME_STATE_SINGLE_FINISH, MUSIC_LEVEL_MENU},
    {GAME_STATE_SINGLE_STATS, MUSIC_LEVEL_OFF},
    {GAME_STATE_LEVEL_LOAD, MUSIC_LEVEL_MENU},
    {GAME_STATE_LEVEL_RACE, MUSIC_LEVEL_RACE},
    {GAME_STATE_LEVEL_COUNTDOWN, MUSIC_LEVEL_RACE},
    {GAME_STATE_LEVEL_FINISH, MUSIC_LEVEL_MENU},
    {GAME_STATE_LEVEL_STATS, MUSIC_LEVEL_OFF},
    {GAME_STATE_MULTI_LOAD, MUSIC_LEVEL_MENU},
    {GAME_STATE_MULTI_RACE, MUSIC_LEVEL_RACE},
    {GAME_STATE_MULTI_COUNTDOWN, MUSIC_LEVEL_RACE},
    {GAME_STATE_MULTI_FINISH, MUSIC_LEVEL_MENU},
    {GAME_STATE_MULTI_STATS, MUSIC_LEVEL_OFF},
    {GAME_STATE_MAIN_MENU, MUSIC_LEVEL_INTRO},
    {GAME_STATE_RACE_SETUP, MUSIC_LEVEL_MENU},
    {GAME_STATE_GAME_SELECT, MUSIC_LEVEL_MENU},
    {GAME_STATE_MULTI_SETUP, MUSIC_LEVEL_MENU},
    {36, MUSIC_LEVEL_OFF},
    {37, MUSIC_LEVEL_OFF},
    {38, MUSIC_LEVEL_OFF},
    {39, MUSIC_LEVEL_OFF},
    {40, MUSIC_LEVEL_OFF},
    {41, MUSIC_LEVEL_OFF},
    {42, MUSIC_LEVEL_OFF},
    {43, MUSIC_LEVEL_OFF},
    {GAME_STATE_NAME_ENTRY, MUSIC_LEVEL_MENU},
    {GAME_STATE_GANG_SHOP, MUSIC_LEVEL_MENU},
    {GAME_STATE_BIKE_SHOP, MUSIC_LEVEL_MENU},
    {GAME_STATE_RACE_SELECT, MUSIC_LEVEL_MENU},
    {GAME_STATE_WRECKED_BILL, MUSIC_LEVEL_OFF},
    {GAME_STATE_WRECKED_CARD, MUSIC_LEVEL_OFF},
    {GAME_STATE_BUSTED_FINE, MUSIC_LEVEL_OFF},
    {GAME_STATE_BUSTED_CARD, MUSIC_LEVEL_OFF},
    {GAME_STATE_NOT_QUALIFIED, MUSIC_LEVEL_MENU},
    {GAME_STATE_QUALIFIED, MUSIC_LEVEL_MENU},
    {GAME_STATE_GAME_OVER, MUSIC_LEVEL_OFF},
    {GAME_STATE_LEVEL_WELCOME, MUSIC_LEVEL_MENU},
    {GAME_STATE_CODE_REWARD, MUSIC_LEVEL_MENU},
    {GAME_STATE_COUNT, MUSIC_LEVEL_OFF},
};

// What the target volume was last worked out for.
static s32 s_music_last_state = GAME_STATE_COUNT;   // g_state
static s32 s_music_last_in_game = -1;               // g_music_volume_race
static s32 s_music_last_elsewhere = -1;             // g_music_volume_menu
static s32 s_music_last_muted = -1;                 // Music.muted

static Music *s_music_ptr;                          // the player that RR_musicInit set up
Music g_music;
s32 g_music_volume_menu;
s32 g_music_volume_race;

void RR_musicSetTarget(Music *music);

// Sets the music player up with a list of songs that ends with a NULL, once at start-up; it doesn't play yet.
// The last song counts as the current one, so that the first one comes first. Sets the default volumes: 7 of 10 in the
// race, 10 elsewhere.
void RR_musicInit(Music *music, Song *songs) {
    s32 count;

    for (count = 0; songs[count].data != NULL; count++) {
        music->songs[count] = &songs[count];
    }
    music->songs[count] = NULL;
    music->cur = &music->songs[count - 1];
    music->songs_2[0] = NULL;
    music->handle = 0;
    music->playing = 0;
    music->muted = 0;
    music->shuffled = 0;
    music->levels[MUSIC_LEVEL_RACE] = 0.7f;
    music->levels[MUSIC_LEVEL_MENU] = 1.0f;
    music->levels[MUSIC_LEVEL_INTRO] = 1.0f;
    music->levels[MUSIC_LEVEL_OFF] = 0.0f;
    g_music_volume_race = 7;
    g_music_volume_menu = 10;
    music->volume = 0.0f;
    music->target = 0.0f;
    s_music_ptr = music;
}

// Starts the music, fading in from silence; does nothing if it is playing already. Only sets the flags: RR_musicUpdate
// starts the song.
void RR_musicPlay(void) {
    Music *music = s_music_ptr;

    if (music->playing == 0) {
        music->volume = 0.0f;
        music->playing = 1;
        music->target = 1.0f;
    }
}

// Puts the songs in a random order, by swapping each with a random one; music->cur is moved along, so that the one
// playing stays the current one. Does the same to songs_2, which is always empty.
void RR_musicShuffle(void) {
    Music *music = s_music_ptr;
    Song *cur = *music->cur;
    Song *tmp;
    s32 count;
    s32 i;
    s32 j;

    for (count = 0; music->songs[count] != NULL; count++) {
    }
    for (i = 0; i < count; i++) {
        j = RR_randI(count);
        tmp = music->songs[i];
        music->songs[i] = music->songs[j];
        music->songs[j] = tmp;
    }
    for (i = 0; i < count; i++) {
        if (music->songs[i] == cur) {
            music->cur = &music->songs[i];
            break;
        }
    }
    for (count = 0; music->songs_2[count] != NULL; count++) {
    }
    for (i = 0; i < count; i++) {
        j = RR_randI(count);
        tmp = music->songs_2[i];
        music->songs_2[i] = music->songs_2[j];
        music->songs_2[j] = tmp;
    }
}

// Shuffles the songs the first time it is called only, so that each power-on has an order of its own.
void RR_musicShuffleOnce(void) {
    Music *music = s_music_ptr;

    if (music->shuffled == 0) {
        RR_musicShuffle();
        music->shuffled++;
    }
}

// Stops the music at once until RR_musicPlay is called; also when the reset button is pressed.
void RR_musicStop(void) {
    Music *music = s_music_ptr;

    MusHandleStop(music->handle, 0);
    music->playing = 0;
}

// Mutes the music, fading out: sets the target volume to 0 and counts up muted, which holds it there until
// RR_musicFadeIn.
void RR_musicFadeOut(void) {
    Music *music = s_music_ptr;

    music->target = 0.0f;
    music->muted++;
}

// Mutes the music at once: like RR_musicFadeOut, but the volume itself goes to 0 too.
void RR_musicMute(void) {
    Music *music = s_music_ptr;

    music->target = 0.0f;
    music->volume = 0.0f;
    music->muted++;
}

// Ends any muting and goes back to the volume of the game's state, fading in: one call is enough, however often it was
// muted.
void RR_musicFadeIn(void) {
    Music *music = s_music_ptr;

    RR_musicSetTarget(music);
    music->muted = 0;
}

// Ends any muting and goes back to the volume of the game's state at once.
// UNUSED: nothing calls it.
void RR_musicUnmute(void) {
    Music *music = s_music_ptr;

    RR_musicSetTarget(music);
    music->muted = 0;
    music->volume = music->target;
}

// Goes on to the next song: stops the current one, and RR_musicUpdate then starts the next.
// UNUSED: nothing calls it.
void RR_musicNext(void) {
    Music *music = s_music_ptr;

    MusHandleStop(music->handle, 0);
}

// Keeps the music going, once a frame: starts the next song when one is over (after the last one the first again), and
// moves the volume towards its target.
// Takes the levels from the volume options, works the target out again when state, options or muting have changed (0
// while muted) and moves the volume by 0.75 a second; full volume is 105 for the library.
void RR_musicUpdate(void) {
    Music *music = s_music_ptr;
    s32 changed = 0;

    if (music->playing != 0) {
        if (MusHandleAsk(music->handle) == 0) {
            music->cur++;
            if (*music->cur == NULL) {
                music->cur = music->songs;
            }
            music->handle = MusStartSong((*music->cur)->data);
            changed = 1;
        }
        music->levels[MUSIC_LEVEL_RACE] = g_music_volume_race / 10.0f;
        music->levels[MUSIC_LEVEL_MENU] = music->levels[MUSIC_LEVEL_INTRO] = g_music_volume_menu / 10.0f;
        if (g_state != s_music_last_state || s_music_last_in_game != g_music_volume_race
            || s_music_last_elsewhere != g_music_volume_menu || s_music_last_muted != music->muted) {
            RR_musicSetTarget(music);
            changed++;
        }
        s_music_last_state = g_state;
        s_music_last_in_game = g_music_volume_race;
        s_music_last_elsewhere = g_music_volume_menu;
        s_music_last_muted = music->muted;
        if (music->muted != 0) {
            music->target = 0.0f;
            changed++;
        }
        if (music->volume < music->target) {
            music->volume += g_frame_dt * 0.75f;
            if (music->target < music->volume) {
                music->volume = music->target;
            }
            changed++;
        } else if (music->target < music->volume) {
            music->volume -= g_frame_dt * 0.75f;
            if (music->volume < music->target) {
                music->volume = music->target;
            }
            changed++;
        }
        if (changed != 0) {
            MusHandleSetVolume(music->handle, music->volume * 105.0f);
        }
    }
}

// Sets the target volume (0 - 1) from the level that the current game state has in s_music_state_levels; the last
// entry, off, for a state that isn't there.
void RR_musicSetTarget(Music *music) {
    s32 i = 0;

    while (s_music_state_levels[i].state != GAME_STATE_COUNT && s_music_state_levels[i].state != g_state) {
        i++;
    }
    music->target = music->levels[s_music_state_levels[i].level];
}
