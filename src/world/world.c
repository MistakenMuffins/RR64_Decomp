// The track cells around the players (0x8007A3E0 - 0x8007D8D0): loads their ground, textures, roadside
// objects and models from ROM when they come near, forgets them again, and draws them.
#include "common.h"
#include "body.h"
#include "gfx.h"
#include "load.h"
#include "model.h"
#include "obj.h"
#include "road.h"
#include "scenery.h"
#include "sched.h"
#include "state.h"
#include "view.h"
#include "world.h"

#define PHASES 3            // cell lists kept per view: this frame's and the two before
#define CELL_LISTS 96       // display lists for cells

// Size of a file before its table.
#define HEADER_SIZE(file, entry) (sizeof(file) - sizeof(entry))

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
    s32 count;              // of the things in the cell
    s32 size;
} SceneryHdr;

// The cells that a view needs.
typedef struct CellList {
    GridCell *cells[31];
    s32 index[31];          // 0x7C, in g_grid_cells
    s32 count;              // 0xF8
} CellList; // 0xFC

void RR_heapFree(s32 heap, void *ptr);
void *RR_heapAlloc(s32 heap, u32 size);
Node *RR_nodeListBuild(ModelObj *obj);
void RR_nodeRemoveList(Node *n);
void RR_nodeToScene(Node *n, Vec3f *pos, Vec4f *rot, s32 scale);
void RR_nodeToSceneFacing(Node *n, Vec3f *pos, Vec4f *rot, s32 scale);
void RR_loadAllocAsync(void *dst, s32 heap, s32 size, u32 rom);
f32 RR_clampF(f32 x, f32 min, f32 max);
s32 RR_clampI(s32 x, s32 lo, s32 hi);
f32 RR_atan2Fast(f32 y, f32 x);
f32 RR_angleWrap(f32 a);
void RR_quatToMatrix(Vec4f *q, Vec3f *pos, f32 m[4][4]);
void RR_mtxLoad(Mtx *m);
void RR_viewLoadMatrices(s32 i);
void RR_envColorBlack(void);
void RR_envColorWhite(void);
void RR_primColorClear(void);

extern TrackFile s_track_file_rom;    // cartridge addresses: the track file,
extern u8 s_models_rom;           // the models (scalar u8: see -G1 in tools/egcs_cc.sh)
extern u8 s_scenery_rom;           // and the scenery

extern s32 g_view_current;
extern s32 g_brightness;
extern u16 g_untextured_hidden;
extern s32 g_view_mtx_buffer;          // matrix buffer
extern s32 g_view_basis_loaded;          // basis whose matrices are loaded
extern s32 g_split_screen;          // view layout
extern u32 s_world_updates[4];       // per view: updates done
extern s32 s_model_count;          // models in g_models
extern u16 s_cell_loading;          // set: a cell is being loaded
extern f32 s_world_view_angle;          // direction the camera looks in
extern s32 s_cells_behind;
extern s32 s_cells_beside;
extern u16 s_draw_collision;          // set: draw the cells from their collision triangles
extern s32 s_model_group_sizes[];
extern OSMesgQueue g_load_async_done_queue;  // loads done that nobody waited for
extern s32 g_tris_drawn;
extern Gfx g_scratch_gfx[];        // scratch list, to measure
extern Mtx *s_cell_mtxs[2][4];   // cell matrices: buffer, view
extern u16 s_in_cell_mtx;
extern Gfx *s_cell_lists[CELL_LISTS];
extern Vec3f s_world_origin;        // middle of the camera's cell
extern s32 s_view_cell_x;          // the camera's cell
extern s32 s_view_cell_y;
extern s32 s_shared_texture_count;
extern u16 s_cell_waiting;          // set while waiting for a cell to load
extern TrackFile *s_track_file;
extern SceneryFile *s_scenery_file;
extern CellList s_view_cells[PHASES][4];
extern s32 s_cell_mtx_view;          // view and matrix buffer being drawn
extern s32 s_cell_mtx_buffer;
extern TrackFile *s_track_file_base;
extern ModelFile *s_model_file;
extern Node *s_model_nodes[];      // the models' node lists
extern CellList *s_view_cells_now;    // the current view's
extern Gfx *s_cell_list_ends[CELL_LISTS]; // the end commands of s_cell_lists

