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

static int fill(const LfOp *icon) { return s_list.points[icon->first + 1].x; }

static void test_complications(void) {
  LfSettings s;
  lf_settings_defaults(&s);
  static LfComplications c;
  c = (LfComplications){.offset = {0}};
  snprintf(c.text[LF_SLOT_LEFT], LF_COMP_TEXT, "68");
  c.size[LF_SLOT_LEFT] = (LfPoint){18, 22};
  c.icon[LF_SLOT_LEFT] = LF_ICON_HEART;
  snprintf(c.text[LF_SLOT_TOP], LF_COMP_TEXT, "72");
  c.size[LF_SLOT_TOP] = (LfPoint){18, 22};
  c.badge[LF_SLOT_TOP][0] = LF_ICON_SUN;
  c.badge[LF_SLOT_LEFT][0] = LF_ICON_QUIET_ZZ;
  c.badge[LF_SLOT_LEFT][1] = LF_ICON_BATTERY_2;
  // 10:09: nothing in the way.
  draw_with(&k_rect, &s, LF_THEME_LIGHT, (LfFaceState){10, 9, 0, true}, &c);
  const LfOp *heart = find(LF_OP_ICON, LF_ICON_HEART), *left = find(LF_OP_TEXT, LF_SLOT_LEFT);
  EXPECT_EQ(heart != NULL && left != NULL, 1);
  if (heart && left) {
    EXPECT_EQ(at(heart).x + 9 + 2, at(left).x);           // the heart, a gap, then the number
    EXPECT_EQ(at(heart).y, at(left).y + 7 + 1);           // centred on the capitals
  }
  const LfOp *sun = find(LF_OP_ICON, LF_ICON_SUN), *top = find(LF_OP_TEXT, LF_SLOT_TOP);
  EXPECT_EQ(sun != NULL && top != NULL, 1);
  if (sun && top) {
    EXPECT_EQ(at(sun).y > at(top).y + 7 + 11, 1);         // the weather below the temperature
    EXPECT_EQ(at(sun).y < 114, 1);                        // and above the center
    EXPECT_EQ(fill(sun), LF_ARGB_WHITE);                 // fair: a light filling
  }
  const LfOp *zz = find(LF_OP_ICON, LF_ICON_QUIET_ZZ), *battery = find(LF_OP_ICON, LF_ICON_BATTERY_2);
  EXPECT_EQ(zz != NULL && battery != NULL, 1);
  if (zz && battery) {
    EXPECT_EQ(zz->color, LF_ARGB_BLACK);            // the Quiet Time color
    EXPECT_EQ(at(battery).x, at(zz).x + 16 + 4);         // side by side
    EXPECT_EQ(at(zz).y > at(left).y + 7 + 11, 1);       // below the left text
  }
  // Rough weather fills dark, and fair weather light, on a dark dial too.
  c.rough_weather = true;
  draw_with(&k_rect, &s, LF_THEME_LIGHT, (LfFaceState){10, 9, 0, true}, &c);
  EXPECT_EQ(fill(find(LF_OP_ICON, LF_ICON_SUN)), LF_ARGB_BLACK);
  draw_with(&k_rect, &s, LF_THEME_DARK, (LfFaceState){10, 9, 0, true}, &c);
  EXPECT_EQ(fill(find(LF_OP_ICON, LF_ICON_SUN)), LF_ARGB_BLACK);
  c.rough_weather = false;
  draw_with(&k_rect, &s, LF_THEME_DARK, (LfFaceState){10, 9, 0, true}, &c);
  EXPECT_EQ(fill(find(LF_OP_ICON, LF_ICON_SUN)), LF_ARGB_WHITE);
  // Without a text the icons take the slot's own place; with nothing lit it is empty.
  c.text[LF_SLOT_LEFT][0] = '\0';
  c.icon[LF_SLOT_LEFT] = LF_ICON_NONE;
  draw_with(&k_round, &s, LF_THEME_LIGHT, (LfFaceState){10, 9, 0, true}, &c);
  zz = find(LF_OP_ICON, LF_ICON_QUIET_ZZ);
  EXPECT_EQ(zz != NULL, 1);
  if (zz) {
    EXPECT_NEAR(at(zz).y + 6, 130, 1);
  }
  c.badge[LF_SLOT_LEFT][0] = c.badge[LF_SLOT_LEFT][1] = LF_ICON_NONE;
  draw_with(&k_round, &s, LF_THEME_LIGHT, (LfFaceState){10, 9, 0, true}, &c);
  EXPECT_EQ(find(LF_OP_ICON, LF_ICON_QUIET_ZZ) == NULL && find(LF_OP_TEXT, LF_SLOT_LEFT) == NULL, 1);
  // 12:00: the hands over the top slot. "72" and its weather icon step aside together.
  draw_with(&k_rect, &s, LF_THEME_LIGHT, (LfFaceState){12, 0, 0, true}, &c);
  EXPECT_EQ(c.offset[LF_SLOT_TOP] != 0, 1);
  EXPECT_EQ(c.badge_offset[LF_SLOT_TOP], 0);
  // A long top text stays put; its weather icon moves on its own.
  snprintf(c.text[LF_SLOT_TOP], LF_COMP_TEXT, "-10.5C");
  c.size[LF_SLOT_TOP] = (LfPoint){40, 22};
  c.offset[LF_SLOT_TOP] = 0;
  draw_with(&k_rect, &s, LF_THEME_LIGHT, (LfFaceState){12, 0, 0, true}, &c);
  EXPECT_EQ(c.offset[LF_SLOT_TOP], 0);
  EXPECT_EQ(c.badge_offset[LF_SLOT_TOP] != 0, 1);
}

