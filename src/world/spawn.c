// Makes the instances of everything that moves or can be picked up, in the race and in the menus (0x80046730 -
// 0x800483F4), and puts them on the lists g_bike_insts ... g_object_insts. Models and textures are loaded from the ROM
// when they are first needed (g_models, s_skin_textures).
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

// A texture of the skin file.
typedef struct TexEnt {
    void *ptr;              // NULL: not loaded
    u16 off;                // in the file, / 32
    u16 size;               // / 8
} TexEnt;

// A bike's models: near, middle, far.
typedef struct BikeLods {
    ModelObj *p[3];
} BikeLods;

#define BIKE_FILE_MAX 14        // per range of bikes; at most 11 are used
#define SKIN_TEXTURE_MAX 272
#define SKIN_TEXTURES 4         // per skin, see s_skin_textures
#define SKINS_PER_RANGE 10
#define KEEP_LOADED 400000000   // added to CacheEnt.time: so many frames that the model is never dropped

// Index in s_skin_models. Each body has three models: near, middle, far.
enum {
    SKIN_MODEL_SPORT_MALE = 0,
    SKIN_MODEL_SPORT_FEMALE = 3,
    SKIN_MODEL_CRUISER_MALE = 6,
    SKIN_MODEL_CRUISER_FEMALE = 9,
    SKIN_MODEL_PEDESTRIAN = 12,
    SKIN_MODEL_PEDESTRIAN_FAR = 14
};

// Models of MODEL_GROUP_VEHICLES that only the menus show.
enum {
    MENU_MODEL_BIKE_FIRST = 45,         // sport bikes, then those of the other ranges:
    MENU_MODEL_BIKE_CRUISER = 10,       // added to MENU_MODEL_BIKE_FIRST
    MENU_MODEL_BIKE_SPECIAL = 20,
    MENU_MODEL_BIKE_POLICE = 23,
    MENU_MODEL_RIDER_FIRST = 0x49,      // 2 sport men, 2 sport women, cruiser man, cruiser woman
    MENU_MODEL_MAP = 0x4F,
    MENU_MODEL_TROPHY = 0x50,
    MENU_MODEL_MONEY = 0x51
};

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

static s32 s_decal_model_count = 0;     // UNUSED: RR_objectBundleLoad fills it in, never read
static s32 s_unused_800A173C = 0;       // UNUSED: nothing uses it
static s32 s_weapon_model_count = 0;    // UNUSED: the same; then the speedometer's, never read
static s32 s_unused_800A1744 = 0;       // UNUSED: nothing uses it
static s32 s_unused_800A1748 = 0;       // UNUSED: nothing uses it

// By Bike.kind: which model of its range.
static s32 s_bike_model_index[BIKE_KIND_COUNT + 1] = {
    4, 5, 6, 7, 1, 2, 0, 3, 8, 9, 8, 9,     // BIKE_KIND_SPORT_FIRST
    7, 4, 0, 8, 5, 6, 1, 3, 2, 9, 10, 10,   // BIKE_KIND_CRUISER_FIRST
    0, 1, 2,                                // BIKE_KIND_SPECIAL_FIRST
    4, 2, 1, 3, 0,                          // BIKE_KIND_POLICE_FIRST
    0,
};

