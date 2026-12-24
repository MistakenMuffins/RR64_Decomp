// Race scenery instances (0x80046730 - 0x800483F4): loads model and texture data from ROM on
// demand (s_skin_textures texture slots, g_models model cache) and spawns instances
// onto the race's instance lists (g_bike_insts ... g_object_insts).
#include "common.h"
#include "core/atan.h"
#include "core/heap.h"
#include "core/load.h"
#include "core/pad.h"
#include "core/state.h"
#include "core/util.h"
#include "gfx/inst.h"
#include "gfx/inst_draw.h"
#include "gfx/model.h"
#include "gfx/node.h"
#include "menu/cheat.h"
#include "race/hud.h"
#include "race/race_frame.h"
#include "race/race_load.h"
#include "world/decal.h"
#include "world/particle.h"
#include "world/pool.h"
#include "world/spawn.h"
#include "world/world.h"

// Texture slot: pointer, ROM offset / 32, size / 8.
typedef struct TexEnt {
    void *ptr;
    u16 off;
    u16 size;
} TexEnt;

typedef struct NodeSet {
    ModelObj *p[3];
} NodeSet;

void RR_skinFileInit(void);

Inst *g_bike_insts = NULL;
Inst *g_rider_insts = NULL;
Inst *g_prop_insts = NULL;
Inst *g_traffic_insts = NULL;
Inst *g_object_insts = NULL;

// Cartridge addresses of the bikes' models and their ends, by s_bike_model_index.
static u32 s_sport_bike_roms[10] = {
    0xB00B7900, 0xB00BCDC0, 0xB00C21C0, 0xB00C72C0, 0xB00CCA40,
    0xB00D1B40, 0xB00D6FC0, 0xB00DC640, 0xB00E18C0, 0xB00E8240,
};
static u32 s_sport_bike_rom_ends[10] = {
    0xB00BCDC0, 0xB00C21C0, 0xB00C72C0, 0xB00CCA40, 0xB00D1B40,
    0xB00D6FC0, 0xB00DC640, 0xB00E18C0, 0xB00E8240, 0xB00EF140,
};
static u32 s_cop_bike_roms[10] = {
    0xB00EF140, 0xB00F5680, 0xB00FD2C0, 0xB0104F00, 0xB010CFC0,
    0xB00FD2C0, 0xB00EF140, 0xB00F5680, 0xB00FD2C0, 0xB00FD2C0,
};
static u32 s_cop_bike_rom_ends[10] = {
    0xB00F5680, 0xB00FD2C0, 0xB0104F00, 0xB010CFC0, 0xB01156C0,
    0xB0104F00, 0xB00F5680, 0xB00FD2C0, 0xB0104F00, 0xB0104F00,
};
static u32 s_special_bike_roms[3] = {0xB01156C0, 0xB011AF80, 0xB0122580};
static u32 s_special_bike_rom_ends[3] = {0xB011AF80, 0xB0122580, 0xB012A540};
static u32 s_cruiser_bike_roms[11] = {
    0xB012A540, 0xB012F980, 0xB0134E00, 0xB013A2C0, 0xB013F940,
    0xB01448C0, 0xB0149880, 0xB014E8C0, 0xB0153740, 0xB01586C0,
    0xB015D280,
};
static u32 s_cruiser_bike_rom_ends[11] = {
    0xB012F980, 0xB0134E00, 0xB013A2C0, 0xB013F940, 0xB01448C0,
    0xB0149880, 0xB014E8C0, 0xB0153740, 0xB01586C0, 0xB015D280,
    (u32)&g_rider_anims_rom,
};

SkinRef g_skins[45] = {
    // is_male, texture_set
    // SKIN_SPORT_MALE_FIRST
    {1, 0}, {1, 1}, {1, 2}, {1, 3}, {1, 4},
    {1, 5}, {1, 6}, {1, 7}, {1, 41}, {1, 42},
    // SKIN_SPORT_FEMALE_FIRST
    {0, 33}, {0, 34}, {0, 35}, {0, 36}, {0, 37},
    {0, 38}, {0, 39}, {0, 40}, {0, 8}, {0, 45},
    // SKIN_CRUISER_MALE_FIRST
    {1, 9}, {1, 10}, {1, 11}, {1, 12}, {1, 13},
    {1, 14}, {1, 15}, {1, 16}, {1, 17}, {1, 46},
    // SKIN_CRUISER_FEMALE_FIRST
    {0, 18}, {0, 19}, {0, 20}, {0, 21}, {0, 22},
    {0, 23}, {0, 24}, {0, 25}, {0, 26}, {0, 27},
    // SKIN_COP_FIRST
    {1, 28}, {1, 29}, {0, 30}, {0, 31}, {0, 32},
};

