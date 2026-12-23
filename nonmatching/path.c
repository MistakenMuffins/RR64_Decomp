// Attempts for path.c's unmatched functions (types and globals: see src/path.c).

// func_8004F8A8 (0x118): 13 instructions off. Two causes: the ROM loads D_800A21C4 above the
// store of prev->b.y (the known "global load moved above a pointer store" compiler difference;
// copying it into a local first changes nothing), and the ROM's two `addu` for &D_800A21C8[i]
// in the branches have the operands the other way round (offset first). Tried: one local s for
// all three, `i + D_800A21C8`, `D_800A21C8; s += i` (worse), separate locals per branch (best).
// Moves segment i's middle control point (or, for odd i, the shared end points) along its normal.
void func_8004F8A8(s32 i, f32 k) {
    Vec2f n;
    PathSeg *s;
    PathSeg *prev;
    PathSeg *next;

    RR_bezier2Normal(&D_800A21C8[i].a, &D_800A21C8[i].b, &D_800A21C8[i].c, &n, 0.5f);
    n.x *= k;
    n.y *= k;
    if (!(i & 1)) {
        PathSeg *e = &D_800A21C8[i];

        e->c.x += n.x;
        e->c.y += n.y;
    } else {
        s = &D_800A21C8[i];
        prev = s - 1;
        prev->b.x += n.x;
        prev->b.y += n.y;
        if (i + 1 < D_800A21C4) {
            s[1].a.x += n.x;
            next = s + 1;
            next->a.y += n.y;
        }
    }
}


// func_8004F9C0 (0x580): parked for its size. Walks the segments, groups runs whose curvature
// (PathSeg +0x28) stays under D_800A21D0, measures how far the curve strays from the chord
// (RR_bezier2Point + RR_vec2SegmentNearest) and calls func_8004F8A8 to straighten them;
// sets flag bits 1/2/4 in PathSeg +0x4C. Uses D_800A21D0, D_800A21D4, D_80004D5C - D_80004D64.

// func_8004FF40 (0x6EC): parked for its size. Called twice by RR_pathBuild (pass 0 and 1);
// prints "(%f, %f) -- " / "(%f, %f)\n" with osSyncPrintf, uses RR_bezier2ExtremeT/Radius,
// RR_objInit, RR_objUpdateGround and constants D_80004D84 - D_80004DA4.