// The last textures (in s_skin_textures) loaded for each player's rider in the menus, -1: none.
static s16 s_menu_textures[MAX_PLAYERS][4] = {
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
static ModelObj *s_sport_bike_files[BIKE_FILE_MAX];
static ModelObj *s_cruiser_bike_files[BIKE_FILE_MAX];
static ModelObj *s_special_bike_files[BIKE_FILE_MAX];
static ModelObj *s_cop_bike_files[BIKE_FILE_MAX];
static BikeLods s_sport_bike_lods[BIKE_FILE_MAX];
static BikeLods s_cruiser_bike_lods[BIKE_FILE_MAX];
static BikeLods s_special_bike_lods[BIKE_FILE_MAX];
static BikeLods s_cop_bike_lods[BIKE_FILE_MAX];

static SkinFile *s_skin_file_hdr;

// Four per skin: 0 and 1 for the near model (1: its last part), 2 for the others, 3 is never used.
static TexEnt s_skin_textures[SKIN_TEXTURE_MAX];
static void *s_skin_models[18];     // the riders' bodies

ModelObj *g_decal_model_file;
ModelObj *g_decal_models[10];
ModelObj *g_weapon_models[288];
static ModelObj *s_speedometer_models[2];   // dial, needle
Node *g_speedometer_dial;
Node *g_speedometer_needle;

// Fills the table of angles that RR_atan2Fast looks in. Called once at start-up.
void RR_mathInit(void) {
    RR_atanTableInit();
}

// Adds a racer's bike to the race: the instance that shows it, with three models (near, middle, far). kind (BIKE_KIND_)
// says which range of bikes and which of its models.
// The four ranges (sport, cruiser, special, police) do the same with tables of their own: if this is the first bike of
// that model, load its file from the ROM and find the three models in it; then make an instance with node lists of its
// own, put it at the end of g_bike_insts and tie it to the bike. RR_instBuildLists makes its display lists, or shares
// those of another bike of the same model.
void RR_instAddBike(Bike *bike, s32 racer, u32 kind) {
    Inst *inst = NULL;
    s32 model = s_bike_model_index[kind];
    s32 i;

    if (kind < BIKE_KIND_SPORT_END) {
        if (s_sport_bike_files[model] == NULL) {
            RR_loadAlloc(&s_sport_bike_files[model], HEAP_GENERAL,
                         s_sport_bike_rom_ends[model] - s_sport_bike_roms[model], s_sport_bike_roms[model]);
            RR_lodBundleLoad(s_sport_bike_files[model], NULL, 0, s_sport_bike_lods[model].p);
        }
        inst = RR_instAlloc();
        inst->type = INST_TYPE_BIKE;
        inst->owner.bike = bike;
        for (i = 0; i < 3; i++) {
            inst->lods[i] = RR_nodeListBuildB(s_sport_bike_lods[model].p[i]);
        }
        inst->model = inst->lods[0];
        inst->index = racer;
        RR_instListAppend(&g_bike_insts, inst);
    } else if (kind < BIKE_KIND_CRUISER_END) {
        if (s_cruiser_bike_files[model] == NULL) {
            RR_loadAlloc(&s_cruiser_bike_files[model], HEAP_GENERAL,
                         s_cruiser_bike_rom_ends[model] - s_cruiser_bike_roms[model], s_cruiser_bike_roms[model]);
            RR_lodBundleLoad(s_cruiser_bike_files[model], NULL, 0, s_cruiser_bike_lods[model].p);
        }
        inst = RR_instAlloc();
        inst->type = INST_TYPE_BIKE;
        inst->owner.bike = bike;
        for (i = 0; i < 3; i++) {
            inst->lods[i] = RR_nodeListBuildB(s_cruiser_bike_lods[model].p[i]);
        }
        inst->model = inst->lods[0];
        inst->index = racer;
        RR_instListAppend(&g_bike_insts, inst);
    } else if (kind < BIKE_KIND_SPECIAL_END) {
        if (s_special_bike_files[model] == NULL) {
            RR_loadAlloc(&s_special_bike_files[model], HEAP_GENERAL,
                         s_special_bike_rom_ends[model] - s_special_bike_roms[model], s_special_bike_roms[model]);
            RR_lodBundleLoad(s_special_bike_files[model], NULL, 0, s_special_bike_lods[model].p);
        }
        inst = RR_instAlloc();
        inst->type = INST_TYPE_BIKE;
        inst->owner.bike = bike;
        for (i = 0; i < 3; i++) {
            inst->lods[i] = RR_nodeListBuildB(s_special_bike_lods[model].p[i]);
        }
        inst->model = inst->lods[0];
        inst->index = racer;
        RR_instListAppend(&g_bike_insts, inst);
    } else if (kind < 37) {
        if (s_cop_bike_files[model] == NULL) {
            RR_loadAlloc(&s_cop_bike_files[model], HEAP_GENERAL,
                         s_cop_bike_rom_ends[model] - s_cop_bike_roms[model], s_cop_bike_roms[model]);
            RR_lodBundleLoad(s_cop_bike_files[model], NULL, 0, s_cop_bike_lods[model].p);
        }
        inst = RR_instAlloc();
        inst->type = INST_TYPE_BIKE;
        inst->owner.bike = bike;
        for (i = 0; i < 3; i++) {
            inst->lods[i] = RR_nodeListBuildB(s_cop_bike_lods[model].p[i]);
        }
        inst->model = inst->lods[0];
        inst->index = racer;
        RR_instListAppend(&g_bike_insts, inst);
    }
    bike->inst = inst;
    RR_instBuildLists(inst, g_bike_insts);
}

// The skin for a racer: the wanted one, or for a computer rider whose skin a player wears too, another one of the same
// range of ten (sport or cruiser, men or women). The police's skins are never changed. taken has a bit for each skin
// that is in use; the first one of the range without a bit is returned. See ORIGINAL BUG below.
u32 RR_skinPickUnused(u32 skin, s32 racer) {
    u32 taken = 0;
    u32 i;
    u32 range_start;

    if (g_racers[racer].is_cpu == 0) {
        return skin;
    }
    for (i = 0; i < g_noncop_count; i++) {
        if (g_racers[i].is_cpu == 0 && g_racers[i].skin == skin) {
            // ORIGINAL BUG: only the wanted skin itself is noted, not those of the other players. With two or more
            // players a computer rider can still get the skin of one of them. Probably meant: compare only the range
            // of skins and note g_racers[i].skin for each player.
            taken |= 1 << skin;
        }
    }
    if (taken == 0) {
        return skin;
    }
    if (skin < SKIN_SPORT_FEMALE_FIRST) {
        range_start = SKIN_SPORT_MALE_FIRST;
    } else if (skin < SKIN_CRUISER_MALE_FIRST) {
        range_start = SKIN_SPORT_FEMALE_FIRST;
    } else if (skin < SKIN_CRUISER_FEMALE_FIRST) {
        range_start = SKIN_CRUISER_MALE_FIRST;
    } else if (skin < SKIN_COP_FIRST) {
        range_start = SKIN_CRUISER_FEMALE_FIRST;
    } else {
        return skin;
    }
    for (i = range_start; i < range_start + SKINS_PER_RANGE; i++) {
        // ORIGINAL BUG: skins 32 - 39 don't fit in 32 bits. No effect: the N64 shifts by i & 31, which still gives each
        // skin of a range a bit of its own; in C it is undefined.
        if (!(taken & (1 << i))) {
            return i;
        }
    }
    return skin;
}

// Adds a racer's rider to the race: an instance with three models (near, middle, far) and the textures of his skin, at
// the end of g_rider_insts. The skin may be changed first (RR_skinPickUnused). kind, his bike, decides whether he is a
// sport or a cruiser rider, which sets rider->kind, and with the skin's sex the body.
// Then each node of each model gets a texture of the skin, loaded from the ROM when it is first needed: the near model
// has two (the second for its last part), the others share one. Holding R on the first controller makes it begin with
// the middle model.
void RR_instAddRider(Rider *rider, s32 racer, s32 wanted_skin, u32 kind) {
    Inst *inst;
    s32 i;
    s32 texture;
    Node *node;
    s32 skin;

    inst = RR_instAlloc();
    inst->type = INST_TYPE_RIDER;
    inst->owner.rider = rider;
    skin = RR_skinPickUnused(wanted_skin, racer);
    // The same two choices for each range of bikes; of the police's, the first and the fourth are cruisers.
    for (i = 0; i < 3; i++) {
        if (kind < BIKE_KIND_SPORT_END) {
            rider->kind = RIDER_KIND_SPORT;
            if (g_skins[skin].is_male == 0) {
                inst->lods[i] = RR_nodeListBuild(s_skin_models[SKIN_MODEL_SPORT_FEMALE + i]);
            } else {
                inst->lods[i] = RR_nodeListBuild(s_skin_models[SKIN_MODEL_SPORT_MALE + i]);
            }
        } else if (kind < BIKE_KIND_CRUISER_END) {
            rider->kind = RIDER_KIND_CRUISER;
            if (g_skins[skin].is_male == 0) {
                inst->lods[i] = RR_nodeListBuild(s_skin_models[SKIN_MODEL_CRUISER_FEMALE + i]);
            } else {
                inst->lods[i] = RR_nodeListBuild(s_skin_models[SKIN_MODEL_CRUISER_MALE + i]);
            }
        } else if (kind < BIKE_KIND_SPECIAL_END) {
            rider->kind = RIDER_KIND_SPORT;
            if (g_skins[skin].is_male == 0) {
                inst->lods[i] = RR_nodeListBuild(s_skin_models[SKIN_MODEL_SPORT_FEMALE + i]);
            } else {
                inst->lods[i] = RR_nodeListBuild(s_skin_models[SKIN_MODEL_SPORT_MALE + i]);
            }
        } else if (kind < BIKE_KIND_POLICE_FIRST + 1) {
            rider->kind = RIDER_KIND_CRUISER;
            if (g_skins[skin].is_male == 0) {
                inst->lods[i] = RR_nodeListBuild(s_skin_models[SKIN_MODEL_CRUISER_FEMALE + i]);
            } else {
                inst->lods[i] = RR_nodeListBuild(s_skin_models[SKIN_MODEL_CRUISER_MALE + i]);
            }
        } else if (kind < BIKE_KIND_POLICE_FIRST + 3) {
            rider->kind = RIDER_KIND_SPORT;
            if (g_skins[skin].is_male == 0) {
                inst->lods[i] = RR_nodeListBuild(s_skin_models[SKIN_MODEL_SPORT_FEMALE + i]);
            } else {
                inst->lods[i] = RR_nodeListBuild(s_skin_models[SKIN_MODEL_SPORT_MALE + i]);
            }
        } else if (kind < BIKE_KIND_POLICE_FIRST + 4) {
            rider->kind = RIDER_KIND_CRUISER;
            if (g_skins[skin].is_male == 0) {
                inst->lods[i] = RR_nodeListBuild(s_skin_models[SKIN_MODEL_CRUISER_FEMALE + i]);
            } else {
                inst->lods[i] = RR_nodeListBuild(s_skin_models[SKIN_MODEL_CRUISER_MALE + i]);
            }
        } else {
            rider->kind = RIDER_KIND_SPORT;
            if (g_skins[skin].is_male == 0) {
                inst->lods[i] = RR_nodeListBuild(s_skin_models[SKIN_MODEL_SPORT_FEMALE + i]);
            } else {
                inst->lods[i] = RR_nodeListBuild(s_skin_models[SKIN_MODEL_SPORT_MALE + i]);
            }
        }
        for (node = inst->lods[i]; node != NULL; node = RR_nodeFollow(node, node->next)) {
            if (i <= 0) {
                if (node->next == 0) {
                    texture = g_skins[skin].texture_set * SKIN_TEXTURES + 1;
                } else {
                    texture = g_skins[skin].texture_set * SKIN_TEXTURES;
                }
            } else if (i < 3) {
                texture = g_skins[skin].texture_set * SKIN_TEXTURES + 2;
            } else {                // never: there are only three models
                texture = g_skins[skin].texture_set * SKIN_TEXTURES + 3;
            }
            if (s_skin_textures[texture].ptr == NULL) {
                RR_loadAlloc(&s_skin_textures[texture], HEAP_GENERAL, s_skin_textures[texture].size * 8,
                             s_skin_textures[texture].off * 32 + (u32)&g_skins_rom);
            }
            node->texture = s_skin_textures[texture].ptr;
        }
    }
    if (g_controller_buttons[0] & CONTROLLER_BUTTON_R) {
        inst->model = inst->lods[1];
    } else {
        inst->model = inst->lods[0];
    }
    inst->index = racer;
    RR_instListAppend(&g_rider_insts, inst);
    rider->inst = inst;
    RR_instBuildLists(inst, g_rider_insts);
}

// Adds a bike for a menu, which makes them anew each frame: an instance with one model, the bike's from the vehicle
// models (each range starts at another number there), at the end of g_bike_insts. The model is loaded if it isn't there
// and kept for a few frames more. Always returns 1. See ORIGINAL BUG below.
// UNUSED: unused (callers pass 0 or 3, never read).
s32 RR_instAddMenuBike(Bike *bike, s32 unused, u32 kind) {
    s32 i;
    s32 model;
    s32 index;
    Inst *inst;

    // ORIGINAL BUG: this loop goes to 36, but the table has 33 entries, so it reads three past the end. No effect: what
    // it works out is thrown away. Probably the rest of loading all the models at once; BIKE_KIND_COUNT was meant.
    for (i = 0; i < 36; i++) {
        model = s_bike_model_index[i];
        if (i < BIKE_KIND_SPORT_END) {
        } else if (i < BIKE_KIND_CRUISER_END) {
            model += MENU_MODEL_BIKE_CRUISER;
        } else if (i < BIKE_KIND_SPECIAL_END) {
            model += MENU_MODEL_BIKE_SPECIAL;
        } else if (i < 37) {
            model += MENU_MODEL_BIKE_POLICE;
        }
        RR_modelIndex(MODEL_GROUP_VEHICLES, model + MENU_MODEL_BIKE_FIRST);
    }
    model = s_bike_model_index[kind];
    if (kind < BIKE_KIND_SPORT_END) {
    } else if (kind < BIKE_KIND_CRUISER_END) {
        model += MENU_MODEL_BIKE_CRUISER;
    } else if (kind < BIKE_KIND_SPECIAL_END) {
        model += MENU_MODEL_BIKE_SPECIAL;
    } else if (kind < 37) {
        model += MENU_MODEL_BIKE_POLICE;
    }
    index = RR_modelIndex(MODEL_GROUP_VEHICLES, model + MENU_MODEL_BIKE_FIRST);
    if (g_models[index].ptr == NULL) {
        RR_loadAlloc(&g_models[index], HEAP_MODELS, g_models[index].size, g_models[index].rom);
    }
    g_models[index].time = g_frame_count + 4;
    inst = RR_instAlloc();
    inst->type = INST_TYPE_BIKE;
    inst->owner.bike = bike;
    inst->model = inst->lods[0] =
        RR_nodeListBuild((ModelObj *)((u8 *)g_models[index].ptr + g_models[index].ptr->tree * 8));
    inst->index = kind;
    RR_instListAppend(&g_bike_insts, inst);
    return 1;
}

// Adds a player's rider for a menu, which makes them anew each frame: an instance with one model at the end of
// g_rider_insts. kind, his bike, decides whether he is a sport or a cruiser rider; with the skin's sex, and for sport
// riders s_skin_menu_models, that gives the model, one of six.
// Then the model's parts get the skin's textures. One that isn't in memory is loaded and noted in the player's row of
// s_menu_textures, four entries used in turn, and the oldest one in that row is freed, so that browsing the skins
// doesn't fill the memory. See the two ORIGINAL BUG marks below.
void RR_instAddMenuRider(Rider *rider, s32 racer, s32 skin, u32 kind) {
    Inst *inst;
    Node *node;
    s32 index;
    s32 i;
    s32 j;
    s32 model;

    inst = RR_instAlloc();
    model = 0;
    inst->type = INST_TYPE_RIDER;
    inst->owner.rider = rider;
    if (kind < BIKE_KIND_SPORT_END) {
        rider->kind = RIDER_KIND_SPORT;
        model = (g_skins[skin].is_male == 0) * 2;
        if (s_skin_menu_models[skin] == 0) {
            model++;
        }
    } else if (kind < BIKE_KIND_CRUISER_END) {
        rider->kind = RIDER_KIND_CRUISER;
        if (g_skins[skin].is_male == 0) {
            model = 5;
        } else {
            model = 4;
        }
    } else if (kind < BIKE_KIND_SPECIAL_END) {
        rider->kind = RIDER_KIND_SPORT;
        model = (g_skins[skin].is_male == 0) * 2;
        if (s_skin_menu_models[skin] == 0) {
            model++;
        }
    } else if (kind < BIKE_KIND_POLICE_FIRST + 1) {
        rider->kind = RIDER_KIND_CRUISER;
        if (g_skins[skin].is_male == 0) {
            model = 5;
        } else {
            model = 4;
        }
    } else if (kind < BIKE_KIND_POLICE_FIRST + 3) {
        rider->kind = RIDER_KIND_SPORT;
        model = (g_skins[skin].is_male == 0) * 2;
        if (s_skin_menu_models[skin] == 0) {
            model++;
        }
    } else if (kind < BIKE_KIND_POLICE_FIRST + 4) {
        rider->kind = RIDER_KIND_CRUISER;
        if (g_skins[skin].is_male == 0) {
            model = 5;
        } else {
            model = 4;
        }
    } else if (kind < BIKE_KIND_COUNT) {
        rider->kind = RIDER_KIND_SPORT;
        model = (g_skins[skin].is_male == 0) * 2;
        if (s_skin_menu_models[skin] == 0) {
            model++;
        }
    }
    index = RR_modelIndex(MODEL_GROUP_VEHICLES, model + MENU_MODEL_RIDER_FIRST);
    if (g_models[index].ptr == NULL) {
        RR_loadAlloc(&g_models[index], HEAP_MODELS, g_models[index].size, g_models[index].rom);
    }
    node = inst->lods[0] =
        RR_nodeListBuild((ModelObj *)((u8 *)g_models[index].ptr + g_models[index].ptr->tree * 8));
    for (; node != NULL; node = RR_nodeFollow(node, node->next)) {
        if (node->type == NODE_TYPE_POLYSET) {
            if (node->next == 0) {
                index = g_skins[skin].texture_set * SKIN_TEXTURES + 1;
            } else {
                index = g_skins[skin].texture_set * SKIN_TEXTURES;
            }
            if (s_skin_textures[index].ptr == NULL) {
                RR_loadAlloc(&s_skin_textures[index], HEAP_GENERAL, s_skin_textures[index].size * 8,
                             s_skin_textures[index].off * 32 + (u32)&g_skins_rom);
                s_menu_textures[racer][s_menu_texture_next % 4] = index;
                // One that another player's rider has too must not be freed with this one's.
                // ORIGINAL BUG: this never finds one (only -1 equals -1), because a texture is noted only for the
                // player it was loaded for, not for the next one who wears it. So it can be freed while another rider
                // has it; he gets it back a frame later, when the riders are made anew. Probably meant: note it for
                // each player who uses it.
                for (i = 0; i < MAX_PLAYERS; i++) {
                    if (i != racer) {
                        for (j = 0; j < 4; j++) {
                            if (s_menu_textures[racer][(s_menu_texture_next + j) % 4] ==
                                s_menu_textures[i][(s_menu_texture_next + j) % 4]) {
                                s_menu_textures[racer][(s_menu_texture_next + j) % 4] = -1;
                            }
                        }
                    }
                }
                // The oldest of his four goes.
                // ORIGINAL BUG: all players share this counter, so with two or more the entry written above may still
                // hold a texture, which then is forgotten but not freed. It stays in memory until RR_instsFreeAll.
                // Probably meant: a counter for each player.
                s_menu_texture_next++;
                if (s_menu_textures[racer][s_menu_texture_next % 4] != -1) {
                    if (s_skin_textures[s_menu_textures[racer][s_menu_texture_next % 4]].ptr != NULL) {
                        RR_heapFree(HEAP_GENERAL, s_skin_textures[s_menu_textures[racer][s_menu_texture_next % 4]].ptr);
                        s_skin_textures[s_menu_textures[racer][s_menu_texture_next % 4]].ptr = NULL;
                    }
                    s_menu_textures[racer][s_menu_texture_next % 4] = -1;
                }
            }
            node->texture = s_skin_textures[index].ptr;
        }
    }
    inst->model = inst->lods[0];
    inst->index = racer;
    RR_instListAppend(&g_rider_insts, inst);
}

// Adds a pedestrian to the race: an instance with a near and a far model at the end of g_prop_insts, wearing a random
// skin of those from SKIN_PEDESTRIAN_FIRST on. Each model has one texture, loaded from the ROM when it is first needed.
// RR_instBuildLists makes the display lists or shares those of another pedestrian.
// UNUSED: unused (the only caller passes 0, never read).
void RR_instAddProp(Prop *prop, s32 unused) {
    s32 skin;
    Inst *inst;
    Node *node;
    s32 texture;

    skin = RR_randI(g_skin_count - SKIN_PEDESTRIAN_FIRST) + SKIN_PEDESTRIAN_FIRST;
    inst = RR_instAlloc();
    inst->type = INST_TYPE_PROP;
    inst->owner.prop = prop;
    inst->lods[0] = RR_nodeListBuild(s_skin_models[SKIN_MODEL_PEDESTRIAN]);
    inst->lods[1] = RR_nodeListBuild(s_skin_models[SKIN_MODEL_PEDESTRIAN_FAR]);
    for (node = inst->lods[0]; node != NULL; node = RR_nodeFollow(node, node->next)) {
        texture = skin * SKIN_TEXTURES | 1;
        if (s_skin_textures[texture].ptr == NULL) {
            RR_loadAlloc(&s_skin_textures[texture], HEAP_GENERAL, s_skin_textures[texture].size * 8,
                         s_skin_textures[texture].off * 32 + (u32)&g_skins_rom);
        }
        node->texture = s_skin_textures[texture].ptr;
    }
    for (node = inst->lods[1]; node != NULL; node = RR_nodeFollow(node, node->next)) {
        texture = skin * SKIN_TEXTURES | 2;
        if (s_skin_textures[texture].ptr == NULL) {
            RR_loadAlloc(&s_skin_textures[texture], HEAP_GENERAL, s_skin_textures[texture].size * 8,
                         s_skin_textures[texture].off * 32 + (u32)&g_skins_rom);
        }
        node->texture = s_skin_textures[texture].ptr;
    }
    inst->model = inst->lods[0];
    inst->index = prop->number;
    RR_instListAppend(&g_prop_insts, inst);
    RR_instBuildLists(inst, g_prop_insts);
}

// Adds a vehicle to the race: the police car if kind says so, else one picked at random from the vehicles among the
// road objects. The object's number decides car->kind; which road object it is gives its height, width and length (from
// centimetres to metres; the wheelbase is two thirds of the length) and its model.
// The model is loaded if it isn't there and marked to stay in memory. The instance goes to the end of g_traffic_insts.
// See ORIGINAL BUG below.
void RR_instAddTraffic(Traffic *car, s32 kind) {
    u32 object;
    Inst *inst;
    DfEnt *def;
    DfSub *size;
    f32 to_metres;
    f32 length;
    s32 index;

    if (kind == TRAFFIC_KIND_POLICE_CAR) {
        object = ROAD_OBJECT_POLICE_CAR;
    } else {
        // ORIGINAL BUG: this should keep the police car out, but the number (0 - 43) is tested before
        // ROAD_OBJECT_VEHICLE_FIRST is added, so the test is never true. One in 44 ordinary vehicles is a police car,
        // which only drives along: its time to chase is 0. Probably meant: test after adding, as 239 - 244 show.
        object = RR_randI(44);
        if (object == ROAD_OBJECT_POLICE_CAR) {
            object = 244 - RR_randI(6);
        }
        if (object < 42) {
            object += ROAD_OBJECT_VEHICLE_FIRST;
        } else {
            object += 251;
        }
    }
    if (object < 226) {
        car->kind = TRAFFIC_KIND_CAR;
    } else if (object < 228) {
        car->kind = TRAFFIC_KIND_PICKUP;
    } else if (object < 235) {
        car->kind = TRAFFIC_KIND_CAR;
    } else if (object < 238) {
        car->kind = TRAFFIC_KIND_PICKUP;
    } else if (object < ROAD_OBJECT_POLICE_CAR) {
        car->kind = TRAFFIC_KIND_CAR;
    } else if (object < 246) {
        car->kind = TRAFFIC_KIND_POLICE_CAR;
    } else if (object < ROAD_OBJECT_AMBULANCE) {
        car->kind = TRAFFIC_KIND_PICKUP;
    } else if (object < 249) {
        object = ROAD_OBJECT_AMBULANCE;
        car->kind = TRAFFIC_KIND_AMBULANCE;
    } else if (object < 251) {
        car->kind = TRAFFIC_KIND_PICKUP;
    } else if (object < ROAD_OBJECT_TRUCK_FIRST) {
        car->kind = TRAFFIC_KIND_CAR;
    } else if (object < 258) {
        car->kind = TRAFFIC_KIND_TRUCK;
    } else {
        car->kind = TRAFFIC_KIND_CAR;
    }
    inst = RR_instAlloc();
    inst->type = INST_TYPE_TRAFFIC;
    inst->owner.traffic = car;
    def = g_road_object_defs[object];
    size = &def->sub;
    to_metres = 0.01f;
    car->height = size->height * to_metres;
    car->width = size->depth * to_metres;
    length = size->width * to_metres;
    car->length = length;
    car->wheelbase = length * 0.666f;
    index = RR_modelIndex(def->model_group, def->model);
    if (g_models[index].ptr == NULL) {
        RR_loadAlloc(&g_models[index], HEAP_MODELS, g_models[index].size, g_models[index].rom);
    }
    g_models[index].time = g_frame_count + KEEP_LOADED;
    inst->model = inst->lods[0] =
        RR_nodeListBuild((ModelObj *)((u8 *)g_models[index].ptr + g_models[index].ptr->tree * 8));
    inst->index = index;
    RR_instListAppend(&g_traffic_insts, inst);
    RR_instBuildLists(inst, g_traffic_insts);
}

// Adds a start, finish or side road sign (kind: SIGN_KIND_): an instance with one model, the sign's from the road
// objects, at the end of g_object_insts. The model is loaded if it isn't there and marked to stay in memory. Its place
// is in link, which the caller fills in.
void RR_instAddSign(Link *link, s32 kind) {
    Inst *inst;
    s32 object;
    DfEnt *def;
    s32 index;

    inst = RR_instAlloc();
    inst->type = INST_TYPE_SIGN;
    inst->owner.link = link;
    if (kind == SIGN_KIND_SIDE_ROAD) {
        object = ROAD_OBJECT_SIDE_ROAD_SIGN;
    } else if (kind == SIGN_KIND_START) {
        object = ROAD_OBJECT_START_SIGN;
    } else {
        object = ROAD_OBJECT_FINISH_SIGN;
    }
    def = g_road_object_defs[object];
    inst->index = object;
    index = RR_modelIndex(def->model_group, def->model);
    if (g_models[index].ptr == NULL) {
        RR_loadAlloc(&g_models[index], HEAP_MODELS, g_models[index].size, g_models[index].rom);
    }
    g_models[index].time = g_frame_count + KEEP_LOADED;
    inst->model = inst->lods[0] =
        RR_nodeListBuild((ModelObj *)((u8 *)g_models[index].ptr + g_models[index].ptr->tree * 8));
    RR_instListAppend(&g_object_insts, inst);
}

// Adds a thing to pick up, at a spawn point: an instance at the end of g_object_insts, with the point's place copied to
// its link and the point's kind as its index. It has no model, only an empty node with a place of its own.
void RR_instAddPickup(Link *link, SpawnPoint *point) {
    Inst *inst;
    Node *node;

    inst = RR_instAlloc();
    inst->type = INST_TYPE_PICKUP;
    inst->owner.link = link;
    inst->index = (u32)point->kind;
    inst->owner.link->pos.x = point->pos.x;
    inst->owner.link->pos.y = point->pos.y;
    inst->owner.link->pos.z = point->pos.z;
    node = RR_nodeAlloc();
    inst->lods[0] = node;
    node->type = NODE_TYPE_ENTITY;
    inst->lods[0]->xform = RR_heapAlloc(HEAP_GENERAL, sizeof(Xform));
    inst->model = inst->lods[0];
    RR_instListAppend(&g_object_insts, inst);
}

// Adds the track's map to a menu. Called each frame until the map is there: the first five calls only count, the next
// one frees all models in g_models to make room, loads the map and puts an instance of it in g_object_insts.
void RR_instAddMenuMap(void) {
    s32 i;
    Inst *inst;
    s32 index;

    if (s_menu_model_load_delay < 5) {
        s_menu_model_load_delay++;
    } else {
        s_menu_model_load_delay = 0;
        for (i = 0; i < MODEL_MAX; i++) {
            if (g_models[i].ptr != NULL) {
                RR_heapFree(HEAP_MODELS, g_models[i].ptr);
                g_models[i].ptr = NULL;
            }
        }
        inst = RR_instAlloc();
        inst->type = INST_TYPE_SIGN;
        inst->owner.link = NULL;
        index = RR_modelIndex(MODEL_GROUP_VEHICLES, MENU_MODEL_MAP);
        if (g_models[index].ptr == NULL) {
            RR_loadAlloc(&g_models[index], HEAP_MODELS, g_models[index].size, g_models[index].rom);
        }
        g_models[index].time = g_frame_count + KEEP_LOADED;
        inst->model = inst->lods[0] =
            RR_nodeListBuild((ModelObj *)((u8 *)g_models[index].ptr + g_models[index].ptr->tree * 8));
        RR_instListAppend(&g_object_insts, inst);
    }
}

// Adds the trophy to a menu, at the end of g_object_insts: loads its model if it isn't there and marks it to stay in
// memory. The menu moves it.
void RR_instAddTrophy(void) {
    Inst *inst;
    s32 index;

    inst = RR_instAlloc();
    inst->type = INST_TYPE_SIGN;
    inst->owner.link = NULL;
    index = RR_modelIndex(MODEL_GROUP_VEHICLES, MENU_MODEL_TROPHY);
    if (g_models[index].ptr == NULL) {
        RR_loadAlloc(&g_models[index], HEAP_MODELS, g_models[index].size, g_models[index].rom);
    }
    g_models[index].time = g_frame_count + KEEP_LOADED;
    inst->model = inst->lods[0] =
        RR_nodeListBuild((ModelObj *)((u8 *)g_models[index].ptr + g_models[index].ptr->tree * 8));
    RR_instListAppend(&g_object_insts, inst);
}

// Adds a bundle of money to a menu, at the end of g_object_insts, the same way as the trophy. The menu calls it three
// times, after RR_instAddTrophy.
void RR_instAddMoney(void) {
    Inst *inst;
    s32 index;

    inst = RR_instAlloc();
    inst->type = INST_TYPE_SIGN;
    inst->owner.link = NULL;
    index = RR_modelIndex(MODEL_GROUP_VEHICLES, MENU_MODEL_MONEY);
    if (g_models[index].ptr == NULL) {
        RR_loadAlloc(&g_models[index], HEAP_MODELS, g_models[index].size, g_models[index].rom);
    }
    g_models[index].time = g_frame_count + KEEP_LOADED;
    inst->model = inst->lods[0] =
        RR_nodeListBuild((ModelObj *)((u8 *)g_models[index].ptr + g_models[index].ptr->tree * 8));
    RR_instListAppend(&g_object_insts, inst);
}

// Frees the menu's map: its model and all of g_object_insts. Called each frame until it returns 1. While the map is in
// memory it first counts down a few frames (5 the first time, 10 later) and returns 0. 1: the map is gone, or wasn't
// there.
s32 RR_menuMapFree(void) {
    s32 index;
    s32 delay;

    index = RR_modelIndex(MODEL_GROUP_VEHICLES, MENU_MODEL_MAP);
    if (g_models[index].ptr != NULL) {
        delay = s_menu_model_free_delay;
        if (delay == 0) {
            RR_heapFree(HEAP_MODELS, g_models[index].ptr);
            g_models[index].ptr = NULL;
            if (g_object_insts != NULL) {
                RR_instListFree(g_object_insts);
                g_object_insts = NULL;
            }
            delay = 10;
            s_menu_model_free_delay = delay;
        } else {
            s_menu_model_free_delay = delay - 1;
            return 0;
        }
    }
    return 1;
}

// Makes a node list for each racer's two shadows, the bike's and the rider's, from the shadow models among the decals.
// Called once at start-up.
void RR_shadowModelsInit(void) {
    s32 i;

    for (i = 0; i < MAX_RACERS; i++) {
        g_bike_shadows[i] = RR_nodeListBuild(g_decal_models[DECAL_MODEL_BIKE_SHADOW]);
    }
    for (i = 0; i < MAX_RACERS; i++) {
        g_rider_shadows[i] = RR_nodeListBuild(g_decal_models[DECAL_MODEL_RIDER_SHADOW]);
    }
}

// Notes where the list of places for things to pick up is in the loaded file (g_spawn_list), and how many there are.
void RR_spawnPointsInit(void) {
    SpawnList *list = g_spawn_list;
    s32 *count = &list->count;

    g_spawn_point_count = *count;
    g_spawn_points = list->points;
}

// Prepares all models that stay in memory, once at start-up, when their files are loaded: the animations of the riders
// and weapons, the skins and bodies, the shadows and skid marks, the weapons, the speedometer's dial and needle. Marks
// all bikes' files as not loaded, and lists the kinds of road objects and the spawn points.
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

// Takes everything off the track or out of a menu, before the next state: frees the instances of riders (with the
// weapons they hold), bikes, props, vehicles and the rest, and empties the lists. Puts all particles and emitters back,
// and frees the bikes' model files and all skin textures, to be loaded again when they are needed. The riders' bodies
// stay.
void RR_instsFreeAll(void) {
    Inst *inst;
    s32 i;
    s32 j;

    RR_hudReset();
    if (g_rider_insts != NULL) {
        for (inst = g_rider_insts; inst != NULL; inst = inst->next) {
            if (inst->owner.rider->weapon_node != NULL) {
                RR_nodeRemoveList(inst->owner.rider->weapon_node);
                inst->owner.rider->weapon_node = NULL;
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
    for (i = 0; i < BIKE_FILE_MAX; i++) {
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
    for (i = 0; i < SKIN_TEXTURE_MAX; i++) {
        if (s_skin_textures[i].ptr != NULL) {
            RR_heapFree(HEAP_GENERAL, s_skin_textures[i].ptr);
            s_skin_textures[i].ptr = NULL;
        }
    }
    for (i = 0; i < MAX_PLAYERS; i++) {
        for (j = 0; j < 4; j++) {
            s_menu_textures[i][j] = -1;
        }
    }
}

// Prepares the skin file, once at start-up. Only its first 16 bytes were loaded; they say how many textures and models
// it has. It loads the whole table, notes for each texture where it is in the file and its size (they are loaded when a
// rider needs them), loads all the riders' bodies into s_skin_models, and frees the table again.
void RR_skinFileInit(void) {
    SkinFile *file;
    s32 texture_count;
    s32 model_count;
    s32 i;
    s32 size;
    FileEntry *entries;
    FileEntry *entry;

    file = g_skin_file;
    texture_count = file->texture_count;
    s_skin_file_hdr = file;
    g_skin_count = texture_count / SKIN_TEXTURES;
    model_count = file->model_count;
    size = (texture_count + model_count) * 12 + 16;
    RR_heapFree(HEAP_GENERAL, s_skin_file_hdr);
    RR_loadAlloc(&g_skin_file, HEAP_GENERAL, size, (u32)&g_skins_rom);
    s_skin_file_hdr = g_skin_file;
    entries = g_skin_file->e;
    for (i = 0; i < texture_count; i++) {
        s_skin_textures[i].ptr = NULL;
        s_skin_textures[i].off = ((u32)((u8 *)&entries[i] - (u8 *)s_skin_file_hdr) + entries[i].offset) >> 5;
        s_skin_textures[i].size = s_skin_file_hdr->e[i].size >> 3;
    }
    for (i = 0; i < model_count; i++) {
        entry = &entries[texture_count + i];
        RR_loadAlloc(&s_skin_models[i], HEAP_GENERAL, entry->size,
                     (u32)((u8 *)entry - (u8 *)s_skin_file_hdr) + entry->offset + (u32)&g_skins_rom);
    }
    RR_heapFree(HEAP_GENERAL, s_skin_file_hdr);
}
