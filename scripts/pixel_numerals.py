#!/usr/bin/env python3
"""LogFace's own pixel numerals: digits drawn on the watch's pixel grid, built into TrueType fonts.

Each design is a small program that places strokes on the pixel grid for a given digit height (24 px
for Pebble Time 2; 21 px and 27 px for Pebble Round 2, which also uses the 24 px design), so every pixel is chosen rather than left to a
rasterizer. The "grid" designs keep to the drawing rules in docs/decisions/0004, taken from the
Pebble Iconography Style Guide (github.com/pebble-dev/iconography, STYLE-GUIDE.md):
  - every edge uses a permitted angle: horizontal, vertical, 1:1 (45 degrees), 2:1, 3:1, 1:2 or
    1:3, so each edge steps evenly across the pixel grid;
  - strokes are whole pixels, 3 px (the guide's solid-outline weight for 50 px icons), 4 px in
    the bold versions;
  - curves are built from short edges at those angles, never anti-aliased.
The "experimental" designs bend these rules on purpose. The "line" designs are drawn from straight
strokes with round ends, as a watch face draws lines, instead of from filled shapes.

Each design becomes three TrueType files, one per digit height, whose outlines are the design's
pixels as squares of 64 font units at 32 px per em. The Pebble font compiler renders them at 32 px,
which reproduces the design pixel for pixel; `build` checks this with FreeType.

Usage:
  scripts/pixel_numerals.py build            # write resources/fonts/LFNumerals<KEY>-{Rect,Round,Large}.ttf
  scripts/pixel_numerals.py sheet OUT.png    # contact sheet of every design (needs Pillow)
  scripts/pixel_numerals.py show KEY [rect|round|large]   # print a design as text

Requires fontTools (and freetype-py to check the build).
"""
import math
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FONT_DIR = os.path.join(ROOT, "resources", "fonts")

EM_PX = 32          # pixel size the fonts are designed for (resource names end in _32)
UNIT = 64           # font units per pixel
# Digit heights: Pebble Time 2 (rect), and Pebble Round 2 at its standard size (round) and its large
# size (large). Round 2's middle size, 24 px, uses the rect design.
HEIGHT = {"rect": 24, "round": 21, "large": 27}
ZERO_ASPECT = 0.8   # a zero is at most this times its height wide, so it never reads as square or round

# Corner kinds: (sx, sy) points out of the shape, from the corner pixel.
KINDS = {"tl": (-1, -1), "tr": (1, -1), "bl": (-1, 1), "br": (1, 1)}


# ---------------------------------------------------------------------------------------------
# Drawing primitives. A glyph is a set of (x, y) pixels, x to the right and y down from the top-left.

def box(x0, y0, x1, y1):
    """Pixels of the half-open rectangle [x0, x1) x [y0, y1)."""
    return {(x, y) for x in range(x0, x1) for y in range(y0, y1)}


def band(rows, left, run):
    """A stroke `run` pixels wide whose left edge is left(y), for each row y in rows."""
    return {(x, y) for y in rows for x in range(left(y), left(y) + run)}


