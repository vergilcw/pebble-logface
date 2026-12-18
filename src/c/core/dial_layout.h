#pragma once
// Pure dial geometry: no Pebble UI calls, so it can be unit-tested on the host.
// Directions are given as (sin, cos) of the clock angle, scaled by LF_TRIG_RATIO
// (same value as the SDK's TRIG_MAX_RATIO). Screen y grows downward; 12 o'clock is up.
#include <stdint.h>

#define LF_TRIG_RATIO 0xffff

typedef struct {
  int16_t x;
  int16_t y;
} LfPoint;

// Point at distance `radius` from `center` along the clock direction.
LfPoint lf_ray_circle_point(LfPoint center, int16_t radius, int32_t sin_v, int32_t cos_v);

// Point where a ray from `center` along the clock direction meets the edge of the
// rectangle centred on `center` with half-width `half_w` and half-height `half_h`.
LfPoint lf_ray_rect_point(LfPoint center, int16_t half_w, int16_t half_h, int32_t sin_v, int32_t cos_v);

// Centre of a numeral box that hugs the screen edges on a rectangular display:
// the box (half-size box_hw x box_hh) sits `margin` pixels inside the screen
// (half-size screen_hw x screen_hh), along the clock direction.
LfPoint lf_rect_numeral_center(LfPoint center, int16_t screen_hw, int16_t screen_hh, int16_t margin,
                               int16_t box_hw, int16_t box_hh, int32_t sin_v, int32_t cos_v);

// Centre of a numeral box on a round display: the box sits `inset` pixels inside a
// circle of `radius`, measured to the box corner nearest the edge along the direction.
LfPoint lf_round_numeral_center(LfPoint center, int16_t radius, int16_t inset,
                                int16_t box_hw, int16_t box_hh, int32_t sin_v, int32_t cos_v);
