// Node pool and the node list built from a model's object tree (0x8001A610 - 0x8001B278).
#include "common.h"
#include "model.h"

typedef struct N64Shape {
    u32 type;
    u8 pad4[8];
    u16 count;
    u8 padE[0x2A];
    ObjRef children[1];     // 0x38
} N64Shape;

void RR_heapFree(s32, void *);
void *RR_heapAlloc(s32, u32);
void RR_vec3Copy(Vec3f *src, Vec3f *dst);
void RR_vec4Copy(Vec4f *src, Vec4f *dst);

s16 RR_nodeLink(Node *from, Node *to);
Node *RR_nodeFollow(Node *n, s16 link);
void RR_nodeFree(Node *n);
void RR_nodeAddObj(ModelObj *obj, s32 depth);
s32 RR_nodeCountXforms(Node *n);
void RR_xformBufInit(Xform *buf, s32 count);
void RR_xformBufFill(ModelObj *obj, s32 depth, Xform *buf);
void RR_nodeAssignXforms(Node *n, Xform *buf);

extern Node *g_node_pool;
extern s32 g_node_used;
extern s32 g_xform_fill_count;
extern u32 g_node_pool_size;
extern Node *g_node_free;
extern Node *g_node_list_last;
extern Node *g_node_list_first;

s16 RR_nodeLink(Node *from, Node *to) {
    if (to != NULL) {
        return ((u32)to >> 3) - ((u32)from >> 3);
    }
    return 0;
}

Node *RR_nodeFollow(Node *n, s16 link) {
    if (link > 0) {
        return (Node *)((u8 *)n + link * 8);
    }
    if (link < 0) {
        return (Node *)((u8 *)n - (s16)-link * 8);
    }
    return NULL;
}

void RR_xformReset(Xform *x) {
    x->pos.x = x->pos.y = x->pos.z = 0.0f;
    x->rot.x = x->rot.y = x->rot.z = 0.0f;
    x->rot.w = 1.0f;
}

void RR_nodePoolInit(void) {
    s16 i;

    if (g_node_pool != NULL) {
        RR_heapFree(0, g_node_pool);
    }
    g_node_pool = RR_heapAlloc(0, g_node_pool_size * sizeof(Node));
    g_node_free = g_node_pool;
    for (i = 0; i < g_node_pool_size - 1; i++) {
        g_node_pool[i].type = 0;
        g_node_pool[i].flags = 0;
        g_node_pool[i].texture = NULL;
        g_node_pool[i].xform = NULL;
        g_node_pool[i].next_same_depth = 0;
        g_node_pool[i].next_group = 0;
        g_node_pool[i].data = NULL;
        g_node_pool[i].prev = 0;
        g_node_pool[i].next = RR_nodeLink(&g_node_pool[i], &g_node_pool[i + 1]);
    }
    g_node_pool[g_node_pool_size - 1].type = 0;
    g_node_pool[g_node_pool_size - 1].prev = 0;
    g_node_pool[g_node_pool_size - 1].next = 0;
    g_node_pool[g_node_pool_size - 1].next_same_depth = 0;
    g_node_pool[g_node_pool_size - 1].next_group = 0;
    g_node_pool[g_node_pool_size - 1].flags = 0;
    g_node_pool[g_node_pool_size - 1].texture = NULL;
    g_node_pool[g_node_pool_size - 1].xform = NULL;
}

void RR_nodeFree(Node *n) {
    Node *head;

    g_node_used--;
    if (n == NULL || n->type == 0) {
        return;
    }
    if (n->type == 0x13) {
        RR_heapFree(0, n->xform);
    }
    head = g_node_free;
    n->type = 0;
    n->data = NULL;
    n->prev = 0;
    n->next = RR_nodeLink(n, head);
    n->flags = 0;
    n->texture = NULL;
    n->xform = NULL;
    n->next_same_depth = 0;
    n->next_group = 0;
    g_node_free = n;
}

Node *RR_nodeAlloc(void) {
    Node *n;

    g_node_used++;
    n = g_node_free;
    if (n != NULL) {
        g_node_free = RR_nodeFollow(n, n->next);
        n->next = 0;
    }
    return n;
}

void RR_nodeRemove(Node *n) {
    Node *next = RR_nodeFollow(n, n->next);
    Node *prev = RR_nodeFollow(n, n->prev);

    RR_nodeFree(n);
    if (next != NULL) {
        next->prev = RR_nodeLink(next, prev);
    }
    if (prev != NULL) {
        prev->next = RR_nodeLink(prev, next);
    }
}

