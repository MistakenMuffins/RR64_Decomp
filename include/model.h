#ifndef MODEL_H
#define MODEL_H

// Models: their node lists and the instances that show them.
#include "common.h"

// A model's or node's position and rotation.
typedef struct Xform {
    Vec3f pos;
    Vec4f rot;
    s32 count;              // entries in the buffer this one belongs to
} Xform; // 0x20

// An object of a model file's tree; what follows depends on the type (Obj12 and Obj13 below, Obj11 in node.c).
typedef struct ModelObj {
    u32 type;
} ModelObj;

// Relative link to a child object; resolved to a pointer while walking.
typedef struct ObjRef {
    s32 offset;
    s32 unk4;
    void *ptr;
} ObjRef;

// A part of the model with its own transform.
typedef struct Obj12 {
    u32 type;
    u8 pad4[0xC];
    u16 count;      // 0x10
    u8 pad12[4];
    u16 unk16;
    u16 unk18;
    u8 pad1A[6];
    u16 unk20;
    u8 pad22[6];
    Vec4f rot;      // 0x28
    Vec3f pos;      // 0x38
    u8 pad44[0x14];
} Obj12;            // 0x58, followed by unk18 * 0x18 + unk20 * 0x10 bytes, then the children

// The root of a model's tree.
typedef struct Obj13 {
    u32 type;
    u8 pad4[8];
    s16 count;      // 0xC
    u8 padE[4];
    u16 unk12;              // 0x12, index in g_view_far_scales
    u8 pad14[4];
    Vec4f rot;      // 0x18
    Vec3f pos;      // 0x28
    u8 pad34[0xC];
    ObjRef children[1];     // 0x40
} Obj13;

// One entry of the node pool (node.c). Links are s16 offsets in 8-byte units.
typedef struct Node {
    s16 unk0;       // depth while building, then link to the next node of that depth
    s16 unk2;       // link to the next type-0x12 node
    u16 type;
    s16 prev;
    s16 next;
    u16 flags;      // bit 0 of a model's first node: hidden (not drawn, LOD not updated)
    Xform *xform;
    void *unk10;    // texture
    ModelObj *data; // the object this node came from
} Node; // 0x18

typedef struct InstBuf {
    void *a;
    void *b;
} InstBuf;

// What an instance shows: by type, 1 rider, 2 bike, 3 prop, 4 vehicle, 5 and 7 link.
typedef union InstOwner {
    struct Rider *rider;
    struct Bike *bike;
    struct Prop *prop;
    struct Traffic *traffic;
    struct Link *link;
} InstOwner;

// A model instance (inst.c).
typedef struct Inst {
    s32 type;
    InstOwner owner;
    f32 lod_dist[4];        // 0x08, per view
    Vec4f unk18;
    Node *model;            // 0x28, lods[lod]
    Node *lods[3];          // 0x2C
    struct Inst *prev;      // 0x38
    struct Inst *next;      // 0x3C
    s32 unk40;
    u16 lod;                // 0x44
    u16 prev_lod;           // 0x46
    u16 shared;             // 0x48, set: unk50 isn't ours to free
    u16 unk4A[3];
    void *unk50[3];
    InstBuf unk5C[4];
    u8 pad7C[0x148 - 0x7C];
} Inst; // 0x148

typedef char Node_size_check[(sizeof(Node) == 0x18) ? 1 : -1];
typedef char Inst_size_check[(sizeof(Inst) == 0x148) ? 1 : -1];

extern Inst *D_800A1450;        // riders
extern Inst *D_800A1454;        // bikes
extern Inst *D_800A1458;        // props
extern Inst *D_800A145C;        // vehicles
extern Inst *D_800A1460;        // the rest

#endif
