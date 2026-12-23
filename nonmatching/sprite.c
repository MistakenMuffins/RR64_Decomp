// UPDATE 2026-12-23: tools/egcs_cc.sh now uses -fstructure-noalias, which fixes the load-ordering
// limitation described below. RR_spriteBankLoad matches and is in src/; counts for the rest are out of date.
// Attempts for sprite.c's unmatched functions (0x8001CE80 - 0x8001F6F4).
// RR_spriteBankLoad (0x110): the streamed path matches up to RR_heapAlloc. After it the ROM stores
//   bank->slots and reads bank->slot_count without rereading the stack copy of bank, and in the
//   loop rereads it above the `sh` of the flags; egcs rereads after each store through a
//   pointer (the known alias limitation). The whole-bank path differs the same way (it rereads
//   bank between the three stores).
// RR_spriteRender (0x18E0) and RR_spriteRenderQueue (0x768): not tried. Both write display lists
//   with globals (g_gfx_head, D_8009DCB0..), where the known global-load limitation hits.
// Types and prototypes: see src/sprite.c.

// Loads a sprite bank's header from ROM [start, end); its pixels and palettes [data, data_end)
// too, unless streamed, then they load per sprite on first use.
SpriteBank *RR_spriteBankLoad(u32 start, u32 end, u32 data, u32 data_end, u16 streamed) {
    SpriteBank *bank;
    SpriteBank *b;
    u16 i;

    func_8000CD34(&bank, 0, end - start, start);
    if (streamed) {
        b = bank;
        b->rom = data;
        b->streamed = 1;
        bank->slots = RR_heapAlloc(0, b->slot_count * sizeof(SpriteSlot));
        for (i = 0; i < bank->slot_count; i++) {
            bank->slots[i].flags = 0;
        }
    } else {
        func_8000CD34(&bank->data, 0, data_end - data, data);
        bank->rom = data;
        bank->streamed = 0;
        bank->slots = NULL;
    }
    g_sprite_counts[0] = 0;
    g_sprite_counts[1] = 0;
    return bank;
}
