#!/usr/bin/env python3
"""Makes assets/icons.ttf: the icons VitaStream draws, and nothing else.

The menus use a dozen icons of a Nerd Font (4365 characters, 864 KB), which the
Vita read whole from its memory card at every start-up (0.2 s). This keeps the
characters written in src/gui/guilib.h, and the ASCII ones, drawn as a last
resort when the text fonts are missing.

  python3 tools/art/make_icons.py <a Nerd Font>.ttf

The full font was assets/nerdfont.ttf up to VitaMoon 2.0.0-beta.2 ("mononoki Nerd
Font Complete Mono Windows Compatible", v2), and is in the history of this
repository. One icon is VitaStream's own: the console (ICON_CONSOLE), drawn below.
Needs fonttools.
"""
import pathlib
import re
import sys

from fontTools import subset
from fontTools.pens.cu2quPen import Cu2QuPen
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.ttLib import TTFont

root = pathlib.Path(__file__).resolve().parent.parent.parent


def icons():
    text = (root / "src/gui/guilib.h").read_text(encoding="utf-8")
    found = re.findall(r'#define (ICON_\w+)\s+"((?:\\x[0-9a-fA-F]{2})+)"', text)
    return {name: bytes.fromhex(code.replace("\\x", "")).decode("utf-8") for name, code in found}


def console(font, like):
    """A games console lying down: a round box, with the slot of its discs and its light
    cut out. As wide as the glyph `like` is high, in the middle of its height."""
    glyf = font["glyf"]
    model = glyf[like]
    cx, cy, u = (model.xMin + model.xMax) / 2, (model.yMin + model.yMax) / 2, (model.yMax - model.yMin) / 100

    def at(x, y):   # from the middle, in hundredths of that height
        return round(cx + x * u), round(cy + y * u)

    glyph = TTGlyphPen(None)
    pen = Cu2QuPen(glyph, max_err=1.0, reverse_direction=False)

    def box(x, y, w, h, r, hole=False):
        k = r * 0.448
        points = [((x + w - r, y + h), (x + w - k, y + h), (x + w, y + h - k), (x + w, y + h - r)),
                  ((x + w, y + r), (x + w, y + k), (x + w - k, y), (x + w - r, y)),
                  ((x + r, y), (x + k, y), (x, y + k), (x, y + r)),
                  ((x, y + h - r), (x, y + h - k), (x + k, y + h), (x + r, y + h))]
        if hole:
            points = [tuple(reversed(corner)) for corner in reversed(points)]
        pen.moveTo(at(*points[0][0]))
        for i, corner in enumerate(points):
            if i:
                pen.lineTo(at(*corner[0]))
            pen.curveTo(*(at(*c) for c in corner[1:]))
        pen.closePath()

    box(-54, -29, 108, 58, 15)
    box(-37, -6, 46, 12, 5.9, hole=True)    # the slot
    box(22, -8, 16, 16, 7.9, hole=True)     # the light
    name = "uniE000"
    glyf[name] = glyph.glyph()
    glyf[name].recalcBounds(glyf)
    font["hmtx"][name] = (font["hmtx"][like][0], glyf[name].xMin)
    if name not in font.getGlyphOrder():
        font.setGlyphOrder(font.getGlyphOrder() + [name])
    for table in font["cmap"].tables:
        if table.isUnicode():
            table.cmap[0xE000] = name


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    wanted = icons()
    font = TTFont(sys.argv[1])
    console(font, font.getBestCmap()[ord(wanted["ICON_COG"])])
    known = font.getBestCmap()
    missing = [name for name, char in wanted.items() if ord(char) not in known]
    if missing:
        sys.exit(f"not in this font: {', '.join(missing)}")
    options = subset.Options(hinting=False, layout_features=[], name_IDs=[], notdef_outline=True, glyph_names=False)
    s = subset.Subsetter(options)
    s.populate(unicodes=[ord(c) for c in wanted.values()] + list(range(0x20, 0x7F)))
    s.subset(font)
    # a derived font does not keep the name of the original (SIL Open Font License)
    font["name"].names = []
    for number, value in ((1, "VitaStream Icons"), (2, "Regular"), (4, "VitaStream Icons"), (6, "VitaStreamIcons")):
        font["name"].setName(value, number, 3, 1, 0x409)
    out = root / "assets/icons.ttf"
    font.save(out)
    print(f"{out.relative_to(root)}: {len(wanted)} icons, {out.stat().st_size} bytes")


main()
