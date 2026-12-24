#ifndef WORLD_H
#define WORLD_H

// The track cells around the players: loading, forgetting and drawing them (world.c).
#include "common.h"

void RR_worldInit(void);
void RR_sceneryInit(void);
void RR_worldReset(u16 models);
void RR_worldTexturesExpire(void);              // frees the textures not drawn lately
s32 RR_modelIndex(s32 group, s32 id);
void RR_worldModelsExpire(void);              // and the models
void RR_worldSetOrigin(Vec3f *eye, Vec3f *at, Vec3f *out);
void RR_worldUpdate(s32 view);          // picks the cells the view needs, starts loading one
void RR_worldLoadAround(s32 view, f32 x, f32 y, u16 textures, u16 scenery);
void RR_worldDraw(s32 view);          // draws the cells in sight and their scenery

#endif
