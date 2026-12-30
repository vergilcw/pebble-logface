#pragma once
// User settings and their wire and storage format: no Pebble UI calls, so it can be unit-tested
// on the host. The phone's settings page sends all settings as one byte array (AppMessage key
// SETTINGS); the watch keeps the same bytes in persistent storage. The phone-side encoder
// (src/pkjs/settings.js) writes exactly this layout; tests/fixtures/settings_v2.json pins it.
//
// Layout, version 2 (one byte each unless noted):
//    0 'L'                 magic
//    1 2                   version
//    2 theme mode          LfThemeMode
//    3 sun minutes         minutes of full sun before the Dark theme (1-60)
//    4 night from          fallback night start, in quarter hours (0-95), when sun times are unknown
//    5 night to            fallback night end, in quarter hours
//    6 font                numeral font index (order in scripts/numeral_fonts.py)
//    7 round size          Pebble Round 2 numeral size, 0-2 (21, 24, 27 px)
//    8 numerals            0 off, 1 on
//    9 hand shape          LfHandShape
//   10 hour fill           LfHandFill
//   11 minute fill         LfHandFill
//   12 hand width          LfHandWidth
//   13 window from         percent of the hand's length
//   14 window to           percent
//   15 halo                0 off, 1 on (in the contrast color)
//   16 seconds             LfSecondStyle
//   17 vibrate on disconnect   0/1
//   18 vibrate hourly          0/1
//   19 hourly from         hour 0-23
//   20 hourly to           hour 0-23
//   21 Quiet Time icon     0/1
//   22 minute track       0/1, Pebble Time 2 (D13)
//   23..26 sources        LfSource of the top, right, bottom and left slots
//   27 stacked date       0/1: the weekday over the day
//   28 text sizes         16 + a bit for each slot whose text is medium, else small (1 top, 2 right,
//                         4 bottom, 8 left), + 32 if the bottom one is large; any other value: the
//                         default sizes
//   29 Quiet Time style   0 Zz, 1 muted speaker
//   30 low battery style  LfBatteryStyle
//   31..66 colors          per theme (Light, Dark, Night), one per LfElement: 0 = the theme's own
//                         color, else a palette value (argb). Overrides are per theme, so a change
//                         to the Light look leaves the Dark and Night looks as they are.
//   67 center pin         0 filled while the phone is connected and open when not, 1 the reverse.
//   68 edges              LfEdges: how soft the hands' edges are
//   69 dark minutes       minutes of darkness before the Night theme (1-60)
//   70 red light          0/1: a red backlight with the Night theme
//                         Bytes from 67 on were added later: without them they take their defaults.
#include <stdbool.h>
#include <stdint.h>
#include "theme.h"

#define LF_SETTINGS_MAGIC 'L'
#define LF_SETTINGS_VERSION 2
#define LF_SETTINGS_FIELDS 29
#define LF_SETTINGS_SIZES 16      // marks the text sizes byte
#define LF_SETTINGS_BOTTOM_LARGE 32
#define LF_SETTINGS_MIN_SIZE (2 + LF_SETTINGS_FIELDS + LF_THEME_COUNT * LF_EL_COUNT)
#define LF_SETTINGS_SIZE (LF_SETTINGS_MIN_SIZE + 4)

// What a complication slot shows (C3). The status icons join the left slot whatever it shows.
typedef enum {
  LF_SOURCE_OFF, LF_SOURCE_TEMPERATURE, LF_SOURCE_DATE, LF_SOURCE_STEPS, LF_SOURCE_HEART, LF_SOURCE_BATTERY,
  LF_SOURCE_COUNT
} LfSource;

// Pebble's Gothic Bold 18, 24 and 28.
typedef enum { LF_TEXT_SMALL, LF_TEXT_MEDIUM, LF_TEXT_LARGE, LF_TEXT_COUNT } LfTextSize;

typedef struct {
  uint8_t theme_mode;
  uint8_t sun_minutes;
  uint8_t night_from;       // quarter hours
  uint8_t night_to;
  uint8_t font;
  uint8_t round_size;
  uint8_t numerals;
  uint8_t hand_shape;
  uint8_t hour_fill;
  uint8_t minute_fill;
  uint8_t hand_width;
  uint8_t window_from;
  uint8_t window_to;
  uint8_t halo;
  uint8_t seconds;
  uint8_t vibe_disconnect;
  uint8_t vibe_hourly;
  uint8_t hourly_from;
  uint8_t hourly_to;
  uint8_t quiet_icon;
  uint8_t track;
  uint8_t source[4];        // LfSource by LfSlot: top, right, bottom, left
  uint8_t date_stacked;
  uint8_t size[4];          // LfTextSize by LfSlot; large at the bottom only
  uint8_t quiet_style;
  uint8_t battery_style;    // LfBatteryStyle
  uint8_t open_pin;         // the center pin is open while connected, filled when not
  uint8_t edges;            // LfEdges
  uint8_t dark_minutes;
  uint8_t red_light;
  uint8_t colors[LF_THEME_COUNT][LF_EL_COUNT];   // 0: the theme's own color
} LfSettings;

// The shipped defaults (requirements §5).
void lf_settings_defaults(LfSettings *s);

// Reads settings from bytes. Returns false (leaving *s untouched) unless the bytes are a known
// version; out-of-range values fall back to their defaults. `font_count` bounds the font index.
bool lf_settings_decode(const uint8_t *bytes, int length, int font_count, LfSettings *s);

// Writes settings as bytes; returns the length (LF_SETTINGS_SIZE).
int lf_settings_encode(const LfSettings *s, uint8_t bytes[LF_SETTINGS_SIZE]);

// The color to draw an element with in a theme: its override if set, else the theme's color.
uint8_t lf_settings_color(const LfSettings *s, LfThemeId theme, LfElement element);
