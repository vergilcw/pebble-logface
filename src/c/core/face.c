#include "face.h"
#include "clock_math.h"

#define LF_HALO_WIDTH 3     // centred on the hand's edge: about a pixel shows outside it
#define LF_HAND_GAP 3       // pixels between the minute hand's tip and the numerals
#define LF_PIN_RADIUS 6

// Dial style, per screen shape (requirements §5).
typedef struct {
  bool hour_markers;
  bool minute_ticks;
  int16_t edge_margin;    // gap between the screen edge and the ticks' outer ends; a negative
                          // margin runs them off the edge, so the screen clips them flat
  int16_t tick_length;
  int16_t marker_length;
  uint8_t marker_width;
} LfDialStyle;

static const LfDialStyle s_round_style = {
  .hour_markers = true, .minute_ticks = true,
  .edge_margin = -3, .tick_length = 8, .marker_length = 12, .marker_width = 5,
};
static const LfDialStyle s_rect_style = {
  .hour_markers = false, .minute_ticks = false,
  .edge_margin = 2, .tick_length = 6, .marker_length = 12, .marker_width = 4,
};

static const LfDialStyle *prv_style(const LfScreen *screen) {
  return screen->round ? &s_round_style : &s_rect_style;
}

static LfPoint prv_center(const LfScreen *screen) {
  return (LfPoint){screen->w / 2, screen->h / 2};
}

static int32_t prv_clock_angle(int index, int divisions) {
  return LF_ANGLE_MAX * index / divisions;
}

// Point on the dial's outer edge (circle or rectangle) pulled in by `inset` pixels.
static LfPoint prv_edge_point(const LfScreen *screen, int32_t angle, int16_t inset) {
  const LfPoint center = prv_center(screen);
  const int32_t s = screen->sin_fn(angle), c = screen->cos_fn(angle);
  if (screen->round) {
    return lf_ray_circle_point(center, screen->w / 2 - inset, s, c);
  }
  return lf_ray_rect_point(center, screen->w / 2 - inset, screen->h / 2 - inset, s, c);
}

void lf_face_layout(const LfScreen *screen, const LfSettings *settings, const LfGlyphInk digits[10],
                    LfFaceLayout *out) {
  const LfDialStyle *style = prv_style(screen);
  const LfPoint center = prv_center(screen);
  // Numerals sit inside the ticks and markers when those are shown.
  int16_t inset = style->edge_margin;
  if (style->hour_markers) {
    inset += style->marker_length + 6;
  } else if (style->minute_ticks) {
    inset += style->tick_length + 3;
  }

  for (int hour = 1; hour <= 12; hour++) {
    const int i = hour - 1;
    char *text = out->text[i];
    if (hour < 10) {
      text[0] = (char)('0' + hour);
      text[1] = '\0';
    } else {
      text[0] = '1';
      text[1] = (char)('0' + hour - 10);
      text[2] = '\0';
    }
    LfNumeralInk *ink = &out->ink[i];
    lf_numeral_ink(text, digits, ink);
    // Lay out the visible ink, not the text box, so numerals sit evenly against the edges.
    const int16_t hw = ink->width / 2, hh = ink->height / 2;
    const int32_t angle = prv_clock_angle(hour, 12);
    const int32_t s = screen->sin_fn(angle), c = screen->cos_fn(angle);
    const LfPoint p = screen->round
        ? lf_round_numeral_center(center, screen->w / 2, inset, hw, hh, s, c)
        : lf_rect_numeral_center(center, screen->w / 2, screen->h / 2, inset, hw, hh, s, c);
    out->origin[i] = (LfPoint){p.x - hw, p.y - hh};
  }

  // The hands stay clear of the numerals; without numerals, of the ticks and markers.
  LfRect boxes[12];
  const int count = settings->numerals ? 12 : 0;
  for (int i = 0; i < count; i++) {
    boxes[i] = (LfRect){out->origin[i].x, out->origin[i].y, out->ink[i].width, out->ink[i].height};
  }
  out->round_reach = 0;
  out->clear_hw = out->clear_hh = 0;
  if (screen->round) {
    out->round_reach = lf_round_hand_reach(center, boxes, count, screen->w / 2 - inset, LF_HAND_GAP);
  } else {
    lf_rect_hand_clearance(center, boxes, count, screen->w / 2 - inset, screen->h / 2 - inset,
                           LF_HAND_GAP, &out->clear_hw, &out->clear_hh);
  }
}

