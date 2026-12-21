#include "signals.h"

int lf_hour_vibe_pattern(int hour24, uint32_t segments[LF_VIBE_MAX_SEGMENTS]) {
  int hour = hour24 % 12;
  if (hour <= 0) {
    hour += 12;
  }
  const int longs = hour / 3, shorts = hour % 3;
  int n = 0;
  for (int i = 0; i < longs; i++) {
    if (n > 0) {
      segments[n++] = LF_VIBE_GAP_MS;
    }
    segments[n++] = LF_VIBE_LONG_MS;
  }
  for (int i = 0; i < shorts; i++) {
    if (n > 0) {
      segments[n++] = i == 0 && longs > 0 ? LF_VIBE_GROUP_GAP_MS : LF_VIBE_GAP_MS;
    }
    segments[n++] = LF_VIBE_SHORT_MS;
  }
  return n;
}

bool lf_hour_in_window(int hour24, int from, int to) {
  if (from <= to) {
    return hour24 >= from && hour24 <= to;
  }
  return hour24 >= from || hour24 <= to;     // wraps past midnight
}

int lf_disconnect_vibe_pattern(uint32_t segments[LF_VIBE_MAX_SEGMENTS]) {
  int n = 0;
  for (int i = 0; i < 3; i++) {
    if (n > 0) {
      segments[n++] = 100;
    }
    segments[n++] = 100;
  }
  return n;
}
