#pragma once
// OpenRoad64 addition: saves each sprite the game draws, as one file per sprite,
// for building texture packs (tools/make_font_pack.py). Off unless the
// OPENROAD64_DUMP_SPRITES environment variable names a folder.

#include "rr64/types.hpp"

namespace rr64 {

void spriteDump(u32 bank, u16 id);

}  // namespace rr64
