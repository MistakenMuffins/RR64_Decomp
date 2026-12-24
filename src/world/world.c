// The track cells around the players (0x8007A3E0 - 0x8007D8D0): loads their ground, textures, roadside
// objects and models from ROM when they come near, forgets them again, and draws them.
#include "common.h"
#include "ultra.h"
#include "core/atan.h"
#include "core/game_thread.h"
#include "core/heap.h"
#include "core/load.h"
#include "core/quat.h"
#include "core/state.h"
#include "core/util.h"
#include "core/vec.h"
#include "gfx/camera.h"
#include "gfx/color.h"
#include "gfx/cull.h"
#include "gfx/inst_draw.h"
#include "gfx/model.h"
#include "gfx/node.h"
#include "gfx/video.h"
#include "gfx/view.h"
#include "menu/cheat.h"
#include "world/world.h"

#define VIEW_CELLS_MAX 31   // cells that a view can list
#define PHASES 3            // cell lists kept per view: this frame's and the two before
#define CELL_LISTS 96       // display lists for cells
#define WORLD_EDGE 31000.0f

// Directions the camera can look in, in eighths of a turn (RR_worldUpdate): the limits between them.
#define ANGLE_22 0.392      // 22.5 degrees
#define ANGLE_67 1.177
#define ANGLE_112 1.963
#define ANGLE_157 2.749

// Size of a file before its table.
#define FILE_HEADER_SIZE(file, entry) (sizeof(file) - sizeof(entry))

// The start of the track file; its textures' entries come first, then the cells'. Offsets count from the entry.
typedef struct TrackFile {
    u8 pad0[0xC];
    s32 size;               // width of the world
    u16 cell_size;          // 0x10
    u8 pad12[2];
    u16 texture_count;      // 0x14
    u8 sub_shift;           // 0x16
    u8 width;               // 0x17, in cells
    FileEntry entries[1];   // 0x18
} TrackFile;

// The start of the file with the roadside objects' models.
typedef struct ModelFile {
    u8 pad0[0xC];
    s32 count;
    u8 pad10[0x30];
    FileEntry entries[1];   // 0x40
} ModelFile;

// The start of the scenery file: an offset per cell (0: none), counted from itself.
typedef struct SceneryFile {
    u8 pad0[0x10];
    s32 offsets[1];
} SceneryFile;

// The start of a cell's scenery.
typedef struct SceneryHdr {
    s32 count;              // UNUSED: of the things in the cell; read as SceneryBlock.count instead
    s32 size;
} SceneryHdr;

// The cells that a view needs.
typedef struct CellList {
    GridCell *cells[VIEW_CELLS_MAX];
    s32 index[VIEW_CELLS_MAX];  // 0x7C, in g_grid_cells
    s32 count;                  // 0xF8
} CellList; // 0xFC

extern TrackFile s_track_file_rom;  // cartridge addresses: the track file,
extern u8 s_models_rom;             // the models (scalar u8: see -G1 in tools/egcs_cc.sh)
extern u8 s_scenery_rom;            // and the scenery

static s32 s_unused_800A7700 = 0;           // UNUSED: nothing uses it
static u32 s_world_updates[MAX_PLAYERS] = {0, 0, 0, 0};    // per view: updates done
static s32 s_model_count = 0;               // models in g_models
static u16 s_cell_loading = 0;              // set: a cell is being loaded
static f32 s_world_view_angle = 0.0f;       // direction the camera looks in
static s32 s_cells_behind = 1;              // cells that a view lists behind the camera's cell
static s32 s_cells_beside = 2;              // and to each side of it
static s32 s_unused_800A7728 = 4;           // UNUSED: nothing uses it; perhaps the cells ahead
static u16 s_draw_collision = 0;            // set: draw the cells from their collision triangles; nothing sets it

static Mtx *s_cell_mtxs[2][MAX_PLAYERS];              // cell matrices: buffer, view
static u16 s_in_cell_mtx;                   // UNUSED: 1 while a cell's matrix is converted, never read
static Gfx *s_cell_lists[CELL_LISTS];
static Vec3f s_world_origin;                // middle of the camera's cell
static s32 s_view_cell_x;                   // the camera's cell
static s32 s_view_cell_y;
static s32 s_shared_texture_count;
static u16 s_cell_waiting;                  // UNUSED: set while waiting for a cell to load, never read
static TrackFile *s_track_file;
static SceneryFile *s_scenery_file;
static CellList s_view_cells[PHASES][MAX_PLAYERS];
static s32 s_cell_mtx_view;                 // view and matrix buffer being drawn
static s32 s_cell_mtx_buffer;
static TrackFile *s_track_file_base;
static ModelFile *s_model_file;
static Node *s_model_nodes[376];            // the models' node lists
static CellList *s_view_cells_now;          // the current view's
static Gfx *s_cell_list_ends[CELL_LISTS];   // the end commands of s_cell_lists

GridCell *g_grid_cells;
SceneryCell *g_scenery_cells;
s32 g_grid_width;
s32 g_grid_sub_shift;
s32 g_cell_size;
s32 g_world_size;
CacheEnt g_models[MODEL_MAX];
SharedTexture *g_shared_textures;

void RR_cellDrawDirect(GridCellData *data);
void RR_cellPartDraw(GridPart *part, u32 flags);
void RR_cellDrawCollision(GridBlock *block, GridCellData *data);
void RR_cellSceneryDraw(f32 x, f32 y, f32 scene_x, f32 scene_y);
void RR_cellListMake(GridCell *cell);
void RR_cellMatrixSet(GridCell *cell);

// Does nothing. RR_worldInit calls it once, when the tables are ready.
void RR_worldInitHook(void) {
}

