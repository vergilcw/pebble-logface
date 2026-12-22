#!/usr/bin/env python3
"""Candidate numeral fonts: sizes, pixel metrics and package.json resources.

For each candidate font this picks the pixel size at which the digit "0" is a target ink height
on each display shape, then records every digit's ink box exactly as the Pebble font compiler
(sdk-core/.../tools/font/fontgen.py) will render it: monochrome FreeType rendering at
set_pixel_sizes(0, size), glyph top = size - bitmap_top. The watch app uses these metrics to
place numerals by their visible ink and to space the digits of 10, 11 and 12 itself
(src/c/core/numeral_layout.c), so the result does not depend on each font's side bearings.

Usage:
  scripts/numeral_fonts.py              # regenerate src/c/numeral_fonts_gen.h and package.json fonts
  scripts/numeral_fonts.py derive SRC DST "FAMILY" [--one=stem|trim] [AXIS=VALUE...]
  scripts/numeral_fonts.py zero FONT...  # apply the zero rules below to derived fonts in place
  scripts/numeral_fonts.py glyphs OUT.json # digit bitmaps for the settings page's preview

`derive` makes a LogFace numeral font from an OFL source font: a static instance (for variable
fonts), the digits only, and a narrower "1", so that 10, 11 and 12 come out only slightly wider
than a single digit:
  --one=stem  a plain vertical stroke at the font's own stroke width and height;
  --one=trim  (default) the font's own 1, with any foot removed and its flag kept in its own
              shape but shortened to about half a stroke width.
It also makes the zero plain and not too wide (fix_zero): a slashed zero's counter is filled
back in, and a zero wider than the typical digit, or wider than 0.8 of its height, is narrowed
by removing a slice from its middle.
Modified fonts get a new family name, as the OFL requires.

Requires freetype-py (installed with pebble-tool) and, for `derive`, fontTools.
"""
import json
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FONT_DIR = os.path.join(ROOT, "resources", "fonts")

# Digit ink height in pixels for the "0" glyph. Pebble Time 2 (rect) has room for taller numerals
# along its long sides; Pebble Round 2 numerals sit inside the hour markers, at one of three sizes
# chosen at build time (LF_ROUND_SIZE=0, 1 or 2): standard, and two larger ones for legibility.
TARGET_HEIGHT = {"rect": 24}
ROUND_HEIGHTS = [21, 24, 27]
# Pixel numerals are drawn per height; the file shape that holds each height.
PIXEL_SHAPE = {24: "rect", 21: "round", 27: "large"}

# key, display name, file in resources/fonts. Order = LF_FONT index.
FONTS = [
    ("LFNUM_A", "LF Numerals A (from Aldrich)", "LFNumeralsA-Regular.ttf"),
    ("LFNUM_Q", "LF Numerals Q (from Orbitron Medium)", "LFNumeralsQ-Regular.ttf"),
    ("LFNUM_Q_BOLD", "LF Numerals Q Bold (from Orbitron Bold)", "LFNumeralsQ-Bold.ttf"),
    ("LFNUM_J", "LF Numerals J (from Jost Medium)", "LFNumeralsJ-Regular.ttf"),
    ("LFNUM_J_BOLD", "LF Numerals J Bold (from Jost Bold)", "LFNumeralsJ-Bold.ttf"),
    ("LFNUM_K", "LF Numerals K (from IBM Plex Sans Condensed SemiBold)", "LFNumeralsK-Regular.ttf"),
    ("LFNUM_K_BOLD", "LF Numerals K Bold (from IBM Plex Sans Condensed Bold)", "LFNumeralsK-Bold.ttf"),
]

