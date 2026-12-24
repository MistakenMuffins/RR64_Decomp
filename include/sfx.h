#ifndef SFX_H
#define SFX_H

// Sound effects in the race (sfx.c). Volumes and pans go from 0 to 255, 128 in the middle.
#include "common.h"
#include "bike.h"
#include "road.h"

// The slots of a racer's SfxSlots (D_800D5C70[], sound.h).
enum {
    SFX_ENGINE = 0,
    SFX_SKID = 1,
    SFX_ENGINE_2 = 2,
    SFX_ROLL = 3,
    SFX_SIREN = 4,          // in racer 0's slots, whoever's it is
    SFX_CRASH = 6,
    SFX_LAND = 8,
    SFX_THROWN = 9,
    SFX_RIDERS = 10,
    SFX_BIKE = 11,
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
    s32 unk14;
    s32 unk18;              // rolling
    s32 unk1C;              // rolling off the road
    f32 start_vol;
    f32 idle_vol;           // 0: no idle sound
    f32 unk28;              // part of the rpm range a pull has to span to be at its loudest
    f32 accel_vol_max;
    f32 accel_vol_min;
    f32 coast_vol;
    f32 accel_pitch_min;    // pitches in semitones
    f32 accel_pitch_max;
    f32 coast_pitch_min;
    f32 coast_pitch_max;
    f32 unk48;              // rpm
} EngineSfx;

typedef char EngineSfx_size_check[(sizeof(EngineSfx) == 0x4C) ? 1 : -1];

extern EngineSfx *D_800A4B48[];             // by Rider.unk0

s32 RR_sfxCrash(Rider *r, f32 hit);
s32 RR_sfxRoll(Rider *r);
s32 RR_sfxEngine(Rider *r);
s32 RR_sfxSkid(Rider *r);
void RR_sfxSiren(Rider *r);
void func_80057860(Rider *r);
s32 func_80057A24(Rider *r);
s32 RR_sfxTraffic(Traffic *v);
void func_80058044(s32 kind);
void func_80058084(void);

#endif