// By skin: which of the two sport riders the menus show (the cruiser ones have one each).
static u16 s_skin_menu_models[45] = {
    1, 0, 0, 1, 1, 1, 0, 0, 0, 1,    // SKIN_SPORT_MALE_FIRST
    0, 1, 1, 0, 0, 0, 0, 1, 0, 0,    // SKIN_SPORT_FEMALE_FIRST
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1,    // SKIN_CRUISER_MALE_FIRST
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,    // SKIN_CRUISER_FEMALE_FIRST
    0, 0, 0, 0, 0,                   // SKIN_COP_FIRST
};

static s32 s_decal_model_count = 0;
static s32 s_unused_800A173C = 0;
static s32 s_weapon_model_count = 0;    // then the speedometer's
static s32 s_unused_800A1744 = 0;
static s32 s_unused_800A1748 = 0;

// By Bike.kind: which model of its range.
static s32 s_bike_model_index[BIKE_KIND_COUNT + 1] = {
    4, 5, 6, 7, 1, 2, 0, 3, 8, 9, 8, 9,     // BIKE_KIND_SPORT_FIRST
    7, 4, 0, 8, 5, 6, 1, 3, 2, 9, 10, 10,   // BIKE_KIND_CRUISER_FIRST
    0, 1, 2,                                // BIKE_KIND_SPECIAL_FIRST
    4, 2, 1, 3, 0,                          // BIKE_KIND_POLICE_FIRST
    0,
};

// The last textures (in s_skin_textures) loaded for each player's rider in the menus, -1: none.
static s16 s_menu_textures[4][4] = {
    {-1, -1, -1, -1},
    {-1, -1, -1, -1},
    {-1, -1, -1, -1},
    {-1, -1, -1, -1},
};
static s32 s_menu_texture_next = 0;
s32 g_skin_count = 0;
static s32 s_menu_model_load_delay = 0;     // frames
static s32 s_menu_model_free_delay = 5;

SpawnPoint *g_spawn_points = NULL;
s32 g_spawn_point_count = 0;

// The files of the bikes in the race, and the models in them.
static ModelObj *s_sport_bike_files[14];
static ModelObj *s_cruiser_bike_files[14];
static ModelObj *s_special_bike_files[14];
static ModelObj *s_cop_bike_files[14];
static NodeSet s_sport_bike_lods[14];
static NodeSet s_cruiser_bike_lods[14];
static NodeSet s_special_bike_lods[14];
static NodeSet s_cop_bike_lods[14];

static SkinFile *s_skin_file_hdr;
static TexEnt s_skin_textures[272];
static void *s_skin_models[18];     // the riders' bodies

ModelObj *g_decal_model_file;
ModelObj *g_decal_models[10];
ModelObj *g_weapon_models[288];
static ModelObj *s_speedometer_models[2];   // dial, needle
Node *g_speedometer_dial;
Node *g_speedometer_needle;

void RR_mathInit(void) {
    RR_atanTableInit();
}