void RR_cellDrawDirect(GridCellData *data);
void RR_cellPartDraw(GridPart *part, u32 flags);
void RR_cellDrawCollision(GridBlock *block, GridCellData *data);
void RR_cellSceneryDraw(f32 x, f32 y, f32 scene_x, f32 scene_y);
void RR_cellListMake(GridCell *cell);
void RR_cellMatrixSet(GridCell *cell);

void func_8007A3E0(void) {
}

// Loads the track file's table of textures and cells.
void RR_worldInit(void) {
    FileEntry *e;
    s32 i;
    s32 j;

    s_world_updates[0] = 0;
    s_world_updates[1] = 0;
    s_world_updates[2] = 0;
    s_world_updates[3] = 0;
    RR_loadAlloc(&s_track_file, HEAP_GENERAL, HEADER_SIZE(TrackFile, FileEntry), (u32)&s_track_file_rom);
    s_track_file_base = s_track_file;
    g_world_size = s_track_file->size;
    g_grid_width = s_track_file->width;
    g_cell_size = s_track_file->cell_size;
    s_shared_texture_count = s_track_file->texture_count;
    g_grid_sub_shift = s_track_file->sub_shift;
    RR_heapFree(HEAP_GENERAL, s_track_file);
    RR_loadAlloc(&s_track_file, HEAP_GENERAL,
                  (s_shared_texture_count + g_grid_width * g_grid_width) * sizeof(FileEntry) + HEADER_SIZE(TrackFile, FileEntry),
                  (u32)&s_track_file_rom);
    s_track_file_base = s_track_file;
    e = s_track_file->entries;
    g_grid_cells = RR_heapAlloc(HEAP_GENERAL, g_grid_width * g_grid_width * sizeof(GridCell));
    g_shared_textures = RR_heapAlloc(HEAP_GENERAL, s_shared_texture_count * sizeof(SharedTexture));
    for (i = 0; i < s_shared_texture_count; i++) {
        g_shared_textures[i].ptr = NULL;
        g_shared_textures[i].state = LOAD_STATE_FREE;
        g_shared_textures[i].rom = (u8 *)&e[i] - (u8 *)s_track_file_base + e[i].offset + (u32)&s_track_file_rom;
        g_shared_textures[i].size = e[i].size >> 3;
        g_shared_textures[i].time = 0;
    }
    for (i = 0; i < g_grid_width; i++) {
        for (j = 0; j < g_grid_width; j++) {
            if (e[s_shared_texture_count + (i * g_grid_width + j)].offset != 0) {
                g_grid_cells[i * g_grid_width + j].data = NULL;
                g_grid_cells[i * g_grid_width + j].type = LOAD_STATE_FREE;
                g_grid_cells[i * g_grid_width + j].list = -1;
                g_grid_cells[i * g_grid_width + j].rom =
                    (u8 *)&e[s_shared_texture_count + (i * g_grid_width + j)] - (u8 *)s_track_file_base +
                    e[s_shared_texture_count + (i * g_grid_width + j)].offset + (u32)&s_track_file_rom;
                g_grid_cells[i * g_grid_width + j].size = e[s_shared_texture_count + (i * g_grid_width + j)].size >> 3;
            } else {
                g_grid_cells[i * g_grid_width + j].data = NULL;
                g_grid_cells[i * g_grid_width + j].type = LOAD_STATE_EMPTY;
                g_grid_cells[i * g_grid_width + j].list = -1;
                g_grid_cells[i * g_grid_width + j].rom = 0;
                g_grid_cells[i * g_grid_width + j].size = 0;
            }
        }
    }
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 31; j++) {
            s_view_cells[0][i].cells[j] = NULL;
            s_view_cells[1][i].cells[j] = NULL;
            s_view_cells[2][i].cells[j] = NULL;
        }
        s_view_cells[0][i].count = 0;
        s_view_cells[1][i].count = 0;
        s_view_cells[2][i].count = 0;
    }
    func_8007A3E0();
    RR_heapFree(HEAP_GENERAL, s_track_file_base);
    for (i = 0; i < 4; i++) {
        s_cell_mtxs[0][i] = RR_heapAlloc(HEAP_GENERAL, CELL_LISTS * sizeof(Mtx));
        s_cell_mtxs[1][i] = RR_heapAlloc(HEAP_GENERAL, CELL_LISTS * sizeof(Mtx));
    }
}

