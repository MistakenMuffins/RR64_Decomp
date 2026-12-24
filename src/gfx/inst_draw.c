// Display lists for model instances, built once when the instance is made; its matrices and textures
// are put in SEGMENT_MATRICES and SEGMENT_TEXTURES and up when it's drawn (0x80010640 - 0x80012108).
#include "common.h"
#include "ultra.h"
#include "core/heap.h"
#include "core/quat.h"
#include "gfx/color.h"
#include "gfx/inst_draw.h"
#include "gfx/model.h"
#include "gfx/node.h"
#include "gfx/video.h"
#include "gfx/view.h"
#include "physics/bike.h"

static u32 s_inst_list_size_max = 0;    // UNUSED: only compared with itself: longest list, in bytes
static u16 s_inst_lists_shared = 1;     // set: instances of the same model share their lists

static s32 s_inst_texture_count;        // textures in the list so far
Gfx g_scratch_gfx[2403];                // to measure a list (2403: up to the next file's variables)

// Adds the commands that load a texture when the list runs, from segment SEGMENT_TEXTURES + slot instead of an address,
// so that lists can be shared. By bits per texel: 16 are colours; 8 and 4 are palette numbers, with the palette loaded
// too, or intensities. masks, maskt: from RR_textureMasks.
void RR_textureLoadSegment(Texture *tex, s32 slot, Gfx **gfx, s8 masks, s8 maskt) {
    switch (tex->bits) {
        case 16:
        default:
            gDPLoadTextureMask16((*gfx)++, SEG_ADDR(slot + SEGMENT_TEXTURES), G_IM_FMT_RGBA,
                                 tex->width, tex->height, masks, maskt);
            break;
        case 8:
            if (tex->flags & TEXTURE_FLAG_INTENSITY) {
                gDPLoadTextureMask8((*gfx)++, SEG_ADDR(slot + SEGMENT_TEXTURES), G_IM_FMT_I,
                                    tex->width, tex->height, masks, maskt);
                gDPSetTextureLUT((*gfx)++, G_TT_NONE);
            } else {
                gDPLoadTextureMask8((*gfx)++, SEG_ADDR(slot + SEGMENT_TEXTURES), G_IM_FMT_CI,
                                    tex->width, tex->height, masks, maskt);
                gDPLoadTLUT((*gfx)++, 256, SEG_ADDR(slot + SEGMENT_TEXTURES) + tex->palette);
                gDPSetTextureLUT((*gfx)++, G_TT_RGBA16);
            }
            break;
        case 4:
            if (tex->flags & TEXTURE_FLAG_INTENSITY) {
                gDPLoadTextureMask4((*gfx)++, SEG_ADDR(slot + SEGMENT_TEXTURES), G_IM_FMT_I,
                                    tex->width, tex->height, masks, maskt);
            } else {
                gDPSetTextureLUT((*gfx)++, G_TT_RGBA16);
                gDPLoadTLUT((*gfx)++, 16, SEG_ADDR(slot + SEGMENT_TEXTURES) + tex->palette);
                gDPLoadTextureMask4((*gfx)++, SEG_ADDR(slot + SEGMENT_TEXTURES), G_IM_FMT_CI,
                                    tex->width, tex->height, masks, maskt);
            }
            break;
    }
}

// Adds the commands for a piece's texture to the scratch list, only to see how long it gets: the combiner, then the
// texture itself unless it is the one loaded last, else for a piece without one the commands that turn texturing off.
// *count goes up for each texture loaded. Also used for the track's cells (world.c). flags, tex: as for RR_textureFind.
// See ORIGINAL BUG below.
void RR_textureSetMeasure(N64Polyset *obj, u32 flags, Texture *tex, Gfx **gfx, s16 *count) {
    Texture *found = NULL;
    s8 masks;
    s8 maskt;
    u8 *texels;

    if (RR_textureFind(obj, flags, tex, &found)) {
        texels = found->texels;
        RR_textureSetCombine(found, gfx, flags);
        if (texels != g_texture_loaded) {
            // ORIGINAL BUG: an animated texture is remembered as loaded here too, but not in RR_textureSetBuild. A
            // model with two pieces in a row that use it would get a longer list than was measured and allocated. No
            // effect: no model in the game has that. The test for TEXTURE_FLAG_ANIMATED is missing here.
            (*count)++;
            gDPPipeSync((*gfx)++);
            g_texture_loaded = texels;
            gSPTexture((*gfx)++, 0x8000, 0x8000, G_ON);
            RR_textureMasks(found, &masks, &maskt);
            RR_textureLoadSegment(found, 0, gfx, masks, maskt);
        }
    } else {
        gSPTexture((*gfx)++, 0, 0, G_OFF);
        SET_COMBINE_UNTEXTURED((*gfx)++);
    }
}

