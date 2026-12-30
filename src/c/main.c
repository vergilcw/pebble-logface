// LogFace: analog dial (numerals, hour markers, minute ticks), hands, the Bluetooth center pin,
// themes and settings from the phone.
#include <pebble.h>
#include "core/clock_math.h"
#include "core/dial_layout.h"
#include "core/face.h"
#include "core/hands.h"
#include "core/icons.h"
#include "core/numeral_layout.h"
#include "core/readings.h"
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
#define LF_PERSIST_WEATHER 3       // the last weather from the phone (LfWeather)

// Preview switches: when defined at build time they override the saved settings, so emulator
// screenshots can show any look without the settings page. LF_FONT (font index), LF_ROUND_SIZE
// (0-2), LF_THEME (0 auto, 1 Light, 2 Dark, 3 Night), LF_HANDS (shape), LF_HOUR_FILL and
// LF_MINUTE_FILL (0 solid, 1 hollow, 2 lume), LF_HAND_WIDTH (0-2), LF_HALO (1 black, 2 white),
// LF_SECONDS (0-3), LF_WINDOW_FROM / LF_WINDOW_TO (percent), LF_VIBE_DISCONNECT, LF_VIBE_HOURLY,
// LF_VIBE_FROM / LF_VIBE_TO (hours), LF_QUIET_ICON; and LF_SHOW_QUIET=1, LF_SHOW_DISCONNECTED=1
// to draw the Quiet Time icon and the open pin, which the emulator cannot produce.
// LF_TRACK (0/1), LF_STACKED (0/1), LF_TEXT_SIZES (a digit 0-2 per slot, top first), LF_LEFT (the left slot's LfSource),
// LF_QUIET_STYLE and LF_BATTERY_STYLE. LF_COMP_SAMPLE=1 shows fixed readings (core/readings.c),
// and LF_SHOW_BATTERY=<percent> a battery level.
#ifndef LF_SHOW_QUIET
#define LF_SHOW_QUIET 0
#endif
#ifndef LF_SHOW_DISCONNECTED
#define LF_SHOW_DISCONNECTED 0
#endif

// Weather older than this is not shown. The phone sends it again every half hour.
#define LF_WEATHER_MAX_AGE (3 * SECONDS_PER_HOUR)

// Dial, numerals, hands and pin come from src/c/core/face.c as a display list; this file runs it
// with the SDK's drawing calls, and the settings page's preview runs the same list (ADR 0006).

static Window *s_window;
static Layer *s_dial_layer;
static GFont s_numeral_font;
static const NumeralFontSize *s_font;
static struct tm s_now;
static bool s_bt_connected = true;

static LfSettings s_settings;
static LfThemeId s_theme = LF_THEME_LIGHT;
static LfSunState s_sun;
static LfDarkState s_dark;
static bool s_sun_down;           // for the weather icon: the moon instead of the sun
static bool s_red;                // the backlight is tinted red
static int16_t s_sunrise = -1, s_sunset = -1;    // minutes after local midnight; -1 unknown
static int s_loaded_font = -1, s_loaded_size = -1;

static LfScreen s_screen;
static LfFaceLayout s_layout;        // worked out once per layout change, not per redraw
static LfDisplayList s_list;
static LfComplications s_comps;
typedef struct {
  int32_t time;           // when it arrived
  int16_t temperature;    // LF_NO_READING: none yet
  uint8_t icon;           // LfIcon
  uint8_t rough;
} LfWeather;
static LfWeather s_weather = {.temperature = LF_NO_READING};
static GFont s_comp_fonts[LF_TEXT_COUNT];
static const char *const s_digit_text[10] = {"0", "1", "2", "3", "4", "5", "6", "7", "8", "9"};

static GPoint prv_gp(LfPoint p) { return GPoint(p.x, p.y); }

static void prv_layout(GRect bounds) {
  s_screen = (LfScreen){.w = bounds.size.w, .h = bounds.size.h, .round = PBL_IF_ROUND_ELSE(true, false),
                        .sin_fn = sin_lookup, .cos_fn = cos_lookup};
  lf_face_layout(&s_screen, &s_settings, s_font->digits, &s_layout);
}

