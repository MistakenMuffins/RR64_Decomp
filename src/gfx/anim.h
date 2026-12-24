#ifndef ANIM_H
#define ANIM_H

// Animation keyframes (anim.c), as they are in the animation files (bundle.c).
#include "common.h"
#include "gfx/model.h"

#define RIDER_BONE_COUNT 11     // bones of a rider's animation
#define WEAPON_BONE_COUNT 4     // at most, of a weapon's

// time: the place of a key in the animation.
typedef struct RotKey {
    Vec4c rot;
    s16 time;
    s16 pad6;               // rubbish in the ROM
} RotKey; // 0x8

typedef struct PosKey {
    Vec3s pos;
    s16 time;
} PosKey; // 0x8

// One bone of an animation in the file (NODE_TYPE_BONE): where it is in its keys, then the keys.
typedef struct AnimCursor {
    u32 type;
    u8 pad4[0xA];
    s8 rot_count;
    s8 pos_count;           // keys of 8 bytes
    s32 rot_key;            // 0x10
    f32 rot_time;           // 0x14
    s32 pos_key;            // 0x18
    f32 pos_time;           // 0x1C
    RotKey keys[0];         // 0x20, rot_count of them, then pos_count PosKeys
} AnimCursor; // 0x20

// One bone of an animation.
typedef struct AnimTrack {
    AnimCursor *cur;
    RotKey *rot;
    PosKey *pos;
} AnimTrack; // 0xC

extern AnimTrack g_anims[1][85][RIDER_BONE_COUNT];    // by set, animation and bone
extern AnimTrack g_weapon_anims[64][WEAPON_BONE_COUNT]; // by animation and bone
extern s32 g_anim_set;                  // the current set
extern s32 g_anim_last;                 // index of the last animation of the current set, -1: none
extern s32 g_weapon_anim_last;          // the same for the weapons'

void RR_animCursorsReset(void);

// Posing a model's nodes. flags: ANIM_FLAG_ bits (see anim.c).
void RR_animPose(Node *node, s32 anim, s32 flags, f32 t, f32 unused);
void RR_animPoseScaled(Node *node, s32 anim, s32 flags, f32 t, f32 unused, f32 scale);
void RR_animPoseBlend(Node *node, s32 anim, s32 flags, f32 t, f32 unused, f32 weight);
void RR_animPoseAdd(Node *node, s32 anim, s32 flags, f32 t, f32 unused);
void RR_weaponAnimPose(Node *node, s32 anim, s32 flags, f32 t, f32 unused);

#endif
