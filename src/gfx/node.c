// Node pool and the node list built from a model's object tree (0x8001A610 - 0x8001B278).
#include "common.h"
#include "core/heap.h"
#include "core/mem_layout.h"
#include "core/vec.h"
#include "gfx/node.h"
#include "world/link.h"

// Joins polysets (NODE_TYPE_SHAPE); it has no transform and gets no node.
typedef struct N64Shape {
    u32 type;
    u8 pad4[8];
    u16 count;
    u8 padE[0x2A];
    ObjRef children[1];     // 0x38
} N64Shape;

void RR_nodeAddObj(ModelObj *obj, s32 depth);
s32 RR_nodeCountXforms(Node *node);
void RR_xformBufInit(Xform *buf, s32 count);
void RR_xformBufFill(ModelObj *obj, s32 depth, Xform *buf);
void RR_nodeAssignXforms(Node *node, Xform *buf);

static Node *s_node_pool = NULL;
static s32 s_node_used = 0;             // UNUSED: only counted: nodes handed out
static s32 s_xform_fill_count = 0;      // transforms copied by RR_xformBufFill

static Node *s_node_free;
static Node *s_node_list_last;          // of the list being built
static Node *s_node_list_first;

// The link that leads from one node to another: how far it is, in 8-byte units; 0 if to is NULL. It fits in 16 bits as
// all nodes are in one pool.
s16 RR_nodeLink(Node *from, Node *to) {
    if (to != NULL) {
        return ((u32)to >> 3) - ((u32)from >> 3);
    }
    return 0;
}

// The node a link leads to: link * 8 bytes on, or back if it is negative; NULL for 0. The opposite of RR_nodeLink.
Node *RR_nodeFollow(Node *node, s16 link) {
    if (link > 0) {
        return (Node *)((u8 *)node + link * 8);
    }
    if (link < 0) {
        return (Node *)((u8 *)node - (s16)-link * 8);
    }
    return NULL;
}

// Sets a transform to no move and no turn: position 0, rotation 0, 0, 0, 1.
void RR_xformReset(Xform *xform) {
    xform->pos.x = xform->pos.y = xform->pos.z = 0.0f;
    xform->rot.x = xform->rot.y = xform->rot.z = 0.0f;
    xform->rot.w = 1.0f;
}

// Makes the pool of nodes at the start of the game: frees an old one, allocates g_node_pool_size of them, clears each
// and links it to the next as the free list. The last one is done after the loop, as it has no next.
void RR_nodePoolInit(void) {
    s16 i;

    if (s_node_pool != NULL) {
        RR_heapFree(HEAP_GENERAL, s_node_pool);
    }
    s_node_pool = RR_heapAlloc(HEAP_GENERAL, g_node_pool_size * sizeof(Node));
    s_node_free = s_node_pool;
    for (i = 0; i < g_node_pool_size - 1; i++) {
        s_node_pool[i].type = NODE_TYPE_NONE;
        s_node_pool[i].flags = 0;
        s_node_pool[i].texture = NULL;
        s_node_pool[i].xform = NULL;
        s_node_pool[i].next_same_depth = 0;
        s_node_pool[i].next_group = 0;
        s_node_pool[i].data = NULL;
        s_node_pool[i].prev = 0;
        s_node_pool[i].next = RR_nodeLink(&s_node_pool[i], &s_node_pool[i + 1]);
    }
    s_node_pool[g_node_pool_size - 1].type = NODE_TYPE_NONE;
    s_node_pool[g_node_pool_size - 1].prev = 0;
    s_node_pool[g_node_pool_size - 1].next = 0;
    s_node_pool[g_node_pool_size - 1].next_same_depth = 0;
    s_node_pool[g_node_pool_size - 1].next_group = 0;
    s_node_pool[g_node_pool_size - 1].flags = 0;
    s_node_pool[g_node_pool_size - 1].texture = NULL;
    s_node_pool[g_node_pool_size - 1].xform = NULL;
}