// Draws a blade (part of a hand, or the pin) or its halo straight into the frame buffer, each pixel
// as src/c/core/hands.c shades it (ADR 0008).
static void prv_blade(GContext *ctx, const LfDisplayList *list, const LfOp *op) {
  const LfPoint *p = &list->points[op->first];
  const LfBlade *blade = &list->blades[op->value];
  GBitmap *frame = graphics_capture_frame_buffer(ctx);
  if (!frame) {
    return;
  }
  for (int y = p[0].y < 0 ? 0 : p[0].y; y < p[0].y + p[1].y && y < s_screen.h; y++) {
    const GBitmapDataRowInfo row = gbitmap_get_data_row_info(frame, y);
    const int from = p[0].x > row.min_x ? p[0].x : row.min_x;
    const int to = p[0].x + p[1].x - 1 < row.max_x ? p[0].x + p[1].x - 1 : row.max_x;
    for (int x = from; x <= to; x++) {
      row.data[x] = op->kind == LF_OP_HALO
          ? lf_blade_halo(blade, x, y, op->width, op->color, row.data[x])
          : lf_blade_shade(blade, x, y, op->width, op->color, (uint8_t)p[2].x, row.data[x]);
    }
  }
  graphics_release_frame_buffer(ctx, frame);
}

// The complication text an LF_OP_TEXT names: a slot's first line, then the slots' second lines.
static const char *prv_comp_text(int value) {
  return value < LF_SLOT_COUNT ? s_comps.text[value] : s_comps.below[value - LF_SLOT_COUNT];
}

static void prv_run(GContext *ctx, const LfDisplayList *list) {
  for (int i = 0; i < list->op_count; i++) {
    const LfOp *op = &list->ops[i];
    const LfPoint *p = &list->points[op->first];
    const GColor color = (GColor){.argb = op->color};
    switch (op->kind) {
      case LF_OP_RECT:
        graphics_context_set_fill_color(ctx, color);
        graphics_fill_rect(ctx, GRect(p[0].x, p[0].y, p[1].x, p[1].y), 0, GCornerNone);
        break;
      case LF_OP_LINE:
        graphics_context_set_stroke_color(ctx, color);
        graphics_context_set_stroke_width(ctx, op->width);
        graphics_draw_line(ctx, prv_gp(p[0]), prv_gp(p[1]));
        break;
      case LF_OP_BLADE:
      case LF_OP_HALO:
        prv_blade(ctx, list, op);
        break;
      case LF_OP_TEXT:
        graphics_context_set_text_color(ctx, color);
        graphics_draw_text(ctx, prv_comp_text(op->value), s_comp_fonts[s_comps.text_size[op->value % LF_SLOT_COUNT]],
                           GRect(p[0].x, p[0].y, p[1].x, p[1].y),
                           GTextOverflowModeFill, GTextAlignmentCenter, NULL);
        break;
      case LF_OP_ICON: {
        // A pixel picture, drawn a row's runs at a time.
        const LfIconBitmap *icon = lf_icon((LfIcon)op->value);
        for (int y = 0; icon && y < icon->h; y++) {
          for (int x = 0; x < icon->w;) {
            const char pixel = lf_icon_pixel(icon, x, y);
            int run = 1;
            while (x + run < icon->w && lf_icon_pixel(icon, x + run, y) == pixel) {
              run++;
            }
            if (pixel != '.') {
              graphics_context_set_fill_color(ctx, pixel == '#' ? color
                  : (GColor){.argb = (uint8_t)(pixel == 'o' ? p[1].x : p[1].y)});
              graphics_fill_rect(ctx, GRect(p[0].x + x, p[0].y + y, run, 1), 0, GCornerNone);
            }
            x += run;
          }
        }
        break;
      }
      case LF_OP_DIGIT:
        graphics_context_set_text_color(ctx, color);
        graphics_draw_text(ctx, s_digit_text[op->value], s_numeral_font, GRect(p[0].x, p[0].y, p[1].x, p[1].y),
                           GTextOverflowModeFill, GTextAlignmentLeft, NULL);
        break;
    }
  }
}

// The battery level; LF_SHOW_BATTERY=<percent> fakes one for screenshots.
static BatteryChargeState prv_battery(void) {
  BatteryChargeState state = battery_state_service_peek();
#ifdef LF_SHOW_BATTERY
  state.charge_percent = LF_SHOW_BATTERY;
  state.is_plugged = false;
#endif
  return state;
}