# LogFace's own pixel numerals (scripts/pixel_numerals.py): one file per display shape, drawn for
# 32 px per em, so they are always compiled at that size. LF_FONT indices continue from FONTS.
PIXEL_EM = 32
PIXEL_FONTS = [
    ("G3", "Grid Tech"), ("G3B", "Grid Tech Bold"), ("G4", "Grid Square"), ("G4B", "Grid Square Bold"),
    ("X5", "Contrast"), ("X5B", "Contrast Bold"), ("X9", "Block"), ("X9B", "Block Bold"),
    ("X7", "Segment"), ("X7B", "Segment Bold"),
    ("L1", "Line"), ("L1B", "Line Bold"),
]
# Pebble system fonts, built into the watch firmware (nothing is bundled). Their digit ink boxes
# were measured on the emery and gabbro emulators (SDK 4.44) by drawing each digit alone in a box
# and reading its ink from a screenshot; both platforms render them identically.
# (key, display name, system font key, [(left, width, top, height) for digits 0-9]).
SYSTEM_FONTS = [
    ("SYS_BITHAM_42_MEDIUM", "Bitham Medium (Pebble system font, 42 Medium Numbers)", "FONT_KEY_BITHAM_42_MEDIUM_NUMBERS",
     [(2, 25, 12, 30), (1, 11, 13, 29), (2, 20, 12, 30), (2, 21, 13, 29), (2, 24, 13, 29),
      (2, 21, 13, 29), (2, 23, 12, 30), (3, 20, 13, 29), (2, 22, 11, 31), (2, 22, 12, 30)]),
    ("SYS_BITHAM_BOLD", "Bitham Bold (Pebble system font, 42 Bold)", "FONT_KEY_BITHAM_42_BOLD",
     [(2, 26, 12, 30), (1, 12, 13, 29), (2, 21, 12, 30), (2, 21, 13, 29), (2, 25, 13, 29),
      (2, 22, 13, 29), (2, 23, 12, 30), (3, 21, 13, 29), (2, 22, 12, 30), (2, 23, 12, 30)]),
    ("SYS_BITHAM_34_MEDIUM", "Bitham Medium small (Pebble system font, 34 Medium Numbers)",
     "FONT_KEY_BITHAM_34_MEDIUM_NUMBERS",
     [(2, 20, 10, 24), (1, 9, 10, 24), (1, 17, 10, 24), (2, 17, 10, 24), (1, 20, 10, 24),
      (3, 16, 10, 24), (2, 18, 10, 24), (2, 17, 10, 24), (2, 18, 10, 24), (2, 18, 10, 24)]),
    ("SYS_BITHAM_BLACK", "Bitham Black (Pebble system font, 30 Black)", "FONT_KEY_BITHAM_30_BLACK",
     [(1, 20, 9, 21), (1, 10, 9, 21), (1, 17, 9, 21), (1, 17, 9, 21), (0, 20, 9, 21),
      (1, 17, 9, 21), (1, 18, 9, 21), (1, 17, 9, 21), (1, 17, 9, 21), (1, 18, 9, 21)]),
]

# Pixel fonts' resource names spell the design's name rather than its key: the SDK reads a font's
# size from the last number in its resource name, and older SDKs from the first, so a digit in the
# key (G3, X7) must not appear there.
FONTS += [("LFNUM_" + n.upper().replace(" ", "_"), f"LF Numerals {n}",
           {sh: f"LFNumerals{k}-{sh.capitalize()}.ttf" for sh in ("rect", "round", "large")})
          for k, n in PIXEL_FONTS]


def load_flags(freetype):
    return freetype.FT_LOAD_RENDER | freetype.FT_LOAD_MONOCHROME | freetype.FT_LOAD_TARGET_MONO


def digit_metrics(path, size):
    import freetype
    face = freetype.Face(path)
    face.set_pixel_sizes(0, size)
    out = []
    for ch in "0123456789":
        face.load_char(ch, load_flags(freetype))
        g = face.glyph
        out.append({
            "left": g.bitmap_left,
            "width": g.bitmap.width,
            "advance": g.advance.x // 64,
            "top": size - g.bitmap_top,
            "height": g.bitmap.rows,
        })
    return out


def size_for(path, target):
    for size in range(10, 80):
        if digit_metrics(path, size)[0]["height"] >= target:
            return size
    raise SystemExit(f"{path}: no size reaches {target} px")


