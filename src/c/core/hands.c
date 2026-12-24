#include "hands.h"

// Hands are described along their own axis: u runs from the pivot to the tip and v across it.
// Positions along the hand are a fraction of its length plus a pixel offset, so one description
// serves every length; widths are in pixels, scaled by the width setting. Everything is kept in
// half pixels until the final rounding, so odd widths stay centred on the hand's axis.
//
// Each shape is symmetric about its axis, so it is held as one side: points from the tail on the
// axis, out along the edge, to the tip on the axis (v >= 0 is the half-width). A body has an
// outer side and a window side inside it. Solid and lume hands fill the outer shape with the
// outline paint and the window over it; a hollow hand is the frame between the two, drawn as two
// halves (one either side of the axis) because a polygon cannot have a hole. The halves overlap
// by a pixel along the axis where the frame is solid, so no seam shows.

typedef struct {
  int16_t permille;   // of the hand's length
  int8_t px;          // plus this many pixels
} LfAlong;

typedef struct {
  LfAlong u;
  int8_t w2;          // full width at this point, in half pixels
} LfProfilePoint;

enum { PART_CAPSULE, PART_PROFILE };

typedef struct {
  uint8_t type;       // PART_CAPSULE: a bar with round ends from u0 to u1 (ends included)
  LfAlong u0, u1;     // capsule extent
  int8_t w2;          // capsule width, in half pixels
  uint8_t count;      // PART_PROFILE: one side, from tail to tip
  LfProfilePoint profile[4];
} LfOutlineDef;

typedef struct {
  uint8_t stem_count;               // thin stems: always solid in the hand color, fixed width
  LfOutlineDef stems[2];
  LfOutlineDef body;                // takes the fill and the width setting
  bool round_window;                // a pill-shaped window (round-tipped hands); else straight ends
} LfHandDef;

#define T (-LF_HAND_TAIL)
#define AT(pm, px) {(pm), (px)}
#define CAPSULE(u0, u1, width) {PART_CAPSULE, u0, u1, 2 * (width), 0, {{AT(0, 0), 0}}}
#define PROFILE(n, ...) {PART_PROFILE, AT(0, 0), AT(0, 0), 0, (n), {__VA_ARGS__}}
#define P(pm, px, width2) {AT(pm, px), (width2)}   // width2: full width in half pixels
#define NO_STEMS 0, {CAPSULE(AT(0, 0), AT(0, 0), 0), CAPSULE(AT(0, 0), AT(0, 0), 0)}

// [shape][kind], at medium width. Capsule widths are in pixels; profile widths in half pixels
// (22 is 11 px). Every body starts LF_HAND_TAIL px behind the pivot (or at its stem) and ends at
// the full reach.
static const LfHandDef s_hands[LF_SHAPE_COUNT][2] = {
  [LF_SHAPE_STANDARD] = {
    {NO_STEMS, CAPSULE(AT(0, T), AT(1000, 0), 7), true},
    {NO_STEMS, CAPSULE(AT(0, T), AT(1000, 0), 7), true},
  },
  [LF_SHAPE_PADDLE] = {
    {1, {CAPSULE(AT(0, T), AT(300, 1), 3), CAPSULE(AT(0, 0), AT(0, 0), 0)},
     CAPSULE(AT(300, 0), AT(1000, 0), 12), true},
    {1, {CAPSULE(AT(0, T), AT(300, 1), 3), CAPSULE(AT(0, 0), AT(0, 0), 0)},
     CAPSULE(AT(300, 0), AT(1000, 0), 9), true},
  },
  [LF_SHAPE_SWORD] = {
    {NO_STEMS, PROFILE(3, P(0, T, 10), P(720, 0, 22), P(1000, 0, 0)), false},
    {NO_STEMS, PROFILE(3, P(0, T, 8), P(800, 0, 16), P(1000, 0, 0)), false},
  },
  [LF_SHAPE_BATON] = {
    {NO_STEMS, PROFILE(2, P(0, T, 20), P(1000, 0, 20)), false},
    {NO_STEMS, PROFILE(2, P(0, T, 16), P(1000, 0, 16)), false},
  },
  [LF_SHAPE_ALPHA] = {
    {NO_STEMS, PROFILE(3, P(0, T, 6), P(450, 0, 24), P(1000, 0, 0)), false},
    {NO_STEMS, PROFILE(3, P(0, T, 6), P(500, 0, 18), P(1000, 0, 0)), false},
  },
  [LF_SHAPE_DAUPHINE] = {
    {NO_STEMS, PROFILE(3, P(0, T, 16), P(130, 0, 24), P(1000, 0, 0)), false},
    {NO_STEMS, PROFILE(3, P(0, T, 12), P(130, 0, 18), P(1000, 0, 0)), false},
  },
  [LF_SHAPE_PENCIL] = {
    {NO_STEMS, PROFILE(3, P(0, T, 18), P(840, 0, 18), P(1000, 0, 0)), false},
    {NO_STEMS, PROFILE(3, P(0, T, 14), P(880, 0, 14), P(1000, 0, 0)), false},
  },
};