void RR_instAddBike(Bike *o, s32 arg1, u32 kind) {
    Inst *inst = NULL;
    s32 m = s_bike_model_index[kind];
    s32 i;

    if (kind < BIKE_KIND_SPORT_END) {
        if (s_sport_bike_files[m] == NULL) {
            RR_loadAlloc(&s_sport_bike_files[m], HEAP_GENERAL, s_sport_bike_rom_ends[m] - s_sport_bike_roms[m],
                          s_sport_bike_roms[m]);
            RR_lodBundleLoad(s_sport_bike_files[m], NULL, 0, s_sport_bike_lods[m].p);
        }
        inst = RR_instAlloc();
        inst->type = INST_TYPE_BIKE;
        inst->owner.bike = o;
        for (i = 0; i < 3; i++) {
            inst->lods[i] = RR_nodeListBuildB(s_sport_bike_lods[m].p[i]);
        }
        inst->model = inst->lods[0];
        inst->index = arg1;
        RR_instListAppend(&g_bike_insts, inst);
    } else if (kind < BIKE_KIND_CRUISER_END) {
        if (s_cruiser_bike_files[m] == NULL) {
            RR_loadAlloc(&s_cruiser_bike_files[m], HEAP_GENERAL, s_cruiser_bike_rom_ends[m] - s_cruiser_bike_roms[m],
                          s_cruiser_bike_roms[m]);
            RR_lodBundleLoad(s_cruiser_bike_files[m], NULL, 0, s_cruiser_bike_lods[m].p);
        }
        inst = RR_instAlloc();
        inst->type = INST_TYPE_BIKE;
        inst->owner.bike = o;
        for (i = 0; i < 3; i++) {
            inst->lods[i] = RR_nodeListBuildB(s_cruiser_bike_lods[m].p[i]);
        }
        inst->model = inst->lods[0];
        inst->index = arg1;
        RR_instListAppend(&g_bike_insts, inst);
    } else if (kind < BIKE_KIND_SPECIAL_END) {
        if (s_special_bike_files[m] == NULL) {
            RR_loadAlloc(&s_special_bike_files[m], HEAP_GENERAL, s_special_bike_rom_ends[m] - s_special_bike_roms[m],
                          s_special_bike_roms[m]);
            RR_lodBundleLoad(s_special_bike_files[m], NULL, 0, s_special_bike_lods[m].p);
        }
        inst = RR_instAlloc();
        inst->type = INST_TYPE_BIKE;
        inst->owner.bike = o;
        for (i = 0; i < 3; i++) {
            inst->lods[i] = RR_nodeListBuildB(s_special_bike_lods[m].p[i]);
        }
        inst->model = inst->lods[0];
        inst->index = arg1;
        RR_instListAppend(&g_bike_insts, inst);
    } else if (kind < 37) {
        if (s_cop_bike_files[m] == NULL) {
            RR_loadAlloc(&s_cop_bike_files[m], HEAP_GENERAL, s_cop_bike_rom_ends[m] - s_cop_bike_roms[m],
                          s_cop_bike_roms[m]);
            RR_lodBundleLoad(s_cop_bike_files[m], NULL, 0, s_cop_bike_lods[m].p);
        }
        inst = RR_instAlloc();
        inst->type = INST_TYPE_BIKE;
        inst->owner.bike = o;
        for (i = 0; i < 3; i++) {
            inst->lods[i] = RR_nodeListBuildB(s_cop_bike_lods[m].p[i]);
        }
        inst->model = inst->lods[0];
        inst->index = arg1;
        RR_instListAppend(&g_bike_insts, inst);
    }
    o->inst = inst;
    RR_instBuildLists(inst, g_bike_insts);
}

u32 RR_skinPickUnused(u32 n, s32 slot) {
    u32 mask = 0;
    u32 i;
    u32 start;

    if (g_racers[slot].is_cpu == 0) {
        return n;
    }
    for (i = 0; i < g_noncop_count; i++) {
        if (g_racers[i].is_cpu == 0 && g_racers[i].skin == n) {
            mask |= 1 << n;
        }
    }
    if (mask == 0) {
        return n;
    }
    if (n < SKIN_SPORT_FEMALE_FIRST) {
        start = SKIN_SPORT_MALE_FIRST;
    } else if (n < SKIN_CRUISER_MALE_FIRST) {
        start = SKIN_SPORT_FEMALE_FIRST;
    } else if (n < SKIN_CRUISER_FEMALE_FIRST) {
        start = SKIN_CRUISER_MALE_FIRST;
    } else if (n < SKIN_COP_FIRST) {
        start = SKIN_CRUISER_FEMALE_FIRST;
    } else {
        return n;
    }
    for (i = start; i < start + 10; i++) {
        if (!(mask & (1 << i))) {
            return i;
        }
    }
    return n;
}

