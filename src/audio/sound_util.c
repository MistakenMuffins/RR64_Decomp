// Helpers for the game's sounds (0x80059010 - 0x800599AC): random picks from lists of sound
// numbers, a sound's volume from its distance to player 1, and the last sounds each racer made
// (g_sfx_slots).
#include "common.h"
#include "audio/music_library.h"
#include "audio/sfx.h"
#include "audio/sound.h"
#include "core/state.h"
#include "core/util.h"
#include "core/vec.h"
#include "race/race_load.h"

// What nobody but player 1 hears at full volume gets quieter with the distance to him; nothing is left at 130.
#define VOLUME_NEAR 140.8f      // a sound made by a player
#define VOLUME_BY_DISTANCE(thing) \
    RR_clampF((1.0f - RR_vec2Distance((Vec2f *)&g_racers[0].rider->body.pos, (Vec2f *)&(thing)->body.pos) \
                          * (1.0f / 130.0f)) * 98.56f, 0.0f, 255.0f)

// The engines' sounds. Per kind:
//   sounds: start, idle, accel, coast, coast_2, scrape, slide, slide off the road
//   volumes: start, idle, accel's rpm range, accel max and min, coast
//   pitches: accel min and max, coast min and max; rpm margin
static EngineSfx s_engine_sounds[6] = {
    {   // 0: bikes of the Thrashers' range, by turns
        255, 254, 253, 253, 253, 102, 214, 219,
        0.8f, 0.55f, 0.4f, 0.65f, 0.45f, 0.3f,
        -18.0f, 3.0f, -18.0f, 3.0f, 200.0f,
    },
    {   // 1
        241, 240, 239, 239, 239, 102, 214, 219,
        0.8f, 0.5f, 0.4f, 0.6f, 0.5f, 0.3f,
        -18.0f, 3.0f, -18.0f, 3.0f, 200.0f,
    },
    {   // 2: of the Rumblers' range, by turns
        248, 247, 245, 245, 245, 100, 214, 219,
        0.8f, 0.55f, 0.4f, 0.9f, 0.75f, 0.5f,
        -18.0f, 3.0f, -18.0f, 3.0f, 200.0f,
    },
    {   // 3
        248, 247, 246, 246, 246, 100, 214, 219,
        0.8f, 0.55f, 0.4f, 1.0f, 0.8f, 0.6f,
        -18.0f, 3.0f, -18.0f, 3.0f, 200.0f,
    },
    {   // 4: the scooter
        244, 243, 242, 242, 242, 100, 214, 219,
        1.0f, -0.4f, 0.4f, 0.9f, 0.75f, 0.5f,
        -6.0f, 12.0f, -6.0f, 12.0f, 150.0f,
    },
    {   // 5: Executioner, Hammerhead
        252, 251, 250, 250, 250, 100, 214, 219,
        1.0f, -0.9f, 0.4f, 1.2f, 1.2f, 0.8f,
        -24.0f, 0.0f, -24.0f, 0.0f, 200.0f,
    },
};

EngineSfx *g_engine_sfx[BIKE_KIND_COUNT] = {
    // The Thrashers' range
    &s_engine_sounds[0], &s_engine_sounds[1], &s_engine_sounds[0], &s_engine_sounds[1],
    &s_engine_sounds[0], &s_engine_sounds[1], &s_engine_sounds[0], &s_engine_sounds[1],
    &s_engine_sounds[0], &s_engine_sounds[1], &s_engine_sounds[0], &s_engine_sounds[1],
    // The Rumblers' range; 22 is an unused bike, and its sounds are past the end of the table
    &s_engine_sounds[2], &s_engine_sounds[3], &s_engine_sounds[2], &s_engine_sounds[3],
    &s_engine_sounds[2], &s_engine_sounds[3], &s_engine_sounds[2], &s_engine_sounds[3],
    &s_engine_sounds[2], &s_engine_sounds[3],
    // ORIGINAL BUG: s_engine_sounds has only 6 entries. No effect: no rider has bike 22, so its sounds are never
    // looked up.
    &s_engine_sounds[8],
    &s_engine_sounds[4],     // the scooter
    // DMG 750, Executioner, Hammerhead
    &s_engine_sounds[0], &s_engine_sounds[5], &s_engine_sounds[5],
    // The police
    &s_engine_sounds[0], &s_engine_sounds[1], &s_engine_sounds[2], &s_engine_sounds[3],
    &s_engine_sounds[0],
};