// --- Building the list. Ops past the list's room are dropped rather than overrun it.

typedef struct {
  const LfScreen *screen;
  const LfSettings *settings;
  LfThemeId theme;
  LfDisplayList *list;
} LfBuild;

static uint8_t prv_color(const LfBuild *b, LfElement element) {
  return lf_settings_color(b->settings, b->theme, element);
}

static LfOp *prv_op(LfBuild *b, LfOpKind kind, uint8_t color, uint8_t width, int count) {
  LfDisplayList *l = b->list;
  if (l->op_count >= LF_FACE_MAX_OPS || l->point_count + count > LF_FACE_MAX_POINTS) {
    return 0;
  }
  LfOp *op = &l->ops[l->op_count++];
  *op = (LfOp){.kind = kind, .color = color, .width = width, .count = (uint8_t)count,
               .first = l->point_count, .value = 0};
  l->point_count += count;
  return op;
}

static LfPoint *prv_points(LfBuild *b, const LfOp *op) {
  return &b->list->points[op->first];
}

static void prv_rect(LfBuild *b, uint8_t color, LfPoint at, LfPoint size) {
  LfOp *op = prv_op(b, LF_OP_RECT, color, 0, 2);
  if (op) {
    prv_points(b, op)[0] = at;
    prv_points(b, op)[1] = size;
  }
}

static void prv_line(LfBuild *b, uint8_t color, uint8_t width, LfPoint from, LfPoint to) {
  LfOp *op = prv_op(b, LF_OP_LINE, color, width, 2);
  if (op) {
    prv_points(b, op)[0] = from;
    prv_points(b, op)[1] = to;
  }
}

static void prv_circle(LfBuild *b, uint8_t color, LfPoint center, int16_t radius) {
  LfOp *op = prv_op(b, LF_OP_CIRCLE, color, 0, 1);
  if (op) {
    prv_points(b, op)[0] = center;
    op->value = radius;
  }
}

// A polygon (fill) or its closed outline (stroke): the points are stored once per op.
static void prv_shape(LfBuild *b, LfOpKind kind, uint8_t color, uint8_t width, const LfHandPart *part) {
  LfOp *op = prv_op(b, kind, color, width, part->count);
  if (op) {
    for (int j = 0; j < part->count; j++) {
      prv_points(b, op)[j] = part->points[j];
    }
  }
}

static void prv_ticks(LfBuild *b) {
  const LfDialStyle *style = prv_style(b->screen);
  const uint8_t tick_color = prv_color(b, LF_EL_TICKS);
  for (int minute = 0; minute < 60; minute++) {
    const bool on_hour = minute % 5 == 0;
    if ((on_hour && style->hour_markers) || !style->minute_ticks) {
      continue;  // hours are drawn as markers
    }
    const int32_t angle = prv_clock_angle(minute, 60);
    prv_line(b, tick_color, on_hour ? 3 : 1, prv_edge_point(b->screen, angle, style->edge_margin),
             prv_edge_point(b->screen, angle, style->edge_margin + style->tick_length));
  }
  if (style->hour_markers) {
    const uint8_t marker_color = prv_color(b, LF_EL_MARKERS);
    for (int hour = 0; hour < 12; hour++) {
      const int32_t angle = prv_clock_angle(hour, 12);
      prv_line(b, marker_color, style->marker_width, prv_edge_point(b->screen, angle, style->edge_margin),
               prv_edge_point(b->screen, angle, style->edge_margin + style->marker_length));
    }
  }
}