// Prepares the track, once at start-up: loads the start of the track file for the sizes, then the whole table, one
// entry per shared texture and per cell. From the entries it notes in g_shared_textures and g_grid_cells where in the
// ROM each one is and how large; nothing of them is loaded yet. Cells without an entry are marked empty.
// Then it empties the views' cell lists, frees the table and allocates the cells' matrices (two buffers for each view).
void RR_worldInit(void) {
    FileEntry *entries;
    s32 i;
    s32 j;

    s_world_updates[0] = 0;
    s_world_updates[1] = 0;
    s_world_updates[2] = 0;
    s_world_updates[3] = 0;
    RR_loadAlloc(&s_track_file, HEAP_GENERAL, FILE_HEADER_SIZE(TrackFile, FileEntry), (u32)&s_track_file_rom);
    s_track_file_base = s_track_file;
    g_world_size = s_track_file->size;
    g_grid_width = s_track_file->width;
    g_cell_size = s_track_file->cell_size;
    s_shared_texture_count = s_track_file->texture_count;
    g_grid_sub_shift = s_track_file->sub_shift;
    RR_heapFree(HEAP_GENERAL, s_track_file);
    RR_loadAlloc(&s_track_file, HEAP_GENERAL,
                 (s_shared_texture_count + g_grid_width * g_grid_width) * sizeof(FileEntry) +
                     FILE_HEADER_SIZE(TrackFile, FileEntry),
                 (u32)&s_track_file_rom);
    s_track_file_base = s_track_file;
    // The textures' entries, then the cells'.
    entries = s_track_file->entries;
    g_grid_cells = RR_heapAlloc(HEAP_GENERAL, g_grid_width * g_grid_width * sizeof(GridCell));
    g_shared_textures = RR_heapAlloc(HEAP_GENERAL, s_shared_texture_count * sizeof(SharedTexture));
    for (i = 0; i < s_shared_texture_count; i++) {
        g_shared_textures[i].ptr = NULL;
        g_shared_textures[i].state = LOAD_STATE_FREE;
        g_shared_textures[i].rom =
            (u8 *)&entries[i] - (u8 *)s_track_file_base + entries[i].offset + (u32)&s_track_file_rom;
        g_shared_textures[i].size = entries[i].size >> 3;
        g_shared_textures[i].time = 0;
    }
    for (i = 0; i < g_grid_width; i++) {
        for (j = 0; j < g_grid_width; j++) {
            if (entries[s_shared_texture_count + (i * g_grid_width + j)].offset != 0) {
                g_grid_cells[i * g_grid_width + j].data = NULL;
                g_grid_cells[i * g_grid_width + j].type = LOAD_STATE_FREE;
                g_grid_cells[i * g_grid_width + j].list = -1;
                g_grid_cells[i * g_grid_width + j].rom =
                    (u8 *)&entries[s_shared_texture_count + (i * g_grid_width + j)] - (u8 *)s_track_file_base +
                    entries[s_shared_texture_count + (i * g_grid_width + j)].offset + (u32)&s_track_file_rom;
                g_grid_cells[i * g_grid_width + j].size =
                    entries[s_shared_texture_count + (i * g_grid_width + j)].size >> 3;
            } else {
                g_grid_cells[i * g_grid_width + j].data = NULL;
                g_grid_cells[i * g_grid_width + j].type = LOAD_STATE_EMPTY;
                g_grid_cells[i * g_grid_width + j].list = -1;
                g_grid_cells[i * g_grid_width + j].rom = 0;
                g_grid_cells[i * g_grid_width + j].size = 0;
            }
        }
    }
    for (i = 0; i < MAX_PLAYERS; i++) {
        for (j = 0; j < VIEW_CELLS_MAX; j++) {
            s_view_cells[0][i].cells[j] = NULL;
            s_view_cells[1][i].cells[j] = NULL;
            s_view_cells[2][i].cells[j] = NULL;
        }
        s_view_cells[0][i].count = 0;
        s_view_cells[1][i].count = 0;
        s_view_cells[2][i].count = 0;
    }
    RR_worldInitHook();
    RR_heapFree(HEAP_GENERAL, s_track_file_base);
    for (i = 0; i < MAX_PLAYERS; i++) {
        s_cell_mtxs[0][i] = RR_heapAlloc(HEAP_GENERAL, CELL_LISTS * sizeof(Mtx));
        s_cell_mtxs[1][i] = RR_heapAlloc(HEAP_GENERAL, CELL_LISTS * sizeof(Mtx));
    }
}

// Prepares the roadside objects' models. The start of their file is loaded already and says how many there are; loads
// the whole table, notes in g_models where in the ROM each model is and how large, and frees the table again. The
// models themselves are loaded when a cell needs them.
void RR_sceneryModelsInit(void) {
    s32 i;
    s32 count;
    s32 size;
    FileEntry *entries;
    ModelFile *file;

    file = s_model_file;
    count = file->count;
    s_model_count = count;
    size = count * sizeof(FileEntry) + FILE_HEADER_SIZE(ModelFile, FileEntry);
    RR_heapFree(HEAP_GENERAL, file);
    RR_loadAlloc(&s_model_file, HEAP_GENERAL, size, (u32)&s_models_rom);
    file = s_model_file;
    entries = file->entries;
    for (i = 0; i < count; i++) {
        g_models[i].ptr = NULL;
        g_models[i].rom = (u8 *)&entries[i] - (u8 *)file + entries[i].offset + (u32)&s_models_rom;
        g_models[i].size = entries[i].size;
        g_models[i].time = 0;
        s_model_nodes[i] = NULL;
    }
    RR_heapFree(HEAP_GENERAL, s_model_file);
}

// Prepares the scenery (the roadside objects of each cell) and its models, once at start-up. Loads the start of the
// model file and the scenery file's table, an offset per cell. For each cell with scenery it reads eight bytes from the
// ROM to learn its size, and notes size and place in g_scenery_cells; the others are marked empty. Frees the table
// again.
void RR_sceneryInit(void) {
    SceneryHdr *hdr;
    SceneryFile *file;
    s32 *offsets;
    u32 i;
    u32 j;
    s32 index;
    u32 entry;              // cartridge address of offsets[index]

    if (s_model_file != NULL) {
        RR_heapFree(HEAP_GENERAL, s_model_file);
    }
    RR_loadAlloc(&s_model_file, HEAP_GENERAL, FILE_HEADER_SIZE(ModelFile, FileEntry), (u32)&s_models_rom);
    RR_loadAlloc(&s_scenery_file, HEAP_GENERAL,
                 g_grid_width * g_grid_width * sizeof(s32) + FILE_HEADER_SIZE(SceneryFile, s32),
                 (u32)&s_scenery_rom);
    RR_sceneryModelsInit();
    file = s_scenery_file;
    offsets = file->offsets;
    g_scenery_cells = RR_heapAlloc(HEAP_GENERAL, g_grid_width * g_grid_width * sizeof(SceneryCell));
    for (i = 0; i < g_grid_width; i++) {
        for (j = 0; j < g_grid_width; j++) {
            index = j * g_grid_width + i;
            if (offsets[index] != 0) {
                g_scenery_cells[index].data = NULL;
                g_scenery_cells[index].state = LOAD_STATE_FREE;
                entry = (u32)((SceneryFile *)&s_scenery_rom)->offsets + index * sizeof(offsets[0]);
                g_scenery_cells[index].rom = entry + offsets[index];
                RR_loadAlloc(&hdr, HEAP_GENERAL, sizeof(SceneryHdr), g_scenery_cells[index].rom);
                g_scenery_cells[index].size = hdr->size;
                RR_heapFree(HEAP_GENERAL, hdr);
            } else {
                g_scenery_cells[index].data = NULL;
                g_scenery_cells[index].state = LOAD_STATE_EMPTY;
                g_scenery_cells[index].rom = 0;
                g_scenery_cells[index].size = 0;
            }
        }
    }
    RR_heapFree(HEAP_GENERAL, file);
}

// Loads the scenery of a cell and waits for it, if there is any and it isn't loaded yet. index: in g_scenery_cells.
void RR_cellSceneryLoad(s32 index) {
    SceneryCell *cell = &g_scenery_cells[index];

    if (cell->state == LOAD_STATE_FREE) {
        RR_loadAlloc(&cell->data, HEAP_SCENERY, cell->size, cell->rom);
        cell->state = LOAD_STATE_LOADED;
    }
}

