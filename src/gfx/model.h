#ifndef MODEL_H
#define MODEL_H

// Models: their node lists, the instances that show them, and drawing them (model_draw.c).
#include "common.h"
#include "gfx.h"

// A model's or node's position and rotation.
typedef struct Xform {
    Vec3f pos;
    Vec4f rot;
    s32 count;              // UNUSED: only written: entries in the buffer this one belongs to
} Xform; // 0x20

// An object of a model file's tree; what follows depends on the type (N64Group and N64Entity below,
// N64Shape in node.c).
typedef struct ModelObj {
    u32 type;               // NODE_TYPE_ number
} ModelObj;

// Relative link to a child object; resolved to a pointer while walking.
typedef struct ObjRef {
    s32 offset;
    s32 size;               // UNUSED: never read: in bytes
    void *ptr;
} ObjRef;

// A part of the model with its own transform.
typedef struct N64Group {
    u32 type;
    u8 pad4[0xC];
    u16 count;              // 0x10
    u8 pad12[4];
    u16 is_wheel;           // 1 for the wheels of the bikes' models, 0 for all else
    u16 count_18;           // entries of 0x18 bytes that follow; no model has any
    u8 pad1A[6];
    u16 count_10;           // the same, of 0x10 bytes
    u8 pad22[6];
    Vec4f rot;              // 0x28
    Vec3f pos;              // 0x38
    u8 pad44[0x14];
} N64Group;            // 0x58, followed by count_18 * 0x18 + count_10 * 0x10 bytes, then the children

// The root of a model's tree.
typedef struct N64Entity {
    u32 type;
    u8 pad4[8];
    s16 count;              // 0xC
    u8 padE[4];
    u16 basis;              // view basis it is drawn in, also its scale (g_view_far_scales)
    u8 pad14[4];
    Vec4f rot;              // 0x18
    Vec3f pos;              // 0x28
    u8 pad34[0xC];
    ObjRef children[1];     // 0x40
} N64Entity;

// A texture in a model file; the texels follow, then the palette.
typedef struct Texture {
    u8 pad0[0x20];
    u16 frame_count;        // 0x20
    u8 pad22[2];
    u16 flags;              // 0x24, TEXTURE_FLAG_ bits
    u16 palette;            // 0x26, from the texels
    f32 frame_time;         // 0x28
    u32 width;              // 0x2C
    u32 height;             // 0x30
    s16 frame;              // 0x34, the one shown now
    s16 bits;               // 0x36, per texel: 16, 8 or 4
    f32 time;               // 0x38, that it has been shown
    s32 frame_size;         // 0x3C, in bytes
    u8 texels[1];           // 0x40
} Texture;

// A texture shared by several models, loaded from ROM when first drawn.
typedef struct SharedTexture {
    Texture *ptr;
    u32 rom;
    u32 time;               // frame it was last drawn in
    u16 state;              // LOAD_STATE_FREE or LOAD_STATE_LOADED
    u16 size;               // in 8-byte units
} SharedTexture; // 0x10

typedef struct ModelHdr {
    u8 pad0[0xE];
    u16 tree;               // offset of the object tree, in 8-byte units
} ModelHdr;

// Model cache entry: pointer, ROM address, size, frame it expires.
typedef struct CacheEnt {
    ModelHdr *ptr;
    u32 rom;
    s32 size;
    s32 time;
} CacheEnt;

// Some vertices and the triangles between them; the triangles follow the vertices, three 5-bit indices each.
typedef struct Mesh {
    u16 tri_count;
    u16 vtx_count;
    u16 size;               // of all of it, in bytes
    u16 vtx_size;           // of the vertices, in bytes
    Vtx vtx[1];             // 0x8
} Mesh;

// A piece of a model with one texture (NODE_TYPE_POLYSET): meshes, each with its vertices and triangles.
typedef struct N64Polyset {
    u32 type;
    u8 pad4[8];
    u16 count;              // 0xC, meshes
    u16 texture;            // 0xE, 8-byte units before this object; TEXTURE_NONE: none
    u8 pad10[2];
    u16 texture_slot;       // 0x12, index in the shared textures
    u8 pad14[0x14];
    Mesh meshes[1];         // 0x28
} N64Polyset;

// One entry of the node pool (node.c). Links are s16 offsets in 8-byte units.
typedef struct Node {
    s16 next_same_depth;    // depth while building, then link to the next node of that depth
    s16 next_group;         // link to the next N64Group (RR_nodeListBuildB: to the next wheel)
    u16 type;               // NODE_TYPE_ number
    s16 prev;
    s16 next;
    u16 flags;              // NODE_FLAG_ bits
    Xform *xform;
    void *texture;
    ModelObj *data;         // the object this node came from
} Node; // 0x18

typedef struct InstBuf {
    Mtx *mtx[2];            // per frame buffer
} InstBuf;

