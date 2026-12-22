// Host-side unit tests for src/c/core/face (the face as a display list). Run with: make test
#include <math.h>
#include <stdio.h>
#include <string.h>
#define LF_TAU 6.283185307179586
#include "../src/c/core/face.h"
#include "../src/c/core/clock_math.h"
#include "test_util.h"

static int32_t test_sin(int32_t angle) { return (int32_t)lround(sin(angle * LF_TAU / LF_ANGLE_MAX) * LF_TRIG_RATIO); }
static int32_t test_cos(int32_t angle) { return (int32_t)lround(cos(angle * LF_TAU / LF_ANGLE_MAX) * LF_TRIG_RATIO); }

static const LfScreen k_rect = {200, 228, false, test_sin, test_cos};
static const LfScreen k_round = {260, 260, true, test_sin, test_cos};
static LfGlyphInk s_digits[10];
static LfFaceLayout s_layout;
static LfDisplayList s_list;

static int count_kind(LfOpKind kind) {
  int n = 0;
  for (int i = 0; i < s_list.op_count; i++) {
    n += s_list.ops[i].kind == kind;
  }
  return n;
}

static void draw_with(const LfScreen *screen, const LfSettings *s, LfThemeId theme, LfFaceState state,
                      LfComplications *comps) {
  lf_face_layout(screen, s, s_digits, &s_layout);
  if (comps) {
    lf_face_place_complications(screen, s, &s_layout, state.hour, state.minute, comps);
  }
  lf_face_draw(screen, s, theme, s_digits, &s_layout, &state, comps, &s_list);
}

static void draw(const LfScreen *screen, const LfSettings *s, LfThemeId theme, LfFaceState state) {
  draw_with(screen, s, theme, state, NULL);
}

static const LfOp *find(LfOpKind kind, int value) {
  for (int i = 0; i < s_list.op_count; i++) {
    if (s_list.ops[i].kind == kind && s_list.ops[i].value == value) {
      return &s_list.ops[i];
    }
  }
  return NULL;
}

static LfPoint at(const LfOp *op) { return s_list.points[op->first]; }

static void test_complications(void) {
  LfSettings s;
  lf_settings_defaults(&s);
  static LfComplications c;
  c = (LfComplications){.ink_top = 9, .ink_height = 11};
  snprintf(c.text[LF_SLOT_LEFT], LF_COMP_TEXT, "68");
  c.size[LF_SLOT_LEFT] = (LfPoint){18, 22};
  c.icon[LF_SLOT_LEFT] = LF_ICON_HEART;
  snprintf(c.text[LF_SLOT_TOP], LF_COMP_TEXT, "72");
  c.size[LF_SLOT_TOP] = (LfPoint){18, 22};
  c.badge[LF_SLOT_TOP] = LF_ICON_MOON;
  c.corner = LF_ICON_BATTERY_2;
  // 10:09: nothing in the way.
  draw_with(&k_rect, &s, LF_THEME_LIGHT, (LfFaceState){10, 9, 0, true, true}, &c);
  const LfOp *heart = find(LF_OP_ICON, LF_ICON_HEART), *left = find(LF_OP_TEXT, LF_SLOT_LEFT);
  EXPECT_EQ(heart != NULL && left != NULL, 1);
  if (heart && left) {
    EXPECT_EQ(at(heart).x + 9 + 2, at(left).x);           // the heart, a gap, then the number
    EXPECT_EQ(at(heart).y, at(left).y + 9 + 1);           // centred on the capitals
  }
  const LfOp *moon = find(LF_OP_ICON, LF_ICON_MOON), *top = find(LF_OP_TEXT, LF_SLOT_TOP);
  EXPECT_EQ(moon != NULL && top != NULL, 1);
  if (moon && top) {
    EXPECT_EQ(at(moon).y > at(top).y + 9 + 11, 1);        // below the top text
    EXPECT_EQ(at(moon).y < 114, 1);                       // and above the center
    EXPECT_EQ(moon->color, LF_ARGB_DARK_GRAY);            // the Quiet Time color
  }
  const LfOp *battery = find(LF_OP_ICON, LF_ICON_BATTERY_2);
  EXPECT_EQ(battery != NULL, 1);
  if (battery) {
    EXPECT_EQ(at(battery).x, 200 - 4 - 15);               // top-right corner
    EXPECT_EQ(at(battery).y, 4);
  }
  // The corner icon is for Pebble Time 2 only; Pebble Round 2 puts it under the left slot.
  draw_with(&k_round, &s, LF_THEME_LIGHT, (LfFaceState){10, 9, 0, true, true}, &c);
  EXPECT_EQ(find(LF_OP_ICON, LF_ICON_BATTERY_2) == NULL, 1);
  // 12:00: the hands over the top slot. "72" and its moon step aside together.
  draw_with(&k_rect, &s, LF_THEME_LIGHT, (LfFaceState){12, 0, 0, true, true}, &c);
  EXPECT_EQ(c.offset[LF_SLOT_TOP] != 0, 1);
  EXPECT_EQ(c.badge_offset[LF_SLOT_TOP], 0);
  // A long top text stays put; its moon moves on its own.
  snprintf(c.text[LF_SLOT_TOP], LF_COMP_TEXT, "-10.5C");
  c.size[LF_SLOT_TOP] = (LfPoint){40, 22};
  c.offset[LF_SLOT_TOP] = 0;
  draw_with(&k_rect, &s, LF_THEME_LIGHT, (LfFaceState){12, 0, 0, true, true}, &c);
  EXPECT_EQ(c.offset[LF_SLOT_TOP], 0);
  EXPECT_EQ(c.badge_offset[LF_SLOT_TOP] != 0, 1);
}

