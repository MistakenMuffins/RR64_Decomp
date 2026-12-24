/* libultra variables the boot code (IPL3) leaves in low memory. */
osTvType       = 0x80000300;
osRomType      = 0x80000304;
osRomBase      = 0x80000308;
osResetType    = 0x8000030C;
osCicId        = 0x80000310;
osVersion      = 0x80000314;
osMemSize      = 0x80000318;
osAppNMIBuffer = 0x8000031C;

/* Ends of the music banks src/audio/audio.c copies from ROM (each is the next one's start). */
s_sample_bank_rom_end = 0xB1312CF0;
s_fx_bank_rom_end = 0xB1E08380;
s_song1_rom_end = 0xB1E083F0;
s_song2_rom_end = 0xB1E08460;
s_song3_rom_end = 0xB1E084D0;
s_song4_rom_end = 0xB1E08540;
s_song5_rom_end = 0xB1E085B0;
s_song6_rom_end = 0xB1E08620;
s_song7_rom_end = 0xB1E08690;

/* End of the UI sprite bank's header (src/core/game_thread.c); its pixels start there. */
s_ui_sprites_rom_header_end = 0xB1E0A7B0;

/* Ends of the start-up files src/core/load.c loads from ROM (most are the next one's start). */
s_rider_anims_rom_end = 0xB018B280;
s_decal_models_rom_end = 0xB018D380;
s_font_medium_rom_end = 0xB1018100;
s_font_small_rom_end = 0xB1019180;
s_font_large_rom_end = 0xB101A200;
s_font_large_2_rom_end = 0xB101B280;
s_font_large_3_rom_end = 0xB101C300;
s_speedometer_rom_end = 0xB101D440;
s_weapon_anims_rom_end = 0xB12FA240;
s_weapon_models_rom_end = 0xB1303200;
s_spawn_points_rom_end = 0xB1305500;

/* The RSP programs. They lie inside .text, where tools/make_symbols.py takes no data symbols. */
n_aspMainTextStart = 0x8007DC90;
rspbootTextStart = 0x8007E8F0;
gspF3DEX2_NoN_fifoTextStart = 0x8007E9C0;
/* End of rspboot (src/gfx/video.c): the same address again, but a separate symbol. */
rspbootTextEnd = 0x8007E9C0;

/* "Yes" and "No", literals in src/menu/frontend.c, also used by the pause menu's lines in .data. */
D_80003248 = 0x80003248;
D_8000324C = 0x8000324C;
/* A name in the credits (D_80001FD8 in src/menu/frontend.c); splat takes the pointer to it in .data for a function's. */
func_80001FD8 = 0x80001FD8;
/* func_800097EC (writes back the data cache) ends at 0x80000000 + 8 KB - 0x10; splat takes that constant for
   an address inside the credits. */
D_80001FF0 = 0x80001FF0;
/* func_80009808 (invalidates the instruction cache) ends at 0x80000000 + 16 KB - 0x20; splat takes that
   constant for an address inside hud.c's rodata. */
D_80003FE0 = 0x80003FE0;
