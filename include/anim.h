#ifndef ANIM_H
#define ANIM_H

// Animation keyframes (anim.c), as they are in the animation files (bundle.c).
#include "common.h"

typedef struct RotKey {
    Vec4c rot;
    s16 time;
    s16 unk6;
} RotKey; // 0x8

typedef struct PosKey {
    Vec3s pos;
    s16 time;
} PosKey; // 0x8

// One bone of an animation in the file (type 0x19): where it is in its keys, then the keys.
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

#endif