// Adds a piece with the texture from its own file to the scratch list, for RR_instListSize: the texture, then the
// triangles.
void RR_polysetMeasureTextured(N64Polyset *obj, u32 flags, Gfx **gfx, s16 *count) {
    RR_textureSetMeasure(obj, flags | TEXTURE_FROM_OBJECT, NULL, gfx, count);
    RR_polysetAddTris(obj, gfx);
}

// Adds the triangles of a piece whose texture is already set to the scratch list, for RR_instListSize.
// UNUSED: flags (never read).
void RR_polysetMeasure(N64Polyset *obj, u32 flags, Gfx **gfx) {
    RR_polysetAddTris(obj, gfx);
}

// Works out how much memory the display list of a model needs, by building one with the same commands in the scratch
// buffer. Goes through the nodes: three matrices for the entity, one for a group, texture and triangles for a piece
// (riders and props have their textures in the nodes, the others in their files), and a pop after the last node of a
// group. Returns the size in bytes; *mtx_count and *tex_count are the matrices and textures it uses.
s32 RR_instListSize(Node *node, s32 type, s32 *mtx_count, s16 *tex_count, u32 flags) {
    Gfx *buf = g_scratch_gfx;
    Gfx *gfx = buf;
    N64Polyset *obj;

    *mtx_count = 0;
    *tex_count = 0;
    g_combine_mode = COMBINE_MODE_NONE;
    g_texture_loaded = NULL;
    while (node != NULL) {
        switch (node->type) {
            case NODE_TYPE_ENTITY:
                (*mtx_count)++;
                gSPMatrixSeg(gfx++, 0, G_MTX_MODELVIEW | G_MTX_MUL | G_MTX_NOPUSH);
                (*mtx_count)++;
                gSPMatrixSeg(gfx++, 0, G_MTX_MODELVIEW | G_MTX_MUL | G_MTX_NOPUSH);
                (*mtx_count)++;
                gSPMatrixSeg(gfx++, 0, G_MTX_MODELVIEW | G_MTX_MUL | G_MTX_NOPUSH);
                break;
            case NODE_TYPE_GROUP:
                (*mtx_count)++;
                gSPMatrixSeg(gfx++, 0, G_MTX_MODELVIEW | G_MTX_MUL | G_MTX_NOPUSH);
                if (node->flags & NODE_FLAG_LAST_IN_GROUP) {
                    gSPPopMatrix(gfx++);
                }
                break;
            case NODE_TYPE_SHAPE:
                if (node->flags & NODE_FLAG_LAST_IN_GROUP) {
                    gSPPopMatrix(gfx++);
                }
                break;
            case NODE_TYPE_POLYSET:
                obj = (N64Polyset *)node->data;
                if (type == INST_TYPE_RIDER || type == INST_TYPE_PROP) {
                    RR_textureSetMeasure(NULL, TEXTURE_FROM_ARGUMENT, node->texture, &gfx, tex_count);
                    RR_polysetMeasure(obj, flags, &gfx);
                    if (node->flags & NODE_FLAG_LAST_IN_GROUP) {
                        gSPPopMatrix(gfx++);
                    }
                } else {
                    RR_polysetMeasureTextured(obj, flags, &gfx, tex_count);
                    if (node->flags & NODE_FLAG_LAST_IN_GROUP) {
                        gSPPopMatrix(gfx++);
                    }
                }
                break;
        }
        node = RR_nodeFollow(node, node->next);
    }
    gSPEndDisplayList(gfx++);
    return (u8 *)gfx - (u8 *)buf;
}

