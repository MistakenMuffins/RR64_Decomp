// Attempts for node.c's asm functions, with how far off each one is.
#include "common.h"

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

void func_8001C084(s32, void *);
void *func_8001BDF8(s32, s32);
void vec3_copy(Vec3f *src, Vec3f *dst);
void vec4_copy(Vec4f *src, Vec4f *dst);

s16 node_link(Node *from, Node *to);
Node *node_follow(Node *n, s16 link);
void node_free(Node *n);
void node_add_obj(ModelObj *obj, s32 depth);
s32 node_count_xforms(Node *n);
void xform_buf_init(Xform *buf, s32 count);
void xform_buf_fill(ModelObj *obj, s32 depth, Xform *buf);
void node_assign_xforms(Node *n, Xform *buf);

extern Node *D_8009DC40;
extern s32 D_8009DC44;
extern s32 D_8009DC48;
extern u32 D_800BC9BC;
extern Node *D_800BACD0;
extern Node *D_800BACD4;
extern Node *D_800BACD8;


// 30 of 82 differ: the ROM reads the loop bound D_800BC9BC before the store of next (global load above a pointer store)
void node_pool_init(void) {
    s16 i;
    Node *n;
    Node *next;

    if (D_8009DC40 != NULL) {
        func_8001C084(0, D_8009DC40);
    }
    D_8009DC40 = func_8001BDF8(0, D_800BC9BC * sizeof(Node));
    D_800BACD0 = D_8009DC40;
    for (i = 0; i < D_800BC9BC - 1; i++) {
        n = &D_8009DC40[i];
        next = &D_8009DC40[i + 1];
        n->type = 0;
        n->flags = 0;
        n->unk10 = 0;
        n->unkC = 0;
        n->unk0 = 0;
        n->unk2 = 0;
        n->data = 0;
        n->prev = 0;
        D_8009DC40[i].next = node_link(n, next);
    }
    n = &D_8009DC40[D_800BC9BC - 1];
    n->type = 0;
    n->prev = 0;
    n->next = 0;
    n->unk0 = 0;
    n->unk2 = 0;
    n->flags = 0;
    n->unk10 = 0;
    n->unkC = 0;
}

// 3 of 99 differ: the ROM hoists the 0x12 constant out of the outer second loop (into $s2 in the outer guard's delay slot); ours only out of the inner loop
Node *node_list_build(ModelObj *obj) {
    Node *n;
    Node *m;
    s32 count;
    Xform *buf;

    D_800BACD4 = NULL;
    D_800BACD8 = NULL;
    node_add_obj(obj, 0);
    for (n = D_800BACD8; n != NULL; n = node_follow(n, n->next)) {
        for (m = node_follow(n, n->next); m != NULL; m = node_follow(m, m->next)) {
            if (n->unk0 == m->unk0) {
                break;
            }
        }
        if (m == NULL) {
            n->unk0 = 0;
        } else {
            n->unk0 = node_link(n, m);
        }
        n->unk2 = 0;
    }
    for (n = D_800BACD8; n != NULL; n = m) {
        for (m = node_follow(n, n->next); m != NULL; m = node_follow(m, m->next)) {
            if (m->type == 0x12) {
                break;
            }
        }
        if (m == NULL) {
            n->unk2 = 0;
        } else {
            n->unk2 = node_link(n, m);
        }
    }
    count = node_count_xforms(D_800BACD8);
    buf = func_8001BDF8(0, count * sizeof(Xform));
    xform_buf_init(buf, count);
    xform_buf_fill(obj, 0, buf);
    node_assign_xforms(D_800BACD8, buf);
    return D_800BACD8;
}

// 9 of 106 differ: same constant-hoisting difference as node_list_build (0x12 and 1)
Node *node_list_build_b(ModelObj *obj) {
    Node *n;
    Node *m;
    s32 count;
    Xform *buf;

    D_800BACD4 = NULL;
    D_800BACD8 = NULL;
    node_add_obj(obj, 0);
    for (n = D_800BACD8; n != NULL; n = node_follow(n, n->next)) {
        for (m = node_follow(n, n->next); m != NULL; m = node_follow(m, m->next)) {
            if (n->unk0 == m->unk0) {
                break;
            }
        }
        if (m == NULL) {
            n->unk0 = 0;
        } else {
            n->unk0 = node_link(n, m);
        }
        n->unk2 = 0;
    }
    for (n = D_800BACD8; n != NULL; n = m) {
        for (m = node_follow(n, n->next); m != NULL; m = node_follow(m, m->next)) {
            if (m->type == 0x12 && ((Obj12 *)m->data)->unk16 == 1) {
                break;
            }
        }
        if (m == NULL) {
            n->unk2 = 0;
        } else {
            n->unk2 = node_link(n, m);
        }
    }
    count = node_count_xforms(D_800BACD8);
    buf = func_8001BDF8(0, count * sizeof(Xform));
    xform_buf_init(buf, count);
    xform_buf_fill(obj, 0, buf);
    node_assign_xforms(D_800BACD8, buf);
    return D_800BACD8;
}