void RR_nodeRemoveList(Node *n) {
    while (n->next != 0) {
        RR_nodeRemove(RR_nodeFollow(n, n->next));
    }
    RR_nodeRemove(n);
}

Node *RR_nodeListBuild(ModelObj *obj) {
    Node *n;
    Node *m;
    s32 count;
    Xform *buf;

    g_node_list_last = NULL;
    g_node_list_first = NULL;
    RR_nodeAddObj(obj, 0);
    for (n = g_node_list_first; n != NULL; n = RR_nodeFollow(n, n->next)) {
        for (m = RR_nodeFollow(n, n->next); m != NULL; m = RR_nodeFollow(m, m->next)) {
            if (n->next_same_depth == m->next_same_depth) {
                break;
            }
        }
        if (m == NULL) {
            n->next_same_depth = 0;
        } else {
            n->next_same_depth = RR_nodeLink(n, m);
        }
        n->next_group = 0;
    }
    for (n = g_node_list_first; n != NULL; n = m) {
        for (m = RR_nodeFollow(n, n->next); m != NULL; m = RR_nodeFollow(m, m->next)) {
            if (m->type == 0x12) {
                break;
            }
        }
        if (m == NULL) {
            n->next_group = 0;
        } else {
            n->next_group = RR_nodeLink(n, m);
        }
    }
    count = RR_nodeCountXforms(g_node_list_first);
    buf = RR_heapAlloc(0, count * sizeof(Xform));
    RR_xformBufInit(buf, count);
    RR_xformBufFill(obj, 0, buf);
    RR_nodeAssignXforms(g_node_list_first, buf);
    return g_node_list_first;
}

Node *RR_nodeListBuildB(ModelObj *obj) {
    Node *n;
    Node *m;
    s32 count;
    Xform *buf;

    g_node_list_last = NULL;
    g_node_list_first = NULL;
    RR_nodeAddObj(obj, 0);
    for (n = g_node_list_first; n != NULL; n = RR_nodeFollow(n, n->next)) {
        for (m = RR_nodeFollow(n, n->next); m != NULL; m = RR_nodeFollow(m, m->next)) {
            if (n->next_same_depth == m->next_same_depth) {
                break;
            }
        }
        if (m == NULL) {
            n->next_same_depth = 0;
        } else {
            n->next_same_depth = RR_nodeLink(n, m);
        }
        n->next_group = 0;
    }
    for (n = g_node_list_first; n != NULL; n = m) {
        for (m = RR_nodeFollow(n, n->next); m != NULL; m = RR_nodeFollow(m, m->next)) {
            if (m->type == 0x12 && ((N64Group *)m->data)->is_wheel == 1) {
                break;
            }
        }
        if (m == NULL) {
            n->next_group = 0;
        } else {
            n->next_group = RR_nodeLink(n, m);
        }
    }
    count = RR_nodeCountXforms(g_node_list_first);
    buf = RR_heapAlloc(0, count * sizeof(Xform));
    RR_xformBufInit(buf, count);
    RR_xformBufFill(obj, 0, buf);
    RR_nodeAssignXforms(g_node_list_first, buf);
    return g_node_list_first;
}

void RR_nodeSetObj(ModelObj *obj, Node *n) {
    u32 type = obj->type;

    switch (type) {
        case 0x13:
            n->flags = 0x1000;
            n->type = type;
            n->data = obj;
            break;
        case 0x12:
            n->flags = 0x2000;
            n->type = type;
            n->data = obj;
            break;
        case 0x11:
            n->type = type;
            n->data = obj;
            break;
        case 0x10:
            n->type = type;
            n->data = obj;
            break;
    }
}

