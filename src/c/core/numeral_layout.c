#include "numeral_layout.h"

// Kerning pairs, in thousandths of the font's typical digit width (the median ink width of 2-9),
// so that 10 and 12 are only slightly wider than a single digit (about 1.2x) and 11 is narrower
// than one. Two-digit numerals on the dial are 10, 11 and 12, so only pairs that start with "1"
// matter: the 1 hugs the digit after it, and two 1s sit about a third of a digit apart, enough
// that 11 never reads as a single bar.
#define LF_GAP_ONE_ZERO 105
#define LF_GAP_ONE_TWO 53
#define LF_GAP_ONE_ONE 350
#define LF_GAP_DEFAULT 105

int16_t lf_digit_gap(char prev, char next, int16_t digit_width) {
  int32_t permille = LF_GAP_DEFAULT;
  if (prev == '1') {
    permille = next == '1' ? LF_GAP_ONE_ONE : next == '2' ? LF_GAP_ONE_TWO
             : next == '0' ? LF_GAP_ONE_ZERO : LF_GAP_DEFAULT;
  }
  const int16_t gap = (int16_t)((permille * digit_width + 500) / 1000);
  return gap < 1 ? 1 : gap;
}

int16_t lf_typical_digit_width(const LfGlyphInk digits[10]) {
  // Median of the eight widths of 2-9 (the mean of the middle two), by insertion sort.
  int16_t w[8];
  for (int i = 0; i < 8; i++) {
    int16_t v = digits[i + 2].width;
    int j = i;
    while (j > 0 && w[j - 1] > v) {
      w[j] = w[j - 1];
      j--;
    }
    w[j] = v;
  }
  return (int16_t)((w[3] + w[4] + 1) / 2);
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

  const int16_t digit_width = lf_typical_digit_width(digits);
  int16_t ink_x = 0;   // left edge of the current digit's ink, from the numeral's ink left
  int16_t top = INT16_MAX, bottom = INT16_MIN;
  for (int i = 0; i < count; i++) {
    const LfGlyphInk *g = &digits[text[i] - '0'];
    if (i > 0) {
      const LfGlyphInk *prev = &digits[text[i - 1] - '0'];
      ink_x += prev->width + lf_digit_gap(text[i - 1], text[i], digit_width);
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