// Forgets everything that is loaded of the track, before another race or menu: frees all cells with their display lists
// and scenery, and all shared textures, and marks them as not loaded. With models set it frees the roadside objects'
// models and their node lists too. The views' lists stay as they are; they only name cells. See ORIGINAL BUG below.
void RR_worldReset(u16 models) {
    s32 i;
    s32 j;

    s_world_updates[0] = 0;
    s_world_updates[1] = 0;
    s_world_updates[2] = 0;
    s_world_updates[3] = 0;
    if (s_cell_loading) {
        // ORIGINAL BUG (likely): takes the message of the cell that is being loaded, but doesn't wait for it. If the
        // load isn't done, the cell's memory is freed while it is still being filled, and the message that comes later
        // makes the next cell look loaded too early. Mostly no effect: a change of state waits ten frames before this.
        // Probably meant: OS_MESG_BLOCK, as in RR_worldLoadAround.
        osRecvMesg(&g_load_async_done_queue, NULL, OS_MESG_NOBLOCK);
        s_cell_loading = 0;
    }
    for (i = 0; i < g_grid_width; i++) {
        for (j = 0; j < g_grid_width; j++) {
            if (g_grid_cells[i * g_grid_width + j].type != LOAD_STATE_EMPTY) {
                if (g_grid_cells[i * g_grid_width + j].data != NULL) {
                    RR_heapFree(HEAP_CELLS, g_grid_cells[i * g_grid_width + j].data);
                }
                if (g_grid_cells[i * g_grid_width + j].list != -1) {
                    if (s_cell_lists[g_grid_cells[i * g_grid_width + j].list] != NULL) {
                        RR_heapFree(HEAP_CELL_LISTS, s_cell_lists[g_grid_cells[i * g_grid_width + j].list]);
                    }
                    s_cell_lists[g_grid_cells[i * g_grid_width + j].list] = NULL;
                    g_grid_cells[i * g_grid_width + j].list = -1;
                }
                g_grid_cells[i * g_grid_width + j].data = NULL;
                g_grid_cells[i * g_grid_width + j].type = LOAD_STATE_FREE;
            }
            if (g_scenery_cells[i * g_grid_width + j].data != NULL) {
                RR_heapFree(HEAP_SCENERY, g_scenery_cells[i * g_grid_width + j].data);
                g_scenery_cells[i * g_grid_width + j].data = NULL;
                g_scenery_cells[i * g_grid_width + j].state = LOAD_STATE_FREE;
            }
        }
    }
    for (i = 0; i < s_shared_texture_count; i++) {
        if (g_shared_textures[i].ptr != NULL) {
            RR_heapFree(HEAP_TEXTURES, g_shared_textures[i].ptr);
        }
        g_shared_textures[i].ptr = NULL;
        g_shared_textures[i].state = LOAD_STATE_FREE;
        g_shared_textures[i].time = 0;
    }
    if (models) {
        for (i = 0; i < s_model_count; i++) {
            if (g_models[i].ptr != NULL) {
                RR_heapFree(HEAP_MODELS, g_models[i].ptr);
            }
            if (s_model_nodes[i] != NULL) {
                RR_nodeRemoveList(s_model_nodes[i]);
            }
            g_models[i].ptr = NULL;
            g_models[i].time = 0;
            s_model_nodes[i] = NULL;
        }
    }
    s_cell_loading = 0;
}

// Forgets shared textures that weren't drawn in the last five frames and that no cell in any view's three lists uses.
// Called after each frame is drawn; looks at every fifth texture, beginning at another one each frame, so that all are
// looked at in five frames. Each cell has a bit for every texture it uses (GridCellData.textures).
void RR_worldTexturesExpire(void) {
    SharedTexture *tex = g_shared_textures;
    u32 frame = g_frame_count;
    s32 views = 1;
    s32 i;
    s32 view;
    s32 phase;
    s32 cell;
    CellList *list;
    GridCellData *data;
    s32 word;
    u32 bit;

    for (i = frame - frame / 5 * 5; i < s_shared_texture_count; i += 5) {
        if (tex[i].state == LOAD_STATE_LOADED && tex[i].time + 5 < frame) {
            word = i / 32;
            bit = 1 << (i % 32);
            if (g_split_screen == SPLIT_SCREEN_1_VIEW) {
                views = 1;
            } else if (g_split_screen == SPLIT_SCREEN_2_VIEWS) {
                views = 2;
            } else if (g_split_screen == SPLIT_SCREEN_4_VIEWS) {
                views = 4;
            }
            for (view = 0; view < views; view++) {
                for (phase = 0; phase < PHASES; phase++) {
                    list = &s_view_cells[phase][view];
                    for (cell = 0; cell < list->count; cell++) {
                        data = list->cells[cell]->data;
                        if (data != NULL) {
                            if (bit & data->textures[word]) {
                                goto next;
                            }
                        }
                    }
                }
            }
            RR_heapFree(HEAP_TEXTURES, tex[i].ptr);
            tex[i].ptr = NULL;
            tex[i].state = LOAD_STATE_FREE;
            tex[i].time = 0;
        }
    next:;
    }
}

// Forgets all shared textures that no cell in any view's three lists uses, however lately they were drawn.
// RR_worldLoadAround calls it to make room at once; otherwise the same as RR_worldTexturesExpire.
void RR_cellTexturesFree(void) {
    SharedTexture *tex = g_shared_textures;
    s32 views = 1;
    s32 i;
    s32 view;
    s32 phase;
    s32 cell;
    CellList *list;
    GridCellData *data;
    s32 word;
    u32 bit;

    for (i = 0; i < s_shared_texture_count; i++) {
        if (tex[i].state == LOAD_STATE_LOADED) {
            word = i / 32;
            bit = 1 << (i % 32);
            if (g_split_screen == SPLIT_SCREEN_1_VIEW) {
                views = 1;
            } else if (g_split_screen == SPLIT_SCREEN_2_VIEWS) {
                views = 2;
            } else if (g_split_screen == SPLIT_SCREEN_4_VIEWS) {
                views = 4;
            }
            for (view = 0; view < views; view++) {
                for (phase = 0; phase < PHASES; phase++) {
                    list = &s_view_cells[phase][view];
                    for (cell = 0; cell < list->count; cell++) {
                        data = list->cells[cell]->data;
                        if (data != NULL) {
                            if (bit & data->textures[word]) {
                                goto next;
                            }
                        }
                    }
                }
            }
            RR_heapFree(HEAP_TEXTURES, tex[i].ptr);
            tex[i].ptr = NULL;
            tex[i].state = LOAD_STATE_FREE;
            tex[i].time = 0;
        }
    next:;
    }
}

// The index in g_models of a group's model: the models of the groups follow each other, so it adds up the sizes of the
// groups before it.
s32 RR_modelIndex(s32 group, s32 id) {
    s32 i;
    s32 first = 0;

    for (i = 0; i < group; i++) {
        first += g_model_group_sizes[i];
    }
    return first + id;
}

// Forgets roadside objects' models that weren't drawn in the last 30 frames and that the scenery of no cell in any
// view's three lists uses, with their node lists. Called after each frame is drawn; looks at every fifth model,
// beginning at another one each frame. Models of vehicles and signs have a time far ahead and stay. See ORIGINAL BUG
// below.
void RR_worldModelsExpire(void) {
    u32 frame = g_frame_count;
    s32 views = 1;
    s32 i;
    s32 view;
    s32 phase;
    s32 cell;
    s32 item;
    s32 count;
    SceneryBlock *block;
    DfEnt *def;
    CellList *list;

    for (i = frame - frame / 5 * 5; i < s_model_count; i += 5) {
        if (g_models[i].ptr != NULL && (u32)(g_models[i].time + 30) < frame) {
            if (g_split_screen == SPLIT_SCREEN_1_VIEW) {
                views = 1;
            } else if (g_split_screen == SPLIT_SCREEN_2_VIEWS) {
                views = 2;
            } else if (g_split_screen == SPLIT_SCREEN_4_VIEWS) {
                views = 4;
            }
            for (view = 0; view < views; view++) {
                for (phase = 0; phase < PHASES; phase++) {
                    list = &s_view_cells[phase][view];
                    for (cell = 0; cell < list->count; cell++) {
                        block = g_scenery_cells[list->index[cell]].data;
                        if (block != NULL) {
                            count = block->count;
                            for (item = 0; item < count; item++) {
                                def = g_road_object_defs[block->items[item].kind];
                                if (i == RR_modelIndex(def->model_group, def->model)) {
                                    goto next;
                                }
                            }
                        }
                    }
                }
            }
            if (s_model_nodes[i] != NULL) {
                RR_nodeRemoveList(s_model_nodes[i]);
                s_model_nodes[i] = NULL;
            }
            RR_heapFree(HEAP_MODELS, g_models[i].ptr);
            g_models[i].ptr = NULL;
            // ORIGINAL BUG: this clears the time of the texture with that number, not the model's (g_models[i].time).
            // Hardly any effect: that texture may be forgotten up to five frames too early, and then is loaded again.
            g_shared_textures[i].time = 0;
        }
    next:;
    }
}

