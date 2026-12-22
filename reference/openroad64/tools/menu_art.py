"""Menu words painted into the game's art, redrawn with the real font.

Used by make_font_pack.py. Each entry below says which image a word lives in
and where; the words themselves come from a labels file (tools/labels/en.json),
so a translation only needs a new labels file.

Images come from an RT64 texture dump (OPENROAD64_DUMP_TEXTURES). Menu
textures are 8-bit palette images (CI8), stored upside down; this module
decodes them, puts the old word back into the background (by filling it in from
the pixels around it), draws the new word, and cuts the result back into the
same textures, named by the hash RT64 knows them by.
"""
import glob
import hashlib
import json
import struct
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter

# --- What to redraw -------------------------------------------------------

# The main menu's words are now drawn by the game as text on panels
# (src/game/ui/main_menu.cpp), so the pack only erases the painted ones.
DRAW_WORDS = False

# Full-screen menu backgrounds: 320x240, streamed into one buffer as 64x32
# strips (then a last row of 64x16). Identified by their palette.
SCREEN_BUFFER = 0x26D2C0
SCREENS = {
    "main_menu": {
        "palette": "8a3edd",
        "color": (0, 0, 0),  # black words on the orange swirl
        "words": [
            # label id, (x0, y0, x1, y1) of the original word in screen pixels, widest allowed
            # (kept within the highlight box that is drawn over the selected word)
            ("main_menu.thrash", (126, 91, 187, 110), 65),
            ("main_menu.multiplayer", (124, 115, 232, 135), 112),
            ("main_menu.big_game", (126, 139, 198, 158), 76),
            ("main_menu.options", (126, 163, 189, 182), 67),
        ],
    },
}

# The words as the original art spells them. New text gets the original word's
# width, scaled by how much longer or shorter it is, so a word and its
# highlight always match.
ORIGINAL_TEXT = {
    "main_menu.thrash": "THRASH",
    "main_menu.multiplayer": "MULTIPLAYER",
    "main_menu.big_game": "BIG GAME",
    "main_menu.options": "OPTIONS",
}

# Small stand-alone word images (the highlighted menu item): yellow on a dark box.
# A word can be split across several textures side by side.
WORD_IMAGES = [
    ("main_menu.big_game", ["4112a6ab83d1a264"]),
    ("main_menu.thrash", ["9ccef6b85ad70300"]),
    ("main_menu.multiplayer", ["0aee6e3495cd7d0c", "f9c8a7603b5b8e48"]),
    ("main_menu.options", ["08befcb18555e701"]),
]


# --- Reading textures from the dump ---------------------------------------

class Dump:
    def __init__(self, folders):
        self.folders = [Path(f) for f in folders if Path(f).exists()]

    def file(self, h, ext):
        for d in self.folders:
            p = d / f"{h}.v5.{ext}"
            if p.exists():
                return p
        return None

    def all_tiles(self):
        seen = set()
        for d in self.folders:
            for f in glob.glob(str(d / "*.v5.tile.json")):
                h = Path(f).name[:16]
                if h not in seen:
                    seen.add(h)
                    yield h


