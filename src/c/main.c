// LogFace: analog dial (numerals, hour markers, minute ticks), hands and the Bluetooth center pin.
#include <pebble.h>
#include "core/clock_math.h"
#include "core/dial_layout.h"
#include "core/hands.h"
#include "core/numeral_layout.h"
#include "core/signals.h"

_Static_assert(LF_ANGLE_MAX == TRIG_MAX_ANGLE, "clock_math angle unit must match the SDK");
_Static_assert(LF_TRIG_RATIO == TRIG_MAX_RATIO, "dial_layout trig unit must match the SDK");

#include "numeral_fonts_gen.h"

// Candidate numeral font, selected at build time with LF_FONT=<index> (see scripts/numeral_fonts.py).
#ifndef LF_FONT
#define LF_FONT 0
#endif
#define LF_FONT_COUNT ((int)ARRAY_LENGTH(s_numeral_fonts))
// Pebble Round 2 numeral size, selected at build time with LF_ROUND_SIZE=<0..2> (21, 24 or 27 px).
#ifndef LF_ROUND_SIZE
#define LF_ROUND_SIZE 0
#endif

// Hands, selected at build time until the settings page exists (M5): LF_HANDS=<shape 0..6>
// (LfHandShape in core/hands.h), LF_HOUR_FILL and LF_MINUTE_FILL=<0 solid, 1 hollow, 2 lume>,
// LF_HAND_WIDTH=<0 small, 1 medium, 2 large>, LF_OUTLINE=<0 the hand's own color, 1 black, 2 red>,
// LF_HALO=<0 none, 1 black, 2 white> (a narrow contrast line around every hand and the pin),
// LF_SECONDS=<0 off, 1 plain, 2 arrowhead> (LfSecondStyle), LF_WINDOW_FROM / LF_WINDOW_TO=<percent>
// (the hollow or lume window's span along the hand, from the pivot out).
#ifndef LF_HANDS
#define LF_HANDS LF_SHAPE_STANDARD
#endif
#ifndef LF_HOUR_FILL
#define LF_HOUR_FILL LF_FILL_SOLID
#endif
#ifndef LF_MINUTE_FILL
#define LF_MINUTE_FILL LF_FILL_SOLID
#endif
#ifndef LF_HAND_WIDTH
#define LF_HAND_WIDTH LF_WIDTH_MEDIUM
#endif
#ifndef LF_OUTLINE
#define LF_OUTLINE 0
#endif
#ifndef LF_HALO
#define LF_HALO 0
#endif
#ifndef LF_SECONDS
#define LF_SECONDS LF_SECOND_OFF
#endif
#ifndef LF_WINDOW_FROM
#define LF_WINDOW_FROM LF_WINDOW_START
#endif
#ifndef LF_WINDOW_TO
#define LF_WINDOW_TO LF_WINDOW_END
#endif

// Signals (requirements S2, S4, S6), off by default except the Quiet Time icon:
// LF_VIBE_DISCONNECT=1 buzzes when the phone disconnects; LF_VIBE_HOURLY=1 buzzes the hour from
// LF_VIBE_FROM to LF_VIBE_TO (hours 0-23); neither buzzes during Quiet Time. LF_QUIET_ICON=0 hides
// the Quiet Time icon; LF_SHOW_QUIET=1 shows it in previews (the emulator has no Quiet Time).
#ifndef LF_VIBE_DISCONNECT
#define LF_VIBE_DISCONNECT 0
#endif
#ifndef LF_VIBE_HOURLY
#define LF_VIBE_HOURLY 0
#endif
#ifndef LF_VIBE_FROM
#define LF_VIBE_FROM 8
#endif
#ifndef LF_VIBE_TO
#define LF_VIBE_TO 22
#endif
#ifndef LF_QUIET_ICON
#define LF_QUIET_ICON 1
#endif
#ifndef LF_SHOW_QUIET
#define LF_SHOW_QUIET 0
#endif