void RR_instAddRider(Rider *o, s32 arg1, s32 a2, u32 kind) {
    Inst *inst;
    s32 i;
    s32 idx;
    Node *n;
    s32 skin;

    inst = RR_instAlloc();
    inst->type = INST_TYPE_RIDER;
    inst->owner.rider = o;
    skin = RR_skinPickUnused(a2, arg1);
    for (i = 0; i < 3; i++) {
        if (kind < BIKE_KIND_SPORT_END) {
            o->kind = RIDER_KIND_SPORT;
            if (g_skins[skin].is_male == 0) {
                inst->lods[i] = RR_nodeListBuild(s_skin_models[3 + i]);
            } else {
                inst->lods[i] = RR_nodeListBuild(s_skin_models[i]);
            }
        } else if (kind < BIKE_KIND_CRUISER_END) {
            o->kind = RIDER_KIND_CRUISER;
            if (g_skins[skin].is_male == 0) {
                inst->lods[i] = RR_nodeListBuild(s_skin_models[9 + i]);
            } else {
                inst->lods[i] = RR_nodeListBuild(s_skin_models[6 + i]);
            }
        } else if (kind < BIKE_KIND_SPECIAL_END) {
            o->kind = RIDER_KIND_SPORT;
            if (g_skins[skin].is_male == 0) {
                inst->lods[i] = RR_nodeListBuild(s_skin_models[3 + i]);
            } else {
                inst->lods[i] = RR_nodeListBuild(s_skin_models[i]);
            }
        } else if (kind < 28) {
            o->kind = RIDER_KIND_CRUISER;
            if (g_skins[skin].is_male == 0) {
                inst->lods[i] = RR_nodeListBuild(s_skin_models[9 + i]);
            } else {
                inst->lods[i] = RR_nodeListBuild(s_skin_models[6 + i]);
            }
        } else if (kind < 30) {
            o->kind = RIDER_KIND_SPORT;
            if (g_skins[skin].is_male == 0) {
                inst->lods[i] = RR_nodeListBuild(s_skin_models[3 + i]);
            } else {
                inst->lods[i] = RR_nodeListBuild(s_skin_models[i]);
            }
        } else if (kind < 31) {
            o->kind = RIDER_KIND_CRUISER;
            if (g_skins[skin].is_male == 0) {
                inst->lods[i] = RR_nodeListBuild(s_skin_models[9 + i]);
            } else {
                inst->lods[i] = RR_nodeListBuild(s_skin_models[6 + i]);
            }
        } else {
            o->kind = RIDER_KIND_SPORT;
            if (g_skins[skin].is_male == 0) {
                inst->lods[i] = RR_nodeListBuild(s_skin_models[3 + i]);
            } else {
                inst->lods[i] = RR_nodeListBuild(s_skin_models[i]);
            }
        }
        for (n = inst->lods[i]; n != NULL; n = RR_nodeFollow(n, n->next)) {
            if (i <= 0) {
                if (n->next == 0) {
                    idx = g_skins[skin].texture_set * 4 + 1;
                } else {
                    idx = g_skins[skin].texture_set * 4;
                }
            } else if (i < 3) {
                idx = g_skins[skin].texture_set * 4 + 2;
            } else {
                idx = g_skins[skin].texture_set * 4 + 3;
            }
            if (s_skin_textures[idx].ptr == NULL) {
                RR_loadAlloc(&s_skin_textures[idx], HEAP_GENERAL, s_skin_textures[idx].size * 8,
                              s_skin_textures[idx].off * 32 + (u32)&g_skins_rom);
            }
            n->texture = s_skin_textures[idx].ptr;
        }
    }
    if (g_controller_buttons[0] & CONTROLLER_BUTTON_R) {
        inst->model = inst->lods[1];
    } else {
        inst->model = inst->lods[0];
    }
    inst->index = arg1;
    RR_instListAppend(&g_rider_insts, inst);
    o->inst = inst;
    RR_instBuildLists(inst, g_rider_insts);
}

s32 RR_instAddMenuBike(Bike *o, s32 arg1, u32 kind) {
    s32 i;
    s32 v;
    s32 idx;
    Inst *inst;

    for (i = 0; i < 36; i++) {
        v = s_bike_model_index[i];
        if (i < BIKE_KIND_SPORT_END) {
        } else if (i < BIKE_KIND_CRUISER_END) {
            v += 10;
        } else if (i < BIKE_KIND_SPECIAL_END) {
            v += 20;
        } else if (i < 37) {
            v += 23;
        }
        RR_modelIndex(MODEL_GROUP_VEHICLES, v + 45);
    }
    v = s_bike_model_index[kind];
    if (kind < BIKE_KIND_SPORT_END) {
    } else if (kind < BIKE_KIND_CRUISER_END) {
        v += 10;
    } else if (kind < BIKE_KIND_SPECIAL_END) {
        v += 20;
    } else if (kind < 37) {
        v += 23;
    }
    idx = RR_modelIndex(MODEL_GROUP_VEHICLES, v + 45);
    if (g_models[idx].ptr == NULL) {
        RR_loadAlloc(&g_models[idx], HEAP_MODELS, g_models[idx].size, g_models[idx].rom);
    }
    g_models[idx].time = g_frame_count + 4;
    inst = RR_instAlloc();
    inst->type = INST_TYPE_BIKE;
    inst->owner.bike = o;
    inst->model = inst->lods[0] =
        RR_nodeListBuild((ModelObj *)((u8 *)g_models[idx].ptr + g_models[idx].ptr->tree * 8));
    inst->index = kind;
    RR_instListAppend(&g_bike_insts, inst);
    return 1;
}

