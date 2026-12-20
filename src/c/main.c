// LogFace: M1 static dial (numerals, hour markers, minute ticks) with placeholder hands.
#include <pebble.h>
#include "core/clock_math.h"
#include "core/dial_layout.h"
#include "core/numeral_layout.h"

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

static GPoint prv_hand_end(GPoint center, int32_t angle, int16_t length) {
  return GPoint(center.x + (int16_t)(sin_lookup(angle) * length / TRIG_MAX_RATIO),
                center.y - (int16_t)(cos_lookup(angle) * length / TRIG_MAX_RATIO));
}

static void prv_draw_hand(GContext *ctx, GPoint center, int32_t angle, int16_t length,
                          uint8_t width, GColor color) {
  graphics_context_set_stroke_color(ctx, color);
  graphics_context_set_stroke_width(ctx, width);
  graphics_draw_line(ctx, center, prv_hand_end(center, angle, length));
}

static void prv_dial_update_proc(Layer *layer, GContext *ctx) {
  const GRect bounds = layer_get_bounds(layer);
  const GPoint center = grect_center_point(&bounds);
  const int16_t radius = (bounds.size.w < bounds.size.h ? bounds.size.w : bounds.size.h) / 2;

  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);
  graphics_context_set_antialiased(ctx, true);

  prv_draw_ticks(ctx, bounds);
  if (s_style.numerals) {
    prv_draw_numerals(ctx);
  }

  // Placeholder hands until M2.
  prv_draw_hand(ctx, center, lf_hour_angle(s_now.tm_hour, s_now.tm_min), radius * 50 / 100, 9,
                GColorBlack);
  prv_draw_hand(ctx, center, lf_minute_angle(s_now.tm_min, 0), radius * 80 / 100, 7,
                PBL_IF_COLOR_ELSE(GColorCobaltBlue, GColorBlack));
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_circle(ctx, center, 5);
}

static void prv_tick_handler(struct tm *tick_time, TimeUnits units_changed) {
  s_now = *tick_time;
  layer_mark_dirty(s_dial_layer);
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

  // Battery: redraw once per minute only.
  tick_timer_service_subscribe(MINUTE_UNIT, prv_tick_handler);
}

static void prv_deinit(void) {
  tick_timer_service_unsubscribe();
  window_destroy(s_window);
}

int main(void) {
  prv_init();
  app_event_loop();
  prv_deinit();
}
