#ifndef SFX_H
#define SFX_H

// Sound effects in the race (sfx.c). Volumes and pans go from 0 to 255, 128 in the middle.
#include "common.h"
#include "physics/bike.h"
#include "world/road.h"

// The slots of a racer's SfxSlots (g_sfx_slots[], sound.h).
enum {
    SFX_ENGINE = 0,         // 0 - 4 last as long as they are asked for each frame
    SFX_SKID = 1,
    SFX_SCRAPE = 2,
    SFX_ROLL = 3,
    SFX_SIREN = 4,          // in racer 0's slots, whoever's it is
    SFX_LASTING_END = 5,    // one past those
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
    s32 coast_2;            // UNUSED: always the same as coast (never read)
    s32 scrape;             // the body scraping along the ground
    s32 slide;              // a fallen bike sliding on the road
    s32 slide_offroad;      // the same off the road
    f32 start_vol;
    f32 idle_vol;           // 0 or less: no idle sound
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

extern EngineSfx *g_engine_sfx[BIKE_KIND_COUNT];     // by Bike.kind (sound_util.c)

// Lasting sounds, called as long as they are to go on.
s32 RR_sfxEngine(Bike *bike);
s32 RR_sfxSkid(Bike *bike);
s32 RR_sfxRoll(Bike *bike);
s32 RR_sfxScrape(Bike *bike);
void RR_sfxSiren(Bike *bike);
s32 RR_sfxTraffic(Traffic *traffic);

// Crashes and bumps. hit: how hard.
s32 RR_sfxCrash(Bike *bike, f32 hit);
s32 RR_sfxCrashWall(Bike *bike, f32 hit);
s32 RR_sfxCrashScenery(Bike *bike, f32 hit);
void RR_sfxWheelsLand(Bike *bike, f32 hit);
void RR_sfxBikeHitGround(Bike *bike, f32 hit);
void RR_sfxBikesBump(Bike *a, Bike *b, f32 hit);
s32 RR_sfxBikeHitProp(Bike *bike, Prop *prop, f32 hit);
void RR_sfxCowHit(Bike *bike, f32 hit);
void RR_sfxHorseHit(Bike *bike, f32 hit);
s32 RR_sfxWheelJam(Bike *a, Bike *b);
void RR_sfxRiderImpact(Rider *rider, f32 hit);

// Fights. weapon: WEAPON_...; kind: WEAPON_GET_...
void RR_sfxWeaponSelect(s32 weapon);
void RR_sfxWeaponGet(s32 kind, Rider *rider);
void RR_sfxAttackSwing(Rider *rider);
void RR_sfxRiderStruck(Rider *attacker, Rider *rider);
s32 RR_sfxBikeStruck(Rider *rider, Bike *bike);
void RR_sfxPropStruck(Rider *rider, Prop *prop);
void RR_sfxPlayerCopShout(Rider *rider);
void RR_sfxCopShout(Bike *bike);

// The end of the race and the statistics after it.
void RR_sfxRaceWon(void);
void RR_sfxRaceQualified(void);
void RR_sfxRaceLost(void);
void RR_sfxBusted(s32 kind);
void RR_sfxWrecked(void);
void RR_sfxGameOver(void);
void RR_sfxStatBatteries(void);
void RR_sfxStatAccidents(void);
void RR_sfxStatHitAndRuns(void);
void RR_sfxStatResisted(void);
void RR_sfxStatAssaulted(void);
void RR_sfxStatMostWanted(void);
void RR_sfxStatPunchingBag(void);
void RR_sfxStatWeapons(void);
void RR_sfxStatCageRattler(void);
void RR_sfxStatLightningRod(void);

// Others.
void RR_sfxNotice(void);    // a cheat switched on, controller pak trouble
s32 RR_soundStopEffects(s32 speed);

#endif
