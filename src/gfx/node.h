#ifndef NODE_H
#define NODE_H

// The pool of nodes, and the list of them made from a model's tree (node.c).
#include "common.h"
#include "gfx/model.h"

void RR_nodePoolInit(void);
Node *RR_nodeAlloc(void);
void RR_nodeRemove(Node *node);
void RR_nodeRemoveList(Node *node);
Node *RR_nodeFollow(Node *node, s16 link);     // the node a link leads to
Node *RR_nodeListBuild(ModelObj *obj);
Node *RR_nodeListBuildB(ModelObj *obj);     // for bikes: next_group leads to the wheels

#endif