// Everything the complications can show, as of now.
static LfReadings prv_readings(void) {
  const BatteryChargeState battery = prv_battery();
#ifdef LF_COMP_SAMPLE
  LfReadings r = lf_sample_readings();
#ifndef LF_SHOW_BATTERY
  (void)battery;
#else
  r.battery = battery.charge_percent;
#endif
#else
  LfReadings r = {.day = s_now.tm_mday, .steps = -1, .heart_rate = LF_NO_READING, .temperature = LF_NO_READING,
                  .night = s_sun_down, .battery = battery.charge_percent, .plugged = battery.is_plugged};
  strftime(r.weekday, sizeof(r.weekday), "%a", &s_now);
  const time_t now = time(NULL);
  if (s_weather.temperature != LF_NO_READING && now - s_weather.time < LF_WEATHER_MAX_AGE) {
    r.temperature = s_weather.temperature;
    r.weather = s_weather.icon;
    r.rough_weather = s_weather.rough;
  }
#if defined(PBL_HEALTH)
  if (health_service_metric_accessible(HealthMetricStepCount, time_start_of_today(), now) &
      HealthServiceAccessibilityMaskAvailable) {
    r.steps = (int32_t)health_service_sum_today(HealthMetricStepCount);
  }
  // The system's latest measurement; LogFace never asks for faster sampling (C4).
  if (health_service_metric_accessible(HealthMetricHeartRateBPM, now, now) & HealthServiceAccessibilityMaskAvailable) {
    const HealthValue bpm = health_service_peek_current_value(HealthMetricHeartRateBPM);
    if (bpm > 0) {
      r.heart_rate = (int16_t)bpm;
    }
  }
#endif
#endif
  r.quiet_time = LF_SHOW_QUIET || quiet_time_is_active();
  return r;
}

static LfPoint prv_measure(const char *text, uint8_t size_id) {
  if (!text[0]) {
    return (LfPoint){0, 0};
  }
  const GSize size = graphics_text_layout_get_content_size(text, s_comp_fonts[size_id], GRect(0, 0, 140, 40),
                                                           GTextOverflowModeFill, GTextAlignmentCenter);
  return (LfPoint){size.w + 2, size.h};
}

static void prv_comp_texts(void) {
  const LfReadings readings = prv_readings();
  // Pebble's own Gothic Bold, drawn for these pixels.
  s_comp_fonts[LF_TEXT_SMALL] = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  s_comp_fonts[LF_TEXT_MEDIUM] = fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
  s_comp_fonts[LF_TEXT_LARGE] = fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD);
  lf_compose(&s_settings, s_screen.round, &readings, &s_comps);
  for (int slot = 0; slot < LF_SLOT_COUNT; slot++) {
    s_comps.size[slot] = prv_measure(s_comps.text[slot], s_comps.text_size[slot]);
    s_comps.below_size[slot] = prv_measure(s_comps.below[slot], s_comps.text_size[slot]);
  }
}

// Once a minute, and after a layout change: the texts, then where they go around the hands.
static void prv_update_complications(void) {
  prv_comp_texts();
  lf_face_place_complications(&s_screen, &s_settings, &s_layout, s_now.tm_hour, s_now.tm_min, &s_comps);
}

// Seconds between the second hand's jumps: longer when the battery is low (D11).
static int prv_second_step(void) {
  const BatteryChargeState battery = prv_battery();
  return battery.is_plugged ? 1 : lf_second_step(battery.charge_percent);
}

static int64_t prv_ms(void) {
  time_t s;
  uint16_t ms;
  time_ms(&s, &ms);
  return (int64_t)s * 1000 + ms;
}

static void prv_dial_update_proc(Layer *layer, GContext *ctx) {
  (void)layer;
  const int64_t started = prv_ms();
  graphics_context_set_antialiased(ctx, true);
  const LfFaceState state = {
    .hour = s_now.tm_hour, .minute = s_now.tm_min, .second = s_now.tm_sec - s_now.tm_sec % prv_second_step(),
    .connected = s_bt_connected && !LF_SHOW_DISCONNECTED,
  };
  lf_face_draw(&s_screen, &s_settings, s_theme, s_font->digits, &s_layout, &state, &s_comps, &s_list);
  prv_run(ctx, &s_list);
  static bool s_timed;
  if (!s_timed) {
    s_timed = true;
    APP_LOG(APP_LOG_LEVEL_INFO, "LogFace drew the face in %d ms", (int)(prv_ms() - started));
  }
#ifdef LF_DEBUG_INK
  graphics_context_set_stroke_color(ctx, GColorRed);
  graphics_context_set_stroke_width(ctx, 1);
  for (int i = 0; i < 12; i++) {
    graphics_draw_rect(ctx, GRect(s_layout.origin[i].x - 1, s_layout.origin[i].y - 1,
                                  s_layout.ink[i].width + 2, s_layout.ink[i].height + 2));
  }
#endif
}

