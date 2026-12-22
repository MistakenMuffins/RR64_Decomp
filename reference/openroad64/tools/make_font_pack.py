"""Build a sharp-font texture pack (.rtz) for the RT64 renderer.

How it works:
  1. Run the game once with OPENROAD64_DUMP_TEXTURES=build/texdump so RT64 saves
     every texture it uses (the font sheets among them, named by their hash).
  2. This script reads the font sheets from that dump and the glyph tables from
     your ROM, then redraws every letter with a real (TrueType) font at 4x size,
     fitted into the same box the original letter used. Spacing and placement
     stay exactly as the game expects; only the edges get sharp.
  3. Symbols and button icons that a font can't stand in for are kept as drawn,
     smoothly upscaled.

Usage:
  python tools/make_font_pack.py [--font PATH] [--labels FILE] [--scale 4] [--install]

Menu words painted into the art are redrawn too (see tools/menu_art.py), with
the text from the labels file, so a translation is a new labels file.

Output: build/fontpack/OpenRoad64-SharpFont.rtz (and preview PNGs next to it).
--install copies the pack to the game's mods folder.
"""
import argparse
import json
import os
import shutil
import struct
import sys
import zipfile
from pathlib import Path

from PIL import Image, ImageFont, ImageDraw

import menu_art

ROOT = Path(__file__).resolve().parent.parent
ROM = ROOT / "rom" / "roadrash64.us.z64"
DUMPS = [ROOT / "build" / "texdump", ROOT / "build" / "texdump_menu"]
LABELS = ROOT / "tools" / "labels" / "en.json"
OUT = ROOT / "build" / "fontpack"
PACK_NAME = "OpenRoad64-SharpFont"

SHEET_W, SHEET_H = 128, 64  # every font sheet is a 128x64 I4 image

# Glyph tables (see include/rr64/game/text.hpp). count = entries before the next table starts.
FONTS = {
    "small": {"table": 0x8009D304, "count": 0x3F, "cell": (12, 12)},
    "medium": {"table": 0x8009D1C0, "count": 0x1B, "cell": (16, 16)},
    "large": {"table": 0x8009D5F8, "count": 0x60, "cell": (16, 20)},
}

# RT64 hash of each sheet as loaded by font_select (from the texture dump).
SHEETS = {
    "8d5fa8052947004d": ("small", 0),
    "449a439eabae8c44": ("large", 0),
    "1f53052874f49f33": ("large", 1),
    "b890fe69bbadebcd": ("large", 2),
    # medium (HUD digits) not dumped yet; add its hash here once seen.
}

# Characters a normal font draws the same way the game means them.
REAL_FONT_CHARS = set("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.,-!?:;'\"$%&()+/=#*@")

INK = 0x44  # original pixel counts as ink above this intensity


def rom_bytes(vram, n, rom):
    off = vram - 0x80000400 + 0x1000
    return rom[off:off + n]


def read_glyphs(font, rom):
    info = FONTS[font]
    glyphs = []
    for c in range(info["count"]):
        e = rom_bytes(info["table"] + c * 12, 12, rom)
        present, col, row = struct.unpack(">Hhh", e[:6])
        sheet = struct.unpack(">b", e[11:12])[0]
        if present:
            glyphs.append({"char": chr(c + 0x1F), "col": col, "row": row, "sheet": sheet})
    return glyphs


