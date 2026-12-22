// Functions replaced by OpenRoad64 C++ in the hybrid build.
//
// Each OPENROAD64_SWAP(address) runs our C++ instead of the recompiled
// original. To test the original again, comment the whole entry out and run
// `python tools/rr.py test`. Arguments and return values follow the original
// registers: arg_s32(ctx, 0) is a0, ret_u32 sets v0.
//
// A swapped function loses RoadRash64Recompiled's hooks inside it (its own
// features, not the original game's); `rr.py test` lists them.

#include "bridge.hpp"
#include "rr64/game/state_machine.hpp"
#include "rr64/game/intro.hpp"
#include "rr64/game/draw.hpp"
#include "rr64/game/strings.hpp"
#include "rr64/game/text.hpp"

using namespace rr64::hybrid;

OPENROAD64_SWAP(8004E830) {  // game_frame
    Entry e(rdram, ctx);
    rr64::game_frame();
}

OPENROAD64_SWAP(80048564) {  // game_state_tick
    Entry e(rdram, ctx);
    rr64::game_state_tick();
}

OPENROAD64_SWAP(80048484) {  // game_state_change
    Entry e(rdram, ctx);
    rr64::game_state_change(arg_s32(ctx, 0), arg_s32(ctx, 1));
}

OPENROAD64_SWAP(80048544) {  // state_request
    Entry e(rdram, ctx);
    rr64::state_request(arg_s32(ctx, 0));
}

OPENROAD64_SWAP(80048400) {  // state_transition_post
    Entry e(rdram, ctx);
    rr64::state_transition_post();
}

OPENROAD64_SWAP(80012110) {  // profile_lap
    Entry e(rdram, ctx);
    ret_u32(ctx, rr64::profile_lap());
}

OPENROAD64_SWAP(80021B0C) {  // intro_render
    Entry e(rdram, ctx);
    rr64::intro_render();
}

OPENROAD64_SWAP(800488C4) {  // state_advance
    Entry e(rdram, ctx);
    rr64::state_advance();
}

OPENROAD64_SWAP(8001EB90) {  // sprite_draw
    Entry e(rdram, ctx);
    rr64::SpriteArgs a;
    a.unk_1C = arg_f32(ctx, 4);
    a.unk_44 = arg_s16(ctx, 5);
    a.unk_46 = arg_s16(ctx, 6);
    a.sx = arg_f32(ctx, 7);
    a.sy = arg_f32(ctx, 8);
    for (int i = 0; i < 7; ++i) {
        a.unk_28[i] = arg_f32(ctx, 9 + i);
    }
    a.flags = arg_u16(ctx, 16);
    a.unk_48 = arg_u16(ctx, 17);
    rr64::sprite_draw(arg_u32(ctx, 0), arg_u16(ctx, 1), arg_f32(ctx, 2), arg_f32(ctx, 3), a);
}

OPENROAD64_SWAP(8002FBA0) {  // rect_fill
    Entry e(rdram, ctx);
    rr64::rect_fill(arg_f12(ctx), arg_f14(ctx), arg_f32(ctx, 2), arg_f32(ctx, 3), arg_u32(ctx, 4));
}

OPENROAD64_SWAP(800796F8) {  // text_draw
    Entry e(rdram, ctx);
    rr64::text_draw(arg_u32(ctx, 0), arg_f32(ctx, 1), arg_f32(ctx, 2), arg_u32(ctx, 3),
                    arg_s16(ctx, 4), arg_f32(ctx, 5));
}

OPENROAD64_SWAP(8000A3F4) {  // render_thread (never returns)
    Entry e(rdram, ctx);
    rr64::render_thread();
}

OPENROAD64_SWAP(800795AC) {  // text_draw_ex
    Entry e(rdram, ctx);
    rr64::TextStyle style;
    style.color[0] = static_cast<u8>(arg_u32(ctx, 3));
    for (int i = 0; i < 3; ++i) {
        style.color[1 + i] = static_cast<u8>(arg_u32(ctx, 4 + i));
    }
    for (int i = 0; i < 4; ++i) {
        style.color2[i] = static_cast<u8>(arg_u32(ctx, 7 + i));
    }
    style.mode = arg_s16(ctx, 11);
    style.unk_56 = static_cast<u8>(arg_u32(ctx, 12));
    style.unk_57 = static_cast<u8>(arg_u32(ctx, 13));
    style.scale = arg_f32(ctx, 14);
    rr64::text_draw_ex(arg_u32(ctx, 0), arg_f32(ctx, 1), arg_f32(ctx, 2), style);
}

OPENROAD64_SWAP(8001A46C) {  // str_copy_n
    Entry e(rdram, ctx);
    ret_u32(ctx, rr64::str_copy_n(arg_u32(ctx, 0), arg_u32(ctx, 1), arg_s32(ctx, 2)));
}

OPENROAD64_SWAP(80079780) {  // text_queue_draw
    Entry e(rdram, ctx);
    rr64::text_queue_draw();
}

OPENROAD64_SWAP(80079400) {  // text_queue_reset
    Entry e(rdram, ctx);
    rr64::text_queue_reset();
}
