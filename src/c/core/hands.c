#include "hands.h"

// Shapes are described along the hand's own axis: u runs from the pivot to the tip, and v away
// from the axis, the same on either side. Positions along the hand are a fraction of its length
// plus a pixel offset, so one description serves every length; widths are in pixels.

typedef struct {
  int16_t permille;   // of the hand's length
  int8_t px;          // plus this many pixels
} LfAlong;

typedef struct {
  LfAlong u;
  uint8_t w;          // full width here, in pixels
} LfProfilePoint;

typedef struct {
  uint8_t count;                    // points of the profile; 0: a bar with round ends
  LfProfilePoint profile[4];        // from tail to tip; a bar's ends and width in the first two
  bool stem;                        // a thin stem up to the body, in its own color
} LfHandDef;

#define T (-LF_HAND_TAIL)
#define P(pm, px, width) {{(pm), (px)}, (width)}
#define ROUND(pm, px, width) 0, {P(pm, px, width), P(1000, 0, width)}

// The stem's width. Odd widths are centred on the pivot's pixel, so that upright and level hands
// have clean edges on both sides.
#define LF_STEM_PX 3

// [shape][kind], at medium width.
static const LfHandDef s_hands[LF_SHAPE_COUNT][2] = {
  [LF_SHAPE_STANDARD] = {{ROUND(0, T, 9), false}, {ROUND(0, T, 9), false}},
  [LF_SHAPE_PADDLE] = {{ROUND(300, 0, 13), true}, {ROUND(300, 0, 11), true}},
  [LF_SHAPE_SWORD] = {{3, {P(0, T, 6), P(720, 0, 12), P(1000, 0, 0)}, false},
                      {3, {P(0, T, 5), P(800, 0, 9), P(1000, 0, 0)}, false}},
  [LF_SHAPE_BATON] = {{2, {P(0, T, 11), P(1000, 0, 11)}, false},
                      {2, {P(0, T, 9), P(1000, 0, 9)}, false}},
  [LF_SHAPE_ALPHA] = {{3, {P(0, T, 4), P(450, 0, 13), P(1000, 0, 0)}, false},
                      {3, {P(0, T, 4), P(500, 0, 10), P(1000, 0, 0)}, false}},
  [LF_SHAPE_DAUPHINE] = {{3, {P(0, T, 9), P(130, 0, 13), P(1000, 0, 0)}, false},
                         {3, {P(0, T, 7), P(130, 0, 10), P(1000, 0, 0)}, false}},
  [LF_SHAPE_PENCIL] = {{3, {P(0, T, 9), P(840, 0, 9), P(1000, 0, 0)}, false},
                       {3, {P(0, T, 9), P(880, 0, 9), P(1000, 0, 0)}, false}},
};

// The width setting: the widest part, in thousandths of medium. The frame's thickness and the
// narrow root of a tapered hand stay the same, so a wider hand is not a heavier line.
static const int16_t s_width_permille[LF_WIDTH_COUNT] = {750, 1000, 1330};

// Second hands: a needle with a counterweight, optionally ending in a diamond over the outer 28 %
// of the hand, or with a disc set back to 80 % of its length.
#define LF_SECOND_PX 3
static const LfHandDef s_second_shaft = {2, {P(0, -LF_SECOND_TAIL, LF_SECOND_PX), P(1000, 0, LF_SECOND_PX)}, false};
static const LfHandDef s_second_diamond = {3, {P(720, 0, 0), P(850, 0, 11), P(1000, 0, 0)}, false};
#define LF_SECOND_DISC_AT 800

static int32_t prv_abs(int32_t v) { return v < 0 ? -v : v; }

// Rounded division by a positive divisor.
static int32_t prv_div(int64_t num, int64_t den) {
  return (int32_t)(num >= 0 ? (num + den / 2) / den : -((-num + den / 2) / den));
}

static int32_t prv_sqrt(uint32_t v) {
  uint32_t root = 0, bit = 1u << 30;
  while (bit > v) {
    bit >>= 2;
  }
  while (bit) {
    if (v >= root + bit) {
      v -= root + bit;
      root = (root >> 1) + bit;
    } else {
      root >>= 1;
    }
    bit >>= 2;
  }
  return (int32_t)root;
}

// --- Distances.