void RR_nodeAddObj(ModelObj *obj, s32 depth) {
    Node *n;
    ObjRef *ref;
    s32 i;
    s32 count;

    switch (obj->type) {
        case 0x13:
            n = RR_nodeAlloc();
            ref = ((N64Entity *)obj)->children;
            g_node_list_first = n;
            g_node_list_last = n;
            RR_nodeSetObj(obj, n);
            n->next_same_depth = depth;
            count = ((N64Entity *)obj)->count;
            for (i = 0; i < count; i++) {
                ref[i].ptr = (u8 *)&ref[i] + ref[i].offset;
                RR_nodeAddObj(ref[i].ptr, depth + 1);
            }
            break;
        case 0x12:
            n = RR_nodeAlloc();
            RR_nodeSetObj(obj, n);
            n->next_same_depth = depth;
            n->prev = RR_nodeLink(n, g_node_list_last);
            g_node_list_last->next = RR_nodeLink(g_node_list_last, n);
            g_node_list_last = n;
            count = ((N64Group *)obj)->count;
            ref = (ObjRef *)((u8 *)obj + (sizeof(N64Group) + ((N64Group *)obj)->unk18 * 0x18
                                     + ((N64Group *)obj)->unk20 * 0x10));
            for (i = 0; i < count; i++) {
                ref[i].ptr = (u8 *)&ref[i] + ref[i].offset;
                RR_nodeAddObj(ref[i].ptr, depth + 1);
            }
            g_node_list_last->flags |= 0x4000;
            break;
        case 0x11:
            ref = ((N64Shape *)obj)->children;
            count = ((N64Shape *)obj)->count;
            for (i = 0; i < count; i++) {
                ref[i].ptr = (u8 *)&ref[i] + ref[i].offset;
                RR_nodeAddObj(ref[i].ptr, depth + 1);
            }
            break;
        case 0x10:
            n = RR_nodeAlloc();
            RR_nodeSetObj(obj, n);
            n->next_same_depth = depth;
            n->prev = RR_nodeLink(n, g_node_list_last);
            g_node_list_last->next = RR_nodeLink(g_node_list_last, n);
            g_node_list_last = n;
            break;
    }
}

s32 RR_nodeCountXforms(Node *n) {
    s32 count = 0;

    for (; n != NULL; n = RR_nodeFollow(n, n->next)) {
        if (n->type == 0x12 || n->type == 0x13) {
            count++;
        }
    }
    return count;
}

void RR_xformBufInit(Xform *buf, s32 count) {
    s32 i;

    for (i = 0; i < count; i++) {
        RR_xformReset(&buf[i]);
        buf[i].count = count;
    }
}

// Copies the tree's transforms into buf in walk order (g_xform_fill_count counts them).
void RR_xformBufFill(ModelObj *obj, s32 depth, Xform *buf) {
    ObjRef *ref = (ObjRef *)obj;
    s32 i;
    s32 count;

    switch (obj->type) {
        case 0x13:
            ref = ((N64Entity *)obj)->children;
            g_xform_fill_count = 0;
            RR_vec3Copy(&((N64Entity *)obj)->pos, &buf->pos);
            RR_vec4Copy(&((N64Entity *)obj)->rot, &buf[g_xform_fill_count].rot);
            g_xform_fill_count++;
            count = ((N64Entity *)obj)->count;
            for (i = 0; i < count; i++) {
                ref[i].ptr = (u8 *)&ref[i] + ref[i].offset;
                RR_xformBufFill(ref[i].ptr, depth + 1, buf);
            }
            break;
        case 0x12:
            RR_vec3Copy(&((N64Group *)obj)->pos, &buf[g_xform_fill_count].pos);
            RR_vec4Copy(&((N64Group *)obj)->rot, &buf[g_xform_fill_count].rot);
            ref = (ObjRef *)((u8 *)obj + (sizeof(N64Group) + ((N64Group *)obj)->unk18 * 0x18
                                     + ((N64Group *)obj)->unk20 * 0x10));
            count = ((N64Group *)obj)->count;
            g_xform_fill_count++;
            for (i = 0; i < count; i++) {
                ref[i].ptr = (u8 *)&ref[i] + ref[i].offset;
                RR_xformBufFill(ref[i].ptr, depth + 1, buf);
            }
            break;
        case 0x11:
            ref = ((N64Shape *)obj)->children;
            count = ((N64Shape *)obj)->count;
            for (i = 0; i < count; i++) {
                ref[i].ptr = (u8 *)&ref[i] + ref[i].offset;
                RR_xformBufFill(ref[i].ptr, depth + 1, buf);
            }
            break;
        case 0x10:
            break;
    }
}

void RR_nodeAssignXforms(Node *n, Xform *buf) {
    Xform *p;

    if (n != NULL) {
        p = buf;
        do {
            if (n->type == 0x12 || n->type == 0x13) {
                n->xform = p;
                p++;
            }
            n = RR_nodeFollow(n, n->next);
        } while (n != NULL);
    }
}
