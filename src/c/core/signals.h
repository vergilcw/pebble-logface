#pragma once
// Pure vibration timing: no Pebble UI calls, so it can be unit-tested on the host.
#include <stdbool.h>
#include <stdint.h>

// Hourly vibration: the hour (1-12) as one long pulse per three hours, then one short pulse per
// remaining hour, so it can be counted without looking: 7 is long, long, short; 12 is four longs.
#define LF_VIBE_LONG_MS 450
#define LF_VIBE_SHORT_MS 120
#define LF_VIBE_GAP_MS 250          // between pulses of a kind
#define LF_VIBE_GROUP_GAP_MS 700    // between the long pulses and the short ones
#define LF_VIBE_MAX_SEGMENTS 12     // on/off durations, enough for any hour

// Fills `segments` with alternating on/off durations in milliseconds (starting with on) for the
// hour of `hour24` (0-23, shown as 1-12). Returns the number of segments.
int lf_hour_vibe_pattern(int hour24, uint32_t segments[LF_VIBE_MAX_SEGMENTS]);

// Whether `hour24` is inside the window from `from` to `to` (hours 0-23, both included). A window
// that wraps past midnight (22 to 7) works; from == to is a single hour.
bool lf_hour_in_window(int hour24, int from, int to);

// Disconnect vibration: three quick pulses, distinct from the hourly pattern.
int lf_disconnect_vibe_pattern(uint32_t segments[LF_VIBE_MAX_SEGMENTS]);