// Moves the scene's middle along with the camera, so that what is drawn has small coordinates: finds the cell that the
// camera looks at (at), returns that cell's middle in out and makes at and eye count from there. Also notes the cell
// and the direction the camera looks in (0 along y, growing towards x), for RR_worldUpdate. Called for each view, each
// frame. See ORIGINAL BUG below.
void RR_worldSetOrigin(Vec3f *eye, Vec3f *at, Vec3f *out) {
    f32 *out_x = &out->x;
    f32 *out_y = &out->y;

    // ORIGINAL BUG: the results aren't used, so nothing is clamped. With a camera within four cells of the grid's edge
    // RR_worldUpdate can list cells outside the grid. Probably meant: limit at itself, in ground units (31000 is four
    // cells from the edge in those).
    RR_clampF(at->x, -WORLD_EDGE, WORLD_EDGE);
    RR_clampF(at->y, -WORLD_EDGE, WORLD_EDGE);
    s_view_cell_x = (at->x * 4.0f + ((g_grid_width * g_cell_size) >> 1)) / g_cell_size;
    s_view_cell_y = (at->y * 4.0f + ((g_grid_width * g_cell_size) >> 1)) / g_cell_size;
    *out_x = s_view_cell_x * g_cell_size - ((g_grid_width * g_cell_size) >> 1) + (g_cell_size >> 1);
    *out_y = s_view_cell_y * g_cell_size - ((g_grid_width * g_cell_size) >> 1) + (g_cell_size >> 1);
    out->z = 0.0f;
    RR_vec3Copy(out, &s_world_origin);
    RR_vec3Scale(out, out, 0.25f);
    RR_vec3Sub(at, out, at);
    RR_vec3Sub(eye, out, eye);
    s_world_view_angle = RR_angleWrap(RR_atan2Fast(at->x - eye->x, at->y - eye->y));
}

// Loads the shared textures of a cell and waits for them: goes through the cell's bits, one for each texture it uses,
// and loads those that aren't in memory.
void RR_cellTexturesLoad(GridCellData *data) {
    SharedTexture *tex = g_shared_textures;
    u32 *bits;
    s32 i;
    s32 j;

    for (i = 0; i < CELL_TEXTURE_WORDS; i++) {
        bits = &data->textures[i];
        if (bits != NULL) {
            for (j = 0; j < 32; j++) {
                if ((1 << j) & *bits) {
                    if (tex[i * 32 + j].state == LOAD_STATE_FREE) {
                        RR_loadAlloc(&tex[i * 32 + j].ptr, HEAP_TEXTURES, tex[i * 32 + j].size * 8,
                                     tex[i * 32 + j].rom);
                        tex[i * 32 + j].state = LOAD_STATE_LOADED;
                    }
                }
            }
        }
    }
}

// Loads the models of a cell's scenery and waits for them: for each thing in the cell, the model of its kind if it
// isn't in memory, and makes the node list to draw it with. index: in g_scenery_cells, whose scenery must be loaded.
void RR_cellModelsLoad(s32 index) {
    SceneryBlock *block = g_scenery_cells[index].data;
    s32 count;
    s32 item;
    s32 id;
    DfEnt *def;

    if (block != NULL) {
        count = block->count;
        for (item = 0; item < count; item++) {
            def = g_road_object_defs[block->items[item].kind];
            id = RR_modelIndex(def->model_group, def->model);
            if (g_models[id].ptr == NULL) {
                RR_loadAlloc(&g_models[id], HEAP_MODELS, g_models[id].size, g_models[id].rom);
            }
            if (s_model_nodes[id] == NULL) {
                s_model_nodes[id] =
                    RR_nodeListBuild((ModelObj *)((u8 *)g_models[id].ptr + g_models[id].ptr->tree * 8));
            }
        }
    }
}

