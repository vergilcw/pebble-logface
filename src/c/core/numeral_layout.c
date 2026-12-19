#include "numeral_layout.h"

// Kerning pairs, in thousandths of the digit height. Two-digit numerals on the dial are 10, 11
// and 12, so only pairs that start with "1" matter: a narrow gap after the 1, and a wide gap
// between two 1s so that 11 never reads as a single bar.
#define LF_GAP_ONE_ZERO 95
#define LF_GAP_ONE_TWO 48
#define LF_GAP_ONE_ONE 476
#define LF_GAP_DEFAULT 95

int16_t lf_digit_gap(char prev, char next, int16_t digit_height) {
  int32_t permille = LF_GAP_DEFAULT;
  if (prev == '1') {
    permille = next == '1' ? LF_GAP_ONE_ONE : next == '2' ? LF_GAP_ONE_TWO
             : next == '0' ? LF_GAP_ONE_ZERO : LF_GAP_DEFAULT;
  }
  const int16_t gap = (int16_t)((permille * digit_height + 500) / 1000);
  return gap < 1 ? 1 : gap;
}

bool lf_numeral_ink(const char *text, const LfGlyphInk digits[10], LfNumeralInk *out) {
  if (!text || !out) {
    return false;
  }
  int count = 0;
  while (text[count]) {
    if (count >= LF_NUMERAL_MAX_DIGITS || text[count] < '0' || text[count] > '9') {
      return false;
    }
    count++;
  }
  if (count == 0) {
    return false;
  }

  const int16_t digit_height = digits[0].height;
  int16_t ink_x = 0;   // left edge of the current digit's ink, from the numeral's ink left
  int16_t top = INT16_MAX, bottom = INT16_MIN;
  for (int i = 0; i < count; i++) {
    const LfGlyphInk *g = &digits[text[i] - '0'];
    if (i > 0) {
      const LfGlyphInk *prev = &digits[text[i - 1] - '0'];
      ink_x += prev->width + lf_digit_gap(text[i - 1], text[i], digit_height);
    }
    out->pen_x[i] = ink_x - g->left;
    if (g->top < top) {
      top = g->top;
    }
    if (g->top + g->height > bottom) {
      bottom = g->top + g->height;
    }
  }
  out->count = (uint8_t)count;
  out->width = ink_x + digits[text[count - 1] - '0'].width;
  out->top = top;
  out->height = bottom - top;
  return true;
}