void RR_instAddMenuRider(Rider *o, s32 arg1, s32 skin, u32 kind) {
    Inst *inst;
    Node *n;
    s32 idx;
    s32 i;
    s32 j;
    s32 off;

    inst = RR_instAlloc();
    off = 0;
    inst->type = INST_TYPE_RIDER;
    inst->owner.rider = o;
    if (kind < BIKE_KIND_SPORT_END) {
        o->kind = RIDER_KIND_SPORT;
        off = (g_skins[skin].is_male == 0) * 2;
        if (s_skin_menu_models[skin] == 0) {
            off++;
        }
    } else if (kind < BIKE_KIND_CRUISER_END) {
        o->kind = RIDER_KIND_CRUISER;
        if (g_skins[skin].is_male == 0) {
            off = 5;
        } else {
            off = 4;
        }
    } else if (kind < BIKE_KIND_SPECIAL_END) {
        o->kind = RIDER_KIND_SPORT;
        off = (g_skins[skin].is_male == 0) * 2;
        if (s_skin_menu_models[skin] == 0) {
            off++;
        }
    } else if (kind < 28) {
        o->kind = RIDER_KIND_CRUISER;
        if (g_skins[skin].is_male == 0) {
            off = 5;
        } else {
            off = 4;
        }
    } else if (kind < 30) {
        o->kind = RIDER_KIND_SPORT;
        off = (g_skins[skin].is_male == 0) * 2;
        if (s_skin_menu_models[skin] == 0) {
            off++;
        }
    } else if (kind < 31) {
        o->kind = RIDER_KIND_CRUISER;
        if (g_skins[skin].is_male == 0) {
            off = 5;
        } else {
            off = 4;
        }
    } else if (kind < BIKE_KIND_COUNT) {
        o->kind = RIDER_KIND_SPORT;
        off = (g_skins[skin].is_male == 0) * 2;
        if (s_skin_menu_models[skin] == 0) {
            off++;
        }
    }
    idx = RR_modelIndex(MODEL_GROUP_VEHICLES, off + 0x49);
    if (g_models[idx].ptr == NULL) {
        RR_loadAlloc(&g_models[idx], HEAP_MODELS, g_models[idx].size, g_models[idx].rom);
    }
    n = inst->lods[0] =
        RR_nodeListBuild((ModelObj *)((u8 *)g_models[idx].ptr + g_models[idx].ptr->tree * 8));
    for (; n != NULL; n = RR_nodeFollow(n, n->next)) {
        if (n->type == NODE_TYPE_POLYSET) {
            if (n->next == 0) {
                idx = g_skins[skin].texture_set * 4 + 1;
            } else {
                idx = g_skins[skin].texture_set * 4;
            }
            if (s_skin_textures[idx].ptr == NULL) {
                RR_loadAlloc(&s_skin_textures[idx], HEAP_GENERAL, s_skin_textures[idx].size * 8,
                              s_skin_textures[idx].off * 32 + (u32)&g_skins_rom);
                s_menu_textures[arg1][s_menu_texture_next % 4] = idx;
                for (i = 0; i < 4; i++) {
                    if (i != arg1) {
                        for (j = 0; j < 4; j++) {
                            if (s_menu_textures[arg1][(s_menu_texture_next + j) % 4] == s_menu_textures[i][(s_menu_texture_next + j) % 4]) {
                                s_menu_textures[arg1][(s_menu_texture_next + j) % 4] = -1;
                            }
                        }
                    }
                }
                s_menu_texture_next++;
                if (s_menu_textures[arg1][s_menu_texture_next % 4] != -1) {
                    if (s_skin_textures[s_menu_textures[arg1][s_menu_texture_next % 4]].ptr != NULL) {
                        RR_heapFree(HEAP_GENERAL, s_skin_textures[s_menu_textures[arg1][s_menu_texture_next % 4]].ptr);
                        s_skin_textures[s_menu_textures[arg1][s_menu_texture_next % 4]].ptr = NULL;
                    }
                    s_menu_textures[arg1][s_menu_texture_next % 4] = -1;
                }
            }
            n->texture = s_skin_textures[idx].ptr;
        }
    }
    inst->model = inst->lods[0];
    inst->index = arg1;
    RR_instListAppend(&g_rider_insts, inst);
}

void RR_instAddProp(Prop *o, s32 arg1) {
    s32 r;
    Inst *inst;
    Node *n;
    s32 idx;

    r = RR_randI(g_skin_count - SKIN_PEDESTRIAN_FIRST) + SKIN_PEDESTRIAN_FIRST;
    inst = RR_instAlloc();
    inst->type = INST_TYPE_PROP;
    inst->owner.prop = o;
    inst->lods[0] = RR_nodeListBuild(s_skin_models[12]);
    inst->lods[1] = RR_nodeListBuild(s_skin_models[14]);
    for (n = inst->lods[0]; n != NULL; n = RR_nodeFollow(n, n->next)) {
        idx = r * 4 | 1;
        if (s_skin_textures[idx].ptr == NULL) {
            RR_loadAlloc(&s_skin_textures[idx], HEAP_GENERAL, s_skin_textures[idx].size * 8,
                          s_skin_textures[idx].off * 32 + (u32)&g_skins_rom);
        }
        n->texture = s_skin_textures[idx].ptr;
    }
    for (n = inst->lods[1]; n != NULL; n = RR_nodeFollow(n, n->next)) {
        idx = r * 4 | 2;
        if (s_skin_textures[idx].ptr == NULL) {
            RR_loadAlloc(&s_skin_textures[idx], HEAP_GENERAL, s_skin_textures[idx].size * 8,
                          s_skin_textures[idx].off * 32 + (u32)&g_skins_rom);
        }
        n->texture = s_skin_textures[idx].ptr;
    }
    inst->model = inst->lods[0];
    inst->index = o->number;
    RR_instListAppend(&g_prop_insts, inst);
    RR_instBuildLists(inst, g_prop_insts);
}