// Adds the commands for a piece's texture to the real list. As RR_textureSetMeasure, but each texture loaded gets the
// next segment and is noted in list, so that RR_instDrawList can fill in its address. An animated one is not remembered
// as loaded, so the next piece loads it again.
void RR_textureSetBuild(N64Polyset *obj, u32 flags, Texture *tex, Gfx **gfx, Texture **list) {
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
            RR_textureLoadSegment(found, s_inst_texture_count, gfx, masks, maskt);
            list[s_inst_texture_count] = found;
            s_inst_texture_count++;
        }
    } else {
        gSPTexture((*gfx)++, 0, 0, G_OFF);
        SET_COMBINE_UNTEXTURED((*gfx)++);
    }
}

// Adds a piece with the texture from its own file to the real list, for RR_instListBuild: the texture, then the
// triangles.
void RR_polysetBuildTextured(N64Polyset *obj, u32 flags, Gfx **gfx, Texture **list) {
    RR_textureSetBuild(obj, flags | TEXTURE_FROM_OBJECT, NULL, gfx, list);
    RR_polysetAddTris(obj, gfx);
}

// Adds the triangles of a piece whose texture is already set to the real list, for RR_instListBuild.
// UNUSED: flags (never read).
void RR_polysetBuild(N64Polyset *obj, u32 flags, Gfx **gfx) {
    RR_polysetAddTris(obj, gfx);
}

// Builds the model's display list in gfx, which has the size from RR_instListSize. Goes through the nodes as that does.
// The matrices are taken from SEGMENT_MATRICES, counted in the same order as RR_instDrawList writes them (projection,
// look-at, the model's own, then one a group), the textures from SEGMENT_TEXTURES and up; they are put in list.
void RR_instListBuild(Node *node, s32 type, Gfx *gfx, Texture **list, u32 flags) {
    s32 mtx_count = 0;
    N64Polyset *obj;

    g_combine_mode = COMBINE_MODE_NONE;
    g_texture_loaded = NULL;
    s_inst_texture_count = 0;
    while (node != NULL) {
        switch (node->type) {
            case NODE_TYPE_ENTITY:
                gSPMatrixSeg(gfx++, SEG_ADDR(SEGMENT_MATRICES) + mtx_count * sizeof(Mtx),
                             G_MTX_PROJECTION | G_MTX_LOAD | G_MTX_NOPUSH);
                mtx_count++;
                gSPMatrixSeg(gfx++, SEG_ADDR(SEGMENT_MATRICES) + mtx_count * sizeof(Mtx),
                             G_MTX_PROJECTION | G_MTX_MUL | G_MTX_NOPUSH);
                mtx_count++;
                gSPMatrixSeg(gfx++, SEG_ADDR(SEGMENT_MATRICES) + mtx_count * sizeof(Mtx),
                             G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_NOPUSH);
                mtx_count++;
                break;
            case NODE_TYPE_GROUP:
                gSPMatrixSeg(gfx++, SEG_ADDR(SEGMENT_MATRICES) + mtx_count * sizeof(Mtx),
                             G_MTX_MODELVIEW | G_MTX_MUL | G_MTX_PUSH);
                mtx_count++;
                if (node->flags & NODE_FLAG_LAST_IN_GROUP) {
                    gSPPopMatrix(gfx++);
                }
                break;
            case NODE_TYPE_SHAPE:
                if (node->flags & NODE_FLAG_LAST_IN_GROUP) {
                    gSPPopMatrix(gfx++);
                }
                break;
            case NODE_TYPE_POLYSET:
                obj = (N64Polyset *)node->data;
                if (type == INST_TYPE_RIDER || type == INST_TYPE_PROP) {
                    RR_textureSetBuild(NULL, TEXTURE_FROM_ARGUMENT, node->texture, &gfx, list);
                    RR_polysetBuild(obj, flags, &gfx);
                    if (node->flags & NODE_FLAG_LAST_IN_GROUP) {
                        gSPPopMatrix(gfx++);
                    }
                } else {
                    RR_polysetBuildTextured(obj, flags, &gfx, list);
                    if (node->flags & NODE_FLAG_LAST_IN_GROUP) {
                        gSPPopMatrix(gfx++);
                    }
                }
                break;
        }
        node = RR_nodeFollow(node, node->next);
    }
    gSPEndDisplayList(gfx++);
}

