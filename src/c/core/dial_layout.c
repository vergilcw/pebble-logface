#include "dial_layout.h"

static int32_t prv_abs(int32_t v) { return v < 0 ? -v : v; }

LfPoint lf_ray_circle_point(LfPoint center, int16_t radius, int32_t sin_v, int32_t cos_v) {
  LfPoint p = {
    .x = (int16_t)(center.x + (int64_t)sin_v * radius / LF_TRIG_RATIO),
    .y = (int16_t)(center.y - (int64_t)cos_v * radius / LF_TRIG_RATIO),
  };
  return p;
}

LfPoint lf_ray_rect_point(LfPoint center, int16_t half_w, int16_t half_h, int32_t sin_v, int32_t cos_v) {
  const int32_t dx = sin_v;   // screen x direction
  const int32_t dy = -cos_v;  // screen y direction (down is positive)
  LfPoint p = center;
  // The ray leaves through a vertical side when |dx| * half_h > |dy| * half_w.
  if ((int64_t)prv_abs(dx) * half_h > (int64_t)prv_abs(dy) * half_w) {
    p.x = (int16_t)(center.x + (dx > 0 ? half_w : -half_w));
    p.y = (int16_t)(center.y + (int64_t)dy * half_w / prv_abs(dx));
  } else {
    p.y = (int16_t)(center.y + (dy > 0 ? half_h : -half_h));
    p.x = (int16_t)(center.x + (dy == 0 ? 0 : (int64_t)dx * half_h / prv_abs(dy)));
  }
  return p;
}

LfPoint lf_rect_numeral_center(LfPoint center, int16_t screen_hw, int16_t screen_hh, int16_t margin,
                               int16_t box_hw, int16_t box_hh, int32_t sin_v, int32_t cos_v) {
  return lf_ray_rect_point(center, screen_hw - margin - box_hw, screen_hh - margin - box_hh, sin_v, cos_v);
}

LfPoint lf_round_numeral_center(LfPoint center, int16_t radius, int16_t inset,
                                int16_t box_hw, int16_t box_hh, int32_t sin_v, int32_t cos_v) {
  // Distance from the box centre to its corner along the ray's quadrant, projected on the ray.
  const int64_t reach = ((int64_t)box_hw * prv_abs(sin_v) + (int64_t)box_hh * prv_abs(cos_v)) / LF_TRIG_RATIO;
  return lf_ray_circle_point(center, (int16_t)(radius - inset - reach), sin_v, cos_v);
}