void RR_instAddTraffic(Traffic *o, s32 arg1) {
    u32 id;
    Inst *inst;
    DfEnt *d;
    DfSub *s;
    f32 k;
    f32 z;
    s32 idx;

    if (arg1 == TRAFFIC_KIND_POLICE_CAR) {
        id = ROAD_OBJECT_POLICE_CAR;
    } else {
        id = RR_randI(44);
        if (id == ROAD_OBJECT_POLICE_CAR) {
            id = 244 - RR_randI(6);
        }
        if (id < 42) {
            id += ROAD_OBJECT_VEHICLE_FIRST;
        } else {
            id += 251;
        }
    }
    if (id < 226) {
        o->kind = TRAFFIC_KIND_CAR;
    } else if (id < 228) {
        o->kind = TRAFFIC_KIND_PICKUP;
    } else if (id < 235) {
        o->kind = TRAFFIC_KIND_CAR;
    } else if (id < 238) {
        o->kind = TRAFFIC_KIND_PICKUP;
    } else if (id < ROAD_OBJECT_POLICE_CAR) {
        o->kind = TRAFFIC_KIND_CAR;
    } else if (id < 246) {
        o->kind = TRAFFIC_KIND_POLICE_CAR;
    } else if (id < ROAD_OBJECT_AMBULANCE) {
        o->kind = TRAFFIC_KIND_PICKUP;
    } else if (id < 249) {
        id = ROAD_OBJECT_AMBULANCE;
        o->kind = TRAFFIC_KIND_AMBULANCE;
    } else if (id < 251) {
        o->kind = TRAFFIC_KIND_PICKUP;
    } else if (id < ROAD_OBJECT_TRUCK_FIRST) {
        o->kind = TRAFFIC_KIND_CAR;
    } else if (id < 258) {
        o->kind = TRAFFIC_KIND_TRUCK;
    } else {
        o->kind = TRAFFIC_KIND_CAR;
    }
    inst = RR_instAlloc();
    inst->type = INST_TYPE_TRAFFIC;
    inst->owner.traffic = o;
    d = g_road_object_defs[id];
    s = &d->sub;
    k = 0.01f;
    o->height = s->height * k;
    o->width = s->depth * k;
    z = s->width * k;
    o->length = z;
    o->wheelbase = z * 0.666f;
    idx = RR_modelIndex(d->model_group, d->model);
    if (g_models[idx].ptr == NULL) {
        RR_loadAlloc(&g_models[idx], HEAP_MODELS, g_models[idx].size, g_models[idx].rom);
    }
    g_models[idx].time = g_frame_count + 400000000;
    inst->model = inst->lods[0] =
        RR_nodeListBuild((ModelObj *)((u8 *)g_models[idx].ptr + g_models[idx].ptr->tree * 8));
    inst->index = idx;
    RR_instListAppend(&g_traffic_insts, inst);
    RR_instBuildLists(inst, g_traffic_insts);
}

void RR_instAddSign(Link *o, s32 arg1) {
    Inst *inst;
    s32 id;
    DfEnt *d;
    s32 idx;

    inst = RR_instAlloc();
    inst->type = INST_TYPE_SIGN;
    inst->owner.link = o;
    if (arg1 == SIGN_KIND_SIDE_ROAD) {
        id = ROAD_OBJECT_SIDE_ROAD_SIGN;
    } else if (arg1 == SIGN_KIND_START) {
        id = ROAD_OBJECT_START_SIGN;
    } else {
        id = ROAD_OBJECT_FINISH_SIGN;
    }
    d = g_road_object_defs[id];
    inst->index = id;
    idx = RR_modelIndex(d->model_group, d->model);
    if (g_models[idx].ptr == NULL) {
        RR_loadAlloc(&g_models[idx], HEAP_MODELS, g_models[idx].size, g_models[idx].rom);
    }
    g_models[idx].time = g_frame_count + 400000000;
    inst->model = inst->lods[0] =
        RR_nodeListBuild((ModelObj *)((u8 *)g_models[idx].ptr + g_models[idx].ptr->tree * 8));
    RR_instListAppend(&g_object_insts, inst);
}

