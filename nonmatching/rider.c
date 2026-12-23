// Attempts for the parked functions of src/rider.c (Rider and RiderPoint in include/bike.h).
// The logic below is believed right; only register choice / scheduling differs.

// ---- The rest of the file (0x8003AD84 - 0x800415D4) ----

// RR_riderUpdate (0x2738 bytes, not attempted): the rider's main physics step. Frame 0x1A0, all
// saved registers. Uses r->body (s4 = r + 0x108) and the two RiderPoints, the ground objects
// at 0x5C0.. (RR_objReset/RR_objUpdateGround/RR_objCopy), collision impulses
// (RR_bodyContactImpulse, func_8003AC7C, RR_vec3AddMaxLength), state changes on r->unk100 (10 reads)
// and sounds (func_800784B4 and neighbours). Its 76 constants are D_800045CC - D_800046F8.
// Also not attempted yet: func_8003E0A4, func_8003EBC0 (the rider reset: copies 0x8C bytes
// from D_800A0800[r->unk0] to r + 0xC and clears most fields), func_8003F158, func_8003F4D4
// (jump table), func_8003FE48, func_8004090C (jump table), func_80041090.