// 14 of 145 differ: the ROM loads D_800BACD4 above the stores to the new node (global load above pointer stores), and adds 0x58 to the unk20 term instead of the unk18 one
void node_add_obj(ModelObj *obj, s32 depth) {
    Node *n;
    ObjRef *ref;
    s32 i;
    s32 count;
    u32 type;

    switch (obj->type) {
        case 0x13:
            n = node_alloc();
            ref = ((Obj13 *)obj)->children;
            D_800BACD8 = n;
            D_800BACD4 = n;
            node_set_obj(obj, n);
            n->unk0 = depth;
            count = ((Obj13 *)obj)->count;
            for (i = 0; i < count; i++) {
                ref[i].ptr = (u8 *)&ref[i] + ref[i].offset;
                node_add_obj(ref[i].ptr, depth + 1);
            }
            break;
        case 0x12:
            n = node_alloc();
            node_set_obj(obj, n);
            n->unk0 = depth;
            n->prev = node_link(n, D_800BACD4);
            D_800BACD4->next = node_link(D_800BACD4, n);
            D_800BACD4 = n;
            count = ((Obj12 *)obj)->count;
            ref = (ObjRef *)((u8 *)obj + (((Obj12 *)obj)->unk18 * 0x18 + (((Obj12 *)obj)->unk20 * 0x10 + 0x58)));
            for (i = 0; i < count; i++) {
                ref[i].ptr = (u8 *)&ref[i] + ref[i].offset;
                node_add_obj(ref[i].ptr, depth + 1);
            }
            D_800BACD4->flags |= 0x4000;
            break;
        case 0x11:
            ref = ((Obj11 *)obj)->children;
            count = ((Obj11 *)obj)->count;
            for (i = 0; i < count; i++) {
                ref[i].ptr = (u8 *)&ref[i] + ref[i].offset;
                node_add_obj(ref[i].ptr, depth + 1);
            }
            break;
        case 0x10:
            n = node_alloc();
            node_set_obj(obj, n);
            n->unk0 = depth;
            n->prev = node_link(n, D_800BACD4);
            D_800BACD4->next = node_link(D_800BACD4, n);
            D_800BACD4 = n;
            break;
    }
}

// switch and cases right, but the ROM keeps a second copy of obj in $s3 (one more register), and loads obj->count above the D_8009DC48 store
void xform_buf_fill(ModelObj *obj, s32 depth, Xform *buf) {
    ObjRef *ref;
    s32 i;
    s32 count;

    switch (obj->type) {
        case 0x13:
            ref = ((Obj13 *)obj)->children;
            D_8009DC48 = 0;
            vec3_copy(&((Obj13 *)obj)->pos, &buf->pos);
            vec4_copy(&((Obj13 *)obj)->rot, &buf[D_8009DC48].rot);
            D_8009DC48++;
            count = ((Obj13 *)obj)->count;
            for (i = 0; i < count; i++) {
                ref[i].ptr = (u8 *)&ref[i] + ref[i].offset;
                xform_buf_fill(ref[i].ptr, depth + 1, buf);
            }
            break;
        case 0x12:
            vec3_copy(&((Obj12 *)obj)->pos, &buf[D_8009DC48].pos);
            vec4_copy(&((Obj12 *)obj)->rot, &buf[D_8009DC48].rot);
            count = ((Obj12 *)obj)->count;
            ref = (ObjRef *)((u8 *)obj + (((Obj12 *)obj)->unk18 * 0x18 + (((Obj12 *)obj)->unk20 * 0x10 + 0x58)));
            D_8009DC48++;
            for (i = 0; i < count; i++) {
                ref[i].ptr = (u8 *)&ref[i] + ref[i].offset;
                xform_buf_fill(ref[i].ptr, depth + 1, buf);
            }
            break;
        case 0x11:
            ref = ((Obj11 *)obj)->children;
            count = ((Obj11 *)obj)->count;
            for (i = 0; i < count; i++) {
                ref[i].ptr = (u8 *)&ref[i] + ref[i].offset;
                xform_buf_fill(ref[i].ptr, depth + 1, buf);
            }
            break;
        case 0x10:
            break;
    }
}