// 60 ticks, the 4 minute ticks nearest each corner drawn as two lines.
#define RECT_TICK_LINES (60 + 16)

// Pebble Time 2's minute track: 60 ticks, none touching a numeral, the hour ones heavier.
static void test_track(void) {
  LfSettings s;
  lf_settings_defaults(&s);
  draw(&k_rect, &s, LF_THEME_LIGHT, (LfFaceState){10, 9, 0, true});
  EXPECT_EQ(count_kind(LF_OP_LINE), RECT_TICK_LINES);
  int heavy = 0;
  for (int i = 0; i < s_list.op_count; i++) {
    const LfOp *op = &s_list.ops[i];
    if (op->kind != LF_OP_LINE) {
      continue;
    }
    heavy += op->width == 3;
    const LfPoint in = s_list.points[op->first + 1];
    for (int n = 0; n < 12; n++) {
      const LfPoint o = s_layout.origin[n];
      const int half = op->width / 2;   // the heavy ticks' ink
      EXPECT_EQ(in.x + half >= o.x && in.x - half < o.x + s_layout.ink[n].width && in.y + half >= o.y &&
                in.y - half < o.y + s_layout.ink[n].height, 0);
    }
  }
  EXPECT_EQ(heavy, 12);
  // Every tick is short with the numerals, and longer without them.
  EXPECT_EQ(s_list.points[s_list.ops[1].first + 1].y, 2);
  // Slanted ticks reach further in, and near the corners are two lines side by side.
  const LfPoint *four = &s_list.points[s_list.ops[5].first];
  EXPECT_EQ(four[1].y, 3);
  const LfPoint *six = &s_list.points[s_list.ops[7].first], *six_more = &s_list.points[s_list.ops[8].first];
  EXPECT_EQ(six[1].y, 3);
  EXPECT_EQ(six_more[1].y, six[1].y);
  EXPECT_EQ(six_more[1].x, six[1].x - 1);
  s.numerals = false;
  draw(&k_rect, &s, LF_THEME_LIGHT, (LfFaceState){10, 9, 0, true});
  EXPECT_EQ(s_list.points[s_list.ops[1].first + 1].y, 8);
}

// Low battery takes the ticks away from 4 minutes before 12, up to 12's own, on both watches.
static void test_missing_ticks(void) {
  LfSettings s;
  lf_settings_defaults(&s);
  static LfComplications c;
  for (int gone = 0; gone <= 5; gone++) {
    c = (LfComplications){.missing_ticks = (uint8_t)gone};
    draw_with(&k_rect, &s, LF_THEME_LIGHT, (LfFaceState){10, 9, 0, true}, &c);
    EXPECT_EQ(count_kind(LF_OP_LINE), RECT_TICK_LINES - gone);
    draw_with(&k_round, &s, LF_THEME_LIGHT, (LfFaceState){10, 9, 0, true}, &c);
    EXPECT_EQ(count_kind(LF_OP_LINE), 60 - gone);
  }
}

