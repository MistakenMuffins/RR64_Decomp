// Display lists for model instances, built once when the instance is made; its matrices and textures
// are put in segments 5 and 7 and up when it's drawn (0x80010640 - 0x80012108).
#include "common.h"
#include "bike.h"
#include "gfx.h"
#include "link.h"
#include "model.h"
#include "road.h"
#include "view.h"

#define SEG_ADDR(seg) ((seg) << 24)

void _bcopy(void *src, void *dst, s32 n);
void *RR_heapAlloc(s32 heap, u32 size);
void RR_heapFree(s32 heap, void *ptr);
Node *RR_nodeFollow(Node *n, s16 link);
void RR_nodeRemove(Node *n);
void RR_quatToMatrix(Vec4f *q, Vec3f *pos, f32 m[4][4]);
void RR_envColorSet(u8 *c);

extern u16 D_8009DB20;
extern u32 D_8009DB50;      // size of the longest list
extern u16 D_8009DB54;      // set: instances of the same model share their lists
extern s32 D_8009DBD4;      // matrix buffer
extern s32 D_8009DBEC;      // basis whose matrices are loaded
extern Mtx D_800B1990;
extern Mtx D_800B19D0;
extern s32 D_800B1A30;      // textures in the list so far
extern Gfx D_800B1A38[];    // scratch list, to measure
extern u16 D_800B73E8[][3][2];
extern s32 g_view_current;

// Loads the texture from segment 7 + slot.
void func_80010640(Texture *tex, s32 slot, Gfx **gfx, s8 masks, s8 maskt) {
    switch (tex->bits) {
        case 16:
        default:
            gDPLoadTextureMask16((*gfx)++, SEG_ADDR(slot + 7), 0, tex->width, tex->height, masks, maskt);
            break;
        case 8:
            if (tex->flags & 0x8000) {
                gDPLoadTextureMask8((*gfx)++, SEG_ADDR(slot + 7), 4, tex->width, tex->height, masks, maskt);
                gDPSetTextureLUT((*gfx)++, 0);
            } else {
                gDPLoadTextureMask8((*gfx)++, SEG_ADDR(slot + 7), 2, tex->width, tex->height, masks, maskt);
                gDPLoadTLUT((*gfx)++, 256, SEG_ADDR(slot + 7) + tex->palette);
                gDPSetTextureLUT((*gfx)++, 0x8000);
            }
            break;
        case 4:
            if (tex->flags & 0x8000) {
                gDPLoadTextureMask4((*gfx)++, SEG_ADDR(slot + 7), 4, tex->width, tex->height, masks, maskt);
            } else {
                gDPSetTextureLUT((*gfx)++, 0x8000);
                gDPLoadTLUT((*gfx)++, 16, SEG_ADDR(slot + 7) + tex->palette);
                gDPLoadTextureMask4((*gfx)++, SEG_ADDR(slot + 7), 2, tex->width, tex->height, masks, maskt);
            }
            break;
    }
}

