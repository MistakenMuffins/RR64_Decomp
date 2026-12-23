// Attempts for save.c's unmatched functions (0x8001F960 - 0x80020FE0). Types and prototypes:
// see src/save.c (D_800B0AA0 volatile, D_800C07C0 u16 were needed to get close).
// func_8001F9F4 (0xD48): the Controller Pak menu (strings "Repair Failed", "Unused Pages",
//   "A-Button Deletes"...). Not tried.
// RR_pakScan (0x40C): logic right (see below), ours is 239 instructions against 259. The ROM keeps
//   &errs[i], &states[i], &states[i].company_code and &states[i].game_name as loop pointers
//   (two of them spilled), recomputes game_code/ext_name from i << 5, rematerialises every
//   global address and leaves the jal delay slots after func_8000B8BC/RR_pakScan empty; ours
//   keeps only the errs pointer and uses branch-likelies. A PfsState *ps local didn't help.