// Keeps the cells that a view needs in memory, called once a frame for each view. A view has three lists, used in turn:
// this frame's and those of the two frames before.
// It lists the cells round the camera's cell: most in the direction the camera looks in (one to four cells, by how far
// the view goes), few behind and beside. Then it goes through the oldest list and frees each cell, with its display
// list and scenery, that no view has listed for more than a frame; for one that is still being loaded it waits first.
// At last it goes through the new list: a cell whose load is done gets its scenery, models, textures and display list,
// and one of those still missing is loaded in the background, one at a time. See the ORIGINAL BUG marks below.
void RR_worldUpdate(s32 view) {
    CellList *cur;
    CellList *old;
    u32 oldest;
    s32 pick;
    u32 updates;
    u16 waited;
    s32 *index;
    GridCell **cells;
    s32 min_x;
    s32 max_x;
    s32 max_y;
    s32 min_y;
    s32 count;
    u32 frame;
    s32 behind;
    s32 beside;
    f32 angle;
    f32 far_dist;
    s32 far;                // cells seen ahead
    s32 i;
    s32 j;
    s32 drop;               // the cell is forgotten

    min_x = 0;
    max_x = 0;
    max_y = 0;
    min_y = 0;
    pick = -1;
    waited = 0;
    count = 0;
    updates = s_world_updates[view];
    oldest = frame = g_frame_count;
    beside = s_cells_beside;
    cur = &s_view_cells[updates % PHASES][view];
    old = &s_view_cells[(updates + 1) % PHASES][view];
    angle = s_world_view_angle;
    behind = s_cells_behind;
    far_dist = RR_viewGetFarScaled(VIEW_BASIS_TRACK);
    s_world_updates[view]++;
    if (far_dist >= 3000.0f) {
        far = 4;
    } else if (far_dist >= 2000.0f) {
        far = 3;
    } else {
        far = 1;
        if (far_dist >= 1000.0f) {
            far = 2;
        }
        beside = 1;
    }
    // The cells around the camera's: far ahead, behind and beside of the way it looks.
    if (far != beside) {
        if (angle > -ANGLE_22 && angle <= ANGLE_22) {
            min_x = -beside;
            max_x = beside;
            max_y = far;
            min_y = -behind;
        } else if (angle > ANGLE_22 && angle <= ANGLE_67) {
            min_x = -behind;
            max_x = far - 1;
            max_y = far - 1;
            min_y = -behind;
        } else if (angle > ANGLE_67 && angle <= ANGLE_112) {
            min_x = -behind;
            max_x = far;
            max_y = beside;
            min_y = -beside;
        } else if (angle > ANGLE_112 && angle <= ANGLE_157) {
            min_x = -behind;
            max_x = far - 1;
            max_y = behind;
            min_y = -far + 1;
        } else if (angle > ANGLE_157 || angle <= -ANGLE_157) {
            min_x = -beside;
            max_x = beside;
            max_y = behind;
            min_y = -far;
        } else if (angle <= -ANGLE_22 && angle > -ANGLE_67) {
            min_x = -far + 1;
            max_x = behind;
            max_y = far - 1;
            min_y = -behind;
        } else if (angle <= -ANGLE_67 && angle > -ANGLE_112) {
            min_x = -far;
            max_x = behind;
            max_y = beside;
            min_y = -beside;
        } else if (angle <= -ANGLE_112 && angle > -ANGLE_157) {
            min_x = -far + 1;
            max_x = behind;
            max_y = behind;
            min_y = -far + 1;
        }
    } else {
        min_x = -1;
        max_x = 1;
        max_y = 1;
        min_y = -1;
    }
    // Lists them.
    s_view_cells_now = cur;
    index = cur->index;
    for (i = min_x; i < max_x + 1; i++) {
        for (j = min_y; j < max_y + 1; j++) {
            index[count] = (s_view_cell_x + i) * g_grid_width + (s_view_cell_y + j);
            if (index[count] < 0) {
                index[count] = 0;
            }
            cur->cells[count] = &g_grid_cells[index[count]];
            cur->cells[count]->time = frame;
            count++;
        }
    }
    cur->count = count;
    // The oldest list: forgets the cells that nobody has listed for more than a frame.
    for (i = 0; i < old->count; i++) {
        drop = 0;
        if (old->cells[i]->type == LOAD_STATE_LOADED && old->cells[i]->time < frame - 1) {
            drop = 1;
        } else if (old->cells[i]->type == LOAD_STATE_WANTED && old->cells[i]->time < frame - 1) {
            old->cells[i]->type = LOAD_STATE_FREE;
        } else if (old->cells[i]->type == LOAD_STATE_LOADING) {
            if (old->cells[i]->time < frame - 1) {
                waited = 1;
                s_cell_waiting = 1;
                osRecvMesg(&g_load_async_done_queue, NULL, OS_MESG_BLOCK);
                s_cell_waiting = 0;
                s_cell_loading = 0;
                drop = 1;
                old->cells[i]->type = LOAD_STATE_LOADED;
            } else if (old->cells[i]->time == frame - 1) {
                osRecvMesg(&g_load_async_done_queue, NULL, OS_MESG_BLOCK);
                s_cell_loading = 0;
                // ORIGINAL BUG: index is the new list's, but the cell is the old one's. The scenery and models of
                // another cell are loaded, and this cell has none if it is listed again before it is freed. Probably
                // meant: old->index[i].
                RR_cellSceneryLoad(index[i]);
                RR_cellModelsLoad(index[i]);
                RR_cellTexturesLoad(old->cells[i]->data);
                RR_cellListMake(old->cells[i]);
                old->cells[i]->type = LOAD_STATE_LOADED;
            }
        }
        if (drop) {
            old->cells[i]->type = LOAD_STATE_FREE;
            RR_heapFree(HEAP_CELLS, old->cells[i]->data);
            if (old->cells[i]->list != -1) {
                if (s_cell_lists[old->cells[i]->list] != NULL) {
                    RR_heapFree(HEAP_CELL_LISTS, s_cell_lists[old->cells[i]->list]);
                    s_cell_lists[old->cells[i]->list] = NULL;
                }
                old->cells[i]->list = -1;
            }
            old->cells[i]->data = NULL;
            if (g_scenery_cells[old->index[i]].data != NULL) {
                RR_heapFree(HEAP_SCENERY, g_scenery_cells[old->index[i]].data);
                g_scenery_cells[old->index[i]].data = NULL;
                g_scenery_cells[old->index[i]].state = LOAD_STATE_FREE;
            }
        }
    }
    // The new list: finishes the cell that has arrived and picks the one that has waited longest.
    // ORIGINAL BUG: it doesn't. All cells of the new list have just got this frame as their time, so none is older than
    // another, and the last missing one in the list is picked, wherever it is. The nearest cells can come late.
    // Probably meant: leave the time of cells that are already waiting alone.
    for (i = 0; i < count; i++) {
        if (cur->cells[i]->type == LOAD_STATE_FREE) {
            cur->cells[i]->time = frame;
            cur->cells[i]->type = LOAD_STATE_WANTED;
            if (cur->cells[i]->time == oldest) {
                pick = i;
            }
        } else if (cur->cells[i]->type == LOAD_STATE_WANTED) {
            if (cur->cells[i]->time <= oldest) {
                oldest = cur->cells[i]->time;
                pick = i;
            }
        } else if (cur->cells[i]->type == LOAD_STATE_LOADING) {
            waited = 1;
            if (osRecvMesg(&g_load_async_done_queue, NULL, OS_MESG_NOBLOCK) == 0) {
                s_cell_loading = 0;
                RR_cellSceneryLoad(index[i]);
                RR_cellModelsLoad(index[i]);
                RR_cellTexturesLoad(cur->cells[i]->data);
                RR_cellListMake(cur->cells[i]);
                cur->cells[i]->type = LOAD_STATE_LOADED;
            }
        }
    }
    // Starts loading it, one at a time.
    // ORIGINAL BUG (likely): waited is 0 if the cell being loaded is another view's, so with a split screen this view
    // starts a second load beside it. The messages that tell of the end don't say which load is done, so a view can
    // take the other's and use its cell before all of it is there. Probably meant: only clear it when the load is over.
    s_cell_loading &= waited;
    if (!s_cell_loading && pick != -1) {
        s_cell_loading = 1;
        cells = cur->cells;
        RR_loadAllocAsync(&cells[pick]->data, HEAP_CELLS, cells[pick]->size * 8, cells[pick]->rom);
        cells[pick]->type = LOAD_STATE_LOADING;
        cells[pick]->time = frame;
    }
}

