// Host-side unit tests for src/c/core. Run with: make test
#include <stdio.h>
#include "../src/c/core/clock_math.h"
#include "test_util.h"

static void test_minute_angle(void) {
  EXPECT_EQ(lf_minute_angle(0, 0), 0);
  EXPECT_EQ(lf_minute_angle(15, 0), LF_ANGLE_MAX / 4);
  EXPECT_EQ(lf_minute_angle(30, 0), LF_ANGLE_MAX / 2);
  EXPECT_EQ(lf_minute_angle(45, 0), LF_ANGLE_MAX * 3 / 4);
  EXPECT_EQ(lf_minute_angle(0, 30), LF_ANGLE_MAX / 120);
}

static void test_hour_angle(void) {
  EXPECT_EQ(lf_hour_angle(0, 0), 0);
  EXPECT_EQ(lf_hour_angle(12, 0), 0);
  EXPECT_EQ(lf_hour_angle(3, 0), LF_ANGLE_MAX / 4);
  EXPECT_EQ(lf_hour_angle(15, 0), LF_ANGLE_MAX / 4);
  EXPECT_EQ(lf_hour_angle(6, 0), LF_ANGLE_MAX / 2);
  // Half past three sits halfway between 3 and 4.
  EXPECT_EQ(lf_hour_angle(3, 30), LF_ANGLE_MAX / 4 + LF_ANGLE_MAX / 24);
}

static void test_second_angle(void) {
  EXPECT_EQ(lf_second_angle(0), 0);
  EXPECT_EQ(lf_second_angle(15), LF_ANGLE_MAX / 4);
}

int main(void) {
  test_minute_angle();
  test_hour_angle();
  test_second_angle();
  return test_report("clock_math");
}
