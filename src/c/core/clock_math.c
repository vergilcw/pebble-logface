#include "clock_math.h"

int32_t lf_minute_angle(int minute, int second) {
  return (int32_t)LF_ANGLE_MAX * (minute * 60 + second) / 3600;
}

int32_t lf_hour_angle(int hour, int minute) {
  return (int32_t)LF_ANGLE_MAX * ((hour % 12) * 60 + minute) / 720;
}

int32_t lf_second_angle(int second) {
  return (int32_t)LF_ANGLE_MAX * second / 60;
}
