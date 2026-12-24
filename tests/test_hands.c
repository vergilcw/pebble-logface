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
  lf_hand_build(LF_SHAPE_STANDARD, LF_HAND_MINUTE, LF_FILL_SOLID, LF_WIDTH_MEDIUM, (LfPoint){100, 100}, 0, R, 80, &h);
  EXPECT_EQ(h.count, 2);                             // the outline, then the solid inside over it
  EXPECT_EQ(h.parts[0].fill, LF_PAINT_OUTLINE);
  EXPECT_EQ(h.parts[1].fill, LF_PAINT_HAND);
  EXPECT_EQ(h.halo_count, 1);
  int x0, y0, x1, y1;
  bounds_of(&h.parts[0], &x0, &y0, &x1, &y1);
  EXPECT_EQ(y0, 100 - 80);                  // the tip is `length` above the pivot
  EXPECT_NEAR(y1, 100 + LF_HAND_TAIL, 1);   // the standard tail behind the pivot
  EXPECT_NEAR(x1 - x0, 7, 1);               // 7 px wide at medium width
  EXPECT_NEAR((x0 + x1) / 2, 100, 1);
}

static void test_hand_rotates(void) {
  LfHand h;
  // 3 o'clock: sin = 1, cos = 0; the hand points right.
  lf_hand_build(LF_SHAPE_SWORD, LF_HAND_HOUR, LF_FILL_SOLID, LF_WIDTH_MEDIUM, (LfPoint){50, 60}, R, 0, 40, &h);
  int x0, y0, x1, y1;
  bounds_of(&h.parts[0], &x0, &y0, &x1, &y1);
  EXPECT_EQ(x1, 90);
  EXPECT_NEAR(x0, 50 - LF_HAND_TAIL, 1);
  EXPECT_NEAR(y1 - y0, 11, 1);              // widest part of the blade
}

static void test_fills(void) {
  LfHand h;
  lf_hand_build(LF_SHAPE_BATON, LF_HAND_HOUR, LF_FILL_HOLLOW, LF_WIDTH_MEDIUM, (LfPoint){0, 0}, 0, R, 50, &h);
  EXPECT_EQ(h.count, 2);                            // two halves of a frame; no fill inside
  EXPECT_EQ(h.parts[0].fill, LF_PAINT_OUTLINE);
  EXPECT_EQ(h.parts[1].fill, LF_PAINT_OUTLINE);
  lf_hand_build(LF_SHAPE_BATON, LF_HAND_HOUR, LF_FILL_LUME, LF_WIDTH_MEDIUM, (LfPoint){0, 0}, 0, R, 50, &h);
  EXPECT_EQ(h.count, 2);
  EXPECT_EQ(h.parts[0].fill, LF_PAINT_OUTLINE);
  EXPECT_EQ(h.parts[1].fill, LF_PAINT_LUME);
}

static void test_hollow_has_heavy_end(void) {
  for (int k = 0; k < 2; k++) {
    for (int shape = 0; shape < LF_SHAPE_COUNT; shape++) {
      LfHand h;
      lf_hand_build((LfHandShape)shape, (LfHandKind)k, LF_FILL_HOLLOW, LF_WIDTH_MEDIUM, (LfPoint){100, 100},
                    0, R, 70, &h);
      // The last two parts are the frame's halves; the window's end is where the second half
      // turns back from the outer edge, at least a few pixels short of the tip.
      const LfHandPart *half = &h.parts[h.count - 1];
      int window_top = 10000;
      int outer_points = 0;
      for (int i = 0; i < half->count; i++) {
        if (half->points[i].y == 100 - 70) {
          outer_points = i + 1;        // past the tip of the outer edge
        }
      }
      for (int i = outer_points; i < half->count; i++) {
        if (half->points[i].y < window_top) window_top = half->points[i].y;
      }
      EXPECT_EQ(window_top - (100 - 70) >= 6, 1);  // a solid outer end
    }
  }
}