// Loads the table of the roadside objects' models.
void RR_sceneryModelsInit(void) {
    s32 i;
    s32 n;
    s32 size;
    FileEntry *e;
    ModelFile *file;

    file = s_model_file;
    n = file->count;
    s_model_count = n;
    size = n * sizeof(FileEntry) + HEADER_SIZE(ModelFile, FileEntry);
    RR_heapFree(HEAP_GENERAL, file);
    RR_loadAlloc(&s_model_file, HEAP_GENERAL, size, (u32)&s_models_rom);
    file = s_model_file;
    e = file->entries;
    for (i = 0; i < n; i++) {
        g_models[i].ptr = NULL;
        g_models[i].rom = (u8 *)&e[i] - (u8 *)file + e[i].offset + (u32)&s_models_rom;
        g_models[i].size = e[i].size;
        g_models[i].time = 0;
        s_model_nodes[i] = NULL;
    }
    RR_heapFree(HEAP_GENERAL, s_model_file);
}

// Loads the tables of the scenery and of its models.
void RR_sceneryInit(void) {
    SceneryHdr *hdr;
    SceneryFile *file;
    s32 *offsets;
    u32 i;
    u32 j;
    s32 n;
    u32 entry;              // cartridge address of offsets[n]

    if (s_model_file != NULL) {
        RR_heapFree(HEAP_GENERAL, s_model_file);
    }
    RR_loadAlloc(&s_model_file, HEAP_GENERAL, HEADER_SIZE(ModelFile, FileEntry), (u32)&s_models_rom);
    RR_loadAlloc(&s_scenery_file, HEAP_GENERAL,
                  g_grid_width * g_grid_width * sizeof(s32) + HEADER_SIZE(SceneryFile, s32),
                  (u32)&s_scenery_rom);
    RR_sceneryModelsInit();
    file = s_scenery_file;
    offsets = file->offsets;
    g_scenery_cells = RR_heapAlloc(HEAP_GENERAL, g_grid_width * g_grid_width * sizeof(SceneryCell));
    for (i = 0; i < g_grid_width; i++) {
        for (j = 0; j < g_grid_width; j++) {
            n = j * g_grid_width + i;
            if (offsets[n] != 0) {
                g_scenery_cells[n].data = NULL;
                g_scenery_cells[n].state = LOAD_STATE_FREE;
                entry = (u32)((SceneryFile *)&s_scenery_rom)->offsets + n * sizeof(offsets[0]);
                g_scenery_cells[n].rom = entry + offsets[n];
                RR_loadAlloc(&hdr, HEAP_GENERAL, sizeof(SceneryHdr), g_scenery_cells[n].rom);
                g_scenery_cells[n].size = hdr->size;
                RR_heapFree(HEAP_GENERAL, hdr);
            } else {
                g_scenery_cells[n].data = NULL;
                g_scenery_cells[n].state = LOAD_STATE_EMPTY;
                g_scenery_cells[n].rom = 0;
                g_scenery_cells[n].size = 0;
            }
        }
    }
    RR_heapFree(HEAP_GENERAL, file);
}

// Loads the scenery of cell i.
void RR_cellSceneryLoad(s32 i) {
    SceneryCell *c = &g_scenery_cells[i];

    if (c->state == LOAD_STATE_FREE) {
        RR_loadAlloc(&c->data, HEAP_SCENERY, c->size, c->rom);
        c->state = LOAD_STATE_LOADED;
    }
}