// Second hands: a 2 px needle with a counterweight, optionally ending in an arrowhead.
static const LfOutlineDef s_second_shaft = PROFILE(2, P(0, -LF_SECOND_TAIL, 4), P(1000, 0, 4));
static const LfOutlineDef s_second_shaft_short = PROFILE(2, P(0, -LF_SECOND_TAIL, 4), P(760, 0, 4));
// Diamond: 10 px wide at its widest, over the outer 28 % of the hand.
static const LfOutlineDef s_second_diamond = PROFILE(3, P(720, 0, 0), P(850, 0, 20), P(1000, 0, 0));
// Set-back disc: centered at 80 % of the hand's length, LF_SECOND_DISC px across; the needle runs on
// past it.
#define LF_SECOND_DISC_AT 800

// The width setting: the body's widest part, in thousandths of medium. The frame's thickness and
// the narrow root of a tapered hand stay the same, so a wider hand is not a heavier line.
static const int16_t s_width_permille[LF_WIDTH_COUNT] = {750, 1000, 1330};
#define LF_FRAME_PX 2

static int32_t prv_abs(int32_t v) { return v < 0 ? -v : v; }

// Rounded division by a positive divisor.
static int32_t prv_div(int64_t num, int64_t den) {
  return (int32_t)(num >= 0 ? (num + den / 2) / den : -((-num + den / 2) / den));
}

typedef struct {
  LfPoint pivot;
  int32_t sin_v, cos_v;
  int16_t length;
} LfFrame;

// Position along the hand, in half pixels.
static int32_t prv_u2(const LfFrame *f, LfAlong a) {
  return prv_div(2 * (int64_t)a.permille * f->length, 1000) + 2 * a.px;
}

// Screen point for (u2, v2) in half pixels: u along the hand, v to its right.
static LfPoint prv_point(const LfFrame *f, int32_t u2, int32_t v2) {
  const int64_t r2 = 2 * (int64_t)LF_TRIG_RATIO;
  LfPoint p = {
    .x = (int16_t)(f->pivot.x + prv_div((int64_t)u2 * f->sin_v + (int64_t)v2 * f->cos_v, r2)),
    .y = (int16_t)(f->pivot.y + prv_div(-(int64_t)u2 * f->cos_v + (int64_t)v2 * f->sin_v, r2)),
  };
  return p;
}

// One side of a symmetric outline, in half pixels: tail on the axis, along the edge, tip on the axis.
#define LF_SIDE_MAX 8
typedef struct {
  int32_t u[LF_SIDE_MAX], v[LF_SIDE_MAX];
  int n;
} LfSide;

static void prv_side_add(LfSide *s, int32_t u, int32_t v) {
  if (s->n > 0 && s->u[s->n - 1] == u && s->v[s->n - 1] == v) {
    return;
  }
  if (s->n < LF_SIDE_MAX) {
    s->u[s->n] = u;
    s->v[s->n] = v;
    s->n++;
  }
}

// A capsule from a to b (its ends, half pixels) of half-width r: round ends as quarter circles of
// two segments each (cos/sin of 0, 45 and 90 degrees).
static void prv_capsule_side(int32_t a, int32_t b, int32_t r, LfSide *s) {
  s->n = 0;
  if (r < 1) {
    r = 1;
  }
  int32_t ca = a + r, cb = b - r;
  if (cb < ca) {
    ca = cb = (a + b) / 2;
  }
  const int32_t k = prv_div((int64_t)r * 707, 1000);
  prv_side_add(s, ca - r, 0);
  prv_side_add(s, ca - k, k);
  prv_side_add(s, ca, r);
  prv_side_add(s, cb, r);
  prv_side_add(s, cb + k, k);
  prv_side_add(s, cb + r, 0);
}

