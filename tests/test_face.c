// Host-side unit tests for src/c/core/face (the face as a display list). Run with: make test
#include <math.h>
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

static void draw(const LfScreen *screen, const LfSettings *s, LfThemeId theme, LfFaceState state) {
  lf_face_layout(screen, s, s_digits, &s_layout);
  lf_face_draw(screen, s, theme, s_digits, &s_layout, &state, NULL, &s_list);
}

static void test_default_rect(void) {
  LfSettings s;
  lf_settings_defaults(&s);
  draw(&k_rect, &s, LF_THEME_LIGHT, (LfFaceState){10, 9, 30, true, false, true});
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
  draw(&k_round, &s, LF_THEME_DARK, (LfFaceState){10, 9, 37, false, true, true});
  EXPECT_EQ(count_kind(LF_OP_LINE), 60);                  // 48 ticks and 12 markers
  EXPECT_EQ(count_kind(LF_OP_CIRCLE), 2 + 3);             // moon, pin ring, pin, open center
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
  draw(&k_round, &s, LF_THEME_NIGHT, (LfFaceState){3, 0, 0, true, true, false});
  EXPECT_EQ(count_kind(LF_OP_DIGIT), 0);
  EXPECT_EQ(count_kind(LF_OP_CIRCLE), 2);                  // no moon while the icon is off
  EXPECT_EQ(count_kind(LF_OP_OUTLINE), 0);                 // no halo; no soft edges without AA
  // A color override shows in its own theme only.
  s.colors[LF_THEME_NIGHT][LF_EL_DIAL] = 0xF0;
  draw(&k_round, &s, LF_THEME_NIGHT, (LfFaceState){3, 0, 0, true, false, false});
  EXPECT_EQ(s_list.ops[0].color, 0xF0);
  draw(&k_round, &s, LF_THEME_LIGHT, (LfFaceState){3, 0, 0, true, false, false});
  EXPECT_EQ(s_list.ops[0].color, LF_ARGB_WHITE);
}

int main(void) {
  for (int d = 0; d < 10; d++) {
    s_digits[d] = (LfGlyphInk){1, 14, 17, 9, 24};
  }
  test_default_rect();
  test_round_busiest();
  test_options();
  return test_report("face");
}
