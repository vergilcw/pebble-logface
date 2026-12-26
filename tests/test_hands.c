// Host-side unit tests for src/c/core/hands. Run with: make test
#define _DEFAULT_SOURCE
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/c/core/hands.h"
#include "test_util.h"

#define R LF_TRIG_RATIO

#define SIZE 220
static uint8_t s_px[SIZE][SIZE];
static const LfPoint k_pivot = {110, 110};

// Draws a hand in black on white.
static void paint(const LfHand *h, LfEdges edges, uint8_t inside) {
  memset(s_px, 0xFF, sizeof(s_px));
  for (int i = 0; i < h->count; i++) {
    const LfRect r = lf_blade_bounds(&h->blades[i], 0);
    for (int y = r.y; y < r.y + r.h; y++) {
      for (int x = r.x; x < r.x + r.w; x++) {
        s_px[y][x] = lf_blade_shade(&h->blades[i], x, y, edges, 0xC0, inside, s_px[y][x]);
      }
    }
  }
}

static int ink(int x, int y) { return 3 - (s_px[y][x] & 3); }    // 0 white to 3 black

static int row_ink(int y) {
  int n = 0;
  for (int x = 0; x < SIZE; x++) n += ink(x, y) == 3;
  return n;
}

static void direction(int minute, int32_t *s, int32_t *c) {
  *s = (int32_t)lround(sin(minute * M_PI / 30) * R);
  *c = (int32_t)lround(cos(minute * M_PI / 30) * R);
}

static void test_upright(void) {
  LfHand h;
  for (int edges = 0; edges < LF_EDGES_COUNT; edges++) {
    lf_hand_build(LF_SHAPE_BATON, LF_HAND_MINUTE, LF_FILL_SOLID, LF_WIDTH_MEDIUM, k_pivot, 0, R, 80, &h);
    paint(&h, (LfEdges)edges, 0);
    EXPECT_EQ(h.count, 1);
    EXPECT_EQ(row_ink(110 - 40), 9);                     // an odd width, centred on the pivot's pixel
    EXPECT_EQ(ink(110 - 4, 70) == 3 && ink(110 + 4, 70) == 3, 1);
    EXPECT_EQ(ink(110 - 5, 70) + ink(110 + 5, 70), 0);   // clean edges when upright
    EXPECT_EQ(ink(110, 110 - 79), 3);                    // the tip `length` above the pivot
    EXPECT_EQ(ink(110, 110 - 81), 0);
    EXPECT_EQ(ink(110, 110 + LF_HAND_TAIL - 1), 3);
    EXPECT_EQ(ink(110, 110 + LF_HAND_TAIL + 1), 0);
  }
}

static void test_fills(void) {
  LfHand h;
  lf_hand_build(LF_SHAPE_BATON, LF_HAND_HOUR, LF_FILL_HOLLOW, LF_WIDTH_MEDIUM, k_pivot, 0, R, 60, &h);
  paint(&h, LF_EDGES_SHARP, 0);
  EXPECT_EQ(row_ink(80), 2 * LF_FRAME_PX);              // the frame's two sides
  EXPECT_EQ(s_px[80][110], 0xFF);                       // see-through
  EXPECT_EQ(row_ink(110 - 55), 11);                     // solid past the window
  h.fill = LF_FILL_LUME;
  paint(&h, LF_EDGES_SHARP, 0xFE);
  EXPECT_EQ(s_px[80][110], 0xFE);
  lf_hand_build(LF_SHAPE_BATON, LF_HAND_HOUR, LF_FILL_SOLID, LF_WIDTH_MEDIUM, k_pivot, 0, R, 60, &h);
  EXPECT_EQ(h.blades[0].window, 0);
  // Window from 30 to 90 % of 100 px.
  lf_hand_build_window(LF_SHAPE_BATON, LF_HAND_HOUR, LF_FILL_HOLLOW, LF_WIDTH_MEDIUM, 30, 90, k_pivot, 0, R, 100, &h);
  EXPECT_EQ(h.blades[0].window_lo, 30 * LF_SUB);
  EXPECT_EQ(h.blades[0].window_hi, 90 * LF_SUB);
}

static void test_paddle(void) {
  LfHand h;
  lf_hand_build(LF_SHAPE_PADDLE, LF_HAND_HOUR, LF_FILL_HOLLOW, LF_WIDTH_LARGE, k_pivot, 0, R, 60, &h);
  EXPECT_EQ(h.count, 2);
  EXPECT_EQ(h.blades[0].paint, LF_PAINT_STEM);
  EXPECT_EQ(h.blades[1].paint, LF_PAINT_HAND);
  paint(&h, LF_EDGES_SHARP, 0);
  EXPECT_EQ(row_ink(110 - 10), 3);                      // the stem, whatever the width setting
}

static void test_widths(void) {
  for (int s = 0; s < LF_SHAPE_COUNT; s++) {
    int reach[LF_WIDTH_COUNT], root[LF_WIDTH_COUNT];
    for (int w = 0; w < LF_WIDTH_COUNT; w++) {
      LfHand h;
      lf_hand_build((LfHandShape)s, LF_HAND_HOUR, LF_FILL_SOLID, (LfHandWidth)w, k_pivot, 0, R, 60, &h);
      reach[w] = h.blades[h.count - 1].reach;
      root[w] = h.blades[h.count - 1].edges[0].v;
    }
    EXPECT_EQ(reach[0] < reach[1] && reach[1] < reach[2], 1);
    if (s == LF_SHAPE_SWORD || s == LF_SHAPE_ALPHA || s == LF_SHAPE_DAUPHINE) {
      EXPECT_EQ(root[0], root[2]);                       // only the widest part grows
    }
  }
}