// Forgets all cells and textures; with models set, the roadside objects' models too.
void RR_worldReset(u16 models) {
    s32 i;
    s32 j;

    s_world_updates[0] = 0;
    s_world_updates[1] = 0;
    s_world_updates[2] = 0;
    s_world_updates[3] = 0;
    if (s_cell_loading) {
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

// Forgets the textures (a fifth of them each frame) that weren't drawn lately and that no listed cell uses.
void RR_worldTexturesExpire(void) {
    SharedTexture *tex = g_shared_textures;
    u32 frame = g_frame_count;
    s32 views = 1;
    s32 i;
    s32 view;
    s32 phase;
    s32 k;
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
                    for (k = 0; k < list->count; k++) {
                        data = list->cells[k]->data;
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

// Forgets all textures that no listed cell uses.
void RR_cellTexturesFree(void) {
    SharedTexture *tex = g_shared_textures;
    s32 views = 1;
    s32 i;
    s32 view;
    s32 phase;
    s32 k;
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
                    for (k = 0; k < list->count; k++) {
                        data = list->cells[k]->data;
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

// Index in g_models of model id of a group.
s32 RR_modelIndex(s32 group, s32 id) {
    s32 i;
    s32 n = 0;

    for (i = 0; i < group; i++) {
        n += s_model_group_sizes[i];
    }
    return n + id;
}

// Forgets the models (a fifth of them each frame) that weren't drawn lately and that no listed cell's scenery uses.
void RR_worldModelsExpire(void) {
    u32 frame = g_frame_count;
    s32 views = 1;
    s32 i;
    s32 view;
    s32 phase;
    s32 k;
    s32 n;
    s32 count;
    SceneryBlock *block;
    DfEnt *d;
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
                    for (k = 0; k < list->count; k++) {
                        block = g_scenery_cells[list->index[k]].data;
                        if (block != NULL) {
                            count = block->count;
                            for (n = 0; n < count; n++) {
                                d = g_road_object_defs[block->items[n].kind];
                                if (i == RR_modelIndex(d->model_group, d->model)) {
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
            g_shared_textures[i].time = 0;     // the ROM does this: a texture's time, not the model's
        }
    next:;
    }
}

// Finds the cell that at is in; makes at and eye count from its middle, which goes to out.
void RR_worldSetOrigin(Vec3f *eye, Vec3f *at, Vec3f *out) {
    f32 *x = &out->x;
    f32 *y = &out->y;

    RR_clampF(at->x, -31000.0f, 31000.0f);
    RR_clampF(at->y, -31000.0f, 31000.0f);
    s_view_cell_x = (at->x * 4.0f + ((g_grid_width * g_cell_size) >> 1)) / g_cell_size;
    s_view_cell_y = (at->y * 4.0f + ((g_grid_width * g_cell_size) >> 1)) / g_cell_size;
    *x = s_view_cell_x * g_cell_size - ((g_grid_width * g_cell_size) >> 1) + (g_cell_size >> 1);
    *y = s_view_cell_y * g_cell_size - ((g_grid_width * g_cell_size) >> 1) + (g_cell_size >> 1);
    out->z = 0.0f;
    RR_vec3Copy(out, &s_world_origin);
    RR_vec3Scale(out, out, 0.25f);
    RR_vec3Sub(at, out, at);
    RR_vec3Sub(eye, out, eye);
    s_world_view_angle = RR_angleWrap(RR_atan2Fast(at->x - eye->x, at->y - eye->y));
}

// Loads the textures of a cell.
void RR_cellTexturesLoad(GridCellData *data) {
    SharedTexture *tex = g_shared_textures;
    u32 *bits;
    s32 i;
    s32 j;

    for (i = 0; i < 40; i++) {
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

// Loads the models of cell i's scenery.
void RR_cellModelsLoad(s32 i) {
    SceneryBlock *block = g_scenery_cells[i].data;
    s32 count;
    s32 n;
    s32 id;
    DfEnt *d;

    if (block != NULL) {
        count = block->count;
        for (n = 0; n < count; n++) {
            d = g_road_object_defs[block->items[n].kind];
            id = RR_modelIndex(d->model_group, d->model);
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

// Lists the cells that a view needs, forgets those of its oldest list that no view wanted since, and
// loads one of the others without waiting for it.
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
    s32 n;
    u32 frame;
    s32 behind;
    s32 beside;
    f32 angle;
    f32 dist;
    s32 far;
    s32 i;
    s32 j;
    s32 drop;

    min_x = 0;
    max_x = 0;
    max_y = 0;
    min_y = 0;
    pick = -1;
    waited = 0;
    n = 0;
    updates = s_world_updates[view];
    oldest = frame = g_frame_count;
    beside = s_cells_beside;
    cur = &s_view_cells[updates % PHASES][view];
    old = &s_view_cells[(updates + 1) % PHASES][view];
    angle = s_world_view_angle;
    behind = s_cells_behind;
    dist = RR_viewGetFarScaled(VIEW_BASIS_TRACK);
    s_world_updates[view]++;
    if (dist >= 3000.0f) {
        far = 4;
    } else if (dist >= 2000.0f) {
        far = 3;
    } else {
        far = 1;
        if (dist >= 1000.0f) {
            far = 2;
        }
        beside = 1;
    }
    if (far != beside) {
        if (angle > -0.392 && angle <= 0.392) {
            min_x = -beside;
            max_x = beside;
            max_y = far;
            min_y = -behind;
        } else if (angle > 0.392 && angle <= 1.177) {
            min_x = -behind;
            max_x = far - 1;
            max_y = far - 1;
            min_y = -behind;
        } else if (angle > 1.177 && angle <= 1.963) {
            min_x = -behind;
            max_x = far;
            max_y = beside;
            min_y = -beside;
        } else if (angle > 1.963 && angle <= 2.749) {
            min_x = -behind;
            max_x = far - 1;
            max_y = behind;
            min_y = -far + 1;
        } else if (angle > 2.749 || angle <= -2.749) {
            min_x = -beside;
            max_x = beside;
            max_y = behind;
            min_y = -far;
        } else if (angle <= -0.392 && angle > -1.177) {
            min_x = -far + 1;
            max_x = behind;
            max_y = far - 1;
            min_y = -behind;
        } else if (angle <= -1.177 && angle > -1.963) {
            min_x = -far;
            max_x = behind;
            max_y = beside;
            min_y = -beside;
        } else if (angle <= -1.963 && angle > -2.749) {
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
    s_view_cells_now = cur;
    index = cur->index;
    for (i = min_x; i < max_x + 1; i++) {
        for (j = min_y; j < max_y + 1; j++) {
            index[n] = (s_view_cell_x + i) * g_grid_width + (s_view_cell_y + j);
            if (index[n] < 0) {
                index[n] = 0;
            }
            cur->cells[n] = &g_grid_cells[index[n]];
            cur->cells[n]->time = frame;
            n++;
        }
    }
    cur->count = n;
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
                // The ROM does this: the numbers come from the new list, the cells from the old one.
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
    for (i = 0; i < n; i++) {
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
    s_cell_loading &= waited;
    if (!s_cell_loading && pick != -1) {
        s_cell_loading = 1;
        cells = cur->cells;
        RR_loadAllocAsync(&cells[pick]->data, HEAP_CELLS, cells[pick]->size * 8, cells[pick]->rom);
        cells[pick]->type = LOAD_STATE_LOADING;
        cells[pick]->time = frame;
    }
}

// Loads the cells around x, y at once, for a view; with textures and with their scenery if those are set.
void RR_worldLoadAround(s32 view, f32 x, f32 y, u16 textures, u16 scenery) {
    CellList *cur;
    CellList *old;
    s32 *index;
    u32 frame = g_frame_count;
    s32 n = 0;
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
    RR_clampI(cx, 3, 66);
    RR_clampI(cy, 3, 66);
    s_view_cells_now = cur;
    for (i = -1; i < 2; i++) {
        for (j = -1; j < 2; j++) {
            index[n] = (cx + i) * g_grid_width + (cy + j);
            if (index[n] < 0) {
                index[n] = 0;
            }
            cur->cells[n] = &g_grid_cells[index[n]];
            cur->cells[n]->time = frame;
            n++;
        }
    }
    cur->count = n;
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
    for (i = 0; i < n; i++) {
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

// Draws the current view's cells that are in sight, then their scenery.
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
    g_combine_mode = 0;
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

// Draws the current view's cells without their display lists.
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

// Draws a cell without its display list.
void RR_cellDrawDirect(GridCellData *arg) {
    GridCellData *data = arg;
    f32 mf[4][4];
    Mtx mtx;
    s32 count;
    s32 i;
    ObjRef *ref;
    ObjRef *refs;
    GridPart *part;

    if (data->type == NODE_TYPE_WORLD_CHUNK) {
        RR_quatToMatrix(&data->rot, &data->pos, mf);
        mf[2][0] *= 0.5f;
        mf[2][1] *= 0.5f;
        mf[2][2] *= 0.5f;
        mf[2][3] *= 0.5f;
        s_in_cell_mtx = 1;
        RR_mtxF2L(mf, &mtx);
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

// Draws a part of a cell with its texture.
void RR_cellPartDraw(GridPart *part, u32 flags) {
    Gfx *gfx;
    Mesh *mesh;
    s32 i;
    s32 n;
    u16 *tri;
    Gfx *end;

    g_texture_loaded = NULL;
    // RR_textureFind only reads the texture slot, which is at the same place in both types.
    RR_textureSet((N64Polyset *)part, flags | TEXTURE_FROM_SHARED, NULL);
    gfx = g_gfx_head;
    mesh = part->meshes;
    for (i = part->count; i > 0; i--) {
        n = mesh->tri_count;
        tri = (u16 *)((Mesh *)((u8 *)mesh + mesh->vtx_size))->vtx;
        gSPVertex(gfx++, mesh->vtx, mesh->vtx_count, 0);
        g_tris_drawn += n;
        if (n & 1) {
            gfx->w0 = TRI(0x05000000, *tri);
            n--;
            tri++;
            gfx++;
        }
        end = gfx + (n >> 1);
        while (gfx != end) {
            gfx->w0 = TRI(0x06000000, tri[0]);
            gfx->w1 = TRI(0, tri[1]);
            tri += 2;
            gfx++;
        }
        mesh = (Mesh *)((u8 *)mesh + mesh->size);
    }
    g_gfx_head = gfx;
}

// Draws the triangles that a cell has for collisions.
void RR_cellDrawCollision(GridBlock *block, GridCellData *data) {
    Gfx *gfx = g_gfx_head;
    GridItem *item;
    TriGroup *group;
    u16 *tri;
    u16 *offs;
    Vtx *vtx;
    Gfx *end;
    u32 i;
    u32 j;
    u32 n;
    u32 odd;
    u32 count;
    u32 group_count;

    if (g_combine_mode != 10) {
        gDPPipeSync(gfx++);
        gCmd(gfx++, 0xFCFFFFFF, 0xFFFDF638);
        gCmd(gfx++, 0xE200001C, 0xC8112078);
        gCmd(gfx++, 0xE3001201, 0x2000);
        gCmd(gfx++, 0xE2001E01, 1);
        gCmd(gfx++, 0xF9000000, 0xFFFFFF00);
        g_combine_mode = 10;
    }
    count = block->count;
    offs = block->offsets;
    for (i = 0; i < count; i++) {
        item = (GridItem *)((u8 *)block + offs[i]);
        group_count = item->count;
        group = (TriGroup *)(item + 1);
        for (j = 0; j < group_count; j++) {
            n = group->count;
            vtx = (Vtx *)((u8 *)data + group->vtx_offset);
            gSPVertex(gfx++, vtx, 32, 0);
            tri = group->tris;
            odd = n & 1;
            if (odd) {
                gfx->w0 = TRI(0x05000000, *tri);
                n--;
                tri++;
                gfx++;
            }
            end = gfx + (n >> 1);
            while (gfx != end) {
                gfx->w0 = TRI(0x06000000, tri[0]);
                gfx->w1 = TRI(0, tri[1]);
                tri += 2;
                gfx++;
            }
            group = (TriGroup *)(tri + odd);
        }
    }
    g_gfx_head = gfx;
}

// Draws the scenery of the cell at x, y, and loads the models it still needs.
void RR_cellSceneryDraw(f32 x, f32 y, f32 scene_x, f32 scene_y) {
    s32 half = (g_grid_width * g_cell_size) >> 1;
    s32 cx = (x + half) / g_cell_size;
    s32 cy = (y + half) / g_cell_size;
    SceneryBlock *block = g_scenery_cells[cx * g_grid_width + cy].data;
    SceneryList *list;
    SceneryItem *item;
    DfEnt *d;
    Node *node;
    u16 *sub;
    u16 *p;
    s32 i;
    s32 j;
    s32 id;

    if (block != NULL) {
        sub = block->lists;
        for (i = 0; i < 64; i++, sub++) {
            if (*sub != 0) {
                list = (SceneryList *)((u8 *)sub + *sub);
                p = list->items;
                for (j = 0; j < list->draw_count; j++, p++) {
                    item = (SceneryItem *)((u8 *)p - *p);
                    d = g_road_object_defs[item->kind];
                    id = RR_modelIndex(d->model_group, d->model);
                    if (g_frame_count > g_models[id].time) {
                        g_models[id].time = g_frame_count;
                    }
                    node = s_model_nodes[id];
                    if (node != NULL) {
                        if (d->model_group == MODEL_GROUP_TREES) {
                            RR_nodeToSceneFacing(node, &item->pos, &item->rot, VIEW_BASIS_FAR);
                        } else {
                            RR_nodeToScene(node, &item->pos, &item->rot, VIEW_BASIS_FAR);
                        }
                        if (!(node->flags & NODE_FLAG_HIDDEN) && RR_cullPointVisible(&item->pos)) {
                            RR_modelDraw(node, 0);
                        }
                    } else {
                        if (g_models[id].ptr == NULL) {
                            RR_loadAlloc(&g_models[id], HEAP_MODELS, g_models[id].size, g_models[id].rom);
                        }
                        if (s_model_nodes[id] == NULL) {
                            s_model_nodes[id] = RR_nodeListBuild(
                                (ModelObj *)((u8 *)g_models[id].ptr + g_models[id].ptr->tree * 8));
                        }
                    }
                }
            }
        }
    }
}

// Adds a part of a cell to the list that RR_cellListMeasure measures.
void RR_cellPartMeasure(GridPart *part, u32 flags, Gfx **gfx, s16 *count) {
    Mesh *mesh;
    s32 i;
    s32 n;
    u16 *tri;
    Gfx *end;

    g_texture_loaded = NULL;
    RR_textureSetMeasure((N64Polyset *)part, flags | TEXTURE_FROM_SHARED, NULL, gfx, count);
    mesh = part->meshes;
    for (i = part->count; i > 0; i--) {
        n = mesh->tri_count;
        tri = (u16 *)((Mesh *)((u8 *)mesh + mesh->vtx_size))->vtx;
        gSPVertex((*gfx)++, mesh->vtx, mesh->vtx_count, 0);
        g_tris_drawn += n;
        if (n & 1) {
            (*gfx)->w0 = TRI(0x05000000, *tri);
            n--;
            tri++;
            (*gfx)++;
        }
        end = *gfx + (n >> 1);
        while (*gfx != end) {
            (*gfx)->w0 = TRI(0x06000000, tri[0]);
            (*gfx)->w1 = TRI(0, tri[1]);
            tri += 2;
            (*gfx)++;
        }
        mesh = (Mesh *)((u8 *)mesh + mesh->size);
    }
}

// Builds the cell's list in the scratch buffer: counts its matrices and textures, returns its size in bytes.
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
    g_combine_mode = 0;
    g_texture_loaded = NULL;
    if (data->type == NODE_TYPE_WORLD_CHUNK) {
        gCmd(gfx++, 0xDA380001, 0);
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

// Sets up the object's texture (or none) in the list. As RR_textureSetBuild, but the texture is loaded from
// its own address.
void RR_cellTextureSet(N64Polyset *obj, u32 flags, Texture *tex, Gfx **gfx) {
    Texture *t = NULL;
    s8 masks;
    s8 maskt;
    u8 *texels;

    if (RR_textureFind(obj, flags, tex, &t)) {
        texels = t->texels;
        RR_textureSetCombine(t, gfx, flags);
        if (texels != g_texture_loaded) {
            gDPPipeSync((*gfx)++);
            if (!(t->flags & TEXTURE_FLAG_ANIMATED)) {
                g_texture_loaded = texels;
            }
            gSPTexture((*gfx)++, 0x8000, 0x8000, 2);
            RR_textureMasks(t, &masks, &maskt);
            RR_textureLoad(t, texels, gfx, masks, maskt);
        }
    } else {
        gSPTexture((*gfx)++, 0, 0, 0);
        if (g_untextured_hidden) {
            if (g_combine_mode != 1) {
                gDPPipeSync((*gfx)++);
                gCmd((*gfx)++, 0xFC5FDFFF, 0xFFFFFE38);
                gCmd((*gfx)++, 0xE200001C, 0xC8107858);
                g_combine_mode = 1;
            }
        } else if (g_combine_mode != 2) {
            gDPPipeSync((*gfx)++);
            gCmd((*gfx)++, 0xFCFFFFFF, 0xFFFE7838);
            gCmd((*gfx)++, 0xE200001C, 0xC8112230);
            g_combine_mode = 2;
        }
    }
}

// Adds a part of a cell to its list.
void RR_cellPartBuild(GridPart *part, u32 flags, Gfx **gfx) {
    Mesh *mesh;
    s32 i;
    s32 n;
    u16 *tri;
    Gfx *end;

    g_texture_loaded = NULL;
    RR_cellTextureSet((N64Polyset *)part, flags | TEXTURE_FROM_SHARED, NULL, gfx);
    mesh = part->meshes;
    for (i = part->count; i > 0; i--) {
        n = mesh->tri_count;
        tri = (u16 *)((Mesh *)((u8 *)mesh + mesh->vtx_size))->vtx;
        gSPVertex((*gfx)++, mesh->vtx, mesh->vtx_count, 0);
        g_tris_drawn += n;
        if (n & 1) {
            (*gfx)->w0 = TRI(0x05000000, *tri);
            n--;
            tri++;
            (*gfx)++;
        }
        end = *gfx + (n >> 1);
        while (*gfx != end) {
            (*gfx)->w0 = TRI(0x06000000, tri[0]);
            (*gfx)->w1 = TRI(0, tri[1]);
            tri += 2;
            (*gfx)++;
        }
        mesh = (Mesh *)((u8 *)mesh + mesh->size);
    }
}

// Builds the cell's list in gfx, with matrix list of segment 5.
void RR_cellListBuild(GridCellData *data, Gfx *gfx, s32 list) {
    s16 slot = list;
    s32 count;
    s32 i;
    ObjRef *ref;
    ObjRef *refs;
    GridPart *part;

    g_combine_mode = 0;
    g_texture_loaded = NULL;
    if (data->type == NODE_TYPE_WORLD_CHUNK) {
        gCmd(gfx++, 0xDA380003, SEG_ADDR(5) + slot * sizeof(Mtx));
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

// Makes a cell's display list, in the first free place.
void RR_cellListMake(GridCell *cell) {
    s32 mtx_count;
    s16 tex_count;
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

// Writes the cell's matrix for the view being drawn.
void RR_cellMatrixSet(GridCell *cell) {
    f32 mf[4][4];
    GridCellData *data = cell->data;
    Mtx *mtx = &s_cell_mtxs[s_cell_mtx_buffer][s_cell_mtx_view][cell->list];

    RR_quatToMatrix(&data->rot, &data->pos, mf);
    mf[2][0] *= 0.5f;
    mf[2][1] *= 0.5f;
    mf[2][2] *= 0.5f;
    mf[2][3] *= 0.5f;
    RR_mtxF2L(mf, mtx);
}