// The window part of a hollow hand's right half: the points after the outer edge's tip.
static void window_extent(const LfHand *h, int tip_y, int *top, int *bottom, int *flat_top) {
  const LfHandPart *half = &h->parts[h->count - 1];
  int start = 0;
  for (int i = 0; i < half->count; i++) {
    if (half->points[i].y == tip_y) start = i + 1;
  }
  *top = 10000; *bottom = -10000; *flat_top = 0;
  for (int i = start; i < half->count; i++) {
    if (half->points[i].y < *top) { *top = half->points[i].y; *flat_top = 1; }
    else if (half->points[i].y == *top) (*flat_top)++;
    if (half->points[i].y > *bottom) *bottom = half->points[i].y;
  }
}

static void test_window_range(void) {
  LfHand h;
  int top, bottom, flat;
  // Baton, 100 px, window 10-75 %: from 10 px to 75 px out from the pivot, straight ends.
  lf_hand_build_window(LF_SHAPE_BATON, LF_HAND_HOUR, LF_FILL_HOLLOW, LF_WIDTH_MEDIUM, 10, 75,
                       (LfPoint){100, 200}, 0, R, 100, &h);
  window_extent(&h, 100, &top, &bottom, &flat);
  EXPECT_EQ(top, 200 - 75);
  EXPECT_EQ(bottom, 200 - 10);
  EXPECT_EQ(flat >= 2, 1);                          // a straight end: two points level at the top
  // 30-90 %: a longer solid root, a shorter solid end.
  lf_hand_build_window(LF_SHAPE_BATON, LF_HAND_HOUR, LF_FILL_HOLLOW, LF_WIDTH_MEDIUM, 30, 90,
                       (LfPoint){100, 200}, 0, R, 100, &h);
  window_extent(&h, 100, &top, &bottom, &flat);
  EXPECT_EQ(top, 200 - 90);
  EXPECT_EQ(bottom, 200 - 30);
  // Standard: a pill-shaped window within the range, its rounded end narrower than its body.
  lf_hand_build_window(LF_SHAPE_STANDARD, LF_HAND_HOUR, LF_FILL_HOLLOW, LF_WIDTH_LARGE, 10, 75,
                       (LfPoint){100, 200}, 0, R, 100, &h);
  window_extent(&h, 100, &top, &bottom, &flat);
  EXPECT_NEAR(top, 200 - 75, 1);
  EXPECT_NEAR(bottom, 200 - 10, 1);
  EXPECT_EQ(flat <= 2, 1);
  // Sword: straight-ended window; its sides stay inside the blade.
  lf_hand_build_window(LF_SHAPE_SWORD, LF_HAND_HOUR, LF_FILL_HOLLOW, LF_WIDTH_MEDIUM, 10, 75,
                       (LfPoint){100, 200}, 0, R, 100, &h);
  window_extent(&h, 100, &top, &bottom, &flat);
  EXPECT_EQ(top, 200 - 75);
  EXPECT_EQ(flat >= 2, 1);
  // Solid hands ignore the range.
  lf_hand_build_window(LF_SHAPE_BATON, LF_HAND_HOUR, LF_FILL_SOLID, LF_WIDTH_MEDIUM, 10, 75,
                       (LfPoint){100, 200}, 0, R, 100, &h);
  int x0, y0, x1, y1;
  bounds_of(&h.parts[1], &x0, &y0, &x1, &y1);
  EXPECT_NEAR(y0, 200 - 100 + 2, 1);               // the solid inside runs to the frame at the tip
}

static void test_paddle_parts(void) {
  LfHand h;
  lf_hand_build(LF_SHAPE_PADDLE, LF_HAND_HOUR, LF_FILL_HOLLOW, LF_WIDTH_MEDIUM, (LfPoint){0, 0}, 0, R, 50, &h);
  EXPECT_EQ(h.count, 3);                           // stem, two halves of the frame
  EXPECT_EQ(h.parts[0].fill, LF_PAINT_HAND);
  lf_hand_build(LF_SHAPE_PADDLE, LF_HAND_MINUTE, LF_FILL_HOLLOW, LF_WIDTH_MEDIUM, (LfPoint){0, 0}, 0, R, 50, &h);
  EXPECT_EQ(h.count, 3);                           // the same: no taper into the paddle
  EXPECT_EQ(h.halo_count, 2);
}