// What an instance shows, by its INST_TYPE_: bike, rider, prop, vehicle (traffic); SIGN and PICKUP: link.
typedef union InstOwner {
    struct Bike *bike;
    struct Rider *rider;
    struct Prop *prop;
    struct Traffic *traffic;
    struct Link *link;
} InstOwner;

#define LOD_COUNT 3             // levels of detail, 0 is the best

// A model instance (inst.c).
typedef struct Inst {
    s32 type;               // INST_TYPE_ number
    InstOwner owner;
    f32 lod_dist[MAX_PLAYERS];  // 0x08, per view: distance from the camera, squared
    Vec4f unused;           // UNUSED: set to 0, never read
    Node *model;            // 0x28, lods[lod]
    Node *lods[LOD_COUNT];          // 0x2C
    struct Inst *prev;      // 0x38
    struct Inst *next;      // 0x3C
    s32 index;              // BIKE, RIDER: racer, PROP: prop, TRAFFIC: in g_models, SIGN: in g_road_object_defs,
                            // PICKUP: its kind
    u16 lod;                // 0x44
    u16 prev_lod;           // 0x46
    u16 shared;             // 0x48, set: list isn't ours to free
    s16 tex_count[LOD_COUNT];       // per LOD: textures its display list uses
    Gfx *list[LOD_COUNT];           // per LOD: its display list
    InstBuf mtx_bufs[MAX_PLAYERS]; // per view: its matrices
    Texture *textures[LOD_COUNT][8]; // per LOD: those textures
    u8 *texels[LOD_COUNT][8];       // and their texels
    Gfx *list_end[LOD_COUNT];       // per LOD: the display list's end command
} Inst; // 0x148

// Squared distances that pick the level of detail (inst.c).
typedef struct LodDists {
    Vec4f base;             // up to which distance each level is shown
    Vec4f rider;            // 0x10, added to it for riders
} LodDists; // 0x20

typedef char Node_size_check[(sizeof(Node) == 0x18) ? 1 : -1];
typedef char Inst_size_check[(sizeof(Inst) == 0x148) ? 1 : -1];

// Drawing (model_draw.c). flags: TEXTURE_ bits.
extern s32 g_tris_drawn;        // UNUSED: only counted
extern u16 g_untextured_hidden;
extern u8 *g_texture_loaded;    // texels loaded last
extern s32 g_combine_mode;      // set last: COMBINE_MODE_

// Sets a combiner (its first cycle) and render mode (its second), unless they are set already.
#define SET_COMBINE(pkt, mode, combine, render)                             \
    if (g_combine_mode != (mode)) {                                         \
        gDPPipeSync(pkt);                                                   \
        gDPSetCombineLERP(pkt, combine, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED); /* G_CC_PASS2 */ \
        gDPSetRenderMode(pkt, G_RM_FOG_SHADE_A, render);                    \
        g_combine_mode = (mode);                                            \
    }

// For what has no texture.
#define SET_COMBINE_UNTEXTURED(pkt)                                         \
    if (g_untextured_hidden) {                                              \
        SET_COMBINE(pkt, COMBINE_MODE_HIDDEN, CC_NOTHING, RM_HIDDEN2)       \
    } else {                                                                \
        SET_COMBINE(pkt, COMBINE_MODE_SHADE, G_CC_SHADE, G_RM_ZB_OPA_SURF2) \
    }

extern Mtx g_ortho_proj_mtx;
extern Mtx g_ortho_look_mtx;

void RR_modelDraw(Node *node, u32 flags);
void RR_modelDrawSkin(Node *node, u32 flags);   // with the textures its nodes were given
void RR_orthoInit(f32 scale);
void RR_modelDrawOrtho(Node *node, u32 flags);  // flat on the screen
void RR_instListDraw(Inst *inst);
void RR_shadowsDraw(void);
void RR_polysetAddTris(N64Polyset *obj, Gfx **gfx);
void RR_mtxF2L(f32 mf[4][4], Mtx *m);

// Its textures. flags: TEXTURE_FROM_ bit.
s32 RR_textureFind(N64Polyset *obj, u32 flags, Texture *tex, Texture **out);    // 0: it has none
void RR_textureSet(N64Polyset *obj, u32 flags, Texture *tex);
void RR_textureSetCombine(Texture *tex, Gfx **gfx, u32 flags);
void RR_textureLoad(Texture *tex, u8 *texels, Gfx **gfx, s8 masks, s8 maskt);
void RR_textureMasks(Texture *tex, s8 *masks, s8 *maskt);

// Bundles: files with several models or animations (bundle.c).
void RR_animBundleLoad(ModelObj *obj, ModelObj *parent, s32 depth);
void RR_boneAnimBundleLoad(ModelObj *obj, ModelObj *parent, s32 depth);
void RR_lodBundleLoad(ModelObj *obj, ModelObj *parent, s32 depth, ModelObj **out);
void RR_objectBundleLoad(ModelObj *obj, ModelObj *parent, s32 depth, ModelObj **out, s32 *out_count);

#endif
