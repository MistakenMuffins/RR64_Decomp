#pragma once

// 2D drawing used by menus, the HUD and the intro: sprites (queued per frame),
// filled rectangles and text. Coordinates are in screen pixels unless noted.

#include "rr64/call.hpp"
#include "rr64/mem.hpp"
#include "rr64/types.hpp"

namespace rr64 {

// ---- Data ------------------------------------------------------------------

inline constexpr Var<u32, 0x800AC650> g_gfx_head{};      // next free display-list slot
inline constexpr Var<s32, 0x8009CBA4> g_gfx_buffer{};    // buffer being built this frame (0/1)
inline constexpr Var<f32, 0x800B07D0> g_ui_scale_x{};    // probably screen width / 320
inline constexpr Var<f32, 0x800B07D4> g_ui_scale_y{};    // probably screen height / 240
inline constexpr Var<s32, 0x800B1A20> unk_800B1A20{};    // cleared by rect_fill (render state cache?)
inline constexpr Var<s32, 0x8009DB2C> unk_8009DB2C{};    // cleared by rect_fill (render state cache?)

// Sprite queue: two buffers (one per frame being built) of up to 96 entries.
inline constexpr u32 SPRITE_COUNTS_ADDR = 0x800BC9D0;  // u16[2]
inline constexpr u32 SPRITE_QUEUE_ADDR = 0x800BCAD8;   // SpriteEntry[2][96]
inline constexpr u32 SPRITE_QUEUE_MAX = 96;
inline constexpr u32 SPRITE_ENTRY_SIZE = 0x4C;
inline constexpr u32 SPRITE_BUFFER_SIZE = SPRITE_QUEUE_MAX * SPRITE_ENTRY_SIZE;  // 0x1C80

// Text queue: up to 64 strings per frame, drawn later.
inline constexpr Var<s32, 0x800A76A0> g_text_count{};
inline constexpr u32 TEXT_QUEUE_ADDR = 0x800D9650;  // TextEntry[64]
inline constexpr s32 TEXT_QUEUE_MAX = 64;
inline constexpr u32 TEXT_ENTRY_SIZE = 0x58;
inline constexpr s32 TEXT_COPY_LIMIT = 0x3F;      // str_copy_n limit: at most 62 characters kept

// How a queued string looks.
struct TextStyle {
    u8 color[4] = {255, 255, 255, 255};  // RGBA
    u8 color2[4] = {0, 0, 0, 0};          // second RGBA (shadow/outline?), 0 from text_draw
    s16 mode = 0;
    u8 unk_56 = 0;
    u8 unk_57 = 0;
    f32 scale = 1.0f;
};

// Optional parts of a sprite draw. Defaults are what the intro passes.
struct SpriteArgs {
    f32 unk_1C = 0.0f;
    s16 unk_44 = 0;
    s16 unk_46 = 0;
    f32 sx = 1.0f;  // scale
    f32 sy = 1.0f;
    f32 unk_28[7] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};  // maybe RGBA tint + 3 more
    u16 flags = 0;
    u16 unk_48 = 0;
};

// ---- Translated --------------------------------------------------------------

// Queues sprite `id` of `bank` at (x, y) for this frame. Drops it if the
// queue is full.
void sprite_draw(u32 bank, u16 id, f32 x, f32 y, const SpriteArgs& args);

// Solid rectangle; `color` is the game address of f32 RGBA[4] in 0..1.
void rect_fill(f32 x, f32 y, f32 w, f32 h, u32 color);
// Same, with the colour given directly.
void rect_fill(f32 x, f32 y, f32 w, f32 h, const f32 (&rgba)[4]);

// Text at (x, y) in 320x240 units; `str` and `color` (u8 RGBA[4]) are game addresses.
void text_draw(u32 str, f32 x, f32 y, u32 color, s16 mode, f32 scale);

// Queues `str` (game address) at (x, y) in screen pixels. Drops it if the
// queue is full.
void text_draw_ex(u32 str, f32 x, f32 y, const TextStyle& style);

// ---- Not translated yet --------------------------------------------------------

inline void func_8001E948(u32 bank, u16 id, u16 flags, s16 unk_44) {
    call(0x8001E948, bank, id, flags, unk_44);
}

} // namespace rr64