def rgba16(v):
    return ((v >> 11 & 31) * 255 // 31, (v >> 6 & 31) * 255 // 31, (v >> 1 & 31) * 255 // 31, 255 if v & 1 else 0)


def palette_id(tmem):
    return hashlib.md5(tmem[0x800:0x1000]).hexdigest()[:6]


def decode_ci8(dump, h):
    """A dumped CI8 texture, the right way up."""
    info = json.loads(dump.file(h, "tile.json").read_text())
    t = info["tile"]
    w, hh = info["width"], info["height"]
    m = dump.file(h, "tmem").read_bytes()
    pal = [rgba16(struct.unpack(">H", m[0x800 + i * 8:0x802 + i * 8])[0]) for i in range(256)]
    stride, base = t["line"] * 8, t["tmem"] * 8
    img = Image.new("RGBA", (w, hh))
    px = img.load()
    for y in range(hh):
        a = (base + y * stride) & 0x7FF
        row = bytearray(m[a:a + stride])
        if y & 1:  # odd rows are word-swapped in TMEM
            for i in range(0, len(row), 8):
                row[i:i + 8] = row[i + 4:i + 8] + row[i:i + 4]
        for x in range(min(w, len(row))):
            px[x, y] = pal[row[x]]
    return img.transpose(Image.FLIP_TOP_BOTTOM)


def screen_tiles(dump, palette):
    """{(x, y): hash} for the 64-wide strips of a full-screen background."""
    tiles = {}
    for h in dump.all_tiles():
        info = json.loads(dump.file(h, "tile.json").read_text())
        rice = dump.file(h, "rice.json")
        if info["tile"]["fmt"] != 2 or rice is None:
            continue
        off = json.loads(rice.read_text())["texture"]["address"] - SCREEN_BUFFER
        if off < 0 or off >= 0x11800 + 5 * 0x400:
            continue
        if palette_id(dump.file(h, "tmem").read_bytes()) != palette:
            continue
        if off < 0x11800:
            i = off // 0x800
            tiles[((i % 5) * 64, (i // 5) * 32)] = h
        else:
            tiles[(((off - 0x11800) // 0x400) * 64, 224)] = h
    return tiles


# --- Erasing and drawing ---------------------------------------------------

def fill_in(img, mask_img):
    """Fill the masked pixels from their neighbours, outside in, then soften the patch."""
    px = img.load()
    m = mask_img.load()
    w, h = img.size
    todo = {(x, y) for y in range(h) for x in range(w) if m[x, y]}
    while todo:
        done = {}
        for (x, y) in todo:
            acc, n = [0, 0, 0, 0], 0
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (-1, -1), (1, -1), (-1, 1)):
                q = (x + dx, y + dy)
                if 0 <= q[0] < w and 0 <= q[1] < h and q not in todo:
                    c = px[q]
                    acc = [acc[i] + c[i] for i in range(4)]
                    n += 1
            if n:
                done[(x, y)] = tuple(v // n for v in acc)
        if not done:
            break
        for p, v in done.items():
            px[p] = v
        todo -= done.keys()
    soft = img.filter(ImageFilter.GaussianBlur(1.2))
    img.paste(soft, (0, 0), mask_img.filter(ImageFilter.MaxFilter(3)))


def word_mask(img, box, dark=True, pad=2, limit=110):
    """Mask of the old letters inside box: dark pixels (or bright ones), grown by a pixel."""
    mask = Image.new("L", img.size, 0)
    px, mp = img.load(), mask.load()
    x0, y0, x1, y1 = box
    for y in range(max(0, y0 - pad), min(img.height, y1 + pad)):
        for x in range(max(0, x0 - pad), min(img.width, x1 + pad)):
            v = max(px[x, y][:3])
            if (v < limit) if dark else (v > limit):
                mp[x, y] = 255
    return mask.filter(ImageFilter.MaxFilter(5))


def render_text(font, text):
    """Text drawn big in white on black, cropped to its ink."""
    canvas = Image.new("L", (64 + 200 * len(text) + 200, 400))
    ImageDraw.Draw(canvas).text((40, 40), text, fill=255, font=font)
    bb = canvas.getbbox()
    return canvas.crop(bb) if bb else None


def draw_word(hi, font, text, original, box, color, scale, max_w):
    """Draw text into hi (scaled image) over the original word's box.

    The original word's width is kept, scaled by how wide text is compared with
    the original text in this font, and capped at max_w.
    """
    glyphs = render_text(font, text)
    ref = render_text(font, original or text)
    if glyphs is None or ref is None:
        return
    th = (box[3] - box[1]) * scale
    tw = round((box[2] - box[0]) * scale * glyphs.width / ref.width)
    tw = min(tw, max_w * scale)
    glyphs = glyphs.resize((tw, th), Image.LANCZOS)
    layer = Image.new("RGBA", glyphs.size, color + (255,))
    layer.putalpha(glyphs)
    hi.alpha_composite(layer, (box[0] * scale, box[1] * scale))


# --- Building the replacement textures --------------------------------------

def build(dump, labels, font, scale, out_dir):
    """Write replacement PNGs to out_dir/menu; return [(hash, relative path)]."""
    out = Path(out_dir) / "menu"
    out.mkdir(parents=True, exist_ok=True)
    made = []

    for name, sc in SCREENS.items():
        tiles = screen_tiles(dump, sc["palette"])
        if not tiles:
            print(f"  skip {name}: not in the dump")
            continue
        img = Image.new("RGBA", (320, 240), (0, 0, 0, 255))
        for (x, y), h in tiles.items():
            img.paste(decode_ci8(dump, h), (x, y))
        for _, box, _ in sc["words"]:
            fill_in(img, word_mask(img, box))
        hi = img.resize((320 * scale, 240 * scale), Image.LANCZOS)
        for label, box, max_w in (sc["words"] if DRAW_WORDS else []):
            draw_word(hi, font, labels.get(label, ""), ORIGINAL_TEXT.get(label), box, sc["color"], scale, max_w)
        hi.save(out / f"{name}.preview.png")
        # Only the strips the words touch need replacing.
        for (x, y), h in tiles.items():
            th = 32 if y < 224 else 16
            if not any(x < bx1 + max_w and x + 64 > bx0 and y < by1 + 3 and y + th > by0 - 3
                       for _, (bx0, by0, bx1, by1), max_w in sc["words"]):
                continue
            part = hi.crop((x * scale, y * scale, (x + 64) * scale, (y + th) * scale))
            part.transpose(Image.FLIP_TOP_BOTTOM).save(out / f"{name}_{x}_{y}.png")
            made.append((h, f"menu/{name}_{x}_{y}"))
        print(f"  {name}: {len(sc['words'])} words redrawn")

    for label, parts in WORD_IMAGES:
        if any(dump.file(h, "tmem") is None for h in parts):
            print(f"  skip {label} highlight: not in the dump")
            continue
        pieces = [decode_ci8(dump, h) for h in parts]
        w = sum(p.width for p in pieces)
        img = Image.new("RGBA", (w, max(p.height for p in pieces)))
        x = 0
        for p in pieces:
            img.paste(p, (x, 0))
            x += p.width
        # Old word: the bright pixels. Its box colour: the dark pixels around them.
        lit = [(x, y) for y in range(img.height) for x in range(img.width) if max(img.getpixel((x, y))[:3]) > 150]
        x0, y0 = min(p[0] for p in lit), min(p[1] for p in lit)
        x1, y1 = max(p[0] for p in lit) + 1, max(p[1] for p in lit) + 1
        ink = sorted(img.getpixel(p)[:3] for p in lit)
        text_color = ink[len(ink) // 2]
        dark = sorted(img.getpixel((x, y))[:3] for y in range(y0, y1) for x in range(x0, x1)
                      if max(img.getpixel((x, y))[:3]) < 60)
        box_color = dark[len(dark) // 2] if dark else (20, 15, 10)
        hi = img.resize((w * scale, img.height * scale), Image.LANCZOS)
        if not DRAW_WORDS:
            # The game draws the selected word as text now: hide the painted highlight entirely.
            hi = Image.new("RGBA", hi.size, (0, 0, 0, 0))
        if DRAW_WORDS:
            ImageDraw.Draw(hi).rectangle(((x0 - 1) * scale, (y0 - 1) * scale, (x1 + 1) * scale - 1, (y1 + 1) * scale - 1),
                                         fill=box_color + (255,))
        if DRAW_WORDS:
            draw_word(hi, font, labels.get(label, ""), ORIGINAL_TEXT.get(label), (x0, y0, x1, y1), text_color, scale,
                      w - x0 - 3)
        safe = label.replace(".", "_")
        hi.save(out / f"{safe}.highlight.preview.png")
        x = 0
        for h, p in zip(parts, pieces):
            part = hi.crop((x * scale, 0, (x + p.width) * scale, p.height * scale))
            part.transpose(Image.FLIP_TOP_BOTTOM).save(out / f"{safe}_hl_{x}.png")
            made.append((h, f"menu/{safe}_hl_{x}"))
            x += p.width
        print(f"  {label} highlight redrawn")
    return made
