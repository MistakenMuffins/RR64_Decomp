// getenv/fopen are fine here (debug-only); keep MSVC from warning about them.
#define _CRT_SECURE_NO_WARNINGS

#include "rr64/game/sprite_dump.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "rr64/mem.hpp"

namespace rr64 {

namespace {

// Sprite bank layout (read from the sprite drawer, orig 0x8001E898 / 0x8001CFB8):
//   bank +0x00  offset to the sprite table (0x18 bytes per sprite)
//   bank +0x08  offset to the palette offset table (u32 per palette)
//   bank +0x0C  base address of image data
//   bank +0x14  nonzero: images are streamed into a cache (table at bank +0x18, 0xC per entry)
// Sprite entry:
//   +0x00 image data offset, +0x04 offset (from bank) to chunk offset table
//   +0x08 height, +0x0A width, +0x0C width in texels, +0x0E bits per texel (4 or 8)
//   +0x10 flags (1 = greyscale I, 2 = stored as 64-wide chunks), +0x12 palette, +0x14 cache slot
constexpr u32 SPRITE_ENTRY_SIZE = 0x18;
constexpr u32 CHUNK_WIDTH = 64;
constexpr u32 PALETTE_BYTES = 512;

const char* dumpFolder() {
    static const char* dir = [] {
        const char* d = std::getenv("OPENROAD64_DUMP_SPRITES");
        if (d != nullptr && d[0] != '\0') {
            std::filesystem::create_directories(d);
            return d;
        }
        return static_cast<const char*>(nullptr);
    }();
    return dir;
}

void writeU32(std::FILE* f, u32 v) {
    const u8 b[4] = {static_cast<u8>(v >> 24), static_cast<u8>(v >> 16), static_cast<u8>(v >> 8), static_cast<u8>(v)};
    std::fwrite(b, 1, 4, f);
}

void writeGuest(std::FILE* f, u32 addr, u32 n) {
    std::vector<u8> buf(n);
    for (u32 i = 0; i < n; ++i) {
        buf[i] = mem::at<u8>(addr + i);
    }
    std::fwrite(buf.data(), 1, n, f);
}

}  // namespace

void spriteDump(u32 bank, u16 id) {
    const char* dir = dumpFolder();
    if (dir == nullptr) {
        return;
    }
    static std::set<std::pair<u32, u16>> done;
    if (done.count({bank, id}) != 0) {
        return;
    }

    const u32 entry = bank + mem::at<u32>(bank + 0x00) + id * SPRITE_ENTRY_SIZE;
    u32 data = 0;
    u32 palette = 0;
    if (mem::at<u32>(bank + 0x14) != 0) {
        const u32 slot = mem::at<u32>(bank + 0x18) + mem::at<u16>(entry + 0x14) * 0xC;
        if ((mem::at<u16>(slot + 0x8) & 1) == 0) {
            return;  // not streamed in yet; try again next time it's drawn
        }
        data = mem::at<u32>(slot + 0x0);
        palette = mem::at<u32>(slot + 0x4);
    } else {
        const u32 base = mem::at<u32>(bank + 0x0C);
        data = base + mem::at<u32>(entry + 0x00);
        palette = base + mem::at<u32>(bank + mem::at<u32>(bank + 0x08) + mem::at<u16>(entry + 0x12) * 4);
    }
    done.insert({bank, id});

    const u32 height = mem::at<u16>(entry + 0x08);
    const u32 width = mem::at<u16>(entry + 0x0C);
    const u32 bits = mem::at<u16>(entry + 0x0E) == 4 ? 4 : 8;
    const u32 flags = mem::at<u16>(entry + 0x10);

    char name[64];
    std::snprintf(name, sizeof(name), "/sprite_%08X_%03u.bin", bank, id);
    std::FILE* f = std::fopen((std::string(dir) + name).c_str(), "wb");
    if (f == nullptr) {
        return;
    }
    // Header: "SPR1", bank, id, raw entry (0x18), data address, palette address, chunk count.
    std::fwrite("SPR1", 1, 4, f);
    writeU32(f, bank);
    writeU32(f, id);
    writeGuest(f, entry, SPRITE_ENTRY_SIZE);
    writeU32(f, data);
    writeU32(f, palette);

    std::vector<u32> chunks;
    u32 chunk_bytes = 0;
    if (flags & 2) {
        const u32 strip = bits == 4 ? 64 : 32;
        const u32 count = ((height + strip - 1) / strip) * ((width + CHUNK_WIDTH - 1) / CHUNK_WIDTH);
        const u32 table = bank + mem::at<u32>(entry + 0x04);
        for (u32 i = 0; i < count; ++i) {
            chunks.push_back(data + mem::at<u32>(table + i * 4));
        }
        chunk_bytes = CHUNK_WIDTH * strip * bits / 8;
    } else {
        chunks.push_back(data);
        chunk_bytes = width * height * bits / 8;
    }
    writeU32(f, static_cast<u32>(chunks.size()));
    writeU32(f, chunk_bytes);
    writeGuest(f, palette, PALETTE_BYTES);
    for (u32 c : chunks) {
        writeGuest(f, c, chunk_bytes);
    }
    std::fclose(f);
}

}  // namespace rr64