// Sets up the object's texture (or none), counting the ones loaded.
void func_80010FD0(Obj10 *obj, u32 flags, Texture *tex, Gfx **gfx, s16 *count) {
    Texture *t = NULL;
    s8 masks;
    s8 maskt;
    u8 *texels;

    if (RR_textureFind(obj, flags, tex, &t)) {
        texels = t->texels;
        RR_textureSetCombine(t, gfx, flags);
        if (texels != g_texture_loaded) {
            (*count)++;
            gDPPipeSync((*gfx)++);
            g_texture_loaded = texels;
            gSPTexture((*gfx)++, 0x8000, 0x8000, 2);
            RR_textureMasks(t, &masks, &maskt);
            func_80010640(t, 0, gfx, masks, maskt);
        }
    } else {
        gSPTexture((*gfx)++, 0, 0, 0);
        if (D_8009DB20) {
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

void func_800111EC(Obj10 *obj, u32 flags, Gfx **gfx, s16 *count) {
    func_80010FD0(obj, flags | 0x20000000, NULL, gfx, count);
    RR_polysetAddTris(obj, gfx);
}

void func_8001123C(Obj10 *obj, u32 flags, Gfx **gfx) {
    RR_polysetAddTris(obj, gfx);
}

// Builds the model's list in the scratch buffer: counts its matrices and textures, returns its size in bytes.
s32 RR_instListSize(Node *node, s32 type, s32 *mtx_count, s16 *tex_count, u32 flags) {
    Gfx *buf = D_800B1A38;
    Gfx *gfx = buf;
    Obj10 *obj;

    *mtx_count = 0;
    *tex_count = 0;
    g_combine_mode = 0;
    g_texture_loaded = NULL;
    while (node != NULL) {
        switch (node->type) {
            case 0x13:
                (*mtx_count)++;
                gCmd(gfx++, 0xDA380001, 0);
                (*mtx_count)++;
                gCmd(gfx++, 0xDA380001, 0);
                (*mtx_count)++;
                gCmd(gfx++, 0xDA380001, 0);
                break;
            case 0x12:
                (*mtx_count)++;
                gCmd(gfx++, 0xDA380001, 0);
                if (node->flags & 0x4000) {
                    gSPPopMatrix(gfx++);
                }
                break;
            case 0x11:
                if (node->flags & 0x4000) {
                    gSPPopMatrix(gfx++);
                }
                break;
            case 0x10:
                obj = (Obj10 *)node->data;
                if (type == 2 || type == 3) {
                    func_80010FD0(NULL, 0x80000000, node->unk10, &gfx, tex_count);
                    func_8001123C(obj, flags, &gfx);
                    if (node->flags & 0x4000) {
                        gSPPopMatrix(gfx++);
                    }
                } else {
                    func_800111EC(obj, flags, &gfx, tex_count);
                    if (node->flags & 0x4000) {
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

// As func_80010FD0, putting the texture in list and in the next segment.
void func_800114B4(Obj10 *obj, u32 flags, Texture *tex, Gfx **gfx, Texture **list) {
    Texture *t = NULL;
    s8 masks;
    s8 maskt;
    u8 *texels;

    if (RR_textureFind(obj, flags, tex, &t)) {
        texels = t->texels;
        RR_textureSetCombine(t, gfx, flags);
        if (texels != g_texture_loaded) {
            gDPPipeSync((*gfx)++);
            if (!(t->flags & 4)) {
                g_texture_loaded = texels;
            }
            gSPTexture((*gfx)++, 0x8000, 0x8000, 2);
            RR_textureMasks(t, &masks, &maskt);
            func_80010640(t, D_800B1A30, gfx, masks, maskt);
            list[D_800B1A30] = t;
            D_800B1A30++;
        }
    } else {
        gSPTexture((*gfx)++, 0, 0, 0);
        if (D_8009DB20) {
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

void func_800116E8(Obj10 *obj, u32 flags, Gfx **gfx, Texture **list) {
    func_800114B4(obj, flags | 0x20000000, NULL, gfx, list);
    RR_polysetAddTris(obj, gfx);
}

void func_80011738(Obj10 *obj, u32 flags, Gfx **gfx) {
    RR_polysetAddTris(obj, gfx);
}

// Builds the model's list in gfx, with its matrices in segment 5 and its textures (put in list) from segment 7 on.
void RR_instListBuild(Node *node, s32 type, Gfx *gfx, Texture **list, u32 flags) {
    s32 n = 0;
    Obj10 *obj;

    g_combine_mode = 0;
    g_texture_loaded = NULL;
    D_800B1A30 = 0;
    while (node != NULL) {
        switch (node->type) {
            case 0x13:
                gCmd(gfx++, 0xDA380007, SEG_ADDR(5) + n * sizeof(Mtx));
                n++;
                gCmd(gfx++, 0xDA380005, SEG_ADDR(5) + n * sizeof(Mtx));
                n++;
                gCmd(gfx++, 0xDA380003, SEG_ADDR(5) + n * sizeof(Mtx));
                n++;
                break;
            case 0x12:
                gCmd(gfx++, 0xDA380000, SEG_ADDR(5) + n * sizeof(Mtx));
                n++;
                if (node->flags & 0x4000) {
                    gSPPopMatrix(gfx++);
                }
                break;
            case 0x11:
                if (node->flags & 0x4000) {
                    gSPPopMatrix(gfx++);
                }
                break;
            case 0x10:
                obj = (Obj10 *)node->data;
                if (type == 2 || type == 3) {
                    func_800114B4(NULL, 0x80000000, node->unk10, &gfx, list);
                    func_80011738(obj, flags, &gfx);
                    if (node->flags & 0x4000) {
                        gSPPopMatrix(gfx++);
                    }
                } else {
                    func_800116E8(obj, flags, &gfx, list);
                    if (node->flags & 0x4000) {
                        gSPPopMatrix(gfx++);
                    }
                }
                break;
        }
        node = RR_nodeFollow(node, node->next);
    }
    gSPEndDisplayList(gfx++);
}

// Makes the instance's display lists (or shares those of an instance of the same model in list) and matrix
// buffers, then drops the nodes that are only needed for that.
void RR_instBuildLists(Inst *p, Inst *list) {
    s32 count;
    s32 max = 0;
    Inst *match = NULL;
    Node *node;
    Node *next;
    s32 i;
    s32 j;
    u32 size;

    while (D_8009DB54 && list != NULL) {
        if (p != list && list->lods[0]->data == p->lods[0]->data) {
            match = list;
            p->shared = 1;
            break;
        }
        list = list->next;
    }
    if (match != NULL) {
        for (i = 0; i < 3; i++) {
            if (p->lods[i] != NULL) {
                size = RR_instListSize(p->lods[i], p->type, &count, &p->unk4A[i], 0);
                p->unk50[i] = RR_heapAlloc(1, size);
                if (max < count) {
                    max = count;
                }
                RR_instListBuild(p->lods[i], p->type, p->unk50[i], p->unk7C[i], 0);
                RR_heapFree(1, p->unk50[i]);
                p->unk50[i] = match->unk50[i];
                p->unk13C[i] = match->unk13C[i];
            }
        }
        if (max != 0) {
            for (j = 0; j < 4; j++) {
                p->unk5C[j].mtx[0] = RR_heapAlloc(1, max * sizeof(Mtx));
                p->unk5C[j].mtx[1] = RR_heapAlloc(1, max * sizeof(Mtx));
            }
        }
    } else {
        for (i = 0; i < 3; i++) {
            if (p->lods[i] != NULL) {
                size = RR_instListSize(p->lods[i], p->type, &count, &p->unk4A[i], 0);
                if (D_8009DB50 < size) {
                    D_8009DB50 = size;
                }
                p->unk50[i] = RR_heapAlloc(1, size);
                p->unk13C[i] = (Gfx *)((u8 *)p->unk50[i] + size) - 1;
                if (max < count) {
                    max = count;
                }
                RR_instListBuild(p->lods[i], p->type, p->unk50[i], p->unk7C[i], 0);
            }
        }
        if (max != 0) {
            for (j = 0; j < 4; j++) {
                p->unk5C[j].mtx[0] = RR_heapAlloc(1, max * sizeof(Mtx));
                p->unk5C[j].mtx[1] = RR_heapAlloc(1, max * sizeof(Mtx));
            }
        }
    }
    g_combine_mode = 0;
    g_texture_loaded = NULL;
    for (i = 0; i < 3; i++) {
        node = *(p->lods + i);
        while (node != NULL) {
            next = RR_nodeFollow(node, node->next);
            if (node->type != 0x12 && node->type != 0x13) {
                RR_nodeRemove(node);
            }
            node = next;
        }
    }
}

// Draws the shown instances of the list in the current view. own_mtx: with the matrices in D_800B19D0
// and D_800B1990 instead of the view's.
void RR_instDrawList(Inst *inst, u16 own_mtx) {
    f32 mf[4][4];
    s32 buf = D_8009DBD4;
    s32 view = g_view_current;
    Mtx *mtx;
    Node *node;
    Obj13 *obj;
    s32 basis = 1;
    s32 lod;
    s32 i;

    while (inst != NULL) {
        g_combine_mode = 0;
        g_texture_loaded = NULL;
        D_8009DBEC = -1;
        if (inst->model->flags & 1) {
            inst = inst->next;
            continue;
        }
        lod = inst->lod;
        if (inst->unk50[lod] != NULL) {
            mtx = inst->unk5C[view].mtx[buf];
            for (node = inst->lods[lod]; node != NULL; node = RR_nodeFollow(node, node->next)) {
                if (node->type == 0x13) {
                    obj = (Obj13 *)node->data;
                    basis = obj->unk12;
                    if (own_mtx) {
                        _bcopy(&D_800B19D0, mtx, sizeof(Mtx));
                        mtx++;
                        _bcopy(&D_800B1990, mtx, sizeof(Mtx));
                        mtx++;
                    } else {
                        _bcopy(&D_800B6568[view][basis][buf], mtx, sizeof(Mtx));
                        mtx++;
                        _bcopy(&D_800B6DE8[view][basis][buf], mtx, sizeof(Mtx));
                        mtx++;
                    }
                    RR_quatToMatrix(&node->xform->rot, &node->xform->pos, mf);
                    if (obj->unk12 == 0) {
                        mf[2][0] *= 0.5f;
                        mf[2][1] *= 0.5f;
                        mf[2][2] *= 0.5f;
                        mf[2][3] *= 0.5f;
                    }
                    RR_mtxF2L(mf, mtx);
                    mtx++;
                } else if (node->type == 0x12) {
                    RR_quatToMatrix(&node->xform->rot, &node->xform->pos, mf);
                    RR_mtxF2L(mf, mtx);
                    mtx++;
                }
            }
            for (i = 0; i < inst->unk4A[lod]; i++) {
                inst->unkDC[lod][i] = inst->unk7C[lod][i]->texels;
                gSPSegment(g_gfx_head++, i + 7, inst->unkDC[lod][i]);
            }
            gSPSegment(g_gfx_head++, 5, inst->unk5C[view].mtx[buf]);
            gSPSegment(g_gfx_head++, 6, &D_800B73E8[view][basis][buf]);
            if (inst->type == 1) {
                RR_envColorSet(inst->owner.rider->obj[0].color);
                gSPDisplayList(g_gfx_head++, inst->unk50[lod]);
            } else if (inst->type == 2) {
                if (inst->owner.bike->unk57C) {
                    RR_envColorSet(inst->owner.bike->rider->obj[0].color);
                } else {
                    RR_envColorSet(inst->owner.bike->wheel[0].color);
                }
                gSPDisplayList(g_gfx_head++, inst->unk50[lod]);
                if (inst->owner.bike->unk5BC != NULL && (inst->owner.bike->unk5B6 & inst->owner.bike->unk5B4)) {
                    RR_modelDraw(inst->owner.bike->unk5BC, 0);
                }
            } else {
                gSPDisplayList(g_gfx_head++, inst->unk50[lod]);
            }
        }
        inst = inst->next;
    }
}