// Every hand, at every size, fill, edge setting and minute: the two sides of the frame are
// alike, what should be solid is solid, and the outline has no gaps.
static void test_every_hand_is_even(void) {
  int uneven = 0, patches = 0, broken = 0;
  double worst = 0;
  for (int s = 0; s < LF_SHAPE_COUNT; s++) for (int k = 0; k < 2; k++) for (int w = 0; w < LF_WIDTH_COUNT; w++)
  for (int e = 0; e < LF_EDGES_COUNT; e++) for (int fill = 0; fill < 2; fill++) for (int m = 0; m < 60; m++) {
    int32_t sn, cs;
    direction(m, &sn, &cs);
    LfHand h;
    const int length = k ? 85 : 53;
    lf_hand_build((LfHandShape)s, (LfHandKind)k, (LfHandFill)fill, (LfHandWidth)w, k_pivot, sn, cs, (int16_t)length, &h);
    paint(&h, (LfEdges)e, 0);
    const LfBlade *b = &h.blades[h.count - 1];
    double left = 0, right = 0;
    const double u0 = length * 0.42, u1 = length * 0.70;
    const LfRect box = lf_blade_bounds(b, 0);
    for (int y = box.y; y < box.y + box.h; y++) for (int x = box.x; x < box.x + box.w; x++) {
      const double dx = x - 110, dy = y - 110;
      const double u = (dx * sn - dy * cs) / R, v = (dx * cs + dy * sn) / R;
      if (u >= u0 && u <= u1 && ink(x, y)) {
        if (v < -0.01) left += ink(x, y) / 3.0;
        if (v > 0.01) right += ink(x, y) / 3.0;
      }
      // A pixel or more inside the edge and outside the window: solid.
      if (lf_blade_depth(b, x, y) >= LF_SUB / 2 && lf_blade_window_depth(b, x, y) <= -LF_SUB / 2) {
        patches += ink(x, y) != 3;
      }
    }
    const double off = fabs(left - right) / (u1 - u0);
    worst = off > worst ? off : worst;
    uneven += off > 0.5;
    // Along the axis, from the root to the window and on to the tip.
    for (int step = 0; step < 2 * length - 2; step++) {
      const double u = step / 2.0;
      if (b->window && u * LF_SUB > b->window_lo - 16 && u * LF_SUB < b->window_hi + 16) continue;
      const int x = (int)lround(110 + u * sn / R), y = (int)lround(110 - u * cs / R);
      if (u * LF_SUB >= b->tail + LF_SUB || h.count > 1) {
        // The axis passes between pixels: one of the two on either side is inked.
        const int nx = abs(cs) > abs(sn), ny = !nx;
        broken += ink(x, y) + ink(x + nx, y + ny) + ink(x - nx, y - ny) < 2;
      }
    }
  }
  if (worst > 0.5) printf("worst side difference %.2f px\n", worst);
  EXPECT_EQ(uneven, 0);
  EXPECT_EQ(patches, 0);
  EXPECT_EQ(broken, 0);
}

static void test_halo(void) {
  LfHand h;
  lf_hand_build(LF_SHAPE_BATON, LF_HAND_MINUTE, LF_FILL_HOLLOW, LF_WIDTH_MEDIUM, k_pivot, 0, R, 80, &h);
  const LfBlade *b = &h.blades[0];
  EXPECT_EQ(lf_blade_halo(b, 110 + 5, 70, LF_EDGES_SHARP, 0xC0, 0xFF), 0xC0);   // just outside
  EXPECT_EQ(lf_blade_halo(b, 110 + 6, 70, LF_EDGES_SHARP, 0xC0, 0xFF), 0xFF);
  EXPECT_EQ(lf_blade_halo(b, 110, 70, LF_EDGES_SHARP, 0xC0, 0xFF), 0xFF);       // not in the window
}

static void test_second_hand(void) {
  LfHand h;
  lf_second_build(LF_SECOND_OFF, k_pivot, 0, R, 70, &h);
  EXPECT_EQ(h.count, 0);
  lf_second_build(LF_SECOND_STRAIGHT, k_pivot, 0, R, 70, &h);
  paint(&h, LF_EDGES_SHARP, 0);
  EXPECT_EQ(h.count, 1);
  EXPECT_EQ(row_ink(80), 3);
  EXPECT_EQ(row_ink(110 + LF_SECOND_TAIL), 3);          // counterweight
  EXPECT_EQ(row_ink(40), 3);
  lf_second_build(LF_SECOND_DIAMOND, k_pivot, 0, R, 70, &h);
  paint(&h, LF_EDGES_SHARP, 0);
  EXPECT_EQ(h.count, 2);
  EXPECT_NEAR(row_ink(110 - 59), 11, 1);
  EXPECT_EQ(row_ink(41), 1);                            // a sharp tip
  lf_second_build(LF_SECOND_CIRCLE, k_pivot, 0, R, 70, &h);
  paint(&h, LF_EDGES_SHARP, 0);
  EXPECT_EQ(row_ink(110 - 56), LF_SECOND_DISC);         // the disc, set back to 80 %
  EXPECT_EQ(row_ink(42), 3);                            // the needle runs on to the tip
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
  test_upright();
  test_fills();
  test_paddle();
  test_widths();
  test_every_hand_is_even();
  test_halo();
  test_second_hand();
  test_oval_caps_corners();
  test_round_reach();
  test_rect_clearance();
  test_ray_rect_length();
  return test_report("hands");
}
