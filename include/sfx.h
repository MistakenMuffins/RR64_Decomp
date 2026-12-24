#ifndef SFX_H
#define SFX_H

// Sound effects in the race (sfx.c). Volumes and pans go from 0 to 255, 128 in the middle.
#include "common.h"
#include "bike.h"
#include "road.h"

// The slots of a racer's SfxSlots (g_sfx_slots[], sound.h).
enum {
    SFX_ENGINE = 0,
    SFX_SKID = 1,
    SFX_SCRAPE = 2,
    SFX_ROLL = 3,
    SFX_SIREN = 4,          // in racer 0's slots, whoever's it is
    SFX_CRASH = 6,
    SFX_LAND = 8,
    SFX_PROP = 9,
    SFX_BIKES = 10,
    SFX_RIDER = 11,
    SFX_COP = 12,           // in racer 0's slots
    SFX_SLOTS = 13
};

// A kind of bike's engine sounds (0x4C bytes).
typedef struct EngineSfx {
    s32 start;
    s32 idle;
    s32 accel;
    s32 coast;
    s32 unk10;
    s32 scrape;             // the body scraping along the ground
    s32 slide;              // a fallen bike sliding on the road
    s32 slide_offroad;      // the same off the road
    f32 start_vol;
    f32 idle_vol;           // 0: no idle sound
    f32 accel_range;        // part of the rpm range a pull has to span to be at its loudest
    f32 accel_vol_max;
    f32 accel_vol_min;
    f32 coast_vol;
    f32 accel_pitch_min;    // pitches in semitones
    f32 accel_pitch_max;
    f32 coast_pitch_min;
    f32 coast_pitch_max;
    f32 rpm_margin;         // how far above the wanted rpm still counts as pulling; idle is up to 1000 + this
} EngineSfx;

typedef char EngineSfx_size_check[(sizeof(EngineSfx) == 0x4C) ? 1 : -1];

extern EngineSfx *s_engine_sfx[];             // by Bike.kind

s32 RR_sfxCrash(Bike *k, f32 hit);
s32 RR_sfxRoll(Bike *k);
s32 RR_sfxEngine(Bike *k);
s32 RR_sfxSkid(Bike *k);
void RR_sfxSiren(Bike *k);
void RR_sfxCopShout(Bike *k);
s32 RR_sfxScrape(Bike *k);
s32 RR_sfxTraffic(Traffic *v);
void RR_sfxBusted(s32 kind);
void RR_sfxWrecked(void);

#endif
