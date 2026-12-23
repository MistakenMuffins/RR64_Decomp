// UPDATE 2026-12-23: tools/egcs_cc.sh now uses -fstructure-noalias, which fixes the load-ordering
// limitation described below. RR_linkFree matches and is in src/; counts for the rest are out of date.
// Attempts for link.c's unmatched functions (0x8001C850 - 0x8001CA90).
// RR_linkPoolInit (0x1C8): code and order match; the ROM hoists the load of D_800BC9A4 out of
//   the loop (the known global-hoisting limitation) and so has different saved registers.
//   With a local n = D_800BC9A4 - 1 the loop matches but the s-registers are permuted.
// RR_linkFree (0x78): 4 of 30 differ. The ROM loads D_800BC990 and -1 above the first two
//   pointer stores (the known load-above-pointer-stores limitation).
// Types and prototypes: see src/link.c.

void RR_linkPoolInit(void) {
    s16 i;
    Link *p;

    D_8009DCA4 = 0;
    if (D_8009DCA0 != NULL) {
        RR_heapFree(0, D_8009DCA0);
    }
    p = RR_heapAlloc(0, D_800BC9A4 * sizeof(Link));
    D_8009DCA0 = p;
    D_800BC990 = p;
    for (i = 0; i < D_800BC9A4 - 1; i++) {
        p[i].unk0 = NULL;
        p[i].unk4 = NULL;
        p[i].unk8 = p[i].unkC = p[i].unk10 = p[i].unk18 = p[i].unk1C = p[i].unk20 = 0.0f;
        p[i].unk14 = 1.0f;
        p[i].unk24 = -1;
        p[i].unk26 = 0;
        p[i].prev = NULL;
        p[i].next = &p[i + 1];
    }
    p = D_8009DCA0 + D_800BC9A4 - 1;
    p->unk0 = NULL;
    p->unk4 = NULL;
    p->unk8 = p->unkC = p->unk10 = p->unk18 = p->unk1C = p->unk20 = 0.0f;
    p->unk14 = 1.0f;
    p->unk24 = -1;
    p->unk26 = 0;
    p->prev = NULL;
    p->next = NULL;
}

void RR_linkFree(Link *p) {
    Link *next;
    f32 zero;
    f32 one;

    D_8009DCA4--;
    if (p != NULL && p->unk0 != NULL) {
        zero = 0.0f;
        one = 1.0f;
        next = D_800BC990;
        p->unk0 = NULL;
        p->unk4 = NULL;
        p->unk24 = -1;
        p->unk26 = 0;
        p->prev = NULL;
        D_800BC990 = p;
        p->unk20 = zero;
        p->unk1C = zero;
        p->unk18 = zero;
        p->unk10 = zero;
        p->unkC = zero;
        p->unk8 = zero;
        p->unk14 = one;
        p->next = next;
    }
}