void RR_instAddPickup(Link *o, SpawnPoint *p) {
    Inst *inst;
    Node *n;

    inst = RR_instAlloc();
    inst->type = INST_TYPE_PICKUP;
    inst->owner.link = o;
    inst->index = (u32)p->kind;
    inst->owner.link->pos.x = p->pos.x;
    inst->owner.link->pos.y = p->pos.y;
    inst->owner.link->pos.z = p->pos.z;
    n = RR_nodeAlloc();
    inst->lods[0] = n;
    n->type = NODE_TYPE_ENTITY;
    inst->lods[0]->xform = RR_heapAlloc(HEAP_GENERAL, sizeof(Xform));
    inst->model = inst->lods[0];
    RR_instListAppend(&g_object_insts, inst);
}

void RR_instAddMenuMap(void) {
    s32 i;
    Inst *inst;
    s32 idx;

    if (s_menu_model_load_delay < 5) {
        s_menu_model_load_delay++;
    } else {
        s_menu_model_load_delay = 0;
        for (i = 0; i < 0x300; i++) {
            if (g_models[i].ptr != NULL) {
                RR_heapFree(HEAP_MODELS, g_models[i].ptr);
                g_models[i].ptr = NULL;
            }
        }
        inst = RR_instAlloc();
        inst->type = INST_TYPE_SIGN;
        inst->owner.link = NULL;
        idx = RR_modelIndex(MODEL_GROUP_VEHICLES, 0x4F);
        if (g_models[idx].ptr == NULL) {
            RR_loadAlloc(&g_models[idx], HEAP_MODELS, g_models[idx].size, g_models[idx].rom);
        }
        g_models[idx].time = g_frame_count + 400000000;
        inst->model = inst->lods[0] =
            RR_nodeListBuild((ModelObj *)((u8 *)g_models[idx].ptr + g_models[idx].ptr->tree * 8));
        RR_instListAppend(&g_object_insts, inst);
    }
}

void RR_instAddTrophy(void) {
    Inst *inst;
    s32 idx;

    inst = RR_instAlloc();
    inst->type = INST_TYPE_SIGN;
    inst->owner.link = NULL;
    idx = RR_modelIndex(MODEL_GROUP_VEHICLES, 0x50);
    if (g_models[idx].ptr == NULL) {
        RR_loadAlloc(&g_models[idx], HEAP_MODELS, g_models[idx].size, g_models[idx].rom);
    }
    g_models[idx].time = g_frame_count + 400000000;
    inst->model = inst->lods[0] =
        RR_nodeListBuild((ModelObj *)((u8 *)g_models[idx].ptr + g_models[idx].ptr->tree * 8));
    RR_instListAppend(&g_object_insts, inst);
}

void RR_instAddMoney(void) {
    Inst *inst;
    s32 idx;

    inst = RR_instAlloc();
    inst->type = INST_TYPE_SIGN;
    inst->owner.link = NULL;
    idx = RR_modelIndex(MODEL_GROUP_VEHICLES, 0x51);
    if (g_models[idx].ptr == NULL) {
        RR_loadAlloc(&g_models[idx], HEAP_MODELS, g_models[idx].size, g_models[idx].rom);
    }
    g_models[idx].time = g_frame_count + 400000000;
    inst->model = inst->lods[0] =
        RR_nodeListBuild((ModelObj *)((u8 *)g_models[idx].ptr + g_models[idx].ptr->tree * 8));
    RR_instListAppend(&g_object_insts, inst);
}

s32 RR_menuMapFree(void) {
    s32 idx;
    s32 n;

    idx = RR_modelIndex(MODEL_GROUP_VEHICLES, 0x4F);
    if (g_models[idx].ptr != NULL) {
        n = s_menu_model_free_delay;
        if (n == 0) {
            RR_heapFree(HEAP_MODELS, g_models[idx].ptr);
            g_models[idx].ptr = NULL;
            if (g_object_insts != NULL) {
                RR_instListFree(g_object_insts);
                g_object_insts = NULL;
            }
            n = 10;
            s_menu_model_free_delay = n;
        } else {
            s_menu_model_free_delay = n - 1;
            return 0;
        }
    }
    return 1;
}

void RR_shadowModelsInit(void) {
    s32 i;

    for (i = 0; i < 14; i++) {
        g_bike_shadows[i] = RR_nodeListBuild(g_decal_models[1]);
    }
    for (i = 0; i < 14; i++) {
        g_rider_shadows[i] = RR_nodeListBuild(g_decal_models[2]);
    }
}

void RR_spawnPointsInit(void) {
    SpawnList *p = g_spawn_list;
    s32 *count = &p->count;

    g_spawn_point_count = *count;
    g_spawn_points = p->points;
}