// Colors (requirements §5 defaults); become theme settings in M5. Black-and-white fallbacks.
#define LF_COLOR_HOUR GColorBlack
#define LF_COLOR_MINUTE PBL_IF_COLOR_ELSE(GColorCobaltBlue, GColorBlack)
#define LF_COLOR_LUME PBL_IF_COLOR_ELSE(GColorPastelYellow, GColorWhite)
#define LF_COLOR_SECOND PBL_IF_COLOR_ELSE(GColorDarkCandyAppleRed, GColorBlack)
#define LF_COLOR_PIN GColorBlack
#define LF_COLOR_QUIET PBL_IF_COLOR_ELSE(GColorDarkGray, GColorBlack)
#define LF_COLOR_DIAL GColorWhite
// The contrast color: the halo around hands (when on) and the ring around the pin.
#define LF_COLOR_CONTRAST (LF_HALO == 1 ? GColorBlack : GColorWhite)
#define LF_HALO_WIDTH 3     // centred on the hand's edge: about a pixel shows outside it
#define LF_HAND_GAP 3       // pixels between the minute hand's tip and the numerals
#define LF_PIN_RADIUS 6

// Dial style. Defaults per shape (requirements §5); becomes user settings in M5.
typedef struct {
  bool numerals;
  bool hour_markers;
  bool minute_ticks;
  int16_t edge_margin;    // gap between the screen edge and the ticks' outer ends; a negative
                          // margin runs them off the edge, so the screen clips them flat
  int16_t tick_length;
  int16_t marker_length;
  uint8_t marker_width;
} DialStyle;

static const DialStyle s_style = {
#if defined(PBL_ROUND)
  .numerals = true, .hour_markers = true, .minute_ticks = true,
  .edge_margin = -3, .tick_length = 8, .marker_length = 12, .marker_width = 5,
#else
  .numerals = true, .hour_markers = false, .minute_ticks = false,
  .edge_margin = 2, .tick_length = 6, .marker_length = 12, .marker_width = 4,
#endif
};

static Window *s_window;
static Layer *s_dial_layer;
static GFont s_numeral_font;
static const NumeralFontSize *s_font;
static struct tm s_now;

// Numeral ink boxes are computed once per layout change, not per redraw.
static LfNumeralInk s_numeral_ink[12];
static GPoint s_numeral_origin[12];   // top-left of each numeral's visible ink
static char s_numeral_text[12][3];
// Room for the hands: on round, one reach for every direction; on rect, a clear rectangle whose
// edge gives each direction's reach, so hands grow towards the corners.
#if defined(PBL_ROUND)
static int16_t s_round_reach;
#else
static int16_t s_clear_hw, s_clear_hh;
#endif
static bool s_bt_connected = true;
static LfHand s_hand;
static const char *const s_digit_text[10] = {"0", "1", "2", "3", "4", "5", "6", "7", "8", "9"};

static int32_t prv_clock_angle(int index, int divisions) {
  return TRIG_MAX_ANGLE * index / divisions;
}

static LfPoint prv_lf(GPoint p) { return (LfPoint){p.x, p.y}; }
static GPoint prv_gp(LfPoint p) { return GPoint(p.x, p.y); }

// Point on the dial's outer edge (circle or rectangle) pulled in by `inset` pixels.
static GPoint prv_edge_point(GRect bounds, int32_t angle, int16_t inset) {
  const GPoint center = grect_center_point(&bounds);
  const int32_t s = sin_lookup(angle), c = cos_lookup(angle);
#if defined(PBL_ROUND)
  const int16_t radius = bounds.size.w / 2;
  return prv_gp(lf_ray_circle_point(prv_lf(center), radius - inset, s, c));
#else
  return prv_gp(lf_ray_rect_point(prv_lf(center), bounds.size.w / 2 - inset,
                                  bounds.size.h / 2 - inset, s, c));
#endif
}

