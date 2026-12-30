#include "face.h"
#include "clock_math.h"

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

// The rectangular minute track: how far ticks reach in from the screen's edge, in pixels: short
// beside the numerals, normal length without them. Hour ticks are heavier.
#define LF_TRACK_SHORT 2
#define LF_TRACK_NORMAL 8
#define LF_TRACK_HOUR_WIDTH 3
#define LF_TRACK_INSET 6        // the numerals' distance from the edge, clear of the short ticks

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
  } else if (settings->track) {
    inset = LF_TRACK_INSET;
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

// Keeps a blade in the list; returns its index, or -1 without room.
static int prv_keep(LfBuild *b, const LfBlade *blade) {
  LfDisplayList *l = b->list;
  if (l->blade_count >= LF_FACE_MAX_BLADES) {
    return -1;
  }
  l->blades[l->blade_count] = *blade;
  return l->blade_count++;
}

static void prv_blade_op(LfBuild *b, LfOpKind kind, int index, uint8_t color, uint8_t inside) {
  LfOp *op = index < 0 ? 0 : prv_op(b, kind, color, b->settings->edges, 3);
  if (op) {
    const LfRect r = lf_blade_bounds(&b->list->blades[index], kind == LF_OP_HALO ? LF_HALO_PX : 0);
    op->value = (int16_t)index;
    prv_points(b, op)[0] = (LfPoint){r.x, r.y};
    prv_points(b, op)[1] = (LfPoint){r.w, r.h};
    prv_points(b, op)[2] = (LfPoint){inside, 0};
  }
}

static void prv_circle(LfBuild *b, uint8_t color, LfPoint center, int16_t radius) {
  const LfBlade disc = lf_disc(center, 2 * radius + 1);
  prv_blade_op(b, LF_OP_BLADE, prv_keep(b, &disc), color, 0);
}

// Point `depth` pixels in from a rectangular screen's edge along a clock direction; the same
// depth on all four sides (the screen's last column and row are one pixel nearer the center).
static LfPoint prv_track_point(const LfScreen *screen, int32_t angle, int depth) {
  const LfPoint center = prv_center(screen);
  LfPoint p = prv_edge_point(screen, angle, (int16_t)depth);
  p.x -= p.x > center.x;
  p.y -= p.y > center.y;
  return p;
}

// How far a tick leans from its side's upright: 0 hardly, 1 somewhat, 2 strongly, as towards the
// corners.
static int prv_slant(const LfScreen *screen, int32_t angle) {
  int32_t s = screen->sin_fn(angle), c = screen->cos_fn(angle);
  s = s < 0 ? -s : s;
  c = c < 0 ? -c : c;
  const bool on_side = (int64_t)s * screen->h > (int64_t)c * screen->w;
  const int32_t in = on_side ? s : c, along = on_side ? c : s;
  return (along * 10LL > in * 3LL) + (along * 10LL > in * 6LL);
}

// Whether a low battery has taken this minute's tick: `missing` of them, from 4 minutes before 12
// up to 12 itself.
static bool prv_tick_missing(int minute, int missing) {
  return (minute + 4) % 60 < missing;
}

// The minute track around a rectangular screen. The watch inks a 1 px line with one pixel per row
// whatever its slant, so near the corners it is thinner and mostly gray. To keep the visual weight
// of the upright ticks, slanted ones reach 1 px deeper and strongly slanted ones are two lines
// side by side. The 3 px hour ticks only need the depth.
static void prv_track(LfBuild *b, int missing) {
  const int depth = b->settings->numerals ? LF_TRACK_SHORT : LF_TRACK_NORMAL;
  const uint8_t color = prv_color(b, LF_EL_TICKS);
  const LfPoint center = prv_center(b->screen);
  for (int minute = 0; minute < 60; minute++) {
    if (prv_tick_missing(minute, missing)) {
      continue;
    }
    const int32_t angle = prv_clock_angle(minute, 60);
    const bool on_hour = minute % 5 == 0;
    const int slant = prv_slant(b->screen, angle);
    LfPoint from = prv_track_point(b->screen, angle, -2);
    LfPoint to = prv_track_point(b->screen, angle, depth + (slant > 0));
    prv_line(b, color, on_hour ? LF_TRACK_HOUR_WIDTH : 1, from, to);
    if (slant < 2 || on_hour) {
      continue;
    }
    // The second line lies along the edge from the first, on the side away from the corner.
    if (from.x < 0 || from.x >= b->screen->w) {
      const int step = from.y > center.y ? -1 : 1;
      from.y += step;
      to.y += step;
    } else {
      const int step = from.x > center.x ? -1 : 1;
      from.x += step;
      to.x += step;
    }
    prv_line(b, color, 1, from, to);
  }
}

static void prv_ticks(LfBuild *b, int missing) {
  const LfDialStyle *style = prv_style(b->screen);
  const uint8_t tick_color = prv_color(b, LF_EL_TICKS);
  if (!b->screen->round && b->settings->track) {
    prv_track(b, missing);
    return;
  }
  for (int minute = 0; minute < 60; minute++) {
    const bool on_hour = minute % 5 == 0;
    if ((on_hour && style->hour_markers) || !style->minute_ticks || prv_tick_missing(minute, missing)) {
      continue;  // hours are drawn as markers
    }
    const int32_t angle = prv_clock_angle(minute, 60);
    prv_line(b, tick_color, on_hour ? 3 : 1, prv_edge_point(b->screen, angle, style->edge_margin),
             prv_edge_point(b->screen, angle, style->edge_margin + style->tick_length));
  }
  if (style->hour_markers) {
    const uint8_t marker_color = prv_color(b, LF_EL_MARKERS);
    for (int hour = prv_tick_missing(0, missing) ? 1 : 0; hour < 12; hour++) {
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

// Texts and badges are placed by their ink with a margin around it: capitals and digits, not the
// font's taller text box. Hand avoidance looks at these boxes.
#define LF_COMP_MARGIN 2
#define LF_COMP_PIN_GAP 6       // clear space around the center pin
#define LF_ICON_GAP 2           // between an icon and its text
#define LF_BADGE_GAP 0          // between a text's box and its icons' box
#define LF_BADGE_SPACING 4      // between two icons in a row
#define LF_LINE_GAP 4            // between a stacked text's two lines

// The capitals and digits of Pebble's Gothic Bold 18, 24 and 28 within the font's text box
// (src/preview/text_glyphs.json).
typedef struct { int16_t top, height; } LfInk;
static LfInk prv_ink(const LfComplications *comps, int slot) {
  static const LfInk k_ink[LF_TEXT_COUNT] = {{7, 11}, {10, 14}, {10, 18}};
  return k_ink[comps->text_size[slot] < LF_TEXT_COUNT ? comps->text_size[slot] : LF_TEXT_SMALL];
}

static LfRect prv_union(LfRect a, LfRect b) {
  const int16_t x0 = a.x < b.x ? a.x : b.x, y0 = a.y < b.y ? a.y : b.y;
  const int16_t x1 = a.x + a.w > b.x + b.w ? a.x + a.w : b.x + b.w;
  const int16_t y1 = a.y + a.h > b.y + b.h ? a.y + a.h : b.y + b.h;
  return (LfRect){x0, y0, (int16_t)(x1 - x0), (int16_t)(y1 - y0)};
}

static LfRect prv_shift(LfSlot slot, LfRect box, int16_t offset) {
  if (slot == LF_SLOT_TOP || slot == LF_SLOT_BOTTOM) {
    box.x += offset;
  } else {
    box.y += offset;
  }
  return box;
}

// The slot's home point: on the axis through its numeral (12, 3, 6 or 9), midway between the
// center pin's surroundings and the numeral's inner edge.
static LfPoint prv_slot_home(const LfScreen *screen, const LfFaceLayout *layout, LfSlot slot) {
  const LfPoint center = prv_center(screen);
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
  return lf_slot_home(center, LF_PIN_RADIUS + LF_COMP_PIN_GAP, outer, slot);
}

// Width of a slot's line: its icon, then its text.
static int16_t prv_line_width(const LfComplications *comps, int slot) {
  const LfIconBitmap *icon = lf_icon((LfIcon)comps->icon[slot]);
  int16_t w = comps->text[slot][0] ? comps->size[slot].x : 0;
  if (comps->below[slot][0] && comps->below_size[slot].x > w) {
    w = comps->below_size[slot].x;
  }
  if (icon) {
    w = (int16_t)(w + icon->w + (w ? LF_ICON_GAP : 0));
  }
  return w;
}

// A slot's line (icon and text) at home, with its margin; empty (zero size, at home) if the slot
// has no text.
static LfRect prv_line_box(const LfScreen *screen, const LfFaceLayout *layout, const LfComplications *comps,
                           LfSlot slot) {
  const LfPoint c = prv_slot_home(screen, layout, slot);
  const int16_t lw = prv_line_width(comps, slot);
  if (!lw) {
    return (LfRect){c.x, c.y, 0, 0};
  }
  const int16_t w = lw + 2 * LF_COMP_MARGIN;
  const int16_t ink = prv_ink(comps, slot).height;
  const int16_t h = ink + 2 * LF_COMP_MARGIN + (comps->below[slot][0] ? ink + LF_LINE_GAP : 0);
  return (LfRect){c.x - w / 2, c.y - h / 2, w, h};
}

// The size of a slot's row of icons, or zero without any.
static LfPoint prv_badges(const LfComplications *comps, int slot) {
  LfPoint size = {0, 0};
  for (int i = 0; i < LF_BADGES; i++) {
    const LfIconBitmap *icon = lf_icon((LfIcon)comps->badge[slot][i]);
    if (icon) {
      size.x += icon->w + (size.x ? LF_BADGE_SPACING : 0);
      size.y = icon->h > size.y ? icon->h : size.y;
    }
  }
  return size;
}

// The icon row's box below a line (centred on it), or at the line's place if the line is empty.
static LfRect prv_badge_box(LfRect line, LfPoint size) {
  const int16_t w = size.x + 2 * LF_COMP_MARGIN, h = size.y + 2 * LF_COMP_MARGIN;
  const int16_t cx = line.x + line.w / 2;
  if (!line.w) {
    return (LfRect){cx - w / 2, line.y - h / 2, w, h};
  }
  return (LfRect){cx - w / 2, line.y + line.h + LF_BADGE_GAP, w, h};
}

void lf_face_place_complications(const LfScreen *screen, const LfSettings *settings,
                                 const LfFaceLayout *layout, int hour, int minute,
                                 LfComplications *comps) {
  static LfHand hands[2];
  prv_build_hand(screen, settings, layout, LF_HAND_HOUR, lf_hour_angle(hour, minute), &hands[0]);
  prv_build_hand(screen, settings, layout, LF_HAND_MINUTE, lf_minute_angle(minute, 0), &hands[1]);
  static LfBlade blades[2 * LF_HAND_MAX_BLADES];
  int count = 0;
  for (int h = 0; h < 2; h++) {
    for (int i = 0; i < hands[h].count; i++) {
      blades[count++] = hands[h].blades[i];
    }
  }
  for (int slot = 0; slot < LF_SLOT_COUNT; slot++) {
    const LfPoint badges = prv_badges(comps, slot);
    const LfRect line = prv_line_box(screen, layout, comps, (LfSlot)slot);
    const int chars = prv_chars(comps->text[slot]) + (comps->icon[slot] ? 1 : 0);
    int16_t offset = 0, badge_offset = 0;
    if (line.w && lf_slot_moves((LfSlot)slot, chars)) {
      // Text and icons move together.
      const LfRect unit = badges.x ? prv_union(line, prv_badge_box(line, badges)) : line;
      offset = lf_slot_offset((LfSlot)slot, unit, blades, count, comps->offset[slot]);
    } else if (badges.x && slot != LF_SLOT_BOTTOM) {
      // The text stays put (or there is none): the small icons move on their own to stay visible.
      badge_offset = lf_slot_offset((LfSlot)slot, prv_badge_box(line, badges), blades, count,
                                    comps->badge_offset[slot]);
    }
    comps->offset[slot] = offset;
    comps->badge_offset[slot] = badge_offset;
  }
}

// A palette color's brightness, 0-18, green counting most.
static int prv_brightness(uint8_t argb) {
  return 2 * ((argb >> 4) & 3) + 3 * ((argb >> 2) & 3) + (argb & 3);
}

// An icon's ink in `color`, and its filling (weather icons only) in the lighter or, for rough
// weather, the darker of the dial's and the ink's colors: on any theme a light cloud is fair and
// a dark one is not.
static void prv_icon(LfBuild *b, uint8_t color, LfIcon icon, bool rough, LfPoint at) {
  const uint8_t dial = prv_color(b, LF_EL_DIAL);
  const bool dial_lighter = prv_brightness(dial) > prv_brightness(color);
  const uint8_t light = dial_lighter ? dial : color, dark = dial_lighter ? color : dial;
  LfOp *op = prv_op(b, LF_OP_ICON, color, 0, 2);
  if (op) {
    op->value = (int16_t)icon;
    prv_points(b, op)[0] = at;
    prv_points(b, op)[1] = (LfPoint){rough ? dark : light, light};
  }
}

static void prv_complications(LfBuild *b, const LfFaceLayout *layout, const LfComplications *comps) {
  const uint8_t color = prv_color(b, LF_EL_NUMERALS);
  for (int slot = 0; slot < LF_SLOT_COUNT; slot++) {
    const LfRect line = prv_shift((LfSlot)slot, prv_line_box(b->screen, layout, comps, (LfSlot)slot),
                                  comps->offset[slot]);
    const LfInk ink = prv_ink(comps, slot);
    int16_t x = line.x + LF_COMP_MARGIN;
    const LfIconBitmap *icon = lf_icon((LfIcon)comps->icon[slot]);
    if (line.w && icon) {
      // Centred on the capitals.
      prv_icon(b, color, (LfIcon)comps->icon[slot], false,
               (LfPoint){x, line.y + LF_COMP_MARGIN + (ink.height - icon->h) / 2});
      x = (int16_t)(x + icon->w + LF_ICON_GAP);
    }
    // The font's text box around the ink of each line.
    for (int row = 0; row < 2; row++) {
      const LfPoint size = row ? comps->below_size[slot] : comps->size[slot];
      if (!line.w || !(row ? comps->below[slot][0] : comps->text[slot][0])) {
        continue;
      }
      LfOp *op = prv_op(b, LF_OP_TEXT, color, 0, 2);
      if (op) {
        op->value = (int16_t)(slot + row * LF_SLOT_COUNT);
        const int16_t left = comps->below[slot][0] ? line.x + (line.w - size.x) / 2 : x;
        prv_points(b, op)[0] = (LfPoint){left, line.y + LF_COMP_MARGIN - ink.top +
                                               row * (ink.height + LF_LINE_GAP)};
        prv_points(b, op)[1] = size;
      }
    }
    const LfPoint badges = prv_badges(comps, slot);
    const LfRect box = prv_shift((LfSlot)slot, prv_badge_box(line, badges), comps->badge_offset[slot]);
    x = box.x + LF_COMP_MARGIN;
    for (int i = 0; i < LF_BADGES; i++) {
      const LfIcon id = (LfIcon)comps->badge[slot][i];
      const LfIconBitmap *badge = lf_icon(id);
      if (badge) {
        const bool quiet = id == LF_ICON_QUIET_ZZ || id == LF_ICON_QUIET_MUTE;
        prv_icon(b, prv_color(b, quiet ? LF_EL_QUIET : LF_EL_NUMERALS), id, comps->rough_weather,
                 (LfPoint){x, box.y + LF_COMP_MARGIN + (badges.y - badge->h) / 2});
        x = (int16_t)(x + badge->w + LF_BADGE_SPACING);
      }
    }
  }
}

// Minute-hand reach along a direction; hour hands are a fixed fraction of it.
static int16_t prv_reach(const LfBuild *b, const LfFaceLayout *layout, int32_t s, int32_t c) {
  if (b->screen->round) {
    return layout->round_reach;
  }
  return lf_rect_hand_reach(layout->clear_hw, layout->clear_hh, s, c);
}

// A hand's blades: their halos first, so that none crosses the hand, then the blades. The stem is
// black on a light dial and white on a dark one, whatever the hand's color.
static void prv_blades(LfBuild *b, const LfHand *hand, uint8_t color, uint8_t interior) {
  int index[LF_HAND_MAX_BLADES];
  for (int i = 0; i < hand->count; i++) {
    index[i] = prv_keep(b, &hand->blades[i]);
    if (b->settings->halo) {
      prv_blade_op(b, LF_OP_HALO, index[i], prv_color(b, LF_EL_CONTRAST), 0);
    }
  }
  const uint8_t stem = prv_brightness(prv_color(b, LF_EL_DIAL)) > 9 ? LF_ARGB_BLACK : LF_ARGB_WHITE;
  for (int i = 0; i < hand->count; i++) {
    prv_blade_op(b, LF_OP_BLADE, index[i], hand->blades[i].paint == LF_PAINT_STEM ? stem : color,
                 hand->fill == LF_FILL_LUME ? interior : 0);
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

static void prv_hand(LfBuild *b, const LfFaceLayout *layout, LfHandKind kind, int32_t angle) {
  static LfHand hand;   // kept off the small watch stack
  const bool hour = kind == LF_HAND_HOUR;
  prv_build_hand(b->screen, b->settings, layout, kind, angle, &hand);
  prv_blades(b, &hand, prv_color(b, hour ? LF_EL_HOUR : LF_EL_MINUTE),
             prv_color(b, hour ? LF_EL_HOUR_INTERIOR : LF_EL_MINUTE_INTERIOR));
}

static void prv_second(LfBuild *b, const LfFaceLayout *layout, int second) {
  static LfHand hand;
  const int32_t angle = LF_ANGLE_MAX * second / 60;
  const int32_t s = b->screen->sin_fn(angle), c = b->screen->cos_fn(angle);
  lf_second_build((LfSecondStyle)b->settings->seconds, prv_center(b->screen), s, c,
                  prv_reach(b, layout, s, c), &hand);
  const uint8_t color = prv_color(b, LF_EL_SECOND);
  prv_blades(b, &hand, color, color);
}

// Center pin: a fixed disc the hands run into, ringed in the contrast color. It is filled while
// the phone is connected and an open ring when not, or the reverse (open_pin); the ring's inside is the dial color, so it
// reads as open even over the hands' roots. With a second hand it takes the second hand's color,
// as the hub the second hand turns on.
static void prv_pin(LfBuild *b, bool connected) {
  const LfPoint center = prv_center(b->screen);
  prv_circle(b, prv_color(b, LF_EL_CONTRAST), center, LF_PIN_RADIUS + 1);
  prv_circle(b, prv_color(b, b->settings->seconds ? LF_EL_SECOND : LF_EL_PIN), center, LF_PIN_RADIUS);
  if (connected == (b->settings->open_pin != 0)) {
    prv_circle(b, prv_color(b, LF_EL_DIAL), center, LF_PIN_RADIUS - 2);
  }
}

void lf_face_draw(const LfScreen *screen, const LfSettings *settings, LfThemeId theme,
                  const LfGlyphInk digits[10], const LfFaceLayout *layout, const LfFaceState *state,
                  const LfComplications *comps, LfDisplayList *out) {
  out->op_count = 0;
  out->point_count = 0;
  out->blade_count = 0;
  LfBuild b = {screen, settings, theme, out};

  prv_rect(&b, prv_color(&b, LF_EL_DIAL), (LfPoint){0, 0}, (LfPoint){screen->w, screen->h});
  prv_ticks(&b, comps ? comps->missing_ticks : 0);
  if (settings->numerals) {
    prv_numerals(&b, digits, layout);
  }
  if (comps) {
    prv_complications(&b, layout, comps);
  }
  prv_hand(&b, layout, LF_HAND_HOUR, lf_hour_angle(state->hour, state->minute));
  prv_hand(&b, layout, LF_HAND_MINUTE, lf_minute_angle(state->minute, 0));
  if (settings->seconds) {
    prv_second(&b, layout, state->second);
  }
  prv_pin(&b, state->connected);
}
