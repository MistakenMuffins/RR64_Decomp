// Attempts for path.c's unmatched functions (types and globals: see src/path.c).

// func_8004F9C0 (0x580): parked for its size. Walks the segments, groups runs whose curvature
// (PathSeg +0x28) stays under D_800A21D0, measures how far the curve strays from the chord
// (RR_bezier2Point + RR_vec2SegmentNearest) and calls func_8004F8A8 to straighten them;
// sets flag bits 1/2/4 in PathSeg +0x4C. Uses D_800A21D0, D_800A21D4, D_80004D5C - D_80004D64.

// func_8004FF40 (0x6EC): parked for its size. Called twice by RR_pathBuild (pass 0 and 1);
// prints "(%f, %f) -- " / "(%f, %f)\n" with osSyncPrintf, uses RR_bezier2ExtremeT/Radius,
// RR_objInit, RR_objUpdateGround and constants D_80004D84 - D_80004DA4.