static void test_battery_icon(void) {
  EXPECT_EQ(lf_battery_icon(LF_BATTERY_UPRIGHT, 31), LF_ICON_NONE);
  EXPECT_EQ(lf_battery_icon(LF_BATTERY_UPRIGHT, 30), LF_ICON_BATTERY_3);
  EXPECT_EQ(lf_battery_icon(LF_BATTERY_UPRIGHT, 21), LF_ICON_BATTERY_3);
  EXPECT_EQ(lf_battery_icon(LF_BATTERY_UPRIGHT, 20), LF_ICON_BATTERY_2);
  EXPECT_EQ(lf_battery_icon(LF_BATTERY_UPRIGHT, 10), LF_ICON_BATTERY_1);
  EXPECT_EQ(lf_battery_icon(LF_BATTERY_DOTS, 25), LF_ICON_DOTS_3);
  EXPECT_EQ(lf_battery_icon(LF_BATTERY_TICKS, 5), LF_ICON_NONE);
  // The last ticks go one by one.
  static const int percent[] = {31, 30, 25, 24, 18, 12, 7, 6, 0}, gone[] = {0, 1, 1, 2, 3, 4, 4, 5, 5};
  for (int i = 0; i < 9; i++) {
    EXPECT_EQ(lf_battery_ticks(percent[i]), gone[i]);
  }
  EXPECT_EQ(lf_second_step(21), 1);
  EXPECT_EQ(lf_second_step(20), 2);
  EXPECT_EQ(lf_second_step(10), 4);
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
  draw(&k_rect, &s, LF_THEME_LIGHT, (LfFaceState){10, 9, 30, true});
  // The dial first, the whole screen in the dial color.
  EXPECT_EQ(s_list.ops[0].kind, LF_OP_RECT);
  EXPECT_EQ(s_list.ops[0].color, LF_ARGB_WHITE);
  EXPECT_EQ(s_list.points[s_list.ops[0].first + 1].x, 200);
  // Pebble Time 2: the minute track; 15 digits for 1-12; no Quiet Time icon.
  EXPECT_EQ(count_kind(LF_OP_LINE), RECT_TICK_LINES);
  EXPECT_EQ(count_kind(LF_OP_DIGIT), 15);
  // The pin last: contrast ring, the disc, and its open center while connected.
  const LfOp *last = &s_list.ops[s_list.op_count - 1];
  EXPECT_EQ(last->kind, LF_OP_BLADE);
  EXPECT_EQ(s_list.blades[last->value].radius, 9 * LF_SUB / 2);
  EXPECT_EQ(last->color, LF_ARGB_WHITE);
  EXPECT_EQ(s_list.blades[last[-1].value].radius, 13 * LF_SUB / 2);
  EXPECT_EQ(last[-1].color, LF_ARGB_BLACK);
  EXPECT_EQ(count_kind(LF_OP_BLADE), 2 + 3);          // hands; ring, pin and open center
  // Every digit sits on screen.
  for (int i = 0; i < s_list.op_count; i++) {
    if (s_list.ops[i].kind == LF_OP_DIGIT) {
      const LfPoint p = s_list.points[s_list.ops[i].first];
      EXPECT_EQ(p.x >= 0 && p.x < 200 && p.y >= -20 && p.y < 228, 1);
    }
  }
}

// The center pin is open without the phone, or, with open_pin, while connected.
static void test_open_pin(void) {
  LfSettings s;
  lf_settings_defaults(&s);
  for (int open_pin = 0; open_pin < 2; open_pin++) {
    for (int connected = 0; connected < 2; connected++) {
      s.open_pin = (uint8_t)open_pin;
      draw(&k_rect, &s, LF_THEME_LIGHT, (LfFaceState){10, 9, 0, connected != 0});
      EXPECT_EQ(count_kind(LF_OP_BLADE), 2 + (open_pin == connected ? 3 : 2));
    }
  }
}

