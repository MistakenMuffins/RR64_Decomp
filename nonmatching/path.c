// Attempts for path.c's unmatched functions (types and globals: see src/path.c).

// func_8004FF40 (0x6EC): parked for its size. Called twice by RR_pathBuild (pass 0 and 1);
// prints "(%f, %f) -- " / "(%f, %f)\n" with osSyncPrintf, uses RR_bezier2ExtremeT/Radius,
// RR_objInit, RR_objUpdateGround and constants D_80004D84 - D_80004DA4.
