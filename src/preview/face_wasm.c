// The face's display list for the settings page's live preview (ADR 0006): src/c/core compiled to
// WebAssembly with this small interface. The page writes the settings (the watch's own byte
// format) and the numeral font's digit metrics into the buffers below, calls lf_preview_draw, and
// runs the resulting display list with its own drawing code (src/preview/preview.js).
// Built by scripts/build_preview.sh; there is no C library, so the few functions the compiler may
// call for struct copies are defined here.
#include <stddef.h>
#include <stdint.h>
#include "../c/core/face.h"
#include "../c/core/readings.h"

// Trig from the page (Math.sin and Math.cos at the watch's scale), as imports.
__attribute__((import_module("env"), import_name("lf_sin"))) int32_t lf_js_sin(int32_t angle);
__attribute__((import_module("env"), import_name("lf_cos"))) int32_t lf_js_cos(int32_t angle);

static uint8_t s_settings_bytes[LF_SETTINGS_SIZE];
static LfGlyphInk s_digits[10];
static LfSettings s_settings;
static LfFaceLayout s_layout;
static LfDisplayList s_list;
static LfComplications s_comps;

uint8_t *lf_preview_settings_buffer(void) { return s_settings_bytes; }
int lf_preview_settings_size(void) { return LF_SETTINGS_SIZE; }
LfGlyphInk *lf_preview_digits_buffer(void) { return s_digits; }
int lf_preview_glyph_size(void) { return (int)sizeof(LfGlyphInk); }

// Complications: sample readings with the given battery level, Quiet Time state and weather
// (LfIcon; 0 keeps the sample's), composed for the settings in the buffer. The page then measures
// each text in the font lf_preview_text_medium tells and hands back its size.
void lf_preview_compose(int round, int font_count, int battery, int quiet, int weather, int rough, int night) {
  LfReadings r = lf_sample_readings();
  r.battery = (uint8_t)battery;
  r.quiet_time = quiet != 0;
  r.weather = weather ? (uint8_t)weather : r.weather;
  r.rough_weather = rough != 0;
  r.night = night != 0;
  s_comps = (LfComplications){.rough_weather = false};
  if (lf_settings_decode(s_settings_bytes, LF_SETTINGS_SIZE, font_count, &s_settings)) {
    lf_compose(&s_settings, round != 0, &r, &s_comps);
  }
}

// Text `value` as LF_OP_TEXT counts them: the slots' first lines, then their second lines.
char *lf_preview_text(int value) {
  return value < LF_SLOT_COUNT ? s_comps.text[value] : s_comps.below[value - LF_SLOT_COUNT];
}

void lf_preview_set_text_size(int value, int w, int h) {
  const LfPoint size = {(int16_t)w, (int16_t)h};
  if (value < LF_SLOT_COUNT) {
    s_comps.size[value] = size;
  } else {
    s_comps.below_size[value - LF_SLOT_COUNT] = size;
  }
}

int lf_preview_text_medium(int value) { return s_comps.medium[value % LF_SLOT_COUNT]; }

int lf_preview_icon_size(int icon) {
  const LfIconBitmap *b = lf_icon((LfIcon)icon);
  return b ? b->w << 8 | b->h : 0;
}
int lf_preview_icon_pixel(int icon, int x, int y) { return lf_icon_pixel(lf_icon((LfIcon)icon), x, y); }

// Draws the face; returns the number of operations, or -1 if the settings bytes are not valid.
int lf_preview_draw(int w, int h, int round, int theme, int font_count, int hour, int minute,
                    int second, int connected) {
  if (!lf_settings_decode(s_settings_bytes, LF_SETTINGS_SIZE, font_count, &s_settings)) {
    return -1;
  }
  const LfScreen screen = {(int16_t)w, (int16_t)h, round != 0, lf_js_sin, lf_js_cos};
  const LfFaceState state = {(uint8_t)hour, (uint8_t)minute, (uint8_t)second, connected != 0};
  lf_face_layout(&screen, &s_settings, s_digits, &s_layout);
  lf_face_place_complications(&screen, &s_settings, &s_layout, hour, minute, &s_comps);
  lf_face_draw(&screen, &s_settings, (LfThemeId)theme, s_digits, &s_layout, &state, &s_comps, &s_list);
  return s_list.op_count;
}

LfOp *lf_preview_ops(void) { return s_list.ops; }
LfPoint *lf_preview_points(void) { return s_list.points; }
// Pixel (x, y) with an LF_OP_BLADE's or LF_OP_HALO's blade drawn over it.
int lf_preview_shade(int index, int halo, int x, int y, int edges, int color, int inside, int under) {
  const LfBlade *b = &s_list.blades[index];
  return halo ? lf_blade_halo(b, x, y, (LfEdges)edges, (uint8_t)color, (uint8_t)under)
              : lf_blade_shade(b, x, y, (LfEdges)edges, (uint8_t)color, (uint8_t)inside, (uint8_t)under);
}
int lf_preview_op_size(void) { return (int)sizeof(LfOp); }

void *memcpy(void *dst, const void *src, size_t n) {
  uint8_t *d = dst;
  const uint8_t *s = src;
  while (n--) *d++ = *s++;
  return dst;
}

void *memset(void *dst, int value, size_t n) {
  uint8_t *d = dst;
  while (n--) *d++ = (uint8_t)value;
  return dst;
}

void *memmove(void *dst, const void *src, size_t n) {
  uint8_t *d = dst;
  const uint8_t *s = src;
  if (d < s) {
    while (n--) *d++ = *s++;
  } else {
    d += n;
    s += n;
    while (n--) *--d = *--s;
  }
  return dst;
}
