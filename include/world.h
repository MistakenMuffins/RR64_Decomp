#ifndef WORLD_H
#define WORLD_H

// The track cells around the players: loading, forgetting and drawing them (world.c).
#include "common.h"

void func_8007A3E8(void);
void func_8007A930(void);
void func_8007AB74(u16 models);
void func_8007AE98(void);              // frees the textures not drawn lately
s32 func_8007B220(s32 group, s32 id);
void func_8007B254(void);              // and the models
void func_8007B50C(Vec3f *eye, Vec3f *at, Vec3f *out);
void func_8007B8D4(s32 view);          // picks the cells the view needs, starts loading one
void func_8007C0F8(s32 view, f32 x, f32 y, u16 textures, u16 scenery);
void func_8007C524(s32 view);          // draws the cells in sight and their scenery

#endif