// Loads the 3 x 3 cells around x, y at once, for a view, and waits for them: for a player who is put down somewhere
// else, or to look for the ground at a place while the race is prepared. First it frees all cells of the view's oldest
// list, wanted or not, with their display lists and scenery, and the textures that nothing uses any more.
// Then it loads those of the new cells that are free; with scenery set also what stands there, with textures set also
// the textures and the display list (a cell can't be drawn without them). A cell that already waits to be loaded is
// left to RR_worldUpdate. See ORIGINAL BUG below.
void RR_worldLoadAround(s32 view, f32 x, f32 y, u16 textures, u16 scenery) {
    CellList *cur;
    CellList *old;
    s32 *index;
    u32 frame = g_frame_count;
    s32 count = 0;
    s32 half;
    s32 cx;
    s32 cy;
    s32 i;
    s32 j;
    s32 drop;

    cur = &s_view_cells[s_world_updates[view] % PHASES][view];
    old = &s_view_cells[(s_world_updates[view] + 1) % PHASES][view];
    s_world_updates[view]++;
    index = cur->index;
    half = (g_grid_width * g_cell_size) >> 1;
    cx = (x * 4.0f + half) / g_cell_size;
    cy = (y * 4.0f + half) / g_cell_size;
    // ORIGINAL BUG: the results aren't used, so nothing is clamped. For a place in the grid's outermost cells it takes
    // cells outside the grid. Probably meant: cx = RR_clampI(cx, 3, 66), and cy the same way.
    RR_clampI(cx, 3, 66);
    RR_clampI(cy, 3, 66);
    s_view_cells_now = cur;
    for (i = -1; i < 2; i++) {
        for (j = -1; j < 2; j++) {
            index[count] = (cx + i) * g_grid_width + (cy + j);
            if (index[count] < 0) {
                index[count] = 0;
            }
            cur->cells[count] = &g_grid_cells[index[count]];
            cur->cells[count]->time = frame;
            count++;
        }
    }
    cur->count = count;
    for (i = 0; i < old->count; i++) {
        drop = 0;
        if (old->cells[i]->type == LOAD_STATE_LOADED) {
            drop = 1;
        } else if (old->cells[i]->type == LOAD_STATE_WANTED) {
            old->cells[i]->type = LOAD_STATE_FREE;
        } else if (old->cells[i]->type == LOAD_STATE_LOADING) {
            osRecvMesg(&g_load_async_done_queue, NULL, OS_MESG_BLOCK);
            drop = 1;
            s_cell_loading = 0;
            old->cells[i]->type = LOAD_STATE_LOADED;
        }
        if (drop) {
            old->cells[i]->type = LOAD_STATE_FREE;
            RR_heapFree(HEAP_CELLS, old->cells[i]->data);
            if (old->cells[i]->list != -1) {
                if (s_cell_lists[old->cells[i]->list] != NULL) {
                    RR_heapFree(HEAP_CELL_LISTS, s_cell_lists[old->cells[i]->list]);
                    s_cell_lists[old->cells[i]->list] = NULL;
                }
                old->cells[i]->list = -1;
            }
            old->cells[i]->data = NULL;
            if (g_scenery_cells[old->index[i]].data != NULL) {
                RR_heapFree(HEAP_SCENERY, g_scenery_cells[old->index[i]].data);
                g_scenery_cells[old->index[i]].data = NULL;
                g_scenery_cells[old->index[i]].state = LOAD_STATE_FREE;
            }
        }
    }
    RR_cellTexturesFree();
    for (i = 0; i < count; i++) {
        if (cur->cells[i]->type == LOAD_STATE_FREE) {
            cur->cells[i]->time = frame;
            cur->cells[i]->type = LOAD_STATE_WANTED;
            RR_loadAlloc(&cur->cells[i]->data, HEAP_CELLS, cur->cells[i]->size * 8, cur->cells[i]->rom);
            if (scenery) {
                RR_cellSceneryLoad(cur->index[i]);
                RR_cellModelsLoad(cur->index[i]);
            }
            if (textures) {
                RR_cellTexturesLoad(cur->cells[i]->data);
                RR_cellListMake(cur->cells[i]);
            }
            cur->cells[i]->type = LOAD_STATE_LOADED;
        }
    }
}

// Draws the track in the current view: the cells that RR_worldUpdate listed, then what stands in them. First pass:
// works out where each loaded cell is in the scene, tests its box against the view, and for one in sight calls its
// display list and writes its matrix and the list's end command. Second pass: the scenery of the cells in sight.
// UNUSED: view (never read; the current view is s_view_cells_now's).
void RR_worldDraw(s32 view) {
    CellList *list = s_view_cells_now;
    s32 count = list->count;
    u16 visible[32];
    CullBox box;
    GridCellData *data;
    s32 i;

    g_view_basis_loaded = -1;
    s_cell_mtx_buffer = g_view_mtx_buffer;
    s_cell_mtx_view = g_view_current;
    RR_envColorBlack();
    RR_viewLoadMatrices(VIEW_BASIS_TRACK);
    gDPSetPrimColor(g_gfx_head++, g_brightness, g_brightness, g_brightness, 0xFF);
    gSPSegment(g_gfx_head++, 5, s_cell_mtxs[s_cell_mtx_buffer][s_cell_mtx_view]);
    for (i = 0; i < count; i++) {
        if (list->cells[i]->type == LOAD_STATE_LOADED) {
            data = list->cells[i]->data;
            if (data != NULL) {
                data->pos.x = data->origin_x - s_world_origin.x;
                data->pos.y = data->origin_y - s_world_origin.y;
                data->pos.z = 0.0f;
                box.min_y = data->pos.y + data->box.min_y;
                box.max_y = data->pos.y + data->box.max_y;
                box.min_x = data->pos.x + data->box.min_x;
                box.max_x = data->pos.x + data->box.max_x;
                visible[i] = RR_cullBoxVisible(&box);
                if (visible[i]) {
                    gSPDisplayList(g_gfx_head++, s_cell_lists[list->cells[i]->list]);
                    RR_cellMatrixSet(list->cells[i]);
                    gSPEndDisplayList(s_cell_list_ends[list->cells[i]->list]);
                }
            }
        }
    }
    RR_primColorClear();
    RR_envColorWhite();
    g_combine_mode = COMBINE_MODE_NONE;
    g_texture_loaded = NULL;
    RR_viewLoadMatrices(VIEW_BASIS_NEAR);
    for (i = 0; i < count; i++) {
        if (list->cells[i]->type == LOAD_STATE_LOADED) {
            data = list->cells[i]->data;
            if (data != NULL && visible[i]) {
                RR_cellSceneryDraw(data->origin_x, data->origin_y, s_world_origin.x, s_world_origin.y);
            }
        }
    }
}

// Draws the current view's cells without their display lists: places each loaded cell in the scene and draws its
// triangles one by one, without testing whether it is in sight.
// UNUSED: nothing calls it.
void RR_worldDrawDirect(void) {
    CellList *list = s_view_cells_now;
    s32 count = list->count;
    GridCellData *data;
    s32 i;

    RR_envColorBlack();
    RR_viewLoadMatrices(VIEW_BASIS_TRACK);
    for (i = 0; i < count; i++) {
        if (list->cells[i]->type == LOAD_STATE_LOADED) {
            data = list->cells[i]->data;
            if (data != NULL) {
                data->pos.x = data->origin_x - s_world_origin.x;
                data->pos.y = data->origin_y - s_world_origin.y;
                data->pos.z = 0.0f;
                RR_cellDrawDirect(data);
            }
        }
    }
    RR_envColorWhite();
}

// Draws a cell without its display list: makes a matrix from its place and turn, with heights halved (a vertex's z
// counts half), then draws each part that has triangles, or the collision triangles if s_draw_collision is set.
// UNUSED: only RR_worldDrawDirect calls it, and nothing calls that.
void RR_cellDrawDirect(GridCellData *arg) {
    GridCellData *data = arg;
    f32 matrix[4][4];
    Mtx mtx;
    s32 count;
    s32 i;
    ObjRef *ref;
    ObjRef *refs;
    GridPart *part;

    if (data->type == NODE_TYPE_WORLD_CHUNK) {
        RR_quatToMatrix(&data->rot, &data->pos, matrix);
        matrix[2][0] *= 0.5f;
        matrix[2][1] *= 0.5f;
        matrix[2][2] *= 0.5f;
        matrix[2][3] *= 0.5f;
        s_in_cell_mtx = 1;
        RR_mtxF2L(matrix, &mtx);
        s_in_cell_mtx = 0;
        RR_mtxLoad(&mtx);
        count = data->part_count;
        refs = data->parts;
        if (!s_draw_collision) {
            for (i = 0; i < count; i++) {
                ref = &refs[i];
                part = (GridPart *)((u8 *)ref + ref->offset);
                ref->ptr = part;
                if (part->count != 0) {
                    RR_cellPartDraw(part, 0);
                }
            }
        } else {
            RR_cellDrawCollision((GridBlock *)((u8 *)data + data->block_offset), data);
        }
    }
}

