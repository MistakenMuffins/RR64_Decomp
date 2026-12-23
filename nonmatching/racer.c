// Attempts for racer.c's unmatched functions (types and globals: see src/racer.c).

// func_8004EB6C (0x608 bytes, 22 calls, 7 constants D_80004D20 - D_80004D38): parked without
// an attempt for its size. Probably the computer riders' driving: it calls the prediction
// helpers in this file (func_8004F174, func_8004F398, func_8004F494, func_8004F588), the
// steering helpers after it (func_8004F658 three times, func_80052038 twice, RR_cpuPickOffset,
// RR_cpuRandOffset, func_80053FF0) and RR_bezier2Radius / RR_clampF / RR_randF.