// The outer side of an outline, its widest part at a width scale (thousandths).
static void prv_outer_side(const LfFrame *f, const LfOutlineDef *d, int32_t scale, LfSide *s) {
  if (d->type == PART_CAPSULE) {
    prv_capsule_side(prv_u2(f, d->u0), prv_u2(f, d->u1), prv_div((int64_t)d->w2 * scale, 2000), s);
    return;
  }
  s->n = 0;
  int8_t widest = 0;
  for (int i = 0; i < d->count; i++) {
    widest = d->profile[i].w2 > widest ? d->profile[i].w2 : widest;
  }
  for (int i = 0; i < d->count; i++) {
    const int32_t u = prv_u2(f, d->profile[i].u);
    const int8_t w2 = d->profile[i].w2;
    const int32_t v = prv_div((int64_t)w2 * (w2 == widest ? scale : 1000), 2000);
    if (i == 0 && v > 0) {
      prv_side_add(s, u, 0);
    }
    prv_side_add(s, u, v);
    if (i == d->count - 1 && v > 0) {
      prv_side_add(s, u, 0);
    }
  }
}

// The window inside an outline, between u_lo and u_hi along the hand (half pixels). Its sides
// follow the outline's edges, inset by `t` measured square to each edge; at u_lo and u_hi it
// ends straight across, or (round windows) in half circles inside that range. A window that
// reaches a pointed tip ends in its own point. Returns false if no window fits.
static bool prv_window_side(const LfFrame *f, const LfOutlineDef *d, bool round, int32_t scale, int32_t t,
                            int32_t u_lo, int32_t u_hi, LfSide *s) {
  LfSide outer;
  prv_outer_side(f, d, scale, &outer);
  if (d->type == PART_CAPSULE) {
    const int32_t r = prv_div((int64_t)d->w2 * scale, 2000) - t;
    const int32_t a = u_lo > outer.u[0] + t ? u_lo : outer.u[0] + t;
    const int32_t b = u_hi < outer.u[outer.n - 1] - t ? u_hi : outer.u[outer.n - 1] - t;
    if (r < 2 || b - a < 2 * r) {
      return false;
    }
    if (round) {
      prv_capsule_side(a, b, r, s);
    } else {
      s->n = 0;
      prv_side_add(s, a, 0);
      prv_side_add(s, a, r);
      prv_side_add(s, b, r);
      prv_side_add(s, b, 0);
    }
    return true;
  }
  // The profile's edges, as lines v = v0 + (v1 - v0) (u - u0) / (u1 - u0), each moved in by t
  // square to itself: by t * length / (u1 - u0) across. Vertical edges bound u instead.
  int32_t lo = outer.u[0] + t, hi = outer.u[outer.n - 1];
  const bool pointed = outer.v[outer.n - 2] == 0 || outer.u[outer.n - 2] != hi;
  if (!pointed) {
    hi -= t;                          // a square tip
  }
  if (u_lo > lo) {
    lo = u_lo;
  }
  if (u_hi < hi) {
    hi = u_hi;
  }
  if (hi - lo < 4) {
    return false;
  }
  // Half-width of the window at u: the least of the inset edge lines there.
  #define LF_INSET_AT(u_, out_)                                                                    \
    do {                                                                                           \
      int64_t best_ = INT32_MAX;                                                                   \
      for (int e_ = 0; e_ + 1 < outer.n; e_++) {                                                   \
        const int64_t du_ = outer.u[e_ + 1] - outer.u[e_], dv_ = outer.v[e_ + 1] - outer.v[e_];    \
        if (du_ <= 0) continue;                                                                    \
        int64_t len_ = 0;                                                                          \
        while ((len_ + 1) * (len_ + 1) <= du_ * du_ + dv_ * dv_) len_++;                           \
        const int64_t v_ = outer.v[e_] + prv_div(dv_ * ((u_) - outer.u[e_]) - (int64_t)t * len_, du_); \
        if (v_ < best_) best_ = v_;                                                                \
      }                                                                                            \
      (out_) = (int32_t)best_;                                                                     \
    } while (0)
  int32_t samples[LF_SIDE_MAX], count = 0;
  samples[count++] = lo;
  for (int i = 1; i + 1 < outer.n && count < LF_SIDE_MAX - 2; i++) {
    if (outer.u[i] > lo && outer.u[i] < hi) {
      samples[count++] = outer.u[i];
    }
  }
  samples[count++] = hi;
  s->n = 0;
  prv_side_add(s, lo, 0);
  int32_t widest = 0, prev_u = lo, prev_v = 0;
  for (int i = 0; i < count; i++) {
    int32_t v;
    LF_INSET_AT(samples[i], v);
    if (v <= 0) {
      if (i > 0 && prev_v > 0) {      // the window closes to a point between samples
        const int32_t u0 = prev_u + prv_div((int64_t)(samples[i] - prev_u) * prev_v, prev_v - v);
        prv_side_add(s, u0, 0);
        return widest >= 2;
      }
      v = 0;
    }
    if (v > widest) {
      widest = v;
    }
    prv_side_add(s, samples[i], v);
    prev_u = samples[i];
    prev_v = v;
  }
  #undef LF_INSET_AT
  prv_side_add(s, hi, 0);
  return widest >= 2;
}

