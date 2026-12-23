// The face's display list for the settings page's live preview (ADR 0006): src/c/core compiled to
// WebAssembly with this small interface. The page writes the settings (the watch's own byte
// format) and the numeral font's digit metrics into the buffers below, calls lf_preview_draw, and
// runs the resulting display list with its own drawing code (src/preview/preview.js).
// Built by scripts/build_preview.sh; there is no C library, so the few functions the compiler may
// call for struct copies are defined here.
#include <stddef.h>
#include <stdint.h>
#include "../c/core/face.h"

// Trig from the page (Math.sin and Math.cos at the watch's scale), as imports.
__attribute__((import_module("env"), import_name("lf_sin"))) int32_t lf_js_sin(int32_t angle);
__attribute__((import_module("env"), import_name("lf_cos"))) int32_t lf_js_cos(int32_t angle);

static uint8_t s_settings_bytes[LF_SETTINGS_SIZE];
static LfGlyphInk s_digits[10];
static LfSettings s_settings;
static LfFaceLayout s_layout;
static LfDisplayList s_list;
static LfComplications s_comps;
static bool s_has_comps;
static bool s_track;

uint8_t *lf_preview_settings_buffer(void) { return s_settings_bytes; }
int lf_preview_settings_size(void) { return LF_SETTINGS_SIZE; }
LfGlyphInk *lf_preview_digits_buffer(void) { return s_digits; }
int lf_preview_glyph_size(void) { return (int)sizeof(LfGlyphInk); }

// Complications: clear, then set each slot's text (written into the buffer), measured size and
// icons, the font's ink, and the low-battery signs drawn on the dial. The offsets hand avoidance
// has found are kept until lf_preview_clear_comps, as on the watch.
void lf_preview_clear_comps(void) {
  s_comps = (LfComplications){.ink_top = 0};
  s_has_comps = false;
}

char *lf_preview_text_buffer(int slot) { return s_comps.text[slot]; }

void lf_preview_set_slot(int slot, int w, int h, int icon, int badge0, int badge1) {
  s_comps.size[slot] = (LfPoint){(int16_t)w, (int16_t)h};
  s_comps.icon[slot] = (uint8_t)icon;
  s_comps.badge[slot][0] = (uint8_t)badge0;
  s_comps.badge[slot][1] = (uint8_t)badge1;
  s_has_comps = true;
}

void lf_preview_set_dial(int ink_top, int ink_height, int corner, int low_ticks, int low_dot, int track, int rough) {
  s_comps.rough_weather = rough != 0;
  s_comps.ink_top = (int16_t)ink_top;
  s_comps.ink_height = (int16_t)ink_height;
  s_comps.corner = (uint8_t)corner;
  s_comps.low_ticks = (uint8_t)low_ticks;
  s_comps.low_dot = low_dot != 0;
  s_track = track != 0;
}

int lf_preview_icon_size(int icon) {
  const LfIconBitmap *b = lf_icon((LfIcon)icon);
  return b ? b->w << 8 | b->h : 0;
}
int lf_preview_icon_pixel(int icon, int x, int y) { return lf_icon_pixel(lf_icon((LfIcon)icon), x, y); }

// Draws the face; returns the number of operations, or -1 if the settings bytes are not valid.
int lf_preview_draw(int w, int h, int round, int theme, int font_count, int hour, int minute,
                    int second, int connected, int antialias) {
  if (!lf_settings_decode(s_settings_bytes, LF_SETTINGS_SIZE, font_count, &s_settings)) {
    return -1;
  }
  const LfScreen screen = {(int16_t)w, (int16_t)h, round != 0, lf_js_sin, lf_js_cos, s_track};
  const LfFaceState state = {(uint8_t)hour, (uint8_t)minute, (uint8_t)second, connected != 0,
                             antialias != 0};
  lf_face_layout(&screen, &s_settings, s_digits, &s_layout);
  if (s_has_comps) {
    lf_face_place_complications(&screen, &s_settings, &s_layout, hour, minute, &s_comps);
  }
  lf_face_draw(&screen, &s_settings, (LfThemeId)theme, s_digits, &s_layout, &state, &s_comps, &s_list);
  return s_list.op_count;
}

LfOp *lf_preview_ops(void) { return s_list.ops; }
LfPoint *lf_preview_points(void) { return s_list.points; }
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
