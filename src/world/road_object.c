// The kinds of roadside objects and vehicles (0x8007D8D0 - 0x8007D970): loads the file of how each of them collides
// and lists its records.
#include "common.h"
#include "core/load.h"
#include "world/road.h"

extern u8 s_road_object_file_rom;

static s32 s_road_object_def_count = -1;

s32 g_model_group_sizes[6] = {
    13,         // MODEL_GROUP_ANIMALS
    55,         // MODEL_GROUP_TREES
    75,         // MODEL_GROUP_SIGNS
    107,        // MODEL_GROUP_ROADSIDE
    41,         // MODEL_GROUP_LARGE
    77,         // MODEL_GROUP_VEHICLES
};

DfEnt *g_road_object_defs[300];
static DfFile *s_road_object_file;

// Loads the file that says how each kind of roadside object and vehicle collides, and which model it has, and fills
// g_road_object_defs, so that a kind's number finds its record. The records differ in size (each has its own number of
// DfSubs and DfParts), so it steps from one to the next. Called once at start-up; the file stays in memory.
void RR_roadObjectDefsLoad(void) {
    s32 i;
    DfEnt *ent;

    RR_loadAlloc(&s_road_object_file, HEAP_GENERAL, &g_spawn_points_rom - &s_road_object_file_rom,
                 (u32)&s_road_object_file_rom);
    ent = &s_road_object_file->first;
    s_road_object_def_count = s_road_object_file->count;
    for (i = 0; i < s_road_object_def_count; i++) {
        g_road_object_defs[i] = ent;
        ent = (DfEnt *)((DfPart *)(&ent->sub + ent->num_subs) + ent->num_parts);
    }
}
