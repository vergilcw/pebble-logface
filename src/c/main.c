// LogFace: analog dial (numerals, hour markers, minute ticks), hands, the Bluetooth center pin,
// themes and settings from the phone.
#include <pebble.h>
#include "core/clock_math.h"
#include "core/dial_layout.h"
#include "core/face.h"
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
// Complications (M6b, in progress): off until their settings land. LF_COMPLICATIONS=1 shows the
// watch's own readings; LF_COMP_SAMPLE=1 fixed sample texts, for screenshots.
#ifndef LF_COMPLICATIONS
#define LF_COMPLICATIONS 0
#endif
// The low-battery icon shows at or below this charge (C8); LF_SHOW_BATTERY=<percent> fakes a
// level for screenshots.
#define LF_BATTERY_THRESHOLD 30
// Icon styles, until the choice becomes a setting: LfIcon names from core/icons.h.
#define LF_QUIET_STYLE LF_ICON_QUIET_ZZ
#define LF_BATTERY_STYLE LF_ICON_MINI_1
// Heart rate in the left slot: a choice, off by default (LF_COMP_HEART=1 shows it).
#ifndef LF_COMP_HEART
#define LF_COMP_HEART 0
#endif
// Pebble Time 2's minute track (D13): LF_TRACK=1 shows it.
#ifndef LF_TRACK
#define LF_TRACK 0
#endif

// Anti-aliasing (blended edge pixels) for every drawing pass; LF_ANTIALIAS=0 draws crisp edges.
#ifndef LF_ANTIALIAS
#define LF_ANTIALIAS 1
#endif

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
static int16_t s_sunrise = -1, s_sunset = -1;    // minutes after local midnight; -1 unknown
static int s_loaded_font = -1, s_loaded_size = -1;

static LfScreen s_screen;
static LfFaceLayout s_layout;        // worked out once per layout change, not per redraw
static LfDisplayList s_list;
static LfComplications s_comps;
static GFont s_comp_font;
static const char *const s_digit_text[10] = {"0", "1", "2", "3", "4", "5", "6", "7", "8", "9"};

static GPoint prv_gp(LfPoint p) { return GPoint(p.x, p.y); }

static void prv_layout(GRect bounds) {
  s_screen = (LfScreen){.w = bounds.size.w, .h = bounds.size.h, .round = PBL_IF_ROUND_ELSE(true, false),
                        .sin_fn = sin_lookup, .cos_fn = cos_lookup, .track = LF_TRACK};
  lf_face_layout(&s_screen, &s_settings, s_font->digits, &s_layout);
}

// Round-capped strokes from point to point make smooth joins.
static void prv_outline(GContext *ctx, const LfPoint *points, int count) {
  for (int j = 0; j < count; j++) {
    graphics_draw_line(ctx, prv_gp(points[j]), prv_gp(points[(j + 1) % count]));
  }
}

