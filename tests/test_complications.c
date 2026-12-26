// Host-side unit tests for src/c/core/complications (slots and hand avoidance). Run with: make test
#include "../src/c/core/complications.h"
#include "test_util.h"

// The rectangle x0..x1, y0..y1 (not its last column and row) as a blade pointing up.
static LfBlade bar(int16_t x0, int16_t y0, int16_t x1, int16_t y1) {
  const int16_t half = (int16_t)((x1 - x0) / 2);
  LfBlade b = {.pivot = {(int16_t)(x0 + half), y1}, .cos_v = LF_TRIG_RATIO, .tail = 1, .edge_count = 1,
               .tip = (int16_t)((y1 - y0) * LF_SUB), .reach = (int16_t)(half * LF_SUB), .needle = INT16_MAX};
  b.edges[0] = (LfBladeEdge){0, (int16_t)(half * LF_SUB), 0, -4096};
  return b;
}

static void test_which_slots_move(void) {
  EXPECT_EQ(lf_slot_moves(LF_SLOT_LEFT, 7), 1);
  EXPECT_EQ(lf_slot_moves(LF_SLOT_RIGHT, 6), 1);
  EXPECT_EQ(lf_slot_moves(LF_SLOT_TOP, 4), 1);       // "72°F"
  EXPECT_EQ(lf_slot_moves(LF_SLOT_TOP, 5), 0);       // "-10°C": the hands may cover it
  EXPECT_EQ(lf_slot_moves(LF_SLOT_BOTTOM, 1), 0);    // never
}

static void test_homes(void) {
  const LfPoint c = {100, 114};
  // Midway between 13 px from the center and the numeral's inner edge.
  const LfPoint top = lf_slot_home(c, 13, 83, LF_SLOT_TOP);
  const LfPoint right = lf_slot_home(c, 13, 75, LF_SLOT_RIGHT);
  EXPECT_EQ(top.x, 100);
  EXPECT_EQ(top.y, 114 - 48);
  EXPECT_EQ(right.y, 114);
  EXPECT_EQ(right.x, 100 + 44);
  EXPECT_EQ(lf_slot_home(c, 13, 75, LF_SLOT_LEFT).x, 200 - right.x);
}

static void test_cover(void) {
  const LfRect box = {0, 0, 20, 10};
  const LfBlade half = bar(-11, -5, 9, 20);  // pixel centres x 0..9 of 0..19 inside
  EXPECT_EQ(lf_box_cover(box, &half, 1), 500);
  EXPECT_EQ(lf_box_cover(box, &half, 0), 0);
  const LfBlade away = bar(40, 40, 60, 60);
  EXPECT_EQ(lf_box_cover(box, &away, 1), 0);
}