def slope(x0, y0, rows_per_px):
    """Left edge of a stroke going down-left from (x0, y0) at 1:1, 1:2 or 1:3 (rows per pixel)."""
    return lambda y: max(0, x0 - (y - y0) // rows_per_px)


def rot180(px, w, h):
    return {(w - 1 - x, h - 1 - y) for x, y in px}


def mirror(px, w):
    return {(w - 1 - x, y) for x, y in px}


def bounds(px):
    xs = [x for x, _ in px]
    ys = [y for _, y in px]
    return min(xs), min(ys), max(xs) + 1, max(ys) + 1


def drop_crumbs(px, smallest=6):
    """Remove pieces of fewer than `smallest` pixels left over by cuts."""
    left, out = set(px), set()
    while left:
        comp, stack = set(), [left.pop()]
        while stack:
            q = stack.pop()
            comp.add(q)
            for n in ((q[0] + 1, q[1]), (q[0] - 1, q[1]), (q[0], q[1] + 1), (q[0], q[1] - 1)):
                if n in left:
                    left.discard(n)
                    stack.append(n)
        if len(comp) >= smallest:
            out |= comp
    return out


def normalize(px):
    """Shift a glyph so its ink starts at x = 0; returns (pixels, width)."""
    x0, _, x1, _ = bounds(px)
    return {(x - x0, y) for x, y in px}, x1 - x0


def corners(px, w, h):
    """Convex and concave corners with the straight run of each edge that meets there.

    Convex: an ink pixel with no ink beyond it on two sides. Concave: an empty pixel inside the
    glyph box with ink on two sides and diagonally, i.e. the corner of a counter.
    """
    on = px.__contains__
    convex, concave = [], []
    for kind, (sx, sy) in KINDS.items():
        for (x, y) in px:
            if on((x + sx, y)) or on((x, y + sy)):
                continue
            hr = 0
            while on((x - sx * hr, y)) and not on((x - sx * hr, y + sy)):
                hr += 1
            vr = 0
            while on((x, y - sy * vr)) and not on((x + sx, y - sy * vr)):
                vr += 1
            convex.append((kind, x, y, hr, vr))
        for x in range(w):
            for y in range(h):
                if on((x, y)) or not (on((x + sx, y)) and on((x, y + sy)) and on((x + sx, y + sy))):
                    continue
                hr = 0
                while 0 <= x - sx * hr < w and not on((x - sx * hr, y)) and on((x - sx * hr, y + sy)):
                    hr += 1
                vr = 0
                while 0 <= y - sy * vr < h and not on((x, y - sy * vr)) and on((x + sx, y - sy * vr)):
                    vr += 1
                concave.append((kind, x, y, hr, vr))
    return convex, concave


def tri(x, y, kind, n):
    """A corner piece at (x, y), growing away from the corner's outside.

    n is a size (a 45-degree triangle of n pixels along each edge) or a profile: the number of
    pixels in each row from the corner, e.g. [5, 3, 2, 1, 1] for a curve of 2:1, 1:1 and 1:2 edges.
    """
    sx, sy = KINDS[kind]
    prof = list(range(n, 0, -1)) if isinstance(n, int) else n
    return {(x - sx * i, y - sy * j) for j, m in enumerate(prof) for i in range(m)}


def shape_corners(px, w, h, cut, fill, terminal=None, min_run=4):
    """Cut convex corners and fill concave ones by whole-pixel 45-degree triangles.

    cut/fill: corner kind -> triangle size. A convex corner is cut only where both edges run at
    least min_run pixels (a bend, not the square end of a stroke). terminal: kind -> size for
    convex corners at a stroke's end (one edge shorter than min_run, the other long).
    """
    convex, concave = corners(px, w, h)
    out = set(px)
    for kind, x, y, hr, vr in convex:
        n = cut.get(kind, 0)
        if n and hr >= min_run and vr >= min_run:
            out -= tri(x, y, kind, n)
        elif terminal and terminal.get(kind) and min(hr, vr) < min_run <= max(hr, vr):
            out -= tri(x, y, kind, terminal[kind])
    for kind, x, y, hr, vr in concave:
        n = fill.get(kind, 0)
        if n and hr >= 2 and vr >= 2:
            out |= {p for p in tri(x, y, kind, n) if 0 <= p[0] < w and 0 <= p[1] < h}
    return out


# ---------------------------------------------------------------------------------------------
# A parametric digit skeleton. Every design picks a variant of each digit and its proportions.

class Digits:
    def __init__(self, h, w, sv=3, sh=3, td=4, mid=0, **v):
        self.h, self.w, self.sv, self.sh, self.td = h, w, sv, sh, td
        self.ym = (h - sh) // 2 + mid          # top row of the middle bar
        self.yb = self.ym + sh                 # first row below it
        self.v = v

    def get(self, key, default):
        val = self.v.get(key, default)
        return val(self) if callable(val) else val

    # Each method returns (pixels, width).
    def d0(self):
        w, h, sv, sh = self.w, self.h, self.sv, self.sh
        return box(0, 0, w, sh) | box(0, h - sh, w, h) | box(0, 0, sv, h) | box(w - sv, 0, w, h), w

    def d1(self):
        fl, sv, h = self.get("flag", 0), self.sv, self.h
        px = box(fl, 0, fl + sv, h)
        run = self.get("flag_run", self.sh)
        px |= {(x, y) for x in range(fl) for y in range(h) if fl <= x + y < fl + run}
        return px, fl + sv

    def d2(self):
        w, h, sv, sh, td, ym, yb = self.w, self.h, self.sv, self.sh, self.td, self.ym, self.yb
        kind = self.get("two", "square")
        px = box(0, 0, w, sh) | box(0, h - sh, self.get("two_base", w), h)
        hook = self.get("two_hook", 0)
        if hook:
            px |= box(0, 0, sv, hook)
        if kind == "square":
            px |= box(w - sv, 0, w, yb) | box(0, ym, w, yb) | box(0, ym, sv, h)
        else:   # a vertical, then a 45-degree spine down to the base's left end
            yd = max(sh, h - sh - (w - td))
            px |= box(w - sv, 0, w, yd + 1)
            px |= band(range(yd, h - sh), lambda y: max(0, w - td - (y - yd)), td)
        return px, max(w, self.get("two_base", w))

    def d3(self):
        w, h, sv, sh, td, ym, yb = self.w, self.h, self.sv, self.sh, self.td, self.ym, self.yb
        kind = self.get("three", "square")
        x3 = self.get("three_mid", sv + 1)
        top0 = self.get("three_top", 0)
        px = box(top0, 0, w, sh) | box(0, h - sh, w, h) | box(w - sv, ym, w, h)
        if kind == "square":
            ut = self.get("three_upper", 0)    # upper bowl narrower by this much on the right
            px |= box(w - sv - ut, 0, w - ut, yb) | box(x3, ym, w - ut, yb)
            if ut:
                px |= box(x3, ym, w, yb)
        else:   # flat top, a 45-degree stroke down to the middle, then the lower bowl
            px |= band(range(0, yb), lambda y: max(0, w - td - y), td)
            xl = max(0, w - td - ym)
            px |= box(xl, ym, w, yb)
        return px, w

    def d4(self):
        w, h, sv, sh, td = self.w, self.h, self.sv, self.sh, self.td
        kind = self.get("four", "diag")
        ext = self.get("four_ext", 1)
        yc = self.get("four_bar", round(h * 0.62))
        xs = w - sv - ext
        stem_top = self.get("four_stem_top", 0)
        px = box(0, yc, w, yc + sh) | box(xs, stem_top, xs + sv, h)
        if kind == "open":
            px |= box(0, self.get("four_left_top", 0), sv, yc + sh)
        else:   # 45 degrees down-left from the stem's top, then straight down to the bar
            x0 = xs + sv - td                      # the stroke's right edge meets the stem's
            px |= band(range(0, min(x0, yc) + 1), lambda y: max(0, x0 - y), td)
            if x0 < yc:
                px |= box(0, x0, td, yc)
        return px, w

    def d5(self):
        w, h, sv, sh, ym, yb = self.w, self.h, self.sv, self.sh, self.ym, self.yb
        tw = self.get("five_top", w)
        px = box(0, 0, tw, sh) | box(0, 0, sv, yb) | box(0, ym, w, yb)
        px |= box(w - sv, ym, w, h) | box(0, h - sh, w, h)
        return px, max(w, tw)

    def d6(self):
        w, h, sv, sh, td, ym, yb = self.w, self.h, self.sv, self.sh, self.td, self.ym, self.yb
        kind = self.get("six", "square")
        px = box(0, ym, w, yb) | box(w - sv, ym, w, h) | box(0, h - sh, w, h) | box(0, ym, sv, h)
        if kind == "square":
            px |= box(0, 0, sv, h) | box(0, 0, self.get("six_top", w), sh)
            hook = self.get("six_hook", 0)
            if hook:
                px |= box(w - sv, 0, w, hook)
        else:   # a straight spine from the top right into the bowl, at 1:1 or 1:2
            k = self.get("six_slope", 1)
            run = td if k == 1 else self.get("six_run", td - 1)
            x_top = min(w - run, ym // k)
            px |= band(range(0, yb), slope(x_top, 0, k), run)
        return px, w

    def d7(self):
        w, h, sv, sh, td = self.w, self.h, self.sv, self.sh, self.td
        kind = self.get("seven", "bent")
        px = box(self.get("seven_left", 0), 0, w, sh)
        if kind == "bent":     # 45 degrees from the top right, then straight down
            x7 = self.get("seven_foot", round(w * 0.25))
            yd = w - td - x7
            px |= band(range(0, yd + 1), lambda y: w - td - y, td)
            px |= box(x7, yd, x7 + sv, h)
        elif kind == "straight":   # one 1:2 stroke from the top bar's end to the baseline
            run = self.get("seven_run", td - 1)
            px |= band(range(0, h), slope(w - run, 0, 2), run)
        elif kind == "square":   # straight down the right side, like a seven-segment 7
            px |= box(w - sv, 0, w, h)
        elif kind == "knee":     # down the right side to the waist, 45 degrees in, then straight down
            x7 = self.get("seven_foot", (w - sv) // 2)
            yk = self.get("seven_knee", self.ym - (w - td - x7))
            px |= box(w - sv, 0, w, yk + 1)
            px |= band(range(yk, yk + (w - td - x7) + 1), lambda y: w - td - (y - yk), td)
            px |= box(x7, yk + (w - td - x7), x7 + sv, h)
        else:                  # straight down the right side, then 45 degrees to the baseline
            yv = max(sh, h - 1 - (w - td) + self.get("seven_end", 0))
            px |= box(w - sv, 0, w, yv + 1)
            px |= band(range(yv, h), lambda y: max(0, w - td - (y - yv)), td)
        return px, w

    def d8(self):
        w, h, sv, sh, ym, yb = self.w, self.h, self.sv, self.sh, self.ym, self.yb
        ui = self.get("eight_inset", 0)
        px = box(ui, 0, w - ui, sh) | box(ui, 0, ui + sv, yb) | box(w - ui - sv, 0, w - ui, yb)
        px |= box(0, ym, w, yb) | box(0, ym, sv, h) | box(w - sv, ym, w, h) | box(0, h - sh, w, h)
        return px, w

    def d9(self):
        if self.v.get("nine") == "own":
            return self.v["d9"](self)
        # The 9 is the 6 turned upside down, with the middle bar mirrored to stay in place.
        flipped = Digits(self.h, self.w, self.sv, self.sh, self.td,
                         mid=(self.h - self.sh) - 2 * self.ym - ((self.h - self.sh) // 2) + 0,
                         **self.v)
        flipped.ym = self.h - self.yb
        flipped.yb = flipped.ym + self.sh
        px, w = flipped.d6()
        return rot180(px, w, self.h), w

    def glyph(self, d):
        return getattr(self, "d%d" % d)()


# ---------------------------------------------------------------------------------------------
# The designs. Each entry: key, family name, description, and a builder(shape) -> 10 pixel sets.

def styled(params, cut=None, fill=None, terminal=None, post=None, overrides=None, nocut=None):
    """A builder from Digits params (per shape), corner shaping and an optional post-process.

    nocut: digit -> corner kinds left square on that digit (e.g. the 4's foot)."""
    def build(shape):
        h = HEIGHT[shape]
        p = dict(params[shape]) if shape in params else dict(params)
        dg = Digits(h, **p)
        zero = Digits(h, **dict(p, w=min(p["w"], int(ZERO_ASPECT * h))))
        out = []
        for d in range(10):
            if overrides and d in overrides:
                px, w = overrides[d](dg)
            else:
                px, w = (zero if d == 0 else dg).glyph(d)
            c = dict(cut(dg) if callable(cut) else (cut or {}))
            for k in (nocut or {}).get(d, ()):
                c.pop(k, None)
            f = fill(dg) if callable(fill) else (fill or {})
            t = terminal(dg) if callable(terminal) else terminal
            px = shape_corners(px, w, h, c, f, t, min_run=max(dg.sv, dg.sh) + 1)
            if post:
                px = post(px, w, h, dg, d)
            out.append(normalize(drop_crumbs(px))[0])
        return out
    return build


def every(n, extra=None):
    d = {k: n for k in KINDS}
    d.update(extra or {})
    return d


def inner(dg, cut):
    """Fill sizes that keep a 45-degree corner's stroke about as heavy as the straight strokes."""
    return {k: max(0, n + dg.td - dg.sv - dg.sh) for k, n in cut.items() if isinstance(n, int)}


def grid(params, c, f=None, nocut=None, **kw):
    """Every corner cut alike: c is a size or profile (or a function of the Digits giving one);
    f, the inside-corner fill, defaults to one that keeps 45-degree corners at full weight."""
    pick = lambda v, dg: v(dg) if callable(v) else v
    cutf = lambda dg: every(pick(c, dg))
    fillf = (lambda dg: every(pick(f, dg))) if f is not None else (lambda dg: inner(dg, cutf(dg)))
    return styled(params, cut=cutf, fill=fillf, nocut={4: ("bl", "tl", "tr")} if nocut is None else nocut, **kw)


# -- seven segments --------------------------------------------------------------------------------

SEGMENTS = {0: "abcdef", 1: "bc", 2: "abged", 3: "abgcd", 4: "fgbc", 5: "afgcd", 6: "afgedc",
            7: "abc", 8: "abcdefg", 9: "abcdfg"}


def segment_build(widths, t):
    """A seven-segment design: cell width per display shape, segment thickness t."""
    def build(shape):
        h, w = HEIGHT[shape], widths[shape]
        a = (t - 1) / 2                        # half thickness, from the centre row or column
        centre = {"a": a, "g": (h - t) // 2 + a, "d": h - 1 - a}

        def hseg(cy):   # pointed at both ends, clear of the vertical segments
            return {(x, y) for y in range(h) if abs(y - cy) <= a
                    for x in range(t + int(abs(y - cy)), w - t - int(abs(y - cy)))}

        def vseg(x0, c0, c1):   # between two centre rows, pointed at both ends, a pixel clear of them
            out = set()
            for k in range(t):
                dist = int(abs(k - a))
                y0, y1 = math.ceil(c0) + 1 + dist, math.floor(c1) - 1 - dist
                out |= {(x0 + k, y) for y in range(y0, y1 + 1)}
            return out

        seg = {"a": hseg(centre["a"]), "g": hseg(centre["g"]), "d": hseg(centre["d"]),
               "f": vseg(0, centre["a"], centre["g"]), "b": vseg(w - t, centre["a"], centre["g"]),
               "e": vseg(0, centre["g"], centre["d"]), "c": vseg(w - t, centre["g"], centre["d"])}
        out = []
        for d in range(10):
            px = set()
            for k in SEGMENTS[d]:
                px |= seg[k]
            out.append(normalize(px)[0])
        return out
    return build


# ---------------------------------------------------------------------------------------------
# Line-drawn designs: each digit is a few straight strokes, given as paths through pixel centres
# and drawn with round ends, the way a watch face draws lines. A pixel is inked when its centre
# lies within a radius of a path. Regular strokes are 3 px (radius 1.3, paths on pixel centres);
# bold strokes are 4 px (radius 1.8, paths on pixel corners). Either radius gives a 1-px rounded
# nub at each free end and a 1-px rounded notch at each square corner. Diagonals are widened by
# half a pixel so they read as heavy as the straight strokes.

LINE = {3: (1.3, 0.0), 4: (1.8, 0.5)}      # stroke width: (radius, path offset)


def _seg_dist(px, py, ax, ay, bx, by):
    dx, dy = bx - ax, by - ay
    n = dx * dx + dy * dy
    t = 0.0 if n == 0 else max(0.0, min(1.0, ((px - ax) * dx + (py - ay) * dy) / n))
    return ((px - ax - t * dx) ** 2 + (py - ay - t * dy) ** 2) ** 0.5


def stroke(paths, w, h, t=3):
    """Pixels of the given paths drawn t px wide with round ends."""
    r, off = LINE[t]
    px = set()
    for path in paths:
        for (ax, ay), (bx, by) in zip(path, path[1:]):
            ax, ay, bx, by = ax + off, ay + off, bx + off, by + off
            shifts = (0.0, 0.5) if ax != bx and ay != by else (0.0,)
            for x in range(-1, w + 1):
                for y in range(-1, h + 1):
                    if any(_seg_dist(x - sx, y, ax, ay, bx, by) <= r for sx in shifts):
                        px.add((x, y))
    return px


def loop(x0, y0, x1, y1, c, cut="tl tr br bl"):
    """A closed rectangular path, clockwise from the top-left, with the named corners cut by c."""
    cut = cut.split() if c else []
    pts = []
    for name, (x, y), a, b in (("tl", (x0, y0), (x0, y0 + c), (x0 + c, y0)),
                               ("tr", (x1, y0), (x1 - c, y0), (x1, y0 + c)),
                               ("br", (x1, y1), (x1, y1 - c), (x1 - c, y1)),
                               ("bl", (x0, y1), (x0 + c, y1), (x0, y1 - c))):
        pts += [a, b] if name in cut else [(x, y)]
    return pts + [pts[0]]


def line_paths(w, h, c, t=3):
    """Skeletons of the digits 0-9 in a w x h cell; c cuts the outer corners at 45 degrees."""
    L, T, R, B = 1, 1, w - t + 1, h - t + 1   # the strokes reach the cell's edges
    M = round((h - 1) * 0.46)              # waist: upper bowls a little smaller than lower ones
    X = (L + R) // 2
    stem = R - 3                           # 4: stem a little in from the right, bar runs past it
    drop = (B - T) // 2                    # 7: a 1:2 diagonal from the top-right corner
    return [
        [loop(L, T, R, B, c)],
        [[(X, T), (X, B)]],
        [[(L, T), (R - c, T), (R, T + c), (R, B - (R - L)), (L, B), (R, B)]],
        [[(L, T), (R, T), (R - (M - T), M), (R - c, M), (R, M + c), (R, B - c), (R - c, B), (L, B)]],
        [[(stem, B), (stem, T), (L, T + stem - L), (R, T + stem - L)]],
        [[(R, T), (L + c, T), (L, T + c), (L, M), (R - c, M), (R, M + c), (R, B - c), (R - c, B), (L, B)]],
        [[(R, T), (L + c, T), (L, T + c), (L, B - c), (L + c, B), (R - c, B), (R, B - c), (R, M + c),
          (R - c, M), (L, M)]],
        [[(L, T), (R, T), (R - drop, T + 2 * drop)]],
        [loop(L + 1, T, R - 1, M, c), loop(L, M, R, B, c)],
        [[(L, B), (R - c, B), (R, B - c), (R, T + c), (R - c, T), (L + c, T), (L, T + c), (L, M - c),
          (L + c, M), (R, M)]],
    ]


def line_build(widths, c, t=3):
    """A builder for a line-drawn design: cell width per display shape, corner cut c, stroke t."""
    def build(shape):
        w, h = widths[shape], HEIGHT[shape]
        w0 = min(w, int(ZERO_ASPECT * h))
        return [stroke(line_paths(w0, h, c, t)[0], w0, h, t)] + \
               [stroke(paths, w, h, t) for paths in line_paths(w, h, c, t)[1:]]
    return build


def rule_params(rect, rnd):
    """Digits params per shape; the large Round 2 size is the rect design widened in proportion."""
    large = dict(rect, w=round(rect["w"] * HEIGHT["large"] / HEIGHT["rect"]))
    if rect.get("six_top") == rect["w"]:
        large["six_top"] = large["w"]
    for key in ("three_mid", "seven_foot"):
        if isinstance(rect.get(key), int):
            large[key] = rect[key] + 1
    return {"rect": rect, "round": rnd, "large": large}


# Block's 7: the stem slid right, hanging from the bar's right end by a short 45-degree step
# (option 1 of five; the others are "drop", "straight", "square" and "knee" at the waist).
BLOCK_SEVEN = dict(seven="knee", seven_foot=lambda dg: round(dg.w * 0.25) + 3, seven_knee=lambda dg: dg.sh - 1)

# Bold versions keep each design's shapes with 4-px strokes (5 to 6 px for Contrast's heavy
# verticals) and cells widened to keep the counters open.
DESIGNS = [
    # --- Grid designs: permitted angles, whole-pixel strokes and corners ---
    ("G3", "LF Numerals Grid Tech",
     "In the spirit of IBM Plex Sans: squarish bowls, tight 45-degree corners, stroke ends sliced "
     "at 45 degrees, a long-flagged 1.",
     grid(rule_params(
         dict(w=15, two="square", three="square", three_mid=5, four="diag", six="square",
              six_top=15, seven="straight", flag=3, eight_inset=0),
         dict(w=13, two="square", three="square", three_mid=4, four="diag", six="square",
              six_top=13, seven="straight", flag=3, eight_inset=0)),
         c=3, terminal={"tl": 2, "br": 2})),
    ("G3B", "LF Numerals Grid Tech Bold",
     "Grid Tech with 4-px strokes.",
     grid(rule_params(
         dict(w=16, sv=4, sh=4, td=5, two="square", three="square", three_mid=6, four="diag",
              six="square", six_top=16, seven="straight", flag=3, eight_inset=0),
         dict(w=14, sv=4, sh=4, td=5, two="square", three="square", three_mid=5, four="diag",
              six="square", six_top=14, seven="straight", flag=3, eight_inset=0)),
         c=3, terminal={"tl": 2, "br": 2})),
    ("G4", "LF Numerals Grid Square",
     "In the spirit of Bai Jamjuree: wide squared forms, small outer cuts, square counters, open 4.",
     styled(rule_params(
         dict(w=16, two="square", three="square", four="open", four_ext=1, six="square",
              seven="bent", seven_foot=4, eight_inset=0),
         dict(w=14, two="square", three="square", four="open", four_ext=1, six="square",
              seven="bent", seven_foot=3, eight_inset=0)),
         cut=every(2), fill={})),
    ("G4B", "LF Numerals Grid Square Bold",
     "Grid Square with 4-px strokes.",
     styled(rule_params(
         dict(w=17, sv=4, sh=4, td=5, two="square", three="square", four="open", four_ext=1,
              six="square", seven="bent", seven_foot=4, eight_inset=0),
         dict(w=15, sv=4, sh=4, td=5, two="square", three="square", four="open", four_ext=1,
              six="square", seven="bent", seven_foot=3, eight_inset=0)),
         cut=every(2), fill={})),

    # --- Experimental designs ---
    ("X5", "LF Numerals Contrast",
     "Heavy 5-px verticals, 3-px horizontals, square corners: a squared modern face.",
     styled(rule_params(dict(w=17, sv=5, sh=3, td=6, two="square", four="open", six="square", seven="drop"),
                        dict(w=15, sv=5, sh=3, td=6, two="square", four="open", six="square", seven="drop")),
            cut=every(1))),
    ("X5B", "LF Numerals Contrast Bold",
     "Contrast with 6-px verticals and 4-px horizontals.",
     styled(rule_params(dict(w=18, sv=6, sh=4, td=7, two="square", four="open", six="square", seven="drop"),
                        dict(w=16, sv=6, sh=4, td=7, two="square", four="open", six="square", seven="drop")),
            cut=every(1))),
    ("X7", "LF Numerals Segment",
     "Seven separate segments with pointed ends, after the first digital watches.",
     segment_build({"rect": 15, "round": 13, "large": 17}, t=3)),
    ("X7B", "LF Numerals Segment Bold",
     "Segment with 4-px segments.",
     segment_build({"rect": 17, "round": 15, "large": 19}, t=4)),
    ("X9", "LF Numerals Block",
     "Square-cornered block forms with an open 4; formerly Stencil, without its stencil breaks.",
     styled(rule_params(dict(w=15, two="square", four="open", six="square", **BLOCK_SEVEN),
                        dict(w=13, two="square", four="open", six="square", **BLOCK_SEVEN)),
            cut=every(0))),
    ("X9B", "LF Numerals Block Bold",
     "Block with 4-px strokes.",
     styled(rule_params(dict(w=16, sv=4, sh=4, td=5, two="square", four="open", six="square", **BLOCK_SEVEN),
                        dict(w=14, sv=4, sh=4, td=5, two="square", four="open", six="square", **BLOCK_SEVEN)),
            cut=every(0))),

    # --- Line-drawn designs: straight strokes with round ends ---
    ("L1", "LF Numerals Line",
     "Drawn with straight 3-px lines and round ends: square corners, a diagonal 2 and 4, a "
     "flat-topped 3. Wide, about four-fifths as wide as tall.",
     line_build({"rect": 19, "round": 17, "large": 21}, c=0)),
    ("L1B", "LF Numerals Line Bold",
     "Line with 4-px strokes.",
     line_build({"rect": 20, "round": 18, "large": 22}, c=0, t=4)),
    ("L2", "LF Numerals Line Narrow",
     "Line at two-thirds width, closer to the other candidates' proportions.",
     line_build({"rect": 16, "round": 14, "large": 18}, c=0)),
    ("L2B", "LF Numerals Line Narrow Bold",
     "Line Narrow with 4-px strokes.",
     line_build({"rect": 17, "round": 15, "large": 19}, c=0, t=4)),
    ("L3", "LF Numerals Line Soft",
     "Line with every outer corner cut at 45 degrees, for softer bowls.",
     line_build({"rect": 19, "round": 17, "large": 21}, c=2)),
    ("L3B", "LF Numerals Line Soft Bold",
     "Line Soft with 4-px strokes.",
     line_build({"rect": 20, "round": 18, "large": 22}, c=2, t=4)),
]


def design(key):
    for k, name, desc, build in DESIGNS:
        if k == key:
            return name, desc, build
    raise SystemExit(f"unknown design {key}")


# ---------------------------------------------------------------------------------------------
# Fonts

def font_path(key, shape):
    return os.path.join(FONT_DIR, f"LFNumerals{key}-{shape.capitalize()}.ttf")


def to_ttf(glyphs, family, path):
    from fontTools.fontBuilder import FontBuilder
    from fontTools.pens.ttGlyphPen import TTGlyphPen

    h = max(max(y for _, y in g) + 1 for g in glyphs)
    names = [".notdef", "space"] + ["digit%d" % d for d in range(10)]
    fb = FontBuilder(EM_PX * UNIT, isTTF=True)
    fb.setupGlyphOrder(names)
    fb.setupCharacterMap({0x20: "space", **{0x30 + d: "digit%d" % d for d in range(10)}})
    outlines, metrics = {}, {}
    empty = TTGlyphPen(None)
    outlines[".notdef"] = outlines["space"] = empty.glyph()
    metrics[".notdef"] = metrics["space"] = (8 * UNIT, 0)
    for d, px in enumerate(glyphs):
        pen = TTGlyphPen(None)
        w = max(x for x, _ in px) + 1
        # Each row's runs, merged with identical runs in the rows below, become rectangles.
        rows = {}
        for y in range(h):
            xs = sorted(x for x, yy in px if yy == y)
            runs, start = [], None
            for i, x in enumerate(xs):
                if start is None:
                    start = x
                if i + 1 == len(xs) or xs[i + 1] != x + 1:
                    runs.append((start, x + 1))
                    start = None
            rows[y] = runs
        open_rects = {}
        rects = []
        for y in range(h + 1):
            cur = set(rows.get(y, []))
            for run in list(open_rects):
                if run not in cur:
                    rects.append((run[0], open_rects.pop(run), run[1], y))
            for run in cur:
                open_rects.setdefault(run, y)
        for x0, y0, x1, y1 in rects:
            # Font units: y up from the baseline, which is the glyph's bottom row's lower edge.
            X0, X1 = (x0 + 1) * UNIT, (x1 + 1) * UNIT
            Y0, Y1 = (h - y1) * UNIT, (h - y0) * UNIT
            pen.moveTo((X0, Y0))
            pen.lineTo((X0, Y1))
            pen.lineTo((X1, Y1))
            pen.lineTo((X1, Y0))
            pen.closePath()
        outlines["digit%d" % d] = pen.glyph()
        metrics["digit%d" % d] = ((w + 2) * UNIT, UNIT)
    fb.setupGlyf(outlines)
    fb.setupHorizontalMetrics(metrics)
    asc, desc = 28 * UNIT, 4 * UNIT
    fb.setupHorizontalHeader(ascent=asc, descent=-desc)
    ps = family.replace(" ", "") + "-Regular"
    fb.setupNameTable({"familyName": family, "styleName": "Regular", "uniqueFontIdentifier": ps + ";LogFace",
                       "fullName": family, "psName": ps, "version": "Version 1.000",
                       "copyright": "LogFace project. Original design."})
    fb.setupOS2(sTypoAscender=asc, sTypoDescender=-desc, usWinAscent=asc, usWinDescent=desc,
                sCapHeight=h * UNIT, sxHeight=h * UNIT // 2)
    fb.setupPost()
    fb.setupHead(unitsPerEm=EM_PX * UNIT)
    fb.save(path)


def rendered(path, h):
    """Digit bitmaps as FreeType renders them for the Pebble font compiler, as pixel sets with
    y counted down from the top of an h-pixel digit (the baseline is at y = h)."""
    import freetype
    face = freetype.Face(path)
    face.set_pixel_sizes(0, EM_PX)
    out = []
    for ch in "0123456789":
        face.load_char(ch, freetype.FT_LOAD_RENDER | freetype.FT_LOAD_MONOCHROME | freetype.FT_LOAD_TARGET_MONO)
        b = face.glyph.bitmap
        top = h - face.glyph.bitmap_top
        px = set()
        for r in range(b.rows):
            for c in range(b.width):
                if b.buffer[r * b.pitch + c // 8] & (0x80 >> (c % 8)):
                    px.add((c, r + top))
        out.append(px)
    return out


def build_all():
    for key, name, desc, build in DESIGNS:
        for shape in HEIGHT:
            glyphs = build(shape)
            path = font_path(key, shape)
            to_ttf(glyphs, name, path)
            try:
                got = rendered(path, max(bounds(g)[3] for g in glyphs))
            except ImportError:
                continue
            for d, (want, have) in enumerate(zip(glyphs, got)):
                if normalize(want)[0] != normalize(have)[0]:
                    raise SystemExit(f"{path}: digit {d} does not render as designed")
        print(f"{key}: {name}")


def text(px):
    x0, y0, x1, y1 = bounds(px)
    return "\n".join("".join("#" if (x, y) in px else "." for x in range(x0, x1)) for y in range(0, y1))


def sheet(out):
    """Contact sheet: each design's dial numerals and digits at both sizes, white on dark, 4x."""
    from PIL import Image, ImageDraw
    S, PAD = 4, 12
    rows = []
    for key, name, desc, build in DESIGNS:
        lines = []
        for shape in HEIGHT:
            g = build(shape)
            ws = sorted(bounds(g[d])[2] for d in range(2, 10))
            w0 = (ws[3] + ws[4] + 1) // 2        # typical digit width, as numeral_layout.c

            def numeral(s):
                px, x = set(), 0
                for i, ch in enumerate(s):
                    d = int(ch)
                    if i:
                        prev = s[i - 1]
                        per = 105
                        if prev == "1":
                            per = {"1": 350, "2": 53, "0": 105}.get(ch, 105)
                        x += max(1, (per * w0 + 500) // 1000)
                    px |= {(x + a, b) for a, b in g[d]}
                    x += bounds(g[d])[2]
                return px, x
            items = [numeral(s) for s in ("12", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11")]
            lines.append((items, HEIGHT[shape]))
        rows.append((key, name, lines))
    width = max(sum(w for _, w in items) + 10 * (len(items) - 1) for _, _, lines in rows for items, _ in lines)
    W = (width + 2 * PAD + 70) * S
    H = sum((sum(HEIGHT.values()) + (len(HEIGHT) + 1) * PAD) * S for _ in rows) + PAD * S
    img = Image.new("RGB", (W, H), (28, 30, 34))
    d = ImageDraw.Draw(img)
    y = PAD * S
    for key, name, lines in rows:
        d.text((PAD * S, y), key, fill=(150, 155, 162))
        for items, hh in lines:
            x = PAD + 70
            for px, w in items:
                for a, b in px:
                    d.rectangle([(x + a) * S, y + b * S, (x + a + 1) * S - 1, y + (b + 1) * S - 1], fill=(235, 236, 238))
                x += w + 10
            y += (hh + PAD) * S
        y += PAD * S
    img.save(out)
    print(out, img.size)


if __name__ == "__main__":
    cmd = sys.argv[1] if len(sys.argv) > 1 else "build"
    if cmd == "build":
        build_all()
    elif cmd == "sheet":
        sheet(sys.argv[2])
    elif cmd == "show":
        name, desc, build = design(sys.argv[2])
        g = build(sys.argv[3] if len(sys.argv) > 3 else "rect")
        for d, px in enumerate(g):
            print(d)
            print(text(px))
    else:
        raise SystemExit(__doc__)