static void prv_add(LfHandPart *part, LfPoint p) {
  if (part->count < LF_HAND_MAX_POINTS) {
    part->points[part->count++] = p;
  }
}

// The whole outline: down the left side (v negative), back up the right.
static void prv_full(const LfFrame *f, const LfSide *s, LfHandPart *out) {
  out->count = 0;
  for (int i = 0; i < s->n; i++) {
    prv_add(out, prv_point(f, s->u[i], -s->v[i]));
  }
  for (int i = s->n - 1; i >= 0; i--) {
    if (s->v[i] != 0) {
      prv_add(out, prv_point(f, s->u[i], s->v[i]));
    }
  }
}

// One half of a frame (sign -1: left of the axis, +1: right): out along the outer edge, back
// along the window's edge. The outer edge's points on the axis lean a pixel into the other half,
// so the halves overlap where the frame is solid; the window's stay on the axis, so its edges
// never cross over. At a sharp tip leaning halves would cross and stick out as two ears: there
// they meet on the axis, and lean only from the tip down to the window.
static void prv_half_frame(const LfFrame *f, const LfSide *outer, const LfSide *window, int sign,
                           bool round_tip, LfHandPart *out) {
  out->count = 0;
  const int tip = outer->n - 1;
  const bool sharp = outer->u[tip - 1] != outer->u[tip] && !round_tip;
  for (int i = 0; i <= tip; i++) {
    const int32_t on_axis = i == tip && sharp ? 0 : -sign * 2;
    prv_add(out, prv_point(f, outer->u[i], outer->v[i] ? sign * outer->v[i] : on_axis));
  }
  if (sharp) {
    prv_add(out, prv_point(f, window->u[window->n - 1], -sign * 2));
  }
  for (int i = window->n - 1; i >= 0; i--) {
    prv_add(out, prv_point(f, window->u[i], sign * window->v[i]));
  }
}

static LfHandPart *prv_part(LfHand *h, uint8_t fill) {
  LfHandPart *p = &h->parts[h->count++];
  p->count = 0;
  p->fill = fill;
  p->stroke = 1;
  return p;
}

