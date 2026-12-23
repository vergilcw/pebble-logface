#pragma once
// What the complication slots show for the settings and the current readings: texts, icons and
// the low-battery signs, without measuring or placing them (core/face.h does that). No Pebble
// calls and no C library, so the watch, the settings page's preview and the tests share it.
#include <stdbool.h>
#include <stdint.h>
#include "face.h"
#include "settings.h"

#define LF_NO_READING INT16_MIN

typedef struct {
  char weekday[LF_COMP_TEXT];   // as strftime's %a gives it
  uint8_t day;                  // of the month
  int32_t steps;                // -1: not available
  int16_t heart_rate;           // LF_NO_READING: not available
  int16_t temperature;          // in the user's units; LF_NO_READING: not available
  uint8_t weather;              // LfIcon by day, or LF_ICON_NONE
  bool rough_weather;
  bool night;
  uint8_t battery;              // percent
  bool plugged;
  bool quiet_time;
} LfReadings;

// Fills in the texts, icons and low-battery signs of `out`; its sizes, font and offsets are left
// as they are. A slot whose reading isn't available is empty.
void lf_compose(const LfSettings *settings, bool round, const LfReadings *readings, LfComplications *out);

// Fixed readings for screenshots and the settings page's preview.
LfReadings lf_sample_readings(void);