void RR_modelsInit(void) {
    s32 i;

    RR_animBundleLoad(g_rider_anim_file, NULL, 0);
    RR_boneAnimBundleLoad(g_weapon_anim_file, NULL, 0);
    for (i = 0; i < 12; i++) {
        s_sport_bike_files[i] = NULL;
    }
    for (i = 0; i < 12; i++) {
        s_cruiser_bike_files[i] = NULL;
    }
    for (i = 0; i < 10; i++) {
        s_cop_bike_files[i] = NULL;
    }
    for (i = 0; i < 3; i++) {
        s_special_bike_files[i] = NULL;
    }
    RR_skinFileInit();
    RR_objectBundleLoad(g_decal_model_file, NULL, 0, g_decal_models, &s_decal_model_count);
    RR_shadowModelsInit();
    RR_objectBundleLoad(g_weapon_model_file, NULL, 0, g_weapon_models, &s_weapon_model_count);
    RR_objectBundleLoad(g_speedometer_file, NULL, 0, s_speedometer_models, &s_weapon_model_count);
    g_speedometer_dial = RR_nodeListBuild(s_speedometer_models[0]);
    g_speedometer_needle = RR_nodeListBuild(s_speedometer_models[1]);
    RR_roadObjectDefsLoad();
    RR_spawnPointsInit();
}

void RR_instsFreeAll(void) {
    Inst *p;
    s32 i;
    s32 j;

    RR_hudReset();
    if (g_rider_insts != NULL) {
        for (p = g_rider_insts; p != NULL; p = p->next) {
            if (p->owner.rider->weapon_node != NULL) {
                RR_nodeRemoveList(p->owner.rider->weapon_node);
                p->owner.rider->weapon_node = NULL;
            }
        }
        RR_instListFree(g_rider_insts);
        g_rider_insts = NULL;
    }
    if (g_bike_insts != NULL) {
        RR_instListFree(g_bike_insts);
        g_bike_insts = NULL;
    }
    if (g_prop_insts != NULL) {
        RR_instListFree(g_prop_insts);
        g_prop_insts = NULL;
    }
    if (g_traffic_insts != NULL) {
        RR_instListFree(g_traffic_insts);
        g_traffic_insts = NULL;
    }
    if (g_object_insts != NULL) {
        RR_instListFree(g_object_insts);
        g_object_insts = NULL;
    }
    RR_particlePoolInit();
    RR_emitterPoolInit();
    g_emitters = NULL;
    for (i = 0; i < 14; i++) {
        if (s_sport_bike_files[i] != NULL) {
            RR_heapFree(HEAP_GENERAL, s_sport_bike_files[i]);
            s_sport_bike_files[i] = NULL;
        }
        if (s_cruiser_bike_files[i] != NULL) {
            RR_heapFree(HEAP_GENERAL, s_cruiser_bike_files[i]);
            s_cruiser_bike_files[i] = NULL;
        }
        if (s_cop_bike_files[i] != NULL) {
            RR_heapFree(HEAP_GENERAL, s_cop_bike_files[i]);
            s_cop_bike_files[i] = NULL;
        }
        if (s_special_bike_files[i] != NULL) {
            RR_heapFree(HEAP_GENERAL, s_special_bike_files[i]);
            s_special_bike_files[i] = NULL;
        }
    }
    for (i = 0; i < 0x110; i++) {
        if (s_skin_textures[i].ptr != NULL) {
            RR_heapFree(HEAP_GENERAL, s_skin_textures[i].ptr);
            s_skin_textures[i].ptr = NULL;
        }
    }
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            s_menu_textures[i][j] = -1;
        }
    }
}

void RR_skinFileInit(void) {
    SkinFile *h;
    s32 n;
    s32 m;
    s32 i;
    s32 size;
    FileEntry *e;
    FileEntry *f;

    h = g_skin_file;
    n = h->texture_count;
    s_skin_file_hdr = h;
    g_skin_count = n / 4;
    m = h->model_count;
    size = (n + m) * 12 + 16;
    RR_heapFree(HEAP_GENERAL, s_skin_file_hdr);
    RR_loadAlloc(&g_skin_file, HEAP_GENERAL, size, (u32)&g_skins_rom);
    s_skin_file_hdr = g_skin_file;
    e = g_skin_file->e;
    for (i = 0; i < n; i++) {
        s_skin_textures[i].ptr = NULL;
        s_skin_textures[i].off = ((u32)((u8 *)&e[i] - (u8 *)s_skin_file_hdr) + e[i].offset) >> 5;
        s_skin_textures[i].size = s_skin_file_hdr->e[i].size >> 3;
    }
    for (i = 0; i < m; i++) {
        f = &e[n + i];
        RR_loadAlloc(&s_skin_models[i], HEAP_GENERAL, f->size,
                      (u32)((u8 *)f - (u8 *)s_skin_file_hdr) + f->offset + (u32)&g_skins_rom);
    }
    RR_heapFree(HEAP_GENERAL, s_skin_file_hdr);
}