// Gives a node back: clears it and puts it at the head of the free list. Ignores NULL and one that is free already. A
// model's first node (NODE_TYPE_ENTITY) also frees the buffer with the transforms of the whole model, so it has to go
// last.
void RR_nodeFree(Node *node) {
    Node *head;

    s_node_used--;
    if (node == NULL || node->type == NODE_TYPE_NONE) {
        return;
    }
    if (node->type == NODE_TYPE_ENTITY) {
        RR_heapFree(HEAP_GENERAL, node->xform);
    }
    head = s_node_free;
    node->type = NODE_TYPE_NONE;
    node->data = NULL;
    node->prev = 0;
    node->next = RR_nodeLink(node, head);
    node->flags = 0;
    node->texture = NULL;
    node->xform = NULL;
    node->next_same_depth = 0;
    node->next_group = 0;
    s_node_free = node;
}

// Takes a node from the head of the free list; NULL if there is none left.
Node *RR_nodeAlloc(void) {
    Node *node;

    s_node_used++;
    node = s_node_free;
    if (node != NULL) {
        s_node_free = RR_nodeFollow(node, node->next);
        node->next = 0;
    }
    return node;
}

// Takes a node out of its list and frees it: finds both neighbours, frees the node, then links them to each other.
void RR_nodeRemove(Node *node) {
    Node *next = RR_nodeFollow(node, node->next);
    Node *prev = RR_nodeFollow(node, node->prev);

    RR_nodeFree(node);
    if (next != NULL) {
        next->prev = RR_nodeLink(next, prev);
    }
    if (prev != NULL) {
        prev->next = RR_nodeLink(prev, next);
    }
}

// Frees a model's nodes: all that come after node, one by one, then node itself, whose transforms the others use.
void RR_nodeRemoveList(Node *node) {
    while (node->next != 0) {
        RR_nodeRemove(RR_nodeFollow(node, node->next));
    }
    RR_nodeRemove(node);
}

// Makes the node list of a model from the tree in its file and returns the first node; every instance gets its own.
// RR_nodeAddObj puts the nodes in the order they are drawn, with their depth in next_same_depth, which is then turned
// into a link to the next node of the same depth. next_group is made a link to the next group (bone). Last, all
// transforms are copied to one buffer from the heap and shared out to the nodes.
Node *RR_nodeListBuild(ModelObj *obj) {
    Node *node;
    Node *later;
    s32 count;
    Xform *buf;

    s_node_list_last = NULL;
    s_node_list_first = NULL;
    RR_nodeAddObj(obj, 0);
    // next_same_depth: from the depth to a link.
    for (node = s_node_list_first; node != NULL; node = RR_nodeFollow(node, node->next)) {
        for (later = RR_nodeFollow(node, node->next); later != NULL; later = RR_nodeFollow(later, later->next)) {
            if (node->next_same_depth == later->next_same_depth) {
                break;
            }
        }
        if (later == NULL) {
            node->next_same_depth = 0;
        } else {
            node->next_same_depth = RR_nodeLink(node, later);
        }
        node->next_group = 0;
    }
    // next_group.
    for (node = s_node_list_first; node != NULL; node = later) {
        for (later = RR_nodeFollow(node, node->next); later != NULL; later = RR_nodeFollow(later, later->next)) {
            if (later->type == NODE_TYPE_GROUP) {
                break;
            }
        }
        if (later == NULL) {
            node->next_group = 0;
        } else {
            node->next_group = RR_nodeLink(node, later);
        }
    }
    // The transforms.
    count = RR_nodeCountXforms(s_node_list_first);
    buf = RR_heapAlloc(HEAP_GENERAL, count * sizeof(Xform));
    RR_xformBufInit(buf, count);
    RR_xformBufFill(obj, 0, buf);
    RR_nodeAssignXforms(s_node_list_first, buf);
    return s_node_list_first;
}

