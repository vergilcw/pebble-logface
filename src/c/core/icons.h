#pragma once
// Small pixel icons beside or below complication texts: the heart before a heart rate, the Quiet
// Time, low-battery and weather icons (C8). No Pebble UI calls, so the watch and the settings
// page's preview draw the same pixels.
#include <stdbool.h>
#include <stdint.h>

typedef enum {
  LF_ICON_NONE,
  LF_ICON_HEART,              // before a heart rate
  // Quiet Time, one of:
  LF_ICON_QUIET_ZZ, LF_ICON_QUIET_MUTE,
  // Low battery, in three levels each (see lf_battery_icon):
  LF_ICON_BATTERY_1, LF_ICON_BATTERY_2, LF_ICON_BATTERY_3,     // an outline with segments
  LF_ICON_MINI_1, LF_ICON_MINI_2, LF_ICON_MINI_3,              // a smaller, solid battery
  LF_ICON_DOTS_1, LF_ICON_DOTS_2, LF_ICON_DOTS_3,              // three dots going out
  LF_ICON_BAR_1, LF_ICON_BAR_2, LF_ICON_BAR_3,                 // a hairline running down
  // Current weather. The phone picks one (src/pkjs/weather.js, same order), and whether its
  // filling is light (pleasant) or dark (storms, or rain likely).
  LF_ICON_SUN, LF_ICON_CLEAR_NIGHT, LF_ICON_PARTLY_CLOUDY, LF_ICON_PARTLY_CLOUDY_NIGHT, LF_ICON_CLOUDY,
  LF_ICON_FOG, LF_ICON_WIND, LF_ICON_LIGHT_RAIN, LF_ICON_HEAVY_RAIN, LF_ICON_THUNDERSTORM,
  LF_ICON_LIGHT_SNOW, LF_ICON_HEAVY_SNOW, LF_ICON_RAIN_AND_SNOW,
  LF_ICON_COUNT
} LfIcon;

#define LF_ICON_MAX_ROWS 13

typedef struct {
  uint8_t w, h;
  const char *rows[LF_ICON_MAX_ROWS];   // a picture (see lf_icon_pixel)
} LfIconBitmap;

// The icon's pixels, or NULL for LF_ICON_NONE.
const LfIconBitmap *lf_icon(LfIcon icon);

// The icon's pixel (x, y): '#' ink, 'o' filling, 'w' always light, '.' nothing.
char lf_icon_pixel(const LfIconBitmap *bitmap, int x, int y);

// The low-battery icon (C8) for a charge level, in the style whose emptiest icon is `first`
// (LF_ICON_BATTERY_1, LF_ICON_MINI_1, ...): none above `threshold` percent, else three levels:
// above 20 %, above 10 %, and 10 % or less.
LfIcon lf_battery_icon(LfIcon first, int percent, int threshold);