static void test_avoidance(void) {
  const LfRect home = {120, 105, 40, 18};   // the right slot's text, y 105..122
  // No hands near: home.
  const LfBlade far = bar(0, 0, 10, 10);
  EXPECT_EQ(lf_slot_offset(LF_SLOT_RIGHT, home, &far, 1, 0), 0);
  // A hand's corner grazing the box's corner: little enough to stay.
  const LfBlade graze = bar(157, 120, 200, 140);
  EXPECT_EQ(lf_slot_offset(LF_SLOT_RIGHT, home, &graze, 1, 0), 0);
  // A hand along the box's bottom row (the margin under the letters): it moves, keeping a gap.
  const LfBlade edge = bar(100, 122, 200, 140);
  EXPECT_EQ(lf_slot_offset(LF_SLOT_RIGHT, home, &edge, 1, 0), -2);
  // A hand across the lower half: the box moves up (also the way the hands are leaving), a
  // little, and ends clear.
  const LfBlade lower = bar(100, 114, 200, 126);
  const int16_t up = lf_slot_offset(LF_SLOT_RIGHT, home, &lower, 1, 0);
  EXPECT_EQ(up < 0 && up >= -LF_SLOT_MAX_OFFSET, 1);
  const LfRect moved = {home.x, (int16_t)(home.y + up), home.w, home.h};
  EXPECT_EQ(lf_box_cover(moved, &lower, 1) <= LF_SLOT_COVER_PERMILLE, 1);
  // It moves the smallest distance that works: one step less would not do.
  const LfRect closer = {home.x, (int16_t)(home.y + up + 2), home.w, home.h};
  EXPECT_EQ(lf_box_cover(closer, &lower, 1) > LF_SLOT_COVER_PERMILLE, 1);
  // A hand across the upper half: it moves down instead.
  const LfBlade upper = bar(100, 100, 200, 112);
  EXPECT_EQ(lf_slot_offset(LF_SLOT_RIGHT, home, &upper, 1, 0) > 0, 1);
  // A hand right through the middle, either way as near: up, away from where the hands go next.
  const LfBlade middle = bar(100, 111, 200, 117);
  EXPECT_EQ(lf_slot_offset(LF_SLOT_RIGHT, home, &middle, 1, 0) < 0, 1);
  // Next minute, the hand a little lower but still on home: the box stays where it went.
  const LfBlade lower2 = bar(100, 116, 200, 128);
  EXPECT_EQ(lf_slot_offset(LF_SLOT_RIGHT, home, &lower2, 1, up), up);
  // Home clear again: back home.
  EXPECT_EQ(lf_slot_offset(LF_SLOT_RIGHT, home, &far, 1, up), 0);
  // A hand covering everything within reach: no pointless move.
  const LfBlade wide = bar(100, 60, 200, 170);
  EXPECT_EQ(lf_slot_offset(LF_SLOT_RIGHT, home, &wide, 1, 0), 0);
  // The top slot slides sideways, far enough to clear a hand through the middle of four
  // characters (about 32 px).
  const LfRect top = {84, 40, 32, 18};
  const LfBlade vertical = bar(96, 0, 104, 114);
  const int16_t side = lf_slot_offset(LF_SLOT_TOP, top, &vertical, 1, 0);
  EXPECT_EQ(side != 0 && side >= -LF_SLOT_MAX_OFFSET_TOP && side <= LF_SLOT_MAX_OFFSET_TOP, 1);
  const LfRect beside = {(int16_t)(top.x + side), top.y, top.w, top.h};
  EXPECT_EQ(lf_box_cover(beside, &vertical, 1) <= LF_SLOT_COVER_PERMILLE, 1);
}

// A hand sweeping across the top slot, a pixel a minute, as the minute hand does near 12: the
// text stays readable throughout, steps a few pixels at a time, and crosses to the other side at
// most once (when the hand catches up with it).
static void test_sweep(void) {
  const LfRect top = {84, 40, 32, 15};
  int16_t offset = 0;
  int jumps = 0, flips = 0;
  for (int16_t x = 60; x <= 140; x++) {
    const LfBlade hand = bar(x, 0, (int16_t)(x + 10), 114);
    const int16_t next = lf_slot_offset(LF_SLOT_TOP, top, &hand, 1, offset);
    const LfRect at = {(int16_t)(top.x + next), top.y, top.w, top.h};
    EXPECT_EQ(lf_box_cover(at, &hand, 1) <= LF_SLOT_COVER_PERMILLE, 1);
    const int16_t step = next > offset ? next - offset : offset - next;
    if (step > 4) {
      jumps++;
    }
    if ((next > 0 && offset < 0) || (next < 0 && offset > 0)) {
      flips++;
    }
    offset = next;
  }
  EXPECT_EQ(flips <= 1, 1);
  EXPECT_EQ(jumps <= 3, 1);
  EXPECT_EQ(offset, 0);   // home once the hand has passed
}

int main(void) {
  test_sweep();
  test_which_slots_move();
  test_homes();
  test_cover();
  test_avoidance();
  return test_report("complications");
}