// Gets a new instance ready to be drawn: makes a display list for each level of detail and matrix buffers for each view
// and frame buffer. If another instance in list shows the same model, its lists are shared: this one's are still built,
// for the textures and the number of matrices, and freed again. At the end it takes away the nodes of the pieces, as
// only the ones with a matrix are needed from then on.
void RR_instBuildLists(Inst *inst, Inst *list) {
    s32 mtx_count;
    s32 mtx_max = 0;
    Inst *match = NULL;
    Node *node;
    Node *next;
    s32 i;
    s32 j;
    u32 size;

    while (s_inst_lists_shared && list != NULL) {
        if (inst != list && list->lods[0]->data == inst->lods[0]->data) {
            match = list;
            inst->shared = 1;
            break;
        }
        list = list->next;
    }
    if (match != NULL) {
        // Another one has the lists: this one only needs its own textures and matrices, so what is built is freed.
        for (i = 0; i < LOD_COUNT; i++) {
            if (inst->lods[i] != NULL) {
                size = RR_instListSize(inst->lods[i], inst->type, &mtx_count, &inst->tex_count[i], 0);
                inst->list[i] = RR_heapAlloc(HEAP_CELLS, size);
                if (mtx_max < mtx_count) {
                    mtx_max = mtx_count;
                }
                RR_instListBuild(inst->lods[i], inst->type, inst->list[i], inst->textures[i], 0);
                RR_heapFree(HEAP_CELLS, inst->list[i]);
                inst->list[i] = match->list[i];
                inst->list_end[i] = match->list_end[i];
            }
        }
        if (mtx_max != 0) {
            for (j = 0; j < MAX_PLAYERS; j++) {
                inst->mtx_bufs[j].mtx[0] = RR_heapAlloc(HEAP_CELLS, mtx_max * sizeof(Mtx));
                inst->mtx_bufs[j].mtx[1] = RR_heapAlloc(HEAP_CELLS, mtx_max * sizeof(Mtx));
            }
        }
    } else {
        for (i = 0; i < LOD_COUNT; i++) {
            if (inst->lods[i] != NULL) {
                size = RR_instListSize(inst->lods[i], inst->type, &mtx_count, &inst->tex_count[i], 0);
                if (s_inst_list_size_max < size) {
                    s_inst_list_size_max = size;
                }
                inst->list[i] = RR_heapAlloc(HEAP_CELLS, size);
                inst->list_end[i] = (Gfx *)((u8 *)inst->list[i] + size) - 1;
                if (mtx_max < mtx_count) {
                    mtx_max = mtx_count;
                }
                RR_instListBuild(inst->lods[i], inst->type, inst->list[i], inst->textures[i], 0);
            }
        }
        if (mtx_max != 0) {
            for (j = 0; j < MAX_PLAYERS; j++) {
                inst->mtx_bufs[j].mtx[0] = RR_heapAlloc(HEAP_CELLS, mtx_max * sizeof(Mtx));
                inst->mtx_bufs[j].mtx[1] = RR_heapAlloc(HEAP_CELLS, mtx_max * sizeof(Mtx));
            }
        }
    }
    // From now on only the nodes with a matrix are needed.
    g_combine_mode = COMBINE_MODE_NONE;
    g_texture_loaded = NULL;
    for (i = 0; i < LOD_COUNT; i++) {
        node = *(inst->lods + i);
        while (node != NULL) {
            next = RR_nodeFollow(node, node->next);
            if (node->type != NODE_TYPE_GROUP && node->type != NODE_TYPE_ENTITY) {
                RR_nodeRemove(node);
            }
            node = next;
        }
    }
}

