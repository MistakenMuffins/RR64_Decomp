/* libultra variables the boot code (IPL3) leaves in low memory. */
osTvType       = 0x80000300;
osRomType      = 0x80000304;
osRomBase      = 0x80000308;
osResetType    = 0x8000030C;
osCicId        = 0x80000310;
osVersion      = 0x80000314;
osMemSize      = 0x80000318;
osAppNMIBuffer = 0x8000031C;

/* Ends of the music banks src/audio.c copies from ROM (each is the next one's start). */
D_B1305500_end = 0xB1312CF0;
D_B1E06160_end = 0xB1E08380;
D_B1E08380_end = 0xB1E083F0;
D_B1E083F0_end = 0xB1E08460;
D_B1E08460_end = 0xB1E084D0;
D_B1E084D0_end = 0xB1E08540;
D_B1E08540_end = 0xB1E085B0;
D_B1E085B0_end = 0xB1E08620;
D_B1E08620_end = 0xB1E08690;

/* End of the UI sprite bank's header (src/game_thread.c); its pixels start there. */
D_B1E08690_end = 0xB1E0A7B0;

/* Ends of the start-up files src/load.c loads from ROM (most are the next one's start). */
D_B0162A00_end = 0xB018B280;
D_B018B280_end = 0xB018D380;
D_B1017080_end = 0xB1018100;
D_B1018100_end = 0xB1019180;
D_B1019180_end = 0xB101A200;
D_B101A200_end = 0xB101B280;
D_B101B280_end = 0xB101C300;
D_B101C300_end = 0xB101D440;
D_B12F77C0_end = 0xB12FA240;
D_B12FA240_end = 0xB1303200;
D_B1304DC0_end = 0xB1305500;

/* End of rspboot (src/video.c); the graphics microcode starts there. */
D_8007E8F0_end = 0x8007E9C0;

/* "Yes" and "No", literals in src/frontend.c, also used by the pause menu's lines in .data. */
D_80003248 = 0x80003248;
D_8000324C = 0x8000324C;
/* A name in the credits (D_80001FD8 in src/frontend.c); splat takes the pointer to it in .data for a function's. */
func_80001FD8 = 0x80001FD8;
/* func_800097EC (writes back the data cache) ends at 0x80000000 + 8 KB - 0x10; splat takes that constant for
   an address inside the credits. */
D_80001FF0 = 0x80001FF0;
/* func_80009808 (invalidates the instruction cache) ends at 0x80000000 + 16 KB - 0x20; splat takes that
   constant for an address inside hud.c's rodata. */
D_80003FE0 = 0x80003FE0;
