// Host-side unit tests for src/c/core/theme. Run with: make test
#include "../src/c/core/theme.h"
#include "test_util.h"

static void test_night_theme_is_black_on_white(void) {
  EXPECT_EQ(lf_theme_color(LF_THEME_NIGHT, LF_EL_DIAL), LF_ARGB_WHITE);
  for (int e = LF_EL_NUMERALS; e < LF_EL_COUNT; e++) {
    const uint8_t c = lf_theme_color(LF_THEME_NIGHT, (LfElement)e);
    EXPECT_EQ(c == LF_ARGB_BLACK || c == LF_ARGB_WHITE, 1);     // no color at all
  }
  EXPECT_EQ(lf_theme_color(LF_THEME_DARK, LF_EL_DIAL), LF_ARGB_BLACK);
  EXPECT_EQ(lf_theme_color(LF_THEME_LIGHT, LF_EL_MINUTE), LF_ARGB_DUKE_BLUE);
}

static void test_sun_hysteresis(void) {
  LfSunState s = {0};
  for (int i = 0; i < 4; i++) lf_sun_update(&s, LF_LIGHT_VERY_LIGHT, 5);
  EXPECT_EQ(s.in_sun, false);                 // not yet: 4 of 5 minutes
  lf_sun_update(&s, LF_LIGHT_UNKNOWN, 5);     // a missing reading changes nothing
  lf_sun_update(&s, LF_LIGHT_VERY_LIGHT, 5);
  EXPECT_EQ(s.in_sun, true);
  lf_sun_update(&s, LF_LIGHT_LIGHT, 5);       // a cloud: stays Dark for now
  EXPECT_EQ(s.in_sun, true);
  lf_sun_update(&s, LF_LIGHT_VERY_LIGHT, 5);  // back in sun resets the shade count
  for (int i = 0; i < 4; i++) lf_sun_update(&s, LF_LIGHT_DARK, 5);
  EXPECT_EQ(s.in_sun, true);
  lf_sun_update(&s, LF_LIGHT_DARK, 5);
  EXPECT_EQ(s.in_sun, false);                 // five minutes out of the sun
}

static void test_darkness(void) {
  LfDarkState d = {0};
  for (int i = 0; i < 9; i++) lf_dark_update(&d, LF_LIGHT_VERY_DARK, 10);
  EXPECT_EQ(d.in_dark, false);
  lf_dark_update(&d, LF_LIGHT_DARK, 10);        // a dim minute and a missing one change nothing
  lf_dark_update(&d, LF_LIGHT_UNKNOWN, 10);
  EXPECT_EQ(d.in_dark, false);
  lf_dark_update(&d, LF_LIGHT_VERY_DARK, 10);
  EXPECT_EQ(d.in_dark, true);
  for (int i = 0; i < 2; i++) lf_dark_update(&d, LF_LIGHT_LIGHT, 10);
  EXPECT_EQ(d.in_dark, true);                   // the light on for two minutes: stays Night
  lf_dark_update(&d, LF_LIGHT_VERY_DARK, 10);
  for (int i = 0; i < 2; i++) lf_dark_update(&d, LF_LIGHT_LIGHT, 10);
  EXPECT_EQ(d.in_dark, true);
  lf_dark_update(&d, LF_LIGHT_LIGHT, 10);
  EXPECT_EQ(d.in_dark, false);
  for (int i = 0; i < 9; i++) lf_dark_update(&d, LF_LIGHT_VERY_DARK, 10);
  lf_dark_update(&d, LF_LIGHT_LIGHT, 10);       // light starts the count again
  lf_dark_update(&d, LF_LIGHT_VERY_DARK, 10);
  EXPECT_EQ(d.in_dark, false);
  // Dark by day (indoors, a sleeve) isn't Night; without readings the hours decide.
  d.in_dark = true;
  EXPECT_EQ(lf_night_theme(&d, 0, true), true);
  EXPECT_EQ(lf_night_theme(&d, 0, false), false);
  EXPECT_EQ(lf_night_theme(&d, LF_LIGHT_STALE_MINUTES, false), false);
  d.in_dark = false;
  EXPECT_EQ(lf_night_theme(&d, 0, true), false);
  EXPECT_EQ(lf_night_theme(&d, LF_LIGHT_STALE_MINUTES, true), true);
}

static void test_night(void) {
  // Sunrise 6:30, sunset 19:45.
  EXPECT_EQ(lf_is_night(6 * 60 + 29, 390, 1185, 1200, 420), true);
  EXPECT_EQ(lf_is_night(6 * 60 + 30, 390, 1185, 1200, 420), false);
  EXPECT_EQ(lf_is_night(19 * 60 + 44, 390, 1185, 1200, 420), false);
  EXPECT_EQ(lf_is_night(19 * 60 + 45, 390, 1185, 1200, 420), true);
  // Unknown sun times: the fallback window 20:00-07:00.
  EXPECT_EQ(lf_is_night(21 * 60, -1, -1, 1200, 420), true);
  EXPECT_EQ(lf_is_night(3 * 60, -1, -1, 1200, 420), true);
  EXPECT_EQ(lf_is_night(12 * 60, -1, -1, 1200, 420), false);
}

static void test_active_theme(void) {
  LfSunState sun = {0};
  EXPECT_EQ(lf_active_theme(LF_THEME_MODE_AUTO, false, &sun), LF_THEME_LIGHT);
  sun.in_sun = true;
  EXPECT_EQ(lf_active_theme(LF_THEME_MODE_AUTO, false, &sun), LF_THEME_DARK);
  EXPECT_EQ(lf_active_theme(LF_THEME_MODE_AUTO, true, &sun), LF_THEME_NIGHT);   // night wins
  EXPECT_EQ(lf_active_theme(LF_THEME_MODE_LIGHT, true, &sun), LF_THEME_LIGHT);  // fixed mode
  EXPECT_EQ(lf_active_theme(LF_THEME_MODE_NIGHT, false, &sun), LF_THEME_NIGHT);
}

int main(void) {
  test_night_theme_is_black_on_white();
  test_sun_hysteresis();
  test_darkness();
  test_night();
  test_active_theme();
  return test_report("theme");
}
