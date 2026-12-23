# Text and fonts

How Road Rash 64 draws text, from the translated code in
[src/game/gfx/draw.cpp](../src/game/gfx/draw.cpp) and [src/game/gfx/text.cpp](../src/game/gfx/text.cpp).

## The path of a string

```
RR_textDraw(str, x, y, color, font, scale)        320x240 units, u8 RGBA colour
  -> RR_textDrawEx(str, x, y, TextStyle)          queues it (64 per frame), copies the string
...later in the frame, from the state's render code...
RR_textQueueDraw()
  for each queued string:
    RR_textSetColor / RR_textSetBoxColor
    RR_textDrawString(text, font, x, y, scale, box, shadow)
      prepare the string in place (capitals, glyph numbers, tab)
      RR_fontSelect(...)                           load the font image if needed
      [box]    one filled rectangle in the box colour
      [shadow] every glyph again, +1 px right and down, black
      letters: RR_fontDrawGlyph(...) per character  one texture rectangle each
  RR_textQueueReset()                             empty queue, update the highlight pulse
```

## Fonts

| `Font` | Cell | Glyph table | Image |
| --- | --- | --- | --- |
| `FONT_SMALL` (0) | 12 x 12 | `0x8009D304` | `g_font_image_small` |
| `FONT_MEDIUM` (1) | 16 x 16 | `0x8009D1C0` | `g_font_image_medium` |
| `FONT_SMALL_2` (2) | 12 x 12 | `0x8009D304` | `g_font_image_small` (no per-character sheet switch) |
| `FONT_LARGE` (3) | 16 x 20 | `0x8009D5F8` | `g_font_image_large[0..2]`, chosen per character |

- Each image is **4-bit greyscale (I4)**, loaded whole into texture memory. A
  header sits at image + 0x40 (width at +0x2C, height at +0x30), and the
  pixels start at image + 0x80. Colour comes from tinting: the letters are
  the image times the text colour.
- **Upper case only.** Lower-case letters are turned into capitals before
  drawing.
- **Glyph number** = character - 0x1F, so space is 1. Each entry is a 12-byte
  `FontGlyph`: present flag, column and row in the image (in cells), vertical
  offset, advance width, and the sheet (`FONT_LARGE`).
- Text is drawn **1.4x on screens taller than 300 px** and 1.2x on screens
  shorter than 200 px.

## Options per string

| Queue field | Meaning |
| --- | --- |
| colour (`+0x48`) | RGBA of the letters |
| colour 2 (`+0x4C`) | RGBA of the box behind the text |
| `+0x56` | non-zero: draw the box (2 px wider each side, 3 px taller) |
| `+0x57` | non-zero: drop shadow (`RR_textDraw` always turns it on) |
| mode (`+0x54`) | the `Font` |

A **tab** moves to column *n* x 10 px, where *n* is the number of digits and
'-' before it. It's used to line up numbers.

## Swapping in a sharper font

`RR_fontDrawGlyph` draws a single character from its cell in the image, and
`RR_textDrawString` is the only code that calls it. Replacing those two
changes every piece of text in the game. A replacement has to keep:

- **Advance widths** from the glyph tables, so the layout and the box widths
  stay the same.
- **The three `FONT_LARGE` sheets.** Some characters live on the other sheets.
- **Box, shadow and tab behaviour**, and the 1.4x/1.2x screen-size scaling.
- **The order of drawing.** Text is drawn into the frame with everything
  else, so the screen fade still covers it.

Glyph images that are not letters (special symbols on the other sheets) have
not been catalogued yet.
