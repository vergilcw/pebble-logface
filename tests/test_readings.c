// Host-side unit tests for src/c/core/readings. Run with: make test
#include <string.h>
#include "../src/c/core/icons.h"
#include "../src/c/core/readings.h"
#include "test_util.h"

static LfSettings s_set;
static LfComplications s_out;

#define EXPECT_TEXT(actual, expected) EXPECT_EQ(strcmp(actual, expected), 0)

static void compose(const LfReadings *r) { lf_compose(&s_set, false, r, &s_out); }

static void test_defaults(void) {
  lf_settings_defaults(&s_set);
  LfReadings r = lf_sample_readings();
  compose(&r);
  EXPECT_TEXT(s_out.text[LF_SLOT_TOP], "72\u00b0");
  EXPECT_EQ(s_out.badge[LF_SLOT_TOP][0], LF_ICON_PARTLY_CLOUDY);
  EXPECT_TEXT(s_out.text[LF_SLOT_RIGHT], "WED");
  EXPECT_TEXT(s_out.below[LF_SLOT_RIGHT], "23");
  EXPECT_TEXT(s_out.text[LF_SLOT_BOTTOM], "4,512");
  EXPECT_TEXT(s_out.text[LF_SLOT_LEFT], "");
  // The numbers are large, the date only if asked for.
  EXPECT_EQ(s_out.large[LF_SLOT_TOP] && s_out.large[LF_SLOT_BOTTOM] && !s_out.large[LF_SLOT_RIGHT], 1);
  s_set.large_text = 1;
  compose(&r);
  EXPECT_EQ(s_out.large[LF_SLOT_RIGHT], 1);
  s_set.large_text = 0;
  EXPECT_EQ(s_out.badge[LF_SLOT_LEFT][1] | s_out.badge[LF_SLOT_LEFT][2], LF_ICON_NONE);
  r.night = true;
  compose(&r);
  EXPECT_EQ(s_out.badge[LF_SLOT_TOP][0], LF_ICON_PARTLY_CLOUDY_NIGHT);
}

static void test_texts(void) {
  lf_settings_defaults(&s_set);
  LfReadings r = lf_sample_readings();
  static const struct { int32_t steps; const char *text; } k[] = {
    {0, "0"}, {999, "999"}, {1000, "1,000"}, {12045, "12,045"}, {99999, "99,999"}, {123456, "123k"}, {-1, ""},
  };
  for (int i = 0; i < 7; i++) {
    r.steps = k[i].steps;
    compose(&r);
    EXPECT_TEXT(s_out.text[LF_SLOT_BOTTOM], k[i].text);
  }
  r.temperature = -12;
  s_set.date_stacked = 0;
  s_set.source[LF_SLOT_LEFT] = LF_SOURCE_HEART;
  s_set.source[LF_SLOT_BOTTOM] = LF_SOURCE_BATTERY;
  strcpy(r.weekday, "\u00e4bcde");                         // cut by characters, not bytes
  r.day = 5;
  compose(&r);
  EXPECT_TEXT(s_out.text[LF_SLOT_TOP], "-12\u00b0");
  EXPECT_TEXT(s_out.text[LF_SLOT_RIGHT], "\u00e4BC 5");
  EXPECT_TEXT(s_out.below[LF_SLOT_RIGHT], "");
  EXPECT_TEXT(s_out.text[LF_SLOT_LEFT], "68");
  EXPECT_EQ(s_out.icon[LF_SLOT_LEFT], LF_ICON_HEART);
  EXPECT_TEXT(s_out.text[LF_SLOT_BOTTOM], "80%");
  // Readings that aren't there leave their slots empty.
  r.temperature = r.heart_rate = LF_NO_READING;
  compose(&r);
  EXPECT_TEXT(s_out.text[LF_SLOT_TOP], "");
  EXPECT_EQ(s_out.badge[LF_SLOT_TOP][0], LF_ICON_NONE);
  EXPECT_TEXT(s_out.text[LF_SLOT_LEFT], "");
  EXPECT_EQ(s_out.icon[LF_SLOT_LEFT], LF_ICON_NONE);
}

static void test_signs(void) {
  lf_settings_defaults(&s_set);
  LfReadings r = lf_sample_readings();
  r.quiet_time = true;
  r.battery = 15;
  compose(&r);
  EXPECT_EQ(s_out.badge[LF_SLOT_LEFT][1], LF_ICON_QUIET_ZZ);
  EXPECT_EQ(s_out.badge[LF_SLOT_LEFT][2], LF_ICON_BATTERY_2);
  s_set.quiet_style = 1;
  s_set.battery_style = LF_BATTERY_TICKS;
  compose(&r);
  EXPECT_EQ(s_out.badge[LF_SLOT_LEFT][1], LF_ICON_QUIET_MUTE);
  EXPECT_EQ(s_out.badge[LF_SLOT_LEFT][2], LF_ICON_NONE);
  EXPECT_EQ(s_out.missing_ticks, 3);
  // No minute track to take ticks from: the battery instead. Pebble Round 2 always has ticks.
  s_set.track = 0;
  compose(&r);
  EXPECT_EQ(s_out.missing_ticks, 0);
  EXPECT_EQ(s_out.badge[LF_SLOT_LEFT][2], LF_ICON_BATTERY_2);
  lf_compose(&s_set, true, &r, &s_out);
  EXPECT_EQ(s_out.missing_ticks, 3);
  r.plugged = true;
  s_set.quiet_icon = 0;
  compose(&r);
  EXPECT_EQ(s_out.badge[LF_SLOT_LEFT][1] | s_out.badge[LF_SLOT_LEFT][2] | s_out.missing_ticks, 0);
}

int main(void) {
  test_defaults();
  test_texts();
  test_signs();
  return test_report("readings");
}
