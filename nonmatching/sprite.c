// Attempts for sprite.c's unmatched functions (0x8001CE80 - 0x8001F6F4).
// sprite_bank_load (0x110): the streamed path matches up to heap_alloc. After it the ROM stores
//   bank->slots and reads bank->slot_count without rereading the stack copy of bank, and in the
//   loop rereads it above the `sh` of the flags; egcs rereads after each store through a
//   pointer (the known alias limitation). The whole-bank path differs the same way (it rereads
//   bank between the three stores).
// sprite_render (0x18E0) and sprite_render_queue (0x768): not tried. Both write display lists
//   with globals (g_gfx_head, D_8009DCB0..), where the known global-load limitation hits.
// Types and prototypes: see src/sprite.c.

// Loads a sprite bank's header from ROM [start, end); its pixels and palettes [data, data_end)
// too, unless streamed, then they load per sprite on first use.
SpriteBank *sprite_bank_load(u32 start, u32 end, u32 data, u32 data_end, u16 streamed) {
    SpriteBank *bank;
    SpriteBank *b;
    u16 i;

    func_8000CD34(&bank, 0, end - start, start);
    if (streamed) {
        b = bank;
        b->rom = data;
        b->streamed = 1;
        bank->slots = heap_alloc(0, b->slot_count * sizeof(SpriteSlot));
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