static void test_battery_icon(void) {
  EXPECT_EQ(lf_battery_icon(31, false, 30), LF_ICON_NONE);
  EXPECT_EQ(lf_battery_icon(30, false, 30), LF_ICON_BATTERY_3);
  EXPECT_EQ(lf_battery_icon(21, false, 30), LF_ICON_BATTERY_3);
  EXPECT_EQ(lf_battery_icon(20, false, 30), LF_ICON_BATTERY_2);
  EXPECT_EQ(lf_battery_icon(11, false, 30), LF_ICON_BATTERY_2);
  EXPECT_EQ(lf_battery_icon(10, false, 30), LF_ICON_BATTERY_1);
  EXPECT_EQ(lf_battery_icon(90, true, 30), LF_ICON_BATTERY_CHARGING);
  // Every icon's picture is its stated size.
  for (int i = LF_ICON_NONE + 1; i < LF_ICON_COUNT; i++) {
    const LfIconBitmap *b = lf_icon((LfIcon)i);
    for (int y = 0; y < b->h; y++) {
      EXPECT_EQ((int)strlen(b->rows[y]), b->w);
    }
  }
}

static void test_default_rect(void) {
  LfSettings s;
  lf_settings_defaults(&s);
  draw(&k_rect, &s, LF_THEME_LIGHT, (LfFaceState){10, 9, 30, true, true});
  // The dial first, the whole screen in the dial color.
  EXPECT_EQ(s_list.ops[0].kind, LF_OP_RECT);
  EXPECT_EQ(s_list.ops[0].color, LF_ARGB_WHITE);
  EXPECT_EQ(s_list.points[s_list.ops[0].first + 1].x, 200);
  // Pebble Time 2: no ticks or markers; 15 digits for 1-12; no Quiet Time icon.
  EXPECT_EQ(count_kind(LF_OP_LINE), 0);
  EXPECT_EQ(count_kind(LF_OP_DIGIT), 15);
  // The pin last: contrast ring, then the filled disc.
  const LfOp *last = &s_list.ops[s_list.op_count - 1];
  EXPECT_EQ(last->kind, LF_OP_CIRCLE);
  EXPECT_EQ(last->value, 6);
  EXPECT_EQ(last->color, LF_ARGB_BLACK);
  EXPECT_EQ(count_kind(LF_OP_CIRCLE), 2);
  // Every digit sits on screen.
  for (int i = 0; i < s_list.op_count; i++) {
    if (s_list.ops[i].kind == LF_OP_DIGIT) {
      const LfPoint p = s_list.points[s_list.ops[i].first];
      EXPECT_EQ(p.x >= 0 && p.x < 200 && p.y >= -20 && p.y < 228, 1);
    }
  }
}

static void test_round_busiest(void) {
  // The most ops: Round 2 ticks and markers, halo, a second hand, Quiet Time and a disconnect.
  LfSettings s;
  lf_settings_defaults(&s);
  s.halo = 1;
  s.seconds = LF_SECOND_CIRCLE;
  s.hour_fill = LF_FILL_LUME;
  s.minute_fill = LF_FILL_HOLLOW;
  draw(&k_round, &s, LF_THEME_DARK, (LfFaceState){10, 9, 37, false, true});
  EXPECT_EQ(count_kind(LF_OP_LINE), 60);                  // 48 ticks and 12 markers
  EXPECT_EQ(count_kind(LF_OP_CIRCLE), 3);                 // pin ring, pin, open center
  EXPECT_EQ(s_list.op_count < LF_FACE_MAX_OPS, 1);
  EXPECT_EQ(s_list.point_count < LF_FACE_MAX_POINTS, 1);
  // With a second hand the pin takes its color; the open center is the dial's.
  const LfOp *last = &s_list.ops[s_list.op_count - 1];
  EXPECT_EQ(last->color, LF_ARGB_BLACK);                  // Dark dial
  EXPECT_EQ(s_list.ops[s_list.op_count - 2].color, LF_ARGB_RED);
  EXPECT_EQ(count_kind(LF_OP_OUTLINE) > 0, 1);            // halos and soft edges
}

static void test_options(void) {
  LfSettings s;
  lf_settings_defaults(&s);
  s.numerals = 0;
  s.quiet_icon = 0;
  draw(&k_round, &s, LF_THEME_NIGHT, (LfFaceState){3, 0, 0, true, false});
  EXPECT_EQ(count_kind(LF_OP_DIGIT), 0);
  EXPECT_EQ(count_kind(LF_OP_CIRCLE), 2);                  // pin ring and pin
  EXPECT_EQ(count_kind(LF_OP_OUTLINE), 0);                 // no halo; no soft edges without AA
  // A color override shows in its own theme only.
  s.colors[LF_THEME_NIGHT][LF_EL_DIAL] = 0xF0;
  draw(&k_round, &s, LF_THEME_NIGHT, (LfFaceState){3, 0, 0, true, false});
  EXPECT_EQ(s_list.ops[0].color, 0xF0);
  draw(&k_round, &s, LF_THEME_LIGHT, (LfFaceState){3, 0, 0, true, false});
  EXPECT_EQ(s_list.ops[0].color, LF_ARGB_WHITE);
}

int main(void) {
  for (int d = 0; d < 10; d++) {
    s_digits[d] = (LfGlyphInk){1, 14, 17, 9, 24};
  }
  test_default_rect();
  test_round_busiest();
  test_options();
  test_complications();
  test_battery_icon();
  return test_report("face");
}
