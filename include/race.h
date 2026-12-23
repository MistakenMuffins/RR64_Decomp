#ifndef RACE_H
#define RACE_H

// The race itself: each racer's standing, the racers' distances and the race's rules.
#include "common.h"
#include "bike.h"

// A racer's standing (Racer.info).
typedef struct RacerInfo {
    s32 unk0;
    s32 lap;
    u8 pad8[0xC];
    f32 unk14;              // distance covered along the track while off it
    f32 unk18;              // distance skipped by leaving the track (shortcuts)
    f32 unk1C;              // Rider.unk7EC when it left the track (-1: on it)
    f32 unk20;
    u16 unk24;              // off the track
    u8 pad26[2];
    Racer *nearest;         // the closer of unk2C and unk30 (NULL: none)
    Racer *unk2C;
    Racer *unk30;
    f32 nearest_gap;        // unk38 or unk3C, whichever goes with nearest
    f32 unk38;
    f32 unk3C;
    s32 unk40;              // index in D_800D77A0
    s32 place;              // from 0
    u16 unk48;
    u16 unk4A;
    u16 unk4C;
    u16 unk4E;
    u16 unk50;
    u8 pad52[2];
    u16 unk54;              // tag mode: it
    u8 pad56[2];
    s32 score;
} RacerInfo;

typedef struct TrackPos {
    Racer *unk0;
    f32 dist;
} TrackPos;

typedef struct RaceState {
    u8 pad0[8];
    s32 end;                // last path node
    u8 padC[8];
    f32 unk14;              // finish distance
    u8 pad18[4];
    s32 start;              // node the start segment begins at (0: none)
    u8 pad20[4];
    s32 laps;
    u8 pad28[4];
    s32 perps;
    s32 unk30;              // racers left out of the count shown
    u8 pad34[0x14];
    s32 leader;
    u8 pad4C[4];
    f32 unk50;
    u8 pad54[4];
    u16 unk58;
    u16 unk5A;
    u16 unk5C;              // tag mode
    u16 unk5E;
    u16 unk60;
} RaceState;

typedef struct {
    s32 unk0;
    s32 bike;
    u8 pad8[0xC];
    u32 unk14;
} Unk800D8510;

// The player's progress.
typedef struct PlayerInfo {
    u8 pad0[0x38];
    s32 money;
    s32 level;
} PlayerInfo;

extern TrackPos D_800D77A0[];
extern RaceState D_800D7620;
extern Unk800D8510 D_800D8510;
extern PlayerInfo D_800D6A40;

#endif
