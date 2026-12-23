// Node pool and the node list built from a model's object tree (0x8001A610 - 0x8001B278).
#include "common.h"
#include "include_asm.h"

// One entry of the node pool (0x18 bytes). Links are s16 offsets in 8-byte units.
typedef struct Node {
    s16 unk0;       // depth while building, then link to the next node of that depth
    s16 unk2;       // link to the next type-0x12 node
    u16 type;
    s16 prev;
    s16 next;
    u16 flags;
    void *unkC;
    s32 unk10;
    void *data;     // the ModelObj this node came from
} Node;

// Relative link to a child object; resolved to a pointer while walking.
typedef struct ObjRef {
    s32 offset;
    s32 unk4;
    void *ptr;
} ObjRef;

typedef struct ModelObj {
    u32 type;
} ModelObj;

typedef struct Obj11 {
    u32 type;
    u8 pad4[8];
    u16 count;
    u8 padE[0x2A];
    ObjRef children[1];     // 0x38
} Obj11;

typedef struct Obj12 {
    u32 type;
    u8 pad4[0xC];
    u16 count;      // 0x10
    u8 pad12[4];
    u16 unk16;
    u16 unk18;
    u8 pad1A[6];
    u16 unk20;
    u8 pad22[6];
    Vec4f rot;      // 0x28
    Vec3f pos;      // 0x38
    u8 pad44[0x14];
} Obj12;            // 0x58, followed by unk18 * 0x18 + unk20 * 0x10 bytes, then the children

typedef struct Obj13 {
    u32 type;
    u8 pad4[8];
    s16 count;      // 0xC
    u8 padE[0xA];
    Vec4f rot;      // 0x18
    Vec3f pos;      // 0x28
    u8 pad34[0xC];
    ObjRef children[1];     // 0x40
} Obj13;

typedef struct Xform {
    Vec3f pos;
    Vec4f rot;
    s32 count;
} Xform;

void RR_heapFree(s32, void *);
void *RR_heapAlloc(s32, s32);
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

extern Node *D_8009DC40;
extern s32 D_8009DC44;
extern s32 D_8009DC48;
extern u32 D_800BC9BC;
extern Node *D_800BACD0;
extern Node *D_800BACD4;
extern Node *D_800BACD8;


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

    if (D_8009DC40 != NULL) {
        RR_heapFree(0, D_8009DC40);
    }
    D_8009DC40 = RR_heapAlloc(0, D_800BC9BC * sizeof(Node));
    D_800BACD0 = D_8009DC40;
    for (i = 0; i < D_800BC9BC - 1; i++) {
        D_8009DC40[i].type = 0;
        D_8009DC40[i].flags = 0;
        D_8009DC40[i].unk10 = 0;
        D_8009DC40[i].unkC = 0;
        D_8009DC40[i].unk0 = 0;
        D_8009DC40[i].unk2 = 0;
        D_8009DC40[i].data = 0;
        D_8009DC40[i].prev = 0;
        D_8009DC40[i].next = RR_nodeLink(&D_8009DC40[i], &D_8009DC40[i + 1]);
    }
    D_8009DC40[D_800BC9BC - 1].type = 0;
    D_8009DC40[D_800BC9BC - 1].prev = 0;
    D_8009DC40[D_800BC9BC - 1].next = 0;
    D_8009DC40[D_800BC9BC - 1].unk0 = 0;
    D_8009DC40[D_800BC9BC - 1].unk2 = 0;
    D_8009DC40[D_800BC9BC - 1].flags = 0;
    D_8009DC40[D_800BC9BC - 1].unk10 = 0;
    D_8009DC40[D_800BC9BC - 1].unkC = 0;
}

void RR_nodeFree(Node *n) {
    Node *head;

    D_8009DC44--;
    if (n == NULL || n->type == 0) {
        return;
    }
    if (n->type == 0x13) {
        RR_heapFree(0, n->unkC);
    }
    head = D_800BACD0;
    n->type = 0;
    n->data = 0;
    n->prev = 0;
    n->next = RR_nodeLink(n, head);
    n->flags = 0;
    n->unk10 = 0;
    n->unkC = 0;
    n->unk0 = 0;
    n->unk2 = 0;
    D_800BACD0 = n;
}

