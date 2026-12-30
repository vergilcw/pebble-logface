#include "settings.h"
#include "hands.h"
#include "icons.h"

void lf_settings_defaults(LfSettings *s) {
  *s = (LfSettings){
    .theme_mode = LF_THEME_MODE_AUTO,
    .sun_minutes = 5,
    .night_from = 20 * 4,        // 20:00
    .night_to = 7 * 4,           // 07:00
    .font = 2,                   // Orbitron Bold (scripts/numeral_fonts.py)
    .round_size = 0,
    .numerals = 1,
    .hand_shape = LF_SHAPE_STANDARD,
    .hour_fill = LF_FILL_SOLID,
    .minute_fill = LF_FILL_SOLID,
    .hand_width = LF_WIDTH_MEDIUM,
    .window_from = LF_WINDOW_START,
    .window_to = LF_WINDOW_END,
    .halo = 0,
    .seconds = LF_SECOND_OFF,
    .vibe_disconnect = 0,
    .vibe_hourly = 0,
    .hourly_from = 8,
    .hourly_to = 22,
    .quiet_icon = 1,
    .track = 1,
    .source = {LF_SOURCE_TEMPERATURE, LF_SOURCE_DATE, LF_SOURCE_STEPS, LF_SOURCE_OFF},
    .date_stacked = 1,
    // Digits are narrow and need the medium size; the date's capitals read well without it.
    .size = {LF_TEXT_MEDIUM, LF_TEXT_SMALL, LF_TEXT_MEDIUM, LF_TEXT_MEDIUM},
    .quiet_style = 0,
    .battery_style = LF_BATTERY_UPRIGHT,
    .open_pin = 1,
    .edges = LF_EDGES_LIGHT,
    .dark_minutes = 10,
    .red_light = 1,
  };
}

// A field's value if it is below `limit`, else the default.
static uint8_t prv_pick(uint8_t value, uint8_t limit, uint8_t fallback) {
  return value < limit ? value : fallback;
}

bool lf_settings_decode(const uint8_t *bytes, int length, int font_count, LfSettings *s) {
  if (bytes == 0 || length < LF_SETTINGS_MIN_SIZE || bytes[0] != LF_SETTINGS_MAGIC ||
      bytes[1] != LF_SETTINGS_VERSION) {
    return false;
  }
  LfSettings d;
  lf_settings_defaults(&d);
  const uint8_t *f = bytes + 2;
  LfSettings out = {
    .theme_mode = prv_pick(f[0], LF_THEME_MODE_COUNT, d.theme_mode),
    .sun_minutes = f[1] >= 1 && f[1] <= 60 ? f[1] : d.sun_minutes,
    .night_from = prv_pick(f[2], 96, d.night_from),
    .night_to = prv_pick(f[3], 96, d.night_to),
    .font = font_count > 0 ? prv_pick(f[4], (uint8_t)font_count, d.font) : f[4],
    .round_size = prv_pick(f[5], 3, d.round_size),
    .numerals = prv_pick(f[6], 2, d.numerals),
    .hand_shape = prv_pick(f[7], LF_SHAPE_COUNT, d.hand_shape),
    .hour_fill = prv_pick(f[8], LF_FILL_COUNT, d.hour_fill),
    .minute_fill = prv_pick(f[9], LF_FILL_COUNT, d.minute_fill),
    .hand_width = prv_pick(f[10], LF_WIDTH_COUNT, d.hand_width),
    .window_from = prv_pick(f[11], 100, d.window_from),
    .window_to = f[12] <= 100 ? f[12] : d.window_to,
    .halo = prv_pick(f[13], 2, d.halo),
    .seconds = prv_pick(f[14], LF_SECOND_COUNT, d.seconds),
    .vibe_disconnect = prv_pick(f[15], 2, d.vibe_disconnect),
    .vibe_hourly = prv_pick(f[16], 2, d.vibe_hourly),
    .hourly_from = prv_pick(f[17], 24, d.hourly_from),
    .hourly_to = prv_pick(f[18], 24, d.hourly_to),
    .quiet_icon = prv_pick(f[19], 2, d.quiet_icon),
    .track = prv_pick(f[20], 2, d.track),
    .source = {prv_pick(f[21], LF_SOURCE_COUNT, d.source[0]), prv_pick(f[22], LF_SOURCE_COUNT, d.source[1]),
               prv_pick(f[23], LF_SOURCE_COUNT, d.source[2]), prv_pick(f[24], LF_SOURCE_COUNT, d.source[3])},
    .date_stacked = prv_pick(f[25], 2, d.date_stacked),
    .quiet_style = prv_pick(f[27], 2, d.quiet_style),
    .battery_style = prv_pick(f[28], LF_BATTERY_STYLE_COUNT, d.battery_style),
    .open_pin = length > LF_SETTINGS_MIN_SIZE ? prv_pick(bytes[LF_SETTINGS_MIN_SIZE], 2, d.open_pin) : d.open_pin,
    .edges = length > LF_SETTINGS_MIN_SIZE + 1 ? prv_pick(bytes[LF_SETTINGS_MIN_SIZE + 1], LF_EDGES_COUNT, d.edges)
                                               : d.edges,
    .dark_minutes = d.dark_minutes,
    .red_light = d.red_light,
  };
  if (length > LF_SETTINGS_MIN_SIZE + 3) {
    const uint8_t minutes = bytes[LF_SETTINGS_MIN_SIZE + 2];
    out.dark_minutes = minutes >= 1 && minutes <= 60 ? minutes : d.dark_minutes;
    out.red_light = prv_pick(bytes[LF_SETTINGS_MIN_SIZE + 3], 2, d.red_light);
  }
  const uint8_t sizes = f[26];
  for (int slot = 0; slot < 4; slot++) {
    out.size[slot] = (sizes & 0xD0) == LF_SETTINGS_SIZES ? (sizes >> slot) & 1 : d.size[slot];
  }
  if ((sizes & 0xD0) == LF_SETTINGS_SIZES && (sizes & LF_SETTINGS_BOTTOM_LARGE)) {
    out.size[2] = LF_TEXT_LARGE;
  }
  if (out.window_from >= out.window_to) {
    out.window_from = d.window_from;
    out.window_to = d.window_to;
  }
  for (int t = 0; t < LF_THEME_COUNT; t++) {
    for (int i = 0; i < LF_EL_COUNT; i++) {
      const uint8_t c = f[LF_SETTINGS_FIELDS + t * LF_EL_COUNT + i];
      out.colors[t][i] = c >= 0xC0 ? c : 0;     // palette values are opaque (top bits 11)
    }
  }
  *s = out;
  return true;
}