static void prv_vibe(const uint32_t *segments, int count) {
  if (count > 0 && !quiet_time_is_active()) {
    vibes_enqueue_custom_pattern((VibePattern){.durations = segments, .num_segments = count});
  }
}

static void prv_battery_handler(BatteryChargeState charge) {
  (void)charge;
  prv_update_complications();
  layer_mark_dirty(s_dial_layer);
}

static void prv_connection_handler(bool connected) {
  s_bt_connected = connected;
  layer_mark_dirty(s_dial_layer);
  if (!connected && s_settings.vibe_disconnect) {
    static uint32_t segments[LF_VIBE_MAX_SEGMENTS];
    prv_vibe(segments, lf_disconnect_vibe_pattern(segments));
  }
}

// Feeds the ambient light the Health service has recorded since the last call to the theme's
// switches, minute by minute: the last hour at the start, so a restart forgets nothing. Returns
// how old the latest reading is, in minutes.
static int prv_feed_light(void) {
  static time_t s_from, s_latest;
#if defined(PBL_HEALTH)
  static HealthMinuteData s_minutes[60];
  // Whole minutes: the service returns nothing for a range that ends within one.
  time_t now = time(NULL);
  now -= now % SECONDS_PER_MINUTE;
  if (s_from < now - SECONDS_PER_HOUR || s_from > now) {
    s_from = now - SECONDS_PER_HOUR;
  }
  time_t start = s_from, end = now;
  const uint32_t count = end - start < SECONDS_PER_MINUTE
      ? 0 : health_service_get_minute_history(s_minutes, ARRAY_LENGTH(s_minutes), &start, &end);
  for (uint32_t i = 0; i < count; i++) {
    const LfLightLevel level = s_minutes[i].is_invalid ? LF_LIGHT_UNKNOWN : (LfLightLevel)s_minutes[i].light;
    lf_sun_update(&s_sun, level, s_settings.sun_minutes);
    lf_dark_update(&s_dark, level, s_settings.dark_minutes);
    if (level != LF_LIGHT_UNKNOWN) {
      s_latest = start + i * SECONDS_PER_MINUTE;
    }
  }
  if (count > 0) {
    s_from = end;
  }
#endif
  return s_latest ? (int)((time(NULL) - s_latest) / SECONDS_PER_MINUTE) : LF_LIGHT_STALE_MINUTES;
}

// The Night theme's red backlight. The system drops the tint when something else takes the
// screen, so it is set again whenever the face or the light comes back.
static void prv_update_backlight(void) {
  const bool red = s_settings.red_light && s_theme == LF_THEME_NIGHT;
  if (red) {
    light_set_color_rgb888(0xFF0000);
  } else if (s_red) {
    light_set_system_color();
  }
  s_red = red;
}

static void prv_backlight_handler(bool on) {
  if (on) {
    prv_update_backlight();
  }
}

static void prv_focus_handler(bool in_focus) {
  if (in_focus) {
    prv_update_backlight();
  }
}

// Which theme to show now: once a minute, and whenever settings or sun times change.
static void prv_update_theme(void) {
  const int minute_of_day = s_now.tm_hour * 60 + s_now.tm_min;
  s_sun_down = lf_is_night(minute_of_day, s_sunrise, s_sunset, s_settings.night_from * 15,
                           s_settings.night_to * 15);
  bool night = false;
  if (s_settings.theme_mode == LF_THEME_MODE_AUTO) {
    const int age = prv_feed_light();
    night = lf_night_theme(&s_dark, age, lf_is_night(minute_of_day, -1, -1, s_settings.night_from * 15,
                                                     s_settings.night_to * 15));
    static bool s_logged;
    if (!s_logged) {
      s_logged = true;
      APP_LOG(APP_LOG_LEVEL_INFO, "LogFace light: latest reading %d min old, dark %d, sun %d, night %d", age,
              s_dark.in_dark, s_sun.in_sun, night);
    }
  }
  s_theme = lf_active_theme((LfThemeMode)s_settings.theme_mode, night, &s_sun);
  prv_update_backlight();
}

