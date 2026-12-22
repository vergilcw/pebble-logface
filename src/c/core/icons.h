#pragma once
// Small pixel icons beside or below complication texts: the heart before a heart rate, the Quiet
// Time moon and the low-battery icon (C8, C9). No Pebble UI calls, so the watch and the settings
// page's preview draw the same pixels.
#include <stdbool.h>
#include <stdint.h>

typedef enum {
  LF_ICON_NONE,
  LF_ICON_HEART,              // before a heart rate
  LF_ICON_MOON,               // Quiet Time
  LF_ICON_BATTERY_1,          // low battery: one segment left (10 % or less)
  LF_ICON_BATTERY_2,          // two segments (11-20 %)
  LF_ICON_BATTERY_3,          // three segments (21 % to the threshold)
  LF_ICON_BATTERY_CHARGING,   // charging, whatever the level
  LF_ICON_COUNT
} LfIcon;

#define LF_ICON_MAX_ROWS 11

typedef struct {
  uint8_t w, h;
  const char *rows[LF_ICON_MAX_ROWS];   // a picture: '#' for a set pixel
} LfIconBitmap;

// The icon's pixels, or NULL for LF_ICON_NONE.
const LfIconBitmap *lf_icon(LfIcon icon);

// Whether the icon's pixel (x, y) is set.
bool lf_icon_pixel(const LfIconBitmap *bitmap, int x, int y);

// The low-battery icon for a charge level (C8, C9): none above `threshold` percent unless
// charging; while charging, the charging icon at any level.
LfIcon lf_battery_icon(int percent, bool charging, int threshold);