// Pixel (x, y) in the blade's own terms.
static void prv_axes(const LfBlade *b, int x, int y, int32_t *u, int32_t *v) {
  const int32_t dx = x - b->pivot.x, dy = y - b->pivot.y;
  *u = prv_div((int64_t)(dx * (int64_t)b->sin_v - dy * (int64_t)b->cos_v) * LF_SUB, LF_TRIG_RATIO);
  *v = prv_abs(prv_div((int64_t)(dx * (int64_t)b->cos_v + dy * (int64_t)b->sin_v) * LF_SUB, LF_TRIG_RATIO));
}

// Depth inside a bar with round ends from u0 to u1.
static int32_t prv_bar_depth(int32_t u0, int32_t u1, int32_t r, int32_t u, int32_t v) {
  const int32_t a = u0 + r, c = u1 - r;
  const int32_t past = u < a ? a - u : u > c ? u - c : 0;
  return r - (past ? prv_sqrt((uint32_t)(past * past + v * v)) : v);
}

// Depth inside the outline, without the pixel-wide end of a sharp tip.
static int32_t prv_outline_depth(const LfBlade *b, int32_t u, int32_t v) {
  if (b->radius) {
    return prv_bar_depth(b->tail, b->tip, b->radius, u, v);
  }
  int32_t d = u - b->tail < b->tip - u ? u - b->tail : b->tip - u;
  for (int i = 0; i < b->edge_count; i++) {
    const LfBladeEdge *e = &b->edges[i];
    const int32_t along = ((u - e->u) * e->nu + (v - e->v) * e->nv) >> 12;
    d = along < d ? along : d;
  }
  return d;
}

static int32_t prv_depth(const LfBlade *b, int32_t u, int32_t v) {
  const int32_t d = prv_outline_depth(b, u, v);
  if (b->radius || u < b->needle || u > b->tip) {
    return d;
  }
  const int32_t needle = LF_SUB / 2 - v;
  return needle > d ? needle : d;
}

static int32_t prv_window_depth(const LfBlade *b, int32_t u, int32_t v) {
  if (!b->window) {
    return INT16_MIN;
  }
  if (b->round_window) {
    return prv_bar_depth(b->window_lo, b->window_hi, b->radius - LF_FRAME_PX * LF_SUB, u, v);
  }
  int32_t d = prv_outline_depth(b, u, v) - LF_FRAME_PX * LF_SUB;
  d = u - b->window_lo < d ? u - b->window_lo : d;
  return b->window_hi - u < d ? b->window_hi - u : d;
}

int32_t lf_blade_depth(const LfBlade *b, int x, int y) {
  int32_t u, v;
  prv_axes(b, x, y, &u, &v);
  return prv_depth(b, u, v);
}

int32_t lf_blade_window_depth(const LfBlade *b, int x, int y) {
  int32_t u, v;
  prv_axes(b, x, y, &u, &v);
  return prv_window_depth(b, u, v);
}

LfRect lf_blade_bounds(const LfBlade *b, int grow) {
  int32_t x0 = INT16_MAX, y0 = INT16_MAX, x1 = INT16_MIN, y1 = INT16_MIN;
  const int32_t margin = b->reach / LF_SUB + 2 + grow;
  const int32_t ends[2] = {b->tail, b->tip};
  for (int i = 0; i < 2; i++) {
    const int32_t x = b->pivot.x + prv_div((int64_t)ends[i] * b->sin_v, (int64_t)LF_SUB * LF_TRIG_RATIO);
    const int32_t y = b->pivot.y - prv_div((int64_t)ends[i] * b->cos_v, (int64_t)LF_SUB * LF_TRIG_RATIO);
    x0 = x < x0 ? x : x0;
    y0 = y < y0 ? y : y0;
    x1 = x > x1 ? x : x1;
    y1 = y > y1 ? y : y1;
  }
  return (LfRect){(int16_t)(x0 - margin), (int16_t)(y0 - margin), (int16_t)(x1 - x0 + 2 * margin + 1),
                  (int16_t)(y1 - y0 + 2 * margin + 1)};
}

// --- Shading.

// How much of a pixel is covered at a depth, 0 to LF_SUB. A pixel is half covered at the edge.
static int32_t prv_cover(int32_t depth, LfEdges edges) {
  if (edges == LF_EDGES_SHARP) {
    return depth >= 0 ? LF_SUB : 0;
  }
  const int32_t c = LF_SUB / 2 + (edges == LF_EDGES_LIGHT ? 2 * depth : depth);
  return c < 0 ? 0 : c > LF_SUB ? LF_SUB : c;
}

