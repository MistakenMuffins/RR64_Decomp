#ifndef LOAD_H
#define LOAD_H

// The ROM loader (load.c) and the types of the files it loads at start-up.
#include "common.h"
#include "ultra.h"
#include "ai/path.h"
#include "menu/font.h"

typedef struct FileEntry {
    s32 offset;             // from this entry
    s32 size;               // in bytes
    s32 c;
} FileEntry;

typedef struct SkinFile {
    u8 pad0[0xC];
    u16 texture_count;
    u16 model_count;        // their entries follow the textures'
    FileEntry e[1];
} SkinFile;

// Where something is placed on the track.
typedef struct SpawnPoint {
    Vec3f pos;
    f32 kind;
} SpawnPoint;

typedef struct SpawnList {
    s32 count;
    SpawnPoint points[1];
} SpawnList;

extern RouteList *g_route_list;
extern SpawnList *g_spawn_list;
extern SkinFile *g_skin_file;
extern TrackRoads *g_track_roads;  // the road network (track_roads.c)

// The start-up files.
extern FontImage *g_font_image_medium;
extern FontImage *g_font_image_small;
extern FontImage *g_font_image_large;
extern FontImage *g_font_image_large_2;     // the large font's second and third image
extern FontImage *g_font_image_large_3;
extern ModelObj *g_rider_anim_file;
extern ModelObj *g_weapon_anim_file;
extern ModelObj *g_weapon_model_file;
extern ModelObj *g_speedometer_file;

// Cartridge addresses (scalar u8: see -G1 in tools/egcs_cc.sh).
extern u8 g_skins_rom;  // the texture file
extern u8 g_spawn_points_rom;
extern u8 g_rider_anims_rom;

// Requests nobody waits for: a message for each one done.
extern OSMesgQueue g_load_async_done_queue;

void RR_loadInit(void);
void RR_loadStartupFiles(void);

// They allocate the memory and store its address in *dst; the second doesn't wait for the load.
void RR_loadAlloc(void *dst, s32 heap, s32 size, u32 rom);
void RR_loadAllocAsync(void *dst, s32 heap, s32 size, u32 rom);

// Sets *done to done_value at the end. sprite.c passes 1 or 4 as the last argument, which look like LoadRequest
// flags; the function never reads it.
void RR_loadRomNotify(void *dst, s32 size, u32 rom, u16 *done, u16 done_value, s32 unused);

#endif