static void prv_layout_numerals(GRect bounds) {
  const GPoint center = grect_center_point(&bounds);
  // Numerals sit inside the ticks and markers when those are shown.
  int16_t inset = s_style.edge_margin;
  if (s_style.hour_markers) {
    inset += s_style.marker_length + 6;
  } else if (s_style.minute_ticks) {
    inset += s_style.tick_length + 3;
  }

  for (int hour = 1; hour <= 12; hour++) {
    const int i = hour - 1;
    snprintf(s_numeral_text[i], sizeof(s_numeral_text[i]), "%d", hour);
    LfNumeralInk *ink = &s_numeral_ink[i];
    lf_numeral_ink(s_numeral_text[i], s_font->digits, ink);
    // Lay out the visible ink, not the text box, so numerals sit evenly against the edges.
    const int16_t hw = ink->width / 2, hh = ink->height / 2;
    const int32_t angle = prv_clock_angle(hour, 12);
    const int32_t s = sin_lookup(angle), c = cos_lookup(angle);
#if defined(PBL_ROUND)
    const LfPoint p = lf_round_numeral_center(prv_lf(center), bounds.size.w / 2, inset, hw, hh, s, c);
#else
    const LfPoint p = lf_rect_numeral_center(prv_lf(center), bounds.size.w / 2, bounds.size.h / 2,
                                             inset, hw, hh, s, c);
#endif
    s_numeral_origin[i] = GPoint(p.x - hw, p.y - hh);
  }

  // The hands stay clear of the numerals; without numerals, of the ticks and markers.
  LfRect boxes[12];
  const int count = s_style.numerals ? 12 : 0;
  for (int i = 0; i < count; i++) {
    boxes[i] = (LfRect){s_numeral_origin[i].x, s_numeral_origin[i].y, s_numeral_ink[i].width,
                        s_numeral_ink[i].height};
  }
#if defined(PBL_ROUND)
  s_round_reach = lf_round_hand_reach(prv_lf(center), boxes, count, bounds.size.w / 2 - inset, LF_HAND_GAP);
#else
  lf_rect_hand_clearance(prv_lf(center), boxes, count, bounds.size.w / 2 - inset,
                         bounds.size.h / 2 - inset, LF_HAND_GAP, &s_clear_hw, &s_clear_hh);
#endif
}

static void prv_draw_ticks(GContext *ctx, GRect bounds) {
  graphics_context_set_stroke_color(ctx, GColorBlack);
  for (int minute = 0; minute < 60; minute++) {
    const bool on_hour = minute % 5 == 0;
    if (on_hour && s_style.hour_markers) {
      continue;  // drawn as a marker
    }
    if (!s_style.minute_ticks) {
      continue;
    }
    const int32_t angle = prv_clock_angle(minute, 60);
    graphics_context_set_stroke_width(ctx, on_hour ? 3 : 1);
    graphics_draw_line(ctx, prv_edge_point(bounds, angle, s_style.edge_margin),
                       prv_edge_point(bounds, angle, s_style.edge_margin + s_style.tick_length));
  }
  if (s_style.hour_markers) {
    graphics_context_set_stroke_width(ctx, s_style.marker_width);
    for (int hour = 0; hour < 12; hour++) {
      const int32_t angle = prv_clock_angle(hour, 12);
      graphics_draw_line(ctx, prv_edge_point(bounds, angle, s_style.edge_margin),
                         prv_edge_point(bounds, angle, s_style.edge_margin + s_style.marker_length));
    }
  }
}

// Each digit is drawn on its own so that LogFace, not the font, sets the spacing inside 10, 11, 12.
static void prv_draw_numerals(GContext *ctx) {
  graphics_context_set_text_color(ctx, GColorBlack);
  for (int i = 0; i < 12; i++) {
    const LfNumeralInk *ink = &s_numeral_ink[i];
    for (int d = 0; d < ink->count; d++) {
      const int digit = s_numeral_text[i][d] - '0';
      const LfGlyphInk *g = &s_font->digits[digit];
      const GRect box = GRect(s_numeral_origin[i].x + ink->pen_x[d], s_numeral_origin[i].y - ink->top,
                              g->advance + g->width + 4, ink->top + ink->height + 12);
      graphics_draw_text(ctx, s_digit_text[digit], s_numeral_font, box, GTextOverflowModeFill,
                         GTextAlignmentLeft, NULL);
    }
#ifdef LF_DEBUG_INK
    graphics_context_set_stroke_color(ctx, GColorRed); graphics_context_set_stroke_width(ctx, 1);
    graphics_draw_rect(ctx, GRect(s_numeral_origin[i].x - 1, s_numeral_origin[i].y - 1, ink->width + 2, ink->height + 2));
#endif
  }
}

// Minute-hand reach along a direction; hour hands are a fixed fraction of it.
static int16_t prv_reach(int32_t s, int32_t c) {
#if defined(PBL_ROUND)
  (void)s;
  (void)c;
  return s_round_reach;
#else
  return lf_rect_hand_reach(s_clear_hw, s_clear_hh, s, c);
#endif
}

static GColor prv_outline_color(GColor hand) {
  switch (LF_OUTLINE) {
    case 1: return GColorBlack;
    case 2: return PBL_IF_COLOR_ELSE(GColorDarkCandyAppleRed, GColorBlack);
    default: return hand;
  }
}

static GColor prv_paint(uint8_t paint, GColor hand) {
  switch (paint) {
    case LF_PAINT_LUME: return LF_COLOR_LUME;
    case LF_PAINT_OUTLINE: return prv_outline_color(hand);
    default: return hand;
  }
}