Node *RR_nodeAlloc(void) {
    Node *n;

    D_8009DC44++;
    n = D_800BACD0;
    if (n != NULL) {
        D_800BACD0 = RR_nodeFollow(n, n->next);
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

    D_800BACD4 = NULL;
    D_800BACD8 = NULL;
    RR_nodeAddObj(obj, 0);
    for (n = D_800BACD8; n != NULL; n = RR_nodeFollow(n, n->next)) {
        for (m = RR_nodeFollow(n, n->next); m != NULL; m = RR_nodeFollow(m, m->next)) {
            if (n->unk0 == m->unk0) {
                break;
            }
        }
        if (m == NULL) {
            n->unk0 = 0;
        } else {
            n->unk0 = RR_nodeLink(n, m);
        }
        n->unk2 = 0;
    }
    for (n = D_800BACD8; n != NULL; n = m) {
        for (m = RR_nodeFollow(n, n->next); m != NULL; m = RR_nodeFollow(m, m->next)) {
            if (m->type == 0x12) {
                break;
            }
        }
        if (m == NULL) {
            n->unk2 = 0;
        } else {
            n->unk2 = RR_nodeLink(n, m);
        }
    }
    count = RR_nodeCountXforms(D_800BACD8);
    buf = RR_heapAlloc(0, count * sizeof(Xform));
    RR_xformBufInit(buf, count);
    RR_xformBufFill(obj, 0, buf);
    RR_nodeAssignXforms(D_800BACD8, buf);
    return D_800BACD8;
}

Node *RR_nodeListBuildB(ModelObj *obj) {
    Node *n;
    Node *m;
    s32 count;
    Xform *buf;

    D_800BACD4 = NULL;
    D_800BACD8 = NULL;
    RR_nodeAddObj(obj, 0);
    for (n = D_800BACD8; n != NULL; n = RR_nodeFollow(n, n->next)) {
        for (m = RR_nodeFollow(n, n->next); m != NULL; m = RR_nodeFollow(m, m->next)) {
            if (n->unk0 == m->unk0) {
                break;
            }
        }
        if (m == NULL) {
            n->unk0 = 0;
        } else {
            n->unk0 = RR_nodeLink(n, m);
        }
        n->unk2 = 0;
    }
    for (n = D_800BACD8; n != NULL; n = m) {
        for (m = RR_nodeFollow(n, n->next); m != NULL; m = RR_nodeFollow(m, m->next)) {
            if (m->type == 0x12 && ((Obj12 *)m->data)->unk16 == 1) {
                break;
            }
        }
        if (m == NULL) {
            n->unk2 = 0;
        } else {
            n->unk2 = RR_nodeLink(n, m);
        }
    }
    count = RR_nodeCountXforms(D_800BACD8);
    buf = RR_heapAlloc(0, count * sizeof(Xform));
    RR_xformBufInit(buf, count);
    RR_xformBufFill(obj, 0, buf);
    RR_nodeAssignXforms(D_800BACD8, buf);
    return D_800BACD8;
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
            ref = ((Obj13 *)obj)->children;
            D_800BACD8 = n;
            D_800BACD4 = n;
            RR_nodeSetObj(obj, n);
            n->unk0 = depth;
            count = ((Obj13 *)obj)->count;
            for (i = 0; i < count; i++) {
                ref[i].ptr = (u8 *)&ref[i] + ref[i].offset;
                RR_nodeAddObj(ref[i].ptr, depth + 1);
            }
            break;
        case 0x12:
            n = RR_nodeAlloc();
            RR_nodeSetObj(obj, n);
            n->unk0 = depth;
            n->prev = RR_nodeLink(n, D_800BACD4);
            D_800BACD4->next = RR_nodeLink(D_800BACD4, n);
            D_800BACD4 = n;
            count = ((Obj12 *)obj)->count;
            ref = (ObjRef *)((u8 *)obj + (sizeof(Obj12) + ((Obj12 *)obj)->unk18 * 0x18
                                     + ((Obj12 *)obj)->unk20 * 0x10));
            for (i = 0; i < count; i++) {
                ref[i].ptr = (u8 *)&ref[i] + ref[i].offset;
                RR_nodeAddObj(ref[i].ptr, depth + 1);
            }
            D_800BACD4->flags |= 0x4000;
            break;
        case 0x11:
            ref = ((Obj11 *)obj)->children;
            count = ((Obj11 *)obj)->count;
            for (i = 0; i < count; i++) {
                ref[i].ptr = (u8 *)&ref[i] + ref[i].offset;
                RR_nodeAddObj(ref[i].ptr, depth + 1);
            }
            break;
        case 0x10:
            n = RR_nodeAlloc();
            RR_nodeSetObj(obj, n);
            n->unk0 = depth;
            n->prev = RR_nodeLink(n, D_800BACD4);
            D_800BACD4->next = RR_nodeLink(D_800BACD4, n);
            D_800BACD4 = n;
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

// Copies the tree's transforms into buf in walk order (D_8009DC48 counts them).
void RR_xformBufFill(ModelObj *obj, s32 depth, Xform *buf) {
    ObjRef *ref = (ObjRef *)obj;
    s32 i;
    s32 count;

    switch (obj->type) {
        case 0x13:
            ref = ((Obj13 *)obj)->children;
            D_8009DC48 = 0;
            RR_vec3Copy(&((Obj13 *)obj)->pos, &buf->pos);
            RR_vec4Copy(&((Obj13 *)obj)->rot, &buf[D_8009DC48].rot);
            D_8009DC48++;
            count = ((Obj13 *)obj)->count;
            for (i = 0; i < count; i++) {
                ref[i].ptr = (u8 *)&ref[i] + ref[i].offset;
                RR_xformBufFill(ref[i].ptr, depth + 1, buf);
            }
            break;
        case 0x12:
            RR_vec3Copy(&((Obj12 *)obj)->pos, &buf[D_8009DC48].pos);
            RR_vec4Copy(&((Obj12 *)obj)->rot, &buf[D_8009DC48].rot);
            ref = (ObjRef *)((u8 *)obj + (sizeof(Obj12) + ((Obj12 *)obj)->unk18 * 0x18
                                     + ((Obj12 *)obj)->unk20 * 0x10));
            count = ((Obj12 *)obj)->count;
            D_8009DC48++;
            for (i = 0; i < count; i++) {
                ref[i].ptr = (u8 *)&ref[i] + ref[i].offset;
                RR_xformBufFill(ref[i].ptr, depth + 1, buf);
            }
            break;
        case 0x11:
            ref = ((Obj11 *)obj)->children;
            count = ((Obj11 *)obj)->count;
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
                n->unkC = p;
                p++;
            }
            n = RR_nodeFollow(n, n->next);
        } while (n != NULL);
    }
}