static void prv_halo(LfHand *h, const LfFrame *f, const LfSide *s) {
  if (h->halo_count < LF_HAND_MAX_HALOS) {
    LfHandPart *p = &h->halos[h->halo_count++];
    prv_full(f, s, p);
    p->fill = LF_PAINT_NONE;
    p->stroke = 0;
  }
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
  if ((unsigned)fill >= LF_FILL_COUNT) {
    fill = LF_FILL_SOLID;
  }
  if ((unsigned)width >= LF_WIDTH_COUNT) {
    width = LF_WIDTH_MEDIUM;
  }
  const LfHandDef *def = &s_hands[shape][kind == LF_HAND_HOUR ? 0 : 1];
  const LfFrame f = {pivot, sin_v, cos_v, length};
  out->count = 0;
  out->halo_count = 0;
  LfSide side;

  for (int i = 0; i < def->stem_count; i++) {     // stems: solid, under the body
    prv_outer_side(&f, &def->stems[i], 1000, &side);
    prv_full(&f, &side, prv_part(out, LF_PAINT_HAND));
    prv_halo(out, &f, &side);
  }

  const int32_t scale = s_width_permille[width];
  LfSide outer, window;
  prv_outer_side(&f, &def->body, scale, &outer);
  prv_halo(out, &f, &outer);
  const int32_t t = 2 * LF_FRAME_PX;
  // A solid hand's "window" is all of it, inside the frame; hollow and lume windows span the
  // range set in percent of the hand's length, from the pivot out.
  int32_t u_lo = -2 * (int32_t)length, u_hi = 4 * (int32_t)length;
  if (fill != LF_FILL_SOLID) {
    if (window_end > 100) {
      window_end = 100;
    }
    if (window_start >= window_end) {
      window_start = window_end > 5 ? window_end - 5 : 0;
    }
    u_lo = prv_div(2 * (int64_t)length * window_start, 100);
    u_hi = prv_div(2 * (int64_t)length * window_end, 100);
  }
  const bool has_window = prv_window_side(&f, &def->body, def->round_window, scale, t, u_lo, u_hi, &window);
  if (fill == LF_FILL_HOLLOW && has_window) {
    const bool round_tip = def->body.type == PART_CAPSULE;
    prv_half_frame(&f, &outer, &window, -1, round_tip, prv_part(out, LF_PAINT_OUTLINE));
    prv_half_frame(&f, &outer, &window, 1, round_tip, prv_part(out, LF_PAINT_OUTLINE));
    return;
  }
  prv_full(&f, &outer, prv_part(out, LF_PAINT_OUTLINE));
  if (has_window && fill != LF_FILL_HOLLOW) {
    prv_full(&f, &window, prv_part(out, fill == LF_FILL_LUME ? LF_PAINT_LUME : LF_PAINT_HAND));
  }
}

// A disc `diameter` px across centered `at` (half pixels) along the hand: a 16-sided polygon, as
// round as a polygon this size can look (capsule ends use 8 sides, which shows at this size).
static void prv_disc(const LfFrame *f, int32_t at, int32_t diameter, LfHandPart *out) {
  static const int16_t k_cos[16] = {1000, 924, 707, 383, 0, -383, -707, -924,
                                    -1000, -924, -707, -383, 0, 383, 707, 924};
  out->count = 0;
  for (int i = 0; i < 16; i++) {
    const int32_t u = at + prv_div((int64_t)diameter * k_cos[i], 1000);           // r in half px
    const int32_t v = prv_div((int64_t)diameter * k_cos[(i + 12) % 16], 1000);    // sin = cos(-90)
    prv_add(out, prv_point(f, u, v));
  }
}

void lf_second_build(LfSecondStyle style, LfPoint pivot, int32_t sin_v, int32_t cos_v, int16_t length,
                     LfHand *out) {
  out->count = 0;
  out->halo_count = 0;
  if (style == LF_SECOND_OFF || (unsigned)style >= LF_SECOND_COUNT) {
    return;
  }
  const LfFrame f = {pivot, sin_v, cos_v, length};
  LfSide side;
  // The diamond takes the tip, so the needle stops inside it.
  prv_outer_side(&f, style == LF_SECOND_DIAMOND ? &s_second_shaft_short : &s_second_shaft, 1000, &side);
  LfHandPart *shaft = prv_part(out, LF_PAINT_HAND);
  prv_full(&f, &side, shaft);
  shaft->stroke = 2;              // a needle this narrow is drawn as a solid 2 px line
  prv_halo(out, &f, &side);
  if (style == LF_SECOND_DIAMOND) {
    prv_outer_side(&f, &s_second_diamond, 1000, &side);
    prv_full(&f, &side, prv_part(out, LF_PAINT_HAND));
    prv_halo(out, &f, &side);
  } else if (style == LF_SECOND_CIRCLE) {
    const int32_t at = prv_u2(&f, (LfAlong){LF_SECOND_DISC_AT, 0});
    prv_disc(&f, at, LF_SECOND_DISC, prv_part(out, LF_PAINT_HAND));
    if (out->halo_count < LF_HAND_MAX_HALOS) {
      LfHandPart *halo = &out->halos[out->halo_count++];
      prv_disc(&f, at, LF_SECOND_DISC, halo);
      halo->fill = LF_PAINT_NONE;
      halo->stroke = 0;
    }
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