static void test_second_hand(void) {
  LfHand h;
  lf_second_build(LF_SECOND_OFF, (LfPoint){100, 100}, 0, R, 70, &h);
  EXPECT_EQ(h.count, 0);
  lf_second_build(LF_SECOND_STRAIGHT, (LfPoint){100, 100}, 0, R, 70, &h);
  EXPECT_EQ(h.count, 1);
  int x0, y0, x1, y1;
  bounds_of(&h.parts[0], &x0, &y0, &x1, &y1);
  EXPECT_EQ(y0, 30);
  EXPECT_NEAR(y1, 100 + LF_SECOND_TAIL, 1);       // counterweight
  EXPECT_NEAR(x1 - x0, 2, 1);                      // narrow
  lf_second_build(LF_SECOND_DIAMOND, (LfPoint){100, 100}, 0, R, 70, &h);
  EXPECT_EQ(h.count, 2);
  bounds_of(&h.parts[0], &x0, &y0, &x1, &y1);
  EXPECT_NEAR(y0, 100 - 53, 1);                    // the needle stops inside the diamond
  bounds_of(&h.parts[1], &x0, &y0, &x1, &y1);
  EXPECT_EQ(y0, 30);                               // the diamond takes the tip
  EXPECT_NEAR(y1, 100 - 50, 1);
  EXPECT_NEAR(x1 - x0, 10, 1);
  lf_second_build(LF_SECOND_CIRCLE, (LfPoint){100, 100}, 0, R, 70, &h);
  EXPECT_EQ(h.count, 2);
  bounds_of(&h.parts[0], &x0, &y0, &x1, &y1);
  EXPECT_EQ(y0, 30);                               // the needle runs on to the tip
  bounds_of(&h.parts[1], &x0, &y0, &x1, &y1);
  EXPECT_NEAR((y0 + y1) / 2, 100 - 56, 1);          // the disc is set back to 80 %
  EXPECT_NEAR(x1 - x0, LF_SECOND_DISC, 1);
  EXPECT_NEAR(y1 - y0, LF_SECOND_DISC, 1);
  EXPECT_EQ(h.halo_count, 2);
}

static void test_widths(void) {
  int w[LF_WIDTH_COUNT];
  for (int i = 0; i < LF_WIDTH_COUNT; i++) {
    LfHand h;
    lf_hand_build(LF_SHAPE_BATON, LF_HAND_MINUTE, LF_FILL_SOLID, (LfHandWidth)i, (LfPoint){100, 100}, 0, R, 60, &h);
    int x0, y0, x1, y1;
    bounds_of(&h.parts[0], &x0, &y0, &x1, &y1);
    w[i] = x1 - x0;
  }
  // Only the widest part grows: a hollow hand's frame and a tapered hand's root keep their size.
  int frame[LF_WIDTH_COUNT], root[LF_WIDTH_COUNT];
  for (int i = 0; i < LF_WIDTH_COUNT; i++) {
    LfHand h;
    lf_hand_build(LF_SHAPE_BATON, LF_HAND_HOUR, LF_FILL_HOLLOW, (LfHandWidth)i, (LfPoint){100, 100}, 0, R, 60, &h);
    int outer = 0, inner = 1000;
    const LfHandPart *half = &h.parts[1];
    for (int j = 0; j < half->count; j++) {
      const int x = half->points[j].x - 100;
      outer = x > outer ? x : outer;
      inner = x > 1 && x < inner ? x : inner;
    }
    frame[i] = outer - inner;
    lf_hand_build(LF_SHAPE_SWORD, LF_HAND_HOUR, LF_FILL_SOLID, (LfHandWidth)i, (LfPoint){100, 100}, 0, R, 60, &h);
    root[i] = 0;
    for (int j = 0; j < h.parts[0].count; j++) {
      if (h.parts[0].points[j].y > 100 && h.parts[0].points[j].x - 100 > root[i]) {
        root[i] = h.parts[0].points[j].x - 100;
      }
    }
  }
  EXPECT_NEAR(frame[LF_WIDTH_SMALL], 2, 1);
  EXPECT_NEAR(frame[LF_WIDTH_LARGE], 2, 1);
  EXPECT_EQ(root[LF_WIDTH_SMALL], root[LF_WIDTH_LARGE]);
  EXPECT_EQ(w[LF_WIDTH_SMALL] < w[LF_WIDTH_MEDIUM], 1);
  EXPECT_EQ(w[LF_WIDTH_MEDIUM] < w[LF_WIDTH_LARGE], 1);
}