// The riders' cries, by voice. Sound numbers, as in all the lists below.
static s16 s_cruiser_male_light[12] = {143, 144, 145, 146, 202, 147, 148, 149, 150, 151, 152, 153};
static s16 s_cruiser_male_hard[6] = {129, 130, 131, 132, 133, 135};
static s16 s_cruiser_male_ko[4] = {111, 112, 113, 114};
// UNUSED: the four lists called ..._unused (only VoiceSounds.unused points at them, which is never read)
static s16 s_cruiser_male_unused[6] = {129, 130, 131, 132, 133, 135};

static s16 s_sport_male_light[5] = {284, 285, 286, 287, 281};
static s16 s_sport_male_hard[6] = {276, 277, 278, 279, 270, 271};
static s16 s_sport_male_ko[7] = {258, 259, 264, 265, 266, 267, 268};
static s16 s_sport_male_unused[6] = {276, 277, 278, 279, 270, 271};

static s16 s_sport_female_light[7] = {136, 137, 138, 139, 140, 141, 142};
static s16 s_sport_female_hard[10] = {120, 121, 122, 123, 124, 125, 126, 127, 128, 134};
static s16 s_sport_female_ko[3] = {115, 116, 117};
static s16 s_sport_female_unused[10] = {120, 121, 122, 123, 124, 125, 126, 127, 128, 134};

static s16 s_cruiser_female_light[3] = {280, 282, 283};
static s16 s_cruiser_female_hard[5] = {269, 272, 273, 274, 275};
static s16 s_cruiser_female_ko[6] = {256, 257, 260, 261, 262, 263};
static s16 s_cruiser_female_unused[6] = {256, 257, 260, 261, 262, 263};

static s16 s_cop_male_shouts[4] = {62, 65, 69, 70};
static s16 s_cop_female_shouts[4] = {299, 300, 306, 301};

// What a cop says when he has caught somebody, by g_cop_picture.
static s16 s_busted_sounds[6] = {61, 63, 66, 68, 302, 304}; // COP_PICTURE_NONE
static s16 s_busted_cop1_sounds[4] = {61, 63, 66, 68}; // COP_PICTURE_MALE
static s16 s_busted_cop2_sounds[5] = {302, 302, 304, 304, 305}; // COP_PICTURE_FEMALE
static s16 s_wrecked_sounds[4] = {191, 192, 193, 293};

// How many there are in each list (light, hard, ko, unused, shouts), then the lists (shouts before unused).
static VoiceSounds s_voice_cruiser_male = {
    ARRAY_COUNT(s_cruiser_male_light), ARRAY_COUNT(s_cruiser_male_hard), ARRAY_COUNT(s_cruiser_male_ko),
    ARRAY_COUNT(s_cruiser_male_unused), 0,
    s_cruiser_male_light, s_cruiser_male_hard, s_cruiser_male_ko, NULL, s_cruiser_male_unused,
};
static VoiceSounds s_voice_sport_male = {
    ARRAY_COUNT(s_sport_male_light), ARRAY_COUNT(s_sport_male_hard), ARRAY_COUNT(s_sport_male_ko),
    ARRAY_COUNT(s_sport_male_unused), 0,
    s_sport_male_light, s_sport_male_hard, s_sport_male_ko, NULL, s_sport_male_unused,
};
static VoiceSounds s_voice_sport_female = {
    ARRAY_COUNT(s_sport_female_light), ARRAY_COUNT(s_sport_female_hard), ARRAY_COUNT(s_sport_female_ko),
    ARRAY_COUNT(s_sport_female_unused), 0,
    s_sport_female_light, s_sport_female_hard, s_sport_female_ko, NULL, s_sport_female_unused,
};
static VoiceSounds s_voice_cruiser_female = {
    ARRAY_COUNT(s_cruiser_female_light), ARRAY_COUNT(s_cruiser_female_hard), ARRAY_COUNT(s_cruiser_female_ko),
    ARRAY_COUNT(s_cruiser_female_unused), 0,
    s_cruiser_female_light, s_cruiser_female_hard, s_cruiser_female_ko, NULL, s_cruiser_female_unused,
};
static VoiceSounds s_voice_cop_male = {
    ARRAY_COUNT(s_cruiser_male_light), ARRAY_COUNT(s_cruiser_male_hard), ARRAY_COUNT(s_cruiser_male_ko),
    ARRAY_COUNT(s_cruiser_male_unused), ARRAY_COUNT(s_cop_male_shouts),
    s_cruiser_male_light, s_cruiser_male_hard, s_cruiser_male_ko, s_cop_male_shouts, s_cruiser_male_unused,
};
static VoiceSounds s_voice_cop_female = {
    ARRAY_COUNT(s_sport_female_light), ARRAY_COUNT(s_sport_female_hard), ARRAY_COUNT(s_sport_female_ko),
    ARRAY_COUNT(s_sport_female_unused), ARRAY_COUNT(s_cop_female_shouts),
    s_sport_female_light, s_sport_female_hard, s_sport_female_ko, s_cop_female_shouts, s_sport_female_unused,
};