// Each digit is its own op, so that LogFace, not the font, sets the spacing inside 10, 11, 12.
static void prv_numerals(LfBuild *b, const LfGlyphInk digits[10], const LfFaceLayout *layout) {
  const uint8_t color = prv_color(b, LF_EL_NUMERALS);
  for (int i = 0; i < 12; i++) {
    const LfNumeralInk *ink = &layout->ink[i];
    for (int d = 0; d < ink->count; d++) {
      const int digit = layout->text[i][d] - '0';
      const LfGlyphInk *g = &digits[digit];
      LfOp *op = prv_op(b, LF_OP_DIGIT, color, 0, 2);
      if (op) {
        op->value = (int16_t)digit;
        prv_points(b, op)[0] = (LfPoint){layout->origin[i].x + ink->pen_x[d], layout->origin[i].y - ink->top};
        prv_points(b, op)[1] = (LfPoint){g->advance + g->width + 4, ink->top + ink->height + 12};
      }
    }
  }
}

// --- Complications.

static void prv_build_hand(const LfScreen *screen, const LfSettings *st, const LfFaceLayout *layout,
                           LfHandKind kind, int32_t angle, LfHand *hand);

static int prv_chars(const char *text) {
  int n = 0;
  for (; *text; text++) {
    n += ((unsigned char)*text & 0xC0) != 0x80;   // UTF-8: count the first byte of each character
  }
  return n;
}

// A slot's ink at home, with two pixels' margin around it: capitals and digits, centred on the
// slot's home point. Hand avoidance looks at this, not at the font's taller text box.
#define LF_COMP_MARGIN 2
#define LF_COMP_PIN_GAP 6       // clear space around the center pin
static LfRect prv_slot_ink(const LfScreen *screen, const LfFaceLayout *layout, const LfComplications *comps,
                           LfSlot slot) {
  const LfPoint center = prv_center(screen);
  // How far the slot's numeral's inner edge is from the center: 12, 3, 6 or 9.
  static const int8_t numeral[LF_SLOT_COUNT] = {11, 2, 5, 8};
  const int i = numeral[slot];
  int16_t outer;
  if (layout->ink[i].width > 0) {
    const LfPoint o = layout->origin[i];
    switch (slot) {
      case LF_SLOT_TOP: outer = (int16_t)(center.y - (o.y + layout->ink[i].height)); break;
      case LF_SLOT_BOTTOM: outer = (int16_t)(o.y - center.y); break;
      case LF_SLOT_LEFT: outer = (int16_t)(center.x - (o.x + layout->ink[i].width)); break;
      default: outer = (int16_t)(o.x - center.x); break;
    }
  } else {
    outer = screen->round ? layout->round_reach
                          : (slot == LF_SLOT_TOP || slot == LF_SLOT_BOTTOM ? layout->clear_hh : layout->clear_hw);
  }
  const LfPoint c = lf_slot_home(center, LF_PIN_RADIUS + LF_COMP_PIN_GAP, outer, slot);
  const int16_t w = comps->size[slot].x + 2 * LF_COMP_MARGIN, h = comps->ink_height + 2 * LF_COMP_MARGIN;
  return (LfRect){c.x - w / 2, c.y - h / 2, w, h};
}

