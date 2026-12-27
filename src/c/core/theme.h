#pragma once
// Themes and automatic theme switching: no Pebble UI calls, so it can be unit-tested on the host.
// Colors are 8-bit Pebble palette values (GColor8.argb: 0b11RRGGBB).
#include <stdbool.h>
#include <stdint.h>

typedef enum {
  LF_EL_DIAL,             // background
  LF_EL_NUMERALS,
  LF_EL_MARKERS,          // hour markers
  LF_EL_TICKS,            // minute ticks
  LF_EL_HOUR,             // hour hand: frame and stems
  LF_EL_HOUR_INTERIOR,    // hour hand: inside the frame (lume unless set otherwise)
  LF_EL_MINUTE,
  LF_EL_MINUTE_INTERIOR,
  LF_EL_SECOND,
  LF_EL_PIN,              // center pin
  LF_EL_QUIET,            // Quiet Time icon
  LF_EL_CONTRAST,         // halo around hands and the ring around the pin
  LF_EL_COUNT
} LfElement;

typedef enum { LF_THEME_LIGHT, LF_THEME_DARK, LF_THEME_NIGHT, LF_THEME_COUNT } LfThemeId;

typedef enum {
  LF_THEME_MODE_AUTO,     // Light by day, Dark in sustained full sun, Night from sunset to sunrise
  LF_THEME_MODE_LIGHT,
  LF_THEME_MODE_DARK,
  LF_THEME_MODE_NIGHT,
  LF_THEME_MODE_COUNT
} LfThemeMode;

// Palette values used by the built-in themes.
#define LF_ARGB_BLACK 0xC0
#define LF_ARGB_WHITE 0xFF
#define LF_ARGB_LIGHT_GRAY 0xEA
#define LF_ARGB_DARK_GRAY 0xD5
#define LF_ARGB_DUKE_BLUE 0xC2
#define LF_ARGB_COBALT_BLUE 0xC6
#define LF_ARGB_VERY_LIGHT_BLUE 0xD7
#define LF_ARGB_PICTON_BLUE 0xDB
#define LF_ARGB_PASTEL_YELLOW 0xFE
#define LF_ARGB_DARK_CANDY_APPLE_RED 0xE0
#define LF_ARGB_RED 0xF0

// The built-in theme's color for an element.
uint8_t lf_theme_color(LfThemeId theme, LfElement element);

// Ambient light, as the Health service reports it each minute (AmbientLightLevel).
typedef enum {
  LF_LIGHT_UNKNOWN, LF_LIGHT_VERY_DARK, LF_LIGHT_DARK, LF_LIGHT_LIGHT, LF_LIGHT_VERY_LIGHT
} LfLightLevel;

// Whether the watch is in full sun, with hysteresis: it goes Dark after `minutes` consecutive
// minutes at the brightest level and back after as many minutes below it. Unknown readings
// change nothing.
typedef struct {
  uint8_t sun_minutes;
  uint8_t shade_minutes;
  bool in_sun;
} LfSunState;

void lf_sun_update(LfSunState *state, LfLightLevel level, uint8_t minutes);

// Whether it is night: between sunset and sunrise (minutes after local midnight) when they are
// known (>= 0), otherwise in the fallback window night_from..night_to (minutes, may wrap).
bool lf_is_night(int minute_of_day, int sunrise, int sunset, int night_from, int night_to);

// The theme to show: a fixed mode's theme, or for LF_THEME_MODE_AUTO, Night at night, Dark in
// sustained full sun, Light otherwise.
LfThemeId lf_active_theme(LfThemeMode mode, bool night, const LfSunState *sun);