static void prv_tick_handler(struct tm *tick_time, TimeUnits units_changed) {
  s_now = *tick_time;
  if (units_changed & MINUTE_UNIT) {
    prv_update_theme();
    prv_update_complications();
  }
  if ((units_changed & MINUTE_UNIT) || tick_time->tm_sec % prv_second_step() == 0) {
    layer_mark_dirty(s_dial_layer);
  }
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
  prv_layout(bounds);
  prv_update_complications();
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
#ifdef LF_TRACK
  s->track = LF_TRACK;
#endif
#ifdef LF_STACKED
  s->date_stacked = LF_STACKED;
#endif
#ifdef LF_TEXT_SIZES
  for (int slot = 0; slot < LF_SLOT_COUNT; slot++) {
    static const int k_place[LF_SLOT_COUNT] = {1000, 100, 10, 1};
    s->size[slot] = LF_TEXT_SIZES / k_place[slot] % 10;
  }
#endif
#ifdef LF_LEFT
  s->source[LF_SLOT_LEFT] = LF_LEFT;
#endif
#ifdef LF_QUIET_STYLE
  s->quiet_style = LF_QUIET_STYLE;
#endif
#ifdef LF_BATTERY_STYLE
  s->battery_style = LF_BATTERY_STYLE;
#endif
#ifdef LF_EDGES
  s->edges = LF_EDGES;
#endif
#ifdef LF_QUIET_ICON
  s->quiet_icon = LF_QUIET_ICON;
#endif
}

static void prv_load_settings(void) {
  lf_settings_defaults(&s_settings);
  uint8_t bytes[LF_SETTINGS_SIZE];
  if (persist_exists(LF_PERSIST_SETTINGS)) {
    const int length = persist_read_data(LF_PERSIST_SETTINGS, bytes, sizeof(bytes));
    lf_settings_decode(bytes, length, LF_FONT_COUNT, &s_settings);
  }
  prv_apply_preview_switches(&s_settings);
  if (persist_exists(LF_PERSIST_SUN)) {
    int16_t sun[2];
    if (persist_read_data(LF_PERSIST_SUN, sun, sizeof(sun)) == (int)sizeof(sun)) {
      s_sunrise = sun[0];
      s_sunset = sun[1];
    }
  }
  if (persist_exists(LF_PERSIST_WEATHER)) {
    LfWeather weather;
    if (persist_read_data(LF_PERSIST_WEATHER, &weather, sizeof(weather)) == (int)sizeof(weather) &&
        weather.icon < LF_ICON_COUNT) {
      s_weather = weather;
    }
  }
}

// Messages from the phone: the whole settings block (key SETTINGS), and today's sun times
// (SUNRISE, SUNSET, in minutes after local midnight), and the weather (TEMPERATURE in the user's
// units, WEATHER_ICON counted from LF_ICON_SUN or -1, WEATHER_ROUGH).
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
  Tuple *temperature = dict_find(iter, MESSAGE_KEY_TEMPERATURE), *icon = dict_find(iter, MESSAGE_KEY_WEATHER_ICON);
  Tuple *rough = dict_find(iter, MESSAGE_KEY_WEATHER_ROUGH);
  if (temperature && icon && rough) {
    const int32_t index = icon->value->int32;
    s_weather = (LfWeather){
      .time = (int32_t)time(NULL),
      .temperature = (int16_t)temperature->value->int32,
      .icon = index >= 0 && index < LF_ICON_COUNT - LF_ICON_SUN ? LF_ICON_SUN + index : LF_ICON_NONE,
      .rough = rough->value->int32 != 0,
    };
    persist_write_data(LF_PERSIST_WEATHER, &s_weather, sizeof(s_weather));
    changed = true;
  }
  if (changed) {
    prv_update_theme();
    prv_update_complications();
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
  APP_LOG(APP_LOG_LEVEL_INFO, "LogFace " LF_VERSION " on the watch");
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
  battery_state_service_subscribe(prv_battery_handler);
  backlight_service_subscribe(prv_backlight_handler);
  app_focus_service_subscribe_handlers((AppFocusHandlers){.did_focus = prv_focus_handler});

  app_message_register_inbox_received(prv_inbox);
  app_message_open(128, 64);
}

static void prv_deinit(void) {
  tick_timer_service_unsubscribe();
  connection_service_unsubscribe();
  battery_state_service_unsubscribe();
  backlight_service_unsubscribe();
  app_focus_service_unsubscribe();
  app_message_deregister_callbacks();
  window_destroy(s_window);
}

int main(void) {
  prv_init();
  app_event_loop();
  prv_deinit();
}
