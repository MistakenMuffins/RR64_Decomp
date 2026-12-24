#ifndef RACER_H
#define RACER_H

// A racer's driving state and the tables a computer rider drives by (Racer.unkEC, unkF4 - unk104).
#include "common.h"
#include "bike.h"

typedef struct RacerEC {
    s32 unk0;               // track node
    f32 unk4;
    f32 unk8;               // sideways speed (change of RacerF0.dist per second)
    s32 unkC;
    s32 unk10;
    s32 unk14;
    s32 unk18;
    s32 unk1C;
    s32 unk20;
    s32 unk24;
    u8 unk28[14];
    u16 unk36;
    u16 unk38;
    u16 unk3A;
    u16 unk3C;
    u16 unk3E;
    u8 unk40[9];
} RacerEC;

// D_800A3460[] (0x10 bytes).
typedef struct RacerF4 {
    char *name[2];
    u8 type;                // 12 ends the table
    u8 unk9;                // group, 1 - 8 (Racer.unk20)
    u8 unkA;                // Racer.unk18
    u8 unkB;                // Racer.unk1C
    u8 unkC;                // Rider.unk5B0
    s8 unkD;
    s8 unkE;
    s8 unkF;
} RacerF4;

// D_800A3D80[] (0x34 bytes).
typedef struct RacerF8 {
    s32 id;
    f32 unk4;
    f32 unk8;               // largest offset error steered for
    f32 unkC;
    f32 unk10;
    f32 unk14;
    f32 unk18;
    f32 unk1C;
    f32 unk20;
    f32 unk24;
    f32 unk28;
    f32 unk2C;
    s32 unk30;
} RacerF8;

// D_800A24F0[] (0xBC bytes).
typedef struct RacerFC {
    s32 id;
    f32 unk4;               // how long to keep the targets
    f32 unk8;               // time between looks at a target: least
    f32 unkC;               // and most
    f32 unk10;              // time between attacks: least
    f32 unk14;              // and most
    f32 unk18;
    f32 unk1C;
    f32 unk20;
    f32 unk24;
    f32 unk28;
    f32 unk2C;
    f32 unk30;
    f32 unk34;
    f32 unk38;
    f32 unk3C;
    f32 unk40[8];           // by D_800A234C
    f32 unk60;
    f32 unk64;
    f32 unk68;
    f32 unk6C;              // 6C - A0: added per old hit (RacerEC)
    f32 unk70;
    f32 unk74;
    f32 unk78;
    f32 unk7C;
    f32 unk80;
    f32 unk84;
    f32 unk88;
    f32 unk8C;
    f32 unk90;
    f32 unk94;
    f32 unk98;
    f32 unk9C;
    f32 unkA0;
    f32 unkA4;
    f32 unkA8;
    f32 unkAC;
    f32 unkB0;
    f32 unkB4;
    f32 unkB8;
} RacerFC;

// D_800A4310[] (0x30 bytes).
typedef struct Racer100 {
    s32 id;
    f32 unk4;               // speed against the target racer's when behind it (1: the same)
    f32 unk8;               // over how much distance that is reached
    f32 unkC;               // from this far behind on
    f32 unk10;              // the same three for a racer on the path, off it or not
    f32 unk14;
    f32 unk18;
    f32 unk1C;              // scales the gap at which the rubber band (draft.c) reaches full strength
    f32 unk20;              // throttle
    f32 unk24;              // gap to the leader the pack is spread over
    f32 unk28;
    f32 *unk2C;             // per computer racer: place in the pack (0: none)
} Racer100;

// An attack to make (D_800A2490[]).
typedef struct AttackPick {
    s32 move;               // in D_800A5584[rider kind]
    u16 unk4;               // 1: hold the buttons down
    u16 buttons;
} AttackPick;

extern AttackPick D_800A2490[];

// D_800D4A00[] (0xBC bytes), one per racer.
typedef struct Racer104 {
    f32 unk0;
    f32 unk4;
    f32 unk8;
    f32 unkC;
    f32 unk10;
    Racer *unk14;
    f32 unk18;
    Racer *unk1C;
    Racer *unk20;
    AttackPick *unk24;      // the next attack
    f32 unk28[14];          // per racer: when to look at it again
    u8 unk60[14];           // per racer: wants to hit it
    u8 pad6E[2];
    f32 unk70;
    f32 unk74;
    f32 unk78;
    u8 pad7C[8];
    f32 unk84;
    f32 unk88;
    f32 unk8C;              // when to pick the next unk8
    f32 unk90;
    f32 unk94;              // wanted offset from the path
    f32 unk98;              // wanted lean
    f32 unk9C;              // how long both wheels have been short of grip (seconds)
    u16 unkA0;              // buttons held last time
    u16 unkA2;              // buttons to flip once
    f32 unkA4;              // left side: road edge, then two bands further out
    f32 unkA8;
    f32 unkAC;
    f32 unkB0;              // right side
    f32 unkB4;
    f32 unkB8;
} Racer104;

typedef char RacerF8_size_check[(sizeof(RacerF8) == 0x34) ? 1 : -1];
typedef char RacerFC_size_check[(sizeof(RacerFC) == 0xBC) ? 1 : -1];
typedef char Racer100_size_check[(sizeof(Racer100) == 0x30) ? 1 : -1];
typedef char Racer104_size_check[(sizeof(Racer104) == 0xBC) ? 1 : -1];

void RR_cpuFollowPath(Racer *r);        // cpu.c

#endif