void lf_face_place_complications(const LfScreen *screen, const LfSettings *settings,
                                 const LfFaceLayout *layout, int hour, int minute,
                                 LfComplications *comps) {
  static LfHand hands[2];
  prv_build_hand(screen, settings, layout, LF_HAND_HOUR, lf_hour_angle(hour, minute), &hands[0]);
  prv_build_hand(screen, settings, layout, LF_HAND_MINUTE, lf_minute_angle(minute, 0), &hands[1]);
  // The hands' outer outlines, hour then minute.
  static LfHandPart outlines[2 * LF_HAND_MAX_HALOS];
  int count = 0;
  for (int h = 0; h < 2; h++) {
    for (int i = 0; i < hands[h].halo_count; i++) {
      outlines[count++] = hands[h].halos[i];
    }
  }
  for (int slot = 0; slot < LF_SLOT_COUNT; slot++) {
    if (!comps->text[slot][0] || !lf_slot_moves((LfSlot)slot, prv_chars(comps->text[slot]))) {
      comps->offset[slot] = 0;
      continue;
    }
    comps->offset[slot] = lf_slot_offset((LfSlot)slot, prv_slot_ink(screen, layout, comps, (LfSlot)slot),
                                         outlines, count, comps->offset[slot]);
  }
}

static void prv_complications(LfBuild *b, const LfFaceLayout *layout, const LfComplications *comps) {
  const uint8_t color = prv_color(b, LF_EL_NUMERALS);
  for (int slot = 0; slot < LF_SLOT_COUNT; slot++) {
    if (!comps->text[slot][0]) {
      continue;
    }
    LfRect ink = prv_slot_ink(b->screen, layout, comps, (LfSlot)slot);
    if (slot == LF_SLOT_TOP || slot == LF_SLOT_BOTTOM) {
      ink.x += comps->offset[slot];
    } else {
      ink.y += comps->offset[slot];
    }
    // The font's text box around that ink.
    LfOp *op = prv_op(b, LF_OP_TEXT, color, 0, 2);
    if (op) {
      op->value = (int16_t)slot;
      prv_points(b, op)[0] = (LfPoint){ink.x + LF_COMP_MARGIN, ink.y + LF_COMP_MARGIN - comps->ink_top};
      prv_points(b, op)[1] = comps->size[slot];
    }
  }
}

// Quiet Time icon: a small crescent moon between the center and 9, under the hands.
static void prv_quiet_icon(LfBuild *b, const LfFaceLayout *layout) {
  const LfPoint center = prv_center(b->screen);
  const int16_t room = b->screen->round ? layout->round_reach : layout->clear_hw;
  const LfPoint p = {center.x - room / 2, center.y};
  prv_circle(b, prv_color(b, LF_EL_QUIET), p, 7);
  prv_circle(b, prv_color(b, LF_EL_DIAL), (LfPoint){p.x + 4, p.y - 3}, 6);
}

// Minute-hand reach along a direction; hour hands are a fixed fraction of it.
static int16_t prv_reach(const LfBuild *b, const LfFaceLayout *layout, int32_t s, int32_t c) {
  if (b->screen->round) {
    return layout->round_reach;
  }
  return lf_rect_hand_reach(layout->clear_hw, layout->clear_hh, s, c);
}

// A hand's parts: the halo first (the hand covers its inner half, leaving a narrow contrast line
// outside), then each part filled, with a soft edge stroke where strokes are anti-aliased.
static void prv_parts(LfBuild *b, const LfHand *hand, uint8_t color, uint8_t interior, bool antialias) {
  if (b->settings->halo) {
    const uint8_t contrast = prv_color(b, LF_EL_CONTRAST);
    for (int i = 0; i < hand->halo_count; i++) {
      prv_shape(b, LF_OP_OUTLINE, contrast, LF_HALO_WIDTH, &hand->halos[i]);
    }
  }
  for (int i = 0; i < hand->count; i++) {
    const LfHandPart *part = &hand->parts[i];
    const uint8_t paint = part->fill == LF_PAINT_LUME ? interior : color;
    prv_shape(b, LF_OP_POLYGON, paint, 0, part);
    // Without anti-aliasing the stroke would only leave stray pixels along the edge.
    if (part->stroke && antialias) {
      prv_shape(b, LF_OP_OUTLINE, paint, part->stroke, part);
    }
  }
}