// `color` over `under`, in the display's 2-bit channels.
static uint8_t prv_blend(uint8_t color, uint8_t under, int32_t cover) {
  if (cover <= 0) {
    return under;
  }
  if (cover >= LF_SUB) {
    return color;
  }
  uint8_t out = 0xC0;
  for (int shift = 0; shift <= 4; shift += 2) {
    const int32_t f = (color >> shift) & 3, b = (under >> shift) & 3;
    out |= (uint8_t)(((f * cover + b * (LF_SUB - cover) + LF_SUB / 2) / LF_SUB) << shift);
  }
  return out;
}

uint8_t lf_blade_shade(const LfBlade *b, int x, int y, LfEdges edges, uint8_t color, uint8_t inside,
                       uint8_t under) {
  int32_t u, v;
  prv_axes(b, x, y, &u, &v);
  if (v > b->reach + LF_SUB) {
    return under;
  }
  const int32_t body = prv_cover(prv_depth(b, u, v), edges);
  if (!body) {
    return under;
  }
  const int32_t window = b->window ? prv_cover(prv_window_depth(b, u, v), edges) : 0;
  if (inside) {
    return prv_blend(inside, prv_blend(color, under, body), window);
  }
  return prv_blend(color, under, body < LF_SUB - window ? body : LF_SUB - window);
}

uint8_t lf_blade_halo(const LfBlade *b, int x, int y, LfEdges edges, uint8_t color, uint8_t under) {
  const int32_t d = lf_blade_depth(b, x, y);
  // A pixel under the blade's own edge too, so nothing shows between the two.
  return d >= LF_SUB ? under : prv_blend(color, under, prv_cover(d + LF_HALO_PX * LF_SUB, edges));
}

// --- Building.

typedef struct {
  LfPoint pivot;
  int32_t sin_v, cos_v;
  int16_t length;
} LfFrame;

static int16_t prv_u(const LfFrame *f, LfAlong a) {
  return (int16_t)(prv_div(LF_SUB * (int64_t)a.permille * f->length, 1000) + LF_SUB * a.px);
}

// A width in pixels at the width setting, as a half-width. Bars are given a whole, odd number of
// pixels: centred on the pivot's pixel, both their sides then fall between pixels when upright.
static int16_t prv_half_width(uint8_t w, int32_t scale, bool bar) {
  if (bar) {
    return (int16_t)((2 * prv_div((int64_t)w * scale - 1000, 2000) + 1) * LF_SUB / 2);
  }
  return (int16_t)prv_div((int64_t)w * scale * LF_SUB, 2000);
}

static LfBlade prv_blade(const LfFrame *f, const LfHandDef *def, int32_t scale) {
  LfBlade b = {.pivot = f->pivot, .sin_v = f->sin_v, .cos_v = f->cos_v, .paint = LF_PAINT_HAND,
               .needle = INT16_MAX};
  const LfProfilePoint *p = def->profile;
  const int count = def->count ? def->count : 2;
  b.tail = prv_u(f, p[0].u);
  b.tip = prv_u(f, p[count - 1].u);
  uint8_t widest = 0;
  for (int i = 0; i < count; i++) {
    widest = p[i].w > widest ? p[i].w : widest;
  }
  // A bar's sides are parallel at its widest: Standard, Paddle, Baton and Pencil.
  const bool bar = p[0].w == widest;
  b.reach = prv_half_width(widest, scale, bar);
  if (!def->count) {
    b.radius = b.reach;
    return b;
  }
  int32_t u0 = 0, v0 = 0;
  for (int i = 0; i < count; i++) {
    const int32_t u = prv_u(f, p[i].u);
    const int32_t v = p[i].w == widest ? b.reach : prv_half_width(p[i].w, 1000, false);
    if (i > 0 && b.edge_count < LF_BLADE_MAX_EDGES && u > u0) {
      const int32_t du = u - u0, dv = v - v0, len = prv_sqrt((uint32_t)(du * du + dv * dv));
      b.edges[b.edge_count++] = (LfBladeEdge){(int16_t)u0, (int16_t)v0, (int16_t)(dv * 4096 / len),
                                              (int16_t)(-du * 4096 / len)};
    }
    if (i == count - 1 && v == 0) {
      b.needle = (int16_t)u0;       // from the widest point to a sharp tip
    }
    u0 = u;
    v0 = v;
  }
  return b;
}

