#ifndef OBJ_H
#define OBJ_H

// Objects that find the track triangle under them through the world grid (ground.c, ground_update.c).
#include "common.h"
#include "gfx/model.h"
#include "gfx/view.h"

#define NO_HEIGHT 3.402823466e+38f          // the largest float, for Obj.unused_max
#define CELL_TEXTURE_WORDS 40               // of 32 bits each, in GridCellData.textures

// One entry in a grid block's sorted list, followed by its triangle groups.
typedef struct GridItem {
    u16 key;
    u8 pad2;                // 0 in the ROM
    u8 count;
} GridItem;

// Triangles sharing a surface type. Each u16 packs three 5-bit vertex indices.
typedef struct TriGroup {
    u16 vtx_offset;
    u8 surface;
    u8 count;
    u16 tris[1];
} TriGroup;

// List of items in one cell, sorted by key; offsets are from the block start.
typedef struct GridBlock {
    u8 pad0[0xC];
    u32 count;
    u16 offsets[1];
} GridBlock;

// A track cell's file: its ground model and the triangles for collisions.
typedef struct GridCellData {
    s32 type;               // NODE_TYPE_WORLD_CHUNK
    u8 pad4[8];
    u16 part_count;         // 0xC
    u16 wall_count;
    s32 block_offset;
    s32 wall_offset;        // to an 8 x 8 table of WallList offsets, 0 = no walls
    u8 pad18[4];
    f32 origin_x;
    f32 origin_y;
    Vec4f rot;              // 0x24
    Vec3f pos;              // 0x34, in the scene
    CullBox box;            // 0x40, from pos
    u32 textures[CELL_TEXTURE_WORDS];      // 0x50, a bit for each shared texture it uses
    ObjRef parts[1];        // 0xF0, GridParts
} GridCellData;

// The triangles of a cell that share a texture; as N64Polyset, but with a shorter header.
typedef struct GridPart {
    u32 type;               // UNUSED: never read
    u8 pad4[0xA];
    u16 count;              // 0xE, meshes
    u8 pad10[2];
    u16 texture_slot;       // 0x12, index in the shared textures; RR_textureFind reads it, as N64Polyset.texture_slot
    u8 pad14[4];
    Mesh meshes[1];         // 0x18
} GridPart;

typedef struct GridCell {
    GridCellData *data;
    u32 rom;
    u32 time;               // frame it was last wanted in
    u8 type;                // LOAD_STATE_...
    s8 list;                // 0xD, index in s_cell_lists (-1: none)
    u16 size;               // in 8-byte units
} GridCell;

// Something that is looked for in the grid, and what was found: the prev_ members hold what was found before, which is
// tried first. Its x, y and z are in ground units, a quarter of a unit: 4 times a position.
typedef struct Obj {
    f32 x;
    f32 y;
    f32 z;
    f32 unused_max;         // UNUSED: set to the largest float, never read
    u8 cell_x;              // the grid cell it is in
    u8 cell_y;
    u8 sub_x;               // the square of that cell
    u8 sub_y;
    u16 key;                // GridItem.key of the square: sub_x and sub_y interleaved
    u16 prev_key;
    u16 same_cell;          // 1: in the cell of the last lookup, so what was found then can be used
    u16 unused_flag;        // UNUSED: cleared with same_cell, never set or read
    GridBlock *block;
    GridBlock *prev_block;
    GridItem *item;
    GridItem *prev_item;
    GridCellData *cell;
    GridCellData *prev_cell;
    Vtx *tri[3];            // the triangle under it (tri[0] NULL: none)
    Vtx *prev_tri[3];
    Vec3f normal;
    Vec3f prev_normal;
    u16 surface;            // SURFACE_...
    u16 prev_surface;
    u8 color[3];            // of the ground there
} Obj;

void RR_objInit(Obj *obj);              // nothing found yet
void RR_objReset(Obj *obj);             // forgets only what was found before
void RR_objCopy(Obj *src, Obj *dst);

// The three steps of a search; 0: nothing there.
s32 RR_objFindCell(Obj *obj);
s32 RR_objFindItem(Obj *obj);
u16 RR_objFindGround(Obj *obj);

// Keeping an object on the ground (ground_update.c).

s32 RR_objUpdateGround(Obj *obj);                   // 0: no ground there
s32 RR_objUpdateGroundReset(Obj *obj, u16 reset);   // with reset: forgets the last triangles first

#endif
