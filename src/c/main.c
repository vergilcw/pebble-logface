// LogFace: M1 static dial (numerals, hour markers, minute ticks) with placeholder hands.
#include <pebble.h>
#include "core/clock_math.h"
#include "core/dial_layout.h"

_Static_assert(LF_ANGLE_MAX == TRIG_MAX_ANGLE, "clock_math angle unit must match the SDK");
_Static_assert(LF_TRIG_RATIO == TRIG_MAX_RATIO, "dial_layout trig unit must match the SDK");

#ifndef LF_FONT
#define LF_FONT 0
#endif

// Candidate numeral fonts. Pebble draws digits below the top of their text box, so each font
// records how far its ink starts below the box top and ends above the box bottom, in
// thousandths of the font size (measured from emulator screenshots).
typedef struct {
  uint32_t rect_resource;
  uint32_t round_resource;
  uint8_t rect_size;
  uint8_t round_size;
  uint16_t ink_top_permille;
  uint16_t ink_bottom_permille;
} NumeralFont;

// Selected at build time with LF_FONT=<index>.
static const NumeralFont s_fonts[] = {
  {RESOURCE_ID_LF_MICHROMA_28, RESOURCE_ID_LF_MICHROMA_24, 28, 24, 206, 0},
  {RESOURCE_ID_LF_ORBITLF_38, RESOURCE_ID_LF_ORBITLF_32, 38, 32, 294, 30},
  {RESOURCE_ID_LF_SAIRA_38, RESOURCE_ID_LF_SAIRA_34, 38, 34, 294, 30},
  {RESOURCE_ID_LF_B612_36, RESOURCE_ID_LF_B612_32, 36, 32, 235, 30},
  {RESOURCE_ID_LF_ATKINSON_40, RESOURCE_ID_LF_ATKINSON_36, 40, 36, 353, 30},
};
#define LF_FONT_COUNT ((int)ARRAY_LENGTH(s_fonts))

// Dial style. Defaults per shape (requirements §5); becomes user settings in M5.
typedef struct {
  bool numerals;
  bool hour_markers;
  bool minute_ticks;
  int16_t edge_margin;    // gap between the screen edge and the outermost element
  int16_t tick_length;
  int16_t marker_length;
  uint8_t marker_width;
} DialStyle;

static const DialStyle s_style = {
#if defined(PBL_ROUND)
  .numerals = true, .hour_markers = true, .minute_ticks = true,
  .edge_margin = 3, .tick_length = 7, .marker_length = 16, .marker_width = 5,
#else
  .numerals = true, .hour_markers = false, .minute_ticks = false,
  .edge_margin = 2, .tick_length = 6, .marker_length = 12, .marker_width = 4,
#endif
};

static Window *s_window;
static Layer *s_dial_layer;
static GFont s_numeral_font;
static const NumeralFont *s_font;
static struct tm s_now;

// Numeral boxes are computed once per layout change, not per redraw.
static GRect s_numeral_boxes[12];
static char s_numeral_text[12][3];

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
    const GSize size = graphics_text_layout_get_content_size(
        s_numeral_text[i], s_numeral_font, GRect(0, 0, 100, 100), GTextOverflowModeWordWrap,
        GTextAlignmentCenter);
    // Lay out the visible ink, not the text box, so numerals sit evenly against the edges.
    const int font_size = PBL_IF_ROUND_ELSE(s_font->round_size, s_font->rect_size);
    const int16_t ink_top = font_size * s_font->ink_top_permille / 1000;
    const int16_t ink_bottom = font_size * s_font->ink_bottom_permille / 1000;
    const int16_t ink_h = size.h - ink_top - ink_bottom;
    const int32_t angle = prv_clock_angle(hour, 12);
    const int32_t s = sin_lookup(angle), c = cos_lookup(angle);
#if defined(PBL_ROUND)
    const LfPoint p = lf_round_numeral_center(prv_lf(center), bounds.size.w / 2, inset,
                                              size.w / 2, ink_h / 2, s, c);
#else
    const LfPoint p = lf_rect_numeral_center(prv_lf(center), bounds.size.w / 2, bounds.size.h / 2,
                                             inset, size.w / 2, ink_h / 2, s, c);
#endif
    s_numeral_boxes[i] = GRect(p.x - size.w / 2, p.y - ink_h / 2 - ink_top, size.w, size.h);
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

static void prv_draw_numerals(GContext *ctx) {
  graphics_context_set_text_color(ctx, GColorBlack);
  for (int i = 0; i < 12; i++) {
    graphics_draw_text(ctx, s_numeral_text[i], s_numeral_font, s_numeral_boxes[i],
                       GTextOverflowModeWordWrap, GTextAlignmentCenter, NULL);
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
  s_font = &s_fonts[font_index];
  s_numeral_font = fonts_load_custom_font(
      resource_get_handle(PBL_IF_ROUND_ELSE(s_font->round_resource, s_font->rect_resource)));
  prv_layout_numerals(bounds);

  s_dial_layer = layer_create(bounds);
  layer_set_update_proc(s_dial_layer, prv_dial_update_proc);
  layer_add_child(root, s_dial_layer);
}

static void prv_window_unload(Window *window) {
  layer_destroy(s_dial_layer);
  fonts_unload_custom_font(s_numeral_font);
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