def font_rows():
    """Every font, in LF_FONT order, with its resource, metrics, file and pixel size per display:
    {"key", "name", "rect": (res, metrics, path, size), "round": [three of those]}; system fonts
    have "system" and no resource, file or size."""
    rows = []
    sizes = [("rect", TARGET_HEIGHT["rect"])] + [("round", h) for h in ROUND_HEIGHTS]
    for key, name, fn in FONTS:
        entry = {"key": key, "name": name, "rect": None, "round": []}
        for shape, height in sizes:
            if isinstance(fn, dict):      # a pixel font: its own file per height, at its design size
                file = fn[PIXEL_SHAPE[height]]
                path = os.path.join(FONT_DIR, file)
                size, res = PIXEL_EM, f"LF_{key}_{PIXEL_SHAPE[height].upper()}_{PIXEL_EM}"
            else:
                file = fn
                path = os.path.join(FONT_DIR, fn)
                size = size_for(path, height)
                res = f"LF_{key}_{size}"
            got = (res, digit_metrics(path, size), path, size)
            if shape == "rect":
                entry["rect"] = got
            else:
                entry["round"].append(got)
        rows.append(entry)
    for key, name, sys_key, ink in SYSTEM_FONTS:   # one size: the same on every display and setting
        metrics = [{"left": l, "width": w, "advance": l + w + 2, "top": t, "height": h} for l, w, t, h in ink]
        rows.append({"key": key, "name": name, "system": sys_key, "rect": (None, metrics, None, None),
                     "round": [(None, metrics, None, None)] * len(ROUND_HEIGHTS)})
    return rows


def generate():
    rows, platforms, media = font_rows(), {}, {}
    for e in rows:
        if e.get("system"):
            continue
        for shape, (res, _, path, _) in [("rect", e["rect"])] + [("round", r) for r in e["round"]]:
            media[res] = {"type": "font", "name": res, "file": f"fonts/{os.path.basename(path)}",
                          "characterRegex": "[0-9]"}
            platforms.setdefault(res, set()).add("emery" if shape == "rect" else "gabbro")

    # Each resource goes only to the watches that use it.
    unique = [dict(m, targetPlatforms=sorted(platforms[res])) for res, m in media.items()]


    def glyphs(metrics):
        return ", ".join("{%d, %d, %d, %d, %d}" % (m["left"], m["width"], m["advance"], m["top"], m["height"])
                         for m in metrics)

    lines = [
        "// Generated by scripts/numeral_fonts.py; do not edit by hand.",
        "// Digit ink metrics as the Pebble font compiler renders each candidate font:",
        "// {left, width, advance, top, height} in pixels for the digits 0-9.",
        "#pragma once",
        '#include "core/numeral_layout.h"',
        "",
        "typedef struct {",
        "  uint32_t resource;          // bundled font resource, or 0 for a system font",
        "  const char *system_key;     // FONT_KEY_* of a Pebble system font, or NULL",
        "  LfGlyphInk digits[10];",
        "} NumeralFontSize;",
        "",
        "// Each display's sizes; a resource exists only on the display that uses it. Pebble Time 2 has",
        f"// one size ({TARGET_HEIGHT['rect']} px); Pebble Round 2 has " + ", ".join(f"{h}" for h in ROUND_HEIGHTS)
        + " px, chosen with LF_ROUND_SIZE.",
        "#if defined(PBL_ROUND)",
        f"#define LF_NUMERAL_SIZES {len(ROUND_HEIGHTS)}",
        "#else",
        "#define LF_NUMERAL_SIZES 1",
        "#endif",
        "",
        "typedef struct {",
        "  const char *name;",
        "  NumeralFontSize size[LF_NUMERAL_SIZES];",
        "} NumeralFont;",
        "",
        "static const NumeralFont s_numeral_fonts[] = {",
    ]
    for e in rows:
        if e.get("system"):
            ref = lambda res: f'0, {e["system"]}'
        else:
            ref = lambda res: f"RESOURCE_ID_{res}, NULL"
        rs, rm = e["rect"][:2]
        lines += ["  {", f'    "{e["name"]}",', "    {", "#if defined(PBL_ROUND)"]
        lines += [f'      {{{ref(res)}, {{{glyphs(m)}}}}},' for res, m, _, _ in e["round"]]
        lines += ["#else", f'      {{{ref(rs)}, {{{glyphs(rm)}}}}},', "#endif", "    },", "  },"]
    lines += ["};", ""]
    with open(os.path.join(ROOT, "src", "c", "numeral_fonts_gen.h"), "w") as f:
        f.write("\n".join(lines))

    pj_path = os.path.join(ROOT, "package.json")
    with open(pj_path) as f:
        pj = json.load(f)
    others = [m for m in pj["pebble"]["resources"]["media"] if m.get("type") != "font"]
    pj["pebble"]["resources"]["media"] = others + unique
    with open(pj_path, "w") as f:
        json.dump(pj, f, indent=2)
        f.write("\n")

    for i, e in enumerate(rows):
        print(f'{i:2d} {e["name"]}: {e.get("system") or ", ".join([e["rect"][0]] + [r[0] for r in e["round"]])}')


