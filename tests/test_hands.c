// Host-side unit tests for src/c/core/hands. Run with: make test
#include "../src/c/core/hands.h"
#include "test_util.h"

#define R LF_TRIG_RATIO

static void bounds_of(const LfHandPart *p, int *x0, int *y0, int *x1, int *y1) {
  *x0 = *y0 = 10000;
  *x1 = *y1 = -10000;
  for (int i = 0; i < p->count; i++) {
    if (p->points[i].x < *x0) *x0 = p->points[i].x;
    if (p->points[i].x > *x1) *x1 = p->points[i].x;
    if (p->points[i].y < *y0) *y0 = p->points[i].y;
    if (p->points[i].y > *y1) *y1 = p->points[i].y;
  }
}

static void test_standard_hand_points_up(void) {
  LfHand h;
  lf_hand_build(LF_HANDS_STANDARD, LF_HAND_MINUTE, (LfPoint){100, 100}, 0, R, 80, &h);
  EXPECT_EQ(h.count, 1);
  EXPECT_EQ(h.parts[0].stroke, 0);
  int x0, y0, x1, y1;
  bounds_of(&h.parts[0], &x0, &y0, &x1, &y1);
  EXPECT_EQ(y0, 100 - 80);          // the tip is `length` above the pivot
  EXPECT_NEAR(y1, 100 + 3, 1);      // the round end sits over the pivot
  EXPECT_NEAR(x1 - x0, 7, 1);       // 7 px wide
  EXPECT_NEAR((x0 + x1) / 2, 100, 1);
}

static void test_hand_rotates(void) {
  LfHand h;
  // 3 o'clock: sin = 1, cos = 0; the hand points right.
  lf_hand_build(LF_HANDS_SWORD, LF_HAND_HOUR, (LfPoint){50, 60}, R, 0, 40, &h);
  int x0, y0, x1, y1;
  bounds_of(&h.parts[0], &x0, &y0, &x1, &y1);
  EXPECT_EQ(x1, 90);
  EXPECT_NEAR(x0, 50 - 6, 1);       // a short tail behind the pivot
  EXPECT_NEAR(y1 - y0, 11, 1);      // widest part of the blade
}

static void test_outline_hour_is_hollow(void) {
  LfHand h;
  lf_hand_build(LF_HANDS_OUTLINE, LF_HAND_HOUR, (LfPoint){0, 0}, 0, R, 50, &h);
  EXPECT_EQ(h.count, 2);
  EXPECT_EQ(h.parts[0].stroke, 0);   // stem: filled
  EXPECT_EQ(h.parts[1].stroke, 3);   // body: outline only, transparent inside
}

static void test_baton_has_lume(void) {
  LfHand h;
  lf_hand_build(LF_HANDS_BATON, LF_HAND_MINUTE, (LfPoint){0, 0}, 0, R, 50, &h);
  EXPECT_EQ(h.count, 2);
  EXPECT_EQ(h.parts[1].role, LF_ROLE_LUME);
}

static void test_every_style_builds(void) {
  for (int s = 0; s < LF_HANDS_STYLE_COUNT; s++) {
    for (int k = 0; k < 2; k++) {
      LfHand h;
      lf_hand_build((LfHandStyle)s, (LfHandKind)k, (LfPoint){100, 100}, 0, R, 60, &h);
      EXPECT_EQ(h.count > 0, 1);
      for (int i = 0; i < h.count; i++) {
        EXPECT_EQ(h.parts[i].count >= 3, 1);
        int x0, y0, x1, y1;
        bounds_of(&h.parts[i], &x0, &y0, &x1, &y1);
        EXPECT_EQ(y0 >= 100 - 60, 1);   // nothing reaches past the tip
      }
    }
  }
}

static void test_round_reach(void) {
  const LfRect boxes[] = {{90, 20, 20, 21}, {160, 90, 20, 21}};   // above and to the right
  // Nearest box point: (100, 40), 60 px above the centre (100, 100); 3 px gap.
  EXPECT_EQ(lf_round_hand_reach((LfPoint){100, 100}, boxes, 2, 130, 3), 57);
  EXPECT_EQ(lf_round_hand_reach((LfPoint){100, 100}, boxes, 0, 130, 3), 127);
}

static void test_rect_clearance(void) {
  // A 200 x 228 screen centred at (100, 114): a top numeral 24 px tall, a side numeral 18 px wide.
  const LfRect boxes[] = {{90, 2, 20, 24}, {2, 100, 18, 24}, {180, 100, 18, 24}};
  int16_t hw, hh;
  lf_rect_hand_clearance((LfPoint){100, 114}, boxes, 3, 100, 114, 3, &hw, &hh);
  EXPECT_EQ(hh, 114 - 26 - 3);
  EXPECT_EQ(hw, 100 - 20 - 3);
}

static void test_ray_rect_length(void) {
  EXPECT_EQ(lf_ray_rect_length(60, 80, 0, R), 80);       // 12 o'clock
  EXPECT_EQ(lf_ray_rect_length(60, 80, R, 0), 60);       // 3 o'clock
  // 45 degrees: through the vertical side at 60 px across, about 84.9 px out.
  EXPECT_NEAR(lf_ray_rect_length(60, 80, 46341, 46341), 84, 1);
}

int main(void) {
  test_standard_hand_points_up();
  test_hand_rotates();
  test_outline_hour_is_hollow();
  test_baton_has_lume();
  test_every_style_builds();
  test_round_reach();
  test_rect_clearance();
  test_ray_rect_length();
  return test_report("hands");
}
