#ifndef INST_DRAW_H
#define INST_DRAW_H

// Ready-made display lists for instances (inst_draw.c).
#include "common.h"
#include "gfx/model.h"

extern Gfx g_scratch_gfx[2403]; // to measure a list

void RR_instBuildLists(Inst *inst, Inst *list);
void RR_instDrawList(Inst *inst, u16 own_mtx);
void RR_textureSetMeasure(N64Polyset *obj, u32 flags, Texture *tex, Gfx **gfx, s16 *count);

#endif