def glyph_bits(path, size):
    """Each digit's bitmap as the Pebble font compiler renders it (monochrome, the same flags as
    digit_metrics), packed row by row, most significant bit first, as base64."""
    import base64
    import freetype
    face = freetype.Face(path)
    face.set_pixel_sizes(0, size)
    out = []
    for ch in "0123456789":
        face.load_char(ch, load_flags(freetype))
        bm = face.glyph.bitmap
        bits = []
        for row in range(bm.rows):
            line = bm.buffer[row * bm.pitch:(row + 1) * bm.pitch]
            bits += [(line[x // 8] >> (7 - x % 8)) & 1 for x in range(bm.width)]
        packed = bytes(sum(b << (7 - i) for i, b in enumerate(bits[k:k + 8])) for k in range(0, len(bits), 8))
        out.append(base64.b64encode(packed).decode())
    return out


def preview_glyphs(out_path):
    """Digit metrics and bitmaps of every font for the settings page's preview (ADR 0006). Pebble's
    built-in Bitham fonts have no font file; their bitmaps were read off the emulator once
    (scripts/capture_system_glyphs.js) and are kept in src/preview/system_glyphs.json."""
    import base64
    system_path = os.path.join(ROOT, "src", "preview", "system_glyphs.json")
    system = {}
    if os.path.exists(system_path):
        with open(system_path) as f:
            system = json.load(f)
    fonts = []
    for e in font_rows():
        def one(entry):
            _, metrics, path, size = entry
            if path:
                bits = glyph_bits(path, size)
            else:   # not captured yet: blank digits of the right size
                bits = system.get(e["key"]) or [base64.b64encode(bytes((m["width"] * m["height"] + 7) // 8)).decode()
                                                for m in metrics]
            return [dict(m, bits=b) for m, b in zip(metrics, bits)]
        fonts.append({"key": e["key"], "name": e["name"], "rect": one(e["rect"]),
                      "round": [one(r) for r in e["round"]]})
    with open(out_path, "w") as f:
        json.dump({"fonts": fonts}, f, separators=(",", ":"))


def one_stem(path):
    """Left edge and width of the 1's vertical stroke at mid-height, in font units."""
    import freetype
    face = freetype.Face(path)
    upm = face.units_per_EM
    face.set_pixel_sizes(0, upm)            # one pixel per font unit
    face.load_char("1", freetype.FT_LOAD_RENDER | freetype.FT_LOAD_NO_HINTING)
    g = face.glyph
    b = g.bitmap
    row = b.buffer[(b.rows // 2) * b.pitch:(b.rows // 2) * b.pitch + b.width]
    runs, start = [], None
    for x, v in enumerate(list(row) + [0]):
        if v >= 128 and start is None:
            start = x
        elif v < 128 and start is not None:
            runs.append((start, x))
            start = None
    x0, x1 = max(runs, key=lambda r: r[1] - r[0])
    return g.bitmap_left + x0, x1 - x0


def one_profile(path):
    """Stroke of the 1 (left edge, width) and the top of its foot, if any, in font units."""
    import freetype
    face = freetype.Face(path)
    face.set_pixel_sizes(0, face.units_per_EM)   # one pixel per font unit
    face.load_char("1", freetype.FT_LOAD_RENDER | freetype.FT_LOAD_NO_HINTING)
    g = face.glyph
    b = g.bitmap

    def row_runs(r):
        row = b.buffer[r * b.pitch:r * b.pitch + b.width]
        runs, start = [], None
        for x, v in enumerate(list(row) + [0]):
            if v >= 128 and start is None:
                start = x
            elif v < 128 and start is not None:
                runs.append((start, x))
                start = None
        return runs

    mid = row_runs(b.rows // 2)
    x0, x1 = max(mid, key=lambda r: r[1] - r[0])
    stem = x1 - x0
    # Walk up from the bottom until a row is no wider than the stroke: that is the foot's top.
    foot_top = g.bitmap_top - b.rows   # baseline-relative y of the bottom row
    for r in range(b.rows - 1, b.rows // 2, -1):
        runs = row_runs(r)
        if runs and runs[0][0] >= x0 - stem * 0.15 and runs[-1][1] <= x1 + stem * 0.15:
            foot_top = g.bitmap_top - r
            break
    return g.bitmap_left + x0, stem, foot_top


def trim_one(font, glyph_name, x0, stem, foot_top, keep_ratio=0.55):
    """Shorten the 1's flag in its own shape and fold any foot into the stroke."""
    glyf = font["glyf"]
    g = glyf[glyph_name]
    coords = g.getCoordinates(glyf)[0]
    x1 = x0 + stem
    flag = [x for x, y in coords if y > foot_top + 1 and x < x0 - 1]
    flag_len = (x0 - min(flag)) if flag else 0
    keep = keep_ratio * stem
    scale = min(1.0, keep / flag_len) if flag_len else 1.0
    out = []
    for x, y in coords:
        if y <= foot_top + 1:
            x = min(max(x, x0), x1)                       # foot: fold into the stroke
        elif x < x0:
            x = x0 - (x0 - x) * scale                     # flag: same shape, shorter
        out.append((round(x), y))
    from fontTools.ttLib.tables._g_l_y_f import GlyphCoordinates
    g.coordinates = GlyphCoordinates(out)
    if hasattr(g, "program"):
        from fontTools.ttLib.tables import ttProgram
        g.program = ttProgram.Program()
        g.program.fromBytecode(b"")
    g.recalcBounds(glyf)
    return flag_len, scale


# A zero is at most as wide as the typical digit (median ink width of 2-9) and at most ZERO_ASPECT
# times its own height, so it never reads as a square or a circle and 10 stays compact.
ZERO_ASPECT = 0.8


def fix_zero(font):
    """Plain, not too wide zero: fills in a slashed zero's counter (a rectangle spanning its pieces, as in squared fonts)
    and narrows an over-wide zero by cutting a vertical slice out of its middle, where its top and
    bottom strokes run flat, so stroke weights and corners are kept. Curves are flattened into
    short lines, which render identically at watch sizes. Returns a description of the change."""
    from fontTools.pens.basePen import BasePen
    from fontTools.pens.ttGlyphPen import TTGlyphPen
    from shapely.affinity import translate
    from shapely.geometry import MultiPolygon, Polygon, box
    from shapely.geometry.polygon import orient
    from shapely.ops import unary_union

    class Rings(BasePen):
        def __init__(self, gs):
            super().__init__(gs)
            self.rings, self.cur = [], []

        def _moveTo(self, p):
            self.cur = [p]

        def _lineTo(self, p):
            self.cur.append(p)

        def _qCurveToOne(self, p1, p2):
            p0 = self.cur[-1]
            for i in range(1, 9):
                t = i / 8
                self.cur.append(((1 - t) ** 2 * p0[0] + 2 * (1 - t) * t * p1[0] + t * t * p2[0],
                                 (1 - t) ** 2 * p0[1] + 2 * (1 - t) * t * p1[1] + t * t * p2[1]))

        def _closePath(self):
            if len(self.cur) > 2:
                self.rings.append(Polygon(self.cur).buffer(0))
            self.cur = []

    cmap, glyf, hmtx, gs = font.getBestCmap(), font["glyf"], font["hmtx"], font.getGlyphSet()
    widths = []
    for ch in "23456789":
        g = glyf[cmap[ord(ch)]]
        g.recalcBounds(glyf)
        widths.append(g.xMax - g.xMin)
    widths.sort()
    median = (widths[3] + widths[4]) / 2
    name = cmap[ord("0")]
    pen = Rings(gs)
    gs[name].draw(pen)
    rings = sorted(pen.rings, key=lambda r: -r.area)
    outer, holes = rings[0], rings[1:]
    changes = []
    if len(holes) > 1:      # a slashed zero: one counter, spanning the pieces the slash cut apart
        holes = [box(*unary_union(holes).bounds)]
        changes.append("slash removed")
    shape = outer.difference(unary_union(holes)) if holes else outer
    x0, y0, x1, y1 = shape.bounds
    target = min(x1 - x0, median, ZERO_ASPECT * (y1 - y0))
    cut = (x1 - x0) - target
    if cut > 0.01 * (x1 - x0):
        cx = (x0 + x1) / 2
        left = shape.intersection(box(x0 - 1, y0 - 1, cx - cut / 2, y1 + 1))
        right = translate(shape.intersection(box(cx + cut / 2, y0 - 1, x1 + 1, y1 + 1)), -cut, 0)
        shape = unary_union([left, right]).buffer(0)
        changes.append(f"narrowed {round(x1 - x0)} -> {round(target)} units")
    if not changes:
        return "zero unchanged"
    polys = list(shape.geoms) if isinstance(shape, MultiPolygon) else [shape]
    tt = TTGlyphPen(None)
    for poly in polys:
        poly = orient(poly, sign=-1.0)     # TrueType: outer contours clockwise
        for ring in [poly.exterior] + list(poly.interiors):
            pts = [(round(x), round(y)) for x, y in ring.coords[:-1]]
            tt.moveTo(pts[0])
            for q in pts[1:]:
                tt.lineTo(q)
            tt.closePath()
    glyf[name] = tt.glyph()
    glyf[name].recalcBounds(glyf)
    adv, _ = hmtx[name]
    hmtx[name] = (round(adv - max(cut, 0)), glyf[name].xMin)
    return "zero " + ", ".join(changes)


def derive(src, dst, family, axes, one="trim"):
    from fontTools.ttLib import TTFont
    from fontTools.varLib import instancer
    from fontTools.subset import Subsetter, Options
    from fontTools.pens.ttGlyphPen import TTGlyphPen
    import tempfile

    font = TTFont(src)
    if "fvar" in font:
        loc = {k: float(v) for k, v in (a.split("=") for a in axes)}
        font = instancer.instantiateVariableFont(font, loc)
    opts = Options()
    opts.name_IDs = ["*"]
    opts.name_languages = ["*"]
    opts.layout_features = []
    sub = Subsetter(opts)
    sub.populate(text="0123456789")
    sub.subset(font)
    with tempfile.NamedTemporaryFile(suffix=".ttf") as tmp:
        font.save(tmp.name)
        x0, stem = one_stem(tmp.name)
        _, _, foot_top = one_profile(tmp.name)

    name = font.getBestCmap()[ord("1")]
    glyf = font["glyf"]
    if glyf[name].isComposite():   # flatten into plain contours so the outline can be edited
        pen = TTGlyphPen(font.getGlyphSet())
        font.getGlyphSet()[name].draw(pen)
        glyf[name] = pen.glyph()
    old = glyf[name]
    if one == "trim":
        flag_len, scale = trim_one(font, name, x0, stem, foot_top)
        adv, _ = font["hmtx"][name]
        font["hmtx"][name] = (adv, glyf[name].xMin)
        desc = f"trimmed 1: stroke {stem}, flag {flag_len} -> {round(flag_len * scale)}, foot top {foot_top}"
    else:
        old.recalcBounds(glyf)
        y0, y1 = old.yMin, old.yMax
        pen = TTGlyphPen(None)
        pen.moveTo((x0, y0))
        pen.lineTo((x0, y1))
        pen.lineTo((x0 + stem, y1))
        pen.lineTo((x0 + stem, y0))
        pen.closePath()
        glyf[name] = pen.glyph()
        glyf[name].recalcBounds(glyf)
        adv, _ = font["hmtx"][name]
        font["hmtx"][name] = (adv, x0)
        desc = f"bare 1 stem {stem} units at x={x0}"
    desc += "; " + fix_zero(font)
    for tag in ("hdmx", "LTSH", "VDMX"):
        if tag in font:
            del font[tag]

    ps = family.replace(" ", "") + "-Regular"
    n = font["name"]
    for nid in (16, 17, 21, 22, 25):
        n.removeNames(nameID=nid)
    for nid, val in [(1, family), (2, "Regular"), (3, ps + ";LogFace"), (4, family), (6, ps)]:
        n.setName(val, nid, 3, 1, 0x409)
        n.setName(val, nid, 1, 0, 0)
    font.save(dst)
    print(f"{dst}: {desc}")


if __name__ == "__main__":
    if len(sys.argv) > 1 and sys.argv[1] == "derive":
        rest = sys.argv[5:]
        mode = next((a.split("=", 1)[1] for a in rest if a.startswith("--one=")), "trim")
        derive(sys.argv[2], sys.argv[3], sys.argv[4], [a for a in rest if not a.startswith("--")], mode)
    elif len(sys.argv) > 1 and sys.argv[1] == "zero":     # apply fix_zero to derived fonts in place
        from fontTools.ttLib import TTFont
        for path in sys.argv[2:]:
            font = TTFont(path)
            print(path, fix_zero(font))
            font.save(path)
    elif len(sys.argv) > 2 and sys.argv[1] == "glyphs":   # preview glyphs, for scripts/build_preview.sh
        preview_glyphs(sys.argv[2])
    else:
        generate()