// Gives a blade its window between two points along the axis, unless there is no room.
static void prv_window(LfBlade *b, bool round, int32_t lo, int32_t hi) {
  const int32_t frame = LF_FRAME_PX * LF_SUB;
  lo = lo > b->tail + frame ? lo : b->tail + frame;
  hi = hi < b->tip - frame ? hi : b->tip - frame;
  if (round) {
    const int32_t r = b->radius - frame;
    if (r < LF_SUB / 2 || hi - lo < 2 * r) {
      return;
    }
  } else {
    // Where the sides close in to less than about a pixel and a half the window ends, straight
    // across, instead of petering out in single pixels.
    const int32_t least = b->edge_count == 1 ? LF_SUB / 2 : LF_SUB * 3 / 4;
    while (lo < hi && prv_outline_depth(b, lo, 0) - frame < least && prv_outline_depth(b, lo + 1, 0) > prv_outline_depth(b, lo, 0)) {
      lo++;
    }
    while (hi > lo && prv_outline_depth(b, hi, 0) - frame < least) {
      hi--;
    }
    if (hi - lo < 3 * LF_SUB || prv_outline_depth(b, (lo + hi) / 2, 0) - frame < LF_SUB / 2) {
      return;
    }
  }
  b->window = true;
  b->round_window = round;
  b->window_lo = (int16_t)lo;
  b->window_hi = (int16_t)hi;
}

void lf_hand_build(LfHandShape shape, LfHandKind kind, LfHandFill fill, LfHandWidth width,
                   LfPoint pivot, int32_t sin_v, int32_t cos_v, int16_t length, LfHand *out) {
  lf_hand_build_window(shape, kind, fill, width, LF_WINDOW_START, LF_WINDOW_END, pivot, sin_v, cos_v,
                       length, out);
}

void lf_hand_build_window(LfHandShape shape, LfHandKind kind, LfHandFill fill, LfHandWidth width,
                          uint8_t window_start, uint8_t window_end, LfPoint pivot, int32_t sin_v,
                          int32_t cos_v, int16_t length, LfHand *out) {
  if ((unsigned)shape >= LF_SHAPE_COUNT) {
    shape = LF_SHAPE_STANDARD;
  }
  if ((unsigned)width >= LF_WIDTH_COUNT) {
    width = LF_WIDTH_MEDIUM;
  }
  const LfHandDef *def = &s_hands[shape][kind == LF_HAND_HOUR ? 0 : 1];
  const LfFrame f = {pivot, sin_v, cos_v, length};
  out->count = 0;
  out->fill = (unsigned)fill < LF_FILL_COUNT ? fill : LF_FILL_SOLID;
  if (def->stem) {                  // under the body, and a little into it
    const LfHandDef stem = {2, {P(0, T, LF_STEM_PX), {{def->profile[0].u.permille, 1}, LF_STEM_PX}}, false};
    out->blades[out->count] = prv_blade(&f, &stem, 1000);
    out->blades[out->count++].paint = LF_PAINT_STEM;
  }
  LfBlade *body = &out->blades[out->count++];
  *body = prv_blade(&f, def, s_width_permille[width]);
  if (out->fill == LF_FILL_SOLID) {
    return;
  }
  // The window spans the range set in percent of the hand's length, from the pivot out.
  if (window_end > 100) {
    window_end = 100;
  }
  if (window_start >= window_end) {
    window_start = window_end > 5 ? window_end - 5 : 0;
  }
  prv_window(body, def->count == 0, prv_div(LF_SUB * (int64_t)length * window_start, 100),
             prv_div(LF_SUB * (int64_t)length * window_end, 100));
}

LfBlade lf_disc(LfPoint center, int16_t diameter) {
  const int16_t r = diameter * LF_SUB / 2;
  return (LfBlade){.pivot = center, .sin_v = 0, .cos_v = LF_TRIG_RATIO, .tail = -r, .tip = r, .radius = r,
                   .reach = r, .needle = INT16_MAX, .paint = LF_PAINT_HAND};
}

void lf_second_build(LfSecondStyle style, LfPoint pivot, int32_t sin_v, int32_t cos_v, int16_t length,
                     LfHand *out) {
  out->count = 0;
  out->fill = LF_FILL_SOLID;
  if (style == LF_SECOND_OFF || (unsigned)style >= LF_SECOND_COUNT) {
    return;
  }
  const LfFrame f = {pivot, sin_v, cos_v, length};
  LfBlade *shaft = &out->blades[out->count++];
  *shaft = prv_blade(&f, &s_second_shaft, 1000);
  if (style == LF_SECOND_DIAMOND) {
    shaft->tip = prv_u(&f, (LfAlong){760, 0});     // the diamond takes the tip
    out->blades[out->count++] = prv_blade(&f, &s_second_diamond, 1000);
  } else if (style == LF_SECOND_CIRCLE) {
    LfBlade disc = lf_disc(pivot, LF_SECOND_DISC);
    const int16_t at = prv_u(&f, (LfAlong){LF_SECOND_DISC_AT, 0});
    disc.sin_v = sin_v;
    disc.cos_v = cos_v;
    disc.tail += at;
    disc.tip += at;
    out->blades[out->count++] = disc;
  }
}