// Paddle stems are black on a light dial and white on a dark one, whatever the hands' colors.
static void test_stem_color(void) {
  LfSettings s;
  lf_settings_defaults(&s);
  s.hand_shape = LF_SHAPE_PADDLE;
  for (int theme = 0; theme < LF_THEME_COUNT; theme++) {
    s.colors[theme][LF_EL_HOUR] = s.colors[theme][LF_EL_MINUTE] = 0xF0;
    draw(&k_rect, &s, (LfThemeId)theme, (LfFaceState){10, 9, 0, true});
    int stems = 0;
    for (int i = 0; i < s_list.op_count; i++) {
      const LfOp *op = &s_list.ops[i];
      if (op->kind == LF_OP_BLADE && s_list.blades[op->value].paint == LF_PAINT_STEM) {
        EXPECT_EQ(op->color, theme == LF_THEME_DARK ? LF_ARGB_WHITE : LF_ARGB_BLACK);
        stems++;
      }
    }
    EXPECT_EQ(stems, 2);
  }
}

static void test_round_busiest(void) {
  // The most ops: Round 2 ticks and markers, halo, a second hand, Quiet Time and a disconnect.
  LfSettings s;
  lf_settings_defaults(&s);
  s.halo = 1;
  s.hand_shape = LF_SHAPE_PADDLE;
  s.open_pin = 0;
  s.seconds = LF_SECOND_CIRCLE;
  s.hour_fill = LF_FILL_LUME;
  s.minute_fill = LF_FILL_HOLLOW;
  draw(&k_rect, &s, LF_THEME_DARK, (LfFaceState){10, 9, 37, false});
  EXPECT_EQ(s_list.op_count < LF_FACE_MAX_OPS, 1);
  EXPECT_EQ(s_list.point_count < LF_FACE_MAX_POINTS, 1);
  draw(&k_round, &s, LF_THEME_DARK, (LfFaceState){10, 9, 37, false});
  EXPECT_EQ(count_kind(LF_OP_LINE), 60);                  // 48 ticks and 12 markers
  EXPECT_EQ(count_kind(LF_OP_BLADE), 6 + 3);              // hands; pin ring, pin, open center
  EXPECT_EQ(count_kind(LF_OP_HALO), 6);
  EXPECT_EQ(s_list.op_count < LF_FACE_MAX_OPS, 1);
  EXPECT_EQ(s_list.point_count < LF_FACE_MAX_POINTS, 1);
  // With a second hand the pin takes its color; the open center is the dial's.
  const LfOp *last = &s_list.ops[s_list.op_count - 1];
  EXPECT_EQ(last->color, LF_ARGB_BLACK);                  // Dark dial
  EXPECT_EQ(s_list.ops[s_list.op_count - 2].color, LF_ARGB_RED);
  EXPECT_EQ(s_list.blade_count <= LF_FACE_MAX_BLADES, 1);
}

static void test_options(void) {
  LfSettings s;
  lf_settings_defaults(&s);
  s.numerals = 0;
  s.quiet_icon = 0;
  draw(&k_round, &s, LF_THEME_NIGHT, (LfFaceState){3, 0, 0, true});
  EXPECT_EQ(count_kind(LF_OP_DIGIT), 0);
  EXPECT_EQ(count_kind(LF_OP_HALO), 0);
  // A color override shows in its own theme only.
  s.colors[LF_THEME_NIGHT][LF_EL_DIAL] = 0xF0;
  draw(&k_round, &s, LF_THEME_NIGHT, (LfFaceState){3, 0, 0, true});
  EXPECT_EQ(s_list.ops[0].color, 0xF0);
  draw(&k_round, &s, LF_THEME_LIGHT, (LfFaceState){3, 0, 0, true});
  EXPECT_EQ(s_list.ops[0].color, LF_ARGB_WHITE);
}

int main(void) {
  for (int d = 0; d < 10; d++) {
    s_digits[d] = (LfGlyphInk){1, 14, 17, 9, 24};
  }
  test_default_rect();
  test_open_pin();
  test_stem_color();
  test_round_busiest();
  test_options();
  test_complications();
  test_battery_icon();
  test_track();
  test_missing_ticks();
  return test_report("face");
}