// Makes the node list of a bike's model. As RR_nodeListBuild, but next_group leads only to the next group that is a
// wheel, so that the wheels can be found and turned.
Node *RR_nodeListBuildB(ModelObj *obj) {
    Node *node;
    Node *later;
    s32 count;
    Xform *buf;

    s_node_list_last = NULL;
    s_node_list_first = NULL;
    RR_nodeAddObj(obj, 0);
    // next_same_depth: from the depth to a link.
    for (node = s_node_list_first; node != NULL; node = RR_nodeFollow(node, node->next)) {
        for (later = RR_nodeFollow(node, node->next); later != NULL; later = RR_nodeFollow(later, later->next)) {
            if (node->next_same_depth == later->next_same_depth) {
                break;
            }
        }
        if (later == NULL) {
            node->next_same_depth = 0;
        } else {
            node->next_same_depth = RR_nodeLink(node, later);
        }
        node->next_group = 0;
    }
    // next_group.
    for (node = s_node_list_first; node != NULL; node = later) {
        for (later = RR_nodeFollow(node, node->next); later != NULL; later = RR_nodeFollow(later, later->next)) {
            if (later->type == NODE_TYPE_GROUP && ((N64Group *)later->data)->is_wheel == 1) {
                break;
            }
        }
        if (later == NULL) {
            node->next_group = 0;
        } else {
            node->next_group = RR_nodeLink(node, later);
        }
    }
    // The transforms.
    count = RR_nodeCountXforms(s_node_list_first);
    buf = RR_heapAlloc(HEAP_GENERAL, count * sizeof(Xform));
    RR_xformBufInit(buf, count);
    RR_xformBufFill(obj, 0, buf);
    RR_nodeAssignXforms(s_node_list_first, buf);
    return s_node_list_first;
}

// Makes a node stand for obj: takes over its type and address and sets the flag of an entity or group. Leaves the node
// alone for any other type.
void RR_nodeSetObj(ModelObj *obj, Node *node) {
    u32 type = obj->type;

    switch (type) {
        case NODE_TYPE_ENTITY:
            node->flags = NODE_FLAG_ENTITY;
            node->type = type;
            node->data = obj;
            break;
        case NODE_TYPE_GROUP:
            node->flags = NODE_FLAG_GROUP;
            node->type = type;
            node->data = obj;
            break;
        case NODE_TYPE_SHAPE:
            node->type = type;
            node->data = obj;
            break;
        case NODE_TYPE_POLYSET:
            node->type = type;
            node->data = obj;
            break;
    }
}

// Adds obj and all below it to the end of the list being built, calling itself for the children, whose offsets it turns
// into pointers. An entity starts the list; a shape gets no node, only its children do. After a group's children the
// last node is marked as its end, so that its matrix is taken away there. next_same_depth holds the depth for now. See
// ORIGINAL BUG below.
void RR_nodeAddObj(ModelObj *obj, s32 depth) {
    Node *node;
    ObjRef *ref;
    s32 i;
    s32 count;

    switch (obj->type) {
        case NODE_TYPE_ENTITY:
            node = RR_nodeAlloc();
            ref = ((N64Entity *)obj)->children;
            s_node_list_first = node;
            s_node_list_last = node;
            RR_nodeSetObj(obj, node);
            node->next_same_depth = depth;
            count = ((N64Entity *)obj)->count;
            for (i = 0; i < count; i++) {
                ref[i].ptr = (u8 *)&ref[i] + ref[i].offset;
                RR_nodeAddObj(ref[i].ptr, depth + 1);
            }
            break;
        case NODE_TYPE_GROUP:
            node = RR_nodeAlloc();
            RR_nodeSetObj(obj, node);
            node->next_same_depth = depth;
            node->prev = RR_nodeLink(node, s_node_list_last);
            s_node_list_last->next = RR_nodeLink(s_node_list_last, node);
            s_node_list_last = node;
            count = ((N64Group *)obj)->count;
            ref = (ObjRef *)((u8 *)obj + (sizeof(N64Group) + ((N64Group *)obj)->count_18 * 0x18
                                     + ((N64Group *)obj)->count_10 * 0x10));
            for (i = 0; i < count; i++) {
                ref[i].ptr = (u8 *)&ref[i] + ref[i].offset;
                RR_nodeAddObj(ref[i].ptr, depth + 1);
            }
            // ORIGINAL BUG: a single flag, so when a group ends together with the group it is in, only one of the two
            // matrices is taken off the stack. Only one model has that, a far one of the first special bike: each time
            // it is drawn one matrix stays behind, and the stack has room for 16. The number of groups that end there
            // was needed.
            s_node_list_last->flags |= NODE_FLAG_LAST_IN_GROUP;
            break;
        case NODE_TYPE_SHAPE:
            ref = ((N64Shape *)obj)->children;
            count = ((N64Shape *)obj)->count;
            for (i = 0; i < count; i++) {
                ref[i].ptr = (u8 *)&ref[i] + ref[i].offset;
                RR_nodeAddObj(ref[i].ptr, depth + 1);
            }
            break;
        case NODE_TYPE_POLYSET:
            node = RR_nodeAlloc();
            RR_nodeSetObj(obj, node);
            node->next_same_depth = depth;
            node->prev = RR_nodeLink(node, s_node_list_last);
            s_node_list_last->next = RR_nodeLink(s_node_list_last, node);
            s_node_list_last = node;
            break;
    }
}

