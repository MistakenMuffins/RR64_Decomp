// Node pool and the node list built from a model's object tree (0x8001A610 - 0x8001B278).
// The INCLUDE_ASM ones don't match yet; attempts and notes in nonmatching/node.c.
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

INCLUDE_ASM("asm/nonmatchings/node", RR_nodePoolInit);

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

INCLUDE_ASM("asm/nonmatchings/node", RR_nodeListBuild);

INCLUDE_ASM("asm/nonmatchings/node", RR_nodeListBuildB);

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

INCLUDE_ASM("asm/nonmatchings/node", RR_nodeAddObj);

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

INCLUDE_ASM("asm/nonmatchings/node", RR_xformBufFill);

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