static void test_every_shape_has_the_same_reach(void) {
  for (int s = 0; s < LF_SHAPE_COUNT; s++) {
    for (int k = 0; k < 2; k++) {
      for (int fill = 0; fill < LF_FILL_COUNT; fill++) {
        LfHand h;
        lf_hand_build((LfHandShape)s, (LfHandKind)k, (LfHandFill)fill, LF_WIDTH_MEDIUM, (LfPoint){100, 100}, 0, R, 60, &h);
        EXPECT_EQ(h.count > 0, 1);
        int top = 10000, bottom = -10000;
        for (int i = 0; i < h.count; i++) {
          EXPECT_EQ(h.parts[i].count >= 3, 1);
          int x0, y0, x1, y1;
          bounds_of(&h.parts[i], &x0, &y0, &x1, &y1);
          if (y0 < top) top = y0;
          if (y1 > bottom) bottom = y1;
        }
        EXPECT_EQ(top, 100 - 60);                     // every tip at the full reach
        EXPECT_NEAR(bottom, 100 + LF_HAND_TAIL, 1);   // every tail the same
      }
    }
  }
}

// The halves of a hollow pointed hand meet on the axis at the tip, without crossing into two ears.
static void test_sharp_tips(void) {
  static const LfHandShape k_pointed[] = {LF_SHAPE_SWORD, LF_SHAPE_ALPHA, LF_SHAPE_DAUPHINE, LF_SHAPE_PENCIL};
  for (int i = 0; i < 4; i++) {
    for (int end = 50; end <= 100; end += 25) {
      LfHand h;
      lf_hand_build_window(k_pointed[i], LF_HAND_HOUR, LF_FILL_HOLLOW, LF_WIDTH_MEDIUM, 10, (uint8_t)end,
                           (LfPoint){100, 100}, 0, R, 60, &h);
      EXPECT_EQ(h.count, 2);
      for (int half = 0; half < 2; half++) {
        for (int j = 0; j < h.parts[half].count; j++) {
          if (h.parts[half].points[j].y <= 100 - 59) {
            EXPECT_EQ(h.parts[half].points[j].x, 100);
          }
        }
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

static void test_oval_caps_corners(void) {
  EXPECT_EQ(lf_ray_oval_length(60, 80, 0, R), 80);
  EXPECT_EQ(lf_ray_oval_length(60, 80, R, 0), 60);
  // 45 degrees: 60 * 80 / sqrt(60^2 + 80^2) / sin(45) ... r = 1 / sqrt((s/60)^2 + (c/80)^2) = 67.9.
  EXPECT_NEAR(lf_ray_oval_length(60, 80, 46341, 46341), 67, 1);
  // The hand reach: the rectangle along the axes, the larger oval towards the corners.
  EXPECT_EQ(lf_rect_hand_reach(60, 80, 0, R), 80);
  EXPECT_EQ(lf_rect_hand_reach(60, 80, R, 0), 60);
  const int16_t corner = lf_rect_hand_reach(60, 80, 46341, 46341);
  EXPECT_EQ(corner < lf_ray_rect_length(60, 80, 46341, 46341), 1);
  EXPECT_EQ(corner > 67, 1);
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
  test_fills();
  test_hollow_has_heavy_end();
  test_window_range();
  test_paddle_parts();
  test_second_hand();
  test_widths();
  test_every_shape_has_the_same_reach();
  test_oval_caps_corners();
  test_sharp_tips();
  test_round_reach();
  test_rect_clearance();
  test_ray_rect_length();
  return test_report("hands");
}