int16_t lf_round_hand_reach(LfPoint center, const LfRect *boxes, int count, int16_t radius, int16_t gap) {
  int32_t best = radius;
  for (int i = 0; i < count; i++) {
    const LfRect *b = &boxes[i];
    // Nearest point of the box to the centre.
    int32_t nx = center.x < b->x ? b->x : center.x > b->x + b->w - 1 ? b->x + b->w - 1 : center.x;
    int32_t ny = center.y < b->y ? b->y : center.y > b->y + b->h - 1 ? b->y + b->h - 1 : center.y;
    const int32_t dx = nx - center.x, dy = ny - center.y;
    // Integer square root of the squared distance (rounded down).
    const int32_t d2 = dx * dx + dy * dy;
    int32_t d = 0;
    while ((d + 1) * (d + 1) <= d2) {
      d++;
    }
    if (d < best) {
      best = d;
    }
  }
  return (int16_t)(best - gap);
}

void lf_rect_hand_clearance(LfPoint center, const LfRect *boxes, int count, int16_t screen_hw,
                            int16_t screen_hh, int16_t gap, int16_t *out_hw, int16_t *out_hh) {
  int32_t hw = screen_hw, hh = screen_hh;
  for (int i = 0; i < count; i++) {
    const LfRect *b = &boxes[i];
    // Box centre relative to the screen centre, in half pixels.
    const int32_t bx = 2 * b->x + b->w - 2 * center.x, by = 2 * b->y + b->h - 2 * center.y;
    if ((int64_t)prv_abs(by) * screen_hw >= (int64_t)prv_abs(bx) * screen_hh) {
      // Top or bottom row: limits the height to the box's inner edge.
      const int32_t inner = by < 0 ? center.y - (b->y + b->h) : b->y - center.y;
      if (inner < hh) {
        hh = inner;
      }
    } else {
      const int32_t inner = bx < 0 ? center.x - (b->x + b->w) : b->x - center.x;
      if (inner < hw) {
        hw = inner;
      }
    }
  }
  *out_hw = (int16_t)(hw - gap);
  *out_hh = (int16_t)(hh - gap);
}

int16_t lf_ray_rect_length(int16_t half_w, int16_t half_h, int32_t sin_v, int32_t cos_v) {
  const int64_t ax = prv_abs(sin_v), ay = prv_abs(cos_v);
  if (ax * half_h > ay * half_w) {          // leaves through a vertical side
    return (int16_t)(half_w * (int64_t)LF_TRIG_RATIO / ax);
  }
  return (int16_t)(ay == 0 ? half_w : half_h * (int64_t)LF_TRIG_RATIO / ay);
}

int16_t lf_ray_oval_length(int16_t half_w, int16_t half_h, int32_t sin_v, int32_t cos_v) {
  // r = 1 / sqrt((sin / a)^2 + (cos / b)^2), with sin and cos scaled by LF_TRIG_RATIO.
  const int64_t a = half_w, b = half_h;
  const int64_t num = (int64_t)a * b * LF_TRIG_RATIO;
  const int64_t q = (b * sin_v) * (b * sin_v) + (a * cos_v) * (a * cos_v);
  int64_t root = 0, bit = (int64_t)1 << 62;
  while (bit > q) {
    bit >>= 2;
  }
  int64_t rem = q;
  while (bit != 0) {                 // integer square root
    if (rem >= root + bit) {
      rem -= root + bit;
      root = (root >> 1) + bit;
    } else {
      root >>= 1;
    }
    bit >>= 2;
  }
  return root == 0 ? (int16_t)(half_w < half_h ? half_w : half_h) : (int16_t)(num / root);
}

int16_t lf_rect_hand_reach(int16_t clear_hw, int16_t clear_hh, int32_t sin_v, int32_t cos_v) {
  const int16_t rect = lf_ray_rect_length(clear_hw, clear_hh, sin_v, cos_v);
  const int16_t oval = lf_ray_oval_length((int16_t)(clear_hw * LF_REACH_OVAL_PERMILLE / 1000),
                                          (int16_t)(clear_hh * LF_REACH_OVAL_PERMILLE / 1000), sin_v, cos_v);
  return rect < oval ? rect : oval;
}
