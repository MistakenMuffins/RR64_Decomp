#include "rr64/game/draw.hpp"

#include "rr64/game/sprite_dump.hpp"
#include "rr64/game/strings.hpp"
#include "gfx_util.hpp"

namespace rr64 {

using namespace gfx_util;


// orig: 0x8001EB90 sprite_draw
void sprite_draw(u32 bank, u16 id, f32 x, f32 y, const SpriteArgs& a) {
    const u32 buffer = static_cast<u32>(g_gfx_buffer);
    u16& count = mem::at<u16>(SPRITE_COUNTS_ADDR + buffer * 2);
    const u32 index = count;
    if (index >= SPRITE_QUEUE_MAX) {
        return;
    }
    count = static_cast<u16>(index + 1);

    const u32 e = SPRITE_QUEUE_ADDR + buffer * SPRITE_BUFFER_SIZE + index * SPRITE_ENTRY_SIZE;
    mem::at<u32>(e + 0x00) = bank;
    mem::at<u16>(e + 0x10) = id;
    mem::at<u16>(e + 0x12) = a.flags;
    mem::at<f32>(e + 0x14) = x;
    mem::at<f32>(e + 0x18) = y;
    mem::at<f32>(e + 0x1C) = a.unk_1C;
    mem::at<f32>(e + 0x20) = a.sx;
    mem::at<f32>(e + 0x24) = a.sy;
    for (u32 i = 0; i < 7; ++i) {
        mem::at<f32>(e + 0x28 + i * 4) = a.unk_28[i];
    }
    mem::at<s16>(e + 0x44) = a.unk_44;
    mem::at<s16>(e + 0x46) = a.unk_46;
    mem::at<u16>(e + 0x48) = a.unk_48;

    if (mem::at<u32>(bank + 0x14) != 0) {
        func_8001E948(bank, id, a.flags, a.unk_44);
    }
    spriteDump(bank, id);  // OpenRoad64: no-op unless OPENROAD64_DUMP_SPRITES is set
}

// orig: 0x8002FBA0 rect_fill
void rect_fill(f32 x, f32 y, f32 w, f32 h, u32 color) {
    const f32 rgba[4] = {mem::at<f32>(color + 0x0), mem::at<f32>(color + 0x4),
                         mem::at<f32>(color + 0x8), mem::at<f32>(color + 0xC)};
    rect_fill(x, y, w, h, rgba);
}

void rect_fill(f32 x, f32 y, f32 w, f32 h, const f32 (&rgba)[4]) {
    unk_800B1A20 = 0;
    unk_8009DB2C = 0;

    gfx(0xE7000000, 0x00000000);  // pipe sync
    gfx(0xE3000A01, 0x00000000);  // other mode H: ...
    gfx(0xE3000C00, 0x00000000);
    gfx(0xE3001001, 0x00000000);
    gfx(0xE3000F00, 0x00000000);
    gfx(0xE2001E01, 0x00000001);  // other mode L
    gfx(0xE3001201, 0x00002000);
    gfx(0xE200001C, 0x00504240);  // render mode
    gfx(0xE7000000, 0x00000000);  // pipe sync

    const u32 r = f32_to_u32(rgba[0] * 255.0f);
    const u32 g = f32_to_u32(rgba[1] * 255.0f);
    const u32 b = f32_to_u32(rgba[2] * 255.0f);
    const u32 al = f32_to_u32(rgba[3] * 255.0f);
    gfx(0xFA000000, (r << 24) | ((g & 0xFF) << 16) | ((b & 0xFF) << 8) | (al & 0xFF));  // prim colour

    gfx(0xFCFFFFFF, 0xFFFDF6FB);  // combine: primitive colour
    gfx(0xD7000000, 0x80008000);  // texture
    gfx(0xE4000000 | (rect_coord(x + w) << 12) | rect_coord(y + h),
        (rect_coord(x) << 12) | rect_coord(y));  // texture rectangle
    gfx(0xE1000000, 0x00000000);
    gfx(0xF1000000, 0x00000000);
}

// orig: 0x800796F8 text_draw
void text_draw(u32 str, f32 x, f32 y, u32 color, s16 mode, f32 scale) {
    TextStyle style;
    for (u32 i = 0; i < 4; ++i) {
        style.color[i] = mem::at<u8>(color + i);
    }
    style.mode = mode;
    style.unk_57 = 1;
    style.scale = scale;
    text_draw_ex(str, x * g_ui_scale_x, y * g_ui_scale_y, style);
}

// orig: 0x800795AC text_draw_ex
void text_draw_ex(u32 str, f32 x, f32 y, const TextStyle& style) {
    const s32 index = g_text_count;
    if (index >= TEXT_QUEUE_MAX) {
        return;
    }
    const u32 e = TEXT_QUEUE_ADDR + static_cast<u32>(index) * TEXT_ENTRY_SIZE;
    str_copy_n(e, str, TEXT_COPY_LIMIT);  // the text itself, at +0x00
    mem::at<f32>(e + 0x40) = x;
    mem::at<f32>(e + 0x44) = y;
    for (u32 i = 0; i < 4; ++i) {
        mem::at<u8>(e + 0x48 + i) = style.color[i];
        mem::at<u8>(e + 0x4C + i) = style.color2[i];
    }
    mem::at<f32>(e + 0x50) = style.scale;
    mem::at<s16>(e + 0x54) = style.mode;
    mem::at<u8>(e + 0x56) = style.unk_56;
    mem::at<u8>(e + 0x57) = style.unk_57;
    g_text_count = index + 1;
}

} // namespace rr64
