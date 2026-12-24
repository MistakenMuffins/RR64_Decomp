#ifndef OBJ_H
#define OBJ_H

// Objects that find the track triangle under them through the world grid.

#include "common.h"
#include "model.h"
#include "view.h"

// One entry in a grid block's sorted list, followed by its triangle groups.
typedef struct GridItem {
    u16 key;
    u8 unk2;
    u8 count;
} GridItem;

// Triangles sharing a surface type. Each u16 packs three 5-bit vertex indices.
typedef struct TriGroup {
    u16 vtx_offset;
    u8 surface;
    u8 count;
    u16 tris[1];
} TriGroup;

typedef struct SurfaceInfo {
    f32 friction[3];        // 0 gripping, 1 sliding, 2 rolling drag
    f32 height;
    f32 bounce;             // 1 or more also makes sparks
} SurfaceInfo;

// List of items in one cell, sorted by key; offsets are from the block start.
typedef struct GridBlock {
    u8 pad0[0xC];
    u32 count;
    u16 offsets[1];
} GridBlock;

// A track cell's file: its ground model and the triangles for collisions.
typedef struct GridCellData {
    s32 type;               // 0x3F
    u8 pad4[8];
    u16 part_count;         // 0xC
    u16 unkE;
    s32 block_offset;
    s32 wall_offset;        // to an 8 x 8 table of WallList offsets, 0 = no walls
    u8 pad18[4];
    f32 origin_x;
    f32 origin_y;
    Vec4f rot;              // 0x24
    Vec3f pos;              // 0x34, in the scene
    CullBox box;            // 0x40, from pos
    u32 textures[40];       // 0x50, a bit for each shared texture it uses
    ObjRef parts[1];        // 0xF0, GridParts
} GridCellData;

// The triangles of a cell that share a texture; as N64Polyset, but with a shorter header.
typedef struct GridPart {
    u32 type;
    u8 pad4[0xA];
    u16 count;              // 0xE, meshes
    u8 pad10[2];
    u16 texture_slot;       // 0x12, index in the shared textures
    u8 pad14[4];
    Mesh meshes[1];         // 0x18
} GridPart;

typedef struct GridCell {
    GridCellData *data;
    u32 rom;
    u32 time;               // frame it was last wanted in
    u8 type;                // 1: may be loaded, 2: empty, 3: wanted, 4: loading, 5: loaded
    s8 list;                // 0xD, index in g_cell_lists (-1: none)
    u16 size;               // in 8-byte units
} GridCell;

typedef struct Obj {
    f32 x;
    f32 y;
    f32 z;
    f32 unkC;
    u8 cell_x;
    u8 cell_y;
    u8 sub_x;
    u8 sub_y;
    u16 key;
    u16 prev_key;
    u16 same_cell;          // 1: in the cell of the last lookup, so what was found then can be used
    u16 unk1A;
    GridBlock *block;
    GridBlock *prev_block;
    GridItem *item;
    GridItem *prev_item;
    GridCellData *cell;
    GridCellData *prev_cell;
    Vtx *tri[3];
    Vtx *prev_tri[3];
    Vec3f normal;
    Vec3f prev_normal;
    u16 surface;
    u16 prev_surface;
    u8 color[3];
} Obj;

extern SurfaceInfo g_surface_props[];  // per surface type. RR_propContactForces only matches with a name like this (docs/compiler.md)
extern s32 g_cell_size;
extern GridCell *g_grid_cells;    // cell table, g_grid_width x g_grid_width
extern s32 g_grid_sub_shift;
extern s32 g_grid_width;          // in cells
extern s32 g_world_size;          // world width

u16 RR_bitsInterleave(u8 a, u8 b);
s32 RR_vtxTriangleSample(Vtx *p, Vtx *o, Vtx *q, f32 x, f32 y, f32 *height, u8 *color);
void RR_vec3Cross(Vec3f *a, Vec3f *b, Vec3f *out);
f32 RR_vec3Normalize(Vec3f *v);
void RR_vec3Zero(Vec3f *v);
void RR_vec3Copy(Vec3f *src, Vec3f *dst);
s32 RR_objFindCell(Obj *o);
s32 RR_objFindItem(Obj *o);
u16 RR_objFindGround(Obj *o);
s32 RR_objUpdateGround(Obj *o);
s32 RR_objUpdateGroundReset(Obj *o, u16 reset);
void RR_objReset(Obj *o);
void RR_objCopy(Obj *src, Obj *dst);

#endif