// Draws the shown instances of the list in the current view with their ready-made display lists. For each it writes
// this frame's matrices to the buffer of the view, points the segments at them and at the textures, sets the light (the
// colour of the ground at a bike's front wheel or under a rider) and calls the list. A rider's weapon has no list and
// is drawn with RR_modelDraw.
// own_mtx: with the matrices in g_ortho_proj_mtx and g_ortho_look_mtx instead of the view's; every caller passes 0.
// See ORIGINAL BUG below.
void RR_instDrawList(Inst *inst, u16 own_mtx) {
    f32 mf[4][4];
    s32 buf = g_view_mtx_buffer;
    s32 view = g_view_current;
    Mtx *mtx;
    Node *node;
    N64Entity *obj;
    s32 basis = VIEW_BASIS_NEAR;
    s32 lod;
    s32 i;

    while (inst != NULL) {
        g_combine_mode = COMBINE_MODE_NONE;
        g_texture_loaded = NULL;
        g_view_basis_loaded = -1;
        if (inst->model->flags & NODE_FLAG_HIDDEN) {
            inst = inst->next;
            continue;
        }
        lod = inst->lod;
        if (inst->list[lod] != NULL) {
            // This frame's matrices, one after the other as the list wants them.
            mtx = inst->mtx_bufs[view].mtx[buf];
            for (node = inst->lods[lod]; node != NULL; node = RR_nodeFollow(node, node->next)) {
                if (node->type == NODE_TYPE_ENTITY) {
                    obj = (N64Entity *)node->data;
                    basis = obj->basis;
                    if (own_mtx) {
                        _bcopy(&g_ortho_proj_mtx, mtx, sizeof(Mtx));
                        mtx++;
                        _bcopy(&g_ortho_look_mtx, mtx, sizeof(Mtx));
                        mtx++;
                    } else {
                        _bcopy(&g_view_proj_mtxs[view][basis][buf], mtx, sizeof(Mtx));
                        mtx++;
                        _bcopy(&g_view_look_mtxs[view][basis][buf], mtx, sizeof(Mtx));
                        mtx++;
                    }
                    RR_quatToMatrix(&node->xform->rot, &node->xform->pos, mf);
                    if (obj->basis == VIEW_BASIS_TRACK) {
                        mf[2][0] *= 0.5f;
                        mf[2][1] *= 0.5f;
                        mf[2][2] *= 0.5f;
                        mf[2][3] *= 0.5f;
                    }
                    RR_mtxF2L(mf, mtx);
                    mtx++;
                } else if (node->type == NODE_TYPE_GROUP) {
                    RR_quatToMatrix(&node->xform->rot, &node->xform->pos, mf);
                    RR_mtxF2L(mf, mtx);
                    mtx++;
                }
            }
            // The segments the list refers to, then the list itself with the colour of the light where it is.
            for (i = 0; i < inst->tex_count[lod]; i++) {
                // ORIGINAL BUG: always the first picture of an animated texture. Only RR_textureSet moves a texture on
                // and adds frame * frame_size, and a list doesn't go through it. The models of the cop bikes have one
                // with 2 or 4 pictures (inferred: the lights), which stands still in a race. Adding the frame here was
                // probably meant, as RR_textureSetBuild treats these textures differently.
                inst->texels[lod][i] = inst->textures[lod][i]->texels;
                gSPSegment(g_gfx_head++, i + SEGMENT_TEXTURES, inst->texels[lod][i]);
            }
            gSPSegment(g_gfx_head++, SEGMENT_MATRICES, inst->mtx_bufs[view].mtx[buf]);
            // UNUSED: no list refers to this segment
            gSPSegment(g_gfx_head++, SEGMENT_PERSP_NORM, &g_persp_norms[view][basis][buf]);
            if (inst->type == INST_TYPE_BIKE) {
                RR_envColorSet(inst->owner.bike->obj[BIKE_POINT_FRONT_WHEEL].color);
                gSPDisplayList(g_gfx_head++, inst->list[lod]);
            } else if (inst->type == INST_TYPE_RIDER) {
                if (inst->owner.rider->on_bike) {
                    RR_envColorSet(inst->owner.rider->bike->obj[BIKE_POINT_FRONT_WHEEL].color);
                } else {
                    RR_envColorSet(inst->owner.rider->obj[0].color);
                }
                gSPDisplayList(g_gfx_head++, inst->list[lod]);
                if (inst->owner.rider->weapon_node != NULL &&
                    (inst->owner.rider->weapon_posed & inst->owner.rider->show_weapon)) {
                    RR_modelDraw(inst->owner.rider->weapon_node, 0);
                }
            } else {
                gSPDisplayList(g_gfx_head++, inst->list[lod]);
            }
        }
        inst = inst->next;
    }
}
