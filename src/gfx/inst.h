#ifndef INST_H
#define INST_H

// The pool of model instances, their lists and their level of detail (inst.c).
#include "common.h"
#include "gfx/model.h"

extern LodDists g_lod_dists;

void RR_instPoolInit(void);
Inst *RR_instAlloc(void);
void RR_instListAppend(Inst **list, Inst *inst);
void RR_instListFree(Inst *list);
void RR_instListFreeHead(Inst **list);
void RR_instSetLodOffsets(Vec4f *offsets);
void RR_instUpdateLod(Inst *inst);

#endif