// By Rider.character.
static VoiceSounds *s_voice_sounds[SKIN_COP_LAST + 1] = {
    // from SKIN_SPORT_MALE_FIRST
    &s_voice_sport_male, &s_voice_sport_male, &s_voice_sport_male, &s_voice_sport_male,
    &s_voice_sport_male, &s_voice_sport_male, &s_voice_sport_male, &s_voice_sport_male,
    &s_voice_sport_male, &s_voice_sport_male,
    // from SKIN_SPORT_FEMALE_FIRST
    &s_voice_sport_female, &s_voice_sport_female, &s_voice_sport_female, &s_voice_sport_female,
    &s_voice_sport_female, &s_voice_sport_female, &s_voice_sport_female, &s_voice_sport_female,
    &s_voice_sport_female, &s_voice_sport_female,
    // from SKIN_CRUISER_MALE_FIRST
    &s_voice_cruiser_male, &s_voice_cruiser_male, &s_voice_cruiser_male, &s_voice_cruiser_male,
    &s_voice_cruiser_male, &s_voice_cruiser_male, &s_voice_cruiser_male, &s_voice_cruiser_male,
    &s_voice_cruiser_male, &s_voice_cruiser_male,
    // from SKIN_CRUISER_FEMALE_FIRST
    &s_voice_cruiser_female, &s_voice_cruiser_female, &s_voice_cruiser_female, &s_voice_cruiser_female,
    &s_voice_cruiser_female, &s_voice_cruiser_female, &s_voice_cruiser_female, &s_voice_cruiser_female,
    &s_voice_cruiser_female, &s_voice_cruiser_female,
    // from SKIN_COP_FIRST
    &s_voice_cop_male, &s_voice_cop_male,
    // from SKIN_COP_FEMALE_FIRST
    &s_voice_cop_female, &s_voice_cop_female, &s_voice_cop_female,
};
static s16 s_blow_sounds[5] = {167, 168, 26, 182, 183};
static s16 s_smack_sounds[15] = {25, 22, 180, 154, 155, 156, 157, 158, 159, 160, 161, 162, 163, 164, 165};
static s16 s_spray_sounds[4] = {47, 48, 49, 50};
static s16 s_zap_sounds[4] = {210, 211, 307, 212};
static s16 s_swing_sounds[4] = {42, 43, 44, 45};
static s16 s_land_sounds[5] = {78, 79, 80, 81, 82};
static s16 s_crash_sounds[7] = {83, 84, 85, 86, 87, SOUND_CRASH_1, SOUND_CRASH_1};

SfxSlot g_sfx_slots[MAX_RACERS][SFX_SLOTS];

// The sound of wheels coming down on the ground: one of s_land_sounds at random.
s32 RR_sfxPickLand(void) {
    s32 i = RR_randI(ARRAY_COUNT(s_land_sounds));

    return s_land_sounds[i];
}

// The sound of a crash: one of s_crash_sounds at random; SOUND_CRASH_1 is in it twice.
s32 RR_sfxPickCrash(void) {
    s32 i = RR_randI(ARRAY_COUNT(s_crash_sounds));

    return s_crash_sounds[i];
}

// What a cop shouts, for a voice (SKIN_...): one of its shouts at random, or SOUND_NONE if the voice isn't a cop's.
s32 RR_sfxPickCopShout(s32 voice) {
    VoiceSounds *sounds = s_voice_sounds[voice];

    if (sounds->num_shouts > 0) {
        return sounds->shouts[RR_randI(sounds->num_shouts)];
    }
    return SOUND_NONE;
}

