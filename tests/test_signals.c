// Host-side unit tests for src/c/core/signals. Run with: make test
#include "../src/c/core/signals.h"
#include "test_util.h"

static int count_on(const uint32_t *seg, int n, uint32_t length) {
  int c = 0;
  for (int i = 0; i < n; i += 2) {
    if (seg[i] == length) c++;
  }
  return c;
}

static void test_hour_patterns(void) {
  uint32_t seg[LF_VIBE_MAX_SEGMENTS];
  // 7 o'clock (19:00): long, long, short.
  int n = lf_hour_vibe_pattern(19, seg);
  EXPECT_EQ(n, 5);
  EXPECT_EQ(seg[0], LF_VIBE_LONG_MS);
  EXPECT_EQ(seg[1], LF_VIBE_GAP_MS);
  EXPECT_EQ(seg[2], LF_VIBE_LONG_MS);
  EXPECT_EQ(seg[3], LF_VIBE_GROUP_GAP_MS);
  EXPECT_EQ(seg[4], LF_VIBE_SHORT_MS);
  // Every hour: longs x 3 + shorts = the hour, and the pattern fits.
  for (int h = 0; h < 24; h++) {
    n = lf_hour_vibe_pattern(h, seg);
    const int hour = h % 12 == 0 ? 12 : h % 12;
    EXPECT_EQ(3 * count_on(seg, n, LF_VIBE_LONG_MS) + count_on(seg, n, LF_VIBE_SHORT_MS), hour);
    EXPECT_EQ(n <= LF_VIBE_MAX_SEGMENTS, 1);
    EXPECT_EQ(n % 2, 1);                  // starts and ends with a pulse
  }
  // Midnight and noon: four longs.
  n = lf_hour_vibe_pattern(0, seg);
  EXPECT_EQ(count_on(seg, n, LF_VIBE_LONG_MS), 4);
  EXPECT_EQ(count_on(seg, n, LF_VIBE_SHORT_MS), 0);
  // 1 o'clock: a single short pulse.
  n = lf_hour_vibe_pattern(13, seg);
  EXPECT_EQ(n, 1);
  EXPECT_EQ(seg[0], LF_VIBE_SHORT_MS);
}

static void test_hour_window(void) {
  EXPECT_EQ(lf_hour_in_window(8, 8, 22), true);
  EXPECT_EQ(lf_hour_in_window(22, 8, 22), true);
  EXPECT_EQ(lf_hour_in_window(23, 8, 22), false);
  EXPECT_EQ(lf_hour_in_window(7, 8, 22), false);
  // Wrapping past midnight: 22:00 to 07:00.
  EXPECT_EQ(lf_hour_in_window(23, 22, 7), true);
  EXPECT_EQ(lf_hour_in_window(3, 22, 7), true);
  EXPECT_EQ(lf_hour_in_window(12, 22, 7), false);
  EXPECT_EQ(lf_hour_in_window(9, 9, 9), true);
}

static void test_disconnect_pattern(void) {
  uint32_t seg[LF_VIBE_MAX_SEGMENTS];
  EXPECT_EQ(lf_disconnect_vibe_pattern(seg), 5);
}

int main(void) {
  test_hour_patterns();
  test_hour_window();
  test_disconnect_pattern();
  return test_report("signals");
}
