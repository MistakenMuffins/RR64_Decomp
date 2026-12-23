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

/* " CONTINUE" in src/frontend_b.c's rodata: the later screens (still asm) use the same string. */
D_800016FC = 0x800016FC;
/* RR_optionsMenuRender's strings in src/frontend_c.c's rodata, also used by the later screens (asm, and the pause menu in src/frontend_d.c):
   "High Res", "%d", " BACK" and " DONE". */
D_80002620 = 0x80002620;
D_8000262C = 0x8000262C;
D_80002630 = 0x80002630;
D_80002644 = 0x80002644;
/* Strings in src/frontend_c.c's rodata (RR_raceSetupRender, RR_gameSelectRender) that the later screens (still asm) share.
   Drop these lines once those screens are C in the same file. */
D_800028F8 = 0x800028F8;
D_800028FC = 0x800028FC;
D_80002910 = 0x80002910;
D_80002920 = 0x80002920;
D_80002934 = 0x80002934;
D_80002948 = 0x80002948;
D_800029C0 = 0x800029C0;
D_800029FC = 0x800029FC;
D_80002A0C = 0x80002A0C;
D_80002A20 = 0x80002A20;
D_80002A34 = 0x80002A34;
D_80002A48 = 0x80002A48;
D_80002BB4 = 0x80002BB4;
D_80002BC4 = 0x80002BC4;
D_80002BD0 = 0x80002BD0;
D_80002BD4 = 0x80002BD4;
D_80002BE8 = 0x80002BE8;
D_80002C00 = 0x80002C00;
D_80002CC0 = 0x80002CC0;
/* "Yes" and "No", literals in src/frontend_d.c, also used by the pause menu's lines in .data. */
D_80003248 = 0x80003248;
D_8000324C = 0x8000324C;
/* func_80009808 (invalidates the instruction cache) ends at 0x80000000 + 16 KB - 0x20; splat takes that
   constant for an address inside hud.c's rodata. */
D_80003FE0 = 0x80003FE0;