// What a cop says when he has caught a player: one at random from the list for kind (COP_PICTURE_...), from both cops'
// for COP_PICTURE_NONE.
s32 RR_sfxPickBusted(s32 kind) {
    s32 i;
    s32 sound;

    if (kind == COP_PICTURE_NONE) {
        i = RR_randI(ARRAY_COUNT(s_busted_sounds));
        sound = s_busted_sounds[i];
    } else if (kind == COP_PICTURE_MALE) {
        i = RR_randI(ARRAY_COUNT(s_busted_cop1_sounds));
        sound = s_busted_cop1_sounds[i];
    } else {
        i = RR_randI(ARRAY_COUNT(s_busted_cop2_sounds));
        sound = s_busted_cop2_sounds[i];
    }
    return sound;
}

// The sound for a wrecked bike after the race: one of s_wrecked_sounds at random.
s32 RR_sfxPickWrecked(void) {
    s32 i = RR_randI(ARRAY_COUNT(s_wrecked_sounds));

    return s_wrecked_sounds[i];
}

// The sound of a blow that lands on a rider: one of s_blow_sounds at random.
s32 RR_sfxPickBlow(void) {
    s32 i = RR_randI(ARRAY_COUNT(s_blow_sounds));

    return s_blow_sounds[i];
}

// A louder smack, for pedestrians and the statistics: one of s_smack_sounds at random.
s32 RR_sfxPickSmack(void) {
    s32 i = RR_randI(ARRAY_COUNT(s_smack_sounds));

    return s_smack_sounds[i];
}

// The hiss of the mace spray: one of s_spray_sounds at random.
s32 RR_sfxPickSpray(void) {
    s32 i = RR_randI(ARRAY_COUNT(s_spray_sounds));

    return s_spray_sounds[i];
}

// The crackle of cattle prod and tazer: one of s_zap_sounds at random.
s32 RR_sfxPickZap(void) {
    s32 i = RR_randI(ARRAY_COUNT(s_zap_sounds));

    return s_zap_sounds[i];
}

// The whoosh of a swing: one of s_swing_sounds at random.
s32 RR_sfxPickSwing(void) {
    s32 i = RR_randI(ARRAY_COUNT(s_swing_sounds));

    return s_swing_sounds[i];
}

// A rider's cry after a light blow or a crash: one of the light cries of a voice (SKIN_...) at random.
s32 RR_sfxPickCryLight(s32 voice) {
    VoiceSounds *sounds = s_voice_sounds[voice];

    return sounds->light[RR_randI(sounds->num_light)];
}

// A rider's cry after a hard blow: one of the hard cries of a voice (SKIN_...) at random.
s32 RR_sfxPickCryHard(s32 voice) {
    VoiceSounds *sounds = s_voice_sounds[voice];

    return sounds->hard[RR_randI(sounds->num_hard)];
}

// A rider's cry when he is knocked out: one of the last cries of a voice (SKIN_...) at random.
s32 RR_sfxPickCryKo(s32 voice) {
    VoiceSounds *sounds = s_voice_sounds[voice];

    return sounds->ko[RR_randI(sounds->num_ko)];
}

// Volume, pan and priority for a sound made by two riders, into *vol, *pan and *priority.
// With a human player among them: 140.8 and a player's priority. Else by a's distance d to player 1, (1 - d / 130) *
// 98.56, and the priority of others. The pan is always the middle.
void RR_riderRiderSoundVolume(Rider *a, Rider *b, f32 *vol, f32 *pan, s32 *priority) {
    if (a->racer->view >= 0 || b->racer->view >= 0) {
        *vol = VOLUME_NEAR;
        *pan = 128.0f;
        *priority = SOUND_PRIORITY_PLAYER;
    } else {
        *vol = VOLUME_BY_DISTANCE(a);
        *pan = 128.0f;
        *priority = SOUND_PRIORITY_OTHER;
    }
}

// The same as RR_riderRiderSoundVolume for a rider and a bike: full volume if either has a view, else by the rider's
// distance to player 1.
void RR_riderBikeSoundVolume(Rider *a, Bike *b, f32 *vol, f32 *pan, s32 *priority) {
    if (a->racer->view >= 0 || b->racer->view >= 0) {
        *vol = VOLUME_NEAR;
        *pan = 128.0f;
        *priority = SOUND_PRIORITY_PLAYER;
    } else {
        *vol = VOLUME_BY_DISTANCE(a);
        *pan = 128.0f;
        *priority = SOUND_PRIORITY_OTHER;
    }
}