static void prv_run(GContext *ctx, const LfDisplayList *list) {
  GPoint path_points[LF_HAND_MAX_POINTS];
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
      case LF_OP_POLYGON: {
        const int n = op->count < LF_HAND_MAX_POINTS ? op->count : LF_HAND_MAX_POINTS;
        for (int j = 0; j < n; j++) {
          path_points[j] = prv_gp(p[j]);
        }
        GPath path = {.num_points = n, .points = path_points};
        graphics_context_set_fill_color(ctx, color);
        gpath_draw_filled(ctx, &path);
        break;
      }
      case LF_OP_OUTLINE:
        graphics_context_set_stroke_color(ctx, color);
        graphics_context_set_stroke_width(ctx, op->width);
        prv_outline(ctx, p, op->count);
        break;
      case LF_OP_CIRCLE:
        graphics_context_set_fill_color(ctx, color);
        graphics_fill_circle(ctx, prv_gp(p[0]), op->value);
        break;
      case LF_OP_TEXT:
        graphics_context_set_text_color(ctx, color);
        graphics_draw_text(ctx, s_comps.text[op->value], s_comp_font, GRect(p[0].x, p[0].y, p[1].x, p[1].y),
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

// "4512" as "4,512".
static void prv_thousands(char *out, size_t size, int value) {
  if (value >= 1000) {
    snprintf(out, size, "%d,%03d", value / 1000, value % 1000);
  } else {
    snprintf(out, size, "%d", value);
  }
}

// Cuts a UTF-8 text to LF_COMP_MAX_CHARS characters (C12).
static void prv_limit(char *text) {
  int chars = 0;
  for (char *c = text; *c; c++) {
    if (((unsigned char)*c & 0xC0) != 0x80 && ++chars > LF_COMP_MAX_CHARS) {
      *c = '\0';
      return;
    }
  }
}

// The battery level for the low-battery icon; LF_SHOW_BATTERY=<percent> fakes one for screenshots.
static BatteryChargeState prv_battery(void) {
  BatteryChargeState state = battery_state_service_peek();
#ifdef LF_SHOW_BATTERY
  state.charge_percent = LF_SHOW_BATTERY;
  state.is_plugged = false;
#endif
  return state;
}

// The complications: date on the right, steps at the bottom, the temperature at the top once the
// phone sends it; the Quiet Time and low-battery icons (C8) in the left slot, which is empty
// while neither is lit.
static void prv_comp_texts(void) {
  memset(s_comps.text, 0, sizeof(s_comps.text));
  memset(s_comps.icon, 0, sizeof(s_comps.icon));
  memset(s_comps.badge, 0, sizeof(s_comps.badge));
  if (LF_COMPLICATIONS) {
#ifdef LF_COMP_SAMPLE
    strncpy(s_comps.text[LF_SLOT_TOP], "72\u00b0", LF_COMP_TEXT - 1);
    strncpy(s_comps.text[LF_SLOT_RIGHT], "MON 22", LF_COMP_TEXT - 1);
    strncpy(s_comps.text[LF_SLOT_BOTTOM], "4,512", LF_COMP_TEXT - 1);
    s_comps.badge[LF_SLOT_TOP][0] = LF_ICON_PARTLY_CLOUDY;
#if LF_COMP_HEART
    strncpy(s_comps.text[LF_SLOT_LEFT], "68", LF_COMP_TEXT - 1);
    s_comps.icon[LF_SLOT_LEFT] = LF_ICON_HEART;
#endif
#else
    strftime(s_comps.text[LF_SLOT_RIGHT], LF_COMP_TEXT, "%a %d", &s_now);
    for (char *c = s_comps.text[LF_SLOT_RIGHT]; *c; c++) {
      if (*c >= 'a' && *c <= 'z') {
        *c = (char)(*c - 'a' + 'A');
      }
    }
#if defined(PBL_HEALTH)
    prv_thousands(s_comps.text[LF_SLOT_BOTTOM], LF_COMP_TEXT, (int)health_service_sum_today(HealthMetricStepCount));
#if LF_COMP_HEART
    const time_t now = time(NULL);
    if (health_service_metric_accessible(HealthMetricHeartRateBPM, now, now) & HealthServiceAccessibilityMaskAvailable) {
      const HealthValue bpm = health_service_peek_current_value(HealthMetricHeartRateBPM);
      if (bpm > 0) {
        snprintf(s_comps.text[LF_SLOT_LEFT], LF_COMP_TEXT, "%d", (int)bpm);
        s_comps.icon[LF_SLOT_LEFT] = LF_ICON_HEART;
      }
    }
#endif
#endif
#endif
  }
  if (s_settings.quiet_icon && (LF_SHOW_QUIET || quiet_time_is_active())) {
    s_comps.badge[LF_SLOT_LEFT][0] = LF_QUIET_STYLE;
  }
  // Low battery, but not while charging: the system shows its own charging animation.
  const BatteryChargeState battery = prv_battery();
  if (!battery.is_plugged) {
    s_comps.badge[LF_SLOT_LEFT][1] = lf_battery_icon(LF_BATTERY_STYLE, battery.charge_percent, LF_BATTERY_THRESHOLD);
  }
  for (int slot = 0; slot < LF_SLOT_COUNT; slot++) {
    prv_limit(s_comps.text[slot]);
    GSize size = GSize(0, 0);
    if (s_comps.text[slot][0]) {
      size = graphics_text_layout_get_content_size(s_comps.text[slot], s_comp_font, GRect(0, 0, 120, 40),
                                                   GTextOverflowModeFill, GTextAlignmentCenter);
    }
    s_comps.size[slot] = (LfPoint){size.w + 2, size.h};
  }
}

// Once a minute, and after a layout change: the texts, then where they go around the hands.
static void prv_update_complications(void) {
  prv_comp_texts();
  lf_face_place_complications(&s_screen, &s_settings, &s_layout, s_now.tm_hour, s_now.tm_min, &s_comps);
}

static void prv_dial_update_proc(Layer *layer, GContext *ctx) {
  (void)layer;
  graphics_context_set_antialiased(ctx, LF_ANTIALIAS);
  const LfFaceState state = {
    .hour = s_now.tm_hour, .minute = s_now.tm_min, .second = s_now.tm_sec,
    .connected = s_bt_connected && !LF_SHOW_DISCONNECTED,
    .antialias = LF_ANTIALIAS,
  };
  lf_face_draw(&s_screen, &s_settings, s_theme, s_font->digits, &s_layout, &state, &s_comps, &s_list);
  prv_run(ctx, &s_list);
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
    prv_update_complications();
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
  s_comp_font = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  // Gothic 18 Bold's capitals and digits: 11 px tall, 9 px below the top of its text box.
  s_comps.ink_top = 9;
  s_comps.ink_height = 11;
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
  battery_state_service_subscribe(prv_battery_handler);

  app_message_register_inbox_received(prv_inbox);
  app_message_open(128, 64);
}

static void prv_deinit(void) {
  tick_timer_service_unsubscribe();
  connection_service_unsubscribe();
  battery_state_service_unsubscribe();
  app_message_deregister_callbacks();
  window_destroy(s_window);
}

int main(void) {
  prv_init();
  app_event_loop();
  prv_deinit();
}
