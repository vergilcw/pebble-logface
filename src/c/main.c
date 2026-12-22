// LogFace: analog dial (numerals, hour markers, minute ticks), hands, the Bluetooth center pin,
// themes and settings from the phone.
#include <pebble.h>
#include "core/clock_math.h"
#include "core/dial_layout.h"
#include "core/hands.h"
#include "core/numeral_layout.h"
#include "core/settings.h"
#include "core/signals.h"
#include "core/theme.h"

_Static_assert(LF_ANGLE_MAX == TRIG_MAX_ANGLE, "clock_math angle unit must match the SDK");
_Static_assert(LF_TRIG_RATIO == TRIG_MAX_RATIO, "dial_layout trig unit must match the SDK");

#include "numeral_fonts_gen.h"

#define LF_FONT_COUNT ((int)ARRAY_LENGTH(s_numeral_fonts))

// Persistent storage keys.
#define LF_PERSIST_SETTINGS 1
#define LF_PERSIST_SUN 2           // sunrise and sunset, minutes after local midnight (int16 each)

// Preview switches: when defined at build time they override the saved settings, so emulator
// screenshots can show any look without the settings page. LF_FONT (font index), LF_ROUND_SIZE
// (0-2), LF_THEME (0 auto, 1 Light, 2 Dark, 3 Night), LF_HANDS (shape), LF_HOUR_FILL and
// LF_MINUTE_FILL (0 solid, 1 hollow, 2 lume), LF_HAND_WIDTH (0-2), LF_HALO (1 black, 2 white),
// LF_SECONDS (0-3), LF_WINDOW_FROM / LF_WINDOW_TO (percent), LF_VIBE_DISCONNECT, LF_VIBE_HOURLY,
// LF_VIBE_FROM / LF_VIBE_TO (hours), LF_QUIET_ICON; and LF_SHOW_QUIET=1, LF_SHOW_DISCONNECTED=1
// to draw the Quiet Time icon and the open pin, which the emulator cannot produce.
#ifndef LF_SHOW_QUIET
#define LF_SHOW_QUIET 0
#endif
#ifndef LF_SHOW_DISCONNECTED
#define LF_SHOW_DISCONNECTED 0
#endif

// Anti-aliasing (blended edge pixels) for every drawing pass; LF_ANTIALIAS=0 draws crisp edges.
#ifndef LF_ANTIALIAS
#define LF_ANTIALIAS 1
#endif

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

static LfSettings s_settings;
static LfThemeId s_theme = LF_THEME_LIGHT;
static LfSunState s_sun;
static int16_t s_sunrise = -1, s_sunset = -1;    // minutes after local midnight; -1 unknown
static int s_loaded_font = -1, s_loaded_size = -1;

static GColor prv_color(LfElement element) {
  return (GColor){.argb = lf_settings_color(&s_settings, s_theme, element)};
}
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
  const int count = s_settings.numerals ? 12 : 0;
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
  graphics_context_set_stroke_color(ctx, prv_color(LF_EL_TICKS));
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
    graphics_context_set_stroke_color(ctx, prv_color(LF_EL_MARKERS));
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
  graphics_context_set_text_color(ctx, prv_color(LF_EL_NUMERALS));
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