static void prv_polygon(const LfHandPart *part, GPoint *points) {
  for (int j = 0; j < part->count; j++) {
    points[j] = prv_gp(part->points[j]);
  }
}

// Round-capped strokes from point to point make smooth joins.
static void prv_stroke(GContext *ctx, const GPoint *points, int count, uint8_t width, GColor color) {
  graphics_context_set_stroke_color(ctx, color);
  graphics_context_set_stroke_width(ctx, width);
  for (int j = 0; j < count; j++) {
    graphics_draw_line(ctx, points[j], points[(j + 1) % count]);
  }
}

static void prv_draw_parts(GContext *ctx, const LfHand *hand, GColor color) {
  GPoint points[LF_HAND_MAX_POINTS];
  if (LF_HALO) {
    // The halo first: the hand covers its inner half, leaving a narrow contrast line outside.
    for (int i = 0; i < hand->halo_count; i++) {
      prv_polygon(&hand->halos[i], points);
      prv_stroke(ctx, points, hand->halos[i].count, LF_HALO_WIDTH, LF_COLOR_CONTRAST);
    }
  }
  for (int i = 0; i < hand->count; i++) {
    const LfHandPart *part = &hand->parts[i];
    const GColor paint = prv_paint(part->fill, color);
    prv_polygon(part, points);
    GPath path = {.num_points = part->count, .points = points};
    graphics_context_set_fill_color(ctx, paint);
    gpath_draw_filled(ctx, &path);
    if (part->stroke) {
      prv_stroke(ctx, points, part->count, part->stroke, paint);
    }
  }
}

static void prv_draw_hand(GContext *ctx, GPoint center, LfHandKind kind, int32_t angle, GColor color) {
  const int32_t s = sin_lookup(angle), c = cos_lookup(angle);
  int16_t length = prv_reach(s, c);
  if (kind == LF_HAND_HOUR) {
    length = (int16_t)(length * LF_HOUR_REACH_PERMILLE / 1000);
  }
  const LfHandFill fill = kind == LF_HAND_HOUR ? LF_HOUR_FILL : LF_MINUTE_FILL;
  lf_hand_build_window((LfHandShape)LF_HANDS, kind, fill, (LfHandWidth)LF_HAND_WIDTH, LF_WINDOW_FROM,
                       LF_WINDOW_TO, prv_lf(center), s, c, length, &s_hand);
  prv_draw_parts(ctx, &s_hand, color);
}

static void prv_draw_second(GContext *ctx, GPoint center) {
  const int32_t angle = TRIG_MAX_ANGLE * s_now.tm_sec / 60;
  const int32_t s = sin_lookup(angle), c = cos_lookup(angle);
  lf_second_build((LfSecondStyle)LF_SECONDS, prv_lf(center), s, c, prv_reach(s, c), &s_hand);
  prv_draw_parts(ctx, &s_hand, LF_COLOR_SECOND);
}

// Preview switch: LF_SHOW_DISCONNECTED=1 draws the pin as if the phone were disconnected. The
// emulator's screenshot link counts as the phone connection, so it cannot show the real state.
#ifndef LF_SHOW_DISCONNECTED
#define LF_SHOW_DISCONNECTED 0
#endif

// Center pin: a fixed disc the hands run into, ringed in the contrast color. It is filled while
// the phone is connected and an open ring when not; the ring's inside is the dial color, so it
// reads as open even over the hands' roots.
static void prv_draw_pin(GContext *ctx, GPoint center) {
  graphics_context_set_fill_color(ctx, LF_COLOR_CONTRAST);
  graphics_fill_circle(ctx, center, LF_PIN_RADIUS + 1);
  graphics_context_set_fill_color(ctx, LF_COLOR_PIN);
  graphics_fill_circle(ctx, center, LF_PIN_RADIUS);
  if (!s_bt_connected || LF_SHOW_DISCONNECTED) {
    graphics_context_set_fill_color(ctx, LF_COLOR_DIAL);
    graphics_fill_circle(ctx, center, LF_PIN_RADIUS - 2);
  }
}

// Quiet Time icon: a small crescent moon between the center and 9, under the hands.
static void prv_draw_quiet_icon(GContext *ctx, GPoint center) {
#if defined(PBL_ROUND)
  const int16_t room = s_round_reach;
#else
  const int16_t room = s_clear_hw;
#endif
  const GPoint p = GPoint(center.x - room / 2, center.y);
  graphics_context_set_fill_color(ctx, LF_COLOR_QUIET);
  graphics_fill_circle(ctx, p, 7);
  graphics_context_set_fill_color(ctx, LF_COLOR_DIAL);
  graphics_fill_circle(ctx, GPoint(p.x + 4, p.y - 3), 6);
}