// Builds an hour or minute hand at a clock angle.
static void prv_build_hand(const LfScreen *screen, const LfSettings *st, const LfFaceLayout *layout,
                           LfHandKind kind, int32_t angle, LfHand *hand) {
  const int32_t s = screen->sin_fn(angle), c = screen->cos_fn(angle);
  int16_t length = screen->round ? layout->round_reach : lf_rect_hand_reach(layout->clear_hw, layout->clear_hh, s, c);
  if (kind == LF_HAND_HOUR) {
    length = (int16_t)(length * LF_HOUR_REACH_PERMILLE / 1000);
  }
  const LfHandFill fill = (LfHandFill)(kind == LF_HAND_HOUR ? st->hour_fill : st->minute_fill);
  lf_hand_build_window((LfHandShape)st->hand_shape, kind, fill, (LfHandWidth)st->hand_width,
                       st->window_from, st->window_to, prv_center(screen), s, c, length, hand);
}

static void prv_hand(LfBuild *b, const LfFaceLayout *layout, LfHandKind kind, int32_t angle,
                     bool antialias) {
  static LfHand hand;   // large: kept off the small watch stack
  const bool hour = kind == LF_HAND_HOUR;
  prv_build_hand(b->screen, b->settings, layout, kind, angle, &hand);
  prv_parts(b, &hand, prv_color(b, hour ? LF_EL_HOUR : LF_EL_MINUTE),
            prv_color(b, hour ? LF_EL_HOUR_INTERIOR : LF_EL_MINUTE_INTERIOR), antialias);
}

static void prv_second(LfBuild *b, const LfFaceLayout *layout, int second, bool antialias) {
  static LfHand hand;
  const int32_t angle = LF_ANGLE_MAX * second / 60;
  const int32_t s = b->screen->sin_fn(angle), c = b->screen->cos_fn(angle);
  lf_second_build((LfSecondStyle)b->settings->seconds, prv_center(b->screen), s, c,
                  prv_reach(b, layout, s, c), &hand);
  const uint8_t color = prv_color(b, LF_EL_SECOND);
  prv_parts(b, &hand, color, color, antialias);
}

// Center pin: a fixed disc the hands run into, ringed in the contrast color. It is filled while
// the phone is connected and an open ring when not; the ring's inside is the dial color, so it
// reads as open even over the hands' roots. With a second hand it takes the second hand's color,
// as the hub the second hand turns on.
static void prv_pin(LfBuild *b, bool connected) {
  const LfPoint center = prv_center(b->screen);
  prv_circle(b, prv_color(b, LF_EL_CONTRAST), center, LF_PIN_RADIUS + 1);
  prv_circle(b, prv_color(b, b->settings->seconds ? LF_EL_SECOND : LF_EL_PIN), center, LF_PIN_RADIUS);
  if (!connected) {
    prv_circle(b, prv_color(b, LF_EL_DIAL), center, LF_PIN_RADIUS - 2);
  }
}

void lf_face_draw(const LfScreen *screen, const LfSettings *settings, LfThemeId theme,
                  const LfGlyphInk digits[10], const LfFaceLayout *layout, const LfFaceState *state,
                  const LfComplications *comps, LfDisplayList *out) {
  out->op_count = 0;
  out->point_count = 0;
  LfBuild b = {screen, settings, theme, out};

  prv_rect(&b, prv_color(&b, LF_EL_DIAL), (LfPoint){0, 0}, (LfPoint){screen->w, screen->h});
  prv_ticks(&b);
  if (settings->numerals) {
    prv_numerals(&b, digits, layout);
  }
  if (comps) {
    prv_complications(&b, layout, comps);
  }
  if (settings->quiet_icon && state->quiet) {
    prv_quiet_icon(&b, layout);
  }
  prv_hand(&b, layout, LF_HAND_HOUR, lf_hour_angle(state->hour, state->minute), state->antialias);
  prv_hand(&b, layout, LF_HAND_MINUTE, lf_minute_angle(state->minute, 0), state->antialias);
  if (settings->seconds) {
    prv_second(&b, layout, state->second, state->antialias);
  }
  prv_pin(&b, state->connected);
}