// Paints of a hand's parts: its frame and stems in the hand's color, its inside in the
// interior color (lume unless set otherwise).
static GColor prv_paint(uint8_t paint, GColor frame, GColor interior) {
  return paint == LF_PAINT_LUME ? interior : frame;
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

static void prv_draw_parts(GContext *ctx, const LfHand *hand, GColor color, GColor interior) {
  GPoint points[LF_HAND_MAX_POINTS];
  if (s_settings.halo) {
    // The halo first: the hand covers its inner half, leaving a narrow contrast line outside.
    for (int i = 0; i < hand->halo_count; i++) {
      prv_polygon(&hand->halos[i], points);
      prv_stroke(ctx, points, hand->halos[i].count, LF_HALO_WIDTH, prv_color(LF_EL_CONTRAST));
    }
  }
  for (int i = 0; i < hand->count; i++) {
    const LfHandPart *part = &hand->parts[i];
    const GColor paint = prv_paint(part->fill, color, interior);
    prv_polygon(part, points);
    GPath path = {.num_points = part->count, .points = points};
    graphics_context_set_fill_color(ctx, paint);
    gpath_draw_filled(ctx, &path);
    // With anti-aliasing a 1 px stroke softens the fill's stepped edge; without it, the stroke
    // would only leave stray pixels along the edge, so crisp hands are fills alone.
    if (part->stroke && LF_ANTIALIAS) {
      prv_stroke(ctx, points, part->count, part->stroke, paint);
    }
  }
}

static void prv_draw_hand(GContext *ctx, GPoint center, LfHandKind kind, int32_t angle) {
  const bool hour = kind == LF_HAND_HOUR;
  const int32_t s = sin_lookup(angle), c = cos_lookup(angle);
  int16_t length = prv_reach(s, c);
  if (kind == LF_HAND_HOUR) {
    length = (int16_t)(length * LF_HOUR_REACH_PERMILLE / 1000);
  }
  const LfHandFill fill = (LfHandFill)(hour ? s_settings.hour_fill : s_settings.minute_fill);
  lf_hand_build_window((LfHandShape)s_settings.hand_shape, kind, fill, (LfHandWidth)s_settings.hand_width,
                       s_settings.window_from, s_settings.window_to, prv_lf(center), s, c, length, &s_hand);
  prv_draw_parts(ctx, &s_hand, prv_color(hour ? LF_EL_HOUR : LF_EL_MINUTE),
                 prv_color(hour ? LF_EL_HOUR_INTERIOR : LF_EL_MINUTE_INTERIOR));
}

static void prv_draw_second(GContext *ctx, GPoint center) {
  const int32_t angle = TRIG_MAX_ANGLE * s_now.tm_sec / 60;
  const int32_t s = sin_lookup(angle), c = cos_lookup(angle);
  lf_second_build((LfSecondStyle)s_settings.seconds, prv_lf(center), s, c, prv_reach(s, c), &s_hand);
  prv_draw_parts(ctx, &s_hand, prv_color(LF_EL_SECOND), prv_color(LF_EL_SECOND));
}

// Center pin: a fixed disc the hands run into, ringed in the contrast color. It is filled while
// the phone is connected and an open ring when not; the ring's inside is the dial color, so it
// reads as open even over the hands' roots. With a second hand it takes the second hand's color,
// as the hub the second hand turns on.
static void prv_draw_pin(GContext *ctx, GPoint center) {
  graphics_context_set_fill_color(ctx, prv_color(LF_EL_CONTRAST));
  graphics_fill_circle(ctx, center, LF_PIN_RADIUS + 1);
  graphics_context_set_fill_color(ctx, prv_color(s_settings.seconds ? LF_EL_SECOND : LF_EL_PIN));
  graphics_fill_circle(ctx, center, LF_PIN_RADIUS);
  if (!s_bt_connected || LF_SHOW_DISCONNECTED) {
    graphics_context_set_fill_color(ctx, prv_color(LF_EL_DIAL));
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
  graphics_context_set_fill_color(ctx, prv_color(LF_EL_QUIET));
  graphics_fill_circle(ctx, p, 7);
  graphics_context_set_fill_color(ctx, prv_color(LF_EL_DIAL));
  graphics_fill_circle(ctx, GPoint(p.x + 4, p.y - 3), 6);
}

static void prv_dial_update_proc(Layer *layer, GContext *ctx) {
  const GRect bounds = layer_get_bounds(layer);
  const GPoint center = grect_center_point(&bounds);

  graphics_context_set_fill_color(ctx, prv_color(LF_EL_DIAL));
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);
  graphics_context_set_antialiased(ctx, LF_ANTIALIAS);

  prv_draw_ticks(ctx, bounds);
  if (s_settings.numerals) {
    prv_draw_numerals(ctx);
  }
  if (s_settings.quiet_icon && (LF_SHOW_QUIET || quiet_time_is_active())) {
    prv_draw_quiet_icon(ctx, center);
  }

  prv_draw_hand(ctx, center, LF_HAND_HOUR, lf_hour_angle(s_now.tm_hour, s_now.tm_min));
  prv_draw_hand(ctx, center, LF_HAND_MINUTE, lf_minute_angle(s_now.tm_min, 0));
  if (s_settings.seconds) {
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
  if (!connected && s_settings.vibe_disconnect) {
    static uint32_t segments[LF_VIBE_MAX_SEGMENTS];
    prv_vibe(segments, lf_disconnect_vibe_pattern(segments));
  }
}

// The ambient light level over the last minute, from the Health service's minute history.
static LfLightLevel prv_light_level(void) {
#if defined(PBL_HEALTH)
  HealthMinuteData data;
  time_t end = time(NULL), start = end - 2 * SECONDS_PER_MINUTE;
  const uint32_t count = health_service_get_minute_history(&data, 1, &start, &end);
  if (count == 1 && !data.is_invalid) {
    return (LfLightLevel)data.light;
  }
#endif
  return LF_LIGHT_UNKNOWN;
}

// Which theme to show now: once a minute, and whenever settings or sun times change.
static void prv_update_theme(void) {
  if (s_settings.theme_mode == LF_THEME_MODE_AUTO) {
    lf_sun_update(&s_sun, prv_light_level(), s_settings.sun_minutes);
  }
  const int minute_of_day = s_now.tm_hour * 60 + s_now.tm_min;
  const bool night = lf_is_night(minute_of_day, s_sunrise, s_sunset, s_settings.night_from * 15,
                                 s_settings.night_to * 15);
  s_theme = lf_active_theme((LfThemeMode)s_settings.theme_mode, night, &s_sun);
}

static void prv_tick_handler(struct tm *tick_time, TimeUnits units_changed) {
  s_now = *tick_time;
  if (units_changed & MINUTE_UNIT) {
    prv_update_theme();
  }
  layer_mark_dirty(s_dial_layer);
  if (s_settings.vibe_hourly && (units_changed & HOUR_UNIT) &&
      lf_hour_in_window(tick_time->tm_hour, s_settings.hourly_from, s_settings.hourly_to)) {
    static uint32_t segments[LF_VIBE_MAX_SEGMENTS];
    prv_vibe(segments, lf_hour_vibe_pattern(tick_time->tm_hour, segments));
  }
}

// Loads the numeral font the settings name, if it isn't the one already loaded, and lays out
// the numerals and the hands' room again.
static void prv_apply_layout(GRect bounds) {
  const int font_index = s_settings.font < LF_FONT_COUNT ? s_settings.font : 0;
  int size = PBL_IF_ROUND_ELSE(s_settings.round_size, 0);
  if (size >= LF_NUMERAL_SIZES) {
    size = 0;
  }
  if (font_index != s_loaded_font || size != s_loaded_size) {
    if (s_loaded_font >= 0 && !s_font->system_key) {
      fonts_unload_custom_font(s_numeral_font);
    }
    s_font = &s_numeral_fonts[font_index].size[size];
    s_numeral_font = s_font->system_key ? fonts_get_system_font(s_font->system_key)
                                        : fonts_load_custom_font(resource_get_handle(s_font->resource));
    s_loaded_font = font_index;
    s_loaded_size = size;
  }
  prv_layout_numerals(bounds);
}

static void prv_subscribe_ticks(void) {
  tick_timer_service_unsubscribe();
  // Battery: redraw once per minute, once a second only with a second hand.
  tick_timer_service_subscribe(s_settings.seconds ? SECOND_UNIT : MINUTE_UNIT, prv_tick_handler);
}

// Build-time preview switches override the saved settings (see the top of this file).
static void prv_apply_preview_switches(LfSettings *s) {
  (void)s;
#ifdef LF_FONT
  s->font = LF_FONT;
#endif
#ifdef LF_ROUND_SIZE
  s->round_size = LF_ROUND_SIZE;
#endif
#ifdef LF_THEME
  s->theme_mode = LF_THEME;
#endif
#ifdef LF_HANDS
  s->hand_shape = LF_HANDS;
#endif
#ifdef LF_HOUR_FILL
  s->hour_fill = LF_HOUR_FILL;
#endif
#ifdef LF_MINUTE_FILL
  s->minute_fill = LF_MINUTE_FILL;
#endif
#ifdef LF_HAND_WIDTH
  s->hand_width = LF_HAND_WIDTH;
#endif
#ifdef LF_HALO
  s->halo = LF_HALO ? 1 : 0;
  if (LF_HALO) {
    for (int t = 0; t < LF_THEME_COUNT; t++) {
      s->colors[t][LF_EL_CONTRAST] = LF_HALO == 1 ? LF_ARGB_BLACK : LF_ARGB_WHITE;
    }
  }
#endif
#ifdef LF_SECONDS
  s->seconds = LF_SECONDS;
#endif
#ifdef LF_WINDOW_FROM
  s->window_from = LF_WINDOW_FROM;
#endif
#ifdef LF_WINDOW_TO
  s->window_to = LF_WINDOW_TO;
#endif
#ifdef LF_VIBE_DISCONNECT
  s->vibe_disconnect = LF_VIBE_DISCONNECT;
#endif
#ifdef LF_VIBE_HOURLY
  s->vibe_hourly = LF_VIBE_HOURLY;
#endif
#ifdef LF_VIBE_FROM
  s->hourly_from = LF_VIBE_FROM;
#endif
#ifdef LF_VIBE_TO
  s->hourly_to = LF_VIBE_TO;
#endif
#ifdef LF_QUIET_ICON
  s->quiet_icon = LF_QUIET_ICON;
#endif
}

static void prv_load_settings(void) {
  lf_settings_defaults(&s_settings);
  uint8_t bytes[LF_SETTINGS_SIZE];
  if (persist_exists(LF_PERSIST_SETTINGS) &&
      persist_read_data(LF_PERSIST_SETTINGS, bytes, sizeof(bytes)) == (int)sizeof(bytes)) {
    lf_settings_decode(bytes, sizeof(bytes), LF_FONT_COUNT, &s_settings);
  }
  prv_apply_preview_switches(&s_settings);
  if (persist_exists(LF_PERSIST_SUN)) {
    int16_t sun[2];
    if (persist_read_data(LF_PERSIST_SUN, sun, sizeof(sun)) == (int)sizeof(sun)) {
      s_sunrise = sun[0];
      s_sunset = sun[1];
    }
  }
}

// Messages from the phone: the whole settings block (key SETTINGS), and today's sun times
// (SUNRISE, SUNSET, in minutes after local midnight).
static void prv_inbox(DictionaryIterator *iter, void *context) {
  bool changed = false;
  Tuple *t = dict_find(iter, MESSAGE_KEY_SETTINGS);
  if (t && t->type == TUPLE_BYTE_ARRAY) {
    LfSettings incoming;
    if (lf_settings_decode(t->value->data, t->length, LF_FONT_COUNT, &incoming)) {
      uint8_t bytes[LF_SETTINGS_SIZE];
      persist_write_data(LF_PERSIST_SETTINGS, bytes, lf_settings_encode(&incoming, bytes));
      const bool seconds_changed = (incoming.seconds != 0) != (s_settings.seconds != 0);
      s_settings = incoming;
      prv_apply_preview_switches(&s_settings);
      prv_apply_layout(layer_get_bounds(s_dial_layer));
      if (seconds_changed) {
        prv_subscribe_ticks();
      }
      changed = true;
    }
  }
  Tuple *rise = dict_find(iter, MESSAGE_KEY_SUNRISE), *set = dict_find(iter, MESSAGE_KEY_SUNSET);
  if (rise && set) {
    s_sunrise = (int16_t)rise->value->int32;
    s_sunset = (int16_t)set->value->int32;
    const int16_t sun[2] = {s_sunrise, s_sunset};
    persist_write_data(LF_PERSIST_SUN, sun, sizeof(sun));
    changed = true;
  }
  if (changed) {
    prv_update_theme();
    layer_mark_dirty(s_dial_layer);
  }
}

static void prv_window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  const GRect bounds = layer_get_bounds(root);
  prv_apply_layout(bounds);

  s_dial_layer = layer_create(bounds);
  layer_set_update_proc(s_dial_layer, prv_dial_update_proc);
  layer_add_child(root, s_dial_layer);
}

static void prv_window_unload(Window *window) {
  layer_destroy(s_dial_layer);
  if (s_loaded_font >= 0 && !s_font->system_key) {
    fonts_unload_custom_font(s_numeral_font);
  }
  s_loaded_font = s_loaded_size = -1;
}

static void prv_init(void) {
  time_t now = time(NULL);
  s_now = *localtime(&now);
  prv_load_settings();
  prv_update_theme();

  s_window = window_create();
  window_set_window_handlers(s_window, (WindowHandlers){
    .load = prv_window_load,
    .unload = prv_window_unload,
  });
  window_stack_push(s_window, false);

  // Redraw once a minute (or second), and when the phone connects or disconnects.
  prv_subscribe_ticks();
  s_bt_connected = connection_service_peek_pebble_app_connection();
  connection_service_subscribe((ConnectionHandlers){.pebble_app_connection_handler = prv_connection_handler});

  app_message_register_inbox_received(prv_inbox);
  app_message_open(128, 64);
}

static void prv_deinit(void) {
  tick_timer_service_unsubscribe();
  connection_service_unsubscribe();
  app_message_deregister_callbacks();
  window_destroy(s_window);
}

int main(void) {
  prv_init();
  app_event_loop();
  prv_deinit();
}
