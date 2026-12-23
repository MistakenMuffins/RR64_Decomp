// RR_raceHudRender (0x80030220, 0x40EC bytes, about 4150 instructions): not attempted, parked.
// Too big to match in one go, and it writes display-list commands through g_gfx_head (the
// known global-load-above-pointer-store compiler difference, see docs/compiler.md).
//
// Structure, from the asm (arg: an alpha/opacity, 0x7F from its one caller at 0x8006AE74):
// - Skips to the end (0x800342C4) if D_800A2192 (u16) is set. $fp = D_800D8570 (racer table, 0x118-byte
//   entries indexed by D_800A657C, the current/viewing player; entry +0xE0 is its bike/racer).
// - u16 flags[4] on the stack at 0x68 (all set to 1) choose which HUD pieces draw.
// - RR_envColorWhite, then a G_PIPESYNC (0xE7) and a mode switch on D_800A4F24 (race mode).
// - Per mode: the speedometer (g_hud_smooth[player] eased toward racer->0x7E8 with two rodata
//   factors, drawn by func_80012668), place "%.3ld", "%ld/%ld" (position of total, D_800D7620),
//   "%ld Perps" / "%ld Pts" (cop / score modes), "Lap %ld", "%.1f\t%s" (D_800D767E).
// - Then the sprite part: RR_spriteDraw from g_ui_sprites with RR_clampF-ed sizes, "%d"
//   counters, blinking on g_frame_count, and the messages "Wrecked", "Glub glub",
//   "Catch up!", "%.1f", "You're it!" (tag mode), func_8006A460 / func_80063E88 calls.
// - Each text piece is a sprintf into a stack buffer then RR_textDrawEx, usually twice
//   (shadow, then text), with positions from g_screen_width / g_screen_height and rodata floats.
// Its rodata is the plain piece at ROM 0x4A10 - 0x4E50 (0x4E48 / 0x4E4C are stray words).
