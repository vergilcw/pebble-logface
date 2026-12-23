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
  // Low battery, in three levels each (see lf_battery_icon): an upright battery, three dots.
  LF_ICON_BATTERY_1, LF_ICON_BATTERY_2, LF_ICON_BATTERY_3, LF_ICON_DOTS_1, LF_ICON_DOTS_2, LF_ICON_DOTS_3,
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

// How a low battery shows (C8), at or below LF_BATTERY_LOW percent.
typedef enum { LF_BATTERY_UPRIGHT, LF_BATTERY_DOTS, LF_BATTERY_TICKS, LF_BATTERY_STYLE_COUNT } LfBatteryStyle;
#define LF_BATTERY_LOW 30

// The icon for a charge level, in three levels: above 20 %, above 10 %, and 10 % or less; none
// for a battery that isn't low, or for the ticks style.
LfIcon lf_battery_icon(LfBatteryStyle style, int percent);

// The ticks style: how many of the last ticks (from 4 minutes before 12 up to 12 itself) are
// gone, one more for every 6 % lost.
#define LF_BATTERY_TICK_COUNT 5
int lf_battery_ticks(int percent);

// Seconds between the second hand's jumps: 1, then 2 from 20 % down and 4 from 10 % down, as
// quartz watches show a weak battery; it also saves redraws.
int lf_second_step(int percent);