// Counts the nodes of a list that have a transform: the entity and the groups.
s32 RR_nodeCountXforms(Node *node) {
    s32 count = 0;

    for (; node != NULL; node = RR_nodeFollow(node, node->next)) {
        if (node->type == NODE_TYPE_GROUP || node->type == NODE_TYPE_ENTITY) {
            count++;
        }
    }
    return count;
}

// Resets the transforms of a new buffer: each gets no move and no turn, and count, how many there are.
void RR_xformBufInit(Xform *buf, s32 count) {
    s32 i;

    for (i = 0; i < count; i++) {
        RR_xformReset(&buf[i]);
        buf[i].count = count;
    }
}

// Copies the transforms of obj and all below it from the file to buf, calling itself for the children in the same order
// as RR_nodeAddObj. An entity starts at 0; s_xform_fill_count is the next free place. depth is only passed on.
void RR_xformBufFill(ModelObj *obj, s32 depth, Xform *buf) {
    ObjRef *ref = (ObjRef *)obj;
    s32 i;
    s32 count;

    switch (obj->type) {
        case NODE_TYPE_ENTITY:
            ref = ((N64Entity *)obj)->children;
            s_xform_fill_count = 0;
            RR_vec3Copy(&((N64Entity *)obj)->pos, &buf->pos);
            RR_vec4Copy(&((N64Entity *)obj)->rot, &buf[s_xform_fill_count].rot);
            s_xform_fill_count++;
            count = ((N64Entity *)obj)->count;
            for (i = 0; i < count; i++) {
                ref[i].ptr = (u8 *)&ref[i] + ref[i].offset;
                RR_xformBufFill(ref[i].ptr, depth + 1, buf);
            }
            break;
        case NODE_TYPE_GROUP:
            RR_vec3Copy(&((N64Group *)obj)->pos, &buf[s_xform_fill_count].pos);
            RR_vec4Copy(&((N64Group *)obj)->rot, &buf[s_xform_fill_count].rot);
            ref = (ObjRef *)((u8 *)obj + (sizeof(N64Group) + ((N64Group *)obj)->count_18 * 0x18
                                     + ((N64Group *)obj)->count_10 * 0x10));
            count = ((N64Group *)obj)->count;
            s_xform_fill_count++;
            for (i = 0; i < count; i++) {
                ref[i].ptr = (u8 *)&ref[i] + ref[i].offset;
                RR_xformBufFill(ref[i].ptr, depth + 1, buf);
            }
            break;
        case NODE_TYPE_SHAPE:
            ref = ((N64Shape *)obj)->children;
            count = ((N64Shape *)obj)->count;
            for (i = 0; i < count; i++) {
                ref[i].ptr = (u8 *)&ref[i] + ref[i].offset;
                RR_xformBufFill(ref[i].ptr, depth + 1, buf);
            }
            break;
        case NODE_TYPE_POLYSET:
            break;
    }
}

// Gives each entity and group of the list the next transform of buf; the order is the one RR_xformBufFill put them in.
void RR_nodeAssignXforms(Node *node, Xform *buf) {
    Xform *xform;

    if (node != NULL) {
        xform = buf;
        do {
            if (node->type == NODE_TYPE_GROUP || node->type == NODE_TYPE_ENTITY) {
                node->xform = xform;
                xform++;
            }
            node = RR_nodeFollow(node, node->next);
        } while (node != NULL);
    }
}