// Draws a part of a cell, the triangles that share a texture: sets the texture up, then loads each mesh's vertices and
// adds its triangles, the odd one alone and the others in pairs, straight to the frame's display list.
// UNUSED: only RR_cellDrawDirect calls it, which is never reached.
void RR_cellPartDraw(GridPart *part, u32 flags) {
    Gfx *gfx;
    Mesh *mesh;
    s32 i;
    s32 tris_left;
    u16 *tri;
    Gfx *end;

    g_texture_loaded = NULL;
    // RR_textureFind only reads the texture slot, which is at the same place in both types.
    RR_textureSet((N64Polyset *)part, flags | TEXTURE_FROM_SHARED, NULL);
    gfx = g_gfx_head;
    mesh = part->meshes;
    for (i = part->count; i > 0; i--) {
        tris_left = mesh->tri_count;
        tri = (u16 *)((Mesh *)((u8 *)mesh + mesh->vtx_size))->vtx;
        gSPVertex(gfx++, mesh->vtx, mesh->vtx_count, 0);
        g_tris_drawn += tris_left;
        if (tris_left & 1) {
            gfx->w0 = TRI(G_TRI1, *tri);
            tris_left--;
            tri++;
            gfx++;
        }
        end = gfx + (tris_left >> 1);
        while (gfx != end) {
            gfx->w0 = TRI(G_TRI2, tri[0]);
            gfx->w1 = TRI(0, tri[1]);
            tri += 2;
            gfx++;
        }
        mesh = (Mesh *)((u8 *)mesh + mesh->size);
    }
    g_gfx_head = gfx;
}

// Draws the triangles that a cell has for collisions, in one plain colour: goes through the items of the cell and their
// groups, loads each group's vertices and adds its triangles, the odd one alone and the others in pairs. Made to look
// at while the game was developed (inferred).
// UNUSED: only RR_cellDrawDirect calls it, which is never reached.
void RR_cellDrawCollision(GridBlock *block, GridCellData *data) {
    Gfx *gfx = g_gfx_head;
    GridItem *item;
    TriGroup *group;
    u16 *tri;
    u16 *offsets;
    Vtx *vtx;
    Gfx *end;
    u32 i;
    u32 j;
    u32 tris_left;
    u32 odd;
    u32 count;
    u32 group_count;

    if (g_combine_mode != COMBINE_MODE_COLLISION) {
        gDPPipeSync(gfx++);
        gDPSetCombineMode(gfx++, G_CC_PRIMITIVE, G_CC_PASS2);
        gDPSetRenderMode(gfx++, G_RM_FOG_SHADE_A, G_RM_AA_ZB_OPA_SURF2);
        gDPSetTextureFilter(gfx++, G_TF_BILERP);
        gDPSetAlphaCompare(gfx++, G_AC_THRESHOLD);
        gDPSetBlendColor(gfx++, 255, 255, 255, 0);
        g_combine_mode = COMBINE_MODE_COLLISION;
    }
    count = block->count;
    offsets = block->offsets;
    for (i = 0; i < count; i++) {
        item = (GridItem *)((u8 *)block + offsets[i]);
        group_count = item->count;
        group = (TriGroup *)(item + 1);
        for (j = 0; j < group_count; j++) {
            tris_left = group->count;
            vtx = (Vtx *)((u8 *)data + group->vtx_offset);
            gSPVertex(gfx++, vtx, 32, 0);
            tri = group->tris;
            odd = tris_left & 1;
            if (odd) {
                gfx->w0 = TRI(G_TRI1, *tri);
                tris_left--;
                tri++;
                gfx++;
            }
            end = gfx + (tris_left >> 1);
            while (gfx != end) {
                gfx->w0 = TRI(G_TRI2, tri[0]);
                gfx->w1 = TRI(0, tri[1]);
                tri += 2;
                gfx++;
            }
            group = (TriGroup *)(tri + odd);
        }
    }
    g_gfx_head = gfx;
}

// Draws the things that stand in the cell at x, y (ground units): goes through the cell's 8 x 8 squares and the items
// of each that are to be drawn. Each item's model is marked as used in this frame, placed in the scene, trees turned to
// face the camera, and drawn if it is near enough and in view. One whose model isn't loaded has it loaded now, and is
// drawn from the next frame on.
// UNUSED: scene_x, scene_y (the scene's middle, never read).
void RR_cellSceneryDraw(f32 x, f32 y, f32 scene_x, f32 scene_y) {
    s32 half = (g_grid_width * g_cell_size) >> 1;
    s32 cx = (x + half) / g_cell_size;
    s32 cy = (y + half) / g_cell_size;
    SceneryBlock *block = g_scenery_cells[cx * g_grid_width + cy].data;
    SceneryList *list;
    SceneryItem *item;
    DfEnt *def;
    Node *node;
    u16 *square;
    u16 *item_offset;
    s32 i;
    s32 j;
    s32 model;

    if (block != NULL) {
        square = block->lists;
        for (i = 0; i < 64; i++, square++) {
            if (*square != 0) {
                list = (SceneryList *)((u8 *)square + *square);
                item_offset = list->items;
                for (j = 0; j < list->draw_count; j++, item_offset++) {
                    item = (SceneryItem *)((u8 *)item_offset - *item_offset);
                    def = g_road_object_defs[item->kind];
                    model = RR_modelIndex(def->model_group, def->model);
                    if (g_frame_count > g_models[model].time) {
                        g_models[model].time = g_frame_count;
                    }
                    node = s_model_nodes[model];
                    if (node != NULL) {
                        if (def->model_group == MODEL_GROUP_TREES) {
                            RR_nodeToSceneFacing(node, &item->pos, &item->rot, VIEW_BASIS_FAR);
                        } else {
                            RR_nodeToScene(node, &item->pos, &item->rot, VIEW_BASIS_FAR);
                        }
                        if (!(node->flags & NODE_FLAG_HIDDEN) && RR_cullPointVisible(&item->pos)) {
                            RR_modelDraw(node, 0);
                        }
                    } else {
                        if (g_models[model].ptr == NULL) {
                            RR_loadAlloc(&g_models[model], HEAP_MODELS, g_models[model].size, g_models[model].rom);
                        }
                        if (s_model_nodes[model] == NULL) {
                            s_model_nodes[model] = RR_nodeListBuild(
                                (ModelObj *)((u8 *)g_models[model].ptr + g_models[model].ptr->tree * 8));
                        }
                    }
                }
            }
        }
    }
}

// Adds a part of a cell to the list that RR_cellListMeasure measures: the commands for its texture, then for each mesh
// its vertices and its triangles, the odd one alone and the others in pairs. Moves *gfx on and counts the textures in
// *count. Must write just as many commands as RR_cellPartBuild.
void RR_cellPartMeasure(GridPart *part, u32 flags, Gfx **gfx, s16 *count) {
    Mesh *mesh;
    s32 i;
    s32 tris_left;
    u16 *tri;
    Gfx *end;

    g_texture_loaded = NULL;
    RR_textureSetMeasure((N64Polyset *)part, flags | TEXTURE_FROM_SHARED, NULL, gfx, count);
    mesh = part->meshes;
    for (i = part->count; i > 0; i--) {
        tris_left = mesh->tri_count;
        tri = (u16 *)((Mesh *)((u8 *)mesh + mesh->vtx_size))->vtx;
        gSPVertex((*gfx)++, mesh->vtx, mesh->vtx_count, 0);
        g_tris_drawn += tris_left;
        if (tris_left & 1) {
            (*gfx)->w0 = TRI(G_TRI1, *tri);
            tris_left--;
            tri++;
            (*gfx)++;
        }
        end = *gfx + (tris_left >> 1);
        while (*gfx != end) {
            (*gfx)->w0 = TRI(G_TRI2, tri[0]);
            (*gfx)->w1 = TRI(0, tri[1]);
            tri += 2;
            (*gfx)++;
        }
        mesh = (Mesh *)((u8 *)mesh + mesh->size);
    }
}

