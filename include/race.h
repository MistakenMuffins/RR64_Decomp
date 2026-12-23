#ifndef RACE_H
#define RACE_H

// The race itself: each racer's standing, the racers' distances and the race's rules.
#include "common.h"
#include "bike.h"

// A racer's standing (Racer.info).
typedef struct RacerInfo {
    s32 unk0;               // track node
    s32 lap;
    f32 unk8;               // t from that node
    f32 unkC;               // length of the node's curve
    f32 unk10;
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
    f32 unk5C;              // animation the racer's figure plays: time (0: none)
    s32 unk60;              // and which one (-1: the slow riding pose)
} RacerInfo;

typedef char RacerInfo_size_check[(sizeof(RacerInfo) == 0x64) ? 1 : -1];

typedef struct TrackPos {
    Racer *unk0;
    f32 dist;
} TrackPos;

// One track (0x4C bytes, D_800A6524).
typedef struct TrackInfo {
    char name[0x18];
    u8 pad18[0x4C - 0x18];
} TrackInfo;

typedef struct RaceState {
    TrackInfo *unk0;
    u8 pad4[4];
    s32 end;                // last path node
    f32 unkC;               // length of a lap
    u8 pad10[4];
    f32 unk14;              // finish distance
    u8 pad18[4];
    s32 start;              // node the start segment begins at (0: none)
    u8 pad20[4];
    s32 laps;
    s32 unk28;              // players left in the race
    s32 perps;
    s32 unk30;              // racers left out of the count shown
    s32 unk34;
    s32 unk38;              // racers knocked out
    s32 unk3C;
    u8 pad40[8];
    s32 leader;
    u8 pad4C[4];
    f32 unk50;
    u8 pad54[4];
    u16 unk58;
    u16 unk5A;
    u16 unk5C;              // tag mode
    u16 unk5E;
    u16 unk60;
    u16 unk62;
    u8 pad64[0xC];
} RaceState;

typedef struct {
    s32 price;
    s32 bike;
} Unk800D8510;

// How the race about to start is set up (0x48 bytes, D_800D8520; D_800A740C has the levels' races).
typedef struct RaceSetup {
    s32 unk0;
    u32 mode;               // 8: tag mode
    s16 track;              // index in D_800A6524
    u8 padA[2];
    s16 unkC[8];
    u8 pad1C[0xC];
    s32 type;               // which RacerF4.type the computer riders come from
    s16 count[8];           // racers per group, in the order of D_800A222C's row
    f32 unk3C;              // cops, traffic and pedestrians, from the race setup screen
    f32 unk40;
    f32 unk44;
} RaceSetup;

// The player's progress, as it is saved on the Controller Pak (0xF8 bytes; save.c).
typedef struct PlayerInfo {
    s32 version;            // 4
    s32 checksum;           // sum of the saved words with this one 0
    char name[12];
    u32 bike;
    s32 skin;               // the rider's outfit, picked in the bike shops
    u32 gang;               // 1, 2: Thrashers, 3, 4: Rumblers, 5, 6, 8: no gang (5, 6 set by the bike's range)
    s32 first_gang;         // the first gang joined (0: none yet); picks the cheat code RR_codeRewardRender shows
    s32 unk24;              // index in unk54 of the last one stepped up
    s32 unk28;
    s32 unk2C;
    s32 unk30;
    u8 pad34[4];
    s32 money;
    s32 level;
    s32 wins[5];            // per level, 4 bits a race
    s16 unk54[15];          // steps, up to 4
    u16 unk72[21];
    u16 events[45];         // event counts (RacerEvents.count)
    u8 padF6[2];
} PlayerInfo;

typedef char RaceState_size_check[(sizeof(RaceState) == 0x70) ? 1 : -1];
typedef char RaceSetup_size_check[(sizeof(RaceSetup) == 0x48) ? 1 : -1];
typedef char TrackInfo_size_check[(sizeof(TrackInfo) == 0x4C) ? 1 : -1];
typedef char PlayerInfo_size_check[(sizeof(PlayerInfo) == 0xF8) ? 1 : -1];

extern TrackPos D_800D77A0[];
extern RaceState D_800D7620;
extern Unk800D8510 D_800D8510;
extern RaceSetup D_800D8520;
extern PlayerInfo D_800D6A40;

#endif