def decode_sheet(tmem_path):
    """TMEM dump of an I4 128x64 sheet -> greyscale image (odd rows are word-swapped in TMEM)."""
    t = tmem_path.read_bytes()
    img = Image.new("L", (SHEET_W, SHEET_H))
    px = img.load()
    for y in range(SHEET_H):
        row = bytearray(t[y * SHEET_W // 2:(y + 1) * SHEET_W // 2])
        if y & 1:
            for i in range(0, len(row), 8):
                row[i:i + 8] = row[i + 4:i + 8] + row[i:i + 4]
        for i, b in enumerate(row):
            px[i * 2, y] = (b >> 4) * 17
            px[i * 2 + 1, y] = (b & 15) * 17
    return img


def ink_box(img, box):
    x0, y0, x1, y1 = box
    px = img.load()
    xs, ys = [], []
    for y in range(y0, y1):
        for x in range(x0, x1):
            if px[x, y] > INK:
                xs.append(x)
                ys.append(y)
    if not xs:
        return None
    return min(xs), min(ys), max(xs) + 1, max(ys) + 1


def load_font(path):
    font = ImageFont.truetype(str(path), 256)
    if "bahnschrift" in Path(path).name.lower():
        try:
            font.set_variation_by_name("Bold SemiCondensed")
        except Exception:
            pass
    return font


def render_char(font, ch, w, h):
    """Draw ch big, crop to its ink, stretch to w x h."""
    canvas = Image.new("L", (400, 400))
    ImageDraw.Draw(canvas).text((60, 40), ch, fill=255, font=font)
    bbox = canvas.getbbox()
    if bbox is None:
        return None
    return canvas.crop(bbox).resize((w, h), Image.LANCZOS)


def build_sheet(original, font_name, sheet_index, glyphs, font, scale):
    cw, ch = FONTS[font_name]["cell"]
    # Smooth upscale of the whole original is the base: icons and symbols keep their look.
    hi = original.resize((SHEET_W * scale, SHEET_H * scale), Image.LANCZOS)

    cells = {}
    for g in glyphs:
        if g["sheet"] == sheet_index:
            cells.setdefault((g["col"], g["row"]), set()).add(g["char"])

    redrawn = 0
    for (col, row), chars in cells.items():
        if len(chars) != 1:
            continue  # cell shared by several codes: keep the original drawing
        c = next(iter(chars))
        if c not in REAL_FONT_CHARS:
            continue
        cell = (col * cw, row * ch, min(col * cw + cw, SHEET_W), min(row * ch + ch, SHEET_H))
        box = ink_box(original, cell)
        if box is None:
            continue
        x0, y0, x1, y1 = box
        glyph = render_char(font, c, (x1 - x0) * scale, (y1 - y0) * scale)
        if glyph is None:
            continue
        # Clear the whole cell, then place the new letter in the original letter's box.
        hi.paste(0, (cell[0] * scale, cell[1] * scale, cell[2] * scale, cell[3] * scale))
        hi.paste(glyph, (x0 * scale, y0 * scale))
        redrawn += 1
    return hi, redrawn


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    default_font = Path(os.environ.get("WINDIR", "C:/Windows")) / "Fonts" / "bahnschrift.ttf"
    ap.add_argument("--font", default=str(default_font), help="TrueType/OpenType font to draw letters with")
    ap.add_argument("--labels", default=str(LABELS), help="menu words to draw (see tools/labels/en.json)")
    ap.add_argument("--scale", type=int, default=4)
    ap.add_argument("--install", action="store_true", help="copy the pack into the game's mods folder")
    args = ap.parse_args()

    rom = ROM.read_bytes()
    dump = menu_art.Dump(DUMPS)
    labels = json.loads(Path(args.labels).read_text(encoding="utf-8"))["labels"]
    font = load_font(args.font)
    glyphs = {name: read_glyphs(name, rom) for name in FONTS}

    OUT.mkdir(parents=True, exist_ok=True)
    textures = []
    for h, (font_name, sheet) in SHEETS.items():
        tmem = dump.file(h, "tmem")
        if tmem is None:
            print(f"  skip {font_name} sheet {sheet}: not in the dump")
            continue
        original = decode_sheet(tmem)
        hi, redrawn = build_sheet(original, font_name, sheet, glyphs[font_name], font, args.scale)
        name = f"font_{font_name}_{sheet}"
        # I-format texture: intensity in every channel, alpha included.
        Image.merge("RGBA", (hi, hi, hi, hi)).save(OUT / f"{name}.png")
        original.resize((SHEET_W * args.scale, SHEET_H * args.scale), Image.NEAREST).save(OUT / f"{name}.original.png")
        textures.append({"hashes": {"rt64": h}, "path": f"fonts/{name}"})
        print(f"  {name}: {redrawn} letters redrawn")

    for h, path in menu_art.build(dump, labels, font, args.scale, OUT):
        textures.append({"hashes": {"rt64": h}, "path": path})

    db = {
        "configuration": {
            "autoPath": "rt64",
            "configurationVersion": 3,
            "hashVersion": 5,
            "defaultOperation": "preload",
            "defaultShift": "half",
        },
        "operationFilters": [],
        # Menu backgrounds are strips drawn edge to edge: no half-texel shift, or seams show.
        "shiftFilters": [{"wildcard": "menu/*", "shift": "none"}],
        "textures": textures,
    }
    manifest = {
        "game_id": "rr64",
        "id": "openroad64_sharp_font",
        "display_name": "OpenRoad64 Sharp Font",
        "description": "Redraws the game's fonts at 4x resolution with a real font. Same spacing and layout as the original.",
        "short_description": "Sharp, high-resolution text.",
        "version": "0.1.0",
        "authors": ["OpenRoad64"],
        "minimum_recomp_version": "0.0.0",
        "enabled_by_default": True,
    }
    pack = OUT / f"{PACK_NAME}.rtz"
    with zipfile.ZipFile(pack, "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("rt64.json", json.dumps(db, indent=2))
        z.writestr("mod.json", json.dumps(manifest, indent=2))
        for t in textures:
            src = OUT / (t["path"] + ".png")
            if not src.exists():  # font sheets are written to OUT directly
                src = OUT / (Path(t["path"]).name + ".png")
            z.write(src, t["path"] + ".png")
    print(f"Wrote {pack}")

    if args.install:
        mods = Path(os.environ["LOCALAPPDATA"]) / "RoadRash64Recompiled" / "mods"
        mods.mkdir(parents=True, exist_ok=True)
        shutil.copy2(pack, mods / pack.name)
        print(f"Installed to {mods / pack.name}")


if __name__ == "__main__":
    sys.exit(main())
