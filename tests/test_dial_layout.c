// Host-side unit tests for src/c/core/dial_layout. Run with: make test
#include <stdio.h>
#include "../src/c/core/dial_layout.h"
#include "test_util.h"

#define R LF_TRIG_RATIO
// sin/cos of 30 and 60 degrees, scaled.
#define S30 (R / 2)
#define C30 56755  // cos(30 deg) * 0xffff

static void test_circle_cardinals(void) {
  LfPoint c = {130, 130};
  LfPoint p = lf_ray_circle_point(c, 100, 0, R);   // 12 o'clock
  EXPECT_EQ(p.x, 130); EXPECT_EQ(p.y, 30);
  p = lf_ray_circle_point(c, 100, R, 0);           // 3 o'clock
  EXPECT_EQ(p.x, 230); EXPECT_EQ(p.y, 130);
  p = lf_ray_circle_point(c, 100, 0, -R);          // 6 o'clock
  EXPECT_EQ(p.x, 130); EXPECT_EQ(p.y, 230);
  p = lf_ray_circle_point(c, 100, -R, 0);          // 9 o'clock
  EXPECT_EQ(p.x, 30); EXPECT_EQ(p.y, 130);
}

static void test_rect_edges(void) {
  LfPoint c = {100, 114};
  LfPoint p = lf_ray_rect_point(c, 80, 90, 0, R);   // 12: top edge, centred
  EXPECT_EQ(p.x, 100); EXPECT_EQ(p.y, 24);
  p = lf_ray_rect_point(c, 80, 90, R, 0);           // 3: right edge, centred
  EXPECT_EQ(p.x, 180); EXPECT_EQ(p.y, 114);
  // 1 o'clock (30 deg) on a tall rectangle meets the top edge.
  p = lf_ray_rect_point(c, 80, 90, S30, C30);
  EXPECT_EQ(p.y, 24);
  EXPECT_NEAR(p.x, 100 + 52, 1);                    // 90 * tan(30) = 51.96
  // 2 o'clock (60 deg) meets the right edge.
  p = lf_ray_rect_point(c, 80, 90, C30, S30);
  EXPECT_EQ(p.x, 180);
  EXPECT_NEAR(p.y, 114 - 46, 1);                    // 80 / tan(60) = 46.19
  // 7 o'clock (210 deg) meets the bottom edge, left of centre.
  p = lf_ray_rect_point(c, 80, 90, -S30, -C30);
  EXPECT_EQ(p.y, 204);
  EXPECT_NEAR(p.x, 100 - 52, 1);
}

static void test_rect_numeral_hugs_edge(void) {
  // Emery: 200x228. A 12 box of half-size 20x15 with a 4 px margin sits at the top.
  LfPoint c = {100, 114};
  LfPoint p = lf_rect_numeral_center(c, 100, 114, 4, 20, 15, 0, R);
  EXPECT_EQ(p.x, 100); EXPECT_EQ(p.y, 4 + 15);
  // The 3 box touches the right margin.
  p = lf_rect_numeral_center(c, 100, 114, 4, 12, 15, R, 0);
  EXPECT_EQ(p.x, 200 - 4 - 12); EXPECT_EQ(p.y, 114);
}

static void test_round_numeral_inside_circle(void) {
  LfPoint c = {130, 130};
  // 12: the box's top edge is `inset` below the circle.
  LfPoint p = lf_round_numeral_center(c, 130, 20, 14, 12, 0, R);
  EXPECT_EQ(p.x, 130); EXPECT_EQ(p.y, 20 + 12);
  // 3: the box's right edge is `inset` inside the circle.
  p = lf_round_numeral_center(c, 130, 20, 14, 12, R, 0);
  EXPECT_EQ(p.x, 260 - 20 - 14); EXPECT_EQ(p.y, 130);
}

int main(void) {
  test_circle_cardinals();
  test_rect_edges();
  test_rect_numeral_hugs_edge();
  test_round_numeral_inside_circle();
  return test_report("dial_layout");
}