// Measures how large a cell's display list will be: builds it in the scratch buffer (a matrix, all parts with
// triangles, the end) and returns its size in bytes. Also counts its matrices and textures for the caller, and turns
// the parts' offsets into addresses.
s32 RR_cellListMeasure(GridCellData *data, s32 *mtx_count, s16 *tex_count) {
    Gfx *buf = g_scratch_gfx;
    Gfx *gfx = buf;
    s32 count;
    s32 i;
    ObjRef *ref;
    ObjRef *refs;
    GridPart *part;

    *mtx_count = 0;
    *tex_count = 0;
    g_combine_mode = COMBINE_MODE_NONE;
    g_texture_loaded = NULL;
    if (data->type == NODE_TYPE_WORLD_CHUNK) {
        gSPMatrixSeg(gfx++, 0, G_MTX_MODELVIEW | G_MTX_MUL | G_MTX_NOPUSH);
        (*mtx_count)++;
        count = data->part_count;
        refs = data->parts;
        for (i = 0; i < count; i++) {
            ref = &refs[i];
            part = (GridPart *)((u8 *)ref + ref->offset);
            ref->ptr = part;
            if (part->count != 0) {
                RR_cellPartMeasure(part, 0, &gfx, tex_count);
            }
        }
    }
    gSPEndDisplayList(gfx++);
    return (u8 *)gfx - (u8 *)buf;
}

// Sets up the object's texture (or none) in a cell's display list, and moves *gfx on. As RR_textureSetBuild, but the
// texture is loaded from its own address. Finds the texture (loading it if needed) and sets how it is mixed; the
// commands that load it are left out if it is the one loaded last, unless it is animated.
void RR_cellTextureSet(N64Polyset *obj, u32 flags, Texture *tex, Gfx **gfx) {
    Texture *found = NULL;
    s8 masks;
    s8 maskt;
    u8 *texels;

    if (RR_textureFind(obj, flags, tex, &found)) {
        texels = found->texels;
        RR_textureSetCombine(found, gfx, flags);
        if (texels != g_texture_loaded) {
            gDPPipeSync((*gfx)++);
            if (!(found->flags & TEXTURE_FLAG_ANIMATED)) {
                g_texture_loaded = texels;
            }
            gSPTexture((*gfx)++, 0x8000, 0x8000, G_ON);
            RR_textureMasks(found, &masks, &maskt);
            RR_textureLoad(found, texels, gfx, masks, maskt);
        }
    } else {
        gSPTexture((*gfx)++, 0, 0, G_OFF);
        SET_COMBINE_UNTEXTURED((*gfx)++);
    }
}

// Adds a part of a cell to its display list: the commands for its texture, then for each mesh its vertices and its
// triangles, the odd one alone and the others in pairs. Moves *gfx on. The same as RR_cellPartMeasure, but it doesn't
// count.
void RR_cellPartBuild(GridPart *part, u32 flags, Gfx **gfx) {
    Mesh *mesh;
    s32 i;
    s32 tris_left;
    u16 *tri;
    Gfx *end;

    g_texture_loaded = NULL;
    RR_cellTextureSet((N64Polyset *)part, flags | TEXTURE_FROM_SHARED, NULL, gfx);
    mesh = part->meshes;
    for (i = part->count; i > 0; i--) {
        tris_left = mesh->tri_count;
        tri = (u16 *)((Mesh *)((u8 *)mesh + mesh->vtx_size))->vtx;
        gSPVertex((*gfx)++, mesh->vtx, mesh->vtx_count, 0);
        g_tris_drawn += tris_left;
        if (tris_left & 1) {
            (*gfx)->w0 = TRI(G_TRI1, *tri);
            tris_left--;
            tri++;
            (*gfx)++;
        }
        end = *gfx + (tris_left >> 1);
        while (*gfx != end) {
            (*gfx)->w0 = TRI(G_TRI2, tri[0]);
            (*gfx)->w1 = TRI(0, tri[1]);
            tri += 2;
            (*gfx)++;
        }
        mesh = (Mesh *)((u8 *)mesh + mesh->size);
    }
}

// Builds a cell's display list in gfx, which has room for what RR_cellListMeasure measured: loads its matrix, adds all
// parts that have triangles, ends the list. The matrix is number list of segment 5, so that the same display list works
// for each view: RR_worldDraw points the segment at the view's matrices.
void RR_cellListBuild(GridCellData *data, Gfx *gfx, s32 list) {
    s16 slot = list;
    s32 count;
    s32 i;
    ObjRef *ref;
    ObjRef *refs;
    GridPart *part;

    g_combine_mode = COMBINE_MODE_NONE;
    g_texture_loaded = NULL;
    if (data->type == NODE_TYPE_WORLD_CHUNK) {
        gSPMatrixSeg(gfx++, SEG_ADDR(SEGMENT_MATRICES) + slot * sizeof(Mtx),
                     G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_NOPUSH);
        count = data->part_count;
        refs = data->parts;
        for (i = 0; i < count; i++) {
            ref = &refs[i];
            part = (GridPart *)((u8 *)ref + ref->offset);
            ref->ptr = part;
            if (part->count != 0) {
                RR_cellPartBuild(part, 0, &gfx);
            }
        }
    }
    gSPEndDisplayList(gfx++);
}

// Makes a cell's display list, once its data and textures are loaded: takes the first free place in s_cell_lists,
// measures the list, allocates it, notes where its end command is and builds it. It doesn't check whether there is a
// free place; with 96 there always should be one.
void RR_cellListMake(GridCell *cell) {
    s32 mtx_count;          // UNUSED: RR_cellListMeasure fills in both counts, never read
    s16 tex_count;          // UNUSED: the same
    s32 slot = -1;
    s32 size;
    s32 i;

    for (i = 0; i < CELL_LISTS; i++) {
        if (s_cell_lists[i] == NULL) {
            slot = i;
            cell->list = slot;
            break;
        }
    }
    size = RR_cellListMeasure(cell->data, &mtx_count, &tex_count);
    s_cell_lists[slot] = RR_heapAlloc(HEAP_CELL_LISTS, size);
    s_cell_list_ends[slot] = (Gfx *)((u8 *)s_cell_lists[slot] + size) - 1;
    RR_cellListBuild(cell->data, s_cell_lists[slot], slot);
}

// Writes the cell's matrix for the view being drawn, where its display list looks for it: made from the cell's place
// and turn, with heights halved (a vertex's z counts half).
void RR_cellMatrixSet(GridCell *cell) {
    f32 matrix[4][4];
    GridCellData *data = cell->data;
    Mtx *mtx = &s_cell_mtxs[s_cell_mtx_buffer][s_cell_mtx_view][cell->list];

    RR_quatToMatrix(&data->rot, &data->pos, matrix);
    matrix[2][0] *= 0.5f;
    matrix[2][1] *= 0.5f;
    matrix[2][2] *= 0.5f;
    matrix[2][3] *= 0.5f;
    RR_mtxF2L(matrix, mtx);
}
