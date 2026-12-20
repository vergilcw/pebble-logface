#include "hands.h"

// Hands are described along their own axis: u runs from the pivot to the tip and v across it.
// Positions along the hand are a fraction of its length plus a pixel offset, so one description
// serves every length; widths are fixed in pixels. Everything is kept in half pixels until the
// final rounding, so odd widths stay centred on the hand's axis.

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
  uint8_t stroke;     // 0: filled
  uint8_t role;
  LfAlong u0, u1;     // capsule extent
  int8_t w2;          // capsule width, in half pixels
  uint8_t count;      // PART_PROFILE: one side, from tail to tip, mirrored onto the other side
  LfProfilePoint profile[4];
} LfPartDef;

typedef struct {
  uint8_t count;
  LfPartDef parts[LF_HAND_MAX_PARTS];
} LfHandDef;

#define AT(pm, px) {(pm), (px)}
#define CAPSULE(u0, u1, width, stroke, role) {PART_CAPSULE, (stroke), (role), u0, u1, 2 * (width), 0, {{AT(0, 0), 0}}}
#define PROFILE(role, n, ...) {PART_PROFILE, 0, (role), AT(0, 0), AT(0, 0), 0, (n), {__VA_ARGS__}}
#define P(pm, px, width2) {AT(pm, px), (width2)}   // width2: full width in half pixels

// [style][kind]. Widths are full widths in pixels (P: in half pixels, so 9 is 4.5 px).
static const LfHandDef s_hands[LF_HANDS_STYLE_COUNT][2] = {
  [LF_HANDS_STANDARD] = {
    {1, {CAPSULE(AT(0, -3), AT(1000, 0), 7, 0, LF_ROLE_HAND)}},
    {1, {CAPSULE(AT(0, -3), AT(1000, 0), 7, 0, LF_ROLE_HAND)}},
  },
  [LF_HANDS_OUTLINE] = {
    {2, {CAPSULE(AT(0, -2), AT(300, 3), 3, 0, LF_ROLE_HAND),
         CAPSULE(AT(300, 0), AT(1000, -1), 12, 3, LF_ROLE_HAND)}},
    {3, {CAPSULE(AT(0, -2), AT(260, 0), 3, 0, LF_ROLE_HAND),
         PROFILE(LF_ROLE_HAND, 2, P(200, 0, 6), P(340, 0, 18)),
         CAPSULE(AT(300, 0), AT(1000, 0), 9, 0, LF_ROLE_HAND)}},
  },
  [LF_HANDS_SWORD] = {
    {1, {PROFILE(LF_ROLE_HAND, 3, P(0, -6, 10), P(720, 0, 22), P(1000, 0, 0))}},
    {1, {PROFILE(LF_ROLE_HAND, 3, P(0, -6, 8), P(800, 0, 16), P(1000, 0, 0))}},
  },
  [LF_HANDS_SYRINGE] = {
    {3, {CAPSULE(AT(0, -2), AT(450, 0), 3, 0, LF_ROLE_HAND),
         PROFILE(LF_ROLE_HAND, 4, P(400, 0, 0), P(520, 0, 18), P(780, 0, 18), P(860, 0, 0)),
         CAPSULE(AT(800, 0), AT(1000, 0), 2, 0, LF_ROLE_HAND)}},
    {3, {CAPSULE(AT(0, -2), AT(560, 0), 3, 0, LF_ROLE_HAND),
         PROFILE(LF_ROLE_HAND, 4, P(520, 0, 0), P(620, 0, 14), P(840, 0, 14), P(900, 0, 0)),
         CAPSULE(AT(860, 0), AT(1000, 0), 2, 0, LF_ROLE_HAND)}},
  },
  [LF_HANDS_ARROW] = {
    {2, {CAPSULE(AT(0, -2), AT(600, 0), 3, 0, LF_ROLE_HAND),
         PROFILE(LF_ROLE_HAND, 2, P(550, 0, 30), P(1000, 0, 0))}},
    {2, {CAPSULE(AT(0, -2), AT(780, 0), 3, 0, LF_ROLE_HAND),
         PROFILE(LF_ROLE_HAND, 2, P(740, 0, 22), P(1000, 0, 0))}},
  },
  [LF_HANDS_BATON] = {
    {2, {PROFILE(LF_ROLE_HAND, 2, P(0, -4, 22), P(1000, 0, 22)),
         PROFILE(LF_ROLE_LUME, 2, P(300, 0, 6), P(1000, -4, 6))}},
    {2, {PROFILE(LF_ROLE_HAND, 2, P(0, -4, 18), P(1000, 0, 18)),
         PROFILE(LF_ROLE_LUME, 2, P(250, 0, 6), P(1000, -4, 6))}},
  },
  [LF_HANDS_ALPHA] = {
    {1, {PROFILE(LF_ROLE_HAND, 3, P(0, -4, 6), P(450, 0, 24), P(1000, 0, 0))}},
    {1, {PROFILE(LF_ROLE_HAND, 3, P(0, -4, 6), P(500, 0, 18), P(1000, 0, 0))}},
  },
};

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

