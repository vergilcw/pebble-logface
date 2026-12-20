// Host-side unit tests for src/c/core/numeral_layout. Run with: make test
#include <stdio.h>
#include "../src/c/core/numeral_layout.h"
#include "test_util.h"

// A made-up font: digits 24 px tall and 12 px wide, except a 3 px wide "1"; every glyph's ink
// starts 2 px right of the pen and 6 px below the box top. Gaps: 1-0 1 px, 1-2 1 px, 1-1 4 px.
static const LfGlyphInk s_digits[10] = {
  {2, 12, 16, 6, 24}, {2, 3, 16, 6, 24}, {2, 12, 16, 6, 24}, {2, 12, 16, 6, 24}, {2, 12, 16, 6, 24},
  {2, 12, 16, 6, 24}, {2, 12, 16, 6, 24}, {2, 12, 16, 6, 24}, {2, 12, 16, 6, 24}, {2, 12, 16, 6, 24},
};

static void test_gaps_follow_digit_width(void) {
  // For a 19 px typical digit the gaps are 2, 1 and 7 px.
  EXPECT_EQ(lf_digit_gap('1', '0', 19), 2);
  EXPECT_EQ(lf_digit_gap('1', '2', 19), 1);
  EXPECT_EQ(lf_digit_gap('1', '1', 19), 7);
  EXPECT_EQ(lf_digit_gap('1', '1', 12), 4);
  // Never closer than one pixel, so digits cannot merge.
  EXPECT_EQ(lf_digit_gap('1', '2', 8), 1);
}

static void test_single_digit(void) {
  LfNumeralInk ink;
  EXPECT_EQ(lf_numeral_ink("7", s_digits, &ink), true);
  EXPECT_EQ(ink.count, 1);
  EXPECT_EQ(ink.width, 12);
  EXPECT_EQ(ink.height, 24);
  EXPECT_EQ(ink.top, 6);
  EXPECT_EQ(ink.pen_x[0], -2);
}

static void test_two_digits(void) {
  LfNumeralInk ink;
  EXPECT_EQ(lf_numeral_ink("12", s_digits, &ink), true);
  EXPECT_EQ(ink.count, 2);
  // "1" ink (3 px), 1 px gap, "2" ink (12 px): only slightly wider than a single digit.
  EXPECT_EQ(ink.width, 3 + 1 + 12);
  EXPECT_EQ(ink.pen_x[0], -2);
  EXPECT_EQ(ink.pen_x[1], 3 + 1 - 2);

  EXPECT_EQ(lf_numeral_ink("11", s_digits, &ink), true);
  EXPECT_EQ(ink.width, 3 + 4 + 3);
  EXPECT_EQ(lf_numeral_ink("10", s_digits, &ink), true);
  EXPECT_EQ(ink.width, 3 + 1 + 12);
}

static void test_typical_width_ignores_zero_and_one(void) {
  LfGlyphInk d[10];
  for (int i = 0; i < 10; i++) {
    d[i] = s_digits[i];
  }
  d[0].width = 20;   // an over-wide 0 does not widen the gaps
  d[4].width = 14;
  d[7].width = 10;   // widths of 2-9: 10 12 12 12 12 12 12 14, median 12
  EXPECT_EQ(lf_typical_digit_width(d), 12);
  d[5].width = d[6].width = 15;   // 10 12 12 12 12 14 15 15: median (12 + 12) / 2
  EXPECT_EQ(lf_typical_digit_width(d), 12);
  d[8].width = d[9].width = 16;   // 10 12 12 14 15 15 16 16: median (14 + 15) / 2, rounded up
  EXPECT_EQ(lf_typical_digit_width(d), 15);
  LfNumeralInk ink;
  EXPECT_EQ(lf_numeral_ink("11", d, &ink), true);
  EXPECT_EQ(ink.width, 3 + 5 + 3);   // 35 % of 15
}

static void test_mixed_heights(void) {
  LfGlyphInk d[10];
  for (int i = 0; i < 10; i++) {
    d[i] = s_digits[i];
  }
  d[1].top = 5;      // a "1" one pixel taller at the top
  d[2].height = 25;  // a "2" one pixel deeper at the bottom
  LfNumeralInk ink;
  EXPECT_EQ(lf_numeral_ink("12", d, &ink), true);
  EXPECT_EQ(ink.top, 5);
  EXPECT_EQ(ink.height, 26);
}

static void test_rejects_bad_text(void) {
  LfNumeralInk ink;
  EXPECT_EQ(lf_numeral_ink("", s_digits, &ink), false);
  EXPECT_EQ(lf_numeral_ink("123", s_digits, &ink), false);
  EXPECT_EQ(lf_numeral_ink("1a", s_digits, &ink), false);
  EXPECT_EQ(lf_numeral_ink(NULL, s_digits, &ink), false);
}

int main(void) {
  test_gaps_follow_digit_width();
  test_single_digit();
  test_two_digits();
  test_typical_width_ignores_zero_and_one();
  test_mixed_heights();
  test_rejects_bad_text();
  return test_report("numeral_layout");
}