static void prv_dial_update_proc(Layer *layer, GContext *ctx) {
  const GRect bounds = layer_get_bounds(layer);
  const GPoint center = grect_center_point(&bounds);

  graphics_context_set_fill_color(ctx, LF_COLOR_DIAL);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);
  graphics_context_set_antialiased(ctx, true);

  prv_draw_ticks(ctx, bounds);
  if (s_style.numerals) {
    prv_draw_numerals(ctx);
  }
  if (LF_QUIET_ICON && (LF_SHOW_QUIET || quiet_time_is_active())) {
    prv_draw_quiet_icon(ctx, center);
  }

  prv_draw_hand(ctx, center, LF_HAND_HOUR, lf_hour_angle(s_now.tm_hour, s_now.tm_min), LF_COLOR_HOUR);
  prv_draw_hand(ctx, center, LF_HAND_MINUTE, lf_minute_angle(s_now.tm_min, 0), LF_COLOR_MINUTE);
  if (LF_SECONDS) {
    prv_draw_second(ctx, center);
  }
  prv_draw_pin(ctx, center);
}

static void prv_vibe(const uint32_t *segments, int count) {
  if (count > 0 && !quiet_time_is_active()) {
    vibes_enqueue_custom_pattern((VibePattern){.durations = segments, .num_segments = count});
  }
}

static void prv_connection_handler(bool connected) {
  s_bt_connected = connected;
  layer_mark_dirty(s_dial_layer);
  if (!connected && LF_VIBE_DISCONNECT) {
    static uint32_t segments[LF_VIBE_MAX_SEGMENTS];
    prv_vibe(segments, lf_disconnect_vibe_pattern(segments));
  }
}

static void prv_tick_handler(struct tm *tick_time, TimeUnits units_changed) {
  s_now = *tick_time;
  layer_mark_dirty(s_dial_layer);
  if (LF_VIBE_HOURLY && (units_changed & HOUR_UNIT) &&
      lf_hour_in_window(tick_time->tm_hour, LF_VIBE_FROM, LF_VIBE_TO)) {
    static uint32_t segments[LF_VIBE_MAX_SEGMENTS];
    prv_vibe(segments, lf_hour_vibe_pattern(tick_time->tm_hour, segments));
  }
}

static void prv_window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  const GRect bounds = layer_get_bounds(root);
  const int font_index = (LF_FONT >= 0 && LF_FONT < LF_FONT_COUNT) ? LF_FONT : 0;
  const int size = PBL_IF_ROUND_ELSE(LF_ROUND_SIZE, 0);
  s_font = &s_numeral_fonts[font_index].size[(size >= 0 && size < LF_NUMERAL_SIZES) ? size : 0];
  s_numeral_font = s_font->system_key ? fonts_get_system_font(s_font->system_key)
                                      : fonts_load_custom_font(resource_get_handle(s_font->resource));
  prv_layout_numerals(bounds);

  s_dial_layer = layer_create(bounds);
  layer_set_update_proc(s_dial_layer, prv_dial_update_proc);
  layer_add_child(root, s_dial_layer);
}

static void prv_window_unload(Window *window) {
  layer_destroy(s_dial_layer);
  if (!s_font->system_key) {
    fonts_unload_custom_font(s_numeral_font);
  }
}

static void prv_init(void) {
  time_t now = time(NULL);
  s_now = *localtime(&now);

  s_window = window_create();
  window_set_window_handlers(s_window, (WindowHandlers){
    .load = prv_window_load,
    .unload = prv_window_unload,
  });
  window_stack_push(s_window, false);

  // Battery: redraw once per minute (once a second only with a second hand), and when the phone
  // connects or disconnects.
  tick_timer_service_subscribe(LF_SECONDS ? SECOND_UNIT : MINUTE_UNIT, prv_tick_handler);
  s_bt_connected = connection_service_peek_pebble_app_connection();
  connection_service_subscribe((ConnectionHandlers){.pebble_app_connection_handler = prv_connection_handler});
}

static void prv_deinit(void) {
  tick_timer_service_unsubscribe();
  connection_service_unsubscribe();
  window_destroy(s_window);
}

int main(void) {
  prv_init();
  app_event_loop();
  prv_deinit();
}