static void prv_add(LfHandPart *part, LfPoint p) {
  if (part->count < LF_HAND_MAX_POINTS) {
    part->points[part->count++] = p;
  }
}

// Round ends as half circles of four segments each: cos/sin of 0, 45 and 90 degrees in 1/1000.
static void prv_capsule(const LfFrame *f, const LfPartDef *d, LfHandPart *out) {
  static const int16_t k_cos[5] = {0, 707, 1000, 707, 0};
  static const int16_t k_sin[5] = {-1000, -707, 0, 707, 1000};
  const int32_t r = d->w2 / 2;                       // radius in half pixels
  int32_t a = prv_u2(f, d->u0) + r, b = prv_u2(f, d->u1) - r;
  if (b < a) {
    b = a;
  }
  for (int i = 0; i < 5; i++) {      // tip end, from the left side round to the right
    prv_add(out, prv_point(f, b + prv_div((int64_t)r * k_cos[i], 1000), prv_div((int64_t)r * k_sin[i], 1000)));
  }
  for (int i = 0; i < 5; i++) {      // pivot end, back round to the left side
    prv_add(out, prv_point(f, a - prv_div((int64_t)r * k_cos[i], 1000), -prv_div((int64_t)r * k_sin[i], 1000)));
  }
}

static void prv_profile(const LfFrame *f, const LfPartDef *d, LfHandPart *out) {
  for (int i = 0; i < d->count; i++) {               // left side, tail to tip
    const LfProfilePoint *p = &d->profile[i];
    prv_add(out, prv_point(f, prv_u2(f, p->u), -p->w2 / 2 - (p->w2 & 1)));
  }
  for (int i = d->count - 1; i >= 0; i--) {          // right side, tip to tail
    const LfProfilePoint *p = &d->profile[i];
    if (p->w2 == 0) {
      continue;                                       // a point on the axis is shared by both sides
    }
    prv_add(out, prv_point(f, prv_u2(f, p->u), p->w2 / 2));
  }
}

void lf_hand_build(LfHandStyle style, LfHandKind kind, LfPoint pivot, int32_t sin_v, int32_t cos_v,
                   int16_t length, LfHand *out) {
  if ((unsigned)style >= LF_HANDS_STYLE_COUNT) {
    style = LF_HANDS_STANDARD;
  }
  const LfHandDef *def = &s_hands[style][kind == LF_HAND_HOUR ? 0 : 1];
  const LfFrame f = {pivot, sin_v, cos_v, length};
  out->count = 0;
  for (int i = 0; i < def->count && i < LF_HAND_MAX_PARTS; i++) {
    const LfPartDef *d = &def->parts[i];
    LfHandPart *part = &out->parts[out->count++];
    part->count = 0;
    part->stroke = d->stroke;
    part->role = d->role;
    if (d->type == PART_CAPSULE) {
      prv_capsule(&f, d, part);
    } else {
      prv_profile(&f, d, part);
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
