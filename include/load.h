#ifndef LOAD_H
#define LOAD_H

// The ROM loader (load.c) and the types of the files it loads at start-up.
#include "common.h"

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

extern SkinFile *g_skin_file;
extern SpawnList *g_spawn_list;
extern SpawnPoint *g_spawn_points;     // g_spawn_list's points
extern s32 g_spawn_point_count;             // and how many

void RR_loadInit(void);
// sprite.c passes 1 or 4 as the last argument, which look like LoadRequest flags; the function never reads it.
void RR_loadRomNotify(void *dst, s32 size, u32 rom, u16 *done, u16 done_value, s32 unused);
void RR_loadAlloc(void *dst, s32 heap, s32 size, u32 rom);
void RR_loadStartupFiles(void);

#endif
