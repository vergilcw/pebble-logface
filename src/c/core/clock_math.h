#pragma once
// Pure clock geometry: no Pebble UI calls, so it can be unit-tested on the host.
// Angles use the SDK convention: a full turn is LF_ANGLE_MAX (same value as TRIG_MAX_ANGLE),
// measured clockwise from 12 o'clock.
#include <stdint.h>

#define LF_ANGLE_MAX 0x10000

// Minute hand angle for a given minute (0-59) and second (0-59).
int32_t lf_minute_angle(int minute, int second);

// Hour hand angle for a given hour (0-23) and minute (0-59); moves smoothly between hours.
int32_t lf_hour_angle(int hour, int minute);

// Second hand angle for a given second (0-59).
int32_t lf_second_angle(int second);
