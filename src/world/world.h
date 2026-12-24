#ifndef WORLD_H
#define WORLD_H

// The track cells around the players: loading, forgetting and drawing them (world.c).
#include "common.h"
#include "world/obj.h"
#include "world/scenery.h"

// The track is g_grid_width x g_grid_width cells.
extern GridCell *g_grid_cells;
extern SceneryCell *g_scenery_cells;    // the scenery of the same cells
extern s32 g_grid_width;
extern s32 g_grid_sub_shift;
extern s32 g_cell_size;
extern s32 g_world_size;                // its width
extern CacheEnt g_models[];
extern SharedTexture *g_shared_textures;

void RR_worldInit(void);                // loads the track file's table of textures and cells
void RR_sceneryInit(void);              // and those of the scenery and its models
void RR_worldReset(u16 models);         // forgets all of it; models: the roadside objects' models too
s32 RR_modelIndex(s32 group, s32 id);   // in g_models
void RR_worldSetOrigin(Vec3f *eye, Vec3f *at, Vec3f *out);
void RR_worldLoadAround(s32 view, f32 x, f32 y, u16 textures, u16 scenery);  // loads the cells around x, y at once
void RR_worldUpdate(s32 view);          // picks the cells the view needs, starts loading one
void RR_worldDraw(s32 view);            // draws the cells in sight and their scenery
void RR_worldTexturesExpire(void);      // frees the textures not drawn lately
void RR_worldModelsExpire(void);        // and the models

#endif