int lf_settings_encode(const LfSettings *s, uint8_t bytes[LF_SETTINGS_SIZE]) {
  const uint8_t fields[LF_SETTINGS_FIELDS] = {
    s->theme_mode, s->sun_minutes, s->night_from, s->night_to, s->font, s->round_size,
    s->numerals, s->hand_shape, s->hour_fill, s->minute_fill, s->hand_width, s->window_from,
    s->window_to, s->halo, s->seconds, s->vibe_disconnect, s->vibe_hourly, s->hourly_from,
    s->hourly_to, s->quiet_icon, s->track, s->source[0], s->source[1], s->source[2], s->source[3],
    s->date_stacked,
    (uint8_t)(LF_SETTINGS_SIZES | (s->size[0] == LF_TEXT_MEDIUM) | (s->size[1] == LF_TEXT_MEDIUM) << 1 |
              (s->size[2] == LF_TEXT_MEDIUM) << 2 | (s->size[3] == LF_TEXT_MEDIUM) << 3 |
              (s->size[2] == LF_TEXT_LARGE ? LF_SETTINGS_BOTTOM_LARGE : 0)),
    s->quiet_style, s->battery_style,
  };
  bytes[0] = LF_SETTINGS_MAGIC;
  bytes[1] = LF_SETTINGS_VERSION;
  for (int i = 0; i < LF_SETTINGS_FIELDS; i++) {
    bytes[2 + i] = fields[i];
  }
  for (int t = 0; t < LF_THEME_COUNT; t++) {
    for (int i = 0; i < LF_EL_COUNT; i++) {
      bytes[2 + LF_SETTINGS_FIELDS + t * LF_EL_COUNT + i] = s->colors[t][i];
    }
  }
  bytes[LF_SETTINGS_MIN_SIZE] = s->open_pin;
  bytes[LF_SETTINGS_MIN_SIZE + 1] = s->edges;
  bytes[LF_SETTINGS_MIN_SIZE + 2] = s->dark_minutes;
  bytes[LF_SETTINGS_MIN_SIZE + 3] = s->red_light;
  return LF_SETTINGS_SIZE;
}

uint8_t lf_settings_color(const LfSettings *s, LfThemeId theme, LfElement element) {
  if ((unsigned)theme < LF_THEME_COUNT && (unsigned)element < LF_EL_COUNT &&
      s->colors[theme][element]) {
    return s->colors[theme][element];
  }
  return lf_theme_color(theme, element);
}