// The same as RR_riderRiderSoundVolume for two bikes: full volume if either racer has a view, else by a's distance to
// player 1.
void RR_bikeBikeSoundVolume(Bike *a, Bike *b, f32 *vol, f32 *pan, s32 *priority) {
    if (a->racer->view >= 0 || b->racer->view >= 0) {
        *vol = VOLUME_NEAR;
        *pan = 128.0f;
        *priority = SOUND_PRIORITY_PLAYER;
    } else {
        *vol = VOLUME_BY_DISTANCE(a);
        *pan = 128.0f;
        *priority = SOUND_PRIORITY_OTHER;
    }
}

// The same as RR_riderRiderSoundVolume for one rider: full volume for a player's, else by his distance to player 1.
void RR_riderSoundVolume(Rider *rider, f32 *vol, f32 *pan, s32 *priority) {
    if (rider->racer->view >= 0) {
        *vol = VOLUME_NEAR;
        *pan = 128.0f;
        *priority = SOUND_PRIORITY_PLAYER;
    } else {
        *vol = VOLUME_BY_DISTANCE(rider);
        *pan = 128.0f;
        *priority = SOUND_PRIORITY_OTHER;
    }
}

// The same as RR_riderRiderSoundVolume for one bike: full volume for a player's, else by its distance to player 1.
void RR_bikeSoundVolume(Bike *bike, f32 *vol, f32 *pan, s32 *priority) {
    if (bike->racer->view >= 0) {
        *vol = VOLUME_NEAR;
        *pan = 128.0f;
        *priority = SOUND_PRIORITY_PLAYER;
    } else {
        *vol = VOLUME_BY_DISTANCE(bike);
        *pan = 128.0f;
        *priority = SOUND_PRIORITY_OTHER;
    }
}

// Volume, pan and priority for a vehicle's sounds: by its distance d to player 1, (1 - d / 130) * 98.56, in the
// middle. The priority SOUND_PRIORITY_PLAYER (-1) means the sound's own one from the effect bank.
void RR_trafficSoundVolume(Traffic *traffic, f32 *vol, f32 *pan, s32 *priority) {
    *vol = VOLUME_BY_DISTANCE(traffic);
    *pan = 128.0f;
    *priority = SOUND_PRIORITY_PLAYER;
}

// Forgets the last sounds of a bike's racer, when it is put on the grid: no handle, no sound, time -1 in all its
// slots. Doesn't stop what is still playing.
void RR_bikeSoundsReset(Bike *bike) {
    s32 i;
    SfxSlot *sfx_slot;

    for (i = 0; i < SFX_SLOTS; i++) {
        sfx_slot = &g_sfx_slots[bike->racer->id][i];
        sfx_slot->handle = -1;
        sfx_slot->id = SOUND_NONE;
        sfx_slot->time = -1.0f;
        sfx_slot->frame = g_frame_count;
    }
}

// The lasting sounds of a bike, once a frame: tyres, skidding, siren, the cop's shouts and, for a player, the engine.
// Then stops each of the racer's lasting sounds that nobody has asked for since the frame before last, and empties its
// slot.
void RR_bikeSoundsUpdate(Bike *bike) {
    s32 i;
    SfxSlot *sfx_slot;

    RR_sfxRoll(bike);
    RR_sfxSkid(bike);
    RR_sfxSiren(bike);
    RR_sfxCopShout(bike);
    if (bike->racer->view >= 0) {
        RR_sfxEngine(bike);
    }
    for (i = 0; i < SFX_LASTING_END; i++) {
        sfx_slot = &g_sfx_slots[bike->racer->id][i];
        if (sfx_slot->handle != -1 && sfx_slot->frame < g_frame_count - 1) {
            if (MusHandleAsk(sfx_slot->handle) > 0) {
                MusHandleStop(sfx_slot->handle, 0);
            }
            sfx_slot->handle = -1;
            sfx_slot->id = SOUND_NONE;
            sfx_slot->time = -1.0f;
            sfx_slot->frame = 0;
        }
    }
}

// Keeps a racer's sounds from following each other too fast: 1 if the last one in this slot (SFX_...) is more than gap
// seconds old, or if g_clock has started again from 0; stamps the slot with the time then. Else 0.
s32 RR_racerSoundReady(s32 racer_id, s32 slot, f32 gap) {
    SfxSlot *sfx_slot = &g_sfx_slots[racer_id][slot];
    f32 since_last = g_clock - sfx_slot->time;

    if (gap < since_last || since_last < -80000.0f) {
        sfx_slot->time = g_clock;
        sfx_slot->frame = g_frame_count;
        return 1;
    }
    return 0;
}
