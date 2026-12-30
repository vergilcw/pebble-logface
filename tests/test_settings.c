// Host-side unit tests for src/c/core/settings. Run with: make test
#include "../src/c/core/settings.h"
#include "../src/c/core/hands.h"
#include "test_util.h"

// The bytes of tests/fixtures/settings_v2.json.
static const uint8_t k_fixture[] = {76, 2, 2, 7, 85, 26, 9, 2, 1, 2, 2, 1, 2, 20, 80, 1, 2, 1, 1, 9, 21, 0,
                                    0, 3, 5, 0, 4, 0, 58, 1, 2,                       // complications
                                    0, 0, 0, 0, 240, 0, 219, 255, 0, 0, 0, 192,       // Light
                                    198, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,             // Dark
                                    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,             // Night
                                    1, 2, 25, 0};                                     // center pin, edges, dark minutes, red light

static void test_fixture_decodes(void) {
  EXPECT_EQ(sizeof(k_fixture), LF_SETTINGS_SIZE);
  LfSettings s;
  EXPECT_EQ(lf_settings_decode(k_fixture, sizeof(k_fixture), 23, &s), true);
  EXPECT_EQ(s.theme_mode, LF_THEME_MODE_DARK);
  EXPECT_EQ(s.sun_minutes, 7);
  EXPECT_EQ(s.night_from, 85);              // 21:15
  EXPECT_EQ(s.night_to, 26);                // 06:30
  EXPECT_EQ(s.font, 9);
  EXPECT_EQ(s.round_size, 2);
  EXPECT_EQ(s.hand_shape, LF_SHAPE_SWORD);
  EXPECT_EQ(s.hour_fill, LF_FILL_LUME);
  EXPECT_EQ(s.minute_fill, LF_FILL_HOLLOW);
  EXPECT_EQ(s.hand_width, LF_WIDTH_LARGE);
  EXPECT_EQ(s.window_from, 20);
  EXPECT_EQ(s.window_to, 80);
  EXPECT_EQ(s.halo, 1);
  EXPECT_EQ(s.seconds, LF_SECOND_DIAMOND);
  EXPECT_EQ(s.hourly_from, 9);
  EXPECT_EQ(s.hourly_to, 21);
  EXPECT_EQ(s.quiet_icon, 0);
  EXPECT_EQ(s.source[0], LF_SOURCE_STEPS);
  EXPECT_EQ(s.source[3], LF_SOURCE_HEART);
  EXPECT_EQ(s.date_stacked, 0);
  EXPECT_EQ(s.size[0] == LF_TEXT_SMALL && s.size[1] == LF_TEXT_MEDIUM && s.size[2] == LF_TEXT_LARGE, 1);
  EXPECT_EQ(s.dark_minutes, 25);
  EXPECT_EQ(s.red_light, 0);
  EXPECT_EQ(s.battery_style, 2);
  EXPECT_EQ(s.open_pin, 1);
  EXPECT_EQ(s.edges, LF_EDGES_SMOOTH);
  EXPECT_EQ(s.colors[LF_THEME_LIGHT][LF_EL_HOUR], 240);
  EXPECT_EQ(s.colors[LF_THEME_LIGHT][LF_EL_DIAL], 0);
  EXPECT_EQ(s.colors[LF_THEME_DARK][LF_EL_DIAL], 198);
  // Overrides win in their own theme only; unset elements keep the theme's color.
  EXPECT_EQ(lf_settings_color(&s, LF_THEME_LIGHT, LF_EL_MINUTE), 219);
  EXPECT_EQ(lf_settings_color(&s, LF_THEME_LIGHT, LF_EL_DIAL), LF_ARGB_WHITE);
  EXPECT_EQ(lf_settings_color(&s, LF_THEME_DARK, LF_EL_DIAL), LF_ARGB_COBALT_BLUE);
  EXPECT_EQ(lf_settings_color(&s, LF_THEME_DARK, LF_EL_MINUTE), LF_ARGB_VERY_LIGHT_BLUE);
  EXPECT_EQ(lf_settings_color(&s, LF_THEME_NIGHT, LF_EL_HOUR), LF_ARGB_BLACK);
  uint8_t out[LF_SETTINGS_SIZE];
  EXPECT_EQ(lf_settings_encode(&s, out), LF_SETTINGS_SIZE);
  for (int i = 0; i < LF_SETTINGS_SIZE; i++) {
    EXPECT_EQ(out[i], k_fixture[i]);
  }
}

static void test_defaults_round_trip(void) {
  LfSettings d, back;
  lf_settings_defaults(&d);
  EXPECT_EQ(d.theme_mode, LF_THEME_MODE_AUTO);
  EXPECT_EQ(d.hand_shape, LF_SHAPE_STANDARD);
  uint8_t bytes[LF_SETTINGS_SIZE];
  lf_settings_encode(&d, bytes);
  EXPECT_EQ(lf_settings_decode(bytes, LF_SETTINGS_SIZE, 23, &back), true);
  EXPECT_EQ(back.hour_fill, LF_FILL_SOLID);
  EXPECT_EQ(back.window_to, LF_WINDOW_END);
}

static void test_rejects_and_repairs(void) {
  LfSettings s;
  lf_settings_defaults(&s);
  uint8_t bytes[LF_SETTINGS_SIZE];
  lf_settings_encode(&s, bytes);
  bytes[1] = 1;                                      // unknown version
  EXPECT_EQ(lf_settings_decode(bytes, LF_SETTINGS_SIZE, 23, &s), false);
  bytes[1] = LF_SETTINGS_VERSION;
  EXPECT_EQ(lf_settings_decode(bytes, LF_SETTINGS_MIN_SIZE - 1, 23, &s), false);   // too short
  s.open_pin = 0;
  EXPECT_EQ(lf_settings_decode(bytes, LF_SETTINGS_MIN_SIZE, 23, &s), true);        // from before the center pin
  EXPECT_EQ(s.open_pin, 1);
  EXPECT_EQ(s.edges, LF_EDGES_LIGHT);
  EXPECT_EQ(s.dark_minutes, 10);
  EXPECT_EQ(s.red_light, 1);
  bytes[2 + 4] = 99;                                 // no such font
  bytes[2 + 7] = 42;                                 // no such hand shape
  bytes[2 + 11] = 90;                                // window from after window to
  bytes[2 + 26] = 0;                                 // from before each slot had a size
  bytes[2 + 20] = 0x3F;                              // not an opaque palette value
  EXPECT_EQ(lf_settings_decode(bytes, LF_SETTINGS_SIZE, 23, &s), true);
  EXPECT_EQ(s.font, 2);
  EXPECT_EQ(s.hand_shape, LF_SHAPE_STANDARD);
  EXPECT_EQ(s.window_from, LF_WINDOW_START);
  EXPECT_EQ(s.size[0] == LF_TEXT_MEDIUM && s.size[1] == LF_TEXT_SMALL && s.size[2] == LF_TEXT_MEDIUM, 1);
  EXPECT_EQ(s.colors[0][0], 0);
}

int main(void) {
  test_fixture_decodes();
  test_defaults_round_trip();
  test_rejects_and_repairs();
  return test_report("settings");
}
